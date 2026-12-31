// The predefined tag looks a view's theme offers (the looks of its tags), and the operation that
// gives the selected items one of them or takes it away.

#include "diadraw/editor/editor.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"

namespace dd::editor {

std::vector<TagLook> view_tag_looks(
    const Model& model, std::string_view view_id, const ThemeResolver& themes)
{
    const View* view = model.views.find(view_id);
    if (!view) {
        return { };
    }
    const std::optional<std::string>& name = view->theme ? view->theme : model.theme;
    if (!name) {
        return tag_looks(default_theme());
    }
    auto theme = resolve_theme(*name, model.themes, themes);
    return tag_looks(theme ? *theme : default_theme());
}

namespace {

    /// The look `look` gives an item: its element look for an element, its line look for a line.
    const Style& look_for(const TagLook& look, bool line)
    {
        return line ? look.line : look.element;
    }

    /// Whether two looks set a key in common, so that an item takes one or the other.
    bool overlap(const Style& a, const Style& b)
    {
        return std::ranges::any_of(a, [&](const auto& kv) { return b.find(kv.first) != nullptr; });
    }

    /// Whether a look only colours (fill, stroke, text): one a swatch may swap for another. A look
    /// that says more (a declared theme's `critical`, with its wide outline) is a tag with a
    /// meaning, which a click never takes off.
    bool only_colours(const Style& look)
    {
        return std::ranges::all_of(look, [](const auto& kv) {
            return kv.first == "fill" || kv.first == "stroke" || kv.first == "fontColor";
        });
    }

    /// The selected items the theme draws, so that a swatch can style them. In a document drawn
    /// with the drawio theme an item with a look keeps draw.io's (ImportedLooks): the
    /// blocks of its tags, which the importer wrote.
    struct StyledItems {
        std::vector<const Element*> elements;
        std::vector<const Relationship*> lines;
        /// Whether there is nothing to style.
        [[nodiscard]] bool empty() const { return elements.empty() && lines.empty(); }

        /// Whether every item has the tag.
        [[nodiscard]] bool all_tagged(std::string_view tag) const;
    };
    /// Those items of a selection, or an error for an id the model does not have.
    Result<StyledItems> styled_items(const Model& model, const Selection& selection)
    {
        StyledItems out;
        std::optional<ImportedLooks> imported;
        const bool drawio_looks = is_drawio_theme(model.theme, model.themes);
        auto keeps_import = [&](const auto& item) {
            if (!drawio_looks) {
                return false;
            }
            if (!imported) {
                imported.emplace(
                    model.styles, model.kinds, library::builtin_kind_bases(model.libraries));
            }
            return imported->look(item, item.style).has_value();
        };
        for (const auto& id : selection.elements) {
            const Element* e = model.elements.find(id);
            if (!e) {
                return Error { "Element \"" + id + "\" not found" };
            }
            if (!keeps_import(*e)) {
                out.elements.push_back(e);
            }
        }
        for (const auto& id : selection.relationships) {
            const Relationship* r = model.relationships.find(id);
            if (!r) {
                return Error { "Relationship \"" + id + "\" not found" };
            }
            if (!keeps_import(*r)) {
                out.lines.push_back(r);
            }
        }
        return out;
    }

    /// Whether `look` styles every kind of item in `items`: one for lines alone does nothing to an
    /// element.
    bool styles_all(const TagLook& look, const StyledItems& items)
    {
        return !(!items.elements.empty() && look.element.empty())
            && !(!items.lines.empty() && look.line.empty());
    }

    /// Whether the tags have this one.
    bool has_tag(const std::vector<std::string>& tags, std::string_view tag)
    {
        return std::ranges::find(tags, tag) != tags.end();
    }

    bool StyledItems::all_tagged(std::string_view tag) const
    {
        return std::ranges::all_of(
                   elements, [&](const Element* e) { return has_tag(e->tags, tag); })
            && std::ranges::all_of(
                lines, [&](const Relationship* r) { return has_tag(r->tags, tag); });
    }

} // namespace

std::vector<StyleSwatch> style_swatches(
    const Model& model, const Selection& selection, const std::vector<TagLook>& looks)
{
    std::vector<StyleSwatch> out;
    auto items = styled_items(model, selection);
    if (!items || items->empty()) {
        return out;
    }
    out.reserve(looks.size());
    for (const auto& look : looks) {
        if (!styles_all(look, *items)) {
            continue;
        }
        auto colour = [&](std::string_view key) {
            const std::string* v = look.element.find(key);
            if (!v && key != "fill") {
                v = look.line.find(key);
            }
            return v ? *v : std::string();
        };
        out.push_back({ look.tag, colour("fill"), colour("stroke"), colour("fontColor"),
            items->all_tagged(look.tag) });
    }
    return out;
}

Result<std::optional<Operation>> tag_look_operation(const Model& model, const Selection& selection,
    const std::vector<TagLook>& looks, const std::string& tag)
{
    auto clicked = std::ranges::find(looks, tag, &TagLook::tag);
    if (clicked == looks.end()) {
        return Error { "\"" + tag + "\" is not a style of this view's theme" };
    }
    auto items = styled_items(model, selection);
    if (!items) {
        return items.error();
    }
    // The same items, and the same looks, as the swatches.
    if (selection.elements.empty() && selection.relationships.empty()) {
        return std::optional<Operation> { };
    }
    if (items->empty()) {
        return Error {
            "The selection keeps its imported look, which predefined styles do not change"
        };
    }
    if (!styles_all(*clicked, *items)) {
        return Error { "\"" + tag + "\" styles only "
            + (clicked->line.empty() ? "elements" : "lines") };
    }
    // A second click on the style every item has takes it off.
    const bool all_have = items->all_tagged(tag);
    // Another look the item keeps (a tag with a meaning) that sets the same keys may hide the
    // clicked one, as the theme's later rule wins; the click says so rather than maybe doing
    // nothing visible.
    auto hiding = [&](const std::vector<std::string>& tags, bool line) -> const std::string* {
        for (const auto& t : tags) {
            auto other = std::ranges::find(looks, t, &TagLook::tag);
            if (t != tag && other != looks.end() && !only_colours(look_for(*other, line))
                && overlap(look_for(*other, line), look_for(*clicked, line))) {
                return &t;
            }
        }
        return nullptr;
    };
    if (!all_have) {
        for (const Element* e : items->elements) {
            if (const std::string* t = hiding(e->tags, false)) {
                return Error { "\"" + e->id + "\" has \"" + *t
                    + "\", which sets the same keys; take it off first" };
            }
        }
        for (const Relationship* r : items->lines) {
            if (const std::string* t = hiding(r->tags, true)) {
                return Error { "\"" + r->id + "\" has \"" + *t
                    + "\", which sets the same keys; take it off first" };
            }
        }
    }
    // The tags afterwards: `tag` added last (or taken off), and the other looks that only colour
    // and set a key the clicked one sets taken off, as the item can show only one of them. Every
    // other tag stays.
    auto retagged = [&](const std::vector<std::string>& tags, bool line) {
        const Style& wanted = look_for(*clicked, line);
        auto replaced = [&](const std::string& t) {
            if (t == tag) {
                return all_have;
            }
            auto other = std::ranges::find(looks, t, &TagLook::tag);
            return !all_have && other != looks.end() && only_colours(look_for(*other, line))
                && overlap(look_for(*other, line), wanted);
        };
        std::vector<std::string> out;
        for (const auto& t : tags) {
            if (!replaced(t)) {
                out.push_back(t);
            }
        }
        if (!all_have && !has_tag(out, tag)) {
            out.push_back(tag);
        }
        return out;
    };
    op::Batch batch;
    for (const Element* found : items->elements) {
        if (auto tags = retagged(found->tags, false); tags != found->tags) {
            Element e = *found;
            e.tags = std::move(tags);
            batch.operations.emplace_back(op::UpdateElement { std::move(e) });
        }
    }
    for (const Relationship* found : items->lines) {
        if (auto tags = retagged(found->tags, true); tags != found->tags) {
            Relationship r = *found;
            r.tags = std::move(tags);
            batch.operations.emplace_back(op::UpdateRelationship { std::move(r) });
        }
    }
    if (batch.operations.empty()) {
        return std::optional<Operation> { };
    }
    if (batch.operations.size() == 1) {
        return std::optional<Operation> { std::move(batch.operations.front()) };
    }
    return std::optional<Operation> { Operation { std::move(batch) } };
}

} // namespace dd::editor

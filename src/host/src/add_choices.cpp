// The Add menu's choices: the kinds of the built-in libraries it offers, how one is searched for,
// and the icon drawn beside it.

#include "host/document.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ascii.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/render/display_list.hpp"
#include "document_detail.hpp"

namespace dd::host {

namespace {

    using detail::AddLibrary;

    constexpr AddLibrary kAddLibraries[] = { { "flowchart", "Flowchart" }, { "uml", "UML" },
        { "er", "ER" }, { "c4", "C4" }, { "gcp", "Google Cloud" }, { "aws", "AWS" } };

} // namespace

namespace detail {

    const AddLibrary* add_library(std::string_view name)
    {
        for (const auto& l : kAddLibraries) {
            if (l.name == name) {
                return &l;
            }
        }
        return nullptr;
    }

} // namespace detail

const std::vector<AddChoice>& add_choices()
{
    static const std::vector<AddChoice> choices = [] {
        std::vector<AddChoice> out;
        for (const char* k : { "process", "decision", "start", "end", "person", "system",
                 "container", "component", "database", "queue", "note" }) {
            out.push_back({ k, k, "", "" });
        }
        for (const auto& l : kAddLibraries) {
            // From the table of the library's kinds: opening the Add panel parses no library.
            const auto kinds = library::builtin_kind_infos(l.name);
            // One section per category, in the order the categories first come in the manifest, so
            // a category whose kinds are written apart (uml's `initial` and its `merge`) is one
            // section.
            const std::size_t first = out.size();
            for (const auto& kind : kinds) {
                out.push_back({ std::string(l.name).append(":").append(kind.id),
                    std::string(kind.label.empty() ? kind.id : kind.label), std::string(l.group),
                    std::string(kind.category) });
            }
            std::vector<std::string> sections;
            for (auto it = out.begin() + static_cast<std::ptrdiff_t>(first); it != out.end();
                ++it) {
                if (std::ranges::find(sections, it->section) == sections.end()) {
                    sections.push_back(it->section);
                }
            }
            std::ranges::stable_sort(out.begin() + static_cast<std::ptrdiff_t>(first), out.end(),
                { }, [&](const AddChoice& c) {
                    return std::ranges::find(sections, c.section) - sections.begin();
                });
        }
        return out;
    }();
    return choices;
}

bool is_add_choice(std::string_view value)
{
    const auto& all = add_choices();
    return std::any_of(
        all.begin(), all.end(), [&](const AddChoice& c) { return c.value == value; });
}

namespace {

    /// Whether `text` holds `query`, ASCII letter case aside; `query` is lowercase already.
    bool holds_lowercase(std::string_view text, std::string_view query)
    {
        return query.empty() || !std::ranges::search(text, query, { }, ascii_lower).empty();
    }

    /// The id of the one element an Add icon's document declares.
    constexpr std::string_view kIconElement = "icon";

    /// An Add icon's document: one element of the entry's kind named `name` (`icon = process ""`),
    /// with the `use` line a library's kind needs.
    std::optional<std::string> icon_source(std::string_view value, std::string_view name)
    {
        if (!is_add_choice(value)) {
            return std::nullopt;
        }
        std::string head, kind(value);
        if (auto colon = value.find(':'); colon != std::string_view::npos) {
            LibraryUse use = library::new_library_use(Model { }, value.substr(0, colon));
            head = dsl::print_use(use) + "\n";
            kind = use.alias + ':' + std::string(value.substr(colon + 1));
        }
        return head + "model {\n  " + std::string(kIconElement) + " = " + kind + " "
            + dsl::quote(name) + "\n}\n";
    }

    /// An Add icon at the size its kind is laid out: the element alone (no background), with the
    /// page its box and a little room for the outline's stroke. Nothing when it draws nothing.
    std::optional<draw::DisplayList> lay_out_icon(std::string_view value, std::string_view name)
    {
        auto source = icon_source(value, name);
        if (!source) {
            return std::nullopt;
        }
        Document doc(*source, "");
        auto refreshed = doc.refresh();
        if (!refreshed.render) {
            return std::nullopt;
        }
        const Box* box = refreshed.render->geometry.nodes.find(std::string(kIconElement));
        auto svg = doc.svg();
        if (!box || !svg) {
            return std::nullopt;
        }
        auto list = draw::display_list_from_svg(*svg);
        if (!list) {
            return std::nullopt;
        }
        // The renderer paints the page's background first, a rect that belongs to no diagram item.
        std::erase_if(list->items, [](const draw::Item& i) {
            return i.kind == draw::Item::Path && i.owner.empty() && i.paint.fill;
        });
        if (std::ranges::none_of(list->items, [](const draw::Item& i) {
                return i.kind == draw::Item::Path || i.kind == draw::Item::Label;
            })) {
            return std::nullopt;
        }
        constexpr double kRoom = 2;
        list->root = draw::Matrix::translate(kRoom - box->x, kRoom - box->y);
        list->width = box->width + 2 * kRoom;
        list->height = box->height + 2 * kRoom;
        return list;
    }

    /// An Add icon: the element unnamed, or named after its entry when a kind draws only its name
    /// (a generalization set's text, an attribute's row).
    std::optional<draw::DisplayList> lay_out_icon(std::string_view value)
    {
        if (auto icon = lay_out_icon(value, "")) {
            return icon;
        }
        const auto& all = add_choices();
        auto it = std::ranges::find(all, value, &AddChoice::value);
        return it == all.end() ? std::nullopt : lay_out_icon(value, it->label);
    }

} // namespace

std::string add_choice_heading(const AddChoice& choice)
{
    if (choice.group.empty()) {
        return "Basic";
    }
    return choice.section.empty() ? choice.group : choice.group + " · " + choice.section;
}

bool add_choice_matches(const AddChoice& choice, std::string_view query)
{
    std::string lower(detail::trim_ascii(query));
    std::ranges::transform(lower, lower.begin(), ascii_lower);
    return holds_lowercase(choice.label, lower) || holds_lowercase(choice.value, lower)
        || holds_lowercase(add_choice_heading(choice), lower);
}

std::shared_ptr<const draw::DisplayList> add_choice_icon(std::string_view value, double size)
{
    if (size <= 0 || !is_add_choice(value)) {
        return nullptr;
    }
    static std::mutex lock;
    // Each kind laid out once; each picture scaled once per size a panel asks for.
    static std::map<std::string, std::optional<draw::DisplayList>, std::less<>> laid_out;
    static std::map<std::pair<std::string, double>, std::shared_ptr<const draw::DisplayList>>
        scaled;
    std::scoped_lock hold(lock);
    auto key = std::pair(std::string(value), size);
    if (auto it = scaled.find(key); it != scaled.end()) {
        return it->second;
    }
    auto at = laid_out.find(value);
    if (at == laid_out.end()) {
        at = laid_out.emplace(std::string(value), lay_out_icon(value)).first;
    }
    std::shared_ptr<const draw::DisplayList> out;
    if (const auto& icon = at->second; icon && icon->width > 0 && icon->height > 0) {
        auto fitted = std::make_shared<draw::DisplayList>(*icon);
        double scale = std::min(size / icon->width, size / icon->height);
        fitted->root = draw::Matrix::translate(
                           (size - icon->width * scale) / 2, (size - icon->height * scale) / 2)
            * draw::Matrix::scale(scale, scale) * icon->root;
        fitted->width = fitted->height = size;
        out = std::move(fitted);
    }
    scaled.emplace(std::move(key), out);
    return out;
}

} // namespace dd::host

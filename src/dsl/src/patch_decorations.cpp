// The source patcher's plan for op::ReplaceDecoration: a note, text, box, legend or arrow of a view
// changed where it is written, one part of its line at a time.

#include "patching.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "diadraw/dsl/print.hpp"

namespace dd::dsl::patching {

namespace {

    /// Edits the parts of a line one after another, each where it is written.
    class PartEdits {
    public:
        /// The first part goes after `at`.
        PartEdits(std::string_view src, std::uint32_t at)
            : src_(src)
            , at_(at)
        {
        }

        /// The next part, `written` in the text when it is there, stays.
        void keep(const std::optional<Span>& written)
        {
            if (written) {
                at_ = written->to;
            }
        }
        /// The next part becomes `now`; empty, it goes.
        void change(const std::optional<Span>& written, const std::string& now)
        {
            if (written && now.empty()) {
                edits_.push_back(clause_deletion(src_, *written));
            } else if (written) {
                edits_.push_back({ written->from, written->to, now });
                at_ = written->to;
            } else if (!now.empty()) {
                // After what was put here before, though a part gone from after it came between.
                const auto here = std::find_if(edits_.begin(), edits_.end(),
                    [&](const TextEdit& e) { return e.from == at_ && e.to == at_; });
                if (here != edits_.end()) {
                    here->insert += " " + now;
                } else {
                    edits_.push_back({ at_, at_, " " + now });
                }
            }
        }
        /// Where a part that is not written goes.
        [[nodiscard]] std::uint32_t at() const { return at_; }
        /// The edits collected so far, moved out.
        [[nodiscard]] std::vector<TextEdit> take() { return std::move(edits_); }

    private:
        std::string_view src_;
        std::uint32_t at_;
        std::vector<TextEdit> edits_;
    };

    /// Edits that make a box go around `after` where it says `names`, for `before`: an element that
    /// goes is taken out where it stands and the new ones go after the last, so that what is
    /// written between the others stays. Nothing when none of them stays.
    std::vector<TextEdit> around_edits(std::string_view src, const std::vector<Span>& names,
        const std::vector<ElementId>& before, const std::vector<ElementId>& after,
        const std::function<std::string(const std::string&)>& name)
    {
        if (names.size() != before.size()) {
            return { };
        }
        std::vector<TextEdit> edits;
        std::size_t kept = 0; // of `after`, in order
        for (std::size_t i = 0; i < before.size(); ++i) {
            if (kept < after.size() && before[i] == after[kept]) {
                ++kept;
            } else {
                edits.push_back(clause_deletion(src, names[i]));
            }
        }
        if (kept == 0) {
            return { };
        }
        std::string added;
        for (std::size_t i = kept; i < after.size(); ++i) {
            added += " " + name(after[i]);
        }
        const std::uint32_t end = names.back().to;
        if (!added.empty() && !edits.empty() && edits.back().to == end) {
            edits.back().insert = added;
        } else if (!added.empty()) {
            edits.push_back({ end, end, added });
        }
        return edits;
    }

    /// Whether two decorations are in the same place. Their size is a part of its own.
    bool same_place(const Decoration& a, const Decoration& b)
    {
        return a.placement == b.placement && a.reference == b.reference && a.around == b.around
            && a.at == b.at;
    }

} // namespace

Plan plan_replace_decoration(
    std::string_view src, const ParseResult& parsed, const op::ReplaceDecoration& o)
{
    const auto v = parsed.source_map.views.find(o.view);
    const View* view = parsed.model.views.find(o.view);
    if (v == parsed.source_map.views.end() || !view || o.index >= view->decorations.size()
        || o.index >= v->second.decorations.size()
        || o.index >= v->second.decoration_parts.size()) {
        return std::nullopt;
    }
    const Span& line = v->second.decorations[o.index];
    const DecorationSource& written = v->second.decoration_parts[o.index];
    const Decoration& before = view->decorations[o.index];
    const Decoration& after = o.decoration;

    // An element that the line names already keeps the name it has there: `api` in a view of
    // `shop`, which the printer writes `shop.api`.
    std::map<ElementId, std::string, std::less<>> names;
    const auto named = [&](const ElementId& id, std::size_t i) {
        if (i < written.names.size()) {
            const Span& at = written.names[i];
            names.try_emplace(id, src.substr(at.from, at.to - at.from));
        }
    };
    if (before.reference) {
        named(*before.reference, 0);
    }
    for (std::size_t i = 0; i < before.around.size(); ++i) {
        named(before.around[i], i);
    }
    for (const auto& [end, i] : { std::pair { &before.from, 0 }, std::pair { &before.to, 1 } }) {
        if (*end && !(*end)->decoration) {
            named((*end)->id, static_cast<std::size_t>(i));
        }
    }
    const std::function<std::string(const std::string&)> name
        = [&, printer = Printer(parsed.model)](const std::string& id) {
              auto it = names.find(id);
              return it == names.end() ? printer.view_name(view->names_from(), id) : it->second;
          };

    const bool arrow = after.kind == DecorationKind::Arrow;
    std::vector<TextEdit> edits;
    PartEdits parts(src, arrow ? line.from : written.word.to);
    const bool rewritten = before.kind != after.kind || (arrow && written.names.size() != 2);
    if (rewritten) {
        edits.push_back({ line.from, line.to, print_decoration(after, name, &view->decorations) });
    } else if (arrow) {
        // `[name =] memo -> api`: the name and its `=` go before the ends.
        if (before.name != after.name) {
            const Span& first = written.names.front();
            if (written.name && after.name) {
                edits.push_back({ written.name->from, written.name->to, *after.name });
            } else {
                edits.push_back(
                    { line.from, first.from, after.name ? *after.name + " = " : std::string() });
            }
        }
        for (const auto& [was, now, at] :
            { std::tuple { &before.from, &after.from, &written.names[0] },
                std::tuple { &before.to, &after.to, &written.names[1] } }) {
            if (*was != *now && *now) {
                edits.push_back(
                    { at->from, at->to, print_decoration_end(**now, name, &view->decorations) });
            }
        }
        parts.keep(written.place);
    } else {
        const auto part = [&](const std::optional<Span>& at, bool same, const std::string& now) {
            if (same) {
                parts.keep(at);
            } else {
                parts.change(at, now);
            }
        };
        part(written.name, before.name == after.name, after.name.value_or(std::string()));
        part(written.text, before.text == after.text,
            after.text ? quote(*after.text) : std::string());
        auto around = same_place(before, after)
            ? std::vector<TextEdit> { }
            : around_edits(src, written.names, before.around, after.around, name);
        part(written.place, same_place(before, after) || !around.empty(),
            print_decoration_place(after, name));
        part(written.size, before.width == after.width && before.height == after.height,
            print_decoration_size(after));
        append(edits, std::move(around));
    }
    const Style none;
    const Style& was = before.style ? *before.style : none;
    const Style& now = after.style ? *after.style : none;
    const std::string indent = indent_of(src, line.from);
    if (!rewritten && was != now) {
        if (written.look) {
            append(edits, look_edits(src, *written.look, was, now, indent));
        } else {
            // After all of the line, a `style "…"` string that says nothing included.
            const auto& last = written.size ? written.size
                : written.place             ? written.place
                : written.text              ? written.text
                                            : written.name;
            if (line.to > (last ? *last : written.word).to) {
                parts.keep(Span { line.to, line.to });
            }
            const std::size_t column = parts.at() - line_start(src, parts.at()) + 1;
            parts.change(std::nullopt, print_decoration_look(now, column, indent));
        }
    }
    append(edits, parts.take());
    settle_edits(src, parsed.tree.comments, indent, edits);

    // The arrows that end at it go by its new name.
    if (!arrow && before.name && after.name && before.name != after.name) {
        for (const Span& end : v->second.decoration_ends) {
            if (src.substr(end.from, end.to - end.from) == *before.name) {
                edits.push_back({ end.from, end.to, *after.name });
            }
        }
    }
    return edits;
}

} // namespace dd::dsl::patching

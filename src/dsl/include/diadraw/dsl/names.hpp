#pragma once

// Names that tools make up for what the text writes: an element's id from its label (importers),
// a line's name from its label or its ends (importers, the inspector, and print, the patcher and
// the check's suggestion where a route needs one), and the ids reading the text back derives for
// the unnamed lines.

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/model/model.hpp"
#include "diadraw/model/operations.hpp"

namespace dd::dsl {

/// An identifier from `text`: accents folded (NFKD without combining marks), every run of other
/// characters one `_`, no `_` at either end, `n` before a leading digit, and `_` after a keyword;
/// `fallback` when nothing is left (empty when that is empty too).
std::string to_identifier(std::string_view text, std::string_view fallback = "node");

/// Whether `name`, an identifier, reads as the name of a `kind` in a view's text: not a word that
/// starts what follows a name there (a box's `around`, a legend's `below`).
[[nodiscard]] bool names_decoration(DecorationKind kind, std::string_view name);

/// Every name on the lines of `text`, which `parsed` was read from, that have an error, each part
/// of `shop.db` on its own. What is new does not take one of them: a line that has an error
/// because nothing has the name (`zed -> b`) would then be about it.
[[nodiscard]] NameSet names_on_error_lines(std::string_view text, const ParseResult& parsed);

/// `a_b`: the last names of a line's ends (a line's own name for an end on a line), for a name
/// made from them.
std::string ends_name(const Endpoint& source, const Endpoint& target);

/// The DSL's rules for naming the lines of one model: when a line needs a name (lines_between), a
/// name made from a label or the ends that nothing else has, the name print gives a line a route
/// needs a name for, and the ids reading the text back derives for the lines without one. They are
/// the language's rules, not the model's, so they live here rather than on Model. Not for use from
/// two threads at once.
class LineNamer {
public:
    /// `model` outlives the namer. `unique`, `lines_between`, `rederive_ids` and
    /// `name_routed_lines` read it afresh, so it may change between them; `routed` keeps the names
    /// it had taken when it first ran, so after that it must not change. No name it makes is one of
    /// `others` (names_on_error_lines).
    explicit LineNamer(const Model& model, NameSet others = { })
        : model_(model)
        , others_(std::move(others))
    {
    }
    explicit LineNamer(Model&&, NameSet = { }) = delete; // a temporary would dangle

    /// A line's name from `text` (to_identifier, else `fallback`, an identifier), with `2`, `3`,
    /// … after it while a line, an element, a kind (`kinds_in_use` when the caller worked them
    /// out, else the model's) or a name in `taken` has it.
    [[nodiscard]] std::string unique(std::string_view text, const NameSet* kinds_in_use = nullptr,
        const NameSet& taken = { }, std::string_view fallback = "line") const;
    /// The name print gives a line a route needs a name for: from at most four words of its
    /// label, else its ends (`a_b`), as `unique` makes it, and with a number after a word a reader
    /// would take for a statement's or a value (`true2`). Besides what `unique` sees, it does not
    /// take the last name of an element (which `on name` in its block would find), a style block's,
    /// or a name this namer gave before, which it keeps from then on.
    [[nodiscard]] std::string routed(const Relationship& line);
    /// How many lines a route by the ends of `line` finds: those from its source to its target,
    /// and two-way lines from its target to its source. More than one, and the line needs a name.
    [[nodiscard]] std::size_t lines_between(const Relationship& line) const;
    /// The renames that let every `route` and `connector` name its line: each unnamed line that a
    /// view's hint names, and whose ends another line joins too (as a route by its ends counts
    /// them), gets a name (`routed`); the other unnamed lines get the ids reading the text back
    /// derives once those are named. Empty when no line needs a name. Print and the patcher both
    /// name lines with it, so a patched text reads back as the model printed. So `print` writes
    /// such a model with these names, and reading its text back gives those ids, not the
    /// model's; a caller that keeps the model beside the text and must match them applies this
    /// first. When a line cannot take its name (something names it by an id no text derives),
    /// `print` gives the names alone, and the derived ids read back may differ from the model's.
    /// The same whatever this namer gave before: it names with a fresh one.
    [[nodiscard]] op::RenameRelationships name_routed_lines() const;
    /// The renames that give the lines in `names` (id → name; an empty name takes the line's
    /// away) their names, and every other unnamed line the id reading the text back derives once
    /// they have them (derived ids count the unnamed lines between the same ends declared
    /// before): old id → new, only those that change.
    [[nodiscard]] op::RenameRelationships rederive_ids(
        const std::map<std::string, std::string, std::less<>>& names) const;

private:
    /// The names `routed` may not take besides those `unique` sees, made on first use, with each
    /// name it gave.
    NameSet& reserved();

    const Model& model_;
    NameSet others_;
    std::optional<NameSet> reserved_;
};

} // namespace dd::dsl

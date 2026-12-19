#pragma once

// Names that tools make up for what the text writes: an element's id from its label (importers),
// a line's name from its label or its ends (importers, and print and the patcher where a route
// needs one), and the ids reading the text back derives for the unnamed lines.

#include <map>
#include <string>
#include <string_view>

#include "diadraw/model/model.hpp"
#include "diadraw/model/operations.hpp"

namespace dd::dsl {

/// An identifier from `text`: accents folded (NFKD without combining marks), every run of other
/// characters one `_`, no `_` at either end, `n` before a leading digit, and `_` after a keyword;
/// `fallback` when nothing is left (empty when that is empty too).
std::string to_identifier(std::string_view text, std::string_view fallback = "node");

/// `a_b`: the last names of a line's ends (a line's own name for an end on a line), for a name
/// made from them.
std::string ends_name(const Endpoint& source, const Endpoint& target);

/// A line's name from `text` (to_identifier, else `fallback`, an identifier), with `2`, `3`, …
/// after it while a line, an element, a kind (`kinds_in_use` when the caller worked them out, else
/// the model's) or a name in `taken` has it.
std::string unique_line_name(const Model& model, std::string_view text, const NameSet* kinds_in_use = nullptr,
                             const NameSet& taken = {}, std::string_view fallback = "line");
/// The names a line's name may not take besides those unique_line_name sees: the last name of an
/// element (which `on name` in its block would find) and a style block's.
NameSet taken_line_names(const Model& model);
/// The name print gives a line a route needs a name for: from at most four words of its label,
/// else its ends (`a_b`), as unique_line_name makes it, and with a number after a word a reader
/// would take for a statement's or a value (`true2`).
std::string routed_line_name(const Model& model, const Relationship& line, const NameSet& taken);

/// The renames that give the lines in `names` (id → name; an empty name takes the line's away)
/// their names, and every other unnamed line the id reading the text back derives once they have
/// them (derived ids count the unnamed lines between the same ends declared before): old id →
/// new, only those that change.
op::RenameRelationships rederive_relationship_ids(const Model& model,
                                                  const std::map<std::string, std::string, std::less<>>& names);

}  // namespace dd::dsl

#pragma once

// What the PlantUML and Structurizr importers share to read a cloud's icons as a built-in
// library's kinds (aws_import, gcp_import): a generated table of names, sorted by name in bytes,
// whose rows hold their strings in a pool (dd::PoolStr), looked up by name or by PlantUML macro;
// and the library's own name in a kind written before the importer knew the alias.

#include <algorithm>
#include <span>
#include <string>
#include <string_view>

#include "diadraw/model/model.hpp"

namespace dd::io::icon_kinds {

/// A row's name, as the tables are sorted by.
template <typename Row> [[nodiscard]] constexpr std::string_view name_of(const Row& row)
{
    return row.name.view();
}

/// The row named `name` in a table sorted by name, or null.
template <typename Row>
[[nodiscard]] const Row* find(std::span<const Row> rows, std::string_view name)
{
    const auto it = std::ranges::lower_bound(rows, name, { }, name_of<Row>);
    return it != rows.end() && name_of(*it) == name ? &*it : nullptr;
}

/// The row an icon macro names (`Lambda`, `$Lambda`), or its participant macro
/// (`LambdaParticipant`), which the sets define for every icon; null for none.
template <typename Row>
[[nodiscard]] const Row* find_macro(std::span<const Row> rows, std::string_view macro)
{
    if (macro.starts_with('$')) {
        macro.remove_prefix(1);
    }
    if (const Row* row = find(rows, macro)) {
        return row;
    }
    static constexpr std::string_view kParticipant = "Participant";
    if (!macro.ends_with(kParticipant)) {
        return nullptr;
    }
    return find(rows, macro.substr(0, macro.size() - kParticipant.size()));
}

/// `text` (a kind or a shape, `aws:lambda`) with the library's own name written with `alias`
/// instead; anything else is left as it is.
inline void realias(std::string& text, std::string_view library, std::string_view alias)
{
    if (!library_local(text, library).empty()) {
        text.replace(0, library.size(), alias);
    }
}

} // namespace dd::io::icon_kinds

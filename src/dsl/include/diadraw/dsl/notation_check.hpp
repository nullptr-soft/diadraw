#pragma once

// The notation check: warnings for an element, a line or a shape that is not of the notation a
// view is drawn in, such as a `uml:class` on a view of C4 containers. Off by default; the hosts
// run it on request (`diadraw check --lint`, the apps' Check Notation setting, the language
// server's `checkNotation`).
//
// A view's notation is inferred from what it draws: the one most of its boxes belong to (outlines
// left out), its `notation` statement's library breaking a tie. A view with no notation ahead of
// the others is not checked, nor is a sequence view. A kind of no library but C4's four (`note`,
// `process`, `database`, …) and a base shape belong to none, so they never warn and never count.

#include <string>
#include <string_view>
#include <vector>

#include "diadraw/dsl/parse.hpp"

namespace dd::dsl {

/// The notation check's warnings for `parsed` (the text it was parsed from is `source`), sorted by
/// position, placed in `source`. An element, a line and an element drawn as another library's
/// shape each get one warning, which names every view it is off in.
[[nodiscard]] std::vector<Diagnostic> notation_warnings(
    const ParseResult& parsed, std::string_view source);

/// Adds notation_warnings to `parsed.diagnostics`, keeping them sorted by position.
void add_notation_warnings(ParseResult& parsed, std::string_view source);

} // namespace dd::dsl

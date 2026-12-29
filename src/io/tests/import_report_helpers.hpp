#pragma once

// What the tests of the importers check an import's result with: whether the report dropped
// something, and the text it prints, which must read back. What builds their inputs and looks up
// what they wrote is in io_test_helpers.hpp and drawio_test_helpers.hpp.

#include <algorithm>
#include <string>
#include <string_view>

#include "diadraw/dsl/print.hpp"
#include "diadraw/io/builder.hpp"
#include "helpers.hpp"

namespace dd::test::import_report {

/// Whether the import reported something dropped whose message contains `words`.
[[nodiscard]] inline bool dropped(const io::ImportResult& r, std::string_view words)
{
    return std::ranges::any_of(r.report.dropped,
        [&](const io::ImportIssue& i) { return i.message.find(words) != std::string::npos; });
}

/// The import's text, which must read back without a diagnostic.
inline std::string printed(const io::ImportResult& r)
{
    std::string text = dsl::print(r.model);
    test::parse_clean(text);
    return text;
}

} // namespace dd::test::import_report

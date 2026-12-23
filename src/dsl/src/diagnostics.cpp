// Placing and merging diagnostics made after lowering (parse.hpp): the hosts' library checks and
// the notation check.

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <span>
#include <string_view>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/parse.hpp"

namespace dd::dsl {

void place_diagnostics(std::span<Diagnostic> diagnostics, std::string_view source)
{
    if (diagnostics.empty()) {
        return;
    }
    std::vector<std::size_t> starts { 0 };
    for (std::size_t i = 0; i < source.size(); ++i) {
        if (source[i] == '\n') {
            starts.push_back(i + 1);
        }
    }
    for (auto& d : diagnostics) {
        const std::size_t at = std::min<std::size_t>(d.span.from, source.size());
        const auto line = std::ranges::upper_bound(starts, at) - starts.begin(); // 1-based
        const std::size_t start = starts[static_cast<std::size_t>(line) - 1];
        d.line = static_cast<int>(line);
        d.column = static_cast<int>(utf16_length(source.substr(start, at - start))) + 1;
    }
}

void merge_diagnostics(ParseResult& parsed, std::vector<Diagnostic> more)
{
    if (more.empty()) {
        return;
    }
    auto& all = parsed.diagnostics;
    const auto middle = static_cast<std::ptrdiff_t>(all.size());
    all.insert(
        all.end(), std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
    std::ranges::inplace_merge(
        all, all.begin() + middle, { }, [](const Diagnostic& d) { return d.span.from; });
}

} // namespace dd::dsl

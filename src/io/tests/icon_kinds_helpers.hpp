#pragma once

// What the tests of the importers that read a vendor's icons as a library's kinds (gcp, aws) check
// an import with.

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/model.hpp"

namespace dd::test {

inline const Element& element(const Model& model, std::string_view id)
{
    const Element* e = model.elements.find(id);
    EXPECT_TRUE(e) << id;
    static const Element kNone;
    return e ? *e : kNone;
}

/// The values of the element's `category` fact.
inline std::vector<std::string> category(const Element& e)
{
    const Fact* f = find_fact(e.facts, "category");
    return f ? f->values : std::vector<std::string> { };
}

/// Whether the model uses the library `name`.
inline bool uses(const Model& m, std::string_view name)
{
    return m.libraries
        && std::ranges::any_of(*m.libraries, [&](const LibraryUse& u) { return u.name == name; });
}

/// Prints the import, parses it back, and returns what DiaDraw says about it, with any kind, shape
/// or fact the libraries do not have.
inline std::vector<std::string> round_trip(const Model& model)
{
    const std::string text = dsl::print(model);
    auto parsed = dsl::parse(text);
    std::vector<std::string> out;
    for (const auto& d : parsed.diagnostics) {
        out.push_back(d.message);
    }
    std::vector<LibraryUse> list
        = parsed.model.libraries ? *parsed.model.libraries : std::vector<LibraryUse> { };
    auto resolved = library::resolve_uses(list, { library::builtin_source() });
    for (const auto& u : resolved.unresolved) {
        out.push_back(u.message);
    }
    for (const auto& u : library::LibraryCheck(parsed.model, resolved.set).unknown_references()) {
        out.push_back(u.element + ": " + u.message());
    }
    return out;
}

} // namespace dd::test

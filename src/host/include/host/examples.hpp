#pragma once

// The sample documents (corpus/*.draw, compiled into the host library at configure time; the core
// does not carry them), which the MCP server offers by name. The web app's File › Examples reads
// the same files (src/apps/web/src/examples.ts).

#include <span>
#include <string_view>

namespace dd::host {

struct Example {
    std::string_view
        name; ///< the file name without `.draw`, such as "uml-01-class-library"; the menu label
    std::string_view source; ///< the document's text
};

/// Every example, sorted by name.
[[nodiscard]] std::span<const Example> examples();

/// The example called `name`, or nothing.
[[nodiscard]] const Example* find_example(std::string_view name);

} // namespace dd::host

#pragma once

// What the module's binding sources (bindings.cpp, session_bindings.cpp) share. Private to them.

#include <memory>
#include <string>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/model.hpp"

namespace dd::wasm::detail {

/// `{"error": message}` as JSON text, what a call returns when it fails.
[[nodiscard]] std::string error_json(const std::string& message);

/// Bundles the host loaded (draw.io stencil sets, a user's own libraries), next to the built-ins.
[[nodiscard]] std::vector<std::shared_ptr<const dd::Json>>& added_libraries();

/// Reads an imported file from the host's file system (setFileSystem), as it is when asked.
[[nodiscard]] dd::dsl::ImportReader disk_import_reader();

/// The libraries of a document at `path` ("" when unsaved): on disk when the host gave a file
/// system, otherwise the added and built-in ones.
[[nodiscard]] dd::library::Resolution resolve_libraries_for(
    const dd::Model& model, const std::string& path);

/// Export pages as JSON, in the shape pages_from_json reads.
[[nodiscard]] dd::Json pages_to_json(const std::vector<dd::io::DrawioPage>& pages);

} // namespace dd::wasm::detail

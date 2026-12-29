#pragma once

// Importers, a port of packages/import/src: each turns a foreign format into a model, with a
// report of what could not be carried over. Formats are added milestone by milestone.

#include <optional>
#include <string>
#include <string_view>

#include "diadraw/io/bpmn.hpp"
#include "diadraw/io/builder.hpp"
#include "diadraw/io/cmmn.hpp"
#include "diadraw/io/dmn.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/io/structurizr.hpp"

namespace dd::io {

enum class Format { Mermaid, PlantUml, Structurizr, Drawio, Bpmn, Dmn, Cmmn };

/// Guesses the format from the file name, then from the content.
std::optional<Format> detect_format(std::string_view file_name, std::string_view text);

/// A Mermaid diagram, by its header: a flowchart (`flowchart` / `graph`: nodes and shapes, links
/// with labels, chains and `&`, subgraphs as `group` elements with their own direction (`layout
/// of`), the chart's direction), a sequence diagram (a scenario in a sequence view), a class or
/// state diagram (the uml library's kinds), an ER diagram (the er library's), a C4 diagram (read as
/// the PlantUML import reads C4-PlantUML), a mindmap, a requirement diagram or an architecture
/// diagram. Charts and the other types are refused in the report; styling and interaction are
/// reported.
ImportResult import_mermaid(std::string_view source);

struct ImportOptions {
    /// draw.io: positions, stencil artwork.
    DrawioOptions drawio;
    /// BPMN: keep the diagram interchange geometry.
    BpmnOptions bpmn;
    /// Keep positions where the format has them (Structurizr workspace JSON, DMN's and CMMN's
    /// diagram interchange; draw.io and BPMN have their own switches above).
    bool keep_geometry = true;
    /// The file being imported, for resolving relative includes.
    std::optional<std::string> file_name;
    /// Reads local includes (Structurizr and PlantUML); none when unset.
    IncludeResolver resolve;
};

/// Imports a file's contents (text, or raw bytes for draw.io PNGs) in a format this core supports
/// so far; others are refused, and so is a diagram nested deeper than DiaDraw text can be
/// (`dsl::kMaxNesting`).
Result<ImportResult> import_diagram(
    std::string_view data, Format format, const ImportOptions& options = { });

} // namespace dd::io

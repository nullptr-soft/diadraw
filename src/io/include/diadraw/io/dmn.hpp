#pragma once

// DMN import: decision requirements diagrams.

#include <string_view>

#include "diadraw/io/builder.hpp"

namespace dd::io {

/// Imports DMN 1.1 to 1.5 XML: the decision requirements graph (decisions, business knowledge
/// models, decision services, input data, knowledge sources, text annotations and groups, and the
/// information, knowledge and authority requirements and associations between them), each as one
/// of the `dmn` library's kinds. Each DMNDI diagram (or, in a DMN 1.1 file, Camunda's `biodi`
/// bounds) becomes a fixed view; without any, one view is laid out. `keep_geometry` false lays out
/// one view whatever the file holds. Decision logic (decision tables, boxed expressions) is not
/// drawn, and is reported.
ImportResult import_dmn(std::string_view xml, bool keep_geometry = true);

}  // namespace dd::io

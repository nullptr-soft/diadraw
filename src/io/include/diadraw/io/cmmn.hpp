#pragma once

// CMMN import: case plan models.

#include <string_view>

#include "diadraw/io/builder.hpp"

namespace dd::io {

/// Imports CMMN 1.1 XML: each case's plan model with its stages, plan fragments, tasks,
/// milestones, event listeners and discretionary items (from planning tables), its case file
/// items, the entry and exit criteria of its sentries and the on parts that trigger them, and text
/// annotations, each as one of the `cmmn` library's kinds. What CMMN draws as a decorator (a
/// required, repetition or manual activation rule, auto-complete), being discretionary and a human
/// task's blocking are their facts. Each CMMNDI diagram becomes a fixed view; without any, one
/// view is laid out. `keep_geometry` false lays out one view whatever the file holds. What is not
/// imported is reported.
ImportResult import_cmmn(std::string_view xml, bool keep_geometry = true);

}  // namespace dd::io

#pragma once

// Helpers the Document tests share.

#include <gtest/gtest.h>

#include <optional>
#include <string>

#include "diadraw/dsl/patch.hpp"
#include "host/document.hpp"

namespace dd::host::test {

/// Applies a change as a shell applies it to its text view, and hands the text back to the
/// document as typing would, to check the change and the session agree.
inline std::string applied(Document& doc, const std::string& before, const Result<std::optional<Change>>& change) {
  EXPECT_TRUE(change.ok()) << (change.ok() ? "" : change.error().message);
  if (!change.ok() || !*change) return before;
  std::string after = dsl::apply_edits(before, (*change)->edits);
  EXPECT_EQ(after, doc.text());
  doc.set_text(after);
  doc.refresh();
  return after;
}

}  // namespace dd::host::test

#pragma once

// Helpers the Document tests share.

#include <gtest/gtest.h>

#include <algorithm>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/dsl/patch.hpp"
#include "host/document.hpp"

namespace dd::host::test {

/// Applies a change as a shell applies it to its text view, and hands the text back to the
/// document as typing would, to check the change and the session agree.
inline std::string applied(
    Document& doc, const std::string& before, const Result<std::optional<Change>>& change)
{
    EXPECT_TRUE(change.ok()) << (change.ok() ? "" : change.error().message);
    if (!change.ok() || !*change) {
        return before;
    }
    std::string after = dsl::apply_edits(before, (*change)->edits);
    EXPECT_EQ(after, doc.text());
    doc.set_text(after);
    doc.refresh();
    return after;
}

/// What Add offers under one library's group (`UML`, `C4`): its entries in order, and each section
/// once, in the order its first entry comes.
struct AddGroup {
    std::vector<const AddChoice*> entries;
    std::vector<std::string> sections;
    /// Whether its entries come together, with no other group's between them.
    bool together = false;
    /// The group just before it, if any; empty when the built-in kinds come before it.
    std::string previous;
};

inline AddGroup add_group(std::string_view group)
{
    const auto& all = add_choices();
    AddGroup out;
    auto first = std::ranges::find(all, group, &AddChoice::group);
    if (first == all.end()) {
        return out;
    }
    if (first != all.begin()) {
        out.previous = std::prev(first)->group;
    }
    auto last
        = std::find_if(first, all.end(), [&](const AddChoice& c) { return c.group != group; });
    out.together
        = std::none_of(last, all.end(), [&](const AddChoice& c) { return c.group == group; });
    for (auto it = first; it != last; ++it) {
        out.entries.push_back(&*it);
        if (out.sections.empty() || out.sections.back() != it->section) {
            out.sections.push_back(it->section);
        }
    }
    return out;
}

/// The values of a group's entries (`er:entity`, …).
inline std::vector<std::string> add_values(const AddGroup& group)
{
    std::vector<std::string> out;
    for (const auto* c : group.entries) {
        out.push_back(c->value);
    }
    return out;
}

} // namespace dd::host::test

#pragma once

// What the host tests that edit a document share: a session opened as the apps open one, and an
// update applied as an editor applies it to its text.

#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "diadraw/base/result.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "host/diagram.hpp"

namespace dd::host::test {

/// An editing session on `text` as the web app's WebAssembly session opens one: with the libraries
/// its library imports name, for `file`.
inline editor::Session session_for(std::string text, const std::string& file = "test.draw")
{
    editor::Session session(std::move(text),
        [file](const Model& model) { return resolve_for_model(model, file).set.renderer(); });
    session.set_parse_options([file](const Model& model) {
        return library::parse_options(
            std::make_shared<const library::LibrarySet>(resolve_for_model(model, file).set));
    });
    return session;
}

/// The view a newly opened document shows: its first, or the implied one.
inline std::string first_view(const editor::Session& session)
{
    return with_default_view(session.model()).views.keys().front();
}

/// `before` with `update`'s edits applied, as an editor applies them to its text; checks that the
/// session's text agrees. `before` itself when the update failed.
inline std::string applied(const std::string& before, const editor::Session& session,
    const Result<dsl::SourceUpdate>& update)
{
    EXPECT_TRUE(update.ok()) << (update.ok() ? "" : update.error().message);
    if (!update.ok()) {
        return before;
    }
    std::string after = dsl::apply_edits(before, update->edits);
    EXPECT_EQ(after, session.source());
    return after;
}

/// Whether `session`'s text reads without a diagnostic.
inline ::testing::AssertionResult reads_cleanly(const editor::Session& session)
{
    const auto& diagnostics = session.parsed().diagnostics;
    if (diagnostics.empty()) {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure() << diagnostics.front().message << "\n" << session.source();
}

} // namespace dd::host::test

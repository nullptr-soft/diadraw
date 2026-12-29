#pragma once

// The DiaDraw language server, independent of any transport: JSON-RPC messages go in through
// `handle`, and replies and notifications (diagnostics) come out through the `Send` callback.
// `diadraw lsp` wraps it in stdio framing; the WebAssembly module hands it to JavaScript, where
// the VS Code extension runs it. Diagnostics (syntax, missing libraries, unknown library shapes,
// and the notation check when the client asks for it), outline, go to definition, hover and
// completion. Positions are LSP's: lines and UTF-16 units.

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/library/disk.hpp"
#include "diadraw/lsp/features.hpp"

namespace dd::lsp {

/// The libraries a document can use: what it resolved to, and what completion offers.
struct DocumentLibraries {
    library::Resolution resolution;
    std::vector<LibraryContext::Available> available;
};

/// Resolves a document's libraries; `path` is its file, nullopt for unsaved documents.
using LibraryResolver = std::function<DocumentLibraries(
    const std::vector<LibraryUse>& uses, const std::optional<std::string>& path)>;

/// The built-in libraries and `extra` sources (libraries the host loaded), without any disk.
LibraryResolver memory_resolver(std::vector<library::LibrarySource> extra = { });

/// Libraries on disk: the lockfile next to the document, `extra` sources, the cache, the built-in
/// libraries and draw.io's stencil sets. Unsaved documents resolve as if they were in
/// `fallback_dir`.
LibraryResolver disk_resolver(std::shared_ptr<const library::DiskLibraries> disk,
    std::vector<library::LibrarySource> extra = { }, std::string fallback_dir = "");

/// The file a `file://` URI names; nullopt for other schemes (unsaved documents).
std::optional<std::string> path_of_uri(const std::string& uri);

class Server {
public:
    using Send = std::function<void(const Json& message)>;

    /// `imports` reads the files the documents' `import` lines name; without one, an import is an
    /// error.
    explicit Server(
        Send send, LibraryResolver libraries = memory_resolver(), dsl::ImportReader imports = { });

    /// Handles one JSON-RPC request or notification.
    void handle(const Json& message);

    /// True once `shutdown` was requested.
    [[nodiscard]] bool shutting_down() const { return shutdown_; }
    /// Set once `exit` arrived: 0 after `shutdown`, 1 otherwise (as LSP asks).
    /// How many times it parsed a document's text: once per open or change, which tests guard.
    [[nodiscard]] std::size_t parse_count() const { return parses_; }
    [[nodiscard]] std::optional<int> exit_code() const { return exit_code_; }

private:
    /// A set of library imports, resolved.
    struct Libraries {
        LibraryContext context;
        std::vector<library::UnresolvedLibrary> unresolved;
        /// What the text is parsed with for its libraries on disk (library::parse_options).
        std::optional<dsl::ParseOptions> options;
    };
    struct Document {
        std::string text;
        int version = 0;
        dsl::ParseResult parsed;
        /// The libraries of the text's library imports and its imports' (library_uses_key).
        std::string library_key;
        std::shared_ptr<const Libraries> libraries;
        /// The libraries of each set of library imports the last parse asked for: the text's own
        /// and each imported file's, resolved once and not again at every edit.
        std::map<std::string, std::shared_ptr<const Libraries>, std::less<>> by_uses;
    };

    void respond(const Json& id, Json result);
    void respond_error(const Json& id, int code, const std::string& message);
    void notify(const std::string& method, Json params);
    void update_libraries(Document& doc, const std::string& uri);
    void update_libraries(
        Document& doc, const std::string& uri, const std::optional<std::vector<LibraryUse>>& uses);
    /// Parses the text, with its libraries once they are resolved (update_libraries).
    void parse(Document& doc, const std::string& uri);
    void publish(const std::string& uri, Document& doc);

    Send send_;
    LibraryResolver libraries_;
    dsl::ImportReader imports_;
    std::map<std::string, Document, std::less<>> documents_;
    bool shutdown_ = false;
    /// The client takes a completion list's `itemDefaults.editRange` (LSP 3.17): the range every
    /// item replaces is sent once, not with each item.
    bool completion_edit_range_ = false;
    /// Whether diagnostics include the notation check's warnings (dsl::notation_warnings): the
    /// client's `checkNotation` setting, in `initializationOptions` or a `diadraw` configuration.
    bool check_notation_ = false;
    /// Reads `checkNotation` from `options`, if it says it; true when the setting changed.
    bool read_check_notation(const Json* options);
    std::optional<int> exit_code_;
    std::size_t parses_ = 0;
};

} // namespace dd::lsp

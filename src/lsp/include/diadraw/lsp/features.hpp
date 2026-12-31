#pragma once

// Language features over source text and byte offsets, a port of
// packages/language-server/src/features.ts. The server adapts them to LSP positions.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/complete/complete.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/library/library.hpp"

namespace dd::lsp {

struct Symbol {
    std::string name;
    std::string detail;
    std::string kind; ///< `element`, `scenario`, `view`, `group` or `model`
    dsl::Span range;
    dsl::Span selection;
    std::vector<Symbol> children;
};

/// An outline: the model block with elements nested under their parents, then the views.
std::vector<Symbol> document_symbols(const dsl::ParseResult& result);

struct Reference {
    std::string ref;
    dsl::Span span;
};
/// The dotted reference under the cursor and its span.
std::optional<Reference> reference_at(std::string_view text, std::size_t offset);

/// Resolves a reference like the DSL does: innermost scope first, then outwards.
const Element* resolve_reference(
    const dsl::ParseResult& result, const std::string& ref, std::size_t offset);

/// Where what the name at `offset` refers to is declared, or nothing. On a dotted name, the part
/// the cursor is on decides.
std::optional<dsl::Span> definition(
    std::string_view text, std::size_t offset, const dsl::ParseResult& result);

struct Hover {
    std::string markdown;
    dsl::Span span;
};
/// What to show for the name at `offset`: the element, scenario or line it refers to, in Markdown.
std::optional<Hover> hover(
    std::string_view text, std::size_t offset, const dsl::ParseResult& result);

struct Completion {
    std::string label;
    std::string kind; ///< `keyword`, `element`, `line`, `kind`, `value`, `property` or `snippet`
    std::optional<std::string> detail;
    /// Text to insert instead of the label (LSP snippet syntax for `snippet`).
    std::optional<std::string> insert_text;
    /// What the editor matches the typed word against instead of the label: the label in the old
    /// spelling that was typed (`uml.class`, which the item turns into `uml:class`).
    std::optional<std::string> filter_text;
    /// The word the item replaces (UTF-8 bytes); the same for every item of one request.
    dsl::Span replace { };
};

/// What completion knows about libraries: the ones the document uses, and the installable ones.
using LibraryContext = complete::Libraries;

/// The completion engine's items (dd::complete::complete), as the language server sends them.
std::vector<Completion> completions(std::string_view text, std::size_t offset,
    const dsl::ParseResult& result, const LibraryContext* libraries = nullptr);

} // namespace dd::lsp

#pragma once

// Completion: what fits at a place in DiaDraw source, ranked, with the text each item replaces.
// One engine for every editor: the language server (VS Code) and the web app through the
// WebAssembly module. See docs/decisions/one-completion-engine-for-every-editor.md.
//
// The engine parses the text up to the word being completed to find where the cursor is (which
// block, which statement, which part of it), and reads the whole document's model for the names
// it offers. It works in text that does not parse: the text being typed rarely does.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/library/library.hpp"

namespace dd::complete {

enum class ItemKind : std::uint8_t {
    Keyword,
    Element,
    Line, ///< a named relationship
    Scenario,
    Kind,
    RelationshipKind,
    Shape,
    Theme,
    Notation,
    Library, ///< a library to `import`, or a library's alias (`aws:`) that opens its names
    StyleKey,
    Value, ///< a value from a fixed list: a style value, a fact's value, an algorithm, …
    Fact, ///< a fact the kind declares (`trigger`)
    Tag,
    Snippet, ///< a library's fragment, in LSP snippet syntax
};

/// The kind as a lowercase word (`keyword`, `relationship-kind`, …), for JSON.
[[nodiscard]] std::string_view kind_name(ItemKind kind);

struct Item {
    /// What the list shows: `uml:class`, `web`, `left of`.
    std::string label;
    ItemKind kind = ItemKind::Keyword;
    /// One line beside the label: `container — Web app`; empty when there is nothing to say.
    std::string detail;
    /// What replaces Result::replace when it is not the label (empty); a snippet's fields are
    /// `${1:name}`.
    std::string insert;
    /// What an editor that filters the items itself should match the typed word against, when it
    /// is not the label (empty): the label in the old spelling that was typed, `uml.class` for
    /// `uml:class` after `uml.cl`.
    std::string filter;
    bool snippet = false;
    /// The bytes of `label` the typed word matched, for drawing them in bold.
    std::vector<dsl::Span> matched;
};

struct Result {
    /// The word being completed (UTF-8 bytes): what an accepted item's `insert` replaces. It runs
    /// past the cursor to the end of the word.
    dsl::Span replace;
    /// The items that match what is typed before the cursor, best first.
    std::vector<Item> items;
};

/// What the engine knows about libraries: the document's, resolved, and the installable ones for
/// `import "…"`. Make it when the libraries are resolved and keep it: it reads the set's palette
/// once (without its drawings), rather than on every keystroke.
struct Libraries {
    struct Available {
        std::string name;
        std::string version;
        std::optional<std::string> description;
    };
    /// Takes from the libraries what completion lists, once, since it is asked at every key.
    explicit Libraries(library::LibrarySet libraries, std::vector<Available> installable = { });

    /// The set the palette below is read from, once: make a new Libraries for another set rather
    /// than change this one.
    library::LibrarySet set;
    std::vector<Available> available;
    /// `set.palette()` without the drawings, and the items of it an element can be declared as.
    std::vector<library::PaletteItem> palette;
    std::vector<library::PaletteItem> kind_items;
};

/// The built-in libraries, as `Libraries::available` lists them.
[[nodiscard]] std::vector<Libraries::Available> builtin_available();

/// An item's snippet as plain text, for an editor without snippets: each field's default
/// (`${1:name}` writes `name`), and the range of the first field in it (from == to for `$1`, or the
/// end of the text when there is no field), which the editor selects.
struct Expanded {
    std::string text;
    dsl::Span first;
};

/// Turns snippet text into plain text, with the range of its first field.
[[nodiscard]] Expanded expand_snippet(std::string_view snippet);

/// The items that fit at `offset` (a byte offset) in `text`. `parsed` is `dsl::parse(text)`, which
/// the caller usually has already; `libraries` are the document's, when it has any. Its tree says
/// which statements the engine can leave out of its own parse, so a parse of another text gives
/// wrong items (one of another length is noticed and not used).
[[nodiscard]] Result complete(std::string_view text, std::size_t offset,
    const dsl::ParseResult& parsed, const Libraries* libraries = nullptr);

/// The same with the parse of an older text, `parsed_text`, as an editor has while the person types
/// (it parses after a pause): the statements before the first change are read from its tree, and
/// the names from its model, so the text is not parsed again on every keystroke.
[[nodiscard]] Result complete(std::string_view text, std::size_t offset,
    const dsl::ParseResult& parsed, std::string_view parsed_text,
    const Libraries* libraries = nullptr);

/// The overload above when it reads the parse of `parsed_text`: the two texts differ within one
/// line, after its first word's start. A line break changed may be a new declaration, and a
/// line's indentation changed may join it to the statement above or split it off, and then it
/// gives nothing (the overload parses `text` itself), so a caller can try another parse first.
[[nodiscard]] std::optional<Result> complete_reading(std::string_view text, std::size_t offset,
    const dsl::ParseResult& parsed, std::string_view parsed_text,
    const Libraries* libraries = nullptr);

/// The same, parsing `text` itself.
[[nodiscard]] Result complete(
    std::string_view text, std::size_t offset, const Libraries* libraries = nullptr);

} // namespace dd::complete

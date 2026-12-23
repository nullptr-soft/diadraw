#pragma once

// Internals of the Mermaid importer: the document as the diagram readers see it, and one reader
// per diagram type. mermaid.cpp reads what every type shares (front matter, `%%{init}%%`
// directives, `%%` comments, the header) and hands the rest to the type's reader.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "../plantuml/plantuml.hpp"
#include "diadraw/io/builder.hpp"

namespace dd::io::mermaid {

using plantuml::SourceLine;

/// A Mermaid diagram after its header.
struct Doc {
    /// The header's first word as written: `flowchart`, `sequenceDiagram`, `C4Context`, …
    std::string type;
    /// The rest of the header line (a flowchart's direction).
    std::string header_rest;
    int header_line = 0;
    /// The lines after the header: trimmed, without comments, directives and blank lines, each
    /// with its line in the source.
    std::vector<SourceLine> lines;
    /// How far each of `lines` was indented, in characters (a mindmap's nesting).
    std::vector<std::size_t> indents;
    /// The front matter's `title:`.
    std::optional<std::string> title;
};

/// The header's first word when the first line that is not front matter, a directive, a comment
/// or blank starts a Mermaid diagram; nullopt otherwise.
[[nodiscard]] std::optional<std::string> header_type(std::string_view source);

/// A label as Mermaid writes it: quotes and backquotes (a Markdown string) off, `<br>` a line
/// break, other HTML tags and entities as plain text.
[[nodiscard]] std::string label_text(std::string_view text);

/// `TB`, `TD`, `BT`, `LR` or `RL` as a direction.
[[nodiscard]] std::optional<Direction> direction_of(std::string_view word);

/// Reports a statement that styles or links an element (`classDef`, `style`, `click`, …) and
/// returns true, or returns false for any other line.
bool styling(ModelBuilder& b, const SourceLine& line, std::string_view type);

// The diagram readers: each adds what it reads and one view to the builder.
void read_flowchart(const Doc& doc, ModelBuilder& b);
void read_sequence(const Doc& doc, ModelBuilder& b);
void read_class(const Doc& doc, ModelBuilder& b);
void read_state(const Doc& doc, ModelBuilder& b);
void read_er(const Doc& doc, ModelBuilder& b);
void read_c4(const Doc& doc, ModelBuilder& b);
void read_mindmap(const Doc& doc, ModelBuilder& b);
void read_requirement(const Doc& doc, ModelBuilder& b);
void read_architecture(const Doc& doc, ModelBuilder& b);

} // namespace dd::io::mermaid

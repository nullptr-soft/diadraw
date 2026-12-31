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

/// Reads one Mermaid diagram into a builder: a read_* member per diagram type, each adding what
/// it reads and one view.
struct Reader {
    const Doc& doc;
    ModelBuilder& b;

    /// Reads `flowchart` and `graph`: nodes, links, subgraphs and the looks they are given.
    void read_flowchart();
    /// Reads `sequenceDiagram` as a scenario: participants, messages, notes and frames.
    void read_sequence();
    /// Reads `classDiagram` with the PlantUML importer's reader, whose language is close.
    void read_class();
    /// Reads `stateDiagram`, also with the PlantUML importer's reader.
    void read_state();
    /// Reads `erDiagram`: entities, their attributes and the relationships with their
    /// multiplicities.
    void read_er();
    /// Reads the C4 diagrams, whose macros are C4-PlantUML's, with that importer's reader.
    void read_c4();
    /// Reads `mindmap`: a tree by how far each line is indented.
    void read_mindmap();
    /// Reads `requirementDiagram`: requirements, elements and the lines between them.
    void read_requirement();
    /// Reads `architecture-beta`: groups, services, junctions and edges with their sides.
    void read_architecture();

    /// Reports a statement that styles or links an element (`classDef`, `style`, `click`, …) and
    /// returns true, or returns false for any other line.
    bool styling(const SourceLine& line, std::string_view type);
    /// Runs a PlantUML parser on rewritten lines and adds its view, as the PlantUML import does.
    void run_plantuml(const std::vector<SourceLine>& lines, const std::string& type,
        const std::vector<std::string>& libraries, Direction direction, bool c4_dynamic,
        void (*parse)(plantuml::Parser&));
};

} // namespace dd::io::mermaid

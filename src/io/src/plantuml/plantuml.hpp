#pragma once

// Internals of the PlantUML importer (a port of packages/import/src/plantuml): the preprocessor,
// the context the diagram parsers share, and the shared statement and arrow parsing.

#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/base/js_regex.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/io/builder.hpp"
#include "diadraw/io/plantuml.hpp"

namespace dd::io::plantuml {

struct SourceLine {
    std::string text;
    /// 1-based line in the source file (for included or generated text, the line that caused it).
    int line = 0;
};

struct PreprocessIssue {
    int line = 0;
    std::string message;
};

struct PreprocessResult {
    std::vector<SourceLine> lines;
    std::vector<PreprocessIssue> issues;
    /// Stdlib libraries in use, in the order first seen: `C4` and icon sets such as `aws`.
    std::vector<std::string> libraries;
    /// The includes that named one of those icon sets (`<aws/Messaging/AmazonSNS/topic/topic>`), as
    /// written, each at the line of its first include, in order.
    std::vector<SourceLine> library_includes;
    std::vector<std::string> unresolved;
    /// Whether it includes C4_Dynamic: its relationships are the numbered steps of one interaction.
    bool c4_dynamic = false;
};

/// Runs PlantUML's preprocessor as far as an import needs: comments, includes, variables and
/// macros. What it does not run is in the issues.
PreprocessResult preprocess(std::string_view source, const PlantUmlOptions& options);

/// Splits call arguments on top-level commas, keeping quoted strings and nested calls whole.
std::vector<std::string> split_args(std::string_view text);

using Counts = std::vector<std::pair<std::string, double>>;
/// The count of a key, added at zero the first time.
inline double& count(Counts& counts, const std::string& key)
{
    for (auto& [k, v] : counts) {
        if (k == key) {
            return v;
        }
    }
    return counts.emplace_back(key, 0).second;
}

/// Where PlantUML's `note left|right|top|bottom|over of x` puts the note beside x; on its right
/// when it does not say.
[[nodiscard]] Placement note_placement(std::string_view side);

/// The parser of one PlantUML diagram: the lines it reads, what it has read so far, and a
/// parse_* member for each diagram type.
struct Parser {
    ModelBuilder& b;
    const std::vector<SourceLine>& lines;
    const std::vector<std::string>& libraries;
    /// The includes that named an icon set, as written, in order
    /// (PreprocessResult::library_includes).
    const std::vector<SourceLine>& library_includes;
    std::string prefix;
    /// The diagram type, for the constructs in the report.
    std::string type;
    Counts& stats;
    Counts& unknown_styles;
    Direction direction = Direction::Down;
    std::optional<std::string> title;
    std::vector<LayoutHint> hints { };
    /// Elements to show, in order (sequence participants), when the diagram lists them.
    std::vector<std::string> include { };
    std::optional<std::vector<SequenceItem>> sequence { };
    bool autonumber = false;
    /// Elements hidden with `hide`/`remove`.
    std::set<std::string, std::less<>> hidden { };
    /// A C4_Dynamic diagram: its relationships are written as the steps of `sequence`.
    bool c4_dynamic = false;
    /// The view's notes and texts (ViewInit::decorations: references by builder key).
    std::vector<Decoration> decorations { };

    /// Builder key for a diagram-local name (diagrams in one file do not share elements).
    [[nodiscard]] std::string key(std::string_view name) const
    {
        return prefix + std::string(name);
    }
    /// Reports a construct that was not imported.
    void drop(int line, const std::string& construct,
        const std::optional<std::string>& detail = std::nullopt);
    /// Counts an element created implicitly (named by a relationship but never declared).
    void implicit() { ++count(stats, "implicit"); }
    /// Counts a styling statement kept only as passthrough.
    void style(int line, const std::string& what);
    /// Whether the diagram uses this stdlib library.
    [[nodiscard]] bool has_library(std::string_view name) const;

    /// Adds the view of what this parser read (its included elements less the hidden ones, its
    /// hints, steps and direction), named `name`; false, adding none, when it has nothing to show.
    [[nodiscard]] bool add_view(const std::string& name);
    /// The shape for an icon-library macro (`Lambda(…)`).
    [[nodiscard]] std::string icon_shape(std::string_view icon);
    /// Statements every diagram type shares: how many lines were consumed (0 when not one).
    [[nodiscard]] std::size_t common(std::size_t i);

    // The diagram parsers: each reads `lines` as a diagram of its type into `b`.
    /// Class, object, component, deployment, use case and state diagrams, which share one syntax.
    void parse_structural();
    /// Sequence diagrams.
    void parse_sequence();
    /// Activity diagrams in the newer syntax (`:step;`, `if`, `while`).
    void parse_activity();
    /// Activity diagrams in the older syntax, drawn with arrows between steps.
    void parse_legacy_activity();
    /// Diagrams written with the macros of C4-PlantUML.
    void parse_c4();
    /// Mind maps and work breakdowns, which are trees by the marks a line starts with.
    void parse_tree();
};

// ── common.ts ──────────────────────────────────────────────────────────────────────────────────

/// The text without the spaces around it, and without its quotes, single or double.
std::string unquote(std::string_view s);
/// PlantUML text escapes and creole markup to plain text.
std::string plain_label(std::string_view text);
/// Makes an element the uml library's kind `id` (`uml:class`), with the library's `import`; the
/// kind draws it, so its shape goes.
void make_uml_element(ModelBuilder& b, ElementInit& init, std::string_view id);
/// Strips `'` line comments and `/' … '/` block comments.
std::string strip_comments(std::string_view source);

struct Block {
    /// `uml`, `mindmap`, `wbs`, `gantt`, `json`, …
    std::string kind;
    std::optional<std::string> name;
    /// Lines between the markers, with blank lines in place of the markers (line numbers hold).
    std::string source;
    int line = 1;
};
/// The diagrams of a file, each between its `@start` and `@end`. A file without those is one `uml`
/// diagram.
std::vector<Block> split_blocks(std::string_view source);

/// Guesses the diagram type of a `@startuml` block, as PlantUML does from its content.
std::string detect_type(
    const std::vector<SourceLine>& lines, const std::vector<std::string>& libraries);

struct KeywordSpec {
    std::string kind;
    std::optional<std::string> shape;
};
/// Element kinds for PlantUML element keywords (component, deployment and use case diagrams).
const std::vector<std::pair<std::string, KeywordSpec>>& element_keywords();
/// The entry of a keyword, or nullptr.
const KeywordSpec* element_keyword(std::string_view keyword);

struct Arrow {
    bool dashed = false;
    /// Head at the left end (`<`, `<|`, `*`, `o`, …) and at the right end.
    std::string left;
    std::string right;
    /// Direction word inside the arrow (`-up->`, `-l->`): `up`, `down`, `left` or `right`.
    std::optional<std::string> direction;
    bool hidden = false;
};
/// An arrow like `<|--`, `*-->`, `..>`, `-up->`, `-[#red,dashed]->`, `--(`.
const js::Regex& arrow_regex();
/// Reads what arrow_regex matched.
Arrow parse_arrow(const js::Match& m);

struct HeadStyle {
    std::string arrow;
    std::optional<std::string> fill;
};
/// How an arrowhead of PlantUML is drawn, or nothing for an end without one. One it does not know
/// is an open arrow.
std::optional<HeadStyle> head_style(std::string_view head);

/// The pin hint an arrow direction asks for (`a -down-> b` puts b below a).
std::optional<LayoutHint> direction_hint(
    const ElementId& from, const ElementId& to, const std::optional<std::string>& direction);

/// A short name for an unsupported line, for the report's counts.
std::string unsupported_construct(std::string_view t);

/// `s.trim()` as a string.
inline std::string trim(std::string_view s) { return std::string(js_trim(s)); }
/// `t.split(/\s/)[0]`.
std::string first_word(std::string_view t);
/// `s.slice(0, n)` in UTF-16 code units.
std::string utf16_prefix(std::string_view s, std::size_t n);
/// `s.split(',')`, untrimmed.
std::vector<std::string> split(std::string_view s, char sep);

} // namespace dd::io::plantuml

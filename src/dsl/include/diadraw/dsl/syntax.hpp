#pragma once

// The DiaDraw syntax tree: a hand-written replacement for the Lezer grammar in
// packages/dsl/src/diadraw.grammar.
//
// Node types carry the grammar's names, and the tree has the same shape as Lezer's (keywords and
// punctuation are leaf children, `Name` wraps an `Identifier`, …), so lowering reads it the same
// way. Offsets are UTF-8 byte offsets into the source. Comments are kept in `Tree::comments`;
// together with the source text the tree is lossless.
//
// Keywords are contextual: `layout`, `order`, `left`… are names wherever an identifier fits.
// Where both readings fit, the parser tries the keyword reading first, as the grammar's dynamic
// precedence does.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dd::dsl {

enum class NodeType : std::uint8_t {
    // Leaves
    Identifier,
    String,
    Number,
    Keyword, ///< A contextual keyword; its text says which.
    Punct, ///< `{ } = . , * # -> --> <-> ->>`
    Error, ///< Skipped or missing input (Lezer's ⚠ node).
    // Structure
    Document,
    UseDecl, ///< `use "uml"`: the old spelling of a library's `import`, read for its error
    ModelBlock,
    ModelBody,
    ElementDecl,
    Relationship,
    Arrow,
    Group,
    Port,
    PortSide,
    Classifier,
    Shape,
    Tag,
    Description,
    StyleProp,
    Prop,
    Name,
    ElementKind,
    Label,
    QualifiedName,
    ViewBlock,
    ViewBody,
    Include,
    Exclude,
    Wildcard,
    LayoutStmt,
    Algorithm,
    DirectionOption,
    Direction,
    SpacingOption,
    Pin,
    Size,
    Coord,
    Route,
    Exit,
    Entry,
    Placement,
    Align,
    Axis,
    Order,
    Scenario, ///< `login = scenario "Log in" { … }` in the model
    SeqBody,
    Message,
    MessageArrow,
    Activate,
    Deactivate,
    SeqNote,
    NoteOver,
    NoteSide,
    Divider,
    Delay,
    Ref,
    Autonumber,
    Frame,
    Else,
    FrameKind,
    // Styles and themes
    ThemeDecl, ///< `theme dark` (or `theme alias:name`), top level or in a view
    StyleBlock, ///< `style selector { … }`
    StyleSelector, ///< `*`, a kind, `relationship`, each with an optional `tag "…"`
    StyleBody,
    StyleDecl, ///< `key value`
    ThemeDef, ///< `theme name extends base { … }`
    ThemeBase, ///< `extends base`
    ThemeBody,
    ThemeNode, ///< `node kind { … }` in a theme, the old spelling of a `style` rule (an error)
    // View decorations
    ViewNote,
    ViewText,
    ViewBox,
    Around,
    // Size and rotation
    Resize, ///< `size a 160, 80` in a view
    Rotate, ///< `rotate a 30` in a view
    // Added later, at the end so the other values keep their numbers
    RouteIndex, ///< `#2` after `route a -> b`: no longer a line, read so that the error can say so
    /// `container tag "x"` or `tag "x"` in `include`/`exclude`: elements by kind and tag
    ViewSelector,
    KindDef, ///< `kind state = process { shape rounded … }`: a kind the document declares
    KindBase, ///< `= process`: the kind a declared kind is a kind of
    KindBody, ///< its `shape` and style keys
    Member, ///< `attribute "id: UUID"`: a line of the compartment its word names
    Compartment, ///< `compartment literal` in a kind's body: a compartment its elements draw
    Multiplicity, ///< `multiplicity "1" "*"` on a line: the old spelling of its ends (an error)
    On, ///< `on ship`: the element this one is attached to
    End, ///< `source "order" multiplicity "1" composite`: what a line says about one end
    /// `multiplicity "1"`, `navigable`, `not navigable`, `composite`, `shared`, `owned`,
    /// `qualifier "k"`
    EndFact,
    In, ///< `in finance europe`: the groups an element or a line belongs to
    Gate, ///< `[` or `]` as a message's end: the scenario's frame
    Destroy, ///< `destroy session`: a lifeline ends
    Coregion, ///< `coregion over web { … }`
    Continuation, ///< `continuation "Logged in" over user web`
    Invariant, ///< `invariant "{balance >= 0}" over web`: a state invariant
    TimeConstraint, ///< `time "{t..t+3}" at sent`
    DurationConstraint, ///< `duration "{0..13}" from sent to got`
    GeneralOrder, ///< `sent before got`
    Connector, ///< `connector "A" a -> b` in a view: the line drawn as connectors labelled A
    Fact, ///< `trigger timer`, `condition "ok"`: a fact the item's kind declares, and its value
    NotationDecl, ///< `notation er:chen` in a view: how the view draws a library's kinds
    ViewLegend, ///< `legend [name] [anchor] [{ look }]` in a view: a key to what it draws
    ImportDecl, ///< `import "uml" [as u]`: a library; `import "people.draw"`: another file's model
    ViewArrow, ///< `[name =] memo -> db [{ look }]` in a view: a line between decorations
    FlowEnd, ///< `first` or `last` ending a `pin a b first`: the layer its elements go in
};

/// The grammar's name for a node type, such as "ElementDecl".
std::string_view node_name(NodeType type);

struct Node {
    NodeType type = NodeType::Error;
    std::uint32_t from = 0;
    std::uint32_t to = 0;
    std::vector<Node> children;

    /// First direct child of the type, or nullptr (Lezer's `getChild`).
    [[nodiscard]] const Node* child(NodeType t) const;
    /// All direct children of the type (Lezer's `getChildren`).
    [[nodiscard]] std::vector<const Node*> all(NodeType t) const;
    /// The first child, or nullptr.
    [[nodiscard]] const Node* first_child() const
    {
        return children.empty() ? nullptr : &children.front();
    }
    /// The last child, or nullptr.
    [[nodiscard]] const Node* last_child() const
    {
        return children.empty() ? nullptr : &children.back();
    }
};

struct Comment {
    std::uint32_t from = 0;
    std::uint32_t to = 0;
    bool block = false;
};

struct Tree {
    Node root;
    std::vector<Comment> comments;
    /// Where a block string that is never closed opens. It runs to the end, so there is one at
    /// most.
    std::optional<std::uint32_t> unclosed_block_string;
    /// Whether a block is nested deeper than kMaxNesting, so that the tree leaves its text out.
    bool nested_too_deep = false;
    /// Where each line that continues a statement starts (its first token), in order: the lines the
    /// parser read as indented under their statement (docs/dsl/syntax.md, "Lines and statements").
    /// A line that starts with `{` or `}` is never one.
    std::vector<std::uint32_t> continued_lines;
};

/// The width of the indentation of the line `at` is on, as the parser measures it: the blanks at
/// the line's start (spaces, tabs and the other whitespace the lexer skips, a no-break space
/// included), each one column; a byte order mark takes none.
[[nodiscard]] std::size_t line_indentation(std::string_view source, std::size_t at);

/// The blanks the line `at` is on starts with, up to `at`: those line_indentation counts.
[[nodiscard]] std::string_view line_blanks(std::string_view source, std::size_t at);

/// Whether the token at `at` starts its line as the parser reads it: a line break comes between it
/// and the token before it, a line break inside a comment included. `comments` are the tree's, in
/// order.
[[nodiscard]] bool starts_its_line(
    std::string_view source, const std::vector<Comment>& comments, std::size_t at);

/// Whether the line `at` is on goes on with the statement that starts at `statement`, by the line
/// rules (docs/dsl/syntax.md, "Lines and statements"): the statement starts its line, and `at`'s
/// line is indented deeper. (A line that starts with `{` goes on with it too; the parser checks
/// that.)
[[nodiscard]] bool continues_statement(std::string_view source,
    const std::vector<Comment>& comments, std::size_t statement, std::size_t at);

/// How many blocks in braces may be open at once, the `model` block's included, so an element is at
/// most this many levels deep (docs/dsl/syntax.md, "Lines and statements"). What reads the tree and
/// the model it gives may call itself once per level.
inline constexpr std::size_t kMaxNesting = 500;

/// Parses DiaDraw source. Never fails: problems become `Error` nodes in the tree. A block nested
/// deeper than kMaxNesting is not read: its body holds one `Error`, from its `{` to its `}`.
Tree parse_syntax(std::string_view source);

/// One token as the lexer reads it, before parsing.
struct Lexeme {
    enum class Kind : std::uint8_t {
        Identifier,
        String, ///< a closed string, one-line or block
        Number,
        Punct, ///< `{ } = . , * # -> --> <-> ->>`
        Invalid, ///< a character that is no token, or a string that is not closed
    };
    Kind kind = Kind::Invalid;
    std::uint32_t from = 0;
    std::uint32_t to = 0;
};

/// The source's tokens and comments, each in source order, exactly as parse_syntax reads them.
struct Lexed {
    std::vector<Lexeme> tokens;
    std::vector<Comment> comments;
    /// As in Tree.
    std::optional<std::uint32_t> unclosed_block_string;
};
/// The lexer alone, for the formatter and others that work on tokens and not on the tree.
Lexed lex_source(std::string_view source);

/// Opens and closes a block string, which spans lines (see docs/dsl/syntax.md).
// Not a raw string: Doxygen 1.9.8 leaves the whole header out at `R"(""")"`.
inline constexpr std::string_view kBlockQuote = "\"\"\"";

/// Where a block string whose text starts at `from` ends: the offset just after its closing quotes,
/// or `npos` when it is not closed. A backslash escapes the byte after it. The lexer scans a whole
/// source with it, the highlighter one line at a time.
[[nodiscard]] std::size_t block_string_close(std::string_view text, std::size_t from);

/// Calls `f(node)` for every node, parents first; returning false skips a node's children.
template <class F> void walk(const Node& node, F&& f)
{
    if (!f(node)) {
        return;
    }
    for (const auto& c : node.children) {
        walk(c, f);
    }
}

} // namespace dd::dsl

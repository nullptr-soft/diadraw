#include "diadraw/dsl/syntax.hpp"

#include "diadraw/model/model.hpp"

#include <algorithm>
#include <array>
#include <unordered_map>
#include <utility>

#include "diadraw/dsl/keywords.hpp"
#include "diadraw/model/model.hpp"

namespace dd::dsl {

std::string_view node_name(NodeType type)
{
    static constexpr std::array<std::string_view, static_cast<std::size_t>(NodeType::FlowEnd) + 1>
        kNames {
            "Identifier",
            "String",
            "Number",
            "Keyword",
            "Punct",
            "⚠",
            "Document",
            "UseDecl",
            "ModelBlock",
            "ModelBody",
            "ElementDecl",
            "Relationship",
            "Arrow",
            "Group",
            "Port",
            "PortSide",
            "Classifier",
            "Shape",
            "Tag",
            "Description",
            "StyleProp",
            "Prop",
            "Name",
            "ElementKind",
            "Label",
            "QualifiedName",
            "ViewBlock",
            "ViewBody",
            "Include",
            "Exclude",
            "Wildcard",
            "LayoutStmt",
            "Algorithm",
            "DirectionOption",
            "Direction",
            "SpacingOption",
            "Pin",
            "Size",
            "Coord",
            "Route",
            "Exit",
            "Entry",
            "Placement",
            "Align",
            "Axis",
            "Order",
            "Scenario",
            "SeqBody",
            "Message",
            "MessageArrow",
            "Activate",
            "Deactivate",
            "SeqNote",
            "NoteOver",
            "NoteSide",
            "Divider",
            "Delay",
            "Ref",
            "Autonumber",
            "Frame",
            "Else",
            "FrameKind",
            "ThemeDecl",
            "StyleBlock",
            "StyleSelector",
            "StyleBody",
            "StyleDecl",
            "ThemeDef",
            "ThemeBase",
            "ThemeBody",
            "ThemeNode",
            "ViewNote",
            "ViewText",
            "ViewBox",
            "Around",
            "Resize",
            "Rotate",
            "RouteIndex",
            "ViewSelector",
            "KindDef",
            "KindBase",
            "KindBody",
            "Member",
            "Compartment",
            "Multiplicity",
            "On",
            "End",
            "EndFact",
            "In",
            "Gate",
            "Destroy",
            "Coregion",
            "Continuation",
            "Invariant",
            "TimeConstraint",
            "DurationConstraint",
            "GeneralOrder",
            "Connector",
            "Fact",
            "NotationDecl",
            "ViewLegend",
            "ImportDecl",
            "ViewArrow",
            "FlowEnd",
        };
    return kNames[static_cast<std::size_t>(type)];
}

const Node* Node::child(NodeType t) const
{
    for (const auto& c : children) {
        if (c.type == t) {
            return &c;
        }
    }
    return nullptr;
}

std::vector<const Node*> Node::all(NodeType t) const
{
    std::vector<const Node*> out;
    for (const auto& c : children) {
        if (c.type == t) {
            out.push_back(&c);
        }
    }
    return out;
}

namespace {

    // ── Lexer
    // ──────────────────────────────────────────────────────────────────────────────────────

    enum class Tok : std::uint8_t { Ident, String, Number, Punct, Invalid, End };

    struct LexToken {
        Tok kind = Tok::End;
        std::uint32_t from = 0;
        std::uint32_t to = 0;
    };

    /// Whether `c` is white space, line ends included.
    bool is_space(char c)
    {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
    }
    /// Whether `c` is an ASCII digit.
    bool is_digit(char c) { return c >= '0' && c <= '9'; }
    /// Whether a name may start with `c`.
    bool is_ident_start(char c)
    {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
    }
    /// Whether a name may go on with `c`.
    bool is_ident_char(char c) { return is_ident_start(c) || is_digit(c); }

    /// Length of the UTF-8 sequence starting with `c` (1 for stray continuation bytes).
    std::size_t utf8_length(unsigned char c)
    {
        if (c >= 0xF0) {
            return 4;
        }
        if (c >= 0xE0) {
            return 3;
        }
        if (c >= 0xC0) {
            return 2;
        }
        return 1;
    }

} // namespace

// Out of line on purpose (also under LTO): inlined into the highlighter's loop, it makes GCC stop
// inlining that loop's per-token checks.
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((noinline))
#endif
std::size_t block_string_close(std::string_view text, std::size_t from)
{
    const std::size_t n = text.size();
    for (std::size_t i = from; i < n;) {
        if (text.substr(i).starts_with(kBlockQuote)) {
            return i + kBlockQuote.size();
        }
        // Neither a quote nor a backslash is ever a UTF-8 continuation byte, so stepping over two
        // bytes finds the same closing quotes in valid UTF-8 and cannot skip them in invalid UTF-8.
        i += text[i] == '\\' ? 2 : 1;
    }
    return std::string_view::npos;
}

namespace {

    /// Cuts `s` into tokens in one pass, with comments in a list of their own. A character that
    /// starts no token becomes one by itself, so lexing never fails. The last token is the end.
    void lex(std::string_view s, std::vector<LexToken>& tokens, std::vector<Comment>& comments,
        std::optional<std::uint32_t>& unclosed_block_string)
    {
        std::size_t i = 0;
        const std::size_t n = s.size();
        auto push = [&](Tok kind, std::size_t from, std::size_t to) {
            tokens.push_back(
                { kind, static_cast<std::uint32_t>(from), static_cast<std::uint32_t>(to) });
        };
        while (i < n) {
            char c = s[i];
            if (is_space(c)) {
                ++i;
                continue;
            }
            // Non-breaking space and the BOM count as whitespace too.
            if (s.compare(i, 2, "\xC2\xA0") == 0) {
                i += 2;
                continue;
            }
            if (s.compare(i, 3, "\xEF\xBB\xBF") == 0) {
                i += 3;
                continue;
            }
            if (s.compare(i, 2, "//") == 0) {
                std::size_t start = i;
                while (i < n && s[i] != '\n') {
                    ++i;
                }
                comments.push_back(
                    { static_cast<std::uint32_t>(start), static_cast<std::uint32_t>(i), false });
                continue;
            }
            if (s.compare(i, 2, "/*") == 0) {
                std::size_t start = i;
                auto end = s.find("*/", i + 2);
                i = end == std::string_view::npos ? n : end + 2;
                comments.push_back(
                    { static_cast<std::uint32_t>(start), static_cast<std::uint32_t>(i), true });
                continue;
            }
            std::size_t start = i;
            if (is_ident_start(c)) {
                while (i < n && is_ident_char(s[i])) {
                    ++i;
                }
                push(Tok::Ident, start, i);
                continue;
            }
            if (c == '"' && s.substr(i).starts_with(kBlockQuote)) {
                // A block string runs to the next unescaped `"""`, across lines. Like `/*`, an
                // unclosed one runs to the end.
                std::size_t end = block_string_close(s, i + kBlockQuote.size());
                if (end == std::string_view::npos) {
                    unclosed_block_string = static_cast<std::uint32_t>(start);
                }
                i = end == std::string_view::npos ? n : end;
                push(end != std::string_view::npos ? Tok::String : Tok::Invalid, start, i);
                continue;
            }
            if (c == '"') {
                ++i;
                bool closed = false;
                while (i < n) {
                    if (s[i] == '"') {
                        ++i;
                        closed = true;
                        break;
                    }
                    if (s[i] == '\n') {
                        break;
                    }
                    if (s[i] == '\\' && i + 1 < n) {
                        i += 1 + utf8_length(static_cast<unsigned char>(s[i + 1]));
                        continue;
                    }
                    ++i;
                }
                push(closed ? Tok::String : Tok::Invalid, start, std::min(i, n));
                continue;
            }
            if (is_digit(c) || (c == '-' && i + 1 < n && is_digit(s[i + 1]))) {
                if (c == '-') {
                    ++i;
                }
                while (i < n && is_digit(s[i])) {
                    ++i;
                }
                if (i + 1 < n && s[i] == '.' && is_digit(s[i + 1])) {
                    ++i;
                    while (i < n && is_digit(s[i])) {
                        ++i;
                    }
                }
                push(Tok::Number, start, i);
                continue;
            }
            bool matched = false;
            for (std::string_view p : { "<-[", "]->", "-[", "-->", "->>", "<->", "->", "{", "}",
                     "=", ".", ":", ",", "**", "*", "#", "[", "]" }) {
                if (s.compare(i, p.size(), p) == 0) {
                    i += p.size();
                    push(Tok::Punct, start, i);
                    matched = true;
                    break;
                }
            }
            if (matched) {
                continue;
            }
            // One character, whose bytes after the first are continuation bytes: a truncated one
            // ends early, so it never takes the line break after it.
            const std::size_t end = std::min(i + utf8_length(static_cast<unsigned char>(c)), n);
            for (++i; i < end && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80;) {
                ++i;
            }
            push(Tok::Invalid, start, i);
        }
        push(Tok::End, n, n);
    }

    // ── Parser
    // ─────────────────────────────────────────────────────────────────────────────────────

    class Parser {
    public:
        /// Lexes the source and finds its lines, ready for run().
        explicit Parser(std::string_view source)
            : s_(source)
        {
            lex(source, toks_, tree_.comments, tree_.unclosed_block_string);
            mark_lines();
            set_limit(toks_.size() - 1);
        }

        /// Reads the whole document, statement by statement. What fits no statement is skipped into
        /// error nodes, up to the next line that starts one.
        Tree run()
        {
            Node& doc = tree_.root;
            doc.type = NodeType::Document;
            doc.from = 0;
            while (!at_end()) {
                const StatementScope scope(*this);
                const std::size_t start = pos_;
                if (at_kw("use")) {
                    statement(doc, { &Parser::use_decl });
                } else if (at_kw("import")) {
                    statement(doc, { &Parser::import_decl });
                } else if (at_kw("model")) {
                    statement(doc, { &Parser::model_block });
                } else if (at_kw("view")) {
                    statement(doc, { &Parser::view_block });
                } else if (at_kw("theme")) {
                    statement(doc, { theme_defines() ? &Parser::theme_def : &Parser::theme_decl });
                } else if (at_kw("style")) {
                    statement(doc, { &Parser::style_block });
                } else if (at_kw("kind") && at_ident(1)) {
                    statement(doc, { &Parser::kind_def });
                } else {
                    // A stray `}` stops error skipping (it closes blocks elsewhere), so take it on
                    // its own.
                    std::size_t before = pos_;
                    skip_error(doc, &Parser::starts_top_level);
                    if (pos_ == before) {
                        skip_one(doc);
                    }
                    continue;
                }
                rest_of_statement(doc, start);
            }
            doc.to = static_cast<std::uint32_t>(s_.size());
            // A statement read twice (once speculatively, once for real) records its lines twice.
            auto& lines = tree_.continued_lines;
            std::sort(lines.begin(), lines.end());
            lines.erase(std::unique(lines.begin(), lines.end()), lines.end());
            return std::move(tree_);
        }

    private:
        using Production = bool (Parser::*)(Node&);
        using StartTest = bool (Parser::*)();

        // ── Lines ──
        //
        // A statement ends with its line. A line indented deeper than the line the statement starts
        // on continues it, and so does a line that starts with the `{` of its block; a block in
        // braces holds statements of its own, whatever their lines. The parser reads one statement
        // at a time behind a fence: the first token past the statement, from which on every token
        // reads as the end of the input.

        /// For each token: whether it starts its line, the indentation of that line, for a `{` the
        /// index of its `}` (the end's, when it has none), and where a statement that does not
        /// start its line stops (see statement_end).
        void mark_lines()
        {
            const std::size_t count = toks_.size();
            line_start_.assign(count, 0);
            indent_.assign(count, 0);
            close_of_.assign(count, static_cast<std::uint32_t>(count - 1));
            std::vector<std::uint32_t> open;
            for (std::size_t i = 0; i < count; ++i) {
                const LexToken& t = toks_[i];
                if (i == 0 || break_between(toks_[i - 1], t)) {
                    line_start_[i] = 1;
                    indent_[i] = static_cast<std::uint32_t>(line_indentation(s_, t.from));
                }
                if (at_brace(i, '{')) {
                    open.push_back(static_cast<std::uint32_t>(i));
                } else if (at_brace(i, '}') && !open.empty()) {
                    close_of_[open.back()] = static_cast<std::uint32_t>(i);
                    open.pop_back();
                }
            }
            // stop_[i]: the first token after i, a block at i passed over whole, that ends a
            // statement whatever its indentation: one that starts a line (other than a block's
            // `{`), or a `}`. One pass from the end, so that finding a statement's end costs a step
            // per line, not per token.
            stop_.assign(count, static_cast<std::uint32_t>(count - 1));
            for (std::size_t i = count - 1; i-- > 0;) {
                const std::size_t j = at_brace(i, '{') ? close_of_[i] : i;
                if (j + 1 >= count) {
                    continue; // the end
                }
                const std::size_t next = j + 1;
                stop_[i]
                    = ends_any_statement(next) ? static_cast<std::uint32_t>(next) : stop_[next];
            }
        }

        /// Whether the token `i` ends a statement before it, whatever the statement's indentation:
        /// it starts a line that is not a block's `{`, or it closes a block.
        [[nodiscard]] bool ends_any_statement(std::size_t i) const
        {
            return (line_start_[i] && !at_brace(i, '{')) || at_brace(i, '}');
        }

        /// The first token past the statement that starts at `start`: the next line that is not
        /// indented deeper than the statement's first line (any next line, when the statement does
        /// not start its line, as after a block's `{`), or a `}` that closes the block around it. A
        /// block inside the statement is passed over whole, and a line that starts with a block's
        /// `{` goes on with the statement. The lines it passes as indented under the statement are
        /// recorded in the tree, for `format`.
        [[nodiscard]] std::size_t statement_end(std::size_t start)
        {
            std::size_t i = std::min<std::size_t>(stop_[start], limit_);
            if (!line_start_[start]) {
                return i;
            }
            const std::uint32_t base = indent_[start];
            while (i < limit_ && line_start_[i] && !at_brace(i, '}') && indent_[i] > base) {
                tree_.continued_lines.push_back(toks_[i].from);
                i = std::min<std::size_t>(stop_[i], limit_);
            }
            return i;
        }

        /// Whether the token `i` is this brace.
        [[nodiscard]] bool at_brace(std::size_t i, char brace) const
        {
            const LexToken& t = toks_[i];
            return t.kind == Tok::Punct && t.to - t.from == 1 && s_[t.from] == brace;
        }

        /// Sets the fence: from the token `limit` on, every token reads as the end.
        void set_limit(std::size_t limit)
        {
            limit_ = limit;
            const std::uint32_t at = toks_[limit].from;
            fence_ = { Tok::End, at, at };
        }

        /// Reads one statement behind its fence, and puts the outer fence back after it.
        class StatementScope {
        public:
            /// Puts the fence after the statement that starts at the current token.
            explicit StatementScope(Parser& p)
                : p_(p)
                , outer_(p.limit_)
            {
                p.set_limit(p.statement_end(p.pos_));
            }
            StatementScope(const StatementScope&) = delete;
            StatementScope& operator=(const StatementScope&) = delete;
            /// Puts the outer fence back.
            ~StatementScope() { p_.set_limit(outer_); }

        private:
            Parser& p_;
            std::size_t outer_;
        };

        /// Whether the token `i` belongs to the statement that starts at `start` by its line: it is
        /// on the statement's line or on one indented deeper. (Its fence says the same, except
        /// after a block left open, which runs to the end: the lines after it start statements of
        /// their own.)
        [[nodiscard]] bool on_statement_lines(std::size_t i, std::size_t start) const
        {
            return !ends_any_statement(i)
                || (line_start_[start] && line_start_[i] && indent_[i] > indent_[start]);
        }

        /// Whether the statement that starts at `start` has parsed and input of its lines is left.
        [[nodiscard]] bool statement_left_over(std::size_t start) const
        {
            return pos_ < limit_ && on_statement_lines(pos_, start);
        }

        /// Adds the next token to the error `e`, or the whole block it opens, so that the block's
        /// `}` does not close the block around the statement.
        void skip_token_or_block(Node& e)
        {
            const std::size_t last
                = at_brace(pos_, '{') ? std::min<std::size_t>(close_of_[pos_], limit_ - 1) : pos_;
            e.to = toks_[last].to;
            pos_ = last + 1;
        }

        /// What is left of a statement's lines once it has parsed, an error of its own: a second
        /// statement on its line, or a line indented under it that does not go on with it.
        void rest_of_statement(Node& parent, std::size_t start)
        {
            if (!statement_left_over(start)) {
                return;
            }
            Node e = open(NodeType::Error);
            while (statement_left_over(start)) {
                skip_token_or_block(e);
            }
            parent.children.push_back(std::move(e));
        }

        // ── Tokens ──

        /// The token `ahead` of the current one; past the current statement's fence, the end. That
        /// end is the parser's own and moves with the fence: hold it only until the next
        /// StatementScope.
        [[nodiscard]] const LexToken& tok(std::size_t ahead = 0) const
        {
            std::size_t i = pos_ + ahead;
            return i < limit_ ? toks_[i] : fence_;
        }
        /// The token's text.
        [[nodiscard]] std::string_view text(const LexToken& t) const
        {
            return s_.substr(t.from, t.to - t.from);
        }
        /// Whether the current token is the end, or the fence.
        [[nodiscard]] bool at_end() const { return tok().kind == Tok::End; }
        /// Whether the token `ahead` of the current one is a word.
        [[nodiscard]] bool at_ident(std::size_t ahead = 0) const
        {
            return tok(ahead).kind == Tok::Ident;
        }
        /// Whether the token `ahead` of the current one is a string.
        [[nodiscard]] bool at_string(std::size_t ahead = 0) const
        {
            return tok(ahead).kind == Tok::String;
        }
        /// Whether the token `ahead` of the current one is a number.
        [[nodiscard]] bool at_number(std::size_t ahead = 0) const
        {
            return tok(ahead).kind == Tok::Number;
        }
        /// Whether the token `ahead` of the current one is the word `word`.
        [[nodiscard]] bool at_kw(std::string_view word, std::size_t ahead = 0) const
        {
            return at_ident(ahead) && text(tok(ahead)) == word;
        }
        /// Whether a line break comes between two tokens, `a` before `b`.
        [[nodiscard]] bool break_between(const LexToken& a, const LexToken& b) const
        {
            return s_.substr(a.to, b.from - a.to).find('\n') != std::string_view::npos;
        }
        /// Whether no line break comes between the current token and the one `ahead` of it.
        [[nodiscard]] bool same_line(std::size_t ahead) const
        {
            for (std::size_t k = 1; k <= ahead; ++k) {
                if (break_between(tok(k - 1), tok(k))) {
                    return false;
                }
            }
            return true;
        }
        /// Whether the token `ahead` of the current one is the punctuation `p`.
        [[nodiscard]] bool at_punct(std::string_view p, std::size_t ahead = 0) const
        {
            return tok(ahead).kind == Tok::Punct && text(tok(ahead)) == p;
        }
        /// Whether the token `ahead` is the `:` of a library's name, `uml:class`: written right
        /// after a word, with no space.
        [[nodiscard]] bool at_library_colon(std::size_t ahead = 0) const
        {
            return at_punct(":", ahead) && pos_ + ahead > 0
                && toks_[pos_ + ahead - 1].kind == Tok::Ident
                && toks_[pos_ + ahead - 1].to == tok(ahead).from;
        }
        /// The same with the name after it written, with no space either.
        [[nodiscard]] bool at_library_name(std::size_t ahead = 0) const
        {
            return at_library_colon(ahead) && at_ident(ahead + 1)
                && tok(ahead + 1).from == tok(ahead).to;
        }
        /// A dot that anchors a name at the top level (`.db`): the name follows it with no space,
        /// and no name comes right before it (`a.b` is one name).
        [[nodiscard]] bool at_root_anchor(std::size_t ahead = 0) const
        {
            if (!at_punct(".", ahead) || !at_ident(ahead + 1)
                || tok(ahead + 1).from != tok(ahead).to) {
                return false;
            }
            const std::size_t at = pos_ + ahead;
            return at == 0 || toks_[at - 1].to != tok(ahead).from
                || toks_[at - 1].kind != Tok::Ident;
        }
        /// Whether a reference to an element starts at `ahead`: a name, or `.` and a name.
        [[nodiscard]] bool at_reference(std::size_t ahead = 0) const
        {
            return at_ident(ahead) || at_root_anchor(ahead);
        }
        /// The index past a name that starts with a word (or a root anchor's dot) at `i`: `a`,
        /// `a.b.c`, `.a.b` or `alias:name`.
        [[nodiscard]] std::size_t past_name(std::size_t i) const
        {
            if (at_root_anchor(i)) {
                ++i;
            } else if (at_library_name(i + 1)) {
                return i + 3;
            }
            ++i;
            while (at_punct(".", i) && at_ident(i + 1) && !at_root_anchor(i)) {
                i += 2;
            }
            return i;
        }
        /// Whether the current token is one of `words`.
        [[nodiscard]] bool at_any_kw(std::initializer_list<std::string_view> words) const
        {
            if (!at_ident()) {
                return false;
            }
            auto t = text(tok());
            for (auto w : words) {
                if (t == w) {
                    return true;
                }
            }
            return false;
        }

        // ── Building nodes ──

        /// A node that starts at `from`, empty so far.
        static Node open(NodeType type, std::uint32_t from)
        {
            Node n;
            n.type = type;
            n.from = from;
            n.to = from;
            return n;
        }
        /// A node that starts at the current token.
        Node open(NodeType type) const { return open(type, tok().from); }

        /// Ends `n` where its last child ends, and adds it to `parent`. An empty error node does
        /// not count.
        static void close(Node& parent, Node&& n)
        {
            for (auto it = n.children.rbegin(); it != n.children.rend(); ++it) {
                if (it->to > it->from || it->type != NodeType::Error) {
                    n.to = it->to;
                    break;
                }
            }
            if (n.to < n.from) {
                n.to = n.from;
            }
            parent.children.push_back(std::move(n));
        }

        /// Adds the current token to `parent` as a node, and goes on to the next.
        void leaf(Node& parent, NodeType type)
        {
            const LexToken& t = tok();
            Node n = open(type, t.from);
            n.to = t.to;
            parent.children.push_back(std::move(n));
            ++pos_;
        }

        /// A node wrapping one token, e.g. `Name { Identifier }` or `Direction { kw<"right"> }`.
        void wrapped(Node& parent, NodeType outer, NodeType inner)
        {
            Node n = open(outer);
            leaf(n, inner);
            close(parent, std::move(n));
        }

        /// Fails the current production: in a speculative parse just reports failure; otherwise
        /// marks the missing piece with a zero-width error node.
        bool missing(Node& n)
        {
            if (speculative_ == 0) {
                // Lezer reports a missing piece at the start of the token that did not fit.
                Node e = open(NodeType::Error, tok().from);
                n.children.push_back(std::move(e));
            }
            return false;
        }

        /// Reads the punctuation `p`, or fails.
        bool punct(Node& n, std::string_view p)
        {
            if (!at_punct(p)) {
                return missing(n);
            }
            leaf(n, NodeType::Punct);
            return true;
        }
        /// Reads the word `word`, or fails.
        bool keyword(Node& n, std::string_view word)
        {
            if (!at_kw(word)) {
                return missing(n);
            }
            leaf(n, NodeType::Keyword);
            return true;
        }
        /// Reads a string, or fails. With `wrap` the string goes into a node of that type.
        bool string_leaf(Node& n, NodeType wrap = NodeType::String)
        {
            if (!at_string()) {
                return missing(n);
            }
            if (wrap == NodeType::String) {
                leaf(n, NodeType::String);
            } else {
                wrapped(n, wrap, NodeType::String);
            }
            return true;
        }

        // ── Speculation ──

        /// Runs a production speculatively; on failure rewinds and leaves `parent` untouched.
        bool attempt(Node& parent, Production p)
        {
            std::size_t saved_pos = pos_;
            std::size_t saved_size = parent.children.size();
            std::size_t saved_lines = tree_.continued_lines.size();
            const bool saved_too_deep = tree_.nested_too_deep;
            ++speculative_;
            bool ok = (this->*p)(parent);
            --speculative_;
            if (!ok) {
                pos_ = saved_pos;
                parent.children.resize(saved_size);
                tree_.continued_lines.resize(saved_lines);
                tree_.nested_too_deep = saved_too_deep;
            }
            return ok;
        }

        /// Whether a production would parse here, without consuming anything.
        bool would_parse(Production p)
        {
            Node scratch;
            std::size_t saved_pos = pos_;
            std::size_t saved_lines = tree_.continued_lines.size();
            const bool saved_too_deep = tree_.nested_too_deep;
            ++speculative_;
            bool ok = (this->*p)(scratch);
            --speculative_;
            pos_ = saved_pos;
            tree_.continued_lines.resize(saved_lines);
            tree_.nested_too_deep = saved_too_deep;
            return ok;
        }

        /// Tries each reading in order; when none parses cleanly, commits to the first one and lets
        /// it mark what is missing.
        bool statement(Node& parent, std::initializer_list<Production> readings)
        {
            for (Production p : readings) {
                if (attempt(parent, p)) {
                    return true;
                }
            }
            if (speculative_ > 0) {
                return false;
            }
            std::size_t before = pos_;
            (this->*(*readings.begin()))(parent);
            if (pos_ == before) {
                skip_one(parent);
            }
            return false;
        }

        /// Takes the current token as an error.
        void skip_one(Node& parent)
        {
            if (at_end()) {
                return;
            }
            Node e = open(NodeType::Error);
            e.to = tok().to;
            ++pos_;
            parent.children.push_back(std::move(e));
        }

        /// Skips input up to the end of the block, or the next line that starts a statement here
        /// (or, in the body of a `block`, a top-level statement: see top_level_interrupts).
        void skip_error(
            Node& parent, StartTest starts, std::optional<NodeType> block = std::nullopt)
        {
            Node e = open(NodeType::Error);
            std::size_t line_of_prev = 0;
            bool first = true;
            while (!at_end() && !at_punct("}")) {
                if (!first) {
                    bool new_line = s_.find('\n', line_of_prev) < tok().from;
                    if (new_line
                        && ((this->*starts)() || (block && top_level_interrupts(*block)))) {
                        break;
                    }
                }
                first = false;
                line_of_prev = tok().to;
                e.to = tok().to;
                ++pos_;
            }
            if (e.to > e.from) {
                parent.children.push_back(std::move(e));
            }
        }

        // ── Top level ──

        /// Whether a line break separates the current token from the one before it.
        [[nodiscard]] bool at_line_start() const
        {
            if (pos_ == 0) {
                return true;
            }
            return break_between(toks_[pos_ - 1], tok());
        }
        /// Whether the current word starts a top-level statement, in the language of today or
        /// before.
        [[nodiscard]] bool at_top_level_keyword() const
        {
            return at_ident()
                && (is_one_of(kTopLevelKeywords, text(tok()))
                    || is_one_of(kOldTopLevelKeywords, text(tok())));
        }

        /// In the body of a `block`: whether the current line starts a top-level statement, which
        /// means a `}` is missing above it. The block then ends there, so the statement still
        /// parses. A view's own `theme x` is the one such line a block takes; no block holds a key
        /// or a name that starts a top-level statement.
        bool top_level_interrupts(NodeType block)
        {
            // A view's `theme name` and a theme's indented `style` rules are statements of the
            // block; a `style` at the start of its line is the document's, after a theme left open.
            return at_line_start() && at_top_level_keyword()
                && !(block == NodeType::ViewBody && at_kw("theme") && !theme_defines())
                && !(block == NodeType::ThemeBody && at_kw("style") && !at_column_zero())
                && starts_top_level();
        }

        /// Whether the current token starts its line, with no indentation before it.
        [[nodiscard]] bool at_column_zero() const
        {
            const std::size_t from = tok().from;
            return from == 0 || s_[from - 1] == '\n';
        }

        /// Memoised per token: a speculative parse of one unclosed block runs into the next block
        /// and asks again there, so without the memo a run of unclosed blocks takes quadratic time.
        /// The answer depends on the fence too, so a memo from behind another fence is not used.
        bool starts_top_level()
        {
            auto it = top_level_memo_.find(pos_);
            if (it != top_level_memo_.end() && it->second.first == limit_) {
                return it->second.second;
            }
            bool ok = starts_top_level_uncached();
            top_level_memo_.insert_or_assign(pos_, std::pair { limit_, ok });
            return ok;
        }

        /// Whether a whole top-level statement can be read here, tried by reading it. The answer is
        /// remembered (starts_top_level).
        bool starts_top_level_uncached()
        {
            if (at_kw("use")) {
                return would_parse(&Parser::use_decl);
            }
            if (at_kw("import")) {
                return would_parse(&Parser::import_decl);
            }
            if (at_kw("model")) {
                return would_parse(&Parser::model_block);
            }
            if (at_kw("view")) {
                return would_parse(&Parser::view_block);
            }
            if (at_kw("theme")) {
                return would_parse(theme_defines() ? &Parser::theme_def : &Parser::theme_decl);
            }
            if (at_kw("style")) {
                return would_parse(&Parser::style_block);
            }
            if (at_kw("kind") && at_ident(1)) {
                return would_parse(&Parser::kind_def);
            }
            return false;
        }

        /// `use "uml" as u`, the old spelling of an import.
        bool use_decl(Node& parent)
        {
            Node n = open(NodeType::UseDecl);
            bool ok = keyword(n, "use") && string_leaf(n);
            if (ok && at_kw("as")) {
                leaf(n, NodeType::Keyword);
                ok = name(n);
            }
            close(parent, std::move(n));
            return ok;
        }

        /// `import "uml" as u` or `import "./other.draw"`.
        bool import_decl(Node& parent)
        {
            Node n = open(NodeType::ImportDecl);
            bool ok = keyword(n, "import") && string_leaf(n);
            if (ok && at_kw("as")) {
                leaf(n, NodeType::Keyword);
                ok = name(n);
            }
            close(parent, std::move(n));
            return ok;
        }

        /// `model "Shop" description "…" { … }`.
        bool model_block(Node& parent)
        {
            Node n = open(NodeType::ModelBlock);
            bool ok = keyword(n, "model");
            // `model "Shop" description "…" {`: the model's title and description, as an
            // element's label and description are written.
            if (ok) {
                label_opt(n);
                // A description still being typed (`model description {`) keeps the body read,
                // so the model does not vanish while its value is missing.
                bool head = true;
                while (at_kw("description")) {
                    head = property(n) && head;
                }
                ok = model_body(n) && head;
            }
            close(parent, std::move(n));
            return ok;
        }

        /// `view main of shop { … }`.
        bool view_block(Node& parent)
        {
            Node n = open(NodeType::ViewBlock);
            bool ok = keyword(n, "view") && name(n);
            if (ok && at_kw("of")) {
                leaf(n, NodeType::Keyword);
                ok = qualified_name(n);
            }
            ok = ok && view_body(n);
            close(parent, std::move(n));
            return ok;
        }

        // ── Styles and themes ──

        /// `theme dark`, which picks a theme.
        bool theme_decl(Node& parent)
        {
            Node n = open(NodeType::ThemeDecl);
            bool ok = keyword(n, "theme") && library_name(n);
            close(parent, std::move(n));
            return ok;
        }

        /// `notation er:chen`, which picks a library's notation for a view.
        bool notation_decl(Node& parent)
        {
            Node n = open(NodeType::NotationDecl);
            bool ok = keyword(n, "notation") && library_name(n);
            close(parent, std::move(n));
            return ok;
        }

        /// At `theme`: whether a declaration (`theme name {` or `theme name extends …`) follows.
        [[nodiscard]] bool theme_defines() const
        {
            if (!at_kw("theme") || !at_ident(1)) {
                return false;
            }
            std::size_t i = past_name(1);
            return at_punct("{", i) || at_kw("extends", i);
        }

        /// `theme brand extends dark { … }`, which declares a theme.
        bool theme_def(Node& parent)
        {
            Node n = open(NodeType::ThemeDef);
            bool ok = keyword(n, "theme") && name(n);
            if (ok && at_kw("extends")) {
                Node base = open(NodeType::ThemeBase);
                leaf(base, NodeType::Keyword);
                ok = library_name(base);
                close(n, std::move(base));
            }
            ok = ok
                && body(n, NodeType::ThemeBody, &Parser::theme_item, &Parser::starts_theme_item);
            close(parent, std::move(n));
            return ok;
        }

        /// Whether a statement of a theme's body may start here.
        bool starts_theme_item()
        {
            return at_kw("style") || starts_style_decl() || (at_kw("node") && at_ident(1));
        }

        /// A theme-wide `key value`, or a `style` rule. `node kind { … }` is the old spelling of a
        /// rule, read so the lowering can say what to write.
        bool theme_item(Node& parent)
        {
            if (at_kw("style") && !at_string(1) && !at_number(1)) {
                return style_block(parent);
            }
            if (at_kw("node") && at_ident(1) && !at_string(2) && !at_number(2) && !at_ident(2)) {
                Node n = open(NodeType::ThemeNode);
                leaf(n, NodeType::Keyword);
                bool ok = name(n)
                    && body(
                        n, NodeType::StyleBody, &Parser::style_decl, &Parser::starts_style_decl);
                close(parent, std::move(n));
                return ok;
            }
            return style_decl(parent);
        }

        // ── Kinds ──

        /// `kind name (= base)? { item* }`, the base built in, a library's or another declared
        /// kind.
        bool kind_def(Node& parent)
        {
            Node n = open(NodeType::KindDef);
            bool ok = keyword(n, "kind") && name(n);
            if (ok && at_punct("=")) {
                Node base = open(NodeType::KindBase);
                punct(base, "=");
                ok = at_ident() ? element_kind(base) : missing(base);
                close(n, std::move(base));
            }
            ok = ok && body(n, NodeType::KindBody, &Parser::kind_item, &Parser::starts_kind_item);
            close(parent, std::move(n));
            return ok;
        }

        /// Whether a statement of a kind's body may start here.
        bool starts_kind_item() { return (at_kw("shape") && at_ident(1)) || starts_style_decl(); }

        /// `shape name` (a base shape or `alias:shape`), `compartment name "title" { options }`, or
        /// a style's `key value`.
        bool kind_item(Node& parent)
        {
            if (at_kw("compartment") && at_ident(1) && past_name(1) == 2) {
                Node n = open(NodeType::Compartment);
                leaf(n, NodeType::Keyword);
                bool ok = name(n) && label_opt(n);
                if (ok && at_punct("{")) {
                    ok = body(
                        n, NodeType::StyleBody, &Parser::style_decl, &Parser::starts_style_decl);
                }
                close(parent, std::move(n));
                return ok;
            }
            if (at_kw("shape") && at_ident(1)) {
                Node n = open(NodeType::Shape);
                leaf(n, NodeType::Keyword);
                bool ok = library_name(n);
                close(parent, std::move(n));
                return ok;
            }
            return style_decl(parent);
        }

        /// `style container tag "old" { … }`.
        bool style_block(Node& parent)
        {
            Node n = open(NodeType::StyleBlock);
            bool ok = keyword(n, "style") && style_selector(n)
                && body(n, NodeType::StyleBody, &Parser::style_decl, &Parser::starts_style_decl);
            close(parent, std::move(n));
            return ok;
        }

        /// `*`, `relationship` with an optional relationship kind, or an element kind, then an
        /// optional `tag "…"`; or just `tag "…"`.
        bool style_selector(Node& parent)
        {
            Node n = open(NodeType::StyleSelector);
            bool ok = true;
            // `tag` is a keyword here, its string written or not yet.
            bool tag_only = at_kw("tag");
            if (!tag_only) {
                if (at_punct("*")) {
                    wrapped(n, NodeType::Wildcard, NodeType::Punct);
                } else if (at_kw("relationship")) {
                    leaf(n, NodeType::Keyword);
                    // A kind, unless the tag comes next.
                    if (at_ident() && !at_kw("tag")) {
                        ok = qualified_name(n, NodeType::ElementKind);
                    }
                } else if (at_ident()) {
                    ok = qualified_name(n, NodeType::ElementKind);
                } else {
                    ok = missing(n);
                }
            }
            if (ok && at_kw("tag")) {
                Node tag = open(NodeType::Tag);
                leaf(tag, NodeType::Keyword);
                ok = string_leaf(tag);
                close(n, std::move(tag));
            }
            close(parent, std::move(n));
            return ok;
        }

        /// Whether a `key value` entry may start here.
        bool starts_style_decl()
        {
            return at_ident() && (at_ident(1) || at_string(1) || at_number(1));
        }

        /// `key value`, the value a string, a number, a word or a library's name (`shape
        /// acme:queue`), or for a key that takes several numbers (is_number_list_key), those joined
        /// by commas (`labelOffset 0, 10`).
        bool style_decl(Node& parent)
        {
            if (!at_ident()) {
                return false;
            }
            Node n = open(NodeType::StyleDecl);
            const bool list = is_number_list_key(text(tok()));
            wrapped(n, NodeType::Name, NodeType::Identifier);
            bool ok = true;
            if (at_string()) {
                leaf(n, NodeType::String);
            } else if (at_number()) {
                leaf(n, NodeType::Number);
                while (list && ok && (at_punct(",") || at_number())) {
                    ok = punct(n, ",") && (at_number() || missing(n));
                    if (ok) {
                        leaf(n, NodeType::Number);
                    }
                }
            } else if (at_ident() && past_name(0) > 1) {
                ok = library_name(n); // `shape c4:database`
            } else if (at_ident()) {
                leaf(n, NodeType::Identifier);
            } else {
                ok = missing(n);
            }
            close(parent, std::move(n));
            return ok;
        }

        // ── Shared pieces ──

        /// A name of one word.
        bool name(Node& parent)
        {
            if (!at_ident()) {
                return missing(parent);
            }
            wrapped(parent, NodeType::Name, NodeType::Identifier);
            return true;
        }

        /// A name on the same line as what comes before it: a step that ends in a name does not
        /// take its name from the next line.
        bool name_on_line(Node& parent) { return at_line_start() ? missing(parent) : name(parent); }
        /// The same for a qualified name (`activate web`, `destroy shop.session`).
        bool qualified_name_on_line(Node& parent)
        {
            return at_line_start() ? missing(parent) : qualified_name(parent);
        }

        /// A name where no element is named, such as a theme, a notation, a shape or a line's kind:
        /// `name`, `a.b` or `alias:name`, never with a dot before it, which lowering explains
        /// (habit_hint).
        bool library_name(Node& parent)
        {
            return qualified_name(parent, NodeType::QualifiedName, false);
        }

        /// `name`, `a.b.c` or a library's `alias:name`, as a node of `type`. When it names an
        /// element (`element`) it may start with a dot: from the top level.
        bool qualified_name(
            Node& parent, NodeType type = NodeType::QualifiedName, bool element = true)
        {
            // `.db`: an element's full id from the top level, wherever it is written.
            const bool anchored = element && type == NodeType::QualifiedName && at_root_anchor();
            if (!anchored && !at_ident()) {
                return missing(parent);
            }
            Node n = open(type);
            if (anchored) {
                leaf(n, NodeType::Punct);
            }
            leaf(n, NodeType::Identifier);
            bool ok = true;
            if (!anchored && at_library_name()) {
                return library_name_rest(parent, std::move(n));
            }
            // A `.` after a space that a name follows with none starts the next name, anchored at
            // the top level (`in g .db`).
            while (at_punct(".") && !at_root_anchor()) {
                leaf(n, NodeType::Punct);
                if (!at_ident()) {
                    ok = missing(n);
                    break;
                }
                leaf(n, NodeType::Identifier);
            }
            close(parent, std::move(n));
            return ok;
        }

        /// A string as a label, if there is one. Always succeeds.
        bool label_opt(Node& parent)
        {
            if (at_string()) {
                wrapped(parent, NodeType::Label, NodeType::String);
            }
            return true;
        }

        /// A coordinate, `120, 80`.
        bool coord(Node& parent)
        {
            Node n = open(NodeType::Coord);
            bool ok = at_number() || missing(n);
            if (ok) {
                leaf(n, NodeType::Number);
                ok = punct(n, ",") && (at_number() || missing(n));
                if (ok) {
                    leaf(n, NodeType::Number);
                }
            }
            close(parent, std::move(n));
            return ok;
        }

        /// `{ item* }` with `item` tried at each position and errors skipped up to the next
        /// statement.
        bool body(Node& parent, NodeType type, bool (Parser::*item)(Node&), StartTest starts)
        {
            Node n = open(type);
            if (nesting_ >= kMaxNesting && at_punct("{")) {
                // Read, for the parser, so that the statements around it are not read again;
                // syntax_errors (lower_syntax.cpp) reports it.
                tree_.nested_too_deep = true;
                Node e = open(NodeType::Error);
                skip_token_or_block(e);
                n.children.push_back(std::move(e));
                close(parent, std::move(n));
                return true;
            }
            if (!punct(n, "{")) {
                close(parent, std::move(n));
                return false;
            }
            ++nesting_;
            bool ok = true;
            // A look's entries are `key value` pairs, so several may share a line; a theme's style
            // rules are statements, one to a line, as at the top level.
            const bool look = type == NodeType::StyleBody || type == NodeType::KindBody
                || type == NodeType::ThemeBody;
            while (!at_end() && !at_punct("}")) {
                // A line that starts a top-level statement ends the block (see
                // top_level_interrupts).
                if (top_level_interrupts(type)) {
                    break;
                }
                const StatementScope scope(*this);
                std::size_t before = pos_;
                if (type == NodeType::ThemeBody && at_kw("style") && !line_start_[pos_]
                    && !at_brace(pos_ - 1, '{')) {
                    // A style rule after an entry on its line: the rule is a statement, which a
                    // line holds alone.
                    if (speculative_ > 0) {
                        ok = false;
                        break;
                    }
                    Node e = open(NodeType::Error);
                    while (pos_ < limit_) {
                        skip_token_or_block(e);
                    }
                    n.children.push_back(std::move(e));
                    continue;
                }
                const std::size_t had = n.children.size();
                const bool parsed = (this->*item)(n);
                // A style rule is a statement; only a node this item added can be one.
                const bool entry = look
                    && !(n.children.size() > had && n.children.back().type == NodeType::StyleBlock);
                if (speculative_ > 0 && (!parsed || (!entry && statement_left_over(before)))) {
                    ok = false;
                    break;
                }
                if (!parsed && pos_ == before) {
                    skip_error(n, starts, type);
                }
                // Whatever is left of the statement's lines, after it or after its mistake.
                if (!entry) {
                    rest_of_statement(n, before);
                }
            }
            --nesting_;
            ok = ok && punct(n, "}");
            close(parent, std::move(n));
            return ok;
        }

        // ── Model ──

        /// The body of a model, a group or an element.
        bool model_body(Node& parent)
        {
            return body(
                parent, NodeType::ModelBody, &Parser::model_item, &Parser::starts_model_item);
        }

        /// Whether a statement of a model's body can be read here, tried by reading it.
        bool starts_model_item()
        {
            Node scratch;
            std::size_t saved = pos_;
            const bool saved_too_deep = tree_.nested_too_deep;
            ++speculative_;
            bool ok = model_item(scratch);
            --speculative_;
            pos_ = saved;
            tree_.nested_too_deep = saved_too_deep;
            return ok;
        }

        /// Whether a statement may start at the dot of an anchored name: at a line's start or
        /// right after a body's `{`. Mid-line, `web -> g .db` is a name split by a space, and
        /// reading `.db` as a statement of its own would hide that.
        [[nodiscard]] bool starts_an_anchored_statement() const
        {
            return at_line_start()
                || (pos_ > 0 && toks_[pos_ - 1].kind == Tok::Punct && text(toks_[pos_ - 1]) == "{");
        }

        /// One statement of a model's body: a group, a line, a scenario, an element or an old
        /// `port`, told apart by its first tokens.
        bool model_item(Node& parent)
        {
            if (at_root_anchor()) { // `.db -> web`
                return starts_an_anchored_statement()
                    && statement(parent, { &Parser::relationship });
            }
            if (!at_ident()) {
                return false;
            }
            if (at_named_relationship()) {
                return statement(parent, { &Parser::relationship });
            }
            if (at_kw("group")) {
                return statement(
                    parent, { &Parser::group, &Parser::element_decl, &Parser::relationship });
            }
            if (at_kw("port")) {
                return statement(
                    parent, { &Parser::port, &Parser::element_decl, &Parser::relationship });
            }
            // `login = scenario "…" { … }`: steps, not children, in the braces (`scenario:x` is a
            // library's kind).
            if (at_punct("=", 1) && at_ident(2) && text(tok(2)) == "scenario" && !at_punct(".", 3)
                && !at_library_colon(3)) {
                return statement(parent, { &Parser::scenario });
            }
            if (at_punct("=", 1)) {
                return statement(parent, { &Parser::element_decl, &Parser::relationship });
            }
            return statement(parent, { &Parser::relationship, &Parser::element_decl });
        }

        /// `web = container "Web app" …`, with its clauses and its body.
        bool element_decl(Node& parent)
        {
            Node n = open(NodeType::ElementDecl);
            bool ok = name(n) && punct(n, "=");
            if (ok) {
                if (at_ident()) {
                    ok = element_kind(n);
                } else {
                    ok = missing(n);
                }
            }
            if (ok) {
                label_opt(n);
                properties(n);
                if (at_punct("{")) {
                    ok = model_body(n);
                }
            }
            close(parent, std::move(n));
            return ok;
        }

        /// After a library's alias, at the `:` and the name the library gives (`uml:class`).
        bool library_name_rest(Node& parent, Node n)
        {
            leaf(n, NodeType::Punct);
            leaf(n, NodeType::Identifier);
            close(parent, std::move(n));
            return true;
        }

        /// A built-in kind (`container`) or a library's (`alias:kind`). A dotted one (`uml.class`,
        /// the old spelling) is read too, for lowering to say how it is written now.
        bool element_kind(Node& parent)
        {
            Node n = open(NodeType::ElementKind);
            leaf(n, NodeType::Identifier);
            bool ok = true;
            if (at_library_name()) {
                return library_name_rest(parent, std::move(n));
            }
            if (at_punct(".") && !at_root_anchor()) { // `.db` on the next line starts a statement
                leaf(n, NodeType::Punct);
                if (at_ident()) {
                    leaf(n, NodeType::Identifier);
                } else {
                    ok = missing(n);
                }
            }
            close(parent, std::move(n));
            return ok;
        }

        /// `name = a.b -> c`: a relationship with an explicit id, not an element whose kind is `a`.
        [[nodiscard]] bool at_named_relationship() const
        {
            if (!at_ident() || !at_punct("=", 1) || !at_reference(2)) {
                return false;
            }
            return at_arrow(past_name(2));
        }

        /// A relationship's arrow at token `ahead`: `->`, `->>`, `<->`, `-[kind]->`, `<-[kind]->`,
        /// or
        /// `-->`, which lowering reports (it is a sequence's reply).
        [[nodiscard]] bool at_arrow(std::size_t ahead = 0) const
        {
            return at_punct("->", ahead) || at_punct("->>", ahead) || at_punct("-->", ahead)
                || at_punct("<->", ahead) || at_punct("-[", ahead) || at_punct("<-[", ahead);
        }

        /// The arrow at_arrow found, as an Arrow node: its puncts and, between `-[` and `]->`, the
        /// kind's name.
        bool arrow(Node& parent)
        {
            if (!at_punct("-[") && !at_punct("<-[")) {
                wrapped(parent, NodeType::Arrow, NodeType::Punct);
                return true;
            }
            Node n = open(NodeType::Arrow);
            leaf(n, NodeType::Punct);
            bool ok = library_name(n) && punct(n, "]->");
            close(parent, std::move(n));
            return ok;
        }

        /// `(Name "=")? QName Arrow QName Label? Property*`
        bool relationship(Node& parent)
        {
            Node n = open(NodeType::Relationship);
            bool ok = true;
            if (at_ident() && at_punct("=", 1)) {
                ok = name(n) && punct(n, "=");
            }
            ok = ok && qualified_name(n);
            if (ok) {
                if (at_arrow()) {
                    ok = arrow(n);
                } else {
                    ok = missing(n);
                }
            }
            ok = ok && qualified_name(n);
            if (ok) {
                label_opt(n);
                properties(n);
            }
            close(parent, std::move(n));
            return ok;
        }

        /// The clauses after a declaration, as many as there are.
        void properties(Node& n)
        {
            for (;;) {
                const bool end = at_end_clause() || at_stray_fact();
                if (end
                    || at_any_kw({ "classifier", "shape", "tag", "description", "style", "prop" })
                    || at_clause_keyword() || at_member()) {
                    if (!attempt(n, end ? &Parser::end_clause : &Parser::property)) {
                        break;
                    }
                } else if (at_fact_clause() || at_bare_fact()) {
                    // A compartment's line whose word the kind declares as a fact is made one by
                    // lowering.
                    if (!attempt(n, &Parser::fact)) {
                        break;
                    }
                } else {
                    break;
                }
            }
        }

        /// An end's fact written without its end (`a -> b composite`): read as an end, so lowering
        /// can show the `source …` or `target …` to write.
        [[nodiscard]] bool at_stray_fact() const
        {
            return at_any_kw({ "navigable", "not", "composite", "shared", "owned", "qualifier" });
        }

        /// `source` or `target` as a clause: in a statement it always is one (a line that starts
        /// with either word and is not indented under the statement starts a statement of its own).
        [[nodiscard]] bool at_end_clause() const { return at_any_kw({ "source", "target" }); }

        /// `("source" | "target") String? EndFact*`: an end's role and its facts, all on the line
        /// of the keyword, so the next line always starts a clause or a statement of its own.
        /// Whatever else is on the line goes in as a fact too, a word or a text, for lowering to
        /// say what it should be (a misspelt fact, a role after the facts); the words that start
        /// another clause end the end. A stray fact's End has no `source` or `target` keyword.
        bool end_clause(Node& parent)
        {
            Node n = open(NodeType::End);
            // A stray fact may stand on a line of its own: its first word is read wherever it is.
            bool first = !at_any_kw({ "source", "target" });
            if (!first) {
                leaf(n, NodeType::Keyword);
            }
            if (!first && at_string() && !at_line_start()) {
                leaf(n, NodeType::String);
            }
            while (!at_end() && (first || !at_line_start())
                && (at_string() || (at_ident() && !at_clause_word()))) {
                first = false;
                Node fact = open(NodeType::EndFact);
                if (at_string()) {
                    leaf(fact, NodeType::String);
                } else {
                    const bool known = at_any_kw({ "multiplicity", "navigable", "not", "composite",
                        "shared", "owned", "qualifier" });
                    // A misspelt fact keeps the text written with it (`multiplicty "1"`).
                    const bool with_text = at_any_kw({ "multiplicity", "qualifier" }) || !known;
                    const bool negated = at_kw("not");
                    leaf(fact, NodeType::Keyword);
                    if (negated && !at_line_start() && at_kw("navigable")) {
                        leaf(fact, NodeType::Keyword);
                    }
                    if (with_text && !at_line_start() && at_string()) {
                        leaf(fact, NodeType::String);
                    }
                }
                close(n, std::move(fact));
            }
            close(parent, std::move(n));
            return true;
        }

        /// A fact clause: a name, then its one value on the same line (`trigger timer`, `condition
        /// "approved"`, `initiator shop.buyer`). Which names a kind has is the library's to say, so
        /// any name is one here, its value on its line.
        [[nodiscard]] bool at_fact_clause() const
        {
            return at_ident() && (at_reference(1) || at_string(1)) && !break_between(tok(), tok(1));
        }

        /// A fact's name with its value missing: a name after the declaration's head, on its line
        /// or on a line that continues it, that ends the line (`task = flow.task "T" loop`).
        /// Lowering says what it takes. (A word on a line of its own is a statement being typed:
        /// the fence ends the declaration before it.)
        [[nodiscard]] bool at_bare_fact() const { return at_ident() && line_ends_before(1); }

        /// Whether the line ends before the token `ahead`: a line break, a `}` or the end comes
        /// there.
        [[nodiscard]] bool line_ends_before(std::size_t ahead) const
        {
            return tok(ahead).kind == Tok::End || at_punct("}", ahead)
                || break_between(tok(ahead - 1), tok(ahead));
        }

        /// A fact's clause: a word the kind declares and its value, such as `trigger timer`.
        bool fact(Node& parent)
        {
            const bool bare = at_bare_fact();
            Node n = open(NodeType::Fact);
            wrapped(n, NodeType::Name, NodeType::Identifier);
            bool ok = true;
            if (at_string()) {
                leaf(n, NodeType::String);
            } else if (!bare) { // a bare one's missing value lowering reports
                ok = qualified_name(n);
            }
            close(parent, std::move(n));
            return ok;
        }

        /// A word that starts a clause of its own, which ends an end's facts. A compartment's word
        /// is not one: a line has no compartments, so on an end's line it reads as a fact the end
        /// does not say, whichever compartment it names.
        [[nodiscard]] bool at_clause_word() const
        {
            return at_any_kw({ "classifier", "shape", "tag", "description", "style", "prop", "on",
                "in", "source", "target" });
        }

        /// `multiplicity`, `on` or `in` as a clause, which in a statement each always is.
        [[nodiscard]] bool at_clause_keyword() const
        {
            return at_any_kw({ "multiplicity", "on", "in" });
        }

        /// A line of a compartment: its word and a string (`attribute "id: UUID"`, `literal
        /// "RED"`). `group "…" {` starts a statement instead, and the clauses above have words of
        /// their own. No compartment is named after a statement's word (`import "…"` after a block
        /// left open ends it) or a style key (a look written on the declaration, reported with the
        /// rest of the line).
        [[nodiscard]] bool at_member() const
        {
            return at_ident() && at_string(1) && is_compartment_name(text(tok()));
        }

        /// One clause, by its word: a `tag`, a `description`, an `in` and so on. Some old ones are
        /// read only to be reported.
        bool property(Node& parent)
        {
            auto word = text(tok());
            NodeType type = word == "classifier" ? NodeType::Classifier
                : word == "shape"                ? NodeType::Shape
                : word == "tag"                  ? NodeType::Tag
                : word == "description"          ? NodeType::Description
                : word == "style"                ? NodeType::StyleProp
                : word == "prop"                 ? NodeType::Prop
                : word == "multiplicity"         ? NodeType::Multiplicity
                : word == "on"                   ? NodeType::On
                : word == "in"                   ? NodeType::In
                                                 : NodeType::Member;
            Node n = open(type);
            leaf(n, NodeType::Keyword);
            bool ok;
            // An `on` or `in` whose names end with its line, as a list's do, is read: lowering says
            // what is missing.
            if ((type == NodeType::On || type == NodeType::In) && (at_end() || at_line_start())) {
                ok = true;
            } else if (type == NodeType::In) {
                ok = group_names(n);
            } else if (type == NodeType::Shape) {
                ok = library_name(n);
            } else if (type == NodeType::On) {
                ok = qualified_name(n);
            } else if (type == NodeType::Multiplicity) {
                // The old spelling, with any of its values: lowering shows the ends to write.
                for (int i = 0; i < 2 && !at_line_start() && at_string(); ++i) {
                    leaf(n, NodeType::String);
                }
                ok = true;
            } else if (type == NodeType::Prop) {
                ok = string_leaf(n) && string_leaf(n);
            } else {
                ok = string_leaf(n);
            }
            close(parent, std::move(n));
            return ok;
        }

        /// The names after `in`: one at least, then more on the same line until a clause starts
        /// (`in finance europe tag "x"`).
        bool group_names(Node& n)
        {
            bool ok = qualified_name(n);
            // A clause's word or an end's fact ends the list (the printer writes a top-level such
            // group first, a nested one by a longer path), unless a `.` follows: no clause goes on
            // with one, so `source.x` is a group's full id.
            while (ok && !at_line_start()
                && (at_root_anchor()
                    || (at_ident() && !(ends_a_group_list(text(tok())) && !at_punct(".", 1))
                        && !at_member()))) {
                ok = qualified_name(n);
            }
            return ok;
        }

        /// `group "Edge" { … }`.
        bool group(Node& parent)
        {
            Node n = open(NodeType::Group);
            bool ok = keyword(n, "group") && string_leaf(n, NodeType::Label) && model_body(n);
            close(parent, std::move(n));
            return ok;
        }

        /// `port p`, the old spelling of `p = port`, read so that lowering can say what to write.
        bool port(Node& parent)
        {
            Node n = open(NodeType::Port);
            bool ok = keyword(n, "port") && name(n);
            // `port p north`, the old spelling, read so that lowering can say what to write.
            if (ok && at_any_kw({ "north", "south", "east", "west" })) {
                wrapped(n, NodeType::PortSide, NodeType::Keyword);
            }
            close(parent, std::move(n));
            return ok;
        }

        // ── Views ──

        /// The body of a view.
        bool view_body(Node& parent)
        {
            return body(parent, NodeType::ViewBody, &Parser::view_item, &Parser::starts_view_item);
        }

        /// Whether a statement of a view's body can be read here, tried by reading it.
        bool starts_view_item()
        {
            // Not memoised: lists no longer ask it at each of their words (a list ends with its
            // line), so `order order order …` no longer makes it exponential. A list must not ask
            // it again.
            return (at_view_arrow() || (at_ident() && is_one_of(kViewKeywords, text(tok()))))
                && would_parse(&Parser::view_item);
        }

        /// A view's arrow from a decoration: `memo -> api` or `a1 = memo -> api`, a name and an
        /// arrow that start their line (the arrow reading wins over a keyword's: `note -> api`).
        /// The rest of a broken statement's line (`connector a -> b`) is no arrow. The arrow may
        /// go on a line indented under the name's, as any statement goes on.
        [[nodiscard]] bool at_view_arrow() const
        {
            if (!at_line_start() && text(toks_[pos_ - 1]) != "{") {
                return false;
            }
            if (at_named_relationship()) {
                return true;
            }
            if (!at_reference()) {
                return false;
            }
            const std::size_t i = past_name(0);
            if (!at_arrow(i) || pos_ + i >= toks_.size()) {
                return false;
            }
            const std::size_t arrow = pos_ + i;
            return !break_between(toks_[arrow - 1], toks_[arrow])
                || (line_start_[pos_] && line_start_[arrow] && indent_[arrow] > indent_[pos_]);
        }

        /// One statement of a view's body, by its first word.
        bool view_item(Node& parent)
        {
            if (at_view_arrow()) { // may start with `.`, an end read from the top level
                return statement(parent, { &Parser::view_arrow });
            }
            if (!at_ident()) {
                return false;
            }
            auto w = text(tok());
            Production p = w == "include" || w == "exclude"                 ? &Parser::selection
                : w == "layout"                                             ? &Parser::layout_stmt
                : w == "pin"                                                ? &Parser::pin
                : w == "align"                                              ? &Parser::align
                : w == "order"                                              ? &Parser::order
                : w == "route"                                              ? &Parser::route
                : w == "connector"                                          ? &Parser::connector
                : w == "size"                                               ? &Parser::resize
                : w == "rotate"                                             ? &Parser::rotate
                : w == "autonumber"                                         ? &Parser::autonumber
                : w == "theme"                                              ? &Parser::theme_decl
                : w == "notation"                                           ? &Parser::notation_decl
                : w == "note" || w == "text" || w == "box" || w == "legend" ? &Parser::decoration
                                                                            : nullptr;
            if (!p) {
                return false;
            }
            return statement(parent, { p });
        }

        /// Whether a list of names goes on: with a word on its line that is not one of the
        /// `stop_words` (`horizontally`, `style`). A list ends with its line, so the next line,
        /// even one indented under the statement, never adds a name to it; and since a line holds
        /// one statement, every word on it is a name (`include api layout web` lists three).
        bool list_continues(std::initializer_list<std::string_view> stop_words = { })
        {
            if (at_root_anchor()) {
                return !at_line_start();
            }
            if (!at_ident() || at_line_start()) {
                return false;
            }
            auto w = text(tok());
            for (auto s : stop_words) {
                if (w == s) {
                    return false;
                }
            }
            return true;
        }

        /// `include` or `exclude`, then selectors: `*`, `**` (with the scope's neighbours), an
        /// element or a kind (`container`), a kind and a tag (`container tag "x"`), or a tag (`tag
        /// "x"`), as style blocks select.
        bool selection(Node& parent)
        {
            bool include = at_kw("include");
            Node n = open(include ? NodeType::Include : NodeType::Exclude);
            leaf(n, NodeType::Keyword);
            int count = 0;
            bool ok = true;
            while (true) {
                if (at_line_start()) {
                    break; // a list ends with its line, the first name's too
                }
                if (at_punct("*") || at_punct("**")) {
                    wrapped(n, NodeType::Wildcard, NodeType::Punct);
                } else if (at_kw("tag") || list_continues()) {
                    if (!name_or_selector(n)) {
                        ok = false;
                        break;
                    }
                } else {
                    break;
                }
                ++count;
            }
            if (ok && count == 0) {
                ok = missing(n);
            }
            close(parent, std::move(n));
            return ok;
        }

        /// An element's name, or what picks elements by kind and tag: `tag "x"`, `container tag
        /// "x"`, a library's kind (`c4:container tag "x"`) too. `tag` is a keyword here as in a
        /// style rule: nothing can be called `tag`. One on the next line starts a statement.
        bool name_or_selector(Node& n)
        {
            const bool tag = at_kw("tag");
            const std::size_t after = tag ? 0 : past_name(0);
            if (!tag && !(at_kw("tag", after) && same_line(after))) {
                return qualified_name(n);
            }
            Node sel = open(NodeType::ViewSelector);
            const bool ok = (tag || qualified_name(sel)) && selector_tag(sel);
            close(n, std::move(sel));
            return ok;
        }

        /// `tag "…"` into a selector, at `tag`; false when the text in quotes is missing.
        bool selector_tag(Node& sel)
        {
            Node tag = open(NodeType::Tag);
            leaf(tag, NodeType::Keyword);
            bool ok = string_leaf(tag);
            close(sel, std::move(tag));
            return ok;
        }

        /// `layout layered direction right spacing 60`, or `layout of shop …` for one container.
        bool layout_stmt(Node& parent)
        {
            Node n = open(NodeType::LayoutStmt);
            leaf(n, NodeType::Keyword);
            bool ok = true;
            const bool scoped = at_kw("of");
            // `layout direction right`, `layout spacing 60`: the view's default algorithm. A
            // value is read where the option loop below reads it after an algorithm; a word on the
            // next line that is no direction starts a statement, and `direction` waits for it.
            const bool unnamed = !scoped
                && ((at_kw("direction") && at_ident(1)
                        && (same_line(1) || direction_named(text(tok(1)))))
                    || (at_kw("spacing") && at_number(1)));
            if (scoped) {
                // `layout of api direction right`: the layout of one container's children.
                leaf(n, NodeType::Keyword);
                ok = qualified_name(n);
            } else if (!unnamed) {
                ok = at_ident() || missing(n);
                if (ok) {
                    wrapped(n, NodeType::Algorithm, NodeType::Identifier);
                }
            }
            while (ok) {
                if (scoped && at_kw("direction") && !(at_ident(1) && same_line(1))) {
                    // `layout of x direction` cut short: the word is read, and lowering asks for
                    // the rest, rather than the next line's keyword taken for a direction.
                    Node opt = open(NodeType::DirectionOption);
                    leaf(opt, NodeType::Keyword);
                    close(n, std::move(opt));
                    break;
                }
                if (at_kw("direction") && at_ident(1)) {
                    // A container's direction, or a view's without an algorithm, is what its
                    // statement starts with, so a wrong word on its line is read for lowering to
                    // name; after an algorithm it ends the statement, as it always has.
                    if (!direction_named(text(tok(1))) && !(scoped || (unnamed && same_line(1)))) {
                        break;
                    }
                    Node opt = open(NodeType::DirectionOption);
                    leaf(opt, NodeType::Keyword);
                    wrapped(opt, NodeType::Direction, NodeType::Keyword);
                    close(n, std::move(opt));
                } else if (at_kw("spacing") && at_number(1)) {
                    Node opt = open(NodeType::SpacingOption);
                    leaf(opt, NodeType::Keyword);
                    leaf(opt, NodeType::Number);
                    close(n, std::move(opt));
                } else {
                    break;
                }
            }
            close(parent, std::move(n));
            return ok;
        }

        /// Whether the size of a pin or a decoration starts here, finished or not. On an indented
        /// line of its own, `size a 200, 80` is an element's, indented by mistake.
        [[nodiscard]] bool at_size() const
        {
            return at_kw("size") && !(at_line_start() && at_reference(1) && same_line(1));
        }

        /// `size 200, 80` in the line of a pin or a decoration. Without numbers it is its word
        /// alone, so that what replaces or removes it stays on its line.
        bool own_size(Node& parent)
        {
            Node n = open(NodeType::Size);
            leaf(n, NodeType::Keyword);
            const bool ok = at_number() ? coord(n) : missing(n);
            close(parent, std::move(n));
            return ok;
        }

        /// `first` or `last` ending a `pin`'s line (or followed by the block's `}`): the end of the
        /// flow its names go to. Anywhere else it is a name, so an element may be called `first`.
        [[nodiscard]] bool at_flow_end() const
        {
            if (!(at_kw("first") || at_kw("last")) || at_line_start()) {
                return false;
            }
            return tok(1).kind == Tok::End || !same_line(1) || at_punct("}", 1);
        }

        /// `pin web below api`, `pin web left of api`, `pin web at 40, 80`, or `pin a b c
        /// first|last`, whose list also takes selectors (`pin tag "db" last`).
        bool pin(Node& parent)
        {
            Node n = open(NodeType::Pin);
            leaf(n, NodeType::Keyword);
            bool ok = name_or_selector(n);
            if (ok) {
                // `pin a b c first`: more names, then the end of the flow; the other forms take one
                // name.
                while (ok && at_ident() && !at_line_start() && !at_flow_end() && !at_kw("below")
                    && !at_kw("above") && !((at_kw("left") || at_kw("right")) && at_kw("of", 1))
                    && !at_kw("at")) {
                    ok = name_or_selector(n);
                }
                const bool listed = n.child(NodeType::ViewSelector)
                    || std::ranges::count(n.children, NodeType::QualifiedName, &Node::type) > 1;
                if (!ok) {
                } else if (at_flow_end()) {
                    wrapped(n, NodeType::FlowEnd, NodeType::Keyword);
                } else if (listed) {
                    ok = missing(n);
                } else if (at_kw("below") || at_kw("above")) {
                    Node p = open(NodeType::Placement);
                    leaf(p, NodeType::Keyword);
                    close(n, std::move(p));
                    ok = qualified_name(n);
                } else if ((at_kw("left") || at_kw("right")) && at_kw("of", 1)) {
                    Node p = open(NodeType::Placement);
                    leaf(p, NodeType::Keyword);
                    leaf(p, NodeType::Keyword);
                    close(n, std::move(p));
                    ok = qualified_name(n);
                } else if (at_kw("at")) {
                    leaf(n, NodeType::Keyword);
                    ok = coord(n) && (!at_size() || own_size(n));
                } else {
                    ok = missing(n);
                }
            }
            close(parent, std::move(n));
            return ok;
        }

        /// `size a 200, 80`
        bool resize(Node& parent)
        {
            Node n = open(NodeType::Resize);
            leaf(n, NodeType::Keyword);
            bool ok = qualified_name(n) && coord(n);
            close(parent, std::move(n));
            return ok;
        }

        /// `rotate a 30` (degrees, clockwise)
        bool rotate(Node& parent)
        {
            Node n = open(NodeType::Rotate);
            leaf(n, NodeType::Keyword);
            bool ok = qualified_name(n) && (at_number() || missing(n));
            if (ok) {
                leaf(n, NodeType::Number);
            }
            close(parent, std::move(n));
            return ok;
        }

        /// `route pay …` (a named relationship) or `route a -> b #2 …` (the second line from a to
        /// b), then the bend points, exit and entry. `route "id"`, the old spelling, parses so that
        /// the lowering can say what to write.
        bool route(Node& parent)
        {
            Node n = open(NodeType::Route);
            leaf(n, NodeType::Keyword);
            bool ok = at_string() ? string_leaf(n) : line_ref(n);
            if (ok && at_kw("via") && at_number(1)) {
                leaf(n, NodeType::Keyword);
                ok = coord(n);
                while (ok && at_number()) {
                    ok = coord(n);
                }
            }
            if (ok && at_kw("from") && at_number(1)) {
                Node e = open(NodeType::Exit);
                leaf(e, NodeType::Keyword);
                ok = coord(e);
                close(n, std::move(e));
            }
            if (ok && at_kw("to") && at_number(1)) {
                Node e = open(NodeType::Entry);
                leaf(e, NodeType::Keyword);
                ok = coord(e);
                close(n, std::move(e));
            }
            close(parent, std::move(n));
            return ok;
        }

        /// The line a `route` or a `connector` names: its name, or its ends and an optional `#n`
        /// (`a -> b #2`, the second line from a to b).
        bool line_ref(Node& n)
        {
            if (!at_reference()) {
                return missing(n);
            }
            bool ok = qualified_name(n);
            if (ok && at_arrow()) {
                ok = arrow(n) && qualified_name(n);
                if (ok && at_punct("#") && at_number(1)) {
                    Node index = open(NodeType::RouteIndex);
                    leaf(index, NodeType::Punct);
                    leaf(index, NodeType::Number);
                    close(n, std::move(index));
                }
            }
            return ok;
        }

        /// `connector "A" pay` or `connector "A" a -> b #2`: the line drawn as connectors labelled
        /// A.
        bool connector(Node& parent)
        {
            Node n = open(NodeType::Connector);
            leaf(n, NodeType::Keyword);
            bool ok = string_leaf(n) && line_ref(n);
            close(parent, std::move(n));
            return ok;
        }

        /// `align a b c [horizontally|vertically]` and `order a b c`: two names or more. With
        /// `selectors`, one selector is enough (`align tag "db"`).
        bool name_list(Node& n, std::initializer_list<std::string_view> stop_words, bool selectors)
        {
            auto item = [&] { return selectors ? name_or_selector(n) : qualified_name(n); };
            bool ok = at_line_start() ? missing(n) : item(); // a list ends with its line
            int count = ok ? 1 : 0;
            while (ok && list_continues(stop_words)) {
                ok = item();
                ++count;
            }
            if (ok && count < 2 && !n.child(NodeType::ViewSelector)) {
                ok = missing(n);
            }
            return ok;
        }

        /// `align web api horizontally`, `align tag "db"`.
        bool align(Node& parent)
        {
            Node n = open(NodeType::Align);
            leaf(n, NodeType::Keyword);
            bool ok = name_list(n, { "horizontally", "vertically" }, true);
            if (ok && at_any_kw({ "horizontally", "vertically" })) {
                wrapped(n, NodeType::Axis, NodeType::Keyword);
            }
            close(parent, std::move(n));
            return ok;
        }

        /// `order web api db`.
        bool order(Node& parent)
        {
            Node n = open(NodeType::Order);
            leaf(n, NodeType::Keyword);
            bool ok = name_list(n, { }, false);
            close(parent, std::move(n));
            return ok;
        }

        /// Whether a legend's anchor, its size or its look string starts here, finished or not:
        /// `below`, `left`, `at`, `size`, `style "…"`. Such a word is not its name, so an
        /// unfinished anchor says what it lacks.
        bool at_legend_part()
        {
            return at_kw("below") || at_kw("above") || at_kw("left") || at_kw("right")
                || at_kw("at") || at_kw("size") || (at_kw("style") && at_string(1));
        }

        /// `note [name] "text" [anchor] [size w, h] [{ look }]`, `text …` the same,
        /// `box [name] ["label"] (around a b … | at x, y size w, h) [{ look }]` and
        /// `legend [name] [anchor] [size w, h] [{ look }]`, where an anchor is `below|above|left
        /// of|right of <element>` or `at x, y` and the look is a style block's `key value` entries.
        bool decoration(Node& parent)
        {
            auto w = text(tok());
            bool is_box = w == "box";
            bool is_legend = w == "legend";
            Node n = open(w == "note" ? NodeType::ViewNote
                    : w == "text"     ? NodeType::ViewText
                    : is_legend       ? NodeType::ViewLegend
                                      : NodeType::ViewBox);
            leaf(n, NodeType::Keyword);
            // A name only when a label or the box's anchor follows it: `box around …` has none. A
            // legend has no label, so a word on its line that starts no other part is its name.
            if (is_legend) {
                if (at_ident() && !at_line_start() && !at_legend_part()) {
                    name(n);
                }
                if (at_string()) {
                    string_leaf(
                        n, NodeType::Label); // read so that the lowering can say it has none
                }
            } else if (at_ident()
                && (at_string(1) || (is_box && (at_kw("around", 1) || at_kw("at", 1))))
                && !(is_box && (at_kw("around") || at_kw("at")))) {
                name(n);
            }
            bool ok = true;
            if (!is_legend) { // a legend has no text: it lists what the view draws
                if (at_string()) {
                    ok = string_leaf(n, NodeType::Label);
                } else if (!is_box) {
                    ok = missing(n);
                }
            }
            const bool around = ok && is_box && at_kw("around");
            if (around) {
                Node a = open(NodeType::Around);
                leaf(a, NodeType::Keyword);
                ok = at_line_start() ? missing(a) : qualified_name(a); // a list ends with its line
                // Its `size 200, 80` is read so that the lowering can say it takes none.
                while (ok && list_continues({ "style" }) && !(at_kw("size") && at_number(1))) {
                    ok = qualified_name(a);
                }
                close(n, std::move(a));
            } else if (ok && !is_box && (at_kw("below") || at_kw("above"))) {
                Node p = open(NodeType::Placement);
                leaf(p, NodeType::Keyword);
                close(n, std::move(p));
                ok = qualified_name(n);
            } else if (ok && !is_box && (at_kw("left") || at_kw("right"))
                && (at_kw("of", 1) || is_legend)) {
                Node p = open(NodeType::Placement);
                leaf(p, NodeType::Keyword);
                if (at_kw("of")) {
                    leaf(p, NodeType::Keyword);
                } else {
                    ok = missing(p); // a legend's `left` without its `of`
                }
                close(n, std::move(p));
                if (ok) {
                    ok = qualified_name(n);
                }
            } else if (ok && at_kw("at") && (at_number(1) || is_legend)) {
                leaf(n, NodeType::Keyword);
                ok = coord(n);
            } else if (ok && is_box) {
                ok = missing(n);
            }
            if (ok && at_size()) {
                ok = own_size(n);
            } else if (ok && is_box && !around) {
                ok = missing(n);
            }
            if (ok) {
                decoration_look(n);
            }
            close(parent, std::move(n));
            return ok;
        }

        /// A decoration's look after its anchor: `{ key value … }`, or `style "…"`, which is read
        /// only so that the lowering can show the block to write instead.
        void decoration_look(Node& n)
        {
            if (at_kw("style") && at_string(1)) {
                Node st = open(NodeType::StyleProp);
                leaf(st, NodeType::Keyword);
                string_leaf(st);
                close(n, std::move(st));
            }
            // Once the decoration itself has parsed, a broken look does not make it another
            // statement: the block is read for real, so its errors land inside it and the
            // decoration stands.
            if (at_punct("{")) {
                const int saved = std::exchange(speculative_, 0);
                body(n, NodeType::StyleBody, &Parser::style_decl, &Parser::starts_style_decl);
                speculative_ = saved;
            }
        }

        /// `[name =] a -> b [{ look }]` in a view: a line between two decorations, or a decoration
        /// and an element, written as a relationship is in the model. Any relationship arrow is
        /// read (`->>`, `-[kind]->`), so that the lowering can say that a view's arrow takes `->`.
        bool view_arrow(Node& parent)
        {
            Node n = open(NodeType::ViewArrow);
            bool ok = true;
            if (at_ident() && at_punct("=", 1)) {
                ok = name(n) && punct(n, "=");
            }
            ok = ok && qualified_name(n);
            if (ok) {
                ok = at_arrow() ? arrow(n) : missing(n);
            }
            if (ok) {
                // On a line indented under the arrow's, the target goes on with it: the
                // statement's fence ends at any other line.
                ok = at_reference() ? qualified_name(n) : missing(n);
            }
            if (ok) {
                decoration_look(n);
            }
            close(parent, std::move(n));
            return ok;
        }

        /// `login = scenario "Log in" { … }`.
        bool scenario(Node& parent)
        {
            Node n = open(NodeType::Scenario);
            bool ok = name(n) && punct(n, "=") && keyword(n, "scenario");
            if (ok) {
                label_opt(n);
                if (at_punct("{")) {
                    ok = seq_body(n);
                }
            }
            close(parent, std::move(n));
            return ok;
        }

        // ── Sequences ──

        /// The body of a scenario, a frame's section or a coregion.
        bool seq_body(Node& parent)
        {
            return body(parent, NodeType::SeqBody, &Parser::seq_item, &Parser::starts_seq_item);
        }

        /// Whether a step can be read here, tried by reading it.
        bool starts_seq_item()
        {
            Node scratch;
            std::size_t saved = pos_;
            const bool saved_too_deep = tree_.nested_too_deep;
            ++speculative_;
            bool ok = seq_item(scratch);
            --speculative_;
            pos_ = saved;
            tree_.nested_too_deep = saved_too_deep;
            return ok;
        }

        /// Whether the word names a frame, such as `alt` or `loop`.
        static bool is_frame_kind(std::string_view w) { return is_frame_kind_name(w); }

        /// One step of a scenario: by its first word, or else a message.
        bool seq_item(Node& parent)
        {
            // `[ -> web "call"`: a message through the scenario's frame. A `]` that starts one is
            // read as one too, so that lowering can say which side it belongs on.
            if (at_punct("[") || at_punct("]")
                || (at_root_anchor() && starts_an_anchored_statement())) {
                return statement(parent, { &Parser::message });
            }
            if (!at_ident()) {
                return false;
            }
            // `sent = user -> web "Log in"`: a named message.
            if (at_punct("=", 1)) {
                return statement(parent, { &Parser::message });
            }
            auto w = text(tok());
            // `autonumber` belongs to the scenario's view; as a step it is unexpected (with a
            // hint), not a message from an element of that name.
            if (w == "autonumber" && !at_punct("->", 1) && !at_punct("->>", 1)
                && !at_punct("-->", 1) && !at_punct(".", 1) && !at_punct("<->", 1)
                && !at_punct("-[", 1) && !at_punct("<-[", 1)) {
                return false;
            }
            // The step words are the ones completion offers (kStepKeywords).
            Production p = is_frame_kind(w)               ? &Parser::frame
                : !is_one_of(kStepKeywords, w)            ? nullptr
                : w == "activate" || w == "deactivate"    ? &Parser::activation
                : w == "destroy"                          ? &Parser::destroy
                : w == "note"                             ? &Parser::seq_note
                : w == "divider" || w == "delay"          ? &Parser::marker
                : w == "ref"                              ? &Parser::ref
                : w == "coregion"                         ? &Parser::coregion
                : w == "continuation" || w == "invariant" ? &Parser::over_label
                : w == "time"                             ? &Parser::time_constraint
                : w == "duration"                         ? &Parser::duration_constraint
                                                          : nullptr;
            // A step's word alone on its line is that step with its name missing, not a message
            // from an element of that name.
            if (p && !same_line(1)) {
                return statement(parent, { p });
            }
            if (p) {
                return statement(parent, { p, &Parser::message });
            }
            // `sent before got`: a general ordering of two named messages. A step's own word comes
            // first, so `destroy before` destroys a participant named before.
            if (at_kw("before", 1)) {
                return statement(parent, { &Parser::general_order });
            }
            return statement(parent, { &Parser::message });
        }

        /// `user -> web "Log in"`, with a name before it or not.
        bool message(Node& parent)
        {
            Node n = open(NodeType::Message);
            bool ok = true;
            if (at_ident() && at_punct("=", 1)) {
                ok = name(n) && punct(n, "=");
            }
            ok = ok && message_end(n);
            if (ok) {
                if (at_punct("->") || at_punct("->>") || at_punct("-->")) {
                    wrapped(n, NodeType::MessageArrow, NodeType::Punct);
                } else {
                    ok = missing(n);
                }
            }
            // `-> new session`: the message creates its target (`-> new` alone sends to an element
            // `new`).
            if (ok && at_kw("new") && at_reference(1) && !break_between(tok(), tok(1))) {
                leaf(n, NodeType::Keyword);
            }
            ok = ok && message_end(n);
            if (ok) {
                label_opt(n);
            }
            close(parent, std::move(n));
            return ok;
        }

        /// A message's end: a participant, or `[` or `]` for the scenario's frame.
        bool message_end(Node& n)
        {
            if (at_punct("[") || at_punct("]")) {
                leaf(n, NodeType::Gate);
                return true;
            }
            return qualified_name(n);
        }

        /// `destroy web`.
        bool destroy(Node& parent)
        {
            Node n = open(NodeType::Destroy);
            leaf(n, NodeType::Keyword);
            bool ok = qualified_name_on_line(n);
            close(parent, std::move(n));
            return ok;
        }

        /// `coregion over web { … }`
        bool coregion(Node& parent)
        {
            Node n = open(NodeType::Coregion);
            leaf(n, NodeType::Keyword);
            bool ok = keyword(n, "over") && qualified_name(n) && seq_body(n);
            close(parent, std::move(n));
            return ok;
        }

        /// `continuation "Logged in" over user web`, `invariant "{balance >= 0}" over web`: the
        /// text first, as a note's and a ref's.
        bool over_label(Node& parent)
        {
            Node n = open(at_kw("continuation") ? NodeType::Continuation : NodeType::Invariant);
            leaf(n, NodeType::Keyword);
            bool ok = string_leaf(n, NodeType::Label) && keyword(n, "over") && participants(n);
            close(parent, std::move(n));
            return ok;
        }

        /// `time "{t..t+3}" at sent`
        bool time_constraint(Node& parent)
        {
            Node n = open(NodeType::TimeConstraint);
            leaf(n, NodeType::Keyword);
            bool ok = string_leaf(n, NodeType::Label) && keyword(n, "at") && name_on_line(n);
            close(parent, std::move(n));
            return ok;
        }

        /// `duration "{0..13}" from sent to got`
        bool duration_constraint(Node& parent)
        {
            Node n = open(NodeType::DurationConstraint);
            leaf(n, NodeType::Keyword);
            bool ok = string_leaf(n, NodeType::Label) && keyword(n, "from") && name_on_line(n)
                && keyword(n, "to") && name_on_line(n);
            close(parent, std::move(n));
            return ok;
        }

        /// `sent before got`
        bool general_order(Node& parent)
        {
            Node n = open(NodeType::GeneralOrder);
            bool ok = name(n) && keyword(n, "before") && name_on_line(n);
            close(parent, std::move(n));
            return ok;
        }

        /// `activate web` or `deactivate web`.
        bool activation(Node& parent)
        {
            Node n = open(at_kw("activate") ? NodeType::Activate : NodeType::Deactivate);
            leaf(n, NodeType::Keyword);
            bool ok = qualified_name_on_line(n);
            close(parent, std::move(n));
            return ok;
        }

        /// `note "text" over a b`, `note "text" left of a`: the text first, as in a view.
        bool seq_note(Node& parent)
        {
            Node n = open(NodeType::SeqNote);
            leaf(n, NodeType::Keyword);
            // The old order, `note over a b "text"`, is read whole, so that the lowering reports it
            // once with the step to write.
            const bool old_order
                = !at_string() && (at_kw("over") || at_kw("left") || at_kw("right"));
            bool ok = old_order || string_leaf(n, NodeType::Label);
            if (ok && at_kw("over")) {
                wrapped(n, NodeType::NoteOver, NodeType::Keyword);
                ok = participants(n);
            } else if (ok && (at_kw("left") || at_kw("right"))) {
                wrapped(n, NodeType::NoteSide, NodeType::Keyword);
                ok = keyword(n, "of") && qualified_name(n);
            } else if (ok) {
                ok = missing(n);
            }
            if (ok && old_order) {
                ok = string_leaf(n, NodeType::Label);
            }
            close(parent, std::move(n));
            return ok;
        }

        /// The names after `over`: one at least, and more on the same line, since the next step can
        /// start with a name too.
        bool participants(Node& n)
        {
            bool ok = qualified_name(n);
            while (ok && at_reference() && !at_line_start()) {
                ok = qualified_name(n);
            }
            return ok;
        }

        /// `divider "Later"` or `delay "an hour"`; the text may be missing.
        bool marker(Node& parent)
        {
            Node n = open(at_kw("divider") ? NodeType::Divider : NodeType::Delay);
            leaf(n, NodeType::Keyword);
            label_opt(n);
            close(parent, std::move(n));
            return true;
        }

        /// `ref "Pay" over web api`.
        bool ref(Node& parent)
        {
            Node n = open(NodeType::Ref);
            leaf(n, NodeType::Keyword);
            // The old order, `ref over a b "label"`, is read whole, as a note's is.
            bool ok;
            if (!at_string() && at_kw("over")) {
                ok = keyword(n, "over") && participants(n) && string_leaf(n, NodeType::Label);
            } else {
                ok = string_leaf(n, NodeType::Label) && keyword(n, "over") && participants(n);
            }
            close(parent, std::move(n));
            return ok;
        }

        /// `autonumber`.
        bool autonumber(Node& parent)
        {
            Node n = open(NodeType::Autonumber);
            leaf(n, NodeType::Keyword);
            close(parent, std::move(n));
            return true;
        }

        /// A frame with its sections: `alt "paid" { … } else "failed" { … }`.
        bool frame(Node& parent)
        {
            Node n = open(NodeType::Frame);
            wrapped(n, NodeType::FrameKind, NodeType::Keyword);
            label_opt(n);
            bool ok = seq_body(n);
            while (ok && at_kw("else")) {
                wrapped(n, NodeType::Else, NodeType::Keyword);
                label_opt(n);
                ok = seq_body(n);
            }
            close(parent, std::move(n));
            return ok;
        }

        std::string_view s_;
        std::vector<LexToken> toks_;
        Tree tree_;
        std::size_t pos_ = 0;
        int speculative_ = 0;
        std::size_t nesting_ = 0; ///< how many bodies are open around the current token
        std::vector<std::uint8_t> line_start_;
        std::vector<std::uint32_t> indent_;
        std::vector<std::uint32_t> close_of_;
        std::vector<std::uint32_t> stop_;
        std::size_t limit_ = 0; ///< the current statement's fence (see statement_end)
        LexToken fence_;
        std::unordered_map<std::size_t, std::pair<std::size_t, bool>>
            top_level_memo_; ///< pos: fence, answer
    };

} // namespace

Tree parse_syntax(std::string_view source) { return Parser(source).run(); }

namespace {

    /// The blanks `at`'s line starts with, up to `at`: their width, as line_indentation counts it,
    /// and where they end.
    std::pair<std::size_t, std::size_t> leading_blanks(std::string_view s, std::size_t at)
    {
        at = std::min(at, s.size());
        std::size_t start = at == 0 ? std::string_view::npos : s.rfind('\n', at - 1);
        start = start == std::string_view::npos ? 0 : start + 1;
        std::size_t width = 0;
        std::size_t i = start;
        while (i < at) {
            const char c = s[i];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v') {
                // The common case, with no compare: no ASCII blank starts a no-break space or a
                // BOM.
                ++i;
                ++width;
            } else if (c == '\xC2' && s.compare(i, 2, "\xC2\xA0") == 0) {
                i += 2;
                ++width;
            } else if (c == '\xEF' && s.compare(i, 3, "\xEF\xBB\xBF") == 0) {
                i += 3; // the byte order mark takes no column
            } else {
                break;
            }
        }
        return { width, i };
    }

} // namespace

std::size_t line_indentation(std::string_view s, std::size_t at)
{
    return leading_blanks(s, at).first;
}

std::string_view line_blanks(std::string_view s, std::size_t at)
{
    at = std::min(at, s.size());
    const std::size_t start = at == 0 ? std::string_view::npos : s.rfind('\n', at - 1);
    const std::size_t from = start == std::string_view::npos ? 0 : start + 1;
    return s.substr(from, leading_blanks(s, at).second - from);
}

bool starts_its_line(std::string_view s, const std::vector<Comment>& comments, std::size_t at)
{
    std::size_t i = std::min(at, s.size());
    while (true) {
        // Back over the blanks the lexer skips (a line break ends them).
        while (i > 0) {
            const char c = s[i - 1];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v') {
                --i;
            } else if (i >= 2 && s.compare(i - 2, 2, "\xC2\xA0") == 0) {
                i -= 2;
            } else if (i >= 3 && s.compare(i - 3, 3, "\xEF\xBB\xBF") == 0) {
                i -= 3;
            } else {
                break;
            }
        }
        if (i == 0 || s[i - 1] == '\n') {
            return true;
        }
        // And over a comment that ends there, which is no token: the line starts before it.
        auto c
            = std::ranges::lower_bound(comments, static_cast<std::uint32_t>(i), { }, &Comment::to);
        if (c == comments.end() || c->to != i) {
            return false;
        }
        // A line break inside a block comment lies between the tokens around it, as break_between
        // sees it: the token after the comment starts its line.
        if (c->block && s.substr(c->from, c->to - c->from).find('\n') != std::string_view::npos) {
            return true;
        }
        i = c->from;
    }
}

bool continues_statement(
    std::string_view s, const std::vector<Comment>& comments, std::size_t statement, std::size_t at)
{
    return starts_its_line(s, comments, statement)
        && line_indentation(s, at) > line_indentation(s, statement);
}

Lexed lex_source(std::string_view source)
{
    Lexed out;
    std::vector<LexToken> tokens;
    lex(source, tokens, out.comments, out.unclosed_block_string);
    out.tokens.reserve(tokens.size());
    for (const LexToken& t : tokens) {
        using K = Lexeme::Kind;
        K kind = K::Invalid;
        switch (t.kind) {
        case Tok::Ident:
            kind = K::Identifier;
            break;
        case Tok::String:
            kind = K::String;
            break;
        case Tok::Number:
            kind = K::Number;
            break;
        case Tok::Punct:
            kind = K::Punct;
            break;
        case Tok::Invalid:
            kind = K::Invalid;
            break;
        case Tok::End:
            continue;
        }
        out.tokens.push_back({ kind, t.from, t.to });
    }
    return out;
}

} // namespace dd::dsl

#include "diadraw/dsl/format.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "diadraw/dsl/syntax.hpp"

#include "line_break.hpp"

namespace dd::dsl {

namespace {

    enum class Kind : std::uint8_t {
        Word, ///< an identifier or a number
        Punct, ///< `{ } = . , * -> --> <-> ->> -[ <-[ ]->`
        String, ///< a closed string, one-line or block
        LineComment, ///< `// …`, without the line break
        BlockComment, ///< `/* … */`
        Other, ///< a character that is no token, or a one-line string that is not closed
        Rest, ///< an unclosed block string or block comment: everything to the end
    };

    struct Piece {
        Kind kind = Kind::Other;
        std::uint32_t from = 0;
        std::uint32_t to = 0;
        /// Line breaks between the piece before and this one (for the first piece, before it).
        std::uint32_t breaks = 0;
        /// `{` count minus `}` count before this piece (never below 0 along the way).
        std::uint32_t depth = 0;
    };

    constexpr std::string_view kBom = "\xEF\xBB\xBF";

    /// The lexer's tokens and comments (syntax.hpp) as one list in source order, with the line
    /// breaks and brace depth before each. The pieces are exactly what the parser reads, so the
    /// formatter changes only what lies between them.
    std::vector<Piece> scan(std::string_view s)
    {
        Lexed lexed = lex_source(s);
        std::vector<Piece> out;
        out.reserve(lexed.tokens.size() + lexed.comments.size());
        auto token = lexed.tokens.begin();
        auto comment = lexed.comments.begin();
        while (token != lexed.tokens.end() || comment != lexed.comments.end()) {
            Piece p;
            if (comment == lexed.comments.end()
                || (token != lexed.tokens.end() && token->from < comment->from)) {
                p.from = token->from;
                p.to = token->to;
                switch (token->kind) {
                case Lexeme::Kind::Identifier:
                case Lexeme::Kind::Number:
                    p.kind = Kind::Word;
                    break;
                case Lexeme::Kind::Punct:
                    p.kind = Kind::Punct;
                    break;
                case Lexeme::Kind::String:
                    p.kind = Kind::String;
                    break;
                case Lexeme::Kind::Invalid:
                    p.kind = lexed.unclosed_block_string == token->from ? Kind::Rest : Kind::Other;
                    break;
                }
                ++token;
            } else {
                p.from = comment->from;
                p.to = comment->to;
                std::string_view text = s.substr(p.from, p.to - p.from);
                if (!comment->block) {
                    p.kind = Kind::LineComment;
                    // Spaces and a `\r` before the line break end the line, not the comment.
                    while (p.to > p.from + 2
                        && (s[p.to - 1] == ' ' || s[p.to - 1] == '\t' || s[p.to - 1] == '\r')) {
                        --p.to;
                    }
                } else {
                    p.kind = text.size() >= 4 && text.ends_with("*/") ? Kind::BlockComment
                                                                      : Kind::Rest;
                }
                ++comment;
            }
            const std::uint32_t after = out.empty() ? 0 : out.back().to;
            p.breaks = static_cast<std::uint32_t>(
                std::count(s.begin() + after, s.begin() + p.from, '\n'));
            p.depth = out.empty() ? 0 : out.back().depth;
            if (!out.empty() && out.back().kind == Kind::Punct
                && out.back().to - out.back().from == 1) {
                char c = s[out.back().from];
                if (c == '{') {
                    ++p.depth;
                } else if (c == '}' && p.depth > 0) {
                    --p.depth;
                }
            }
            out.push_back(p);
            if (p.kind == Kind::Rest) {
                break; // runs to the end
            }
        }
        return out;
    }

    /// Where each piece starts, to find the piece at or after a source offset.
    class PieceIndex {
    public:
        /// Notes where each piece starts, for searching by place.
        explicit PieceIndex(const std::vector<Piece>& pieces)
        {
            froms_.reserve(pieces.size());
            for (const auto& p : pieces) {
                froms_.push_back(p.from);
            }
        }
        /// The first piece that starts at or after `offset`; the number of pieces when none does.
        [[nodiscard]] std::size_t first_at(std::uint32_t offset) const
        {
            return static_cast<std::size_t>(
                std::ranges::lower_bound(froms_, offset) - froms_.begin());
        }

    private:
        std::vector<std::uint32_t> froms_;
    };

    /// Whether the piece is a comment of either kind.
    bool is_comment(const Piece& p)
    {
        return p.kind == Kind::LineComment || p.kind == Kind::BlockComment;
    }

    /// The line ending the formatted text uses: the first one after the first piece.
    std::string_view line_ending(std::string_view s, const std::vector<Piece>& pieces)
    {
        return line_break(s.substr(pieces.front().from));
    }

    /// Whether the piece has a line break inside, as a block comment or a block string may.
    bool spans_lines(std::string_view s, const Piece& p)
    {
        return s.substr(p.from, p.to - p.from).find('\n') != std::string_view::npos;
    }

    /// The lines that continue a statement begun on an earlier line, as the parser read them (the
    /// tree's continued_lines: by indentation, mistakes or not), so that formatting never moves a
    /// line from one statement to another. A line of comments goes with the line after it.
    std::vector<bool> continuations(const Tree& tree, const std::vector<Piece>& pieces,
        const std::vector<std::size_t>& line_starts)
    {
        std::vector<bool> out(line_starts.size(), false);
        const auto& continued = tree.continued_lines;
        std::vector<std::size_t> comment_lines; // comment-only lines waiting for the next line
        for (std::size_t line = 0; line < line_starts.size(); ++line) {
            const std::size_t begin = line_starts[line];
            const std::size_t end
                = line + 1 < line_starts.size() ? line_starts[line + 1] : pieces.size();
            std::size_t code = begin;
            while (code < end && is_comment(pieces[code])) {
                ++code;
            }
            if (code == end) {
                comment_lines.push_back(line);
                continue;
            }
            out[line] = std::binary_search(continued.begin(), continued.end(), pieces[code].from);
            for (std::size_t l : comment_lines) {
                out[l] = out[line];
            }
            comment_lines.clear();
        }
        return out;
    }

    /// Whether the piece is this punctuation.
    bool is_punct(std::string_view s, const Piece& p, std::string_view text)
    {
        return p.kind == Kind::Punct && s.substr(p.from, p.to - p.from) == text;
    }

    /// Whether the piece is `=` or an arrow, which gets a space on each side.
    bool is_operator(std::string_view s, const Piece& p)
    {
        if (p.kind != Kind::Punct) {
            return false;
        }
        std::string_view t = s.substr(p.from, p.to - p.from);
        return t == "=" || t == "->" || t == "-->" || t == "<->" || t == "->>";
    }

    /// The space between two pieces on one line.
    std::string_view gap(std::string_view s, const Piece& a, const Piece& b)
    {
        constexpr std::string_view kOne = " ", kNone = "";
        const std::string_view kept = a.to < b.from ? kOne : kNone; // any whitespace, as one space
        if (b.kind == Kind::LineComment) {
            return kOne;
        }
        if (is_punct(s, b, ",")) {
            return kNone;
        }
        if (is_punct(s, a, ",")) {
            return kOne;
        }
        // `a -[uml:inherits]-> b`: the kind sits tight in its arrow.
        if (is_punct(s, a, "-[") || is_punct(s, a, "<-[") || is_punct(s, b, "]->")) {
            return kNone;
        }
        if (is_punct(s, b, "-[") || is_punct(s, b, "<-[") || is_punct(s, a, "]->")) {
            return kOne;
        }
        if (is_operator(s, a) || is_operator(s, b)) {
            return kOne;
        }
        // `{}`, `}}` and `{{` stay as they are written.
        if ((is_punct(s, a, "{") || is_punct(s, a, "}"))
            && (is_punct(s, b, "{") || is_punct(s, b, "}"))
            && !(is_punct(s, a, "}") && is_punct(s, b, "{"))) {
            return kept;
        }
        if (is_punct(s, a, "{") || is_punct(s, a, "}") || is_punct(s, b, "{")
            || is_punct(s, b, "}")) {
            return kOne;
        }
        if (a.kind == Kind::Punct || b.kind == Kind::Punct) {
            return kept; // `.` and `*`
        }
        if (a.kind == Kind::Other || b.kind == Kind::Other || a.kind == Kind::Rest
            || b.kind == Kind::Rest) {
            return kept;
        }
        return kOne; // words, strings and block comments
    }

    /// A blank line inside a block string, as lowering reads it (lower.cpp): one `\r` at its end is
    /// part of the line break, and the rest is spaces and tabs.
    bool blank(std::string_view line)
    {
        if (line.ends_with('\r')) {
            line.remove_suffix(1);
        }
        return line.find_first_not_of(" \t") == std::string_view::npos;
    }

    /// How many characters of whitespace a line starts with.
    std::size_t leading_blanks(std::string_view line)
    {
        std::size_t k = line.find_first_not_of(" \t");
        return k == std::string_view::npos ? line.size() : k;
    }

    /// Appends a string or block comment that spans lines, its later lines moved `shift` columns.
    /// A block string moves only when its first line is blank after the `"""`, since its text keeps
    /// the indentation its lines do not share, and a one-line string continued with `\` never does;
    /// when one line has too little indentation to move left, nothing moves.
    void append_moved(std::string& out, std::string_view text, long shift, Kind kind)
    {
        std::vector<std::string_view> lines;
        for (std::size_t start = 0;;) {
            std::size_t nl = text.find('\n', start);
            lines.push_back(text.substr(
                start, nl == std::string_view::npos ? std::string_view::npos : nl - start));
            if (nl == std::string_view::npos) {
                break;
            }
            start = nl + 1;
        }
        if (kind == Kind::String
            && (!text.starts_with(kBlockQuote)
                || !blank(lines.front().substr(kBlockQuote.size())))) {
            shift = 0;
        }
        if (shift < 0) {
            for (std::size_t i = 1; i < lines.size(); ++i) {
                if (!blank(lines[i])
                    && leading_blanks(lines[i]) < static_cast<std::size_t>(-shift)) {
                    shift = 0;
                }
            }
        }
        for (std::size_t i = 0; i < lines.size(); ++i) {
            std::string_view line = lines[i];
            if (i) {
                out.push_back('\n');
                if (!blank(line)) {
                    if (shift > 0) {
                        out.append(static_cast<std::size_t>(shift), ' ');
                    } else {
                        line.remove_prefix(static_cast<std::size_t>(-shift));
                    }
                }
            }
            out.append(line);
        }
    }

    /// Characters, not bytes, as an editor counts columns (the lexer's, so a no-break space is
    /// one).
    std::size_t columns_of(std::string_view text)
    {
        return static_cast<std::size_t>(std::count_if(text.begin(), text.end(),
            [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
    }

    /// No column given: the line is indented by its depth.
    constexpr std::size_t kNoColumn = std::string_view::npos;

    /// Lays the pieces out, after `out` (the byte order mark, if any): `columns` gives the
    /// indentation of the lines a wrapped property starts (kNoColumn elsewhere).
    void layout(std::string& out, std::string_view s, const std::vector<Piece>& pieces,
        const Tree& tree, std::size_t indent_size, const std::vector<std::size_t>& columns)
    {
        // Line endings follow the output's first line break: blank lines before the first piece go.
        const std::string_view eol = line_ending(s, pieces);

        // The piece each line starts with.
        std::vector<std::size_t> line_starts;
        for (std::size_t i = 0; i < pieces.size(); ++i) {
            if (i == 0 || pieces[i].breaks > 0) {
                line_starts.push_back(i);
            }
        }
        const std::vector<bool> continued = continuations(tree, pieces, line_starts);

        out.reserve(out.size() + s.size() + s.size() / 8);
        auto is_open = [&](const Piece& p) { return is_punct(s, p, "{"); };
        auto is_close = [&](const Piece& p) { return is_punct(s, p, "}"); };
        for (std::size_t line = 0; line < line_starts.size(); ++line) {
            const std::size_t begin = line_starts[line];
            const std::size_t end
                = line + 1 < line_starts.size() ? line_starts[line + 1] : pieces.size();
            const Piece& first = pieces[begin];
            if (line > 0) {
                out.append(eol);
                // One blank line at most, and none after `{` (and a comment after it) or before
                // `}`.
                const std::size_t prev_begin = line_starts[line - 1];
                std::size_t last = begin - 1;
                while (last > prev_begin && is_comment(pieces[last])) {
                    --last;
                }
                if (first.breaks > 1 && !is_open(pieces[last]) && !is_close(first)) {
                    out.append(eol);
                }
            }
            std::size_t level = first.depth;
            if (is_close(first) && level > 0) {
                --level;
            }
            if (continued[line]) {
                ++level;
            }
            const std::size_t indent
                = columns[begin] != kNoColumn ? columns[begin] : level * indent_size;
            // Where the line started in the source, to move a block string's lines as far as the
            // line.
            std::size_t source_line = s.rfind('\n', first.from == 0 ? 0 : first.from - 1);
            source_line
                = first.from == 0 || source_line == std::string_view::npos ? 0 : source_line + 1;
            const std::size_t was_indent
                = columns_of(s.substr(source_line, first.from - source_line));
            const long shift = static_cast<long>(indent) - static_cast<long>(was_indent);

            out.append(indent, ' ');
            for (std::size_t i = begin; i < end; ++i) {
                const Piece& p = pieces[i];
                if (i > begin) {
                    out.append(gap(s, pieces[i - 1], p));
                }
                std::string_view text = s.substr(p.from, p.to - p.from);
                // An unclosed string runs to the line break, `\r` included; a `\r\n` eol puts the
                // same byte back. (Under a `\n` eol it stays, since dropping it could unescape a
                // `\` before it.)
                if (p.kind == Kind::Other && eol.size() == 2 && text.ends_with('\r')
                    && p.to < s.size() && s[p.to] == '\n') {
                    text.remove_suffix(1);
                }
                if (p.kind == Kind::Rest || (p.kind == Kind::Other && i + 1 == pieces.size())) {
                    // An unclosed block runs to the end; text that is no token at the end could
                    // take in a line break added after it (a `\` in an unclosed string, a cut UTF-8
                    // sequence). Either way the rest of the source stays as it is.
                    out.append(s.substr(p.from));
                    return;
                }
                if ((p.kind == Kind::String || p.kind == Kind::BlockComment) && spans_lines(s, p)) {
                    append_moved(out, text, shift, p.kind);
                } else {
                    out.append(text);
                }
            }
        }
        out.append(eol);
    }

    // ── Wrapping ─────────────────────────────────────────────────────────────────────────────────

    /// The nodes Wrap puts on lines of their own: an element's or a line's properties.
    bool is_property(NodeType type)
    {
        switch (type) {
        case NodeType::Classifier:
        case NodeType::Shape:
        case NodeType::Tag:
        case NodeType::Description:
        case NodeType::StyleProp:
        case NodeType::Prop:
        case NodeType::Multiplicity:
        case NodeType::On:
        case NodeType::In:
        case NodeType::Member:
        case NodeType::End:
        case NodeType::Fact:
            return true;
        default:
            return false;
        }
    }

    /// The properties print() always puts on lines of their own, one level in, as they are drawn:
    /// an element's compartment lines and a line's ends. Wrap never joins them to the head. (A
    /// relationship has no compartments: a Member there is a word lowering reads otherwise.)
    bool own_line(NodeType statement, NodeType property)
    {
        return property == NodeType::End
            || (property == NodeType::Member && statement == NodeType::ElementDecl);
    }

    /// A statement Wrap lays out again.
    struct Wrapped {
        std::size_t first = 0; ///< the piece the statement starts with
        std::size_t end = 0; ///< one past its last property's last piece
        struct Property {
            std::size_t piece = 0; ///< the piece it starts with
            bool alone = false; ///< on a line of its own whatever the choice (own_line)
        };
        std::vector<Property> props;
        std::uint32_t from = 0; ///< where the statement starts in the source
        std::uint32_t to = 0; ///< where its last property ends
        std::size_t column = 0; ///< where a property's line starts when the statement is split
        std::size_t inset = 0; ///< where an own_line property's line starts when it is not
        bool split = false; ///< one property per line, else the others all on the head's line
    };

    /// The element declarations and relationships Wrap lays out again, and how. One is left as it
    /// is when it has no properties, does not start a line, or holds a comment, a string spanning
    /// lines, text that is no token or a parse error before its body.
    std::vector<Wrapped> plan(std::string_view s, const std::vector<Piece>& pieces,
        const Tree& tree, std::size_t indent_size, const FormatOptions& options)
    {
        std::vector<Wrapped> out;
        const PieceIndex index(pieces);
        const auto max_width
            = static_cast<std::size_t>(std::clamp(options.max_width, kMinMaxWidth, kMaxMaxWidth));
        walk(tree.root, [&](const Node& node) {
            if (node.type == NodeType::Error) {
                return false;
            }
            if (node.type != NodeType::ElementDecl && node.type != NodeType::Relationship) {
                return true;
            }
            Wrapped w;
            // The `=` after the name, as a piece: the properties line up after it.
            std::size_t eq = kNoColumn;
            if (node.children.size() >= 2 && node.children[0].type == NodeType::Name
                && node.children[1].type == NodeType::Punct) {
                eq = index.first_at(node.children[1].from);
            }
            std::uint32_t to = node.from;
            for (const auto& c : node.children) {
                if (c.type == NodeType::ModelBody) {
                    break;
                }
                if (c.type == NodeType::Error) {
                    return true;
                }
                if (is_property(c.type)) {
                    const std::size_t i = index.first_at(c.from);
                    if (i >= pieces.size() || pieces[i].from != c.from) {
                        return true;
                    }
                    w.props.push_back({ i, own_line(node.type, c.type) });
                }
                to = c.to;
            }
            if (w.props.empty()) {
                return true;
            }
            w.first = index.first_at(node.from);
            w.end = index.first_at(to);
            if (w.first >= pieces.size() || pieces[w.first].from != node.from) {
                return true;
            }
            if (w.first > 0 && pieces[w.first].breaks == 0) {
                return true; // not at a line start
            }
            for (std::size_t i = w.first; i < w.end; ++i) {
                const Piece& p = pieces[i];
                if ((p.kind != Kind::Word && p.kind != Kind::Punct && p.kind != Kind::String)
                    || spans_lines(s, p)) {
                    return true;
                }
            }
            w.from = pieces[w.first].from;
            w.to = pieces[w.end - 1].to;
            // The lines the statement makes when it is not split, each as wide as it would come
            // out: the head's, and one per property that goes on a line of its own, each with the
            // properties after it up to the next one; the last with a body's ` {` when it follows.
            const std::size_t indent = pieces[w.first].depth * indent_size;
            w.inset = indent + indent_size;
            std::size_t joinable = 0;
            std::size_t widest = 0;
            std::size_t width = indent;
            auto prop = w.props.begin();
            for (std::size_t i = w.first; i < w.end; ++i) {
                while (prop != w.props.end() && prop->piece < i) {
                    ++prop;
                }
                const bool starts_line = prop != w.props.end() && prop->piece == i && prop->alone;
                if (starts_line) {
                    widest = std::max(widest, width);
                    width = w.inset;
                } else if (i > w.first) {
                    width += gap(s, pieces[i - 1], pieces[i]).size();
                }
                if (prop != w.props.end() && prop->piece == i && !prop->alone) {
                    ++joinable;
                }
                width += columns_of(s.substr(pieces[i].from, pieces[i].to - pieces[i].from));
                if (i == eq) {
                    w.column = width + 1;
                }
            }
            if (w.end < pieces.size() && pieces[w.end].breaks == 0
                && is_punct(s, pieces[w.end], "{")) {
                width += 2;
            }
            widest = std::max(widest, width);
            if (eq == kNoColumn) {
                w.column = w.inset;
            }
            w.split = joinable > 0
                && (options.wrap == Wrap::Always ? joinable >= 2 : widest > max_width);
            out.push_back(std::move(w));
            return true;
        });
        return out;
    }

    /// A node of the source's tree that the formatted text's tree reads differently.
    struct Mismatch {
        std::uint32_t from = 0;
        std::uint32_t to = 0;
    };

    /// Whether two trees have the same shape: the same types of nodes, nested the same way.
    bool same(const Node& a, const Node& b)
    {
        if (a.type != b.type || a.children.size() != b.children.size()) {
            return false;
        }
        for (std::size_t i = 0; i < a.children.size(); ++i) {
            if (!same(a.children[i], b.children[i])) {
                return false;
            }
        }
        return true;
    }

    /// Where `b`, parsed from the formatted text, reads differently from `a`, the source's tree:
    /// the deepest nodes of `a` that differ, all of them, in source order. When the two lists of
    /// children differ in length, the children both start and end with are passed over, and the
    /// ones between differ (or, when `a` has none there, the one before the extra ones in `b`,
    /// which was cut).
    void differences(const Node& a, const Node& b, std::vector<Mismatch>& out)
    {
        if (a.type != b.type) {
            out.push_back({ a.from, a.to });
            return;
        }
        const std::size_t na = a.children.size(), nb = b.children.size();
        if (na == nb) {
            for (std::size_t i = 0; i < na; ++i) {
                differences(a.children[i], b.children[i], out);
            }
            return;
        }
        std::size_t lo = 0;
        while (lo < na && lo < nb && same(a.children[lo], b.children[lo])) {
            ++lo;
        }
        std::size_t hi = 0;
        while (hi < na - lo && hi < nb - lo
            && same(a.children[na - 1 - hi], b.children[nb - 1 - hi])) {
            ++hi;
        }
        if (lo < na - hi) {
            out.push_back({ a.children[lo].from, a.children[na - hi - 1].to });
        } else if (lo > 0) {
            out.push_back({ a.children[lo - 1].from, a.children[lo - 1].to });
        } else {
            out.push_back({ a.from, a.to });
        }
    }

    // ── Grouping ─────────────────────────────────────────────────────────────────────────────────

    /// The groups Group puts a model body's statements in, in this order.
    enum class StatementGroup : std::uint8_t {
        /// Element declarations and `group` blocks (and the old `port` clause, which is only read
        /// to
        /// report the spelling to write, and stays where an element would).
        Elements,
        Lines,
        Scenarios,
    };

    /// Which group a statement of a model body goes in; nullopt for anything else.
    std::optional<StatementGroup> group_of(NodeType type)
    {
        switch (type) {
        case NodeType::ElementDecl:
        case NodeType::Group:
        case NodeType::Port:
            return StatementGroup::Elements;
        case NodeType::Relationship:
            return StatementGroup::Lines;
        case NodeType::Scenario:
            return StatementGroup::Scenarios;
        default:
            return std::nullopt;
        }
    }

    /// A model body whose statements Group puts in order.
    struct Regrouped {
        struct Chunk {
            std::uint32_t from = 0; ///< the start of the line its first piece is on
            std::uint32_t to = 0; ///< the end of its last piece
            StatementGroup group = StatementGroup::Elements;
            bool blank_before = false; ///< a blank line before it in the source
        };
        std::uint32_t from = 0; ///< the first chunk's start
        std::uint32_t to = 0; ///< the last chunk's end
        std::vector<Chunk> chunks; ///< in the order they are written out
    };

    /// Whether a line or a scenario sits in `node`'s body, at any depth.
    bool holds_lines(const Node& node)
    {
        for (const Node& c : node.children) {
            if (c.type == NodeType::Relationship || c.type == NodeType::Scenario
                || holds_lines(c)) {
                return true;
            }
        }
        return false;
    }

    /// The model bodies whose statements are not in group order, or lack the blank line between two
    /// groups, outermost first, each with its statements as chunks: a statement, the comments
    /// between it and the statement before (or the line of the `{`) and the comments after it on
    /// its last line. A body is left as it is when it holds text that does not parse, is not
    /// closed, has a statement or a `}` that does not start a line of its own, or has statements
    /// at different indentations (moved, one would continue another); and when a line
    /// or a scenario would move past an element whose body holds lines or scenarios, since the
    /// model lists them in the order the text writes them (that order is what draws one line over
    /// another).
    std::vector<Regrouped> plan_groups(
        std::string_view s, const std::vector<Piece>& pieces, const Tree& tree)
    {
        std::vector<Regrouped> out;
        const PieceIndex index(pieces);
        walk(tree.root, [&](const Node& body) {
            if (body.type == NodeType::Error) {
                return false;
            }
            if (body.type != NodeType::ModelBody) {
                return true;
            }
            const auto& kids = body.children;
            if (kids.size() < 4 || kids.front().type != NodeType::Punct
                || kids.back().type != NodeType::Punct
                || s.substr(kids.back().from, kids.back().to - kids.back().from) != "}") {
                return true;
            }
            Regrouped r;
            bool sorted = true;
            auto latest = StatementGroup::Elements; // the last group of the statements so far
            // The indentation the statements start at: a statement moved under one indented less
            // would continue it (the line rules), so a body whose statements differ stays.
            std::optional<std::size_t> column;
            // The piece after the `{` and the comments on its line.
            std::size_t next = index.first_at(kids.front().from) + 1;
            while (next < pieces.size() && pieces[next].breaks == 0 && is_comment(pieces[next])) {
                ++next;
            }
            for (std::size_t k = 1; k + 1 < kids.size(); ++k) {
                const Node& statement = kids[k];
                const std::optional<StatementGroup> group = group_of(statement.type);
                if (!group) {
                    return true;
                }
                const std::size_t head = index.first_at(statement.from);
                if (head >= pieces.size() || pieces[head].from != statement.from || next > head) {
                    return true;
                }
                for (std::size_t i = next; i < head; ++i) {
                    if (!is_comment(pieces[i])) {
                        return true;
                    }
                }
                const Piece& first = pieces[next];
                if (first.breaks == 0) {
                    return true; // shares a line with what comes before it
                }
                const std::size_t at = line_indentation(s, statement.from);
                if (column.value_or(at) != at) {
                    return true;
                }
                column = at;
                std::size_t last
                    = index.first_at(statement.to); // one past the statement's last piece
                while (
                    last < pieces.size() && pieces[last].breaks == 0 && is_comment(pieces[last])) {
                    ++last;
                }
                // The next statement must start a line of its own (checked as `first` above), and
                // so must the `}` (checked after the loop).
                const std::size_t line = s.rfind('\n', first.from == 0 ? 0 : first.from - 1);
                Regrouped::Chunk chunk;
                chunk.from
                    = line == std::string_view::npos ? 0 : static_cast<std::uint32_t>(line + 1);
                chunk.to = pieces[last - 1].to;
                chunk.group = *group;
                chunk.blank_before
                    = k > 1 && first.breaks > 1; // not the blank lines after `{`, which go
                if (latest > chunk.group) {
                    sorted = false;
                    if (holds_lines(statement)) {
                        return true;
                    }
                }
                latest = std::max(latest, chunk.group);
                r.chunks.push_back(chunk);
                next = last;
            }
            if (next < pieces.size() && pieces[next].breaks == 0) {
                return true; // `}` after the last statement
            }
            r.from = r.chunks.front().from;
            r.to = r.chunks.back().to;
            if (!sorted) {
                std::stable_sort(r.chunks.begin(), r.chunks.end(),
                    [](const Regrouped::Chunk& a, const Regrouped::Chunk& b) {
                        return a.group < b.group;
                    });
            }
            // Already in order, a body still gets a blank line between two groups.
            const bool spaced = std::ranges::adjacent_find(r.chunks,
                                    [](const auto& a, const auto& b) {
                                        return a.group != b.group && !b.blank_before;
                                    })
                == r.chunks.end();
            if (sorted && spaced) {
                return true;
            }
            out.push_back(std::move(r));
            return true;
        });
        return out;
    }

    /// The source with the statements of each body in `bodies` (outermost first, as plan_groups
    /// gives them) in group order: one blank line between two groups, and the blank lines the
    /// source has before a statement within a group. Every chunk is copied from the start of its
    /// line, so a block string in it keeps its indentation relative to the line.
    class Regrouper {
    public:
        /// Refers to all three, which must outlive this.
        Regrouper(std::string_view s, const std::vector<Regrouped>& bodies, std::string_view eol)
            : s_(s)
            , bodies_(bodies)
            , eol_(eol)
        {
        }

        /// Appends the source from `from` to `to`, with the bodies in it regrouped, and those
        /// within them.
        void render(std::string& out, std::uint32_t from, std::uint32_t to) const
        {
            std::uint32_t pos = from;
            for (auto it = next_body(pos); it != bodies_.end() && it->from < to;
                it = next_body(pos)) {
                out.append(s_.substr(pos, it->from - pos));
                for (std::size_t k = 0; k < it->chunks.size(); ++k) {
                    const auto& c = it->chunks[k];
                    if (k > 0) {
                        out.append(eol_);
                        if (c.group != it->chunks[k - 1].group || c.blank_before) {
                            out.append(eol_);
                        }
                    }
                    render(out, c.from, c.to);
                }
                pos = it->to;
            }
            out.append(s_.substr(pos, to - pos));
        }

    private:
        /// The first body that starts after `pos`. A chunk's span starts at its own first line, so
        /// a body nested in it starts after that; the body that holds it starts there too, and is
        /// passed.
        std::vector<Regrouped>::const_iterator next_body(std::uint32_t pos) const
        {
            return std::upper_bound(bodies_.begin(), bodies_.end(), pos,
                [](std::uint32_t at, const Regrouped& r) { return at < r.from; });
        }

        std::string_view s_;
        const std::vector<Regrouped>& bodies_;
        std::string_view eol_;
    };

    /// Whether the tree holds an error anywhere.
    bool has_error(const Node& node)
    {
        return node.type == NodeType::Error
            || std::ranges::any_of(node.children, [](const Node& c) { return has_error(c); });
    }

} // namespace

std::string format_source(std::string_view source, const FormatOptions& options)
{
    const auto indent_size
        = static_cast<std::size_t>(std::clamp(options.indent_size, kMinIndentSize, kMaxIndentSize));
    std::string out;
    std::string_view s = source;
    if (s.starts_with(kBom)) {
        out.append(kBom);
        s.remove_prefix(kBom.size());
    }
    const std::size_t bom = out.size();
    std::vector<Piece> pieces = scan(s);
    if (pieces.empty()) {
        return out;
    }
    Tree tree = parse_syntax(s);
    // Grouping moves whole lines; the text it gives is then formatted as any other. It reads the
    // text indented first, so that a body's statements start at one column: a statement moved
    // under one indented less would continue it (the line rules), and such a body is not grouped.
    std::string indented, grouped;
    if (options.group) {
        FormatOptions plain = options;
        plain.group = false;
        plain.wrap = Wrap::Never;
        indented = format_source(s, plain);
        if (indented != s) {
            s = indented;
            pieces = scan(s);
            tree = parse_syntax(s);
        }
        if (const std::vector<Regrouped> bodies = plan_groups(s, pieces, tree); !bodies.empty()) {
            grouped.reserve(s.size());
            Regrouper(s, bodies, line_ending(s, pieces))
                .render(grouped, 0, static_cast<std::uint32_t>(s.size()));
            s = grouped;
            pieces = scan(s);
            tree = parse_syntax(s);
        }
    }
    std::vector<Wrapped> wraps;
    if (options.wrap != Wrap::Never) {
        wraps = plan(s, pieces, tree, indent_size, options);
    }
    // Moving a line break can make the parser read a statement differently (a fact's value, an
    // end's facts and a name at a line's start depend on lines): the formatted text is parsed
    // again, and every statement that overlaps a node that reads differently keeps its lines. When
    // no statement overlaps one, or after a few tries, none is wrapped; and when the text still
    // reads differently, every line keeps its indentation.
    constexpr int kTries = 4;
    // Text with mistakes may pair its braces differently from the brace count here, and a block
    // comment over several lines moves its last line with its first, re-indenting the token after
    // it: only a parse of the output tells whether those still read the same.
    const bool checks = tree.unclosed_block_string.has_value() || has_error(tree.root)
        || std::ranges::any_of(pieces, [&](const Piece& p) {
               // Only a piece after it on its last line is re-indented (a header comment is not).
               const std::size_t next = static_cast<std::size_t>(&p - pieces.data()) + 1;
               return p.kind == Kind::BlockComment && next < pieces.size()
                   && pieces[next].breaks == 0
                   && s.substr(p.from, p.to - p.from).find('\n') != std::string_view::npos;
           });
    std::vector<Mismatch> wrong;
    for (int attempt = 0;; ++attempt) {
        std::vector<Piece> laid = pieces;
        std::vector<std::size_t> columns(pieces.size(), kNoColumn);
        for (const Wrapped& w : wraps) {
            for (std::size_t i = w.first + 1; i < w.end; ++i) {
                laid[i].breaks = 0;
            }
            for (const auto& p : w.props) {
                if (!w.split && !p.alone) {
                    continue;
                }
                laid[p.piece].breaks = 1;
                columns[p.piece] = w.split ? w.column : w.inset;
            }
        }
        layout(out, s, laid, tree, indent_size, columns);
        // Without wraps no line break moves; and in text with no mistakes and no block comment over
        // several lines with a piece after it on its last line, each line's indentation follows
        // the parser's lines: it reads the same, so it is not parsed again.
        if (wraps.empty() && !checks) {
            return out;
        }
        wrong.clear();
        differences(tree.root, parse_syntax(std::string_view(out).substr(bom)).root, wrong);
        if (wrong.empty()) {
            return out;
        }
        out.resize(bom);
        if (wraps.empty()) {
            // Indentation alone read differently: a block whose braces the parser and the brace
            // count here pair differently, in text with mistakes. Every line keeps the column it
            // started at (in spaces: a tab, which the parser counts as one column, becomes one).
            for (std::size_t i = 0; i < pieces.size(); ++i) {
                if (i == 0 || pieces[i].breaks > 0) {
                    columns[i] = line_indentation(s, pieces[i].from);
                }
            }
            layout(out, s, pieces, tree, indent_size, columns);
            return out;
        }
        if (attempt + 1 >= kTries) {
            wraps.clear();
            continue;
        }
        // The statements are in source order and do not overlap, so their ends are in order too:
        // the ones overlapping a span end just before the first that starts after it.
        std::vector<bool> drop(wraps.size(), false);
        bool blamed = false;
        for (const Mismatch& d : wrong) {
            auto k = static_cast<std::size_t>(
                std::lower_bound(wraps.begin(), wraps.end(), d.to,
                    [](const Wrapped& w, std::uint32_t at) { return w.from < at; })
                - wraps.begin());
            while (k-- > 0 && wraps[k].to > d.from) {
                drop[k] = blamed = true;
            }
        }
        // A difference no statement explains: wrap none.
        if (!blamed) {
            wraps.clear();
            continue;
        }
        std::vector<Wrapped> kept;
        for (std::size_t k = 0; k < wraps.size(); ++k) {
            if (!drop[k]) {
                kept.push_back(std::move(wraps[k]));
            }
        }
        wraps = std::move(kept);
    }
}

} // namespace dd::dsl

#include "diadraw/base/js_regex.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <concepts>
#include <cstdlib>
#include <span>
#include <stdexcept>
#include <type_traits>

#include "diadraw/base/text.hpp"

namespace dd::js {

namespace {

#include "unicode_tables.inc"

    /// Whether `cp` is in one of the sorted ranges `{ first, last }` of `table`, by binary search.
    template <std::size_t N> bool in_ranges(const std::uint32_t (&table)[N][2], std::uint32_t cp)
    {
        std::size_t lo = 0, hi = N;
        while (lo < hi) {
            std::size_t mid = (lo + hi) / 2;
            if (cp < table[mid][0]) {
                hi = mid;
            } else if (cp > table[mid][1]) {
                lo = mid + 1;
            } else {
                return true;
            }
        }
        return false;
    }

    /// What the sorted table of pairs `{ from, to }` maps `cp` to, or `cp` itself, by binary
    /// search.
    template <std::size_t N>
    std::uint32_t lookup(const std::uint32_t (&table)[N][2], std::uint32_t cp)
    {
        std::size_t lo = 0, hi = N;
        while (lo < hi) {
            std::size_t mid = (lo + hi) / 2;
            if (cp < table[mid][0]) {
                hi = mid;
            } else if (cp > table[mid][0]) {
                lo = mid + 1;
            } else {
                return table[mid][1];
            }
        }
        return cp;
    }

    /// The code point at byte `i` of the input, advancing `i` past it, as next_code_point decodes
    /// it; but a truncated, overlong or otherwise malformed sequence is one byte of U+FFFD, so a
    /// match never ends past its input and a stray lead byte does not swallow the bytes after it.
    std::uint32_t decode(std::string_view s, std::size_t& i)
    {
        const auto c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            ++i;
            return c;
        }
        // F8..FF never start a sequence (RFC 3629).
        const std::size_t len = c >= 0xF8 ? 0 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 0;
        bool ok = len != 0 && i + len <= s.size();
        for (std::size_t k = 1; ok && k < len; ++k) {
            ok = (static_cast<unsigned char>(s[i + k]) & 0xC0) == 0x80;
        }
        if (ok) {
            std::size_t j = i;
            const std::uint32_t cp = next_code_point(s, j);
            constexpr std::uint32_t kLeast[] = { 0, 0, 0x80, 0x800, 0x10000 };
            if (cp >= kLeast[len] && cp <= 0x10FFFF && (cp < 0xD800 || cp > 0xDFFF)) {
                i = j;
                return cp;
            }
        }
        ++i;
        return 0xFFFD;
    }

    /// Whether `cp` ends a line in JavaScript: what a dot does not match without the flag `s`.
    bool is_line_terminator(std::uint32_t cp)
    {
        return cp == '\n' || cp == '\r' || cp == 0x2028 || cp == 0x2029;
    }
    /// Whether `cp` is a word character to JavaScript: an ASCII letter, a digit or `_`.
    bool is_word_char(std::uint32_t cp)
    {
        return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') || (cp >= '0' && cp <= '9')
            || cp == '_';
    }

    /// A non-owning reference to a callable, cheaper than std::function for continuations.
    template <class Sig> class FunctionRef;
    template <class R, class... A> class FunctionRef<R(A...)> {
    public:
        /// Refers to `f`, which must outlive this: nothing is copied or allocated.
        template <class F>
            requires(!std::same_as<std::remove_cvref_t<F>, FunctionRef>)
        FunctionRef(F&& f) // NOLINT(google-explicit-constructor)
            : obj_(const_cast<void*>(static_cast<const void*>(&f)))
            , call_([](void* o, A... a) -> R {
                return (*static_cast<std::remove_reference_t<F>*>(o))(std::forward<A>(a)...);
            })
        {
        }
        /// Calls the function.
        R operator()(A... a) const { return call_(obj_, std::forward<A>(a)...); }

    private:
        void* obj_;
        R (*call_)(void*, A...);
    };

} // namespace

bool is_letter(std::uint32_t cp) { return in_ranges(kLetterRanges, cp); }
bool is_number(std::uint32_t cp) { return in_ranges(kNumberRanges, cp); }
std::uint32_t to_lower(std::uint32_t cp)
{
    if (cp < 0x80) {
        return cp >= 'A' && cp <= 'Z' ? cp + 32 : cp;
    }
    return lookup(kToLower, cp);
}
std::uint32_t to_upper(std::uint32_t cp)
{
    if (cp < 0x80) {
        return cp >= 'a' && cp <= 'z' ? cp - 32 : cp;
    }
    return lookup(kToUpper, cp);
}
std::string to_lower(std::string_view s)
{
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size();) {
        auto c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            out.push_back(static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c));
            ++i;
            continue;
        }
        append_utf8(out, to_lower(next_code_point(s, i)));
    }
    return out;
}
std::string to_upper(std::string_view s)
{
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size();) {
        auto c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            out.push_back(static_cast<char>(c >= 'a' && c <= 'z' ? c - 32 : c));
            ++i;
            continue;
        }
        append_utf8(out, to_upper(next_code_point(s, i)));
    }
    return out;
}

// ── Patterns ──────────────────────────────────────────────────────────────────────────────────

enum class Kind {
    Empty,
    Char,
    Any,
    Class,
    Seq,
    Alt,
    Group,
    Repeat,
    Begin,
    End,
    WordB,
    NotWordB,
    Look,
    Backref
};

struct ClassItem {
    enum Type {
        Range,
        Word,
        NotWord,
        Digit,
        NotDigit,
        Space,
        NotSpace,
        Letter,
        NotLetter,
        Number,
        NotNumber
    } type;
    std::uint32_t lo = 0, hi = 0;
};

struct Regex::Node {
    Kind kind = Kind::Empty;
    std::uint32_t cp = 0;
    bool negated = false;
    bool behind = false;
    bool greedy = true;
    int group = -1;
    int min = 0, max = -1;
    /// Capture groups inside this node (for resetting them on each repetition).
    int first_group = 0, end_group = 0;
    /// A repeat whose atom is a set of alternatives that each match a fixed run of characters, like
    /// `(?:[^"\\]|\\.)*` or `(a|b)*`: the matcher loops over it instead of recursing per iteration.
    bool runs = false;
    /// For a one-character node (Char, Any, Class): which ASCII characters it matches, flags
    /// included, so the matcher looks ASCII up instead of walking the class (set by prepare()).
    std::array<std::uint64_t, 2> ascii { };
    std::vector<ClassItem> items;
    std::vector<Node> children;
    /// For an Alt: the bytes each alternative can start with, every byte for one that can match the
    /// empty string; empty when no alternative can be skipped by its first byte (set by prepare()).
    std::vector<std::bitset<256>> starts;
};

struct Program {
    Regex::Node root;
    int groups = 1;
    bool icase = false, multiline = false, dotall = false, unicode = false;
    /// The bytes a match can start with, when no match can be empty: exec skips other positions
    /// without running the matcher. Every byte from 0x80 up is in it when any non-ASCII can start
    /// one.
    std::bitset<256> first;
    bool any_start = true;
    /// ASCII text every match contains (compared ignoring case under the `i` flag): exec gives up
    /// at once when the input does not hold it.
    std::string required;
};

namespace {

    using Node = Regex::Node;

    /// Whether the node matches exactly one character, so that a repeat of it needs no recursion.
    bool is_single(const Node& n)
    {
        return n.kind == Kind::Char || n.kind == Kind::Any || n.kind == Kind::Class;
    }

    /// A non-empty run of single characters: `a`, `[^"]`, `\\.`.
    bool is_run(const Node& n)
    {
        return is_single(n)
            || (n.kind == Kind::Seq && !n.children.empty()
                && std::ranges::all_of(n.children, is_single));
    }

    /// The alternatives of a repeated atom, when each is a run and no capture sits inside them (a
    /// capture around them all is fine); empty when the atom has another shape.
    std::span<const Node> run_alternatives(const Node& atom)
    {
        const Node* n = &atom;
        if (n->kind == Kind::Group) {
            n = &n->children[0];
        }
        if (n->kind == Kind::Alt) {
            return std::ranges::all_of(n->children, is_run) ? std::span<const Node>(n->children)
                                                            : std::span<const Node>();
        }
        return is_run(*n) ? std::span<const Node>(n, 1) : std::span<const Node>();
    }

    /// The alternatives of an atom the parser already found to be runs (Node::runs).
    std::span<const Node> known_run_alternatives(const Node& atom)
    {
        const Node& n = atom.kind == Kind::Group ? atom.children[0] : atom;
        return n.kind == Kind::Alt ? std::span<const Node>(n.children)
                                   : std::span<const Node>(&n, 1);
    }

    class Parser {
    public:
        /// Prepares to parse `p` into `prog`, and counts its capture groups.
        Parser(std::string_view p, Program& prog)
            : p_(p)
            , prog_(prog)
        {
            // Count capture groups first, so `\N` knows whether it is a back reference.
            bool in_class = false;
            for (std::size_t i = 0; i < p.size(); ++i) {
                if (p[i] == '\\') {
                    ++i;
                } else if (in_class) {
                    in_class = p[i] != ']';
                } else if (p[i] == '[') {
                    in_class = true;
                } else if (p[i] == '(' && (i + 1 >= p.size() || p[i + 1] != '?')) {
                    ++total_groups_;
                }
            }
        }

        /// The tree of the whole pattern. Throws when something is left over.
        Node parse()
        {
            Node n = alternation();
            if (pos_ < p_.size()) {
                fail("unmatched )");
            }
            return n;
        }

    private:
        /// Throws std::invalid_argument with `what` and the pattern.
        [[noreturn]] void fail(const char* what) const
        {
            throw std::invalid_argument(
                std::string("Invalid regular expression: ") + what + ": " + std::string(p_));
        }
        /// Whether the whole pattern has been read.
        bool at_end() const { return pos_ >= p_.size(); }
        /// The byte `k` places on from the current one, or `\0` past the end.
        char peek(std::size_t k = 0) const { return pos_ + k < p_.size() ? p_[pos_ + k] : '\0'; }
        /// Reads one code point.
        std::uint32_t next_cp() { return decode(p_, pos_); }

        /// Reads branches separated by `|`.
        Node alternation()
        {
            int first = prog_.groups;
            std::vector<Node> alts;
            alts.push_back(sequence());
            while (peek() == '|' && !at_end()) {
                ++pos_;
                alts.push_back(sequence());
            }
            if (alts.size() == 1) {
                return std::move(alts[0]);
            }
            Node n;
            n.kind = Kind::Alt;
            n.children = std::move(alts);
            n.first_group = first;
            n.end_group = prog_.groups;
            return n;
        }

        /// Reads terms up to a `|`, a `)` or the end.
        Node sequence()
        {
            int first = prog_.groups;
            Node n;
            n.kind = Kind::Seq;
            while (!at_end() && peek() != '|' && peek() != ')') {
                n.children.push_back(term());
            }
            n.first_group = first;
            n.end_group = prog_.groups;
            if (n.children.size() == 1) {
                return std::move(n.children[0]);
            }
            return n;
        }

        /// `{n}`, `{n,}` or `{n,m}` at the current position; leaves the position alone when not
        /// one.
        bool braces(int& min, int& max)
        {
            std::size_t i = pos_ + 1;
            auto digits = [&](int& out) {
                std::size_t start = i;
                long v = 0;
                while (i < p_.size() && p_[i] >= '0' && p_[i] <= '9') {
                    v = std::min(v * 10 + (p_[i++] - '0'), 1L << 30);
                }
                out = static_cast<int>(v);
                return i > start;
            };
            if (!digits(min)) {
                return false;
            }
            if (i < p_.size() && p_[i] == '}') {
                max = min;
                pos_ = i + 1;
                return true;
            }
            if (i >= p_.size() || p_[i] != ',') {
                return false;
            }
            ++i;
            if (i < p_.size() && p_[i] == '}') {
                max = -1;
                pos_ = i + 1;
                return true;
            }
            if (!digits(max) || i >= p_.size() || p_[i] != '}') {
                return false;
            }
            pos_ = i + 1;
            return true;
        }

        /// Reads an atom and the quantifiers after it, such as `*`, `+?` and `{2,5}`.
        Node term()
        {
            int first = prog_.groups;
            Node atom_node = atom();
            for (;;) {
                int min = 0, max = -1;
                char c = peek();
                if (c == '*') {
                    ++pos_;
                } else if (c == '+') {
                    min = 1;
                    ++pos_;
                } else if (c == '?') {
                    max = 1;
                    ++pos_;
                } else if (c == '{' && braces(min, max)) {
                } else {
                    break;
                }
                Node r;
                r.kind = Kind::Repeat;
                r.min = min;
                r.max = max;
                if (peek() == '?') {
                    r.greedy = false;
                    ++pos_;
                }
                r.first_group = first;
                r.end_group = prog_.groups;
                r.runs = !is_single(atom_node) && !run_alternatives(atom_node).empty();
                r.children.push_back(std::move(atom_node));
                atom_node = std::move(r);
            }
            return atom_node;
        }

        /// A node that matches the character `cp`.
        static Node char_node(std::uint32_t cp)
        {
            Node n;
            n.kind = Kind::Char;
            n.cp = cp;
            return n;
        }
        /// A node that matches a character that is in one of `items` (when `negated`: in none of
        /// them).
        static Node class_node(std::vector<ClassItem> items, bool negated)
        {
            Node n;
            n.kind = Kind::Class;
            n.items = std::move(items);
            n.negated = negated;
            return n;
        }

        /// Reads `count` hexadecimal digits, or returns 0xFFFFFFFF when there are fewer.
        std::uint32_t hex(std::size_t count)
        {
            std::uint32_t v = 0;
            for (std::size_t k = 0; k < count; ++k) {
                char c = peek();
                int d = c >= '0' && c <= '9' ? c - '0'
                    : c >= 'a' && c <= 'f'   ? c - 'a' + 10
                    : c >= 'A' && c <= 'F'   ? c - 'A' + 10
                                             : -1;
                if (d < 0) {
                    return 0xFFFFFFFF;
                }
                v = v * 16 + static_cast<std::uint32_t>(d);
                ++pos_;
            }
            return v;
        }

        /// A character escape after `\` (shared by atoms and classes); nullopt for a class escape.
        std::optional<std::uint32_t> char_escape(char c)
        {
            switch (c) {
            case 'n':
                ++pos_;
                return '\n';
            case 'r':
                ++pos_;
                return '\r';
            case 't':
                ++pos_;
                return '\t';
            case 'v':
                ++pos_;
                return '\v';
            case 'f':
                ++pos_;
                return '\f';
            case '0':
                if (!(peek(1) >= '0' && peek(1) <= '9')) {
                    ++pos_;
                    return 0;
                }
                break;
            case 'x': {
                std::size_t save = pos_++;
                std::uint32_t v = hex(2);
                if (v != 0xFFFFFFFF) {
                    return v;
                }
                pos_ = save + 1;
                return 'x';
            }
            case 'u': {
                std::size_t save = pos_++;
                if (peek() == '{' && prog_.unicode) {
                    ++pos_;
                    std::uint32_t v = 0;
                    while (!at_end() && peek() != '}') {
                        std::uint32_t d = hex(1);
                        if (d == 0xFFFFFFFF) {
                            fail("bad \\u{…}");
                        }
                        v = v * 16 + d;
                    }
                    ++pos_;
                    return v;
                }
                std::uint32_t v = hex(4);
                if (v != 0xFFFFFFFF) {
                    // A surrogate pair written as two escapes.
                    if (v >= 0xD800 && v <= 0xDBFF && peek() == '\\' && peek(1) == 'u') {
                        std::size_t back = pos_;
                        pos_ += 2;
                        std::uint32_t lo = hex(4);
                        if (lo >= 0xDC00 && lo <= 0xDFFF) {
                            return 0x10000 + ((v - 0xD800) << 10) + (lo - 0xDC00);
                        }
                        pos_ = back;
                    }
                    return v;
                }
                pos_ = save + 1;
                return 'u';
            }
            case 'c': {
                char l = peek(1);
                if ((l >= 'a' && l <= 'z') || (l >= 'A' && l <= 'Z')) {
                    pos_ += 2;
                    return static_cast<std::uint32_t>(l) % 32;
                }
                return std::nullopt;
            }
            default:
                break;
            }
            return std::nullopt;
        }

        /// `\d`, `\w`, `\s`, `\p{…}` and their negations; nullopt for other escapes.
        std::optional<ClassItem> class_escape(char c)
        {
            switch (c) {
            case 'd':
                ++pos_;
                return ClassItem { ClassItem::Digit };
            case 'D':
                ++pos_;
                return ClassItem { ClassItem::NotDigit };
            case 'w':
                ++pos_;
                return ClassItem { ClassItem::Word };
            case 'W':
                ++pos_;
                return ClassItem { ClassItem::NotWord };
            case 's':
                ++pos_;
                return ClassItem { ClassItem::Space };
            case 'S':
                ++pos_;
                return ClassItem { ClassItem::NotSpace };
            case 'p':
            case 'P': {
                if (!prog_.unicode || peek(1) != '{') {
                    return std::nullopt;
                }
                std::size_t close = p_.find('}', pos_);
                if (close == std::string_view::npos) {
                    fail("bad \\p");
                }
                std::string_view name = p_.substr(pos_ + 2, close - pos_ - 2);
                pos_ = close + 1;
                bool neg = c == 'P';
                if (name == "L" || name == "Letter") {
                    return ClassItem { neg ? ClassItem::NotLetter : ClassItem::Letter };
                }
                if (name == "N" || name == "Number") {
                    return ClassItem { neg ? ClassItem::NotNumber : ClassItem::Number };
                }
                fail("unsupported Unicode property");
            }
            default:
                return std::nullopt;
            }
        }

        /// Reads one atom: a character, an escape, a class, a group or an assertion.
        Node atom()
        {
            char c = peek();
            switch (c) {
            case '^': {
                ++pos_;
                Node n;
                n.kind = Kind::Begin;
                return n;
            }
            case '$': {
                ++pos_;
                Node n;
                n.kind = Kind::End;
                return n;
            }
            case '.': {
                ++pos_;
                Node n;
                n.kind = Kind::Any;
                return n;
            }
            case '[':
                return char_class();
            case '(':
                return group();
            case '*':
            case '+':
            case '?':
                fail("nothing to repeat");
            case '\\': {
                ++pos_;
                if (at_end()) {
                    fail("\\ at end of pattern");
                }
                char e = peek();
                if (e == 'b' || e == 'B') {
                    ++pos_;
                    Node n;
                    n.kind = e == 'b' ? Kind::WordB : Kind::NotWordB;
                    return n;
                }
                if (auto item = class_escape(e)) {
                    return class_node({ *item }, false);
                }
                if (e >= '1' && e <= '9') {
                    std::size_t i = pos_;
                    int v = 0;
                    while (i < p_.size() && p_[i] >= '0' && p_[i] <= '9') {
                        v = v * 10 + (p_[i++] - '0');
                    }
                    if (v <= total_groups_) {
                        pos_ = i;
                        Node n;
                        n.kind = Kind::Backref;
                        n.group = v;
                        return n;
                    }
                }
                if (auto cp = char_escape(e)) {
                    return char_node(*cp);
                }
                return char_node(next_cp()); // identity escape
            }
            default:
                return char_node(next_cp());
            }
        }

        /// Reads a group, from its `(` to its `)`: capturing, `(?:…)`, or a look ahead or behind.
        Node group()
        {
            ++pos_; // (
            Node n;
            if (peek() == '?') {
                char k = peek(1);
                if (k == ':') {
                    pos_ += 2;
                    n.kind = Kind::Group;
                    n.group = -1;
                } else if (k == '=' || k == '!') {
                    pos_ += 2;
                    n.kind = Kind::Look;
                    n.negated = k == '!';
                } else if (k == '<' && (peek(2) == '=' || peek(2) == '!')) {
                    n.kind = Kind::Look;
                    n.behind = true;
                    n.negated = peek(2) == '!';
                    pos_ += 3;
                } else {
                    fail("unsupported group");
                }
            } else {
                n.kind = Kind::Group;
                n.group = prog_.groups++;
            }
            n.children.push_back(alternation());
            if (peek() != ')') {
                fail("missing )");
            }
            ++pos_;
            return n;
        }

        /// Reads a character class, from its `[` to its `]`.
        Node char_class()
        {
            ++pos_; // [
            bool negated = false;
            if (peek() == '^') {
                negated = true;
                ++pos_;
            }
            std::vector<ClassItem> items;
            // One class atom: a character, or a class escape (nullopt char).
            auto class_atom
                = [&](std::optional<ClassItem>& escape) -> std::optional<std::uint32_t> {
                if (peek() == '\\') {
                    ++pos_;
                    char e = peek();
                    if (e == 'b') {
                        ++pos_;
                        return 0x08;
                    }
                    if (e == '-') {
                        ++pos_;
                        return '-';
                    }
                    if (auto item = class_escape(e)) {
                        escape = item;
                        return std::nullopt;
                    }
                    if (auto cp = char_escape(e)) {
                        return cp;
                    }
                    return next_cp();
                }
                return next_cp();
            };
            while (!at_end() && peek() != ']') {
                std::optional<ClassItem> esc;
                auto lo = class_atom(esc);
                if (!lo) {
                    items.push_back(*esc);
                    continue;
                }
                if (peek() == '-' && peek(1) != ']' && pos_ + 1 < p_.size()) {
                    std::size_t save = pos_;
                    ++pos_;
                    std::optional<ClassItem> esc2;
                    auto hi = class_atom(esc2);
                    if (!hi) {
                        // `[a-\d]`: the dash is literal (Annex B).
                        items.push_back({ ClassItem::Range, *lo, *lo });
                        items.push_back({ ClassItem::Range, '-', '-' });
                        items.push_back(*esc2);
                        continue;
                    }
                    if (*hi < *lo) {
                        pos_ = save;
                        fail("range out of order in character class");
                    }
                    items.push_back({ ClassItem::Range, *lo, *hi });
                    continue;
                }
                items.push_back({ ClassItem::Range, *lo, *lo });
            }
            if (at_end()) {
                fail("missing ]");
            }
            ++pos_; // ]
            return class_node(std::move(items), negated);
        }

        std::string_view p_;
        std::size_t pos_ = 0;
        Program& prog_;
        int total_groups_ = 0;
    };

    /// Whether `cp` is in one item of a class, in exactly this case: single_matches deals with the
    /// flag `i`.
    bool item_matches(const ClassItem& item, std::uint32_t cp)
    {
        switch (item.type) {
        case ClassItem::Range:
            return cp >= item.lo && cp <= item.hi;
        case ClassItem::Word:
            return is_word_char(cp);
        case ClassItem::NotWord:
            return !is_word_char(cp);
        case ClassItem::Digit:
            return cp >= '0' && cp <= '9';
        case ClassItem::NotDigit:
            return !(cp >= '0' && cp <= '9');
        case ClassItem::Space:
            return is_js_whitespace(cp);
        case ClassItem::NotSpace:
            return !is_js_whitespace(cp);
        case ClassItem::Letter:
            return is_letter(cp);
        case ClassItem::NotLetter:
            return !is_letter(cp);
        case ClassItem::Number:
            return is_number(cp);
        case ClassItem::NotNumber:
            return !is_number(cp);
        }
        return false;
    }

    /// Case-insensitive canonical form: upper case for non-unicode patterns (never mapping a
    /// non-ASCII character to an ASCII one), simple case folding for unicode ones.
    std::uint32_t canonical(std::uint32_t cp, bool unicode)
    {
        if (unicode) {
            return to_lower(to_upper(cp));
        }
        std::uint32_t u = to_upper(cp);
        return cp >= 0x80 && u < 0x80 ? cp : u;
    }

    /// Whether a one-character node matches `cp`.
    bool single_matches(const Program& p, const Node& n, std::uint32_t cp)
    {
        switch (n.kind) {
        case Kind::Char:
            return p.icase ? canonical(cp, p.unicode) == canonical(n.cp, p.unicode) : cp == n.cp;
        case Kind::Any:
            return p.dotall || !is_line_terminator(cp);
        case Kind::Class: {
            auto in = [&](std::uint32_t c) {
                for (const auto& item : n.items) {
                    if (item_matches(item, c)) {
                        return true;
                    }
                }
                return false;
            };
            bool hit = in(cp);
            if (!hit && p.icase) {
                std::uint32_t l = to_lower(cp), u = to_upper(cp);
                hit = (l != cp && in(l)) || (u != cp && in(u));
            }
            return hit != n.negated;
        }
        default:
            return false;
        }
    }

    /// Adds to `set` the first bytes of what `n` can match, and says whether it can match the empty
    /// string (then what follows it can start the match too). Non-ASCII is counted as every byte
    /// from 0x80 up: exec's byte skip relies on the set holding all of those bytes or none of them,
    /// so a sharper set must never hold continuation bytes (0x80 to 0xBF) without the lead bytes.
    /// Needs prepare() to have filled Node::ascii in `n` (an unfilled node would give too few
    /// bytes).
    bool add_first_bytes(const Program& p, const Node& n, std::bitset<256>& set)
    {
        static const std::bitset<256> kHigh = std::bitset<256>().set() << 0x80;
        auto high = [&] { set |= kHigh; };
        // The ASCII bytes a one-character node starts with, from Node::ascii (prepare() runs
        // first).
        auto ascii
            = [&] { set |= std::bitset<256>(n.ascii[1]) << 64 | std::bitset<256>(n.ascii[0]); };
        switch (n.kind) {
        case Kind::Empty:
        case Kind::Begin:
        case Kind::End:
        case Kind::WordB:
        case Kind::NotWordB:
        case Kind::Look:
            return true;
        case Kind::Backref:
            set.set();
            return true;
        case Kind::Char:
            // An ASCII character matches itself and, under `i`, its other case; without `u` no
            // non-ASCII character folds to ASCII, with `u` some do (`k` and the Kelvin sign).
            ascii();
            if (n.cp >= 0x80 || (p.icase && p.unicode)) {
                high();
            }
            return false;
        case Kind::Any:
        case Kind::Class:
            ascii();
            high();
            return false;
        case Kind::Seq:
            for (const auto& c : n.children) {
                if (!add_first_bytes(p, c, set)) {
                    return false;
                }
            }
            return true;
        case Kind::Alt: {
            bool empty = false;
            for (const auto& c : n.children) {
                empty = add_first_bytes(p, c, set) || empty;
            }
            return empty;
        }
        case Kind::Group:
            return add_first_bytes(p, n.children[0], set);
        case Kind::Repeat:
            return add_first_bytes(p, n.children[0], set) || n.min == 0;
        }
        return true;
    }

    using Ascii = std::bitset<128>;

    /// The ASCII characters `item` matches.
    Ascii item_ascii(const ClassItem& item)
    {
        auto range = [](std::uint32_t lo, std::uint32_t hi) {
            if (lo > hi || lo >= 0x80) {
                return Ascii();
            }
            hi = std::min<std::uint32_t>(hi, 0x7F);
            return (Ascii().set() >> (0x7F - hi)) & (Ascii().set() << lo);
        };
        // The ASCII part of the named classes (prepare() checks them against item_matches in debug
        // builds).
        const Ascii digit = range('0', '9');
        const Ascii letter = range('A', 'Z') | range('a', 'z');
        switch (item.type) {
        case ClassItem::Range:
            return range(item.lo, item.hi);
        case ClassItem::Word:
            return letter | digit | range('_', '_');
        case ClassItem::NotWord:
            return ~(letter | digit | range('_', '_'));
        case ClassItem::Digit:
        case ClassItem::Number:
            return digit;
        case ClassItem::NotDigit:
        case ClassItem::NotNumber:
            return ~digit;
        case ClassItem::Space:
            return range('\t', '\r') | range(' ', ' ');
        case ClassItem::NotSpace:
            return ~(range('\t', '\r') | range(' ', ' '));
        case ClassItem::Letter:
            return letter;
        case ClassItem::NotLetter:
            return ~letter;
        }
        return { };
    }

    /// The ASCII characters a one-character node matches: single_matches() for each of them,
    /// without calling it 128 times.
    Ascii ascii_matches(const Program& p, const Node& n)
    {
        Ascii a;
        // A letter's other case is 0x20 away.
        static const Ascii kUpper = (Ascii().set() >> (0x7F - 'Z')) & (Ascii().set() << 'A');
        auto both_cases
            = [](Ascii& set) { set |= (set & kUpper) << 0x20 | (set & kUpper << 0x20) >> 0x20; };
        switch (n.kind) {
        case Kind::Char:
            if (n.cp < 0x80) {
                a.set(n.cp);
                if (p.icase) {
                    both_cases(a);
                }
            } else if (p.icase && p.unicode) {
                // Some non-ASCII characters fold to ASCII under `iu` (the Kelvin sign to `k`).
                for (std::uint32_t b = 0; b < 0x80; ++b) {
                    a[b] = single_matches(p, n, b);
                }
            }
            return a;
        case Kind::Any:
            a.set();
            if (!p.dotall) {
                a.reset('\n').reset('\r');
            }
            return a;
        case Kind::Class:
            for (const auto& item : n.items) {
                a |= item_ascii(item);
            }
            // Under `i` an ASCII character also matches through its other case, which is ASCII too.
            if (p.icase) {
                both_cases(a);
            }
            return n.negated ? ~a : a;
        default:
            return a;
        }
    }

    /// Fills Node::ascii for every one-character node and Node::starts for every Alt in `n`.
    void prepare(const Program& p, Node& n)
    {
        for (auto& c : n.children) {
            prepare(p, c);
        }
        switch (n.kind) {
        case Kind::Char:
        case Kind::Any:
        case Kind::Class: {
            const Ascii a = ascii_matches(p, n);
            n.ascii[0] = (a & Ascii(~std::uint64_t { 0 })).to_ullong();
            n.ascii[1] = (a >> 64).to_ullong();
#ifndef NDEBUG
            // The table is a second copy of single_matches()'s rules for ASCII: debug builds, the
            // tests included, check that the two agree on every pattern they compile.
            for (std::uint32_t b = 0; b < 0x80; ++b) {
                if (a[b] != single_matches(p, n, b)) {
                    std::abort();
                }
            }
#endif
            break;
        }
        case Kind::Alt: {
            bool skips = false;
            n.starts.resize(n.children.size());
            for (std::size_t i = 0; i < n.children.size(); ++i) {
                if (add_first_bytes(p, n.children[i], n.starts[i])) {
                    n.starts[i].set();
                }
                skips = skips || !n.starts[i].all();
            }
            if (!skips) {
                n.starts = { };
            }
            break;
        }
        default:
            break;
        }
    }

    /// The longest run of two or more ASCII characters the pattern's top level always matches; ""
    /// when there is none, or when ASCII may match other characters (`k` matches the Kelvin sign
    /// under `iu`).
    std::string required_text(const Program& p)
    {
        if (p.icase && p.unicode) {
            return { };
        }
        const std::span<const Node> nodes = p.root.kind == Kind::Seq
            ? std::span<const Node>(p.root.children)
            : std::span<const Node>(&p.root, 1);
        std::string best, run;
        for (const auto& n : nodes) {
            if (n.kind == Kind::Char && n.cp < 0x80) {
                run.push_back(static_cast<char>(n.cp));
                continue;
            }
            if (run.size() > best.size()) {
                best = run;
            }
            run.clear();
        }
        if (run.size() > best.size()) {
            best = run;
        }
        return best.size() >= 2 ? best : std::string();
    }

    /// Whether two bytes are equal, or the same ASCII letter in different cases.
    bool ascii_equal_ignoring_case(char a, char b)
    {
        auto lower
            = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
        return lower(a) == lower(b);
    }

    /// Whether `text` holds the program's required text.
    bool holds_required(const Program& p, std::string_view text)
    {
        if (p.required.empty()) {
            return true;
        }
        if (!p.icase) {
            return text.find(p.required) != std::string_view::npos;
        }
        return !std::ranges::search(text, p.required, ascii_equal_ignoring_case).empty();
    }

    /// Whether a match can start at byte `at`.
    bool may_start(const Program& p, std::string_view input, std::size_t at)
    {
        return p.any_start || (at < input.size() && p.first[static_cast<unsigned char>(input[at])]);
    }

    class Matcher {
    public:
        /// A matcher of `p` over `s`; both must outlive it.
        Matcher(const Program& p, std::string_view s)
            : p_(p)
            , s_(s)
            , caps_(static_cast<std::size_t>(p.groups), { -1, -1 })
        {
        }

        using K = FunctionRef<bool(std::size_t)>;

        /// Tries to match at byte `start` only. On success `end` is where the match stops.
        bool run(std::size_t start, std::size_t& end)
        {
            std::fill(caps_.begin(), caps_.end(),
                std::make_pair(std::ptrdiff_t { -1 }, std::ptrdiff_t { -1 }));
            return match(p_.root, start, [&](std::size_t q) {
                end = q;
                return true;
            });
        }
        /// The groups of the last successful run() as byte ranges, -1 for those that took no part.
        const std::vector<std::pair<std::ptrdiff_t, std::ptrdiff_t>>& caps() const { return caps_; }

    private:
        /// The code point at `pos`, and in `len` its bytes.
        std::uint32_t cp_at(std::size_t pos, std::size_t& len) const
        {
            std::size_t i = pos;
            std::uint32_t cp = decode(s_, i);
            len = i - pos;
            return cp;
        }
        /// The code point that ends at `pos`, as decode() reads the input forwards.
        std::uint32_t cp_before(std::size_t pos) const
        {
            std::size_t i = pos;
            do {
                --i;
            } while (i > 0 && (static_cast<unsigned char>(s_[i]) & 0xC0) == 0x80 && pos - i < 4);
            std::size_t j = i;
            const std::uint32_t cp = decode(s_, j);
            return j == pos ? cp : 0xFFFD;
        }
        /// Whether byte `pos` is inside a character that decode() reads from an earlier byte.
        bool inside_char(std::size_t pos) const
        {
            if (pos == 0 || pos >= s_.size()
                || (static_cast<unsigned char>(s_[pos]) & 0xC0) != 0x80) {
                return false;
            }
            std::size_t i = pos;
            do {
                --i;
            } while (i > 0 && (static_cast<unsigned char>(s_[i]) & 0xC0) == 0x80 && pos - i < 3);
            decode(s_, i);
            return i > pos;
        }

        /// Whether the one-character node `n` matches `cp`; for ASCII it looks the answer up in a
        /// bitmap.
        bool single(const Node& n, std::uint32_t cp) const
        {
            return cp < 0x80 ? ((n.ascii[cp >> 6] >> (cp & 63)) & 1) != 0
                             : single_matches(p_, n, cp);
        }
        /// Matches `nodes` from the `i`-th on, one after another, and then the rest of the pattern,
        /// `k`.
        bool seq(const std::vector<Node>& nodes, std::size_t i, std::size_t pos, K k)
        {
            if (i == nodes.size()) {
                return k(pos);
            }
            return match(nodes[i], pos, [&](std::size_t q) { return seq(nodes, i + 1, q, k); });
        }

        static constexpr std::size_t kNoMatch = static_cast<std::size_t>(-1);

        /// The end of a run matched at `pos`, or kNoMatch.
        std::size_t match_run(const Node& run, std::size_t pos) const
        {
            auto one = [&](const Node& c) {
                if (pos >= s_.size()) {
                    return false;
                }
                std::size_t len = 0;
                if (!single(c, cp_at(pos, len))) {
                    return false;
                }
                pos += len;
                return true;
            };
            if (is_single(run)) {
                return one(run) ? pos : kNoMatch;
            }
            for (const auto& c : run.children) {
                if (!one(c)) {
                    return kNoMatch;
                }
            }
            return pos;
        }

        /// A repeat over runs (Node::runs), with the same order of tries as repeat() but its
        /// choices kept in `frames` rather than on the call stack, so a long input cannot overflow
        /// the stack. Frame i is the position after i iterations and the next alternative to try
        /// from it. No alternative matches the empty string, so no iteration is empty. Out of line
        /// on purpose: inlined into match(), its locals grow every match() frame (152 to 264 bytes
        /// with GCC 13), so the patterns that still recurse would overflow the stack sooner.
#if defined(_MSC_VER)
        __declspec(noinline)
#else
        __attribute__((noinline))
#endif
        bool repeat_runs(const Node& n, std::size_t pos, K k)
        {
            const Node& atom = n.children[0];
            const std::span<const Node> alts = known_run_alternatives(atom);
            const int capture = atom.kind == Kind::Group ? atom.group : -1;
            const auto saved = capture >= 0 ? caps_[static_cast<std::size_t>(capture)]
                                            : decltype(caps_)::value_type { };
            struct Frame {
                std::size_t pos;
                std::uint32_t alt = 0; // a handful of alternatives; keeps a frame at 16 bytes
                bool continued = false;
            };
            std::vector<Frame> frames { { pos } };
            // The continuation after `count` iterations, with the capture set to the last one (or
            // as it was).
            auto finish = [&](std::size_t count) {
                if (count < static_cast<std::size_t>(n.min)) {
                    return false;
                }
                if (capture >= 0) {
                    caps_[static_cast<std::size_t>(capture)] = count == 0
                        ? saved
                        : std::pair { static_cast<std::ptrdiff_t>(frames[count - 1].pos),
                              static_cast<std::ptrdiff_t>(frames[count].pos) };
                }
                return k(frames[count].pos);
            };
            while (!frames.empty()) {
                const std::size_t count = frames.size() - 1;
                if (!n.greedy && !frames.back().continued) {
                    frames.back().continued = true;
                    if (finish(count)) {
                        return true;
                    }
                }
                bool pushed = false;
                if (n.max < 0 || count < static_cast<std::size_t>(n.max)) {
                    while (frames.back().alt < alts.size()) {
                        const std::size_t q
                            = match_run(alts[frames.back().alt++], frames.back().pos);
                        if (q != kNoMatch) {
                            frames.push_back({ q });
                            pushed = true;
                            break;
                        }
                    }
                }
                if (pushed) {
                    continue;
                }
                if (n.greedy && finish(count)) {
                    return true;
                }
                frames.pop_back();
            }
            if (capture >= 0) {
                caps_[static_cast<std::size_t>(capture)] = saved;
            }
            return false;
        }

        /// A greedy repeat of one character node: takes as many characters as it can, then gives
        /// them back one at a time. Each character is decoded once, and the ends of the one-byte
        /// characters before the first wider one are pos + count, so ASCII text needs no list. Out
        /// of line for the reason given at repeat_runs().
#if defined(_MSC_VER)
        __declspec(noinline)
#else
        __attribute__((noinline))
#endif
        bool repeat_single_greedy(const Node& n, std::size_t pos, K k)
        {
            const Node& child = n.children[0];
            const std::size_t max
                = n.max < 0 ? static_cast<std::size_t>(-1) : static_cast<std::size_t>(n.max);
            const auto min = static_cast<std::size_t>(n.min);
            std::size_t count = 0, cur = pos, len = 0;
            bool wide_next = false;
            while (count < max && cur < s_.size()) {
                if (!single(child, cp_at(cur, len))) {
                    break;
                }
                if (len != 1) {
                    wide_next = true;
                    break;
                }
                ++cur;
                ++count;
            }
            const std::size_t narrow = count;
            // From the first wide character on, the ends are listed in `wide`.
            std::vector<std::size_t> wide;
            if (wide_next) {
                wide.reserve(
                    64); // a few growths for long runs, not the input's length on every try
                cur += len;
                ++count;
                wide.push_back(cur);
                while (count < max && cur < s_.size() && single(child, cp_at(cur, len))) {
                    cur += len;
                    ++count;
                    wide.push_back(cur);
                }
            }
            if (count < min) {
                return false;
            }
            for (std::size_t c = count + 1; c-- > min;) {
                if (k(c <= narrow ? pos + c : wide[c - narrow - 1])) {
                    return true;
                }
            }
            return false;
        }

        /// Matches a repeat that has matched `count` times so far: once more, or on with `k`, the
        /// greedy way first or last as the pattern asks.
        bool repeat(const Node& n, int count, std::size_t pos, K k)
        {
            const Node& child = n.children[0];
            auto iterate = [&]() -> bool {
                if (n.max >= 0 && count >= n.max) {
                    return false;
                }
                // Captures inside the repeated atom start undefined on every iteration.
                std::vector<std::pair<std::ptrdiff_t, std::ptrdiff_t>> saved(
                    caps_.begin() + n.first_group, caps_.begin() + n.end_group);
                for (int g = n.first_group; g < n.end_group; ++g) {
                    caps_[static_cast<std::size_t>(g)] = { -1, -1 };
                }
                bool r = match(child, pos, [&](std::size_t q) {
                    if (q == pos && count >= n.min) {
                        return false; // an empty iteration ends the loop
                    }
                    return repeat(n, count + 1, q, k);
                });
                if (!r) {
                    std::copy(saved.begin(), saved.end(), caps_.begin() + n.first_group);
                }
                return r;
            };
            if (count < n.min) {
                return iterate();
            }
            if (n.greedy) {
                return iterate() || k(pos);
            }
            return k(pos) || iterate();
        }

        /// Matches `n` at `pos` and calls `k` with where it stopped. When `k` says no, the next way
        /// to match `n` is tried: this is the backtracking.
        bool match(const Node& n, std::size_t pos, K k)
        {
            switch (n.kind) {
            case Kind::Empty:
                return k(pos);
            case Kind::Char:
            case Kind::Any:
            case Kind::Class: {
                if (pos >= s_.size()) {
                    return false;
                }
                std::size_t len = 0;
                std::uint32_t cp = cp_at(pos, len);
                return single(n, cp) && k(pos + len);
            }
            case Kind::Seq:
                return seq(n.children, 0, pos, k);
            case Kind::Alt: {
                // An alternative that cannot start with the next byte is not tried.
                const bool skip = !n.starts.empty() && pos < s_.size();
                const std::size_t byte = skip ? static_cast<unsigned char>(s_[pos]) : 0U;
                for (std::size_t i = 0; i < n.children.size(); ++i) {
                    if ((!skip || n.starts[i][byte]) && match(n.children[i], pos, k)) {
                        return true;
                    }
                }
                return false;
            }
            case Kind::Group: {
                if (n.group < 0) {
                    return match(n.children[0], pos, k);
                }
                auto g = static_cast<std::size_t>(n.group);
                return match(n.children[0], pos, [&](std::size_t q) {
                    auto old = caps_[g];
                    caps_[g] = { static_cast<std::ptrdiff_t>(pos), static_cast<std::ptrdiff_t>(q) };
                    if (k(q)) {
                        return true;
                    }
                    caps_[g] = old;
                    return false;
                });
            }
            case Kind::Repeat: {
                const Node& child = n.children[0];
                if (is_single(child)) {
                    // One character at a time: iterate instead of recursing.
                    if (n.greedy) {
                        return repeat_single_greedy(n, pos, k);
                    }
                    std::size_t cur = pos;
                    for (int c = 0;; ++c) {
                        if (c >= n.min && k(cur)) {
                            return true;
                        }
                        if ((n.max >= 0 && c >= n.max) || cur >= s_.size()) {
                            return false;
                        }
                        std::size_t len = 0;
                        if (!single(child, cp_at(cur, len))) {
                            return false;
                        }
                        cur += len;
                    }
                }
                if (n.runs) {
                    return repeat_runs(n, pos, k);
                }
                return repeat(n, 0, pos, k);
            }
            case Kind::Begin:
                return (pos == 0 || (p_.multiline && is_line_terminator(cp_before(pos)))) && k(pos);
            case Kind::End: {
                std::size_t len = 0;
                return (pos == s_.size() || (p_.multiline && is_line_terminator(cp_at(pos, len))))
                    && k(pos);
            }
            case Kind::WordB:
            case Kind::NotWordB: {
                std::size_t len = 0;
                bool a = pos > 0 && is_word_char(cp_before(pos));
                bool b = pos < s_.size() && is_word_char(cp_at(pos, len));
                return ((a != b) == (n.kind == Kind::WordB)) && k(pos);
            }
            case Kind::Look: {
                auto saved = caps_;
                bool found = false;
                if (n.behind) {
                    for (std::size_t j = pos + 1; j-- > 0;) {
                        if (inside_char(j)) {
                            continue;
                        }
                        if (match(n.children[0], j, [&](std::size_t q) { return q == pos; })) {
                            found = true;
                            break;
                        }
                    }
                } else {
                    found = match(n.children[0], pos, [](std::size_t) { return true; });
                }
                if (n.negated) {
                    caps_ = saved;
                    return !found && k(pos);
                }
                if (!found) {
                    caps_ = saved;
                    return false;
                }
                if (k(pos)) {
                    return true;
                }
                caps_ = saved;
                return false;
            }
            case Kind::Backref: {
                const auto& g = caps_[static_cast<std::size_t>(n.group)];
                if (g.first < 0) {
                    return k(pos);
                }
                std::string_view ref = s_.substr(static_cast<std::size_t>(g.first),
                    static_cast<std::size_t>(g.second - g.first));
                if (!p_.icase) {
                    if (s_.compare(pos, ref.size(), ref) != 0) {
                        return false;
                    }
                    return k(pos + ref.size());
                }
                std::size_t i = 0, j = pos;
                while (i < ref.size()) {
                    if (j >= s_.size()) {
                        return false;
                    }
                    std::uint32_t a = decode(ref, i);
                    std::uint32_t b = decode(s_, j);
                    if (canonical(a, p_.unicode) != canonical(b, p_.unicode)) {
                        return false;
                    }
                }
                return k(j);
            }
            }
            return false;
        }

        const Program& p_;
        std::string_view s_;
        std::vector<std::pair<std::ptrdiff_t, std::ptrdiff_t>> caps_;
    };

    /// The byte after the character at `i`, or `i + 1` at the end: where a search goes on after an
    /// empty match.
    std::size_t advance(std::string_view s, std::size_t i)
    {
        if (i >= s.size()) {
            return i + 1;
        }
        decode(s, i);
        return i;
    }

} // namespace

std::string Match::str(std::size_t n) const { return std::string(view(n)); }
std::string_view Match::view(std::size_t n) const
{
    if (!has(n)) {
        return { };
    }
    return input_.substr(static_cast<std::size_t>(groups_[n].first),
        static_cast<std::size_t>(groups_[n].second - groups_[n].first));
}
std::optional<std::string> Match::get(std::size_t n) const
{
    return has(n) ? std::optional<std::string>(str(n)) : std::nullopt;
}

Regex::Regex(std::string_view pattern, std::string_view flags)
    : program_(std::make_unique<Program>())
{
    for (char f : flags) {
        if (f == 'i') {
            program_->icase = true;
        } else if (f == 'm') {
            program_->multiline = true;
        } else if (f == 's') {
            program_->dotall = true;
        } else if (f == 'u') {
            program_->unicode = true;
        }
    }
    Parser parser(pattern, *program_);
    program_->root = parser.parse();
    prepare(*program_, program_->root);
    program_->any_start = add_first_bytes(*program_, program_->root, program_->first);
    program_->required = required_text(*program_);
}
Regex::~Regex() = default;
Regex::Regex(Regex&&) noexcept = default;
Regex& Regex::operator=(Regex&&) noexcept = default;

std::size_t Regex::group_count() const { return static_cast<std::size_t>(program_->groups) - 1; }

std::optional<Match> Regex::match_at(std::string_view input, std::size_t at) const
{
    // Only the start byte: the matcher fails at one position in a few steps, while a search for the
    // required text would read the rest of the input on every call (quadratic for split()).
    if (at > input.size() || !may_start(*program_, input, at)) {
        return std::nullopt;
    }
    Matcher m(*program_, input);
    std::size_t end = 0;
    if (!m.run(at, end)) {
        return std::nullopt;
    }
    Match out;
    out.input_ = input;
    out.groups_ = m.caps();
    out.groups_[0] = { static_cast<std::ptrdiff_t>(at), static_cast<std::ptrdiff_t>(end) };
    return out;
}

std::optional<Match> Regex::exec(std::string_view input, std::size_t from) const
{
    const Program& p = *program_;
    if (from > input.size()) {
        return std::nullopt;
    }
    const bool anchored = p.root.kind == Kind::Begin
        || (p.root.kind == Kind::Seq && !p.root.children.empty()
            && p.root.children[0].kind == Kind::Begin);
    const bool once = anchored && !p.multiline;
    // The next position a match can start at. The start bytes hold every byte from 0x80 up or none
    // of them, so stepping over the others byte by byte stops only where decode() would.
    auto candidate = [&](std::size_t at) {
        if (!p.any_start) {
            while (at < input.size() && !p.first[static_cast<unsigned char>(input[at])]) {
                ++at;
            }
        }
        return at;
    };
    // An anchored pattern tries `from` alone. No match can be empty when the start bytes are known,
    // so none starts at the end.
    std::size_t start = once ? from : candidate(from);
    if (!may_start(p, input, start)) {
        return std::nullopt;
    }
    if (!holds_required(p, input.substr(start))) {
        return std::nullopt;
    }
    Matcher m(p, input);
    while (start <= input.size()) {
        std::size_t end = 0;
        if (m.run(start, end)) {
            Match out;
            out.input_ = input;
            out.groups_ = m.caps();
            out.groups_[0]
                = { static_cast<std::ptrdiff_t>(start), static_cast<std::ptrdiff_t>(end) };
            return out;
        }
        if (once) {
            break;
        }
        start = candidate(advance(input, start));
        if (!p.any_start && start >= input.size()) {
            break;
        }
    }
    return std::nullopt;
}

std::vector<Match> Regex::match_all(std::string_view input) const
{
    std::vector<Match> out;
    std::size_t from = 0;
    while (from <= input.size()) {
        auto m = exec(input, from);
        if (!m) {
            break;
        }
        from = m->end() == m->index() ? advance(input, m->end()) : m->end();
        out.push_back(std::move(*m));
    }
    return out;
}

std::string substitute(std::string_view replacement, const Match& m, std::string_view input)
{
    std::string out;
    const std::size_t groups = m.size() - 1;
    for (std::size_t i = 0; i < replacement.size(); ++i) {
        char c = replacement[i];
        if (c != '$' || i + 1 >= replacement.size()) {
            out.push_back(c);
            continue;
        }
        char n = replacement[i + 1];
        if (n == '$') {
            out.push_back('$');
            ++i;
        } else if (n == '&') {
            out += m.view(0);
            ++i;
        } else if (n == '`') {
            out += input.substr(0, m.index());
            ++i;
        } else if (n == '\'') {
            out += input.substr(m.end());
            ++i;
        } else if (n >= '0' && n <= '9') {
            std::size_t one = static_cast<std::size_t>(n - '0');
            char n2 = i + 2 < replacement.size() ? replacement[i + 2] : '\0';
            if (n2 >= '0' && n2 <= '9') {
                std::size_t two = one * 10 + static_cast<std::size_t>(n2 - '0');
                if (two >= 1 && two <= groups) {
                    out += m.view(two);
                    i += 2;
                    continue;
                }
            }
            if (one >= 1 && one <= groups) {
                out += m.view(one);
                ++i;
            } else {
                out.push_back('$');
            }
        } else {
            out.push_back('$');
        }
    }
    return out;
}

std::string Regex::replace(
    std::string_view input, const std::function<std::string(const Match&)>& f, bool all) const
{
    std::string out;
    std::size_t last = 0;
    std::size_t from = 0;
    while (from <= input.size()) {
        auto m = exec(input, from);
        if (!m) {
            break;
        }
        out.append(input, last, m->index() - last);
        out += f(*m);
        last = m->end();
        from = m->end() == m->index() ? advance(input, m->end()) : m->end();
        if (!all) {
            break;
        }
    }
    if (last < input.size()) {
        out.append(input, last, std::string_view::npos);
    }
    return out;
}

std::string Regex::replace(std::string_view input, std::string_view replacement, bool all) const
{
    return replace(input, [&](const Match& m) { return substitute(replacement, m, input); }, all);
}

std::vector<std::optional<std::string>> Regex::split_with_groups(std::string_view input) const
{
    std::vector<std::optional<std::string>> out;
    if (input.empty()) {
        if (!match_at(input, 0)) {
            out.emplace_back("");
        }
        return out;
    }
    // No match anywhere: the whole input, after one search for the required text.
    if (!holds_required(*program_, input)) {
        out.emplace_back(std::string(input));
        return out;
    }
    std::size_t p = 0, q = 0;
    while (q < input.size()) {
        auto z = match_at(input, q);
        if (!z || z->end() == p) {
            q = advance(input, q);
            continue;
        }
        std::size_t e = std::min(z->end(), input.size());
        out.emplace_back(std::string(input.substr(p, q - p)));
        for (std::size_t g = 1; g < z->size(); ++g) {
            out.push_back(z->get(g));
        }
        p = e;
        q = p;
    }
    out.emplace_back(std::string(input.substr(p)));
    return out;
}

std::vector<std::string> Regex::split(std::string_view input) const
{
    std::vector<std::string> out;
    for (auto& part : split_with_groups(input)) {
        out.push_back(part ? std::move(*part) : std::string());
    }
    return out;
}

} // namespace dd::js

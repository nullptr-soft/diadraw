// The completion engine (see complete.hpp).
//
// Where the cursor is comes from the syntax tree of the text before the word being completed:
// that text ends where the word starts, so the parser runs out of input exactly there and the
// statement it was reading, with whatever it is missing, is the last one in the tree. Which block
// holds that statement (a model, a view, a style, …) and which part of it comes last tell the
// slot. The names offered come from the whole document's model.

#include "diadraw/complete/complete.hpp"

#include <algorithm>
#include <array>
#include <functional>
#include <limits>
#include <map>
#include <span>
#include <unordered_set>

#include "diadraw/base/color.hpp"
#include "diadraw/base/js_regex.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/keywords.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/dsl/syntax.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/operations.hpp"
#include "diadraw/render/svg.hpp"

namespace dd::complete {

std::string_view kind_name(ItemKind kind)
{
    switch (kind) {
    case ItemKind::Keyword:
        return "keyword";
    case ItemKind::Element:
        return "element";
    case ItemKind::Line:
        return "line";
    case ItemKind::Scenario:
        return "scenario";
    case ItemKind::Kind:
        return "kind";
    case ItemKind::RelationshipKind:
        return "relationship-kind";
    case ItemKind::Shape:
        return "shape";
    case ItemKind::Theme:
        return "theme";
    case ItemKind::Notation:
        return "notation";
    case ItemKind::Library:
        return "library";
    case ItemKind::StyleKey:
        return "style-key";
    case ItemKind::Value:
        return "value";
    case ItemKind::Fact:
        return "fact";
    case ItemKind::Tag:
        return "tag";
    case ItemKind::Snippet:
        return "snippet";
    }
    return "keyword";
}

namespace {

    using dsl::Node;
    using dsl::NodeType;

    // The word lists below are one entry per line where they are long, in byte (ASCII) order, so
    // that pull requests adding different words do not touch the same lines.

    const std::vector<std::string> kDirections { "down", "left", "right", "up" };
    // An element's clauses. `shape` and `style` are left out: a look on a declaration is an error
    // (docs/dsl-principles.md, principle 1), so they are never offered.
    const std::vector<std::string> kElementClauses {
        "classifier",
        "description",
        "in",
        "on",
        "prop",
        "tag",
    };
    // A line's clauses: no description or `on`, and its ends.
    const std::vector<std::string> kLineClauses {
        "classifier",
        "in",
        "prop",
        "source",
        "tag",
        "target",
    };
    // What an end clause (`source "order" …`) says about its end.
    const std::vector<std::string> kEndFacts {
        "composite",
        "multiplicity",
        "navigable",
        "not navigable",
        "owned",
        "qualifier",
        "shared",
    };
    // The keys offered in an element's style block: the common ones. dd::element_style_keys() also
    // lists the keys that imports and notations set (`lineFontStyles`, `tabWidth`, …), too many to
    // offer; this list is dd::decoration_style_keys(), `double`, `fontFamily`, `kindText` and a
    // port's `side` and `labelAt`.
    const std::vector<std::string> kElementStyleKeys {
        "align",
        "bold",
        "dashPattern",
        "dashed",
        "double",
        "fill",
        "fontColor",
        "fontFamily",
        "fontSize",
        "fontStyle",
        "italic",
        "kindText",
        "labelAt",
        "opacity",
        "rounded",
        "side",
        "stroke",
        "strokeWidth",
        "verticalAlign",
    };
    const std::vector<std::string> kRelationshipStyleKeys {
        "curved",
        "dashPattern",
        "dashed",
        "double",
        "edgeStyle",
        "endArrow",
        "endFill",
        "fontColor",
        "fontFamily",
        "fontSize",
        "labelAt",
        "rounded",
        "startArrow",
        "startFill",
        "stroke",
        "strokeWidth",
    };
    const std::vector<std::string> kAnchors { "above", "at", "below", "left of", "right of" };

    constexpr auto kEnds = std::to_array<std::string_view>(
        { "classic", "block", "open", "async", "openAsync", "doubleBlock", "diamond", "oval", "box",
            "circlePlus", "halfCircle", "baseDash", "dash", "cross", "ERone", "ERmandOne",
            "ERzeroToOne", "ERmany", "ERoneToMany", "ERzeroToMany", "none" });
    constexpr auto kAligns = std::to_array<std::string_view>({ "left", "center", "right" });
    constexpr auto kVerticalAligns = std::to_array<std::string_view>({ "top", "middle", "bottom" });
    constexpr auto kSides = std::to_array<std::string_view>({ "north", "south", "east", "west" });
    // `labelAt` on a line, and on a port.
    constexpr auto kLineSpots = std::to_array<std::string_view>({ "start", "middle", "end" });
    constexpr auto kPortSpots = std::to_array<std::string_view>({ "inside", "outside" });
    constexpr auto kBooleans = std::to_array<std::string_view>({ "true", "false" });

    /// Values a style key takes, when it takes a fixed set; none when it takes any value.
    std::span<const std::string_view> style_values(std::string_view key)
    {
        if (key == "startArrow" || key == "endArrow") {
            return kEnds;
        }
        if (key == "edgeStyle") {
            return edge_styles();
        }
        if (key == "align") {
            return kAligns;
        }
        if (key == "verticalAlign") {
            return kVerticalAligns;
        }
        if (key == "side") {
            return kSides;
        }
        if (key == "dashed" || key == "rounded" || key == "bold" || key == "italic"
            || key == "startFill" || key == "endFill" || key == "double" || key == "curved"
            || key == "kindText") {
            return kBooleans;
        }
        return { };
    }

    /// Library members listed one by one only up to this many; past it, each library's `alias:` is
    /// offered first, and its members after the colon.
    constexpr std::size_t kMaxMembers = 400;

    // Ranking tiers: what the document declares first, then the language's own words and built-ins,
    // then the libraries', then snippets.
    constexpr int kDocumentTier = 0;
    constexpr int kLanguageTier = 1;
    constexpr int kLibraryTier = 2;
    constexpr int kSnippetTier = 3;

    /// Where a part of a label starts: after a dot, `:`, `-`, `_` or a space, or at a capital
    /// after a lower-case letter (`fontSize`).
    bool segment_start(std::string_view s, std::size_t i)
    {
        if (i == 0) {
            return true;
        }
        const char p = s[i - 1];
        if (p == '.' || p == ':' || p == '-' || p == '_' || p == ' ') {
            return true;
        }
        return p >= 'a' && p <= 'z' && s[i] >= 'A' && s[i] <= 'Z';
    }

    struct Match {
        int score = 0; ///< 0 an exact prefix, 1 a prefix in another case, 2 a part's prefix, 3
                       ///< letters in order
        std::vector<dsl::Span> spans;
    };

    /// How `label` matches what is typed: a prefix, a part's prefix, or the letters in order.
    std::optional<Match> match(std::string_view label, std::string_view query)
    {
        const auto q = static_cast<std::uint32_t>(query.size());
        if (query.empty()) {
            return Match { };
        }
        if (label.starts_with(query)) {
            return Match { 0, { { 0, q } } };
        }
        if (starts_with_ascii_icase(label, query)) {
            return Match { 1, { { 0, q } } };
        }
        for (std::size_t i = 1; i < label.size(); ++i) {
            if (segment_start(label, i) && starts_with_ascii_icase(label.substr(i), query)) {
                const auto from = static_cast<std::uint32_t>(i);
                return Match { 2, { { from, from + q } } };
            }
        }
        // The letters in order, the first at the start of a part (`aP` in `a_p`, not the `ap` in
        // `map`).
        Match m { 3, { } };
        std::size_t at = 0;
        while (at < label.size()
            && !(segment_start(label, at) && ascii_lower(label[at]) == ascii_lower(query[0]))) {
            ++at;
        }
        for (char c : query) {
            while (at < label.size() && ascii_lower(label[at]) != ascii_lower(c)) {
                ++at;
            }
            if (at == label.size()) {
                return std::nullopt;
            }
            const auto i = static_cast<std::uint32_t>(at);
            if (!m.spans.empty() && m.spans.back().to == i) {
                m.spans.back().to = i + 1;
            } else {
                m.spans.push_back({ i, i + 1 });
            }
            ++at;
        }
        return m;
    }

    struct Candidate {
        Item item;
        int tier = kLanguageTier;
        /// For references: how many parts the written name has, so nearer elements come first.
        int distance = 0;
        Match how { };
    };

    /// The last child of `n` that was written: not a zero-width error (a piece the parser found
    /// missing) or a zero-width node (a block whose `{` is missing).
    const Node* last_real(const Node& n)
    {
        for (auto it = n.children.rbegin(); it != n.children.rend(); ++it) {
            if (it->to > it->from) {
                return &*it;
            }
        }
        return nullptr;
    }

    /// Whether the node is one token, or an error, and so has nothing inside to go down to.
    bool is_leaf(NodeType t)
    {
        return t == NodeType::Identifier || t == NodeType::String || t == NodeType::Number
            || t == NodeType::Keyword || t == NodeType::Punct || t == NodeType::Error;
    }

    /// A name, a label or a value: a node that wraps its tokens, read whole.
    bool is_atom(NodeType t)
    {
        return t == NodeType::Name || t == NodeType::QualifiedName || t == NodeType::ElementKind
            || t == NodeType::Label || t == NodeType::Algorithm || t == NodeType::Direction
            || t == NodeType::Wildcard || t == NodeType::Coord || t == NodeType::Axis
            || t == NodeType::PortSide || t == NodeType::Gate || t == NodeType::MessageArrow
            || t == NodeType::RouteIndex;
    }

    /// Whether the node is a block in braces.
    bool is_body(NodeType t)
    {
        return t == NodeType::ModelBody || t == NodeType::ViewBody || t == NodeType::StyleBody
            || t == NodeType::KindBody || t == NodeType::ThemeBody || t == NodeType::SeqBody;
    }

    /// `text` with each of `chars` (and the backslash) escaped by a backslash, as snippet text.
    std::string snippet_escaped(std::string_view text, std::string_view chars)
    {
        std::string out;
        out.reserve(text.size());
        for (char c : text) {
            if (c == '\\' || chars.find(c) != std::string_view::npos) {
                out += '\\';
            }
            out += c;
        }
        return out;
    }

    /// A fragment as an LSP snippet: each parameter becomes a placeholder with its default.
    std::string fragment_snippet(
        const library::LibrarySet& set, const std::string& alias, const std::string& id)
    {
        const Json* f = set.fragment(alias, id);
        std::vector<std::pair<std::string, std::string>> params; // name, default
        if (const Json* ps = f ? f->get("params") : nullptr; ps && ps->is_array()) {
            for (const auto& p : ps->as_array()) {
                const Json* name = p.get("name");
                const Json* def = p.get("default");
                std::string n = name && name->is_string() ? name->as_string() : "";
                params.emplace_back(n, def && def->is_string() ? def->as_string() : n);
            }
        }
        const Json* text = f ? f->get("text") : nullptr;
        static const js::Regex kDollar("\\$", "g");
        static const js::Regex kPlaceholder("\\\\\\$\\{(\\w+)\\}", "g");
        std::string escaped = kDollar.replace(
            snippet_escaped(text && text->is_string() ? text->as_string() : "", ""), "\\$$", true);
        return kPlaceholder.replace(
            escaped,
            [&](const js::Match& m) -> std::string {
                std::string name = m.str(1);
                if (name == "alias") {
                    return alias;
                }
                for (std::size_t i = 0; i < params.size(); ++i) {
                    if (params[i].first == name) {
                        return "${" + std::to_string(i + 1) + ":"
                            + snippet_escaped(params[i].second, "$}") + "}";
                    }
                }
                return m.str(0);
            },
            true);
    }

    /// How many bytes two texts share at the start and, after that, at the end.
    struct Common {
        std::size_t start = 0, end = 0;
    };
    /// Counts from the start first; what is counted there is not counted again from the end.
    Common common_ends(std::string_view a, std::string_view b)
    {
        Common out;
        out.start = static_cast<std::size_t>(std::ranges::mismatch(a, b).in1 - a.begin());
        const std::size_t most = std::min(a.size(), b.size()) - out.start;
        while (out.end < most && a[a.size() - 1 - out.end] == b[b.size() - 1 - out.end]) {
            ++out.end;
        }
        return out;
    }

    /// Whether what changed between two texts, on either side, holds no line break and leaves the
    /// line's indentation alone: a line indented under the one above goes on with its statement
    /// (docs/dsl/syntax.md), so a change to the blanks before a line's first word, or to its first
    /// word's start, may join two statements or split one, and so take a declaration away or add
    /// one.
    bool within_a_line(std::string_view a, std::string_view b, Common shared)
    {
        const auto changed = [&](std::string_view s) {
            return s.substr(shared.start, s.size() - shared.end - shared.start);
        };
        if (changed(a).find('\n') != std::string_view::npos
            || changed(b).find('\n') != std::string_view::npos) {
            return false;
        }
        // Both texts are the same before the change.
        for (std::size_t i = shared.start; i-- > 0 && a[i] != '\n';) {
            if (a[i] != ' ' && a[i] != '\t') {
                return true;
            }
        }
        return false;
    }

    class Engine {
    public:
        /// The text `parsed` is of, when it is older than the text (an editor parses after a pause
        /// in typing), and what the two share (common_ends): only that is read from the tree.
        struct Older {
            std::string_view text;
            Common shared;
        };

        /// Prepares to complete at `offset` in `text`. `parsed` is the parse of this text, or of
        /// the one `older` gives.
        Engine(std::string_view text, std::size_t offset, const dsl::ParseResult& parsed,
            std::optional<Older> older, const Libraries* libraries)
            : text_(text)
            , offset_(std::min(offset, text.size()))
            , parsed_(parsed)
            , parsed_text_(older ? std::optional(older->text) : std::nullopt)
            , same_(older ? older->shared.start : 0)
            , tail_(older ? older->shared.end : 0)
            , model_(parsed.model)
            , libs_(libraries)
        {
        }

        /// Finds the word, reads the text before it, asks what may stand there, and ranks what
        /// fits.
        Result run()
        {
            find_word();
            Result result;
            result.replace
                = { static_cast<std::uint32_t>(word_from_), static_cast<std::uint32_t>(word_to_) };
            query_ = text_.substr(word_from_, offset_ - word_from_);
            prefix_ = text_.substr(0, word_from_);
            leave_out_finished();
            tree_ = dsl::parse_syntax(prefix_);
            // In a block string or a comment: nothing. A word holds no quote and no comment's mark,
            // so a string or comment the cursor is in starts before the word and runs to its start.
            // A closed block comment that ends right at the word is behind it.
            if (tree_.unclosed_block_string) {
                return result;
            }
            for (const auto& c : tree_.comments) {
                if (c.to >= word_from_ && !(c.block && prefix_.ends_with("*/"))) {
                    return result;
                }
            }
            lex_line();
            if (!tokens_.empty()) {
                const auto& last = tokens_.back();
                // In an unclosed string: `import "…`, `tag "…`.
                if (last.kind == dsl::Lexeme::Kind::Invalid && text_[last.from] == '"'
                    && !text_.substr(last.from).starts_with(dsl::kBlockQuote)) {
                    in_string(last.from, result);
                    return result;
                }
            }
            // Right after a string's closing quote: nothing. The language reads a clause written
            // against the quote, but nobody writes one there and the printer puts a space between;
            // a line often ends at the quote, and a list there would take its Enter. (An opening
            // quote went the way above, so a quote before the word closes its string.)
            if (word_from_ > 0 && text_[word_from_ - 1] == '"') {
                return result;
            }
            locate();
            finish(result);
            return result;
        }

    private:
        // ── The word ──

        /// Finds the word the cursor is in: from its start, dots and colons included, to the end of
        /// the part the cursor is in, which the item replaces.
        void find_word()
        {
            std::size_t from = offset_;
            while (from > 0
                && (is_ascii_word(text_[from - 1]) || text_[from - 1] == '.'
                    || text_[from - 1] == ':')) {
                --from;
            }
            // A word starts with a name's character: `.` or `:` before it belongs to what comes
            // before.
            while (from < offset_ && !is_ascii_word(text_[from])) {
                ++from;
            }
            // Except one `.` after no name: it anchors the name at the top level (`.db`).
            if (from > 0 && text_[from - 1] == '.'
                && (from == 1 || (!is_ascii_word(text_[from - 2]) && text_[from - 2] != '.'))) {
                --from;
            }
            std::size_t to = offset_;
            while (to < text_.size() && is_ascii_word(text_[to])) {
                ++to;
            }
            word_from_ = from;
            word_to_ = to;
        }

        /// Leaves out of the parse (blanked, so lines and offsets stay) the statements finished
        /// before the word in the blocks around it, all but the last few. The parser reads a
        /// block's statements again for each block left open, and the text before the word leaves
        /// every block around it open; the engine reads only the statement being written and the
        /// ones right above it. The whole document's tree says where the statements are.
        void leave_out_finished()
        {
            const Node& root = parsed_.tree.root;
            limit_ = word_from_;
            if (parsed_text_) {
                // The tree is good for the text both share: what comes before the first change.
                limit_ = std::min(limit_, same_);
            } else if (root.to != text_.size()) {
                limit_ = 0; // not this text's tree (parse_syntax ends the root at its end): none of
                            // it is read
                return;
            }
            std::vector<dsl::Span> out;
            finished_before_word(root, /*body=*/true, out);
            if (out.empty()) {
                return;
            }
            reduced_.assign(prefix_);
            for (const auto& span : out) {
                for (std::size_t i = span.from; i < span.to; ++i) {
                    if (reduced_[i] != '\n') {
                        reduced_[i] = ' ';
                    }
                }
            }
            prefix_ = reduced_;
        }

        /// Adds to `out` the statements under `n` that leave_out_finished() leaves out. `body` says
        /// whether `n` is a block.
        void finished_before_word(const Node& n, bool body, std::vector<dsl::Span>& out) const
        {
            constexpr std::size_t kKept
                = 2; // the statements right above the word, which the engine reads
            if (body) {
                std::size_t finished = 0;
                for (const auto& c : n.children) {
                    if (c.to <= limit_ && c.to > c.from && c.type != NodeType::Punct) {
                        ++finished;
                    }
                }
                for (const auto& c : n.children) {
                    if (c.to > limit_ || c.to == c.from || c.type == NodeType::Punct) {
                        continue;
                    }
                    if (finished > kKept) {
                        out.push_back({ c.from, c.to });
                    } else if (finished > 1) {
                        hollow(c, out); // kept, but not what its blocks hold
                    } else {
                        finished_before_word(
                            c, is_body(c.type), out); // the last: the word may go on with it
                    }
                    --finished;
                }
            }
            // On into the statement the word is in or, past a block's end, the last one before it.
            const Node* last = nullptr;
            for (const auto& c : n.children) {
                if (c.from < limit_ && c.to > c.from) {
                    last = &c;
                }
            }
            if (!last || (body && last->to <= limit_)) {
                return; // a body's finished ones are done above
            }
            finished_before_word(*last, is_body(last->type), out);
        }

        /// The statements in `n`'s blocks: a statement the engine reads is read by its head.
        static void hollow(const Node& n, std::vector<dsl::Span>& out)
        {
            if (is_body(n.type)) {
                for (const auto& c : n.children) {
                    if (c.to > c.from && c.type != NodeType::Punct) {
                        out.push_back({ c.from, c.to });
                    }
                }
                return;
            }
            for (const auto& c : n.children) {
                hollow(c, out);
            }
        }

        /// The tokens of the word's line before the word. Lexing the line alone is enough: a
        /// one-line string cannot reach past it, and word_back reads no further. Where the line
        /// starts inside a block comment or a token (a block string), lexing starts after it.
        void lex_line()
        {
            std::size_t from = prefix_.rfind('\n');
            from = from == std::string_view::npos ? 0 : from + 1;
            for (const auto& c : tree_.comments) {
                if (c.from < from && c.to > from) {
                    from = c.to;
                }
            }
            // The innermost node over the line's start: a token there spans lines.
            const Node* n = &tree_.root;
            for (bool deeper = true; deeper;) {
                deeper = false;
                for (auto it = n->children.rbegin(); it != n->children.rend(); ++it) {
                    if (it->to <= from) {
                        break;
                    }
                    if (it->from < from) {
                        n = &*it;
                        deeper = true;
                        break;
                    }
                }
            }
            if (n != &tree_.root && n->children.empty()) {
                from = std::max<std::size_t>(from, n->to);
            }
            if (from >= prefix_.size()) {
                return;
            }
            dsl::Lexed lexed = dsl::lex_source(prefix_.substr(from));
            tokens_ = std::move(lexed.tokens);
            for (auto& t : tokens_) {
                t.from += static_cast<std::uint32_t>(from);
                t.to += static_cast<std::uint32_t>(from);
            }
        }

        // ── Strings ──

        /// In a string being written: a library after `import`, a tag after `tag`.
        void in_string(std::size_t quote, Result& result)
        {
            const std::size_t from = quote + 1;
            std::size_t to = offset_;
            while (to < text_.size() && text_[to] != '"' && text_[to] != '\n') {
                ++to;
            }
            if (to == text_.size()
                || text_[to] != '"') { // no closing quote: the word at the cursor
                to = offset_;
                while (to < text_.size()
                    && (is_ascii_word(text_[to]) || text_[to] == '@' || text_[to] == '^'
                        || text_[to] == '.' || text_[to] == '-')) {
                    ++to;
                }
            }
            result.replace = { static_cast<std::uint32_t>(from), static_cast<std::uint32_t>(to) };
            query_ = text_.substr(from, offset_ - from);
            const std::size_t n = tokens_.size();
            if (n < 2 || tokens_[n - 2].kind != dsl::Lexeme::Kind::Identifier) {
                return;
            }
            const auto& word = tokens_[n - 2];
            const std::string_view keyword = text_.substr(word.from, word.to - word.from);
            if (keyword == "import") {
                if (!libs_) {
                    return finish(result);
                }
                // The item writes the closing quote, and the alias the apps' Add gives the library
                // when no `as` follows: `import "flowchart" as fc`. A file's path is not offered:
                // the engine reads no folder.
                const bool closed = to < text_.size() && text_[to] == '"';
                if (closed) {
                    result.replace.to = static_cast<std::uint32_t>(to + 1);
                }
                const bool aliased = closed && followed_by_as(to + 1);
                // The document's other libraries: the parse holds this one too when its string is
                // closed.
                std::vector<LibraryUse> others
                    = model_.libraries.value_or(std::vector<LibraryUse> { });
                if (closed) {
                    const std::string_view written = text_.substr(from, to - from);
                    const std::string_view name = written.substr(0, written.find('@'));
                    if (auto it = std::ranges::find(others, name, &LibraryUse::name);
                        it != others.end()) {
                        others.erase(it);
                    }
                }
                for (const auto& l : libs_->available) {
                    if (!match(l.name, query_)) {
                        continue; // before the alias is worked out
                    }
                    // A built-in library without a range, as the apps' Add writes it; one on disk
                    // with its major version.
                    std::string insert
                        = LibraryUse { l.name, library::new_import_range(l.name, l.version), "" }
                              .spec()
                        + '"';
                    if (!aliased && !writes_names_under(default_library_alias(l.name))) {
                        if (std::string alias
                            = library::new_library_use(model_, l.name, others).alias;
                            alias != default_library_alias(l.name)) {
                            insert += " as " + alias;
                        }
                    }
                    add(l.name, ItemKind::Library,
                        l.version + (l.description ? " — " + *l.description : ""), kLanguageTier,
                        std::move(insert));
                }
            } else if (keyword == "tag") {
                // The tags the other items use. Not those of the element or the line the string is
                // a clause of, where the model holds that clause: an editor writes both quotes at
                // the first, and the model then holds the tag between them, empty or half typed,
                // on that item; and what the item has already is not offered again. The one being
                // written is, where another item has it. The empty tag is never one. (A string
                // with no closing quote is no clause yet: the item is not found, and every use
                // counts.)
                const std::string_view written = text_.substr(from, to - from);
                const std::vector<std::string>* own = tags_declared_over(quote);
                std::unordered_set<std::string_view> seen;
                if (own) {
                    const auto being_written = std::ranges::find(*own, written);
                    for (auto it = own->begin(); it != own->end(); ++it) {
                        if (it != being_written) {
                            seen.insert(*it);
                        }
                    }
                }
                auto tags = [&](const std::vector<std::string>& of) {
                    if (&of == own) {
                        return;
                    }
                    for (const auto& t : of) {
                        if (!t.empty() && seen.insert(t).second) {
                            add(t, ItemKind::Tag, "tag", kDocumentTier);
                        }
                    }
                };
                for (const auto& e : model_.elements) {
                    tags(e.tags);
                }
                for (const auto& r : model_.relationships) {
                    tags(r.tags);
                }
                // Then the predefined styles of the document's theme (`blue`), which a tag applies:
                // where a tag is given (a declaration, a `style … tag`), not where one picks
                // (`include tag`), and only those with a look for what is written, a line or an
                // element. The line's words before the keyword, as written (the tree may have taken
                // them, and the prefix blanked them); none when the keyword ends an earlier line.
                const std::size_t start = line_start();
                const std::size_t at = tokens_[n - 2].from;
                const std::string_view head
                    = at >= start ? text_.substr(start, at - start) : std::string_view();
                const auto words = dsl::lex_source(head).tokens;
                auto head_word = [&](std::size_t k) {
                    return k < words.size()
                        ? head.substr(words[k].from, words[k].to - words[k].from)
                        : std::string_view();
                };
                // The last of `include`, `exclude`, `align`, `pin` and `style` on the line says
                // what the tag is for (a one-line `view v { include tag "` too): picking items, or
                // a block's selector.
                std::string_view opener;
                std::size_t opened = 0;
                for (std::size_t k = 0; k < words.size(); ++k) {
                    // An item may have one of these names: `pin = container`, `a -> pin`.
                    const auto after = head_word(k + 1);
                    if (after == "=" || after == "->" || (k > 0 && head_word(k - 1) == "->")) {
                        continue;
                    }
                    if (const auto w = head_word(k); w == "include" || w == "exclude"
                        || w == "align" || w == "pin" || w == "style") {
                        opener = w;
                        opened = k;
                    }
                }
                if (!opener.empty() && opener != "style") {
                    return finish(result);
                }
                // `style "…"` (a look on a declaration, an error) is no block's selector.
                if (opener == "style" && opened + 1 < words.size()
                    && words[opened + 1].kind == dsl::Lexeme::Kind::String) {
                    opener = { };
                }
                // `style relationship … tag "`, or `a -> b … tag "`: a line's.
                bool line = opener == "style" && head_word(opened + 1) == "relationship";
                if (opener.empty()) {
                    for (const auto& t : words) {
                        if (t.kind == dsl::Lexeme::Kind::Punct
                            && head.substr(t.from, t.to - t.from).find('>')
                                != std::string_view::npos) {
                            line = true;
                        }
                    }
                }
                // A library theme is resolved as the default; the document's own themes as they
                // are.
                const auto theme
                    = model_.theme ? resolve_theme(*model_.theme, model_.themes) : std::nullopt;
                const std::vector<TagLook> looks = tag_looks(theme ? *theme : default_theme());
                for (const auto& look : looks) {
                    if (!(line ? look.line : look.element).empty()
                        && seen.insert(look.tag).second) {
                        add(look.tag, ItemKind::Tag, "predefined style", kDocumentTier);
                    }
                }
            }
            finish(result);
        }

        /// Whether the document writes names under `alias` (`flowchart:process`): as a kind, a
        /// kind's base, a style rule's selector or a shape. An `import` of the library under
        /// another alias would make them unknown. The aliases written are gathered from the whole
        /// tree once.
        bool writes_names_under(const std::string& alias)
        {
            if (!written_aliases_) {
                written_aliases_.emplace();
                const std::string_view text = parsed_text_ ? *parsed_text_ : text_;
                const auto gather = [&](const auto& self, const Node& n) -> void {
                    const std::string_view written
                        = text.substr(std::min<std::size_t>(n.from, text.size()), n.to - n.from);
                    std::size_t colon = 0;
                    while (colon < written.size() && is_ascii_word(written[colon])) {
                        ++colon;
                    }
                    if (colon > 0 && colon + 1 < written.size() && written[colon] == ':'
                        && is_ascii_word(written[colon + 1])) {
                        written_aliases_->emplace(written.substr(0, colon));
                    }
                    for (const auto& c : n.children) {
                        self(self, c);
                    }
                };
                gather(gather, parsed_.tree.root);
            }
            return written_aliases_->contains(alias);
        }

        /// Whether `as` is the next word on the line from `at`.
        bool followed_by_as(std::size_t at) const
        {
            while (at < text_.size() && (text_[at] == ' ' || text_[at] == '\t')) {
                ++at;
            }
            return text_.substr(at, 2) == "as"
                && (at + 2 == text_.size() || !is_ascii_word(text_[at + 2]));
        }

        // ── Where the cursor is ──

        /// The node's text. The tree is of the text before the word, so its offsets are of that.
        std::string_view node_text(const Node& n) const
        {
            return prefix_.substr(n.from, n.to - n.from);
        }

        /// Whether a line break comes between `from` and the word.
        bool break_before_word(std::size_t from) const
        {
            return prefix_.substr(std::min(from, prefix_.size())).find('\n')
                != std::string_view::npos;
        }

        /// The token before the word, `back` tokens back (0 the last), when it is on the word's
        /// line.
        std::optional<std::string_view> word_back(std::size_t back) const
        {
            if (back >= tokens_.size()) {
                return std::nullopt;
            }
            const auto& t = tokens_[tokens_.size() - 1 - back];
            if (break_before_word(t.to)) {
                return std::nullopt;
            }
            // Every token between it and the word must be on the line too: a break after an earlier
            // one shows in break_before_word of that earlier token's end, which is before this
            // one's.
            return prefix_.substr(t.from, t.to - t.from);
        }

        /// Finds the statement and the block the word is in, and offers what fits there.
        void locate()
        {
            // The chain of nodes the input ends in: from the document down to the innermost
            // statement.
            std::vector<const Node*> chain = chain_of(tree_);
            // A line the parser could not read swallows the lines after it up to one it can, and
            // the statement being typed is not one yet: read the word's line again without the
            // lines above it that went into the error (blanked, so offsets stay).
            const Node* swallowed = nullptr;
            for (const Node* n : chain) {
                if (const Node* last = last_real(*n);
                    last && last->type == NodeType::Error && last->from < line_start()) {
                    swallowed = last;
                }
            }
            if (swallowed) {
                blanked_ = std::string(prefix_);
                for (std::size_t i = swallowed->from; i < line_start(); ++i) {
                    if (blanked_[i] != '\n') {
                        blanked_[i] = ' ';
                    }
                }
                prefix_ = blanked_;
                tree_ = dsl::parse_syntax(prefix_);
                chain = chain_of(tree_);
            }
            place(chain);
        }

        /// Where the word's line starts.
        std::size_t line_start() const
        {
            const auto nl = prefix_.rfind('\n');
            return nl == std::string_view::npos ? 0 : nl + 1;
        }

        /// The nodes the text before the word ends in, from the document inwards. Tokens, names and
        /// values are left out.
        static std::vector<const Node*> chain_of(const dsl::Tree& tree)
        {
            std::vector<const Node*> chain { &tree.root };
            for (const Node* n = &tree.root;;) {
                const Node* last = last_real(*n);
                if (!last || is_leaf(last->type) || is_atom(last->type)) {
                    break;
                }
                chain.push_back(last);
                n = last;
            }
            return chain;
        }

        /// Finds the innermost open block in `chain` and the statement being written in it, if any,
        /// and hands over to the function for that kind of block. Each takes `current`, the
        /// statement, or nullptr where a new one starts. Most take `inner` too, the nodes from it
        /// inwards.
        void place(const std::vector<const Node*>& chain)
        {
            // The innermost open block: a body whose `}` has not come yet.
            std::size_t body = 0; // the document
            for (std::size_t i = chain.size(); i-- > 1;) {
                const Node& n = *chain[i];
                if (!is_body(n.type)) {
                    continue;
                }
                const Node* last = last_real(n);
                const bool closed = last && last->type == NodeType::Punct && node_text(*last) == "}"
                    && n.children.size() > 1;
                if (!closed) {
                    body = i;
                    break;
                }
            }
            const Node* statement = body + 1 < chain.size() ? chain[body + 1] : nullptr;
            // Words the parser could not read as a statement: an error, which the handlers below
            // read by its words (`direction` waits for its value) or leave alone.
            if (const Node* last = last_real(*chain[body]);
                !statement && last && last->type == NodeType::Error) {
                statement = last;
            }
            // A statement on an earlier line is finished, and the word starts the next one, unless
            // the word's line is indented under it, which goes on with it (docs/dsl/syntax.md,
            // "Lines and statements"): then its next clause starts there, as a list or a clause on
            // the line above ends with it.
            const bool on_its_line = statement && !break_before_word(statement->to);
            const bool below = statement && !on_its_line && continues_below(*statement);
            // A line indented under any other statement goes on with it too, and what it may hold
            // there is not read here: nothing is offered, rather than a statement the parser would
            // refuse.
            if (statement && !on_its_line && !below && statement->type != NodeType::Error
                && dsl::continues_statement(prefix_, tree_.comments, statement->from, word_from_)) {
                return;
            }
            const Node* current = on_its_line || below ? statement : nullptr;
            std::span<const Node* const> inner;
            if (current && current->type == NodeType::Error) {
                error_ = current;
                inner = std::span<const Node* const>(&error_, 1);
            } else if (below) {
                inner = std::span<const Node* const>(chain).subspan(body + 1, 1);
            } else if (current) {
                inner = std::span<const Node* const>(chain).subspan(body + 1);
            }
            const NodeType block = body == 0 ? NodeType::Document : chain[body]->type;
            switch (block) {
            case NodeType::Document:
                return document(current, inner);
            case NodeType::ModelBody:
                return model(chain, body, current, inner);
            case NodeType::ViewBody:
                return view(chain, body, current, inner);
            case NodeType::StyleBody:
                return style_body(chain, body, current);
            case NodeType::KindBody:
                return kind_body(*chain[body - 1], current);
            case NodeType::ThemeBody:
                return theme_body(current, inner);
            case NodeType::SeqBody:
                return steps(chain, body, current);
            default:
                return;
            }
        }

        // ── The document's top level ──

        /// What fits at the top level.
        void document(const Node* current, std::span<const Node* const> inner)
        {
            if (!current) {
                for (auto k : dsl::kTopLevelKeywords) {
                    add(std::string(k), ItemKind::Keyword, "", kLanguageTier);
                }
                return;
            }
            const Node* last = last_real(*current);
            switch (current->type) {
            case NodeType::ImportDecl:
                // A library's alias; a file takes none.
                if (last && last->type == NodeType::String
                    && !dsl::names_file(dsl::unquote(node_text(*last)))) {
                    add("as", ItemKind::Keyword, "", kLanguageTier);
                }
                return;
            case NodeType::ModelBlock:
                // `model "Shop" description "…" {`: after the word or the title, the description.
                if (last
                    && (last->type == NodeType::Label
                        || (last->type == NodeType::Keyword && node_text(*last) == "model"))
                    && !current->child(NodeType::Description)) { // one is enough
                    add("description", ItemKind::Keyword, "what the model is about", kLanguageTier);
                }
                return;
            case NodeType::ViewBlock:
                if (last && last->type == NodeType::Name) {
                    add("of", ItemKind::Keyword, "", kLanguageTier);
                }
                if (last && last->type == NodeType::Keyword && node_text(*last) == "of") {
                    view_of();
                }
                return;
            case NodeType::ThemeDecl:
                if (last && last->type == NodeType::Keyword) {
                    themes();
                }
                return;
            case NodeType::ThemeDef: {
                const Node* innermost = inner.back();
                if (innermost->type == NodeType::ThemeBase
                    && last_real(*innermost)->type == NodeType::Keyword) {
                    themes();
                } else if (last && last->type == NodeType::Name) {
                    add("extends", ItemKind::Keyword, "", kLanguageTier);
                }
                return;
            }
            case NodeType::KindDef: {
                const Node* innermost = inner.back();
                if (innermost->type == NodeType::KindBase
                    && last_real(*innermost)->type == NodeType::Punct) {
                    add("relationship", ItemKind::Keyword, "a kind of line", kLanguageTier);
                    relationship_kinds();
                    kinds(/*scenario=*/false, /*respell=*/true,
                        [](const std::string&) { return true; }, /*note_base=*/true);
                }
                return;
            }
            case NodeType::StyleBlock:
                return style_selector(*current, /*in_theme=*/false);
            default:
                return;
            }
        }

        /// What a view may be of: an element or a scenario.
        void view_of()
        {
            elements(prefixes(), NameUse::Reference); // scope_ is empty at the top level
            for (const auto& s : model_.scenarios) {
                add(s.id, ItemKind::Scenario, "scenario \"" + s.name + "\"", kDocumentTier);
            }
        }

        // ── The model ──

        /// Whether `element` can't contain other elements, a port among them.
        bool holds_nothing(const Element& element)
        {
            return !kind_table().can_contain(element.kind);
        }

        /// The id of the element whose body is chain[body], or empty for the model block.
        std::string owner_id(std::span<const Node* const> chain, std::size_t body) const
        {
            for (std::size_t i = body; i-- > 0;) {
                const Node& n = *chain[i];
                if (n.type == NodeType::ElementDecl) {
                    if (const Element* e = element_declared_at(n.from)) {
                        return e->id;
                    }
                    return { };
                }
                if (n.type == NodeType::ModelBlock) {
                    return { };
                }
            }
            return { };
        }

        /// Where `from` in the text is in the text the parse is of; nowhere inside a change.
        std::optional<std::uint32_t> parsed_offset(std::uint32_t from) const
        {
            if (!parsed_text_ || from < same_) {
                return from;
            }
            if (from < text_.size() - tail_) {
                return std::nullopt;
            }
            return static_cast<std::uint32_t>(from - text_.size() + parsed_text_->size());
        }

        /// The element whose declaration starts at `at`, or nullptr when the last parse has none
        /// there.
        const Element* element_declared_at(std::uint32_t at) const
        {
            const auto from = parsed_offset(at);
            if (!from) {
                return nullptr;
            }
            for (const auto& [id, src] : parsed_.source_map.elements) {
                if (src.decl.from == *from) {
                    return model_.elements.find(id);
                }
            }
            return nullptr;
        }

        /// The tags of the element or the line that the string opened at `quote` is a clause of,
        /// when the model holds it: a statement the lowering dropped has none, nor has a string
        /// not closed yet, nor a clause written since an older parse. With the parse of an older
        /// text they are what the item had then, so a spelling the item had is left out even
        /// where another item has it, until the text is parsed again.
        const std::vector<std::string>* tags_declared_over(std::size_t quote) const
        {
            const auto at = parsed_offset(static_cast<std::uint32_t>(quote));
            if (!at) {
                return nullptr;
            }
            for (const auto& [id, src] : parsed_.source_map.relationships) {
                if (src.decl.from <= *at && *at < src.decl.to) {
                    const Relationship* r = model_.relationships.find(id);
                    return r ? &r->tags : nullptr;
                }
            }
            for (const auto& [id, src] : parsed_.source_map.elements) {
                // Its head and its clauses: its body is its children's.
                if (src.decl.from <= *at && *at < (src.body ? src.body->from : src.decl.to)) {
                    const Element* e = model_.elements.find(id);
                    return e ? &e->tags : nullptr;
                }
            }
            return nullptr;
        }

        /// The line whose declaration starts at `at`, or nullptr when the last parse has none
        /// there.
        const Relationship* relationship_declared_at(std::uint32_t at) const
        {
            const auto from = parsed_offset(at);
            if (!from) {
                return nullptr;
            }
            for (const auto& [id, src] : parsed_.source_map.relationships) {
                if (src.decl.from == *from) {
                    return model_.relationships.find(id);
                }
            }
            return nullptr;
        }

        /// What fits in the model's body, or in an element's or a group's.
        void model(std::span<const Node* const> chain, std::size_t body, const Node* current,
            std::span<const Node* const> inner)
        {
            const std::string scope = owner_id(chain, body);
            scope_ = scope;
            if (!current) {
                return model_statement();
            }
            switch (current->type) {
            case NodeType::ElementDecl:
                return element_decl(*current, inner);
            case NodeType::Relationship:
                return relationship(*current, inner);
            default:
                return;
            }
        }

        /// A new statement in a model body: `group`, a name to start a line from, and the
        /// fragments. (A compartment's line goes indented under its declaration, which reads it as
        /// its clause.)
        void model_statement()
        {
            // An element that can't contain others takes neither a group of them nor a fragment.
            const Element* owner = scope_.empty() ? nullptr : model_.elements.find(scope_);
            const bool takes_none = owner && holds_nothing(*owner);
            if (!takes_none) {
                add("group", ItemKind::Keyword, "", kLanguageTier);
            }
            elements(prefixes(), NameUse::Reference);
            if (libs_ && !takes_none) {
                for (const auto& p : libs_->palette) {
                    if (p.type == "fragment"
                        && match(p.ref, query_)) { // before the snippet is built
                        add(p.ref, ItemKind::Snippet,
                            p.label + (p.description ? " — " + *p.description : ""), kSnippetTier,
                            indented(fragment_snippet(libs_->set, p.alias, p.id)), 0, true);
                    }
                }
            }
        }

        /// `text` with each line after its first indented as the word's line is, for a statement of
        /// several lines written at the word.
        std::string indented(std::string text) const
        {
            const std::size_t line
                = word_from_ == 0 ? std::string_view::npos : text_.rfind('\n', word_from_ - 1);
            const std::size_t start = line == std::string_view::npos ? 0 : line + 1;
            std::size_t end = start;
            while (end < word_from_ && (text_[end] == ' ' || text_[end] == '\t')) {
                ++end;
            }
            const std::string_view indent = text_.substr(start, end - start);
            if (indent.empty()) {
                return text;
            }
            std::string out;
            out.reserve(text.size());
            for (const char c : text) {
                out += c;
                if (c == '\n') {
                    out += indent;
                }
            }
            return out;
        }

        /// Whether the word's line, below `statement`, goes on with it as its next clause:
        /// `statement` is a declaration (without a body) or a relationship, and the word's line is
        /// indented under it, by the parser's rule.
        bool continues_below(const Node& statement) const
        {
            if (statement.type != NodeType::ElementDecl
                && statement.type != NodeType::Relationship) {
                return false;
            }
            const Node* last = last_real(statement);
            if (last && last->type == NodeType::ModelBody) {
                return false;
            }
            return dsl::continues_statement(prefix_, tree_.comments, statement.from, word_from_);
        }

        /// What fits in an element's declaration: a kind after the `=`, then clauses and their
        /// values.
        void element_decl(const Node& decl, std::span<const Node* const> inner)
        {
            const Node* last = last_real(decl);
            if (!last) {
                return;
            }
            if (last->type == NodeType::Punct && node_text(*last) == "=") {
                // A relationship kind goes in an arrow, and a port on an element's edge.
                const auto lines = relationship_kind_names();
                // In an element that can't contain others, only a port, and nothing in a port.
                const bool top = scope_.empty();
                const Element* owner = top ? nullptr : model_.elements.find(scope_);
                if (owner && kind_table().is_port(owner->kind)) {
                    return;
                }
                const bool ports_only = owner && holds_nothing(*owner);
                return kinds(/*scenario=*/true, /*respell=*/true, [&](const std::string& k) {
                    return declares_elements(k, lines)
                        && ((!top && !ports_only) || kind_table().is_port(k) == ports_only);
                });
            }
            if (last->type == NodeType::Name) {
                return; // `name` alone: a line or a declaration, `=` or an arrow next
            }
            if (last->type == NodeType::ModelBody) {
                return; // its body is closed: nothing follows on its line
            }
            const Element* element = element_declared_at(decl.from);
            clauses(inner, element, nullptr, kElementClauses);
        }

        /// What fits in a line's declaration: a kind in the arrow, the end after it, then clauses.
        void relationship(const Node& line, std::span<const Node* const> inner)
        {
            const Node* last = last_real(line);
            if (!last) {
                return;
            }
            // The arrow being written: the innermost node, or the statement's last when the word's
            // line is indented under it (its kind may go on there: `a -[` then `flow]-> b` below).
            const Node* arrow = inner.back()->type == NodeType::Arrow ? inner.back()
                : last->type == NodeType::Arrow                       ? last
                                                                      : nullptr;
            if (arrow) {
                const Node* punct = last_real(*arrow);
                const std::string_view written = node_text(*arrow->first_child());
                const bool kinded = written == "-[" || written == "<-[";
                if (kinded && punct == arrow->first_child()) {
                    return relationship_kinds();
                }
                if (kinded && !(punct->type == NodeType::Punct && node_text(*punct) == "]->")) {
                    return;
                }
                return ends();
            }
            // A single word on a line of its own: a statement being typed, `=` or an arrow next. (A
            // word indented under a declaration is its fact, which the parser reads as one.)
            if (last->type == NodeType::QualifiedName && last == line.first_child()) {
                return;
            }
            const Relationship* r = relationship_declared_at(line.from);
            clauses(inner, nullptr, r, kLineClauses);
        }

        /// After a declaration's head, or in one of its clauses: the clause being written, or the
        /// next.
        void clauses(std::span<const Node* const> inner, const Element* element,
            const Relationship* line, const std::vector<std::string>& words)
        {
            const Node& innermost = *inner.back();
            const Node* last = last_real(innermost);
            // A clause written once is not offered again (`in`, `on`, `description`, `classifier`).
            // A port sits on its owner's edge, in no group.
            const bool port = element && kind_table().is_port(element->kind);
            auto unwritten = [&](const std::string& w) {
                if (port && w == "in") {
                    return false;
                }
                static constexpr std::pair<std::string_view, NodeType> kOnce[]
                    = { { "in", NodeType::In }, { "on", NodeType::On },
                          { "description", NodeType::Description },
                          { "classifier", NodeType::Classifier } };
                for (const auto& [word, type] : kOnce) {
                    if (w == word) {
                        return inner.front()->child(type) == nullptr;
                    }
                }
                return true;
            };
            switch (innermost.type) {
            case NodeType::On:
                if (!element) {
                    return; // a line is on nothing
                }
                if (last && last->type == NodeType::Keyword) {
                    return ends(element);
                }
                break;
            case NodeType::In: {
                // Its groups, then more of them or the next clause; a fact goes before `in`, so
                // none is offered after it.
                const bool first = last && last->type == NodeType::Keyword;
                if (port) {
                    return;
                }
                group_elements(
                    element, innermost, first ? NameUse::Reference : NameUse::LaterGroup);
                if (first) {
                    return;
                }
                for (const auto& w : words) {
                    if (unwritten(w)) {
                        add(w, ItemKind::Keyword, "", kLanguageTier);
                    }
                }
                return;
            }
            case NodeType::Fact:
                if (last && last->type == NodeType::Name) {
                    const std::string_view name = node_text(*last);
                    const std::vector<FactSpec> facts = fact_specs(element, line);
                    if (find_fact_spec(facts, name)) {
                        return fact_value(element, line, name, &facts);
                    }
                    // Without the kind's facts (no libraries given), `of` is still a c4 instance's
                    // element.
                    if (facts.empty() && element && name == "of") {
                        return elements(prefixes(), NameUse::Reference);
                    }
                    return;
                }
                break;
            case NodeType::End: {
                if (last && last->type == NodeType::EndFact && node_text(*last) == "not") {
                    return add("navigable", ItemKind::Keyword, "", kLanguageTier);
                }
                for (const auto& f : kEndFacts) {
                    add(f, ItemKind::Keyword, "", kLanguageTier);
                }
                for (const auto& w : kLineClauses) {
                    if (unwritten(w)) {
                        add(w, ItemKind::Keyword, "", kLanguageTier);
                    }
                }
                return;
            }
            case NodeType::EndFact: {
                const std::string_view fact = node_text(*innermost.first_child());
                if (fact == "not" && last == innermost.first_child()) {
                    return add("navigable", ItemKind::Keyword, "", kLanguageTier);
                }
                if ((fact == "multiplicity" || fact == "qualifier")
                    && last == innermost.first_child()) {
                    return; // its text
                }
                for (const auto& f : kEndFacts) {
                    add(f, ItemKind::Keyword, "", kLanguageTier);
                }
                for (const auto& w : kLineClauses) {
                    if (unwritten(w)) {
                        add(w, ItemKind::Keyword, "", kLanguageTier);
                    }
                }
                return;
            }
            case NodeType::Classifier:
            case NodeType::Tag:
            case NodeType::Description:
            case NodeType::Prop:
            case NodeType::StyleProp:
            case NodeType::Shape:
            case NodeType::Multiplicity:
            case NodeType::Member:
                if (innermost.children.back().type == NodeType::Error) {
                    return; // its text comes next
                }
                break;
            default:
                break;
            }
            for (const auto& w : words) {
                if (unwritten(w)) {
                    add(w, ItemKind::Keyword, "", kLanguageTier);
                }
            }
            if (element) {
                compartment_words(*element);
            }
            for (const auto& spec : fact_specs(element, line)) {
                std::string detail = spec.description.empty()
                    ? std::string(fact_type_name(spec.type))
                    : spec.description;
                if (spec.type == FactType::Values) {
                    detail += " (";
                    for (std::size_t i = 0; i < spec.values.size(); ++i) {
                        detail += (i ? ", " : "") + spec.values[i];
                    }
                    detail += ")";
                }
                add(spec.name, ItemKind::Fact, detail, kLibraryTier);
            }
        }

        /// The facts the libraries' kinds give an element or a line, or none without libraries.
        std::vector<FactSpec> fact_specs(const Element* element, const Relationship* line) const
        {
            if (!libs_) {
                return { };
            }
            const auto lookup = libs_->set.lookup();
            const auto bases = libs_->set.kind_bases();
            if (element) {
                return library::element_fact_specs(
                    model_.kinds, element->written_kind(), lookup, bases);
            }
            if (line) {
                return library::relationship_fact_specs(model_, *line, lookup, bases);
            }
            return { };
        }

        /// The values a fact takes, or elements for a fact that names one.
        void fact_value(const Element* element, const Relationship* line, std::string_view name,
            const std::vector<FactSpec>* known = nullptr)
        {
            std::vector<FactSpec> own;
            if (!known) {
                own = fact_specs(element, line);
                known = &own;
            }
            const FactSpec* spec = find_fact_spec(*known, name);
            if (!spec) {
                return;
            }
            if (spec->type == FactType::Element && element) {
                // What the inspector's pop-up offers (a c4 instance's `of`: what C4 deploys).
                for (const auto& found :
                    library::LibraryCheck(model_, libs_->set).element_fact_choices(*element)) {
                    if (found.fact == spec->name) {
                        for (const auto& option : found.elements) {
                            if (option.offered) {
                                if (const Element* e = model_.elements.find(option.id)) {
                                    element_item(*e, prefixes());
                                }
                            }
                        }
                    }
                }
                return;
            }
            if (spec->type == FactType::Element || spec->type == FactType::Elements) {
                return elements(prefixes(), NameUse::Reference);
            }
            for (const auto& w : library::fact_words(*spec)) {
                add(w, ItemKind::Value, w == spec->default_value ? "default" : "", kLanguageTier);
            }
        }

        // ── Views ──

        /// What fits in a view's body.
        void view(std::span<const Node* const> chain, std::size_t body, const Node* current,
            std::span<const Node* const> inner)
        {
            // The view's scope: selectors resolve from it.
            const Node& block = *chain[body - 1];
            const View* drawn = nullptr;
            const auto from = parsed_offset(block.from);
            for (const auto& [id, src] : parsed_.source_map.views) {
                if (from && src.decl.from == *from) {
                    drawn = model_.views.find(id);
                }
            }
            if (drawn && drawn->scope) {
                scope_ = *drawn->scope;
            }
            if (!current) {
                for (auto k : dsl::kViewKeywords) {
                    if (k != "autonumber"
                        || (drawn && drawn->scenario)) { // it numbers a scenario's messages
                        add(std::string(k), ItemKind::Keyword, "", kLanguageTier);
                    }
                }
                // An arrow starts at a named decoration: `memo -> api`.
                if (drawn) {
                    for (const auto& d : drawn->decorations) {
                        if (d.name && d.kind != DecorationKind::Arrow) {
                            add(*d.name, ItemKind::Element, std::string(decoration_word(d.kind)),
                                kLanguageTier);
                        }
                    }
                }
                return;
            }
            const Node* last = last_real(*current);
            const Node& innermost = *inner.back();
            const auto use = NameUse::Reference;
            // `tag` in a list, before its text in quotes.
            auto unfinished_tag = [](const Node& entry) {
                const Node* tag
                    = entry.type == NodeType::ViewSelector ? entry.child(NodeType::Tag) : nullptr;
                return tag && !tag->child(NodeType::String);
            };
            // The kinds that pick something: only those some element is of or is built on.
            auto picking_kinds = [&] {
                std::unordered_set<std::string> used;
                for (const auto& e : model_.elements) {
                    for (std::optional<std::string> k = e.kind; k && used.insert(*k).second;) {
                        k = base_of(*k, kind_bases());
                    }
                }
                kinds(/*scenario=*/false, /*respell=*/false,
                    [&](const std::string& k) { return used.contains(k); }, /*note_base=*/true);
            };
            // Among the names of an `align` or a `pin … last`: a tag, or a kind before its tag. Not
            // `tag` after an element's name, which it would turn into a kind.
            const std::string_view word = last && last->type == NodeType::QualifiedName
                ? node_text(*last)
                : std::string_view();
            const bool after_kind = !word.empty()
                && (std::ranges::find(builtin_kinds(), word) != builtin_kinds().end()
                    || find_kind(model_.kinds, word) || word.find(':') != std::string_view::npos);
            auto selectors = [&] {
                if (word.empty() || after_kind) {
                    add("tag", ItemKind::Keyword, "every element with a tag", kLanguageTier);
                }
                if (!after_kind) { // only its tag follows a kind
                    picking_kinds();
                }
            };
            switch (current->type) {
            case NodeType::Include:
            case NodeType::Exclude: {
                if (innermost.type == NodeType::ViewSelector || innermost.type == NodeType::Tag) {
                    return;
                }
                elements(prefixes(), use);
                add("*", ItemKind::Keyword, "every element in the view's scope", kLanguageTier);
                if (current->type == NodeType::Include) {
                    add("**", ItemKind::Keyword, "the scope's elements and their neighbours",
                        kLanguageTier);
                }
                add("tag", ItemKind::Keyword, "", kLanguageTier);
                return picking_kinds();
            }
            case NodeType::LayoutStmt:
                if (current->child(NodeType::QualifiedName)) {
                    // `layout of api …`: after the container, its direction only.
                    if (last->type == NodeType::QualifiedName) {
                        add("direction", ItemKind::Keyword, "", kLanguageTier);
                    }
                    // `direction` cut short at the end of its line is read without its value.
                    if (last->type == NodeType::DirectionOption
                        && !last->child(NodeType::Direction)) {
                        for (const auto& d : kDirections) {
                            add(d, ItemKind::Value, "", kLanguageTier);
                        }
                    }
                } else if (last->type == NodeType::Keyword && node_text(*last) == "of") {
                    return elements(prefixes(), use);
                } else if (last->type == NodeType::Keyword) {
                    for (auto a : kLayoutAlgorithms) {
                        add(std::string(a), ItemKind::Value, "", kLanguageTier);
                    }
                    add("of", ItemKind::Keyword, "a container's own direction", kLanguageTier);
                    // `layout direction right`: the view's default algorithm.
                    add("direction", ItemKind::Keyword, "", kLanguageTier);
                    add("spacing", ItemKind::Keyword, "", kLanguageTier);
                } else if (last->type == NodeType::Algorithm && node_text(*last) == "direction") {
                    // `layout direction` waits for its value before it reads as one.
                    for (const auto& d : kDirections) {
                        add(d, ItemKind::Value, "", kLanguageTier);
                    }
                } else if (last->type == NodeType::Algorithm && node_text(*last) == "sequence") {
                    // A sequence takes neither a direction nor a spacing.
                } else if (last->type == NodeType::Algorithm
                    || last->type == NodeType::DirectionOption
                    || last->type == NodeType::SpacingOption) {
                    add("direction", ItemKind::Keyword, "", kLanguageTier);
                    add("spacing", ItemKind::Keyword, "", kLanguageTier);
                }
                return;
            case NodeType::Pin:
                // `first` and `last` end the line; the other placements take the element to place
                // by.
                if (last->type == NodeType::FlowEnd || unfinished_tag(*last)) {
                    return;
                }
                if (last->type == NodeType::Keyword || after_kind) {
                    selectors(); // `pin tag "db" last`: every element with the tag
                }
                if (after_kind) {
                    return;
                }
                if (last->type == NodeType::Keyword || last->type == NodeType::Placement) {
                    return elements(prefixes(), use);
                }
                if ((last->type == NodeType::QualifiedName || last->type == NodeType::ViewSelector)
                    && !current->child(NodeType::Coord) && !current->child(NodeType::Placement)
                    && !current->child(NodeType::FlowEnd)) {
                    const bool one = current->all(NodeType::QualifiedName).size() == 1
                        && !current->child(NodeType::ViewSelector);
                    if (one) {
                        for (const auto& a : kAnchors) {
                            add(a, ItemKind::Keyword, "", kLanguageTier);
                        }
                    }
                    // `pin a b c first`: more elements, then the end of the flow they go to.
                    elements(prefixes(), use);
                    selectors();
                    add("first", ItemKind::Keyword, "in the first layer", kLanguageTier);
                    add("last", ItemKind::Keyword, "in the last layer", kLanguageTier);
                }
                return;
            case NodeType::Align:
            case NodeType::Order:
                if (last->type == NodeType::Axis || unfinished_tag(*last)) {
                    return;
                }
                if (current->type == NodeType::Align) {
                    selectors();
                    if (after_kind) {
                        return;
                    }
                }
                elements(prefixes(), use);
                if (current->type == NodeType::Align
                    && (current->child(NodeType::ViewSelector)
                        || current->all(NodeType::QualifiedName).size() >= 2)) {
                    add("horizontally", ItemKind::Keyword, "", kLanguageTier);
                    add("vertically", ItemKind::Keyword, "", kLanguageTier);
                }
                return;
            case NodeType::Resize:
            case NodeType::Rotate:
                if (last->type == NodeType::Keyword) {
                    elements(prefixes(), use);
                }
                return;
            case NodeType::Route:
                if (last->type == NodeType::Keyword || last->type == NodeType::Arrow) {
                    return line_refs(last->type == NodeType::Keyword);
                }
                return;
            case NodeType::Connector:
                if (last->type == NodeType::String || last->type == NodeType::Arrow) {
                    return line_refs(last->type == NodeType::String);
                }
                return;
            case NodeType::ThemeDecl:
                if (last->type == NodeType::Keyword) {
                    themes();
                }
                return;
            case NodeType::NotationDecl:
                if (last->type == NodeType::Keyword) {
                    notations();
                }
                return;
            case NodeType::ViewNote:
            case NodeType::ViewText:
            case NodeType::ViewLegend:
                if (last->type == NodeType::Placement) {
                    return elements(prefixes(), use);
                }
                if (last->type == NodeType::Label
                    || (current->type == NodeType::ViewLegend
                        && (last->type == NodeType::Keyword || last->type == NodeType::Name))) {
                    for (const auto& a : kAnchors) {
                        add(a, ItemKind::Keyword, "", kLanguageTier);
                    }
                    add("size", ItemKind::Keyword, "", kLanguageTier);
                } else if (last->type == NodeType::QualifiedName || last->type == NodeType::Coord) {
                    add("size", ItemKind::Keyword, "", kLanguageTier); // after its place
                }
                return;
            case NodeType::ViewArrow:
                // An end: a named decoration of the view, or an element.
                if (last->type == NodeType::Punct || last->type == NodeType::Arrow) {
                    if (drawn) {
                        for (const auto& d : drawn->decorations) {
                            if (d.name && d.kind != DecorationKind::Arrow) {
                                add(*d.name, ItemKind::Element,
                                    std::string(decoration_word(d.kind)), kLanguageTier);
                            }
                        }
                    }
                    elements(prefixes(), use);
                }
                return;
            case NodeType::ViewBox:
                if (innermost.type == NodeType::Around) {
                    return elements(prefixes(), use);
                }
                if (last->type == NodeType::Keyword || last->type == NodeType::Name
                    || last->type == NodeType::Label) {
                    add("around", ItemKind::Keyword, "", kLanguageTier);
                    add("at", ItemKind::Keyword, "", kLanguageTier);
                } else if (last->type == NodeType::Coord) {
                    add("size", ItemKind::Keyword, "", kLanguageTier);
                }
                return;
            case NodeType::Error:
                // A statement the parser reads only once the next word is there: `direction` waits
                // for its value, `left` for its `of`.
                if (auto w = word_back(0)) {
                    if (*w == "direction") {
                        for (const auto& d : kDirections) {
                            add(d, ItemKind::Value, "", kLanguageTier);
                        }
                    }
                    if (*w == "left" || *w == "right") {
                        add("of", ItemKind::Keyword, "", kLanguageTier);
                    }
                }
                return;
            default:
                return;
            }
        }

        /// A line a `route` or `connector` names: an end (`a -> b`) or, first, a line's name.
        void line_refs(bool first)
        {
            elements(prefixes(), NameUse::Reference);
            if (!first) {
                return;
            }
            // Detail: the line's ends, without the number a route never writes (no model).
            const dsl::Printer no_model;
            for (const auto& r : model_.relationships) {
                if (dsl::is_identifier(r.id)) {
                    add(r.id, ItemKind::Line, "line " + no_model.route_ends(r), kDocumentTier);
                }
            }
        }

        // ── Styles, kinds and themes ──

        /// What fits in the selector of a `style` block: `*`, a kind, a tag, an element,
        /// `relationship` with a kind or not, or a named line.
        void style_selector(const Node& block, bool in_theme)
        {
            const Node* selector = block.child(NodeType::StyleSelector);
            if (!selector) {
                return;
            }
            const Node* last = last_real(*selector);
            if (!last) {
                add("*", ItemKind::Keyword, "every element", kLanguageTier);
                add("relationship", ItemKind::Keyword, "every line, or a relationship kind's",
                    kLanguageTier);
                add("tag", ItemKind::Keyword, "", kLanguageTier);
                // A relationship kind's rule starts with `relationship`, so a bare one is no
                // selector.
                const auto lines = relationship_kind_names();
                // A theme's `style note` colours every note; a document's, the elements of the
                // kinds it declares on note.
                const bool note_rule = in_theme || has_element_drawn_as_note(model_);
                kinds(/*scenario=*/false, /*respell=*/true,
                    [&](const std::string& k) { return declares_elements(k, lines); }, note_rule);
                // An element's id styles that element alone; a theme's rule names kinds only.
                if (!in_theme) {
                    elements(prefixes(), NameUse::Reference);
                    // A named line's rule styles that line (`style calls { … }`).
                    for (const auto& r : model_.relationships) {
                        if (dsl::is_identifier(r.id) && !model_.elements.contains(r.id)) {
                            add(r.id, ItemKind::Line,
                                "line" + (r.label ? " — " + *r.label : std::string()),
                                kDocumentTier);
                        }
                    }
                }
                return;
            }
            if (last->type == NodeType::Keyword && node_text(*last) == "relationship") {
                add("tag", ItemKind::Keyword, "", kLanguageTier);
                return relationship_kinds();
            }
            if (last->type == NodeType::ElementKind || last->type == NodeType::QualifiedName
                || last->type == NodeType::Wildcard) {
                add("tag", ItemKind::Keyword, "", kLanguageTier);
            }
        }

        /// In a style block, a decoration's look, a kind's or a theme's: keys, then a key's values.
        void style_body(std::span<const Node* const> chain, std::size_t body, const Node* current)
        {
            const Node& owner = *chain[body - 1];
            std::vector<std::string> keys;
            bool shapes = false;
            bool line_keys = false;
            switch (owner.type) {
            case NodeType::StyleBlock: {
                const Node* selector = owner.child(NodeType::StyleSelector);
                const Node* first = selector ? selector->first_child() : nullptr;
                // `relationship`, or a named line's own rule (`style calls { … }`).
                const bool lines = first
                    && ((first->type == NodeType::Keyword && node_text(*first) == "relationship")
                        || names_a_line(*first));
                const bool in_theme = body >= 3 && chain[body - 2]->type == NodeType::ThemeBody;
                keys = lines ? kRelationshipStyleKeys : kElementStyleKeys;
                line_keys = lines;
                shapes = !lines && !in_theme; // a theme colours what the document draws
                if (!lines && first && !selects_ports(*first)) {
                    std::erase(keys, "side");
                    std::erase(keys, "labelAt");
                }
                if (in_theme) {
                    std::erase(keys, "labelAt"); // a theme does not place labels
                }
                break;
            }
            case NodeType::Compartment:
                // As for a look: a key being given its value, else the next key.
                if (const Node* key = current ? current->child(NodeType::Name) : nullptr;
                    key && last_real(*current) == key) {
                    if (node_text(*key) == "keepEmpty") {
                        add("true", ItemKind::Value, "", kLanguageTier);
                        add("false", ItemKind::Value, "", kLanguageTier);
                    } else if (node_text(*key) == "placement") {
                        add("corner", ItemKind::Value, "", kLanguageTier);
                    }
                    return;
                }
                add("keepEmpty", ItemKind::Keyword, "drawn even with no lines", kLanguageTier);
                add("placement", ItemKind::Keyword, "in the top right corner", kLanguageTier);
                return;
            case NodeType::ViewLegend:
                keys = legend_style_keys();
                break;
            case NodeType::ViewArrow:
                keys = arrow_style_keys();
                break;
            case NodeType::ViewNote:
            case NodeType::ViewText:
            case NodeType::ViewBox:
                keys = decoration_style_keys();
                break;
            default:
                keys = kElementStyleKeys;
                break;
            }
            // A key being given its value; after a whole `key value`, the next key (a look on one
            // line).
            if (current && style_value(*current, shapes, line_keys)) {
                return;
            }
            if (shapes) {
                add("shape", ItemKind::Keyword, "what its elements are drawn as", kLanguageTier);
            }
            for (const auto& k : keys) {
                add(k, ItemKind::StyleKey, "", kLanguageTier);
            }
        }

        /// Whether a selector names a line: a named line's id that no element has.
        bool names_a_line(const Node& selector) const
        {
            if (selector.type != NodeType::ElementKind
                && selector.type != NodeType::QualifiedName) {
                return false;
            }
            const std::string name(node_text(selector));
            return !model_.elements.contains(name) && model_.relationships.contains(name);
        }

        /// Whether a style rule whose selector starts with `first` may style ports, so `side` fits:
        /// a tag or `*` may; a kind or an element only when it is a port.
        bool selects_ports(const Node& first)
        {
            if (first.type != NodeType::ElementKind && first.type != NodeType::QualifiedName) {
                return true;
            }
            const std::string name(node_text(first));
            if (const Element* e = model_.elements.find(name)) {
                return kind_table().is_port(e->kind);
            }
            return kind_table().is_port(name);
        }

        /// The value of a style key being written: `shape |`, `endArrow |`.
        /// False when the key's value is written already, so the next key comes.
        bool style_value(const Node& decl, bool shapes, bool lines)
        {
            if (decl.type != NodeType::StyleDecl) {
                return true;
            }
            const Node* key = decl.first_child();
            const Node* last = last_real(decl);
            if (last && last->type == NodeType::Punct) {
                return true; // `labelOffset 0, |`: a number is typed
            }
            if (!key || last != key) {
                return false;
            }
            const std::string_view name = node_text(*key);
            if (name == "shape") {
                if (shapes) {
                    shape_names();
                }
                return true;
            }
            std::span<const std::string_view> values = style_values(name);
            if (name == "labelAt") {
                values = lines ? std::span<const std::string_view>(kLineSpots)
                               : std::span<const std::string_view>(kPortSpots);
            }
            for (auto v : values) {
                add(std::string(v), ItemKind::Value, "", kLanguageTier);
            }
            if (color_style_key(name)) {
                // The web's colour names, with their hex; a hex colour is typed.
                add("none", ItemKind::Value, "no colour", kLanguageTier);
                for (const auto& c : named_colors()) {
                    add(std::string(c.name), ItemKind::Value, hex_color(c.rgb), kLanguageTier);
                }
            }
            return true;
        }

        /// A kind's body: a relationship kind's line keys, or an element kind's shape, compartments
        /// and keys.
        void kind_body(const Node& def, const Node* current)
        {
            const Node* name = def.child(NodeType::Name);
            const auto lines = relationship_kind_names();
            const bool line
                = name && std::find(lines.begin(), lines.end(), node_text(*name)) != lines.end();
            if (current && style_value(*current, !line, line)) {
                return;
            }
            if (line) {
                // A line kind's look does not place its label (lowering warns): a block does.
                for (const auto& k : kRelationshipStyleKeys) {
                    if (k != "labelAt") {
                        add(k, ItemKind::StyleKey, "", kLanguageTier);
                    }
                }
                return;
            }
            add("shape", ItemKind::Keyword, "what its elements are drawn as", kLanguageTier);
            add("compartment", ItemKind::Keyword, "a compartment its elements draw", kLanguageTier);
            // `side` places a port on its owner's edge: a kind of port's.
            const bool port = name && kind_table().is_port(node_text(*name));
            for (const auto& k : kElementStyleKeys) {
                if ((k != "side" && k != "labelAt") || port) {
                    add(k, ItemKind::StyleKey, "", kLanguageTier);
                }
            }
        }

        /// What fits in a theme's body.
        void theme_body(const Node* current, std::span<const Node* const> inner)
        {
            if (!current) {
                for (const auto& k : theme_keys()) {
                    add(k, ItemKind::StyleKey, "", kLanguageTier);
                }
                add("style", ItemKind::Keyword, "a rule for some of what the diagram draws",
                    kLanguageTier);
                return;
            }
            if (current->type == NodeType::StyleBlock && inner.size() >= 1) {
                style_selector(*current, /*in_theme=*/true);
                return;
            }
            // A colour key's value: the colour names (another theme key's value has no list).
            style_value(*current, /*shapes=*/false, /*lines=*/false);
        }

        // ── Scenarios ──

        /// What fits in the body of a scenario, a frame or a coregion.
        void steps(std::span<const Node* const> chain, std::size_t body, const Node* current)
        {
            scope_ = owner_id(chain, body - 1);
            const auto use = NameUse::Step;
            if (!current) {
                for (auto k : kFrameKindNames) {
                    add(std::string(k), ItemKind::Keyword, "", kLanguageTier);
                }
                for (auto k : dsl::kStepKeywords) {
                    add(std::string(k), ItemKind::Keyword, "", kLanguageTier);
                }
                add("found", ItemKind::Keyword, "a message whose source is not drawn",
                    kLanguageTier);
                return elements(prefixes(), use);
            }
            const Node* last = last_real(*current);
            if (!last) {
                return;
            }
            switch (current->type) {
            case NodeType::Message: {
                // A message has a participant at one end at least: no `lost` after `found` or a
                // gate.
                const Node* source = current->first_child();
                const std::string_view from = source ? node_text(*source) : std::string_view();
                const bool drawn_source = from != "found" && from != "[" && from != "]";
                // After the arrow: the target, which may be lost or created by the message.
                if (last->type == NodeType::MessageArrow) {
                    if (drawn_source) {
                        add("lost", ItemKind::Keyword, "a message whose target is not drawn",
                            kLanguageTier);
                    }
                    add("new", ItemKind::Keyword, "the message creates its target", kLanguageTier);
                    return elements(prefixes(), use);
                }
                // The parser reads `new` as a keyword only once a name follows it. A message cannot
                // create its sender, nor a participant that takes part above.
                if (node_text(*last) == "new") {
                    std::unordered_set<std::string> above;
                    if (drawn_source) {
                        if (auto id = model_.resolve_in_scope(prefixes(), from)) {
                            above.insert(*id);
                        }
                    }
                    // The scenario's own steps: those of the frames, branches and coregions around
                    // this one count too, as the lowering sees them. The engine's parse has the
                    // last few; the document's tree, the ones it left out (all before limit_, where
                    // the texts agree).
                    std::size_t scenario = body;
                    for (std::size_t i = body; i-- > 0;) {
                        if (chain[i]->type == NodeType::SeqBody) {
                            scenario = i;
                        }
                    }
                    participants_before(*chain[scenario], current->from, prefix_, above);
                    if (const Node* whole
                        = scenario_body_at(static_cast<std::uint32_t>(chain[scenario]->from))) {
                        participants_before(
                            *whole, static_cast<std::uint32_t>(limit_), text_, above);
                    }
                    excluded_ = &above;
                    elements(prefixes(), use);
                    excluded_ = nullptr;
                }
                return;
            }
            case NodeType::Activate:
            case NodeType::Deactivate:
            case NodeType::Destroy:
                if (last->type == NodeType::Keyword) {
                    return elements(prefixes(), use);
                }
                return;
            default:
                // `over` and `left of`, `right of` in a note, a ref, a continuation, an invariant
                // or a coregion name participants; more after `over`.
                if (last->type == NodeType::Keyword
                    && (node_text(*last) == "over" || node_text(*last) == "of")) {
                    return elements(prefixes(), use);
                }
                if (current->type == NodeType::SeqNote || current->type == NodeType::Ref
                    || current->type == NodeType::Continuation) {
                    if (const Node* over = last_keyword(*current);
                        over && node_text(*over) == "over") {
                        return elements(prefixes(), use);
                    }
                }
                return;
            }
        }

        /// The participants named in `n` (a tree over `text`) before `before`, by id; a name that
        /// runs past it is not read.
        void participants_before(const Node& n, std::uint32_t before, std::string_view text,
            std::unordered_set<std::string>& out) const
        {
            for (const auto& c : n.children) {
                if (c.from >= before) {
                    return;
                }
                if (c.type == NodeType::QualifiedName) {
                    if (c.to > before) {
                        return;
                    }
                    if (auto id
                        = model_.resolve_in_scope(prefixes(), text.substr(c.from, c.to - c.from))) {
                        out.insert(*id);
                    }
                } else {
                    participants_before(c, before, text, out);
                }
            }
        }

        /// The scenario body that starts at `from` in the document's tree, when the texts agree
        /// there.
        [[nodiscard]] const Node* scenario_body_at(std::uint32_t from) const
        {
            if (from >= limit_) {
                return nullptr;
            }
            const Node* n = &parsed_.tree.root;
            for (bool deeper = true; deeper;) {
                deeper = false;
                for (const auto& c : n->children) {
                    if (c.from == from && c.type == NodeType::SeqBody) {
                        return &c;
                    }
                    if (c.from <= from && from < c.to) {
                        n = &c;
                        deeper = true;
                        break;
                    }
                }
            }
            return nullptr;
        }

        /// The last keyword written in `n`, or in what it holds last.
        const Node* last_keyword(const Node& n) const
        {
            for (auto it = n.children.rbegin(); it != n.children.rend(); ++it) {
                if (it->type == NodeType::Keyword) {
                    return &*it;
                }
                if (!it->children.empty()) {
                    if (const Node* k = last_keyword(*it)) {
                        return k;
                    }
                }
            }
            return nullptr;
        }

        // ── Names ──

        /// What names may leave out where the word is, from the innermost scope outwards.
        std::vector<std::string_view> prefixes() const { return scope_prefixes(scope_); }

        /// Whether the slot takes `e`: not what it skips or excludes.
        [[nodiscard]] bool offered(const Element& e) const
        {
            return (skip_.empty() || !is_within(e.id, skip_))
                && !(excluded_ && excluded_->contains(e.id));
        }

        /// Offers one element by the shortest name that reaches it from here.
        void element_item(const Element& e, const std::vector<std::string_view>& prefixes,
            NameUse use = NameUse::Reference)
        {
            if (!offered(e)) {
                return;
            }
            std::string label = model_.name_in_scope(prefixes, e.id, use);
            if (!match(label, query_)) {
                return; // before the detail is built: most names do not match
            }
            std::string detail = e.kind + " — " + e.name;
            if (label != e.id) {
                detail += " (" + e.id + ")";
            }
            // The scope's own elements first, then the others; shorter names before longer ones.
            const bool inside = !scope_.empty() && e.id.size() > scope_.size()
                && e.id.starts_with(scope_) && e.id[scope_.size()] == '.';
            const int distance = (scope_.empty() || inside ? 0 : 1)
                + static_cast<int>(std::count(label.begin(), label.end(), '.'));
            add(std::move(label), ItemKind::Element, std::move(detail), kDocumentTier, { },
                distance);
        }

        /// The elements, each by the shortest name that reaches it from the scope; after `shop` and
        /// a dot, shop's children, and after a leading dot, the top-level elements.
        void elements(const std::vector<std::string_view>& prefixes, NameUse use)
        {
            if (const auto dot = query_.rfind('.'); dot != std::string_view::npos) {
                const std::string_view base = query_.substr(0, dot);
                if (base.empty()) {
                    for (const auto& e : model_.elements) {
                        if (e.parent || !offered(e)) {
                            continue;
                        }
                        add(anchored_at_root(e.id), ItemKind::Element, e.kind + " — " + e.name,
                            kDocumentTier, { }, 0);
                    }
                    return;
                }
                const auto parent = model_.resolve_in_scope(prefixes, base);
                if (!parent) {
                    return;
                }
                for (const auto& e : model_.elements) {
                    if (e.parent == *parent) {
                        add(std::string(base) + "." + e.id.substr(parent->size() + 1),
                            ItemKind::Element, e.kind + " — " + e.name, kDocumentTier, { }, 0);
                    }
                }
                return;
            }
            for (const auto& e : model_.elements) {
                element_item(e, prefixes, use);
            }
        }

        /// What a line's end or an `on` may name: an element, or a named line (an association class
        /// on its association, a note on a line).
        void ends(const Element* attached = nullptr)
        {
            // What a note is on is neither itself nor what it contains.
            skip_ = attached ? attached->id : std::string_view();
            elements(prefixes(), NameUse::Reference);
            skip_ = { };
            if (query_.find('.') != std::string_view::npos) {
                return;
            }
            for (const auto& r : model_.relationships) {
                if (dsl::is_identifier(r.id) && !model_.elements.contains(r.id)) {
                    add(r.id, ItemKind::Line, "line" + (r.label ? " — " + *r.label : std::string()),
                        kDocumentTier);
                }
            }
        }

        /// The elements `in` may name as an element's groups: not a port, nor, for an element, one
        /// that can't contain others (a line may be in one), and neither the element
        /// nor what contains it or what it contains. A group after the first is written so that it
        /// does not read as the next clause.
        void group_elements(const Element* element, const Node& in, NameUse use)
        {
            const auto p = prefixes();
            // The groups the clause names already: a second time warns.
            std::unordered_set<std::string> named;
            for (const Node* g : in.all(NodeType::QualifiedName)) {
                if (auto id = model_.resolve_in_scope(p, node_text(*g))) {
                    named.insert(std::move(*id));
                }
            }
            for (const auto& e : model_.elements) {
                if (kind_table().is_port(e.kind) || named.contains(e.id)
                    || (element && holds_nothing(e))) {
                    continue;
                }
                // Neither what contains it nor what it contains, itself included.
                if (element && (is_within(element->id, e.id) || is_within(e.id, element->id))) {
                    continue;
                }
                element_item(e, p, use);
            }
        }

        /// Whether `id` is inside `outer` (or is it).
        static bool is_within(std::string_view id, std::string_view outer)
        {
            return id == outer
                || (id.size() > outer.size() && id.starts_with(outer) && id[outer.size()] == '.');
        }

        /// Offers the compartments of the element's kind, such as `attribute`. Each starts a
        /// compartment's line among the clauses of the declaration.
        void compartment_words(const Element& owner)
        {
            // The document's libraries, or without them the built-in libraries it uses.
            std::optional<library::Resolution> builtin;
            if (!libs_) {
                builtin
                    = library::resolve_uses(model_.libraries.value_or(std::vector<LibraryUse> { }),
                        { library::builtin_source() });
            }
            const library::LibrarySet& set = libs_ ? libs_->set : builtin->set;
            const KindResolver resolve = [&set](const std::string& ref) { return set.kind(ref); };
            if (auto names = library::kind_compartments(model_.kinds, owner.kind, resolve)) {
                for (const auto& name : *names) {
                    add(name, ItemKind::Keyword, "a line of its " + name + " compartment",
                        kLanguageTier);
                }
            }
        }

        // ── Kinds, shapes, themes, notations ──

        /// Library-qualified names are matched on what is typed with a dotted alias read as the
        /// colon
        /// (`uml.cl` is the old spelling of `uml:cl`), so the item replaces the old spelling.
        void read_old_spelling()
        {
            if (!libs_) {
                return;
            }
            const auto dot = query_.find('.');
            if (dot == std::string_view::npos || query_.find(':') != std::string_view::npos) {
                return;
            }
            const auto aliases = libs_->set.aliases();
            if (std::find(aliases.begin(), aliases.end(), query_.substr(0, dot)) == aliases.end()) {
                return;
            }
            respelt_ = std::string(query_);
            respelt_[dot] = ':';
            query_ = respelt_;
        }

        /// The libraries' members for a slot, or their aliases when there are too many to list and
        /// nothing names one yet.
        template <class Each> void library_members(std::size_t count, Each&& each)
        {
            if (!libs_) {
                return;
            }
            if (count > kMaxMembers && query_.empty()) {
                for (const auto& a : libs_->set.aliases()) {
                    add(a + ":", ItemKind::Library, "", kLibraryTier);
                }
                return;
            }
            each();
        }

        /// The kinds a line may have: the built-in one for async, the document's and the
        /// libraries'.
        std::vector<std::string> relationship_kind_names() const
        {
            std::vector<std::string> out { std::string(kAsyncKind) };
            for (const auto& k : model_.kinds) {
                if (is_relationship_kind(model_.kinds, k.name)
                    || (libs_
                        && libs_->set.has_relationship_kind(
                            relationship_kind_root(model_.kinds, k.name)))) {
                    out.push_back(k.name);
                }
            }
            if (libs_) {
                for (const auto& [ref, label] : libs_->set.relationship_kinds()) {
                    out.push_back(ref);
                }
            }
            return out;
        }

        /// Whether elements can be of kind `k`: it is no relationship kind (of `lines`), or one
        /// built on a library's shape that is also its line (`bpmn:message`).
        bool declares_elements(const std::string& k, const std::vector<std::string>& lines) const
        {
            if (std::find(lines.begin(), lines.end(), k) == lines.end()) {
                return true;
            }
            const std::string root = relationship_kind_root(model_.kinds, k);
            return libs_ && (libs_->set.has_kind(root) || libs_->set.has(root));
        }

        /// What the lowering reads of a library's kind (its base, whether it can contain others):
        /// the host's libraries, then the built-in ones, read once.
        const KindBaseResolver& kind_bases() { return kind_table().library(); }

        /// The document's kinds on those kind_bases() knows, each worked out once.
        const KindTable& kind_table()
        {
            if (!kind_table_) {
                kind_table_.emplace(model_.kinds,
                    first_of(libs_ ? libs_->set.kind_bases() : KindBaseResolver { },
                        library::builtin_kind_bases(model_.libraries)));
            }
            return *kind_table_;
        }

        /// The kind `k` is built on: a document kind's base, or a library kind's. Like
        /// kind_lineage, but sharing what is found across elements.
        std::optional<std::string> base_of(
            const std::string& k, const KindBaseResolver& library_base) const
        {
            for (const auto& d : model_.kinds) {
                if (d.name == k) {
                    return d.base;
                }
            }
            return library_base(k);
        }

        /// Element kinds: the built-in ones, the document's, the libraries'; `scenario` where a
        /// declaration takes one.
        /// With `note_base`, `note` too, where a kind's base or a style rule may name it but no
        /// element's kind can.
        template <class Keep = bool (*)(const std::string&)>
        void kinds(
            bool scenario, bool respell = true, Keep keep = [](const std::string&) { return true; },
            bool note_base = false)
        {
            if (respell) {
                read_old_spelling();
            }
            for (const auto& k : builtin_kinds()) {
                if (keep(k)) {
                    add(k, ItemKind::Kind, "", kLanguageTier);
                }
            }
            if (note_base && keep(std::string(kNoteBase))) {
                add(std::string(kNoteBase), ItemKind::Kind, "the base of the kinds drawn as a note",
                    kLanguageTier);
            }
            for (const auto& k : model_.kinds) {
                if (keep(k.name)) {
                    add(k.name, ItemKind::Kind, "kind" + (k.base ? " = " + *k.base : std::string()),
                        kDocumentTier);
                }
            }
            if (scenario) {
                add("scenario", ItemKind::Keyword,
                    "the steps of an interaction, drawn as a sequence or on the boxes",
                    kLanguageTier);
            }
            if (!libs_) {
                return;
            }
            const auto& items = libs_->kind_items;
            library_members(items.size(), [&] {
                for (const auto& p : items) {
                    if (keep(p.ref) && match(p.ref, query_)) { // before the detail is built
                        add(p.ref, ItemKind::Kind,
                            p.label + " — " + p.library
                                + (p.description ? " — " + *p.description : ""),
                            kLibraryTier);
                    }
                }
            });
        }

        /// The relationship kinds: async, the document's and the used libraries'.
        void relationship_kinds()
        {
            read_old_spelling();
            add(std::string(kAsyncKind), ItemKind::RelationshipKind,
                "asynchronous flow, drawn dashed", kLanguageTier);
            for (const auto& k : model_.kinds) {
                if (is_relationship_kind(model_.kinds, k.name)
                    || (libs_
                        && libs_->set.has_relationship_kind(
                            relationship_kind_root(model_.kinds, k.name)))) {
                    add(k.name, ItemKind::RelationshipKind, "kind = " + k.base.value_or(""),
                        kDocumentTier);
                }
            }
            if (libs_) {
                for (const auto& [ref, label] : libs_->set.relationship_kinds()) {
                    add(ref, ItemKind::RelationshipKind, label, kLibraryTier);
                }
            }
        }

        /// Offers the shapes, the core's and the libraries'.
        void shape_names()
        {
            read_old_spelling();
            for (const auto& s : base_shapes()) {
                add(s, ItemKind::Shape, "", kLanguageTier);
            }
            if (!libs_) {
                return;
            }
            std::vector<const library::PaletteItem*> items;
            for (const auto& p : libs_->palette) {
                if (p.type == "shape" || p.type == "composite") {
                    items.push_back(&p);
                }
            }
            library_members(items.size(), [&] {
                for (const auto* p : items) {
                    if (match(p->ref, query_)) {
                        add(p->ref, ItemKind::Shape, p->label + " — " + p->library, kLibraryTier);
                    }
                }
            });
        }

        /// Offers the themes: the built-in ones, the document's and the libraries'.
        void themes()
        {
            read_old_spelling();
            for (const auto& name : theme_names()) {
                add(name, ItemKind::Theme, "built-in theme", kLanguageTier);
            }
            for (const auto& t : model_.themes) {
                add(t.name, ItemKind::Theme, "theme", kDocumentTier);
            }
            if (libs_) {
                for (const auto& ref : libs_->set.theme_refs()) {
                    add(ref, ItemKind::Theme, "library theme", kLibraryTier);
                }
            }
        }

        /// Offers the libraries' notations.
        void notations()
        {
            read_old_spelling();
            if (!libs_) {
                return;
            }
            for (const auto& n : libs_->set.notations()) {
                add(n.ref, ItemKind::Notation,
                    n.label + (n.description ? " — " + *n.description : ""), kLibraryTier);
            }
        }

        // ── Collecting and ranking ──

        /// Keeps an item if its label matches what is typed. `tier` and `distance` order the items
        /// that match equally well, the lower first.
        void add(std::string label, ItemKind kind, std::string detail, int tier,
            std::string insert = { }, int distance = 0, bool snippet = false)
        {
            auto how = match(label, query_);
            if (!how) {
                return;
            }
            Candidate c;
            c.item.kind = kind;
            c.item.detail = std::move(detail);
            c.item.insert = std::move(insert);
            // The old spelling typed (`uml.cl`): an editor that filters by itself matches it.
            if (!respelt_.empty()) {
                if (const auto colon = label.find(':'); colon != std::string::npos) {
                    c.item.filter = label;
                    c.item.filter[colon] = '.';
                }
            }
            c.item.snippet = snippet;
            c.item.label = std::move(label);
            c.tier = tier;
            c.distance = distance;
            c.how = std::move(*how);
            candidates_.push_back(std::move(c));
        }

        /// Ranks the items by how well they match, then by tier and distance, and keeps the best of
        /// each label.
        void finish(Result& result)
        {
            // Sort the order, not the candidates: they are heavy to move.
            std::vector<std::uint32_t> order(candidates_.size());
            for (std::uint32_t i = 0; i < order.size(); ++i) {
                order[i] = i;
            }
            std::stable_sort(order.begin(), order.end(), [this](std::uint32_t i, std::uint32_t j) {
                const Candidate& a = candidates_[i];
                const Candidate& b = candidates_[j];
                if (a.how.score != b.how.score) {
                    return a.how.score < b.how.score;
                }
                if (a.tier != b.tier) {
                    return a.tier < b.tier;
                }
                // Otherwise in the order they were found: the order the language, the document or
                // the library lists them in.
                return a.distance < b.distance;
            });
            // One item per label: the best-ranked (a document's kind of a built-in kind's name,
            // say). The set looks at the labels in the result, which does not grow past what was
            // reserved.
            std::unordered_set<std::string_view> seen;
            seen.reserve(candidates_.size());
            result.items.reserve(candidates_.size());
            for (const std::uint32_t i : order) {
                Candidate& c = candidates_[i];
                if (seen.contains(c.item.label)) {
                    continue;
                }
                c.item.matched = std::move(c.how.spans);
                result.items.push_back(std::move(c.item));
                seen.insert(result.items.back().label);
            }
        }

        std::string_view text_;
        std::size_t offset_;
        const dsl::ParseResult& parsed_;
        std::optional<std::string_view> parsed_text_;
        /// Where the tree stops being good for the text: the statements that end before it are left
        /// out.
        std::size_t limit_ = 0;
        /// The bytes the text shares with `parsed_text_` at its start and, after that, at its end.
        std::size_t same_ = 0, tail_ = 0;
        const Model& model_;
        const Libraries* libs_;

        std::size_t word_from_ = 0, word_to_ = 0;
        std::string_view query_;
        std::string respelt_;
        std::string_view prefix_;
        std::string reduced_;
        std::string blanked_;
        const Node* error_ = nullptr;
        std::vector<dsl::Lexeme> tokens_;
        dsl::Tree tree_;
        std::string scope_;
        /// An element left out of the names, with what it contains.
        std::string_view skip_;
        /// Elements not to offer, by id.
        const std::unordered_set<std::string>* excluded_ = nullptr;
        /// The aliases the document writes names under (writes_names_under), gathered when first
        /// asked.
        std::optional<std::unordered_set<std::string_view>> written_aliases_;
        std::optional<KindTable> kind_table_;
        std::vector<Candidate> candidates_;
    };

} // namespace

Libraries::Libraries(library::LibrarySet libraries, std::vector<Available> installable)
    : set(std::move(libraries))
    , available(std::move(installable))
    , palette(set.palette())
{
    for (auto& p : palette) {
        p.art.reset(); // the drawings, which completion does not show
    }
    kind_items = library::LibrarySet::kind_items(palette);
}

std::vector<Libraries::Available> builtin_available()
{
    std::vector<Libraries::Available> out;
    for (const library::BuiltinLibraryInfo& b : library::builtin_libraries()) {
        Libraries::Available a { std::string(b.name), std::string(b.version), std::nullopt };
        if (!b.description.empty()) {
            a.description = std::string(b.description);
        }
        out.push_back(std::move(a));
    }
    return out;
}

Expanded expand_snippet(std::string_view snippet)
{
    Expanded out;
    std::optional<dsl::Span> first;
    int first_index = 0;
    auto here = [&] { return static_cast<std::uint32_t>(out.text.size()); };
    auto field = [&](int index, std::uint32_t from) {
        // The lowest number is the first field; `$0`, where the cursor ends, only when there is
        // none.
        const int rank = index == 0 ? std::numeric_limits<int>::max() : index;
        if (!first || rank < first_index) {
            first = dsl::Span { from, here() };
            first_index = rank;
        }
    };
    auto number = [&](std::size_t& i) {
        int n = 0;
        while (i < snippet.size() && snippet[i] >= '0' && snippet[i] <= '9') {
            const int digit = snippet[i++] - '0';
            // A number past int's range ranks last, as one that large is.
            n = n > (std::numeric_limits<int>::max() - digit) / 10 ? std::numeric_limits<int>::max()
                                                                   : n * 10 + digit;
        }
        return n;
    };
    // The open `${n:` fields, innermost last.
    std::vector<std::pair<int, std::uint32_t>> open;
    for (std::size_t i = 0; i < snippet.size();) {
        const char c = snippet[i];
        if (c == '\\' && i + 1 < snippet.size()
            && (snippet[i + 1] == '$' || snippet[i + 1] == '}' || snippet[i + 1] == '\\')) {
            out.text += snippet[i + 1];
            i += 2;
        } else if (c == '$' && i + 1 < snippet.size() && snippet[i + 1] >= '0'
            && snippet[i + 1] <= '9') {
            ++i;
            field(number(i), here());
        } else if (c == '$' && i + 2 < snippet.size() && snippet[i + 1] == '{'
            && snippet[i + 2] >= '0' && snippet[i + 2] <= '9') {
            i += 2;
            const int n = number(i);
            if (i < snippet.size() && snippet[i] == ':') {
                ++i;
            } else if (i < snippet.size() && snippet[i] == '}') {
                ++i;
                field(n, here());
                continue;
            } else if (const std::size_t end = snippet.find("|}", i);
                i < snippet.size() && snippet[i] == '|' && end != std::string_view::npos) {
                // A choice, `${1|one,two|}`: its first option.
                const std::string_view options = snippet.substr(i + 1, end - i - 1);
                const std::uint32_t from = here();
                out.text += options.substr(0, options.find(','));
                field(n, from);
                i = end + 2;
                continue;
            }
            open.emplace_back(n, here());
        } else if (c == '}' && !open.empty()) {
            field(open.back().first, open.back().second);
            open.pop_back();
            ++i;
        } else {
            out.text += c;
            ++i;
        }
    }
    out.first = first.value_or(dsl::Span { here(), here() });
    return out;
}

Result complete(std::string_view text, std::size_t offset, const dsl::ParseResult& parsed,
    const Libraries* libraries)
{
    return Engine(text, offset, parsed, std::nullopt, libraries).run();
}

std::optional<Result> complete_reading(std::string_view text, std::size_t offset,
    const dsl::ParseResult& parsed, std::string_view parsed_text, const Libraries* libraries)
{
    // What changed since the parse, on the text's side and the parse's: within one line, it is the
    // statement being written, which the engine parses itself. A line break in it may be a new
    // statement, a declaration the completion should know by its name.
    const Common shared = common_ends(text, parsed_text);
    if (!within_a_line(text, parsed_text, shared)) {
        return std::nullopt;
    }
    return Engine(text, offset, parsed, Engine::Older { parsed_text, shared }, libraries).run();
}

Result complete(std::string_view text, std::size_t offset, const dsl::ParseResult& parsed,
    std::string_view parsed_text, const Libraries* libraries)
{
    if (auto result = complete_reading(text, offset, parsed, parsed_text, libraries)) {
        return std::move(*result);
    }
    return complete(text, offset, libraries);
}

Result complete(std::string_view text, std::size_t offset, const Libraries* libraries)
{
    const dsl::ParseResult parsed = dsl::parse(text);
    return complete(text, offset, parsed, libraries);
}

} // namespace dd::complete

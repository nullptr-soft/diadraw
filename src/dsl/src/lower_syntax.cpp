// The lowering of a text (lowering.hpp), phase by phase. Syntax errors: what the parser could not
// read, said in the words of what the text meant to write.

#include "lowering.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/dsl/keywords.hpp"

namespace dd::dsl::lowering {

namespace {

    /// Where an element's look goes: `style id { key value }`.
    std::string element_look_message(std::string_view id, std::string_view entry)
    {
        return library::look_message(id, false, entry);
    }

} // namespace

const Lexeme* Lowering::token_at(std::uint32_t at)
{
    if (!tokens_) {
        tokens_ = lex_source(src_).tokens;
    }
    auto it = std::lower_bound(tokens_->begin(), tokens_->end(), at,
        [](const Lexeme& t, std::uint32_t a) { return t.to <= a; });
    return it == tokens_->end() ? nullptr : &*it;
}

std::string Lowering::describe(const Lexeme* t) const
{
    if (!t) {
        return "the end of the file";
    }
    std::string_view written = token_text(t);
    if (t->kind == Lexeme::Kind::String) {
        std::string inner = unquote(written);
        if (auto nl = inner.find('\n'); nl != std::string::npos) {
            inner = inner.substr(0, nl) + "…";
        }
        // Cut at a code point: 30 UTF-16 units, not 30 bytes.
        if (utf16_length(inner) > 30) {
            inner = inner.substr(0, byte_offset(inner, 30)) + "…";
        }
        return "text \"" + inner + "\"";
    }
    if (t->kind == Lexeme::Kind::Invalid && written.starts_with('"')) {
        return "an unclosed string";
    }
    return "\"" + std::string(written) + "\"";
}

std::string Lowering::block_name(const Node* top) const
{
    if (!top) {
        return "a block";
    }
    auto named = [&](std::string_view what) {
        const Node* n = top->child(NodeType::Name);
        return std::string(what) + (n ? " \"" + std::string(text(*n)) + "\"" : "");
    };
    switch (top->type) {
    case NodeType::ModelBlock:
        return "the model block";
    case NodeType::ViewBlock:
        return named("view");
    case NodeType::ThemeDef:
        return named("theme");
    case NodeType::KindDef:
        return named("kind");
    case NodeType::StyleBlock:
        return "the style block";
    default:
        return "a block";
    }
}

/// Whether the node is a block in braces.
bool Lowering::is_body(NodeType t)
{
    return t == NodeType::ModelBody || t == NodeType::ViewBody || t == NodeType::SeqBody
        || t == NodeType::StyleBody || t == NodeType::ThemeBody || t == NodeType::KindBody;
}

std::string Lowering::split_name_hint(std::uint32_t dot)
{
    std::size_t end = dot;
    while (end > 0 && (src_[end - 1] == ' ' || src_[end - 1] == '\t')) {
        --end;
    }
    std::size_t start = end;
    while (start > 0 && (is_ascii_word(src_[start - 1]) || src_[start - 1] == '.')) {
        --start;
    }
    std::size_t after_end = dot + 1;
    while (after_end < src_.size() && (is_ascii_word(src_[after_end]) || src_[after_end] == '.')) {
        ++after_end;
    }
    if (end == dot || start == end || after_end == dot + 1) {
        return { };
    }
    const std::string_view before = src_.substr(start, end - start);
    const std::string_view after = src_.substr(dot + 1, after_end - dot - 1);
    const std::string_view last = before.substr(before.rfind('.') + 1);
    const std::string_view first = after.substr(0, after.find('.'));
    if (!declared_names().nested.contains(std::string(last) + "." + std::string(first))) {
        return { };
    }
    return "a space before a . starts a name from the top level: write " + std::string(before) + "."
        + std::string(after) + " for one name";
}

std::string Lowering::habit_hint(const Node& parent, const Lexeme* found)
{
    std::string_view t = token_text(found);
    bool in_style = parent.type == NodeType::StyleBody || parent.type == NodeType::ThemeBody
        || parent.type == NodeType::KindBody || parent.type == NodeType::StyleDecl;
    if (t == ":") {
        // A word, a colon and a word, spaced (`uml : class`): a library's name written apart.
        const Lexeme* begin = tokens_ ? tokens_->data() : nullptr;
        const Lexeme* end = begin ? begin + tokens_->size() : nullptr;
        if (found && begin && found != begin && found + 1 != end
            && (found - 1)->kind == Lexeme::Kind::Identifier
            && (found + 1)->kind == Lexeme::Kind::Identifier && used_alias(token_text(found - 1))) {
            return "a library's name is written alias:name, with no space: "
                + std::string(token_text(found - 1)) + ':' + std::string(token_text(found + 1));
        }
        return in_style ? "write key value without a colon, as fill \"#ffffff\""
                        : "a label needs no colon: a -> b \"label\"";
    }
    if (t == "," && in_style) {
        return "this key takes one value: a list goes in quotes, as dashPattern \"4 2\"";
    }
    if (t == ".") {
        if (parent.type == NodeType::StyleBlock || parent.type == NodeType::StyleSelector) {
            return "a style block names an element by its whole id, with no . before it";
        }
        if (in_style) {
            return "a number starts with a digit, as 0.5, and a shape takes no . before it";
        }
        const bool names_no_element = parent.type == NodeType::ThemeDecl
            || parent.type == NodeType::NotationDecl || parent.type == NodeType::ThemeBase
            || parent.type == NodeType::Shape || parent.type == NodeType::Arrow;
        if (names_no_element) {
            return "a . before a name only names an element; a theme, a notation, a shape or a "
                   "line's kind takes none";
        }
        if (std::string hint = split_name_hint(found->from); !hint.empty()) {
            return hint; // `web -> g .db`, mid-line
        }
        // `.db` touching its name, mid-line, where a statement would start: it starts its line.
        const auto next = static_cast<std::size_t>(found->to);
        if ((parent.type == NodeType::ModelBody || parent.type == NodeType::SeqBody)
            && next < src_.size() && is_ascii_word(src_[next])) {
            return "a statement that starts with . starts its own line";
        }
        return "a . before a name reads an element's whole id from the top level and touches the "
               "name, as in .db";
    }
    if (parent.type == NodeType::Relationship) {
        const Node* first = parent.child(NodeType::QualifiedName);
        if (first && root_anchor(*first) && t == "=") {
            return "an element is declared by its name alone, as db = database; a . before a name "
                   "only refers to one";
        }
    }
    if (t.starts_with('#')) {
        return in_style ? "quote a colour, as fill \"#438dd5\"" : "comments start with // or /*";
    }
    if (t == ";") {
        return "statements need no ;";
    }
    if (t == ",") {
        return parent.type == NodeType::ViewBody || parent.type == NodeType::Include
                || parent.type == NodeType::Exclude
            ? "names in a list are separated by spaces: include a b"
            : "";
    }
    if (t == "<" || t == "-") {
        return "write a <- b as b -> a";
    }
    return "";
}

std::string Lowering::expected(const Node& parent, std::size_t index, const Lexeme* found) const
{
    const Node* prev = index > 0 ? &parent.children[index - 1] : nullptr;
    auto prev_is = [&](std::string_view word) { return prev && text(*prev) == word; };
    switch (parent.type) {
    case NodeType::ElementDecl:
        return prev_is("=") ? "an element kind after =, such as container"
                            : "= and an element kind";
    case NodeType::Relationship:
        if (!parent.child(NodeType::Arrow)) {
            return "->, ->>, <-> or -[kind]-> after \"" + std::string(prev ? text(*prev) : "")
                + "\"";
        }
        return "the element at its other end";
    case NodeType::Message:
        return parent.child(NodeType::MessageArrow) ? "the participant it goes to"
                                                    : "->, ->> or --> after the participant";
    case NodeType::QualifiedName:
        return "a name after \".\"";
    case NodeType::Coord:
        if (prev && prev->type == NodeType::Number) {
            return "\",\" and a second number (x, y)";
        }
        return "a number";
    case NodeType::Pin:
        // `pin a b c first`: only `first` and `last` take several elements.
        if (parent.all(NodeType::QualifiedName).size() > 1 && prev
            && prev->type == NodeType::QualifiedName && !parent.child(NodeType::Placement)) {
            return "first or last after the elements";
        }
        return "below, above, left of, right of, at, first or last after the element";
    case NodeType::Include:
    case NodeType::Exclude:
        if (found && (found->kind == Lexeme::Kind::Identifier || token_text(found) == "*")
            && line_of(found->from) != line_of(parent.from)) {
            return "*, an element, a kind or tag \"…\" on the line of "
                + std::string(text(*parent.first_child()))
                + " (a list of names ends with its line)";
        }
        return "*, an element, a kind or tag \"…\"";
    case NodeType::LayoutStmt:
        return prev_is("of")
            ? "the container whose children it lays out, as `layout of api direction right`"
            : "a layout: layered, tree, grid, radial, force, fixed or sequence, `direction` or "
              "`spacing`, or `of` and a container";
    case NodeType::UseDecl:
        return prev_is("as") ? "a name after as" : "a library in quotes, such as \"aws\"";
    case NodeType::ImportDecl:
        return prev_is("as") ? "a name after as"
                             : "a library or a file in quotes, such as \"aws\" or \"people.draw\"";
    case NodeType::ThemeDecl:
    case NodeType::ThemeBase:
        return "a theme name";
    case NodeType::NotationDecl:
        return "a library's notation, such as er:chen";
    case NodeType::ThemeDef:
        return "the theme's name";
    case NodeType::KindDef:
        return "the kind's name";
    case NodeType::KindBase:
        return "the kind it is a kind of after =, such as process";
    case NodeType::ViewBlock:
        return prev_is("of") ? "the element the view is of" : "the view's name";
    case NodeType::StyleBlock:
    case NodeType::StyleSelector:
        return "what the block styles: *, a kind, relationship or tag \"…\"";
    case NodeType::StyleDecl:
        if (prev && prev->type == NodeType::Number) {
            return "\",\" between two numbers, as " + std::string(text(*parent.first_child())) + " "
                + std::string(text(*prev)) + ", " + std::string(token_text(found));
        }
        if (prev_is(",")) {
            return "a number";
        }
        return "a value after the key, as fill \"#ffffff\"";
    case NodeType::Classifier:
    case NodeType::Tag:
    case NodeType::Description:
    case NodeType::StyleProp:
        return "text in quotes after " + std::string(text(*parent.first_child()));
    case NodeType::Prop:
        return "a key and a value in quotes, as prop \"owner\" \"Ann\"";
    case NodeType::Shape:
        return "a shape after shape, such as cylinder";
    case NodeType::Group:
        return "a label in quotes after group";
    case NodeType::Port:
        return "the port's name";
    case NodeType::Route:
        return "the line to route: a -> b or a relationship's name";
    case NodeType::Connector:
        return parent.child(NodeType::String)
            ? "the line drawn as connectors: a -> b or a relationship's name"
            : "the connectors' label in quotes, then their line: connector \"A\" a -> b";
    case NodeType::Align:
    case NodeType::Order:
        if (found && found->kind == Lexeme::Kind::Identifier
            && line_of(found->from) != line_of(parent.from)) {
            return "two elements or more on the line of " + std::string(text(*parent.first_child()))
                + " (a list of names ends with its line)";
        }
        return "two elements or more";
    case NodeType::Around:
        if (found && found->kind == Lexeme::Kind::Identifier
            && line_of(found->from) != line_of(parent.from)) {
            return "the elements on the line of around (a list of names ends with its line)";
        }
        return "the elements the box goes around";
    case NodeType::Resize:
        return "an element, its width and its height, as size a 200, 80";
    case NodeType::Rotate:
        return "an angle in degrees, as rotate a 30";
    // The text comes first: note "…" over a, ref "…" over a b.
    case NodeType::SeqNote:
        // In the old order the position is there and the text is what is missing.
        return prev_is("note") || parent.child(NodeType::NoteOver)
                || parent.child(NodeType::NoteSide)
            ? "the note's text in quotes, as note \"…\" over a"
            : "over, left of or right of";
    case NodeType::Activate:
    case NodeType::Deactivate:
    case NodeType::Destroy:
        return "a participant";
    case NodeType::TimeConstraint:
        return prev_is("at") ? "a message's name" : "";
    case NodeType::DurationConstraint:
        return prev_is("from") || prev_is("to") ? "a message's name" : "";
    case NodeType::GeneralOrder:
        return prev_is("before") ? "a message's name" : "";
    case NodeType::Ref:
        return prev_is("ref")
                || (parent.child(NodeType::QualifiedName) && !parent.child(NodeType::Label))
            ? "the label in quotes, as ref \"…\" over a b"
            : "over and the participants";
    case NodeType::ViewNote:
    case NodeType::ViewText:
        return "the text in quotes";
    case NodeType::ViewBox:
        return "around and the elements, or at x, y size w, h";
    case NodeType::ViewLegend:
        return "an element, as legend below a";
    case NodeType::ViewArrow:
        return parent.child(NodeType::Arrow)        ? "the name it points to, as memo -> db"
            : parent.child(NodeType::QualifiedName) ? "-> and the other end, as memo -> db"
                                                    : "its two ends, as memo -> db";
    case NodeType::Placement:
        return "of and an element, as left of a";
    case NodeType::Size:
        return "a width and a height, as size 200, 80";
    default:
        return "";
    }
}

std::string Lowering::missing_message(const Node& parent, std::size_t index, const Node* outer,
    const Node* top, const Lexeme* found, const std::optional<std::string>& look_owner,
    const Node* preceding)
{
    std::string_view word = token_text(found);
    if (is_body(parent.type)) {
        bool opened = !parent.children.empty() && parent.children.front().type == NodeType::Punct
            && text(parent.children.front()) == "{";
        if (!opened) {
            if (outer && outer->type == NodeType::Frame) {
                return "Expected { after the frame, found " + describe(found)
                    + "; frames use braces: alt \"ok\" { … } else \"failed\" { … }";
            }
            if (found && found->kind == Lexeme::Kind::String && top
                && top->type == NodeType::ViewBlock) {
                return "A view has no title; write it in the view as text " + std::string(word)
                    + " (expected {)";
            }
            // The head of `model` itself, not a block inside the model, and a word or a string on
            // its line: what starts the next line, or a `}`, is a missing { instead.
            if (found && outer && outer->type == NodeType::ModelBlock
                && line_of(found->from) == line_of(outer->from)
                && (found->kind == Lexeme::Kind::String
                    || found->kind == Lexeme::Kind::Identifier)) {
                if (found->kind == Lexeme::Kind::String && outer->child(NodeType::Label)
                    && !outer->child(NodeType::Description)) {
                    return "The model has one title; say what it is about with description "
                        + std::string(word);
                }
                if (found->kind == Lexeme::Kind::String && !outer->child(NodeType::Label)) {
                    return "The model's title comes first, as model " + std::string(word)
                        + " description \"…\"";
                }
                if (found->kind == Lexeme::Kind::String) {
                    return "The model has one title and one description; add this text to the "
                           "description";
                }
                return "Before its {, the model takes a title and a description only, as model "
                       "\"Shop\" description \"…\"; found "
                    + describe(found);
            }
            // `model "Shop"` above a `description "…" {` that is not indented: a statement of its
            // own, which was meant as a clause of the head.
            if (found && outer && outer->type == NodeType::ModelBlock && word == "description"
                && line_of(found->from) > line_of(outer->from)
                && starts_its_line(src_, result_.tree.comments, found->from)) {
                return "Expected { to open the block, found " + describe(found)
                    + "; a clause goes on a line indented under its statement"
                    + tab_note(found->from, outer->from);
            }
            return "Expected { to open the block, found " + describe(found);
        }
        std::string out = block_name(top) + " is not closed: add } "
            + (found ? "before " + describe(found) : "at the end");
        out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
        return out;
    }
    if (parent.type == NodeType::Relationship && !parent.child(NodeType::Arrow)) {
        const Node* first = parent.child(NodeType::QualifiedName);
        std::string w = first ? std::string(text(*first)) : "";
        std::optional<std::string> clause
            = clause_meant(w, found && found->kind == Lexeme::Kind::String);
        if (clause) {
            return "Unknown clause \"" + w + "\"; did you mean " + *clause + "?";
        }
        if (is_builtin_kind(w) && found && found->kind == Lexeme::Kind::Identifier) {
            return "A declaration starts with its name: " + std::string(word) + " = " + w
                + " \"…\"";
        }
        // `d person`, `d flowy:task`: a name and a kind, the `=` between them missing.
        if (first && found && found->kind == Lexeme::Kind::Identifier
            && line_of(found->from) == line_of(first->from)) {
            if (auto kind = kind_at(found)) {
                return "A declaration starts with its name: " + w + " = " + *kind + " \"…\"";
            }
        }
        // `a = process { fill "#f00" }`, a decoration's block written on an element: a body holds
        // children, and the element's look goes in a style rule (principle 1). Only a key with its
        // value on the same line, so that a half-typed declaration is not read as a look.
        if (look_owner && first && found && found->kind != Lexeme::Kind::Punct
            && found->kind != Lexeme::Kind::Invalid
            && line_of(found->from) == line_of(first->from)) {
            const auto& keys = element_style_keys();
            if (std::find(keys.begin(), keys.end(), w) != keys.end()) {
                // The value is the tokens to the end of the line or to any punctuation (`}`, an
                // arrow, `,` …) or a stray character; the lexer keeps comments out and a `}` inside
                // a string in it.
                std::string entry = w;
                const auto line = line_of(first->from);
                for (const Lexeme* t = found;
                    t != tokens_->data() + tokens_->size() && line_of(t->from) == line
                    && t->kind != Lexeme::Kind::Punct && t->kind != Lexeme::Kind::Invalid;
                    ++t) {
                    entry += " " + std::string(token_text(t));
                }
                if (look_owner->empty()) {
                    return "A look goes in a style rule, not in the model: write style * { " + entry
                        + " }, or a rule that names a kind or an element";
                }
                return element_look_message(*look_owner, entry);
            }
        }
        if (word == "-" && found && first && found->from == first->to) {
            return "A name cannot hold -: write " + w + "_"
                + std::string(token_text(token_at(found->to))) + " instead";
        }
    }
    std::string what = expected(parent, index, found);
    if (parent.type == NodeType::Coord && outer
        && (outer->type == NodeType::Size || outer->type == NodeType::Resize)) {
        const Node* element = outer->child(NodeType::QualifiedName);
        what = std::string(
                   parent.child(NodeType::Number) ? "\",\" and a height" : "a width and a height")
            + ", as size " + (element ? std::string(text(*element)) + ' ' : std::string())
            + "200, 80";
    }
    // A name a step ends in is on its line: what the next line starts with is beside the point.
    const bool ends_in_name = parent.type == NodeType::Activate
        || parent.type == NodeType::Deactivate || parent.type == NodeType::Destroy
        || parent.type == NodeType::TimeConstraint || parent.type == NodeType::DurationConstraint
        || parent.type == NodeType::GeneralOrder;
    if (ends_in_name && !what.empty() && found && line_of(found->from) != line_of(parent.from)) {
        return "Expected " + what + " on the same line";
    }
    std::string out = what.empty() ? "Syntax error: incomplete statement"
                                   : "Expected " + what + ", found " + describe(found);
    std::string hint = habit_hint(parent, found);
    // `source multiplicity "1"` under a line, not indented: a statement of its own, which was
    // meant as a clause of the statement above.
    if (hint.empty() && parent.type == NodeType::Relationship && !parent.child(NodeType::Arrow)
        && preceding && found && found->kind != Lexeme::Kind::Punct
        && line_of(found->from) == line_of(parent.from)) {
        hint = starts_its_line(src_, result_.tree.comments, preceding->from)
            ? "a clause goes on a line indented under its statement"
                + tab_note(parent.from, preceding->from)
            : "a statement after a { on its line ends with that line: start it on a line of its "
              "own to give "
              "it clauses";
    }
    return hint.empty() ? out : out + "; " + hint;
}

std::optional<std::string> Lowering::kind_at(const Lexeme* t)
{
    const Lexeme* end = tokens_->data() + tokens_->size();
    const std::string_view word = token_text(t);
    if (end - t > 2 && t[1].from == t->to && token_text(t + 1) == ":" && t[2].from == t[1].to
        && t[2].kind == Lexeme::Kind::Identifier) {
        const bool alias = result_.model.libraries
            && std::ranges::any_of(
                *result_.model.libraries, [&](const LibraryUse& use) { return use.alias == word; });
        if (alias) {
            return std::string(word) + ":" + std::string(token_text(t + 2));
        }
        return std::nullopt;
    }
    if (is_builtin_kind(word) || declared_names().kinds.contains(word)) {
        return std::string(word);
    }
    return std::nullopt;
}

/// The names declared anywhere in the text, collected once from the tree, for hints in messages.
const Lowering::DeclaredNames& Lowering::declared_names()
{
    if (!declared_names_) {
        auto& names = declared_names_.emplace();
        // `owner`: the name of the element whose body `n` is in, empty at the top level.
        auto visit = [&](auto& self, const Node& n, std::string_view owner) -> void {
            if (n.type == NodeType::ElementDecl || n.type == NodeType::KindDef) {
                if (const Node* name = n.child(NodeType::Name)) {
                    const std::string_view local = text(*name);
                    if (n.type == NodeType::KindDef) {
                        names.kinds.insert(local);
                    } else {
                        names.elements.insert(local);
                        if (!owner.empty()) {
                            names.nested.insert(std::string(owner) + "." + std::string(local));
                        }
                        owner = local;
                    }
                }
            }
            for (const Node& c : n.children) {
                self(self, c, owner);
            }
        };
        visit(visit, result_.tree.root, { });
    }
    return *declared_names_;
}

const Node* Lowering::stray_statement_in(const Node& list)
{
    bool later = false;
    for (const auto& c : list.children) {
        if (c.type == NodeType::Keyword) {
            continue;
        }
        if (later && c.type == NodeType::QualifiedName && is_one_of(kViewKeywords, text(c))
            && !declared_names().elements.contains(text(c))
            && !declared_names().kinds.contains(text(c)) && !is_builtin_kind(text(c))) {
            return &c;
        }
        later = true;
    }
    return nullptr;
}

std::optional<std::string> Lowering::list_before(const Node* before, const Lexeme* found)
{
    if (!found) {
        return std::nullopt;
    }
    const std::string_view word = token_text(found);
    const bool star = word == "*" || word == "**";
    if (found->kind != Lexeme::Kind::Identifier && !star) {
        return std::nullopt;
    }
    if (!before || before->children.empty()) {
        return std::nullopt;
    }
    const bool selection = before->type == NodeType::Include || before->type == NodeType::Exclude;
    if (before->type == NodeType::ViewBox && before->child(NodeType::Around)) {
        if (!declared_names().elements.contains(word)) {
            return std::nullopt;
        }
        return std::string("around");
    }
    if (!selection && before->type != NodeType::Align && before->type != NodeType::Order) {
        return std::nullopt;
    }
    const DeclaredNames& names = declared_names();
    const bool takes = names.elements.contains(word)
        || (selection
            && (star || word == kTagKeyword || is_builtin_kind(word)
                || names.kinds.contains(word)));
    if (!takes) {
        return std::nullopt;
    }
    return std::string(text(before->children.front()));
}

std::string Lowering::line_rule_hint(const Node* before, const Lexeme* found) const
{
    if (!found || !before) {
        return "";
    }
    const bool starts_line = starts_its_line(src_, result_.tree.comments, found->from);
    if (!starts_line && line_of(found->from) == line_of(before->to)) {
        return "a line holds one statement: start the next one on a line of its own";
    }
    if (starts_line && line_of(before->to) < line_of(found->from)
        && continues_statement(src_, result_.tree.comments, before->from, found->from)) {
        return "a line indented under a statement goes on with it: write this line at the "
               "statement's indentation "
               "to start a statement of its own"
            + tab_note(found->from, before->from);
    }
    return "";
}

std::string Lowering::misplaced_part(const Node* before, const Lexeme* found) const
{
    // On the decoration's line, or on one indented under it.
    if (!before || line_rule_hint(before, found).empty()
        || (before->type != NodeType::ViewNote && before->type != NodeType::ViewText
            && before->type != NodeType::ViewBox && before->type != NodeType::ViewLegend)) {
        return "";
    }
    const bool sized = before->child(NodeType::Size) != nullptr;
    const bool looks = before->child(NodeType::StyleBody) != nullptr;
    const std::string kind(text(*before->first_child()));
    const std::string head = kind + (before->type == NodeType::ViewLegend ? " " : " \"…\" ");
    const std::string_view word = token_text(found);
    if (word == "size") {
        // `size a 200, 80` on a line of its own is an element's, indented by mistake.
        const Lexeme* next = found + 1;
        if (starts_its_line(src_, result_.tree.comments, found->from)
            && next != tokens_->data() + tokens_->size()
            && line_of(next->from) == line_of(found->from)
            && (next->kind == Lexeme::Kind::Identifier || token_text(next) == ".")) {
            return "";
        }
        if (before->child(NodeType::Around)) {
            return "a box around elements is as large as they need: delete its size";
        }
        return sized ? "a " + kind + " has one size"
            : looks
            ? "a size goes before the look, as in " + head + "size 200, 80 { fill \"#ffffff\" }"
            : "";
    }
    std::string place(word);
    if (word == "left" || word == "right") {
        place += " of a";
    } else if (word == "below" || word == "above") {
        place += " a";
    } else if (word == "at") {
        place += " 40, 60";
    } else {
        return "";
    }
    if (before->child(NodeType::Placement) || before->child(NodeType::Coord)
        || before->child(NodeType::Around)) {
        return "a " + kind + " goes in one place";
    }
    return sized ? "a place goes before the size, as in " + head + place + " size 200, 80"
        : looks  ? "a place goes before the look, as in " + head + place + " { fill \"#ffffff\" }"
                 : "";
}

std::string Lowering::unexpected_message(
    const Node& parent, const Lexeme* found, const Node* before)
{
    std::string out = "Unexpected " + describe(found);
    std::string_view word = token_text(found);
    std::string hint = habit_hint(parent, found);
    std::string rule;
    // `.db -> a` that starts a statement where the line rules say none goes (indented under one,
    // or second on a line): the rule it breaks, as for a statement that starts with a name. A
    // name split by a space (`g .db`) keeps its own hint.
    const bool statements = parent.type == NodeType::ModelBody || parent.type == NodeType::SeqBody
        || parent.type == NodeType::ViewBody || parent.type == NodeType::Document;
    if (word == "." && statements && split_name_hint(found->from).empty()) {
        if (std::string broken = line_rule_hint(before, found); !broken.empty()) {
            hint = std::move(broken);
        }
    }
    if (hint.empty()) {
        switch (parent.type) {
        case NodeType::Document:
            rule = line_rule_hint(before, found);
            hint = word == "notation" ? "notation goes in a view: view … { notation alias:name }"
                : !rule.empty()       ? rule
                : found && found->kind == Lexeme::Kind::Identifier
                ? "elements and relationships go inside model { … }"
                : "expected import, theme, kind, style, model or view";
            break;
        case NodeType::ModelBody:
            if (word == "->" || word == "-->" || word == "->>" || word == "<->" || word == "-["
                || word == "<-[") {
                hint = "one relationship per statement: write each -> on its own line";
            } else if (found && found->kind == Lexeme::Kind::String) {
                hint = "an element has one label; add more text with description \"…\" or "
                       "classifier \"…\"";
            } else if (hint = line_rule_hint(before, found); hint.empty()) {
                hint = "expected an element (name = kind \"Label\") or a relationship (a -> b)";
            }
            break;
        case NodeType::ViewBody:
            if (word == "title") {
                hint = "a view has no title; write one as text \"…\"";
            } else if (word == "sequence") {
                hint = "steps live in a scenario in the model (name = scenario { … }), drawn by "
                       "view … of name";
            } else if (std::string order = misplaced_part(before, found); !order.empty()) {
                hint = std::move(order);
            } else if (direction_named(word)) {
                // The `layout` just before keeps what it says: its container or algorithm and
                // its spacing.
                std::string layout = "layout";
                if (before && before->type == NodeType::LayoutStmt) {
                    if (const Node* of = before->child(NodeType::QualifiedName)) {
                        layout += " of " + std::string(text(*of));
                    } else if (const Node* a = before->child(NodeType::Algorithm)) {
                        // A sequence has no direction: the boxes are the layout that takes one.
                        // `direction` or `spacing` cut short is no algorithm (lower_views.cpp).
                        const std::string_view name = text(*a);
                        if (name == "sequence") {
                            layout += " layered";
                        } else if (name != "direction" && name != "spacing") {
                            layout += " " + std::string(name);
                        }
                    }
                    const Node* s = before->child(NodeType::SpacingOption);
                    if (s && !before->child(NodeType::QualifiedName)) {
                        if (const Node* n = s->child(NodeType::Number)) {
                            layout += " spacing " + std::string(text(*n));
                        }
                    }
                }
                hint = "a direction follows the word direction: " + layout + " direction "
                    + std::string(word);
            } else if (auto list = list_before(before, found)) {
                hint = "a list of names ends with its line: write them on the line of " + *list;
            } else if (hint = line_rule_hint(before, found); hint.empty()) {
                hint = "expected a view statement, such as include, layout, pin or route";
            }
            break;
        case NodeType::SeqBody:
            hint = word == "end" || word == "else"
                ? "frames use braces: alt \"ok\" { … } else \"failed\" { … }"
                : word == "autonumber" ? "autonumber goes in the scenario's view"
                                       : line_rule_hint(before, found);
            if (hint.empty()) {
                hint = "expected a message (a -> b \"label\") or a step such as note, activate or "
                       "alt";
            }
            break;
        case NodeType::StyleBody:
            hint = "expected key value, such as fill \"#ffffff\"";
            break;
        case NodeType::ThemeBody:
            // Entries share a line; a style rule is a statement, which a line holds alone.
            if (word == "style" && before
                && !starts_its_line(src_, result_.tree.comments, found->from)) {
                hint = "a style rule goes on a line of its own";
            } else if (hint = line_rule_hint(before, found); hint.empty()) {
                hint = "expected key value, or a style rule such as style * { fill \"#ffffff\" }";
            }
            break;
        case NodeType::KindBody:
            hint = "expected shape and a shape name, compartment and its name, or key value";
            break;
        default:
            break;
        }
    }
    return hint.empty() ? out : out + "; " + hint;
}

void Lowering::syntax_errors()
{
    const auto& open = result_.tree.unclosed_block_string;
    // An unclosed block string runs to the end of the text, so its error marks only its opening.
    if (open) {
        report(Severity::Error, { *open, static_cast<std::uint32_t>(*open + kBlockQuote.size()) },
            "Unclosed block string: end it with \"\"\"");
    }
    std::optional<std::size_t> last_line;
    // The names of the element declarations around a node, as the lowering builds ids (a group
    // adds no level), and what owns each block around it: an element, a group or a scenario.
    std::vector<std::string> scope;
    std::vector<NodeType> owners;
    // Reports the error node at child `i` of `parent`. `before` is the statement before it, and
    // `preceding` the one before `parent` in its block, for the line rules' hints. A function of
    // its own, called through a pointer: `visit` calls itself once per nested block, so it keeps
    // only what it needs across that call.
    const std::function<void(
        const Node&, std::size_t, const Node*, const Node*, const Node*, const Node*)>
        error = [&](const Node& parent, std::size_t i, const Node* outer, const Node* top,
                    const Node* before, const Node* preceding) {
            const Node& node = parent.children[i];
            std::string_view t = trim(text(node));
            std::uint32_t to = node.to > node.from
                ? node.to
                : std::min<std::uint32_t>(node.from + 1, static_cast<std::uint32_t>(src_.size()));
            // An error that runs into the unclosed string stops where it opens; the string has its
            // own. The rest of a statement's line that runs into it (a clause whose text it is)
            // needs none.
            if (open && node.from < *open && to > *open) {
                if (!t.empty() && line_of(node.from) == line_of(*open)) {
                    return;
                }
                to = *open;
            }
            // The error nodes at its opening (the value missing just before it, and the string
            // itself) need no error of their own.
            auto first = static_cast<std::uint32_t>(t.empty() ? node.from : t.data() - src_.data());
            // Nor does what lies after it: the string runs to the end, so a `}` missing there is in
            // it.
            if (open && first >= *open) {
                return;
            }
            const Lexeme* found = token_at(first);
            if (open && found && found->from == *open) {
                return;
            }
            // The rest of a list's line that holds a second statement: the list's error says so.
            if (!t.empty() && before
                && (before->type == NodeType::Include || before->type == NodeType::Exclude)
                && line_of(before->to) == line_of(first) && stray_statement_in(*before)) {
                return;
            }
            // One message for each mistake: the rest of its line follows from it.
            std::size_t line = line_of(first);
            if (last_line && *last_line == line) {
                return;
            }
            last_line = line;
            // The parser reads any other body's `{`, so an error in its place is a block nested too
            // deep (kMaxNesting).
            if (i == 0 && is_body(parent.type) && t.starts_with('{')) {
                report(Severity::Error, { first, first + 1 },
                    "Blocks can be nested at most " + std::to_string(kMaxNesting)
                        + " levels deep; what is in these braces is left out: write it in a "
                          "block nested less deeply");
                return;
            }
            report(Severity::Error, { node.from, to },
                t.empty() ? missing_message(parent, i, outer, top, found,
                                look_owner(scope, owners, parent, outer), preceding)
                          : unexpected_message(parent, found, before));
        };
    auto visit = [&](const auto& self, const Node& parent, const Node* outer, const Node* top,
                     const Node* preceding) -> void {
        const Node* before = nullptr; // the statement before, for the line rules' hints
        for (std::size_t i = 0; i < parent.children.size(); ++i) {
            const Node& node = parent.children[i];
            const Node* top_here = parent.type == NodeType::Document ? &node : top;
            if (node.type != NodeType::Error) {
                const Node* preceding_node = before;
                if (node.type != NodeType::Punct) {
                    before = &node;
                }
                const Node* name
                    = node.type == NodeType::ElementDecl ? node.child(NodeType::Name) : nullptr;
                const bool other = node.type == NodeType::Group || node.type == NodeType::Scenario;
                if (name) {
                    scope.emplace_back(text(*name));
                }
                if (name || other) {
                    owners.push_back(node.type);
                }
                self(self, node, &parent, top_here, preceding_node);
                if (name || other) {
                    owners.pop_back();
                }
                if (name) {
                    scope.pop_back();
                }
                continue;
            }
            error(parent, i, outer, top, before, preceding);
        }
    };
    visit(visit, result_.tree.root, nullptr, nullptr, nullptr);
}

} // namespace dd::dsl::lowering

// The source patcher's plans for `import` lines: the libraries a text uses, the names it gives
// them, and the files it imports.

#include "patching.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/dsl/print.hpp"
#include "diadraw/library/library.hpp"

namespace dd::dsl::patching {

namespace {

    /// The text of a node.
    std::string_view text_of(std::string_view src, const Node& node)
    {
        return src.substr(node.from, node.to - node.from);
    }

    /// A library's name in the text, such as `uml:class`.
    struct LibraryName {
        std::string_view alias; ///< `uml`
        std::string_view item; ///< `class`
        Span alias_at;
        Span at;
        /// Whether `at` is a string whose characters do not each stand for themselves (an escape,
        /// a block string), so that a new alias takes a new string. `alias_at` is all of it then.
        bool in_string = false;
    };

    /// Calls `f` with each LibraryName in the tree. Its texts are only there during the call.
    template <class F> void each_library_alias(std::string_view src, const Node& node, const F& f)
    {
        if (node.type == NodeType::ElementKind || node.type == NodeType::QualifiedName) {
            const auto& parts = node.children;
            if (parts.size() == 3 && parts[1].type == NodeType::Punct
                && text_of(src, parts[1]) == ":") {
                f(LibraryName { text_of(src, parts[0]), text_of(src, parts[2]),
                    { parts[0].from, parts[0].to }, { node.from, node.to } });
            }
            return;
        }
        if (node.type == NodeType::StyleDecl && node.children.size() == 2
            && text_of(src, node.children[0]) == "shape"
            && node.children[1].type == NodeType::String) {
            // `shape "uml:actor"` names the shape too.
            const Node& value = node.children[1];
            const std::string_view written = text_of(src, value);
            const std::string name = unquote(written);
            const std::size_t colon = name.find(':');
            if (colon == std::string::npos) {
                return;
            }
            LibraryName found { std::string_view(name).substr(0, colon),
                std::string_view(name).substr(colon + 1), { value.from, value.to },
                { value.from, value.to }, true };
            if (written.size() == name.size() + 2 && written.substr(1, name.size()) == name) {
                const std::uint32_t from = value.from + 1;
                found.alias_at = { from, from + u32(colon) };
                found.at = { from, from + u32(name.size()) };
                found.in_string = false;
            }
            f(found);
            return;
        }
        for (const Node& child : node.children) {
            each_library_alias(src, child, f);
        }
    }

    /// The statement that imports the library with an alias; null when the text has none, as for
    /// one that an imported file brought.
    const Node* library_node(const ParseResult& parsed, std::string_view alias)
    {
        const auto use = parsed.source_map.libraries.find(alias);
        if (use == parsed.source_map.libraries.end()) {
            return nullptr;
        }
        const auto& blocks = parsed.tree.root.children;
        const auto at = std::ranges::lower_bound(blocks, use->second.from, { }, &Node::from);
        return at == blocks.end() || at->from != use->second.from ? nullptr : &*at;
    }

    /// The end of the line `pos` is on, after a block comment that starts there and goes on.
    std::size_t end_of_line(std::string_view src, const Tree& tree, std::size_t pos)
    {
        std::size_t end = line_end(src, pos);
        for (const Comment& c : tree.comments) {
            if (c.from < end && c.to > end) {
                end = line_end(src, c.to);
            }
        }
        return end;
    }

    /// The line ending of a text, as its first line has it.
    std::string_view line_ending(std::string_view src)
    {
        const std::size_t newline = src.find('\n');
        return newline != std::string_view::npos && newline > 0 && src[newline - 1] == '\r' ? "\r\n"
                                                                                            : "\n";
    }

    /// `line` as a line of its own after the one `at` is on.
    TextEdit line_after(
        std::string_view src, const Tree& tree, std::size_t at, const std::string& line)
    {
        const std::size_t end = end_of_line(src, tree, at);
        if (end > 0 && src[end - 1] == '\r') {
            return { u32(end), u32(end), "\n" + line + "\r" };
        }
        const std::string before(end == src.size() ? line_ending(src) : "\n");
        return { u32(end), u32(end), before + line };
    }

    /// Where a line above the statement at `from` goes: above the comments right before that one,
    /// and after a byte order mark.
    std::uint32_t above_statement(std::string_view src, const Tree& tree, std::size_t from)
    {
        constexpr std::string_view kByteOrderMark = "\xEF\xBB\xBF";
        const std::size_t top = src.starts_with(kByteOrderMark) ? kByteOrderMark.size() : 0;
        std::size_t at = comments_above(src, line_start(src, from));
        // A block comment that ends on that line starts above it, and so may one before that. The
        // comments are in order.
        for (auto c = tree.comments.rbegin(); c != tree.comments.rend(); ++c) {
            if (c->from < at && c->to > at) {
                at = comments_above(src, line_start(src, c->from));
            }
        }
        return u32(std::max(top, at));
    }

    /// `line` as the text's first statement: above the statement that is first now, and a blank
    /// line apart from it and its comments.
    TextEdit first_line(std::string_view src, const ParseResult& parsed, const std::string& line)
    {
        const auto& statements = parsed.source_map.statements;
        const std::uint32_t at
            = above_statement(src, parsed.tree, statements.empty() ? 0 : statements.front().from);
        const std::string end(line_ending(src));
        return { at, at, line + end + end };
    }

} // namespace

std::optional<Span> library_named_at(
    std::string_view src, const ParseResult& parsed, std::string_view alias)
{
    std::optional<Span> first;
    each_library_alias(src, parsed.tree.root, [&](const LibraryName& name) {
        if (!first && name.alias == alias) {
            first = name.at;
        }
    });
    return first;
}

std::map<std::string, Span, std::less<>> libraries_named(
    std::string_view src, const ParseResult& parsed)
{
    std::map<std::string, Span, std::less<>> first;
    each_library_alias(src, parsed.tree.root, [&](const LibraryName& name) {
        if (!first.contains(name.alias)) {
            first.emplace(name.alias, name.at);
        }
    });
    return first;
}

Plan plan_use_library(std::string_view src, const ParseResult& parsed, const op::UseLibrary& o)
{
    const SourceMap& map = parsed.source_map;
    std::vector<Span> uses;
    for (const auto& [_, use] : map.libraries) {
        uses.push_back(use);
    }
    std::ranges::sort(uses, { }, &Span::from);
    const std::string line = print_use(o.use);
    if (o.index && *o.index < uses.size()) {
        const std::uint32_t at = above_statement(src, parsed.tree, uses[*o.index].from);
        return std::vector<TextEdit> { { at, at, line + std::string(line_ending(src)) } };
    }
    if (!uses.empty()) {
        return std::vector<TextEdit> { line_after(src, parsed.tree, uses.back().to, line) };
    }
    if (!map.imports.empty()) {
        return std::vector<TextEdit> { line_after(src, parsed.tree, map.imports.back().to, line) };
    }
    return std::vector<TextEdit> { first_line(src, parsed, line) };
}

Plan plan_unuse_library(std::string_view src, const ParseResult& parsed, std::string_view alias)
{
    const auto use = parsed.source_map.libraries.find(alias);
    if (use == parsed.source_map.libraries.end()) {
        return std::nullopt;
    }
    return cut_statements(src, { use->second });
}

Plan plan_rename_library(
    std::string_view src, const ParseResult& parsed, const op::RenameLibrary& o)
{
    const Node* decl = library_node(parsed, o.alias);
    const Node* spec = decl ? decl->child(NodeType::String) : nullptr;
    if (!spec) {
        return std::nullopt;
    }
    std::vector<TextEdit> edits;
    if (o.to == o.alias) {
        return edits;
    }
    const Node* name = decl->child(NodeType::Name);
    const auto as = std::ranges::find_if(decl->children, [&](const Node& child) {
        return child.type == NodeType::Keyword && child.from > spec->from;
    });
    const std::string library = parse_library_spec(unquote(text_of(src, *spec))).name;
    if (!name || as == decl->children.end()) {
        edits.push_back({ spec->to, spec->to, " as " + o.to });
    } else if (o.to == default_library_alias(library)) {
        edits.push_back(clause_deletion(src, { as->from, name->to }));
    } else {
        edits.push_back({ name->from, name->to, o.to });
    }
    each_library_alias(src, parsed.tree.root, [&](const LibraryName& found) {
        if (found.alias == o.alias) {
            const std::string to
                = found.in_string ? quote(o.to + ":" + std::string(found.item)) : o.to;
            edits.push_back({ found.alias_at.from, found.alias_at.to, to });
        }
    });
    return edits;
}

Plan plan_set_library_range(
    std::string_view src, const ParseResult& parsed, const op::SetLibraryRange& o)
{
    const Node* decl = library_node(parsed, o.alias);
    const Node* spec = decl ? decl->child(NodeType::String) : nullptr;
    if (!spec) {
        return std::nullopt;
    }
    LibraryUse use;
    use.name = parse_library_spec(unquote(text_of(src, *spec))).name;
    use.range = o.range;
    return std::vector<TextEdit> { { spec->from, spec->to, quote(use.spec()) } };
}

Result<std::vector<TextEdit>> plan_import(
    std::string_view src, const ParseResult& parsed, const Operation& op, std::string_view file)
{
    const SourceMap& map = parsed.source_map;
    if (const auto* gone = std::get_if<op::RemoveImport>(&op)) {
        const auto& paths = parsed.model.imports;
        const auto at = std::ranges::find(paths, gone->path);
        if (at == paths.end()) {
            return Error { quote(gone->path) + " is not imported" };
        }
        return cut_statements(src, { map.imports[static_cast<std::size_t>(at - paths.begin())] });
    }
    const auto& path = std::get<op::AddImport>(op).path;
    if (!names_file(path)) {
        return Error { quote(path) + " is not a file to import: its path ends in .draw" };
    }
    const std::string wanted = import_path(file, path);
    if (const auto same = std::ranges::find_if(parsed.model.imports,
            [&](const std::string& other) { return import_path(file, other) == wanted; });
        same != parsed.model.imports.end()) {
        return Error { quote(path) + " is already imported"
            + (*same == path ? std::string() : " as " + quote(*same)) };
    }
    const std::string line = "import " + quote(path);
    std::optional<Span> last;
    if (!map.imports.empty()) {
        last = map.imports.back();
    } else {
        for (const auto& [_, use] : map.libraries) {
            if (!last || use.from > last->from) {
                last = use;
            }
        }
    }
    return std::vector<TextEdit> { last ? line_after(src, parsed.tree, last->to, line)
                                        : first_line(src, parsed, line) };
}

const Diagnostic* added_problem(const ParseResult& before, const ParseResult& after,
    const std::vector<TextEdit>& edits, Severity least)
{
    // Where a place in the text after the edits was before them; nothing for one they wrote.
    const auto was = [&](std::int64_t at) -> std::optional<std::int64_t> {
        std::int64_t moved = 0;
        for (const TextEdit& e : edits) { // in order
            const std::int64_t from = e.from + moved;
            const auto size = static_cast<std::int64_t>(e.insert.size());
            if (at < from) {
                break;
            }
            if (at < from + size) {
                return std::nullopt;
            }
            moved += size - (static_cast<std::int64_t>(e.to) - e.from);
        }
        return at - moved;
    };
    const auto counts = [&](Severity s) { return s == Severity::Error || s == least; };
    std::map<std::pair<std::int64_t, Severity>, std::size_t> had;
    for (const Diagnostic& d : before.diagnostics) {
        ++had[{ d.span.from, d.severity }];
    }
    for (const Diagnostic& d : after.diagnostics) {
        if (!counts(d.severity)) {
            continue;
        }
        const auto at = was(d.span.from);
        const auto known = at ? had.find({ *at, d.severity }) : had.end();
        if (known == had.end() || known->second == 0) {
            return &d;
        }
        --known->second;
    }
    return nullptr;
}

} // namespace dd::dsl::patching

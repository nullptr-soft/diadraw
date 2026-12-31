#pragma once

// DiaDraw source → model, a port of packages/dsl/src/lower.ts.
//
// Offsets in spans are UTF-8 byte offsets. Diagnostic columns count UTF-16 code units, as the
// TypeScript implementation and editors such as CodeMirror and VS Code do.

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/dsl/syntax.hpp"
#include "diadraw/model/operations.hpp"

namespace dd::library {
struct FactProblem;
struct UnknownReference;
} // namespace dd::library

namespace dd::dsl {

struct Span {
    std::uint32_t from = 0;
    std::uint32_t to = 0;
    bool operator==(const Span&) const = default;
};

enum class Severity { Error, Warning };

struct Diagnostic {
    Span span;
    Severity severity = Severity::Error;
    std::string message;
    /// 1-based line and column of `span.from`; the column counts UTF-16 code units.
    int line = 1;
    int column = 1;
};

/// One `classifier`, `shape`, `tag`, `description`, `style` or `prop` clause of a declaration.
/// (Relationships ignore `shape` and `description`, with a warning, but their clauses are kept.)
struct ClauseSource {
    /// `Multiplicity` is the old `multiplicity "…" "…"` (an error); `SourceEnd` and `TargetEnd` are
    /// the `source …` and `target …` clauses.
    enum class Kind {
        Classifier,
        Shape,
        Tag,
        Description,
        Style,
        Prop,
        Member,
        Multiplicity,
        On,
        In,
        SourceEnd,
        TargetEnd,
        Fact
    };
    Kind kind = Kind::Classifier;
    /// The whole clause, keyword included.
    Span span;
    /// The tag (`tag "x"`), the classifier, a compartment's line, the property key (`prop "k" "v"`)
    /// or the fact's name (`trigger timer`); for the old `multiplicity`, how many values it has;
    /// empty for the others.
    std::string key;
    /// A compartment's line's word, which names its compartment (`attribute`); empty for the
    /// others.
    std::string compartment { };
};

/// The head of a `model` block: `model "Shop" description "…"` before its body.
struct ModelSource {
    Span decl;
    /// The `model` keyword; a new title goes after it.
    Span keyword;
    std::optional<Span> label;
    /// The `description` clauses, in source order (complete ones only).
    std::vector<ClauseSource> clauses;
    /// The `{ … }` body.
    std::optional<Span> body;
};

struct ElementSource {
    Span decl;
    Span name;
    Span kind;
    std::optional<Span> label;
    /// The `{ … }` body, when the declaration has one.
    std::optional<Span> body;
    /// The clauses after the label, in source order (complete ones only).
    std::vector<ClauseSource> clauses;
};

struct RelationshipSource {
    Span decl;
    /// The target reference; a new label goes after it.
    Span target;
    std::optional<Span> label;
    /// The explicit id in `name = a -> b`, when there is one.
    std::optional<Span> id;
    /// The source reference; a new name goes before it.
    Span source;
    /// `->`, `-->` or `<->`.
    Span arrow;
    /// The clauses after the label, in source order (complete ones only).
    std::vector<ClauseSource> clauses;
    /// The element whose body declares the relationship (its id split at the dots; empty in a
    /// `model` block): references in the declaration resolve from here outwards.
    std::vector<std::string> scope;
};

struct GroupSource {
    Span decl;
    Span label;
    Span body;
};

struct SelectorSource {
    bool include = true; ///< `include` or `exclude`
    /// The element id, or `*`.
    std::string selector;
    Span span;
    /// The whole `include …` / `exclude …` statement.
    Span statement;
};

/// Where a step of a scenario is written, and the steps of each of its sections: a frame has them,
/// and a coregion has one.
struct StepSource {
    Span decl;
    /// A frame's operator and its label (`alt "ok"`), with a comment between them, or the operator
    /// alone. Other steps have none.
    std::optional<Span> head;
    std::vector<std::vector<StepSource>> sections;
};

struct ScenarioSource {
    Span decl;
    /// The scenario's name before `=`.
    Span name;
    /// The word `scenario`.
    Span keyword;
    /// The quoted title after it, when it has one.
    std::optional<Span> label;
    /// The `{ … }` of steps, when it has one.
    std::optional<Span> body;
    /// One for each of the scenario's steps. A step with an error is in neither.
    std::vector<StepSource> steps;
};

/// What names the line of a `route` hint, as written.
struct RouteSource {
    /// The quoted id, the name, or `a -> b` whole.
    Span ref;
    /// For a route by its ends: the ends (`a -> b`), and the `#2` after them when written. A route
    /// that reads has no `#n` (UnnamedLineRef); the patcher writes one for a moment, between steps.
    std::optional<Span> ends;
    std::optional<Span> number;
    /// The number written after `#` (1 when none).
    int written_number = 1;
    /// Whether the ends are written from the line's target: a two-way line found from its far end.
    bool reversed = false;
};

/// A `route` or a `connector` whose ends join more lines than one, so that it names none of them
/// (an error: such a line needs a name). `line` is the one the ends meant when lines were counted:
/// the `#n`-th, or the first without a `#`. The patcher names that line and writes its name here.
struct UnnamedLineRef {
    /// `a -> b` or `a -> b #2` whole.
    Span ref;
    RelationshipId line;
    /// The scope its view resolves names in (`shop`, `api` in `view v of shop.api`), or empty.
    std::vector<std::string> scope;
};

/// One `key value` line of a `style` block, a theme or a decoration's look.
struct EntrySource {
    std::string key;
    /// The whole entry, key and value.
    Span span;
};

/// The `{ … }` look of a decoration.
struct LookSource {
    /// Braces included.
    Span body;
    /// Its entries in source order (complete ones only), those the lowering leaves out too.
    std::vector<EntrySource> entries;
};

/// Where the parts of a view's decoration are written.
struct DecorationSource {
    /// Its `note`, `text`, `box` or `legend`; an arrow has none.
    Span word;
    std::optional<Span> name;
    std::optional<Span> text;
    /// Where it goes, `below api`, `around api db` or `at 40, 60`; an arrow's `memo -> api`.
    std::optional<Span> place;
    std::optional<Span> size; ///< `size 200, 80`
    /// What the place names, in order: an element, the elements of a box, an arrow's two ends.
    std::vector<Span> names;
    std::optional<LookSource> look;
};

struct ViewSource {
    Span decl;
    /// The view's id after `view`.
    Span name;
    Span body;
    /// Its `layout …` statement, the one that counts.
    std::optional<Span> layout;
    /// Its other `layout …` statements, which the one that counts wins over.
    std::vector<Span> spare_layouts;
    /// One span per hint, in the order of `view.hints`.
    std::vector<Span> hints;
    /// For each `route` hint, by its index in `hints`: what names the relationship, as written.
    std::map<std::size_t, RouteSource> routes;
    /// One span per decoration, in the order of `view.decorations`.
    std::vector<Span> decorations;
    /// Where the parts of each are, in the order of `view.decorations`.
    std::vector<DecorationSource> decoration_parts;
    /// Where the arrows in its body end at a decoration of the view, in order: also those of an
    /// arrow with an error, which the view does not have.
    std::vector<Span> decoration_ends;
    /// The names in arrows with an error, which the view does not have: their own, and where they
    /// end at no decoration of the view. A decoration given one of them would take the arrow's end
    /// or its name.
    std::vector<std::string> names_in_errors;
    std::vector<SelectorSource> selectors;
    /// The view's `theme …` statement.
    std::optional<Span> theme;
    /// The view's `notation …` statement.
    std::optional<Span> notation;
    /// Its `autonumber` statements: one counts, and none in a view that is not a scenario's.
    std::vector<Span> autonumber;
};

/// A `style` block, in the order of `model.styles`. For a block an import brought
/// (StyleRule::imported_from), every span is empty: it is written in another file.
struct StyleSource {
    Span decl;
    /// `container tag "legacy"`, between `style` and the body.
    Span selector;
    Span body;
    /// Its entries in source order (complete ones only).
    std::vector<EntrySource> entries;
    /// The kind or id in the selector (`shop.db`), when it has one.
    std::optional<Span> kind;
};

/// A `theme name { … }` declaration, in the order of `model.themes`. For a theme an import brought
/// (ThemeDef::imported_from), every span is empty: it is written in another file.
struct ThemeSource {
    Span decl;
    Span name;
    /// `extends base`, when written.
    std::optional<Span> base;
    Span body;
    /// The theme-wide `key value` entries.
    std::vector<EntrySource> entries;
    /// Its `style` rules, in the order of `ThemeDef::rules`.
    std::vector<StyleSource> rules;
};

/// A `kind name = base { … }` declaration, in the order of `model.kinds`.
struct KindSource {
    /// For a kind an import brought (KindDef::imported_from), every span is empty: it is written in
    /// another file.
    Span decl;
    Span name;
    /// The base after `=`, when written.
    std::optional<Span> base;
    Span body;
    /// The name its `shape` gives, when written (the last one, when written twice); for
    /// `shape "ellipse"`, the text inside the quotes, which is the name: the lowering refuses a
    /// quoted shape with escapes or anything but a name in it.
    std::optional<Span> shape;
    /// Each of KindDef::compartments, as written.
    std::vector<Span> compartments { };
    /// Its `key value` entries, a `shape "ellipse"` among them.
    std::vector<EntrySource> entries { };
};

/// A reference to an element (a port is one too) as the text writes it and the lowering resolved
/// it: a relationship's end, a view's `of`, a selector, a hint, a sequence step or a decoration.
/// A view's `of` can name a scenario: the target is then the scenario's id, whose parts before the
/// last name the elements it is declared in.
struct ReferenceSource {
    /// Its parts, one span per dotted part in order (`shop` and `web` in `shop.web`), are
    /// SourceMap::reference_parts[first, first + count).
    std::uint32_t first = 0;
    std::uint32_t count = 0;
    /// What it names.
    Endpoint target;
    /// Where its leading dot is when it is anchored at the top level (`.shop.db`): its parts are
    /// then the target's whole path.
    std::optional<std::uint32_t> anchor;

    /// Where the whole reference is written, its leading dot included, given its parts
    /// (SourceMap::parts), which must not be empty.
    [[nodiscard]] Span whole(std::span<const Span> parts) const
    {
        return { anchor.value_or(parts.front().from), parts.back().to };
    }
    /// How many parts the target's whole path has: the element's dotted parts.
    [[nodiscard]] std::size_t path_length() const
    {
        return static_cast<std::size_t>(
                   std::count(target.element.begin(), target.element.end(), '.'))
            + 1;
    }
    /// Where written part `j` sits in the target's whole path: a reference writes the path's tail,
    /// so part j is path part j + (path_length - count). Callers check count <= path_length().
    [[nodiscard]] std::size_t path_index(std::size_t j) const { return j + path_length() - count; }
};

/// Where each model item came from in the text. Canvas edits use it to patch the source.
struct SourceMap {
    /// Body of the first `model { … }` block.
    std::optional<Span> model;
    /// The `model` block whose head gives the title or the description (the last that gives one),
    /// else the first `model` block: where a new title and description are written.
    std::optional<ModelSource> model_head;
    /// How many `model` blocks give a title or a description.
    std::size_t model_heads = 0;
    std::map<ElementId, ElementSource, std::less<>> elements;
    std::map<RelationshipId, RelationshipSource, std::less<>> relationships;
    std::map<GroupId, GroupSource, std::less<>> groups;
    std::map<ViewId, ViewSource, std::less<>> views;
    std::map<ElementId, ScenarioSource, std::less<>> scenarios;
    /// library imports by alias.
    std::map<std::string, Span, std::less<>> libraries;
    /// `import` statements, in the order of `model.imports`.
    std::vector<Span> imports;
    /// The `theme …` statement that sets `model.theme` (the last one).
    std::optional<Span> theme;
    /// Every top-level `use`, `import`, `theme`, `kind`, `style`, `model` and `view` statement,
    /// in source order: where new top-level statements go.
    std::vector<Span> statements;
    std::vector<StyleSource> styles;
    std::vector<ThemeSource> themes;
    std::vector<KindSource> kinds;
    /// Every reference that resolved, in the order the lowering resolved them (not source order).
    std::vector<ReferenceSource> references;
    /// The parts of every reference, one after another (kept flat: one allocation for them all).
    std::vector<Span> reference_parts;
    /// Every route and connector by its ends that more than one line joins, in source order.
    std::vector<UnnamedLineRef> unnamed_line_refs;

    /// A reference's parts.
    [[nodiscard]] std::span<const Span> parts(const ReferenceSource& ref) const
    {
        return std::span<const Span>(reference_parts).subspan(ref.first, ref.count);
    }
    /// The `style` block at `rule` of `model.styles`, or with `in_theme`, of that theme's rules.
    [[nodiscard]] const StyleSource* style(
        std::optional<std::size_t> in_theme, std::size_t rule) const
    {
        if (in_theme && *in_theme >= themes.size()) {
            return nullptr;
        }
        const auto& blocks = in_theme ? themes[*in_theme].rules : styles;
        return rule < blocks.size() ? &blocks[rule] : nullptr;
    }
};

/// What the text declares at an offset: see declared_at.
struct Declared {
    enum class What { Relationship, Element, View };
    What what = What::Element;
    /// The id of the relationship, the element or the view.
    std::string id;
    bool operator==(const Declared&) const = default;
};

/// What is declared at the byte offset `at`, both ends of a declaration included: the innermost
/// relationship there, else the innermost element, else the view. Nothing between declarations.
[[nodiscard]] std::optional<Declared> declared_at(const SourceMap& map, std::size_t at);

/// Reads the file at `path` (made by import_path, `/` between its parts) for an `import`: its
/// text, or nothing when it cannot be read. The host's: the core never reads a disk.
using ImportReader = std::function<std::optional<std::string>(const std::string& path)>;

/// Whether an `import` names a file: its string ends in `.draw` (in any case), as in
/// `import "people.draw"`. Any other string names a library: `import "uml"`.
[[nodiscard]] bool names_file(std::string_view written);

/// The file an `import` in the file at `from` names by `written`: `from`'s folder and `written`
/// joined, with `/` between the parts. `.` and `..` parts are resolved, and a backslash in `from`
/// is read as `/`, so a Windows path works too.
[[nodiscard]] std::string import_path(std::string_view from, std::string_view written);
/// `path` as written from the folder of the file at `from`: `people.draw`, `../shared/a.draw`.
[[nodiscard]] std::string relative_import_path(std::string_view from, std::string_view path);
/// Why an edit of the text at `file` cannot change an item an import brought from `path`:
/// `Element "customer" is declared in people.draw: open that file to change it`, where `item` is
/// `Element "customer" is declared`.
[[nodiscard]] std::string open_imported_file(
    std::string_view item, std::string_view file, std::string_view path);

struct ParseResult;

/// The imported files a host's parses have lowered, by path, kept between parses of one text so
/// that an edit does not read and lower them again. The host empties it when a file may have
/// changed on disk, or the libraries it parses with did, and keeps only the files its last parse
/// imported. Not synchronised: one thread parses with it. A file whose own imports could not all
/// be read is not kept, so it is read again once they can be.
struct ImportCache {
    std::map<std::string, std::shared_ptr<const ParseResult>, std::less<>> parsed;
};

/// What lowering knows besides the source.
struct ParseOptions {
    /// The manifests of libraries the document uses that are not built in, by alias. Lowering
    /// resolves and checks the facts of their kinds as it does the built-in libraries' (a host that
    /// passes them here need not report library::fact_problems for them).
    std::function<const Json*(std::string_view alias)> libraries;
    /// What their kinds are built on, for the facts a kind inherits.
    KindBaseResolver kind_bases;
    /// Where the text lives, which its imports are read relative to; empty for a text with no file
    /// yet, whose imports are errors.
    std::string file;
    /// Reads the files its imports name; without one, an import is an error.
    ImportReader imports;
    /// Imported files lowered by earlier parses, read before the reader is asked; without one, each
    /// parse reads them. A ParseResult's options keep it, so a parse made with them (the patcher's,
    /// a completion's) reads it too.
    std::shared_ptr<const ImportCache> import_cache;
    /// Where this parse keeps the files it lowers: the host's own parse sets it (with import_cache
    /// on the same cache), and only that one, since another parse may be made with other libraries.
    /// A ParseResult's options never hold it.
    std::shared_ptr<ImportCache> keep_imports;
    /// Whether the result keeps the operations that build its model (ParseResult::operations), for
    /// a host that hands them on. An editor does not: they hold every element once more.
    bool keep_operations = false;
};

struct ParseResult {
    Model model;
    /// Sorted by position.
    std::vector<Diagnostic> diagnostics;
    SourceMap source_map;
    /// The operations that build `model` from an empty model, in order; empty unless it was parsed
    /// with ParseOptions::keep_operations.
    std::vector<Operation> operations;
    Tree tree;
    /// What it was parsed with: dsl::update_source parses its patches the same way.
    ParseOptions options;
    /// Every file its imports read, through other files too, as import_path made their paths: what
    /// a host watches to read the text again when one changes.
    std::vector<std::string> imported_files;
};

/// Parses DiaDraw source into a model. Never fails: problems become diagnostics.
ParseResult parse(std::string_view source);
/// The same with options, such as the libraries and how to read imported files.
ParseResult parse(std::string_view source, const ParseOptions& options);

/// What a host parses with for the libraries a text uses: given its library imports as lowering
/// reads them (never empty), the options for those libraries, or nullopt when lowering knows them
/// all.
using OptionsForUses
    = std::function<std::optional<ParseOptions>(const std::vector<LibraryUse>& uses)>;
/// Parses with the options `options_for` gives for the text's library imports, asked once they are
/// read: one parse however the libraries turn out. `base` gives what is the text's own and the
/// options for its libraries keep: its file, its import reader and caches, and keep_operations.
ParseResult parse(
    std::string_view source, const OptionsForUses& options_for, const ParseOptions& base = { });

/// Where the fact at index `fact` of an element's (or with `relationship`, a relationship's)
/// `facts` is written: the clause of its value at index `value`, or its first clause. For
/// placing a library::FactProblem.
std::optional<Span> fact_clause_span(const ParseResult& parsed, std::string_view owner,
    bool relationship, std::size_t fact, std::optional<std::size_t> value = std::nullopt);
/// Where a library::UnknownReference is written: a style block's selector (or its `shape` entry),
/// a relationship's arrow, a `kind` declaration's base or shape, or an element's kind or `shape`
/// clause. Nullopt when the source map has no such place.
std::optional<Span> reference_span(const ParseResult& parsed, const library::UnknownReference& u);
/// Whether `parsed` reports `u` already: lowering checks the element kinds of the built-in
/// libraries (an element's kind, a `kind` declaration's base) and says what
/// library::LibraryCheck::unknown_references says of them, where reference_span places it. A host
/// that reports unknown references of a parsed text leaves these out, so none is said twice.
[[nodiscard]] bool reported_by_parse(const ParseResult& parsed, const library::UnknownReference& u);

/// A library::FactProblem as a diagnostic at its clause `at` says it: a fact its kind does not
/// declare, with no declared fact close to it, on a line of its own, may be a statement written
/// wrong, which the message then says, and when its value is a kind (`b person`, `b flow.task`)
/// it is a declaration missing its `=`, an error (missing_equals_message). Lowering checks the
/// kinds whose facts it knows, hosts those of libraries on disk. `in_use` is the model's
/// kinds_in_use, for a caller with many problems.
std::pair<Severity, std::string> fact_problem_message(std::string_view source,
    const ParseResult& parsed, Span at, const library::FactProblem& problem,
    const NameSet* in_use = nullptr);

/// Sets each diagnostic's `line` and `column` from its span's start in `source`, as lowering
/// does: 1-based, the column in UTF-16 code units.
void place_diagnostics(std::span<Diagnostic> diagnostics, std::string_view source);
/// Adds `more`, sorted by position, to `parsed.diagnostics`, keeping them sorted by position
/// (those already there first, at one position).
void merge_diagnostics(ParseResult& parsed, std::vector<Diagnostic> more);

// ── Text helpers shared with print and patch ─────────────────────────────────────────────────

/// The contents of a string literal: quotes removed, `\n` a newline, `\x` → `x`. A block string
/// (`"""` … `"""`, see docs/dsl/syntax.md) also loses a blank first and last line and the
/// indentation its lines share.
std::string unquote(std::string_view literal);
/// A string literal for `text`, escaping backslashes, `"` and newlines.
std::string quote(std::string_view text);
/// A block string for `text` when it spans lines: `"""`, its lines one step deeper than `indent`,
/// then `"""` on a line of its own at `indent`. Text a block cannot hold as it is gets
/// `quote(text)` instead: text in which every line starts with blanks (they would read back as
/// indentation), a line of only blanks, `"""` or a carriage return.
std::string quote_lines(std::string_view text, std::string_view indent);
/// Parses `key=value;key=value` (draw.io style); empty values are kept, and `true` and `false`
/// are read as `1` and `0`, as draw.io writes them.
Style parse_style_text(std::string_view text);
/// Writes a style as `key=value;key=value`.
std::string print_style_text(const Style& style);
/// A `style` block value as written: bare when it is a number or a word, quoted otherwise.
std::string print_style_value(std::string_view value);
/// One `key value` entry of a block: an on-off key's `1` and `0` as `true` and `false`, the numbers
/// of a key that takes several as `0, 10` (is_number_list_key), any other value as
/// print_style_value writes it.
std::string print_style_entry(std::string_view key, std::string_view value);
/// A look as the entries of a block write it on one line, `fontSize 18 bold true`, without the
/// braces (print_style_entry for each).
std::string print_style_entries(const Style& style);
/// The id a relationship gets from its endpoints; `index` disambiguates parallel edges.
std::string relationship_id(const Endpoint& source, const Endpoint& target, int index = 1);

} // namespace dd::dsl

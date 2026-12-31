#pragma once

// The lowering of a syntax tree into model operations: the Lowering class, whose run and helpers
// are in lower.cpp and whose phases are in lower_*.cpp, one file each (the banners below name
// them), and the helpers they share. Private to them.

#include <algorithm>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "diadraw/base/hidden.hpp"
#include "diadraw/base/json.hpp"
#include "diadraw/base/ordered_map.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/names.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/syntax.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/model.hpp"
#include "diadraw/model/operations.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"

namespace dd::dsl::lowering {

/// The built-in library that a library's name's alias stands for in `model` (`uml` for
/// `uml:inherits` after `import "uml"`), or empty when the alias is not used or names a library on
/// disk, whose kinds only the host knows.
[[nodiscard]] DD_HIDDEN std::string builtin_library_of(const Model& model, std::string_view dotted);

/// Whether the kind is one of the core's own.
DD_HIDDEN inline bool is_builtin_kind(std::string_view kind)
{
    return kind_shape(kind).has_value();
}

/// One bit for each NodeType, which is a byte.
using NodeTypeSet = std::bitset<std::size_t { 1 } << (8 * sizeof(NodeType))>;

/// Words people use for a style key that DiaDraw spells otherwise.
[[nodiscard]] DD_HIDDEN std::optional<std::string_view> style_key_synonym(std::string_view key);

/// `true` and `false` as draw.io writes them, `1` and `0`; any other value as it is.
[[nodiscard]] DD_HIDDEN inline std::string style_truth(std::string value)
{
    if (value == "true") {
        return "1";
    }
    if (value == "false") {
        return "0";
    }
    return value;
}

/// When the lines at `a` and `b` are indented one with tabs and one with spaces: a note that the
/// parser counts a tab as one column, which an editor draws wider.
[[nodiscard]] DD_HIDDEN inline std::string tab_note(
    std::string_view source, std::size_t a, std::size_t b)
{
    const std::string_view x = line_blanks(source, a), y = line_blanks(source, b);
    const bool tabs
        = x.find('\t') != std::string_view::npos || y.find('\t') != std::string_view::npos;
    const bool spaces
        = x.find(' ') != std::string_view::npos || y.find(' ') != std::string_view::npos;
    return tabs && spaces ? " (a tab counts as one column, as a space does)" : "";
}

/// The number written as `s`, or 0.
[[nodiscard]] DD_HIDDEN inline double to_number(std::string_view s)
{
    double d = 0;
    (void)from_chars_double(s.data(), s.data() + s.size(), d);
    return d;
}

/// Where the node is in the text.
DD_HIDDEN inline Span span(const Node& n) { return { n.from, n.to }; }

/// A text lowered: its syntax tree read into model operations, with the diagnostics on the way.
class DD_HIDDEN Lowering {
public:
    /// Parses `source`, which must outlive this, and notes where its lines start. `options` is
    /// copied.
    Lowering(std::string_view source, const ParseOptions& options)
        : src_(source)
        , options_(options)
    {
        line_starts_.push_back(0);
        for (std::size_t i = 0; i < source.size(); ++i) {
            if (source[i] == '\n') {
                line_starts_.push_back(static_cast<std::uint32_t>(i + 1));
            }
        }
        result_.tree = parse_syntax(source);
        result_.options = options;
    }

    /// Asks `options_for` for the options of the text's libraries once its library imports are
    /// read.
    void ask_options(OptionsForUses options_for) { options_for_ = std::move(options_for); }

    ParseResult run();

private:
    struct Pending {
        const Node* node;
        std::vector<std::string> scope;
    };

    // ── Helpers (lower.cpp) ──

    /// The node's text.
    [[nodiscard]] std::string_view text(const Node& n) const
    {
        return src_.substr(n.from, n.to - n.from);
    }
    /// The model being built.
    [[nodiscard]] Model& model() { return result_.model; }

    void report(Severity severity, Span at, std::string message);

    bool apply(Operation op, Span at);

    // ── Syntax errors (lower_syntax.cpp) ──

    /// 0-based line of an offset.
    [[nodiscard]] std::size_t line_of(std::uint32_t at) const
    {
        return static_cast<std::size_t>(
                   std::upper_bound(line_starts_.begin(), line_starts_.end(), at)
                   - line_starts_.begin())
            - 1;
    }

    /// The token that starts at or after `at`, or null at the end of the text.
    const Lexeme* token_at(std::uint32_t at);
    /// The token's text, empty for none.
    [[nodiscard]] std::string_view token_text(const Lexeme* t) const
    {
        return t ? src_.substr(t->from, t->to - t->from) : std::string_view { };
    }

    /// A token as a message names it: `"word"`, `text "…"`, `the end of the file`.
    [[nodiscard]] std::string describe(const Lexeme* t) const;

    /// What a top-level statement is called in a message.
    [[nodiscard]] std::string block_name(const Node* top) const;

    static bool is_body(NodeType t);

    /// A hint for a habit from another language, by the token it stumbles on; empty when none fits.
    [[nodiscard]] std::string habit_hint(const Node& parent, const Lexeme* found);
    /// For a dot at `dot` that a blank parts from the name before it (`web -> g .db`): the hint to
    /// join them, when the name after it starts with an element declared in the body of one the
    /// name before it ends with; empty otherwise.
    [[nodiscard]] std::string split_name_hint(std::uint32_t dot);

    /// What a statement cut short at child `index` of `parent` still needs; empty when unknown.
    [[nodiscard]] std::string expected(
        const Node& parent, std::size_t index, const Lexeme* found = nullptr) const;

    /// The message for a statement cut short: what it still needs and what came instead.
    /// `look_owner` is the id a look written here belongs to, empty for the model's own body, or
    /// nothing where a look belongs to no element (a group's body).
    std::string missing_message(const Node& parent, std::size_t index, const Node* outer,
        const Node* top, const Lexeme* found, const std::optional<std::string>& look_owner,
        const Node* preceding);

    /// The kind written at `t`, a built-in's, a declared one's or a library's (`alias:name`), or
    /// nothing when the word there names no kind.
    [[nodiscard]] std::optional<std::string> kind_at(const Lexeme* t);

    /// The names elements and kinds are declared with, read from the tree once, at the first list
    /// hint: syntax errors come before the model is lowered.
    struct DeclaredNames {
        std::unordered_set<std::string_view> elements, kinds;
        /// `parent.child` for each element declared directly in another's body, by local names.
        std::unordered_set<std::string> nested;
    };
    const DeclaredNames& declared_names();
    std::optional<DeclaredNames> declared_names_;

    /// The keyword of the list statement (`include`, `align`, …) on the line before `found`, when
    /// `found` is what the list takes, written on as if the list went on: an element's name, or
    /// for include and exclude a kind, `*`, `**` or `tag`. A misspelled statement (`pinn a below
    /// b`) is not. `before` is the statement before `found` in its block. Only on the error path.
    [[nodiscard]] std::optional<std::string> list_before(const Node* before, const Lexeme* found);

    /// In `include api layout layered`, the name that starts a second statement on the list's line:
    /// a view keyword after the first name, which names no element or kind. Nothing when none does.
    [[nodiscard]] const Node* stray_statement_in(const Node& list);

    /// When two lines are indented one with tabs and one with spaces: a note that says how the
    /// parser counts a tab.
    [[nodiscard]] std::string tab_note(std::size_t a, std::size_t b) const
    {
        return lowering::tab_note(src_, a, b);
    }

    /// For input skipped after the statement `before`, which breaks a line rule: a second statement
    /// on the statement's line, or a line indented under it, which goes on with it, though it does
    /// not read as more of it.
    [[nodiscard]] std::string line_rule_hint(const Node* before, const Lexeme* found) const;

    /// For a place or a size left over after the decoration `before` (`note "x" size 200, 80 right
    /// of a`): the order they go in, or that it has one already; empty for anything else.
    [[nodiscard]] std::string misplaced_part(const Node* before, const Lexeme* found) const;

    /// The message for skipped input inside `parent`; `before` is the statement before it.
    std::string unexpected_message(const Node& parent, const Lexeme* found, const Node* before);

    /// Reports every error node: one message per line (the first mistake on it), saying what the
    /// parser expected and what it found instead.
    void syntax_errors();

    // ── Names (lower_names.cpp) ──

    /// Whose look the statement `stmt` in `body` would be, were it a `key value`: the element whose
    /// body it is in, or the element declared just before it on its line (`db = process "A" fill
    /// "#f00"`, in a group's body too); empty in the model's own body, and nothing for a statement
    /// on its own line in a group's or a scenario's body, or after anything else.
    std::optional<std::string> look_owner(const std::vector<std::string>& scope,
        const std::vector<NodeType>& owners, const Node& stmt, const Node* body);

    /// The `.` a name starts with when it is anchored at the top level (`.db`), else nothing.
    [[nodiscard]] const Node* root_anchor(const Node& node) const;

    /// A name's dotted parts; one anchored at the top level has an empty part first (`.db` →
    /// "", "db"), as is_root_anchored reads it.
    std::optional<std::vector<std::string>> qualified(const Node* node) const;

    /// Resolves a dotted reference from the innermost scope outwards.
    std::optional<Endpoint> resolve(
        const std::vector<std::string>& path, const std::vector<std::string>& scope) const;

    /// Whether a name is written with a library's colon (`uml:class`): it never names an element.
    [[nodiscard]] bool library_spelled(const Node& node) const;

    /// What an element's place says of a library's name: a used alias's is a kind, else the colon
    /// stands where an id takes a dot.
    [[nodiscard]] std::string not_an_element(const Node& node) const;

    std::optional<ElementId> resolve_element(
        const Node& node, const std::vector<std::string>& scope, bool lines = false);

    /// An element's `on` clauses, resolved once every element is declared (the element one names
    /// may come later in the file) and the lines are lowered (one may name a line).
    struct PendingOn {
        ElementId element;
        std::vector<const Node*> clauses; // in the order written
        std::vector<std::string> scope;
    };

    /// Warns at each clause after the first of a clause that holds one value, `keyword`, written
    /// more than once: the clauses up to the one that counts (`counted`) are set again by it, and
    /// those after it lost.
    void report_repeats(
        std::span<const Node* const> clauses, std::size_t counted, std::string_view keyword);

    /// Whether an `on` clause's value names a line rather than an element.
    [[nodiscard]] bool on_names_line(
        const Node& value, const std::vector<std::string>& scope) const;

    /// Attaches an element by its `on` clauses (PendingOn), once the elements are declared and the
    /// lines lowered. Every clause is checked, in the order written, so each reports its errors and
    /// records its references; the last that can attach the element counts, as for any clause that
    /// holds one value. Only that one is checked against the attachments made so far (one attached
    /// to this element in turn), since the others attach nothing.
    void resolve_on(const PendingOn& pending);

    /// The element `value` names for an `on` clause of `element`: one other than itself and its
    /// own descendants. Nothing, with the error, when it cannot be.
    std::optional<ElementId> on_target(
        const ElementId& element, const Node& value, const std::vector<std::string>& scope);

    /// Whether `host` is attached, through the attachments made so far, to `element`, which then
    /// cannot be attached to it: reported at `value`.
    [[nodiscard]] bool attached_to(
        const ElementId& host, const ElementId& element, const Node& value);

    /// The groups an `in` clause names, resolved: each an element, not the item itself, what
    /// contains it or what it contains, and named once. `id` is the element's id, or empty for a
    /// line. A name that breaks a rule is reported and left out.
    /// `facts` are the item's (and `owner` what to call it): a fact written after the list reads as
    /// more groups, which the error says, with the word its value took.
    std::vector<ElementId> groups_in(const Node& clause, const std::vector<std::string>& scope,
        std::string_view id, std::span<const FactSpec> facts = { }, std::string_view owner = { });

    /// A clause that may be a group's name cut off an `in` list (`in g source`, with a group named
    /// `source`): reported once every element is declared, with the message for that mistake when
    /// an element has that name, or else with its own.
    struct PendingCutShort {
        Span at;
        std::string word;
        Severity severity;
        std::string otherwise;
    };

    /// Reports `otherwise` for clause `c`, one of `parent`'s children, or defers it when `c`
    /// directly follows an `in` list on its line: its word may be a group's name.
    void report_after_in(
        const Node& parent, const Node& c, Severity severity, std::string otherwise);

    void resolve_cut_short(const PendingCutShort& pending);

    /// An element's `in` clause, resolved once every element is declared.
    struct PendingIn {
        ElementId element;
        std::vector<const Node*> clauses; // its `in` clauses, in the order written
        std::vector<std::string> scope;
    };

    /// Puts an element in the groups of its `in` clauses. Every clause is checked, in the order
    /// written; the last one that names a group it can be in counts, as for any clause that holds
    /// one value.
    void resolve_in(const PendingIn& pending);

    /// The line `value` names for an `on` clause (`on enrol`: an association class), its reference
    /// recorded. Nothing, with the error, when it has an error of its own.
    std::optional<RelationshipId> on_line_target(const Node& value);

    /// Why `name`, written in `scope`, or what holds it, is not in the model when its element was
    /// left out (left_out_), with the line of its error.
    [[nodiscard]] std::optional<std::string> left_out(
        std::string_view name, const std::vector<std::string>& scope) const;

    /// The error for a reference in `scope` to no element: with the element it likely misspells, or
    /// else (for a relationship in the model) how to declare one. `lines`: where a named line may
    /// be written too (a line's end, an `on`).
    [[nodiscard]] std::string unknown_element(const std::string& name,
        const std::vector<std::string>& scope, bool in_model = false, bool lines = false);

    /// Notes where a resolved reference is written, for renames.
    void referenced(const Node& node, const Endpoint& target);

    // ── Props and BPMN facts (lower_facts.cpp) ──

    /// A `prop` clause of `decl`, an element's declaration or (`on_line`) a relationship's. The
    /// keys the member, multiplicity and `on` clauses replaced are errors that show the clause to
    /// write.
    void prop(const Node& node, Properties& into, const Node& decl, bool on_line);

    /// The element fact, or (`kind`) the kind, that a retired `prop "bpmn.…"` key of an element
    /// became; nothing for another key.
    static std::optional<std::string_view> bpmn_element_fact(std::string_view key);

    /// The document's alias for the bpmn library; `bpmn` when it uses none.
    std::string bpmn_alias() const;

    /// The bpmn library's kind a kind is, without the library's `alias` (`usertask`); none for
    /// another.
    static std::optional<std::string> bpmn_kind_of(
        std::string_view lineage_root, std::string_view alias);

    /// Of the bpmn library's lines, only an association may end on a line (a note on a sequence
    /// flow); the BPMN export writes any line that ends on one as an association, so a message
    /// flow, data association or conversation link that does is a warning that shows the kind to
    /// write.
    void check_bpmn_lines_on_lines();

    /// A uml library `provides` or `requires` line says which interface its source provides or
    /// requires, and is drawn as a ball or a socket where it ends: one that ends at anything but an
    /// interface (the library's kind, or a kind declared on it), a line among them, is a warning
    /// that says so, in the kind the line was written with.
    void check_uml_interface_lines();
    /// A name in a component's `provided` or `required` list that an interface has, with no line of
    /// that sort between the two (library::unjoined_names): a warning that says which to write.
    void check_written_names();

    /// The checks of the BPMN keys of an element or a line that depend on its kind, once every kind
    /// is declared:
    /// - a retired `prop "bpmn.…"` of an element is an error that shows the fact or kind to write;
    ///   on a kind of the bpmn library that has no such fact it says to remove it, except an ad-hoc
    ///   sub-process's or a transaction's `triggeredByEvent`, a BPMN attribute no fact holds, which
    ///   the BPMN import keeps as `bpmn.attr.triggeredByEvent`;
    /// - a kept `prop "bpmn.attr.<name>"` is that error where the item's kind of the bpmn library
    ///   says the attribute on its BPMN type (library::bpmn_fact_attribute, the rule the importer
    ///   and the exporter use, on the type library::bpmn_written_type says), so a fact has one
    ///   spelling; and where the export writes the attribute itself (library::bpmn_export_writes,
    ///   which the export reads too: an id, a name, a line's ends, a call activity's
    ///   calledElement), so the export drops no kept attribute it was not told about: the error
    ///   shows the property it reads instead, or the name or label, or says to remove it, and a
    ///   `bpmn.<name>` the export writes from the item alone (a group's categoryValueRef) is the
    ///   same error; a BPMN attribute the export writes back from the import's `bpmn.<name>`
    ///   (library::bpmn_written_back) kept as `bpmn.attr.<name>` is an error that shows
    ///   `bpmn.<name>`, so it has one spelling; a kind from no library gets the type the export
    ///   gives it for these rules, but no fact rule;
    /// - a `bpmn.element` the kind cannot be is a warning, as the export writes the kind's own
    /// type.
    void resolve_bpmn_props();

    /// The error for a `prop "bpmn.…"` key that the bpmn library's kinds and facts replaced, given
    /// its value and where it is written (`on_line`): what to write instead; nothing for any other
    /// key. What a trigger names (a conditional event's `bpmn.condition`, `bpmn.timer`) is not a
    /// fact yet, so it stays a property.
    std::optional<std::string> bpmn_fact_for(std::string_view key, std::string_view value,
        bool on_line, std::string_view shown = { }) const;

    /// The value of `decl`'s `prop "key" "…"`, when it has one.
    std::optional<std::string> prop_value(const Node& decl, std::string_view key) const;

    /// `source multiplicity "1" target multiplicity "*"` for the multiplicities of the two ends,
    /// leaving out an end without one.
    static std::string ends_spelling(
        const std::optional<std::string>& source, const std::optional<std::string>& target);

    /// Whether the BPMN export writes an event's message definition, as it reads its triggers: a
    /// `trigger message`, or a multiple one whose `bpmn.triggers` lists message (or, when it lists
    /// none, the message and signal it combines then).
    bool triggers_message(const Node& decl) const;

    /// The first value of a declaration's fact clause of `name`, as fact_clause reads it (a quoted
    /// value unquoted); nothing when it writes none.
    std::optional<std::string> fact_text(const Node& decl, std::string_view name) const;

    /// Whether a declaration writes a fact clause of `name`.
    bool has_fact(const Node& decl, std::string_view name) const;

    /// What to write for a `prop` key that a clause replaced, given its value and where it is
    /// written; nothing for any other key.
    std::optional<std::string> member_clause_for(
        std::string_view key, std::string_view value, const Node& decl, bool on_line) const;

    // ── Libraries (lower.cpp) ──

    /// Whether an `import` names a library rather than a file (names_file).
    [[nodiscard]] bool imports_library(const Node& node) const;

    /// `use "uml"`: the old spelling, an error that shows the `import` to write. The library is
    /// still read.
    void use_decl(const Node& node);

    /// `import "uml@^1" as u`: adds the library under its alias.
    void library_import(const Node& node);

    /// The warning for `alias:name` when no library is imported as `alias`: with the line to
    /// write when the alias is a built-in library's own (`import "uml"`, `import "flowchart" as
    /// fc`).
    [[nodiscard]] static std::string unimported_alias(std::string_view alias);

    // ── Imports (lower_imports.cpp) ──

    /// What every lowering of one parse shares: the files being read, innermost last, for a
    /// cycle, and each file read so far, so a file imported through several others is read
    /// once.
    struct ImportContext {
        std::vector<std::string> reading;
        std::map<std::string, std::shared_ptr<const ParseResult>, std::less<>> read;
        /// Files read whose own imports were not all read: whoever imports them is not kept
        /// either.
        std::set<std::string, std::less<>> incomplete;
    };

    /// `path` as this file writes it, for a message.
    [[nodiscard]] std::string shown(std::string_view path) const;

    /// Why `written` cannot name an imported file, or nothing when it can. `written` is never
    /// empty: an empty string names no file (names_file).
    static std::optional<std::string> import_problem(std::string_view written);

    /// Marks what a file declares itself with its path, once, so that merging shares its items.
    /// (An item is replaced by `set`, which may not happen while the map is walked: hence the
    /// keys.)
    static void mark_imported(Model& m, const std::string& path);

    /// The file at `path` as an earlier parse lowered it (ParseOptions::import_cache), or
    /// nullptr.
    [[nodiscard]] std::shared_ptr<const ParseResult> kept_import(const std::string& path) const;

    /// `import "people.draw"`: reads the file, lowers it, and adds what it declares to this
    /// model.
    void import_decl(const Node& node);

    /// Adds what an imported file declares, and what its own imports brought, to this model:
    /// each item marked with the file it is written in. A file already merged through another
    /// import is left out, as is anything this model has under the same name (an error).
    void merge_import(const ParseResult& parsed, const std::string& path, Span at);

    /// What an import brought under a name: an element, a scenario or a named line, which share
    /// one name space, and the file that declares it.
    struct Taken {
        std::string_view what; // "Element", "Scenario" or "Line"
        const std::string* file;
    };

    [[nodiscard]] std::optional<Taken> imported_name(std::string_view id) const;

    static std::string_view a_what(std::string_view what);

    /// The message for `what` declared here under a name an import brought already.
    [[nodiscard]] std::string declared_in_import(
        std::string_view what, std::string_view name, const Taken& had) const;

    /// The message for a declaration of a name an import brought already.
    [[nodiscard]] std::string declared_in_import(
        std::string_view what, std::string_view name, const std::string& file) const;

    // ── Styles and themes (lower_styles.cpp) ──

    [[nodiscard]] bool declared_theme(std::string_view name) const;

    /// Whether the library the document uses as `alias` has `name` among its `section` ("themes",
    /// "notations"); true when lowering does not know the library, whose host checks it.
    [[nodiscard]] bool library_has(
        std::string_view alias, std::string_view section, std::string_view name) const;

    /// Reports a `theme` or `notation` (`what`) of a library that does not have it, when it does
    /// not count: the host reports the one that does, where libraries resolve.
    void report_not_in_library(const Node& clause, std::string_view what, std::string_view section);

    /// Warns about a theme reference that is neither built in, declared, nor `alias:name` of a
    /// library the document uses (whether the library has it is checked where libraries resolve).
    /// False for an unknown one, which it reports, and for one a library the document uses does not
    /// have, which it leaves to the caller (report_not_in_library) or the host.
    bool check_theme_ref(const std::string& value, Span at);

    /// The theme a `theme …` statement names, warning about names the renderer does not know;
    /// `known` says whether it is one it knows.
    std::optional<std::string> theme_name(const Node& node, bool& known);

    /// The notation a `notation …` statement names: `alias:name` of a library the document uses
    /// (whether the library has it is checked where libraries resolve). `known` is false for an
    /// alias no `import` declares, which it reports, and for a name a library lowering knows does
    /// not have, which it leaves to the caller (report_not_in_library) or the host.
    std::optional<std::string> notation_name(const Node& node, bool& known);

    /// `key value` lines of a block, checked against the keys it takes, but for the `reported`
    /// ones, which the caller has reported as errors and are left out.
    Style block_values(const Node& body, const std::vector<std::string>& keys,
        std::string_view what, std::initializer_list<std::string_view> reported = { });

    /// The known style key an unknown one likely misspells, worked out once per key: draw.io's own
    /// keys pass through unknown on every element that has them.
    const std::optional<std::string>& near_style_key(
        const std::string& key, const std::vector<std::string>& known);

    /// Warns about a style key that is unknown but close to a known one (other unknown keys pass
    /// through, as draw.io's do), and about a value a key cannot take: a word where it takes a
    /// number, anything but true and false where it is on or off, or what is no colour where it
    /// takes a colour, or a colour name not in lower case. False when the value is one the key does
    /// not take: a value written again then does not replace a good one.
    bool check_style_entry(const std::string& key, const std::string& value, Span at);

    /// Checks a key that says where one item's label or box is (is_place_key, and `labelAt` with
    /// anything but a word): it goes in a block that names the item (`names_item`), as numbers.
    bool check_place(const std::string& key, const std::string& value, Span at, bool names_item);

    /// Whether a key of numbers (is_number_list_key) has them in quotes, so they are not read: an
    /// error that shows how to write them, when check_block_entry would take them (`taken`).
    bool quoted_numbers(
        const std::string& key, const std::string& value, Span at, const Node& decl, bool taken);

    /// check_style_entry for a key written in a block (a style's or a kind's). `text` is the key a
    /// theme's node used for fontColor. An on-off key written as anything but the words true and
    /// false (`decl` is the entry: `1`, `"0"`, `2`) gets the word to write. `names_item`: the block
    /// names one item, so it may say where the item is (check_place).
    bool check_block_entry(const std::string& key, const std::string& value, Span at,
        const Node& decl, bool names_item = false);

    /// Sets a fontStyle's bold and italic bits as `bold` and `italic` in `look`, and the bits left
    /// (underline, strike-through) as `fontStyle`; false when `value` is no fontStyle number, which
    /// then stays as written.
    static bool split_font_style(std::string_view value, Style& look);

    /// The keys and values of a `style "…"` string, read for a suggestion: `key=value` as draw.io
    /// writes it, or `key: value` as CSS does, with blanks around either. draw.io's `fillColor` and
    /// `strokeColor` are read as `fill` and `stroke`, as its importer does (style_for in
    /// src/io/src/drawio.cpp), an on/off key alone (`rounded;`) as on, and a base shape's name
    /// alone (`ellipse;`) or as `shape=` as `shape` (the first one). With `left_out`, only
    /// keys DiaDraw draws are kept, and what is not is named there, in the order written.
    static Style suggested_look(
        std::string_view text, std::vector<std::string>* left_out = nullptr);

    /// Leaves in `look` only the keys of `keys`.
    static void keep_keys(Style& look, const std::vector<std::string>& keys);

    /// Errors on `style "…"` written on a decoration, with the block to write instead:
    /// `{ fontSize 18 bold true }`, fontStyle's bold and italic bits read as `bold` and `italic`.
    void look_string_on_decoration(
        const Node& clause, const Node& literal, const std::vector<std::string>& keys, bool legend);

    /// Errors on `shape` and `style "…"` written on a declaration, with the style rule to write
    /// instead (`style shop.db { shape cylinder fill "#ff0000" }`).
    void looks_on_declaration(const Node& first, const std::string& id,
        const std::optional<std::string>& shape, const Node* style);
    /// For a look on the declaration of an item with `prop "drawio.id"` (a draw.io import from
    /// before its looks went into style blocks, which has one on nearly every item): one error for
    /// the document, on the first such look. Whether the item has the property, so the caller
    /// reports nothing more for it.
    bool old_drawio_import(const Node& look, const Properties& properties);

    /// Warns when a clause that holds one value is written again: the last one wins.
    void check_repeated(const Node& clause, NodeTypeSet& seen)
    {
        check_repeated(clause, seen, clause.type);
    }

    /// check_repeated, counting the clause as one of `as` (a `shape "x"` entry as a Shape clause).
    void check_repeated(const Node& clause, NodeTypeSet& seen, NodeType as);

    /// Warns at each key a block of `key value` lines sets again (but those in `skip`, which its
    /// caller checks or reports as errors): the last valid one wins, as for any clause that holds
    /// one value.
    void check_repeated_keys(const Node& body, std::initializer_list<std::string_view> skip = { });

    /// The keys a block of `key value` lines has set so far, each with whether the value that
    /// counts is one the key takes.
    using BlockKeys = std::vector<std::pair<std::string, bool>>;

    /// Whether a block's `key value` line (`taken`: its value is one the key takes) sets the key:
    /// the last valid value wins, so a value the key does not take keeps a valid one above it. A
    /// key set again is a warning at the repeat.
    bool key_wins(BlockKeys& keys, const std::string& key, bool taken, const Node& decl);

    /// The complete `key value` entries directly in a body.
    std::vector<EntrySource> entries(const Node& body);

    std::optional<std::string> decl_value(const Node& decl);

    void theme_def(const Node& node);

    /// Checks every declared theme's `extends` once all are known: unknown bases and cycles.
    void theme_cycles();

    void theme_decl(const Node& node);

    void style_block(const Node& node);

    StyleSource style_source(const Node& node, const Node& selector, const Node& body);

    /// The rule a `style` block writes, its entries checked. A theme's rule (`in_theme`) may not
    /// set a shape: a theme colours what the document draws.
    StyleRule style_rule(const Node& selector, const Node& body, bool in_theme);

    // ── Kinds (lower_kinds.cpp) ──

    /// The kind an ElementKind node names: `process`, or `alias:kind` for a library's.
    std::string kind_text(const Node& kind_node) const { return written(kind_node); }

    /// The `import` of the library with this alias, its own or an import's; nullptr for none.
    [[nodiscard]] const LibraryUse* library_use(std::string_view alias) const
    {
        if (!result_.model.libraries) {
            return nullptr;
        }
        auto u = std::ranges::find(*result_.model.libraries, alias, &LibraryUse::alias);
        return u == result_.model.libraries->end() ? nullptr : &*u;
    }

    /// Whether `alias` is the alias of a library the document uses.
    [[nodiscard]] bool used_alias(std::string_view alias) const
    {
        // Its own library imports, and those its imports bring.
        return result_.model.libraries
            && std::ranges::any_of(
                *result_.model.libraries, [&](const LibraryUse& u) { return u.alias == alias; });
    }

    /// A name as written, without spaces: an element's `a.b.c`, or a library's `alias:name`. A
    /// library's name with a dot, `alias.name`, reads as `alias:name` (dotted_library_names reports
    /// it), so one mistake makes one error.
    [[nodiscard]] std::string written(const Node& node) const;

    /// Reports each library's name written with a dot, `uml.class`, the old spelling:
    /// a library's kind, shape, theme or notation is `uml:class`, and a dot joins an element's id.
    /// The alias of a used library is never an element's name, so such a name is never an id; nor
    /// is a two-part name where only a kind, a shape, a theme or a notation goes (`-[nolib.x]->`).
    void dotted_library_names(const Node& node, const Node* parent = nullptr);

    /// `kind state = process { shape rounded fill "#ffffff" }`. Bases are checked once all kinds
    /// are known (kind_bases), so a kind may be a kind of one declared after it.
    void kind_def(const Node& node);

    /// The compartments an element of `kind` may have lines in: a declared kind's, with those of
    /// the kind it comes down to; a built-in library kind's; none for a built-in kind. Nothing when
    /// the core cannot tell: an unknown kind, or a kind of a library on disk, which the host
    /// checks.
    [[nodiscard]] std::optional<std::vector<std::string>> kind_compartments(
        const std::string& kind) const
    {
        return library::kind_compartments(result_.model.kinds, kind, known_library_kinds());
    }

    /// What lowering knows of a kind's compartments (kind_compartments), and when it cannot tell,
    /// the document's own kinds' along its line: remembered per kind, as most elements share a few.
    struct KindCompartments {
        std::optional<std::vector<std::string>> names;
        std::vector<std::string> declared; // only when `names` is unknown
        /// Whether the kind has a compartment of that name.
        [[nodiscard]] bool has(std::string_view word) const
        {
            const auto& list = names ? *names : declared;
            return std::ranges::find(list, word) != list.end();
        }
    };
    const KindCompartments& kind_compartments_of(const std::string& kind);

    /// Reads a compartment's block (`{ keepEmpty true placement corner }`) into `def`, with a
    /// message for what it does not take.
    void compartment_options(const Node& item, CompartmentDef& def);
    /// Reports `title`, `keepEmpty` or `placement` written among the kind's own keys, in `item`:
    /// `after` is the compartment it directly follows, if any, and takes the option, so that the
    /// next message has both.
    void misplaced_compartment_option(
        const Node& item, const std::string& key, const std::string& value, CompartmentDef* after);
    /// Checks the compartments `kind` declares against those of the kinds it is built on: one
    /// repeated without an option, a second one in the corner, and an option the corner does not
    /// draw. `at` is where each is written.
    void check_declared_compartments(
        const KindIndex& kinds, const KindDef& kind, std::span<const Span> at);

    /// The kinds of the libraries lowering knows (known_manifest: those the host passed, and the
    /// built-in ones), as much as the compartment check needs: their compartments, with those of
    /// the library's kinds they are built on.
    [[nodiscard]] KindResolver known_library_kinds() const;

    /// The built-in libraries' kinds, as much of them as lowering checks against: their
    /// compartments and their base shape. Only those: the core knows no other library.
    [[nodiscard]] KindResolver builtin_library_kinds() const;

    /// Why an element whose kind has the compartments `names` (`kind_compartments`) cannot have a
    /// line in the compartment `word`, or nothing when it can (or the core cannot tell).
    [[nodiscard]] std::optional<std::string> compartment_problem(const std::string& kind,
        const std::string& word, const std::optional<std::vector<std::string>>& names) const;

    /// "table" or "row" when elements of `kind` are drawn on that base shape
    /// (library::table_drawn).
    [[nodiscard]] std::string_view table_base(const std::string& kind) const
    {
        return library::table_drawn(result_.model.kinds, kind, builtin_library_kinds());
    }

    /// Checks every declared kind's base once all are known: built in, a used library's or another
    /// declared kind, and no kind a kind of itself.
    void kind_bases();

    /// The ends a built-in library's relationship kind presets, by the kind a line names.
    std::map<std::string, std::optional<std::pair<RelationshipEnd, RelationshipEnd>>, std::less<>>
        kind_ends_;

    /// The same for the document being read.
    [[nodiscard]] std::string builtin_library_of(std::string_view dotted) const
    {
        return lowering::builtin_library_of(result_.model, dotted);
    }

    /// Whether `kind` is a relationship kind and no element kind: async, a declared relationship
    /// kind, or a built-in library's relationship kind that is not also one of its element kinds
    /// (bpmn has a `message` shape and a `message` line), or a kind declared on one of those.
    [[nodiscard]] bool names_relationship_kind(const std::string& kind) const;

    /// Reports a built-in library's element kind (`er:attribute2`) that the library does not have,
    /// where it is written: an element's kind (`element` the element's id), or with `declaration`,
    /// a `kind` declaration's base (`element` the kind declared). It says what the hosts say of a
    /// library on disk, which is theirs to check (library::kind_miss).
    void check_library_kind(
        const std::string& kind, Span at, std::string_view element, bool declaration);

    /// Warns about a relationship's kind that is not async, not a declared relationship kind and
    /// not a used library's. Of a built-in library it checks that the library has the kind; of a
    /// library on disk that is the host's to check.
    void check_relationship_kind(const std::string& kind, Span at, bool selector);

    /// Whether a declared kind comes down to a library's (`kind mine = uml:inherits`), which may be
    /// an element kind or a relationship kind.
    [[nodiscard]] bool declared_from_library(const KindDef& def) const;

    // ── Model (lower_model.cpp) ──

    /// The title and description a `model` block's head gives (`model "Shop" description "…"`).
    /// Each `model` block may give them; the last one written wins, with a warning.
    void model_head(const Node& block);
    /// Reads the statements of the model's body `top`, and of every body nested in it, in source
    /// order.
    void model_body(const Node& top);

    void pending_scenario(const Node& node, const std::vector<std::string>& scope);

    /// `login = scenario "Log in" { … }`: its steps resolve names as a relationship declared in the
    /// same place does.
    void scenario(const Node& node, const std::vector<std::string>& scope);

    /// The complete `classifier`, `shape`, `tag`, `description`, `style` and `prop` clauses of a
    /// declaration, in source order.
    std::vector<ClauseSource> clauses(const Node& node);

    /// Declares an element, without what is in its braces. Returns its body when model_body is to
    /// read that, or null: it has none, or the element is left out or holds nothing.
    [[nodiscard]] const Node* element(const Node& node, const std::vector<std::string>& scope,
        const std::optional<GroupId>& group);

    /// Warns when a uml element's or line's classifier is a keyword a uml kind draws: `uml:class …
    /// classifier "enumeration"` is a `uml:enumeration`, `uml:node … classifier "device"` a
    /// `uml:device`, `-[uml:depends]-> … classifier "include"` a `-[uml:includes]->`, and on the
    /// kind that draws it the classifier would repeat it. The keywords are the library's.
    void check_kind_classifier(
        const std::string& written, const std::string& classifier, Span at, bool line);
    /// Checks a `classifier` of an element against its kind.
    void check_element_classifier(const std::string& kind, const std::string& classifier, Span at)
    {
        check_kind_classifier(kind, classifier, at, false);
    }
    /// Checks a `classifier` of a line against its kind.
    void check_line_classifier(const std::string& kind, const std::string& classifier, Span at)
    {
        check_kind_classifier(kind, classifier, at, true);
    }

    /// The warning for a kind that is neither built in nor a library's, with what was likely meant.
    /// Worked out once per kind: a misspelt kind is usually on many elements.
    const std::string& unknown_kind(const std::string& kind);
    [[nodiscard]] std::string unknown_kind_message(const std::string& kind) const;

    /// Warns when a `shape` gives a kind whose outline is its meaning (a decision's rhombus, a
    /// person's figure, a start's rounded ends) the outline of another such kind.
    /// A library kind's notation is its outline too: a `uml:state` is a rounded box, whose outline
    /// is its own family unless it is a person's, a decision's or a start's (`uml:actor`,
    /// `bpmn:gateway`, `uml:initial`).
    void check_shape(const std::string& kind, const std::string& shape, Span at);

    /// The outline a built-in library's kind is built on (`rounded` for `uml:state`), or none for
    /// any other kind; a library on disk only the host knows.
    [[nodiscard]] std::optional<std::string> library_kind_outline(std::string_view kind) const;

    /// A built-in library's kind as an element's kind comes down to it (`bpmn:lane`, also for
    /// `kind team = bpmn:lane`): its library, its id there and its manifest entry; nothing for any
    /// other kind.
    struct LibraryKind {
        std::string library;
        std::string alias;
        std::string id;
        const Json* entry = nullptr;
    };
    [[nodiscard]] std::optional<LibraryKind> library_kind(std::string_view kind) const;

    /// What the library kind of `owner` lets its elements own (`"owns": ["lane"]`), or nothing when
    /// they may own anything.
    struct Owns {
        LibraryKind kind;
        const Json* list;
    };
    /// Resolved once per kind and pass: every child of a pool asks about the same kind.
    [[nodiscard]] const Owns* owns_of(const Element& owner) const;
    /// Filled only by check_owned_kinds, after every kind is declared.
    mutable std::map<std::string, std::optional<Owns>, std::less<>> owns_by_kind_;

    /// Whether `owns` lets its element own `child`: the child's kind, or a kind of the same library
    /// it is built on, is listed.
    [[nodiscard]] bool owns_kind(const Owns& owns, const Element& child) const;

    /// The nearest element above `id` that may own `child` (a BPMN lane's pool), or nothing when
    /// only the model may.
    [[nodiscard]] const Element* allowed_owner(
        const std::optional<ElementId>& id, const Element& child) const;

    /// Whether `e` is declared somewhere inside `ancestor` (ids are dotted scope paths).
    [[nodiscard]] static bool inside(const Element& e, std::string_view ancestor)
    {
        return e.id != ancestor && is_within(e.id, ancestor);
    }

    /// The element of that id, or nullptr, also for no id.
    [[nodiscard]] const Element* model_element(const std::optional<ElementId>& id) const
    {
        return id ? result_.model.elements.find(*id) : nullptr;
    }

    /// A library kind that `owns` only some kinds (`"owns": ["lane"]`: a BPMN lane owns its child
    /// lanes, and lists its flow nodes without owning them). An element of another kind inside one
    /// is an error that shows the membership to write instead, `in <the owner>`; and an element
    /// `in` one gets a warning when the membership cannot be said in the library's terms: the group
    /// is not under the owner the element is declared directly in (a lane of another pool, of the
    /// pool around its sub-process, or at the top of the model), or the element is in two of one
    /// owner's groups (two lanes of one lane set) or in a group and the group it is part of.
    void check_owned_kinds();

    /// A kind's name picks that kind, so no element, line or scenario may take one, at any level of
    /// nesting; and a line's name picks the line, so it may not be an element's id either. Each
    /// clash is an error at the name (docs/decisions/a-kinds-name-is-not-an-id.md).
    void check_names_are_not_kinds(const NameSet& in_use);

    /// A block with a tag (alone, with a kind, or naming an item) whose tag nothing of its side has
    /// applies to nothing: say so, as for a kind nothing has, since an imported item's whole look
    /// hangs on its tag matching its block.
    void check_tag_blocks();

    /// Warns about kinds in style selectors that nothing could have: not built in, not a used
    /// library's, and on no element of the model.
    void check_selector_kinds(const NameSet& in_use);

    /// Warns about a selector's kind that is not built in, declared or on any element: a library's
    /// whose alias is not used, or a likely misspelling.
    void unknown_selector_kind(
        const std::string& kind, Span at, const std::vector<std::string>& kinds);

    /// Whether an element of `kind` is a port: of the built-in kind, or of a kind built on it.
    bool is_port(const std::string& kind);

    /// Whether an element of `kind` can contain other elements (dd::can_contain).
    bool can_contain(const std::string& kind);
    /// The kinds of the model on those the libraries know (fact_kind_bases), made again when the
    /// document has declared more.
    const KindTable& kind_table();
    /// What the built-in libraries know of their kinds, for resolving views. Made once.
    const KindBaseResolver& builtin_kind_bases();

    /// The `port http north` clause, which a child of kind port replaced: an error that shows the
    /// child, and the style block that gives it its side.
    void removed_port_clause(const Node& node, const std::vector<std::string>& scope);

    /// Declares a group, without what is in its braces, and returns its id; nothing when it is left
    /// out.
    [[nodiscard]] std::optional<GroupId> group_decl(const Node& node,
        const std::vector<std::string>& scope, const std::optional<GroupId>& parent);

    /// Whether a text reads as a multiplicity (`1`, `0..*`, `1, 3..5`), not a name.
    static bool reads_as_multiplicity(std::string_view t);

    /// An end clause's role and facts, into `end`. A fact said twice, and two that contradict each
    /// other (`composite shared`, `navigable not navigable`), get a message; the last one wins. So
    /// do an empty text, a fact cut short, a misspelt one and a role written after the facts.
    /// `facts` are the line's: one written after the end, on its line, says where it goes.
    void relationship_end(
        const Node& clause, RelationshipEnd& end, std::span<const FactSpec> facts = { });

    /// The end clauses that said an end's aggregation and its navigability, for messages.
    struct EndClauses {
        const Node* aggregation = nullptr;
        const Node* navigable = nullptr;
    };

    /// A line's end that contradicts what its kind presets (`-[uml:composes]-> … source shared`):
    /// the line's own fact wins, with a warning that points at the kind that says it.
    void check_against_preset(const Relationship& r, const EndClauses& source_clause,
        const EndClauses& target_clause, Span at);

    /// A line drawn with the drawio theme whose style blocks (ImportedLooks) set the arrowhead, or
    /// the fill that tells composite from shared, at an end saying its aggregation or navigability:
    /// the look wins, so the end's fact would not be drawn. A look that sets exactly what the
    /// line's ends draw (put_end_arrows) is fine; a synonym (`diamond` for `diamondThin`) or a
    /// kind's preset end is not compared, and is warned like any other.
    void check_style_over_ends(
        const Relationship& r, const EndClauses& source_clause, const EndClauses& target_clause);

    /// Lowers a line. False, with nothing done, when an end names a line not lowered yet (declared
    /// later in the file): the caller comes back to it. `last` is that last time, when what it
    /// waits for is reported instead.
    bool relationship(const Node& node, const std::vector<std::string>& scope, bool last = false);

    // ── Facts (lower_facts.cpp) ──

    /// What lowering knows of an item's facts: those its kind declares, and whether its kind comes
    /// down to a library lowering does not know, which may declare any (the host checks those).
    struct KnownFacts {
        std::vector<FactSpec> specs;
        bool unknown = false;
    };

    /// `alternate "AK1"` reads as a compartment's line to the parser, which knows no kinds. It is a
    /// fact clause instead, made a Fact node in place so the source map, the patcher and the checks
    /// see a fact, where the item's kind declares a fact of that name (a kind that also declares
    /// such a compartment is warned about), or has no compartment of that name and declares facts
    /// (the fact check then lists them) or comes down to a library lowering does not know (the host
    /// checks it). On a line, which has no compartments, it is a fact unless the line's facts are
    /// known, none is that name, and the name is a compartment's (compartment_word): that is the
    /// compartment's line written on a line, which says so.
    /// `known` gives the item's facts, asked for only when such a clause is written.
    template <class Known>
    void members_as_facts(const Node& decl, const std::string* kind, Known&& known)
    {
        const KnownFacts* facts = nullptr;
        const KindCompartments* compartments = nullptr;
        for (const auto& c : decl.children) {
            if (c.type != NodeType::Member || c.children.size() != 2
                || c.children[1].type != NodeType::String) {
                continue;
            }
            const Node& word = c.children[0];
            const std::string_view w = text(word);
            if (!facts) {
                facts = &known();
            }
            const bool declared = find_fact_spec(facts->specs, w) != nullptr;
            bool fact = false;
            if (!kind) {
                // A line has no compartments: only a compartment's word that is no fact of the line
                // is kept as the compartment's line, which says where it belongs.
                fact = declared || facts->unknown || !compartment_word(w);
            } else {
                if (!compartments) {
                    compartments = &kind_compartments_of(*kind);
                }
                // A kind of a library lowering does not know (a binding parsing without its host's
                // libraries) keeps the compartment's line: nothing says the kind declares that
                // fact.
                fact = declared
                    || (!compartments->has(w) && !facts->unknown && !facts->specs.empty());
            }
            if (!fact) {
                continue;
            }
            // The tree is this lowering's own (result_.tree): only the clause's node changes.
            Node& clause = const_cast<Node&>(c);
            Node name { NodeType::Name, word.from, word.to, { } };
            name.children.push_back(Node { NodeType::Identifier, word.from, word.to, { } });
            clause.type = NodeType::Fact;
            clause.children[0] = std::move(name);
        }
    }

    /// Whether `word` names a compartment of some kind lowering knows: a document's own kind's, or
    /// a kind's of a library it knows (known_manifest), or a reserved word that no fact may take
    /// (`attribute`, `method`). Gathered once.
    [[nodiscard]] bool compartment_word(std::string_view word);

    /// A kind from a library lowering does not know may declare any name: its facts are the host's.
    /// An alias no `import` names is not such a library: nothing declares its kinds (lowering
    /// warns).
    [[nodiscard]] bool unknown_library(std::span<const std::string> lineage) const;

    /// What lowering knows of the facts of an element of `kind` (as written), remembered per kind:
    /// a document has many items of a few kinds.
    const KnownFacts& element_known(const std::string& kind);

    /// The same for a line: by its kind, or for a plain line by its source's kind.
    const KnownFacts& line_known(const Relationship& r);

    /// The manifests lowering checks facts against (known_manifest).
    [[nodiscard]] library::LibraryLookup fact_library_lookup() const
    {
        return [this](std::string_view alias) { return known_manifest(alias); };
    }

    /// What the library kinds are built on, and whether they can contain elements: the options' for
    /// libraries on disk, else the built-in libraries'.
    [[nodiscard]] KindBaseResolver fact_kind_bases() const;

    /// A fact clause's value, added to the fact of its name (a fact written again takes one more
    /// value: `participant a participant b`). Element references are resolved later
    /// (resolve_facts), once the library says which facts name elements.
    void fact_clause(const Node& c, Facts& facts);

    /// An element or a relationship with fact clauses, whose facts resolve_facts finishes.
    struct PendingFacts {
        std::string id;
        bool relationship = false;
        bool has_fact_clause = false; // true: a fact clause; false: only `prop` clauses
        const Node* node;
        std::vector<std::string> scope;
    };

    /// Sets back the quoting of a fact whose counted value (problem.counted) was written quoted
    /// otherwise than its kind takes, so that it reads as written.
    void keep_written_quoting(const library::FactProblem& problem);

    /// A fact of one word or one text written both in quotes and without (`trigger "timer" trigger
    /// message`): each value is checked as written, not as its first clause is. The clauses quoted
    /// otherwise than the kind takes are reported here and go in `misquoted_`, which fact_problems
    /// counts as values the kind does not take; the fact itself becomes of the kind it takes, in
    /// `facts` (copied from the item's). True when it changed `facts`.
    bool misquoted_values(
        const PendingFacts& p, std::span<const FactSpec> specs, std::optional<Facts>& facts);

    /// What a fact's value quoted otherwise than its kind takes gets: as the library says it of a
    /// value written alone (library::fact_problems), but showing the spelling to write when the
    /// value is one the kind takes.
    static std::string misquoted_message(const FactSpec& spec, const std::string& value);

    /// The manifest of the library the document uses as `alias`: one the options give, or a
    /// built-in one; nullptr for another library on disk, which is the host's to check.
    [[nodiscard]] const Json* known_manifest(std::string_view alias) const;

    /// Resolves the facts that name elements, by the facts a known library's kind declares
    /// (known_manifest), and reports the facts and values the kinds do not declare (fact_problems).
    /// Facts of another library on disk stay as written: the host checks them.
    void resolve_facts();

    /// What a clause its kind does not declare as a fact more likely is: a look (`fill "#f00"`),
    /// which goes in a style rule, or a misspelt clause (`tech "Go"`). Nullopt for an unknown fact.
    std::optional<std::string> not_a_fact(
        std::string_view name, std::string_view value, const PendingFacts& p) const;

    /// What a word that ends its line after the head, where its kind has no such fact, should say:
    /// a label is a text in quotes, unless the item has one.
    std::string no_clause_message(std::string_view name, const PendingFacts& p) const;

    /// What a fact clause cut short (`loop` at the end of its line) should say.
    static std::string missing_value_message(std::string_view name, const FactSpec* spec);

    /// `prop "trigger" "timer"` where the kind declares `trigger`: a second spelling of the fact.
    void prop_as_fact(const Node& c, std::span<const FactSpec> specs);

    /// Whether a declaration has a fact clause (Fact) or only `prop` clauses (Prop), which
    /// resolve_facts looks at, or neither.
    static std::optional<NodeType> fact_or_prop(const Node& decl);

    /// Whether a library lowering knows declares any fact: else no `prop` can be one, and items
    /// with only `prop` clauses (every BPMN import's) are not looked at. Only the libraries the
    /// document uses are looked at: a kind inheriting facts from a dependency's kind misses the
    /// `prop` hint, which is only a hint.
    [[nodiscard]] bool known_libraries_declare_facts() const;

    // ── Lines (lower_model.cpp) ──

    /// Lowers the lines in the file's order; one that ends on a line declared after it waits for
    /// that line, and the model lists it where the file writes it.
    void lower_lines();

    /// Why a line that names the line `name` at an end is left out: `name` ends on it in turn, or
    /// was left out itself (its own error says why).
    [[nodiscard]] std::string line_not_lowered(const std::string& name, const Node& node) const;

    /// Puts the lines back in the order the file writes them, after lines declared before the line
    /// they end on were lowered after it.
    void lines_in_source_order();

    // ── Views (lower_views.cpp) ──

    void view_block(const Node& node);

    /// A view's hints seen so far that hold one value for their element or line, by kind (the
    /// variant's index) and element or line id.
    using HintsSaid = std::set<std::pair<std::size_t, std::string>>;
    /// Keys of HintsSaid that no hint's index can be: an element sized by `size`, or by
    /// `pin … at … size`, and pinned `first` or `last` by the latest such line.
    static constexpr std::size_t kSaidSizedBySize = std::variant_size_v<LayoutHint>;
    static constexpr std::size_t kSaidSizedByPin = kSaidSizedBySize + 1;
    static constexpr std::size_t kSaidPinnedFirst = kSaidSizedBySize + 2;
    static constexpr std::size_t kSaidPinnedLast = kSaidSizedBySize + 3;

    /// Warns at a view's `pin … at`, `size`, `rotate` or `layout of` for an element that one of the
    /// same keyword above already places, sizes, turns or flows: the last one wins, as for any
    /// clause that holds one value. A `size` and a `pin … at … size` for one element both size it,
    /// which is a warning too. A `route` for a line that one above already routes warns the same
    /// way. `said` holds the hints seen, by their kind and element or line.
    void check_repeated_hint(const LayoutHint& hint, const Node& item, HintsSaid& said);

    /// Warns about what a view that draws its scenario on the boxes does not draw: each message
    /// with an end the view does not draw, at all (`at` is the scenario's name after `of`), and
    /// each `connector` and `route`, since the view draws the messages, not the model's lines.
    void check_scenario_on_boxes(const std::string& view_id, const ViewSource& src, const Span& at);

    /// Warns about a `route` for a line the view draws as connectors: the line has no route of its
    /// own to bend.
    void check_routes_of_connectors(const View& view, const ViewSource& src);

    /// Warns about each `connector` the view cannot draw (a scenario's view draws no lines; another
    /// needs one end of the line in the view, and for a pair a line of its own between the ends),
    /// and about one label on lines that carry on at different elements.
    void check_connectors_drawn(const std::string& view_id, const ViewSource& src);
    /// Warns about an arrow written twice, and about one that draws again the line a note placed
    /// beside an element has to it.
    void check_arrows_said(const View& view, const ViewSource& src);
    /// Warns about each arrow that ends at an element the view does not draw.
    void check_arrows_drawn(const std::string& view_id, const ViewSource& src);

    /// A name in `include` or `exclude`: an element when one resolves, else a kind (built in, a
    /// used library's, or one an element has), as in a style block.
    std::optional<std::string> element_or_kind(
        const Node& node, const std::vector<std::string>& scope);

    /// Whether a selector's kind can pick anything: built in, a used library's, or some element's.
    [[nodiscard]] bool known_kind(const std::string& kind);

    /// `container tag "x"` or `tag "x"` in the statement that `word` starts (`include`, `align`). A
    /// kind nothing has is a warning, as in a style block, since the selector picks nothing.
    std::optional<std::string> kind_selector(
        const Node& node, const std::vector<std::string>& scope, std::string_view word);

    /// Whether the view's own selectors pick `e` (a kind or tag selector, or its id). A kind picks
    /// the kinds built on it, through the declared kinds and the built-in libraries (`bases`): the
    /// lowering has no other libraries, so a disk library's shape is matched by its own kind only.
    [[nodiscard]] bool selects(const std::vector<Selector>& selectors, const Element& e,
        const KindBaseResolver& bases) const;

    /// Warns about what a sequence view's `include` and `exclude` leave out or do not do: each
    /// participant a scenario's steps name that the view does not draw, since its steps are not
    /// drawn (one `exclude` drops, or one `include` does not pick), and an `include` whose names
    /// would have put the lifelines in another order, without an `order` (check_include_order).
    /// `at` is the scenario's name after `of`.
    void check_sequence_lists(
        const View& view, const Scenario& scenario, const ViewSource& src, const Node& at);

    /// Warns about an `include` that would have ordered the lifelines, in a view with no `order`:
    /// the names it lists used to come first, in its order, and now the lifelines come in the order
    /// the steps first name them (unhinted_lifelines). The warning shows the `order` that keeps the
    /// drawing.
    void check_include_order(
        const View& view, const Scenario& scenario, const ViewMembers& members, const Span& at);

    /// Warns about each closed element with children (a flowchart's predefined process) that no
    /// view draws inside: a view of everything draws it closed, so unless a view of it, or one that
    /// names or has a scenario step at something inside it (which opens it on what it names), draws
    /// inside it, its definition is drawn nowhere.
    void check_closed_definitions();

    /// Warns about a line between a loop (an element whose built-in library kind is drawn as a
    /// `looplimit`) and a step inside it: the flow from the begin limit into the body and from the
    /// body to the end limit is drawn already, so the line is drawn besides it.
    void check_lines_into_loops();

    /// Warns about each kind or tag in `include` that picks nothing in the view, or in `exclude`
    /// that takes nothing out of it
    /// (ViewResolver::idle_selectors). A kind nothing has is reported where it is read
    /// (kind_selector), and one of a library on disk may be built on another of its kinds, which
    /// only the library knows.
    void check_idle_selectors(const View& view, const ViewSource& src);

    /// Warns about each name, kind or tag in `include` that does nothing because of what `exclude`
    /// takes round what it picks (ViewResolver::covered_includes).
    void check_covered_includes(const View& view, const ViewSource& src);

    /// The elements a view of `scope` picks its selectors from (ViewResolver::selector_candidates):
    /// the scope's children, or for a view of everything every element not inside a closed one.
    /// Gathered once per lowering, after the model is read.
    const std::vector<const Element*>& scope_children(const std::optional<ElementId>& scope);

    /// Warns about a scoped view that can show nothing: its scope has no children and it names no
    /// element of its own.
    void check_scope_has_children(const View& view, const Node& scope_node);

    // ── Sequence views (lower_sequence.cpp) ──

    /// The steps in `body`, and where each is written in `written`.
    std::vector<SequenceItem> sequence_items(
        const Node& body, const std::vector<std::string>& scope, std::vector<StepSource>& written);

    /// The message for a step of a participant that a step above destroyed.
    static std::string destroyed_message(const ElementId& id)
    {
        return "\"" + id
            + "\" is destroyed above, so it takes no part after that: move this step above the "
              "destroy";
    }

    /// The messages a constraint or an ordering names, each noted so the scenario can check it
    /// names a message.
    std::vector<std::string> step_names(const Node& item);

    /// A message step: its ends (a participant, `lost`, `found`, or `[` and `]` for the scenario's
    /// frame), its arrow, `new` and its name. Nothing, with an error, when an end is wrong.
    std::optional<SequenceMessage> message(const Node& item, const std::vector<std::string>& scope);

    // ── Decorations, routes and hints (lower_views.cpp) ──

    std::pair<std::optional<double>, std::optional<double>> coord(const Node* node) const;

    /// `note customer "VIP"` reads as a note on customer and is a free note named customer: a
    /// decoration's name that is also an element's is a warning, which shows how to attach it.
    void named_after_element(
        const Node& item, const Decoration& d, const std::vector<std::string>& scope);

    std::optional<Decoration> decoration(const Node& item, const std::vector<std::string>& scope);
    /// Where the parts of a decoration or an arrow are written.
    DecorationSource decoration_source(const Node& item);
    /// A decoration's look, its `{ … }` checked against the keys its kind draws.
    void decoration_look(const Node& item, Decoration& d);
    /// `[name =] a -> b [{ look }]` in a view: the arrow, its ends read later by arrow_ends.
    Decoration view_arrow(const Node& item);
    /// Reads an arrow's ends into `d` once `view` holds every decoration the ends may name; false,
    /// with an error, when the arrow cannot be drawn.
    bool arrow_ends(
        const Node& item, Decoration& d, const View& view, const std::vector<std::string>& scope);
    /// One end of an arrow: a decoration of `view` by its name, else an element.
    std::optional<DecorationEnd> arrow_end(
        const Node& end, const View& view, const std::vector<std::string>& scope);
    /// Whether a decoration of `view` has the name `name`.
    static bool decoration_named(const View& view, std::string_view name)
    {
        return std::any_of(view.decorations.begin(), view.decorations.end(),
            [&](const Decoration& d) { return d.name == name; });
    }

    /// The participants a note or a ref names, as written, one blank between them.
    std::string participants_text(const Node& item) const;

    /// The lines a route by its ends finds, by their ends, in order: a line from its source, and a
    /// two-way line from its target too (a loop once). Built at the first route, once the model's
    /// lines are all lowered (views come after the model), so that each route is one lookup.
    const std::unordered_map<std::string, std::vector<RelationshipId>>& lines_by_ends();
    std::optional<std::unordered_map<std::string, std::vector<RelationshipId>>> lines_by_ends_;

    /// The name print would give `line` for a route (LineNamer::name_routed_lines), for a message
    /// to suggest: one per line, and no two lines the same.
    const std::string& suggested_name(const Relationship& line);
    std::optional<LineNamer> namer_; // keeps the names suggested, so no two are the same
    std::map<RelationshipId, std::string, std::less<>> suggested_;

    /// How many lines a route by the ends of `line` finds (from its source to its target): the
    /// cached form of LineNamer::lines_between.
    std::size_t lines_between(const Relationship& line);

    /// The relationship a `route` or a `connector` names: a relationship's name, or `a -> b` when
    /// no other line joins a and b (a `#n` after it is read only to report it); `ref` gets what
    /// names it. `statement` is how the messages write the statement before its line (`route`, or
    /// `connector "A"`).
    std::optional<RelationshipId> route_target(const Node& item,
        const std::vector<std::string>& scope, std::optional<RouteSource>& ref,
        const std::string& statement = "route");

    /// `layout of api direction right`: the way one container's children flow. It takes a direction
    /// and nothing else; a `spacing` is the view's, which the message says.
    std::optional<LayoutHint> container_layout(
        const Node& item, const std::vector<std::string>& scope);

    /// Warns at each `layout of x` that has no effect: in a view whose layout is not `layered`, the
    /// one that reads it; for the view's own scope, whose children are the view's top level; for an
    /// element the view does not draw; and for one the view draws nothing inside.
    void check_container_layouts(const std::string& view_id, const ViewSource& src);
    /// Warns about what the selectors of the view's `align` and `pin … first` or `last` lines leave
    /// without effect: one that picks nothing the view draws, an `align` left with one element, and
    /// a pin of an element that another line pins too, when a selector picks it in one of them.
    void check_hint_selectors(const std::string& view_id, const ViewSource& src);

    std::optional<LayoutHint> hint(const Node& item, const std::vector<std::string>& scope,
        std::optional<RouteSource>& route_ref);

    // ── State ──

    std::string_view src_;
    std::vector<std::uint32_t> line_starts_;
    ParseResult result_;
    std::vector<Pending> pending_;
    /// The names of the named lines (`enrol = a -> b`), which an end or an `on` may name.
    std::vector<std::string_view> line_names_; // sorted
    /// Whether a line of the document is declared by that name.
    [[nodiscard]] bool names_a_line(std::string_view name) const
    {
        return std::binary_search(line_names_.begin(), line_names_.end(), name);
    }
    /// Named lines still waiting when lines that end on each other are reported.
    std::set<std::string, std::less<>> waiting_lines_;
    /// Each element's `on` clauses, resolved once the lines are lowered.
    std::vector<PendingOn> pending_on_;
    ParseOptions options_; // a copy: `Lowering(source, {}).run()` passes a temporary
    OptionsForUses options_for_;
    /// Shared by the lowerings of one parse, made at the first import.
    std::shared_ptr<ImportContext> imports_;
    /// The files this text imports itself, and every file whose items are in the model.
    std::set<std::string, std::less<>> imported_here_;
    std::set<std::string, std::less<>> merged_;
    /// The `import` that brought each file in, for what is said about its items.
    std::map<std::string, Span, std::less<>> import_at_;
    /// An import here, or in a file it imports, could not be read or comes back round.
    bool unread_ = false;
    std::vector<PendingFacts> pending_facts_;
    /// What element_known and line_known found, by kind as written (a plain line's by its
    /// source's).
    std::map<std::string, KnownFacts, std::less<>> element_facts_, line_kind_facts_,
        source_kind_facts_;
    std::optional<std::set<std::string, std::less<>>> compartment_words_;
    std::map<std::string, KindCompartments, std::less<>> kind_compartments_;
    /// A `bpmn` prop of an element or a line: a retired one, a standard attribute (with or without
    /// `attr` in its key), or `bpmn.element`, with the declaration it is in and (for a retired key)
    /// its error where the kind has the fact.
    struct PendingBpmnProp {
        Span at;
        std::string key;
        std::string value;
        const Node* decl;
        std::string message;
        bool on_line = false;
    };
    std::vector<PendingBpmnProp> pending_bpmn_props_;
    /// Fact clauses reported as something else (not_a_fact): whether on a relationship, and the
    /// item's id and the fact's name joined by a line break.
    std::set<std::pair<bool, std::string>> not_facts_;
    /// The kinds the model's items are written with, once resolve_facts needs them (the model's
    /// elements no longer change there).
    std::optional<NameSet> kinds_in_use_;
    /// Whether a library the document uses declares facts (known_libraries_declare_facts).
    bool props_may_be_facts_ = false;
    /// Whether old_drawio_import has reported its error.
    bool old_import_reported_ = false;
    const NameSet& kinds_in_use();
    std::vector<PendingIn> pending_in_;
    /// The elements with lines in compartments, and where they are declared.
    std::vector<std::pair<ElementId, const Node*>> with_members_;
    std::vector<PendingCutShort> pending_cut_short_;
    /// The message names of the scenario being lowered, and the names its steps refer to.
    std::set<std::string, std::less<>> step_names_;
    // Names of messages refused with an error: a constraint on one gets no second error.
    std::set<std::string, std::less<>> refused_names_;
    std::vector<std::pair<std::string, Span>> step_refs_;
    // The participants a scenario's steps have named so far, and those destroyed, in step order.
    std::set<ElementId, std::less<>> seen_, destroyed_;
    // In a coregion's steps: its lifeline.
    std::optional<ElementId> coregion_on_;
    /// Scenarios, lowered once every element and relationship is in: their steps name elements.
    std::vector<Pending> scenarios_;
    /// Their ids, known from the start, so a reference to one says what it is.
    std::set<std::string, std::less<>>
        scenario_ids_; // ordered: the hint names the same one everywhere
    /// The source's tokens, lexed when a syntax error needs them.
    std::optional<std::vector<Lexeme>> tokens_;
    /// What views look up in the model, gathered again only when elements were added. The sets
    /// view into the elements' ids and kinds, so they are first gathered only after the last
    /// replacement of an element (resolving `in`, `on` and facts, in `run`): a replaced element
    /// frees its strings. Lowering never removes or renames an element.
    struct ModelIndex {
        std::size_t for_size = static_cast<std::size_t>(-1);
        std::unordered_set<std::string_view> parents; // ids of elements with children
        std::unordered_set<std::string_view> kinds; // kinds some element has
    };
    ModelIndex index_;
    /// For check_idle_selectors: each element's children, its ports and every element, gathered
    /// once the views are read (the model no longer changes).
    std::optional<std::unordered_map<std::string_view, std::vector<const Element*>>> children_;
    std::optional<PortsByOwner> ports_;
    std::vector<const Element*> all_elements_;
    std::optional<KindBaseResolver> kind_bases_; // builtin_kind_bases
    /// The document's style blocks folded per line, made for the first check_style_over_ends that
    /// needs them: every block is lowered before the lines.
    std::optional<ImportedLooks> imported_looks_;
    /// Where a name that can only be a library's is written with a dot (`-[nolib.x]->`), the old
    /// spelling: dotted_library_names reported it, and written reads it with a colon.
    std::set<std::uint32_t> dotted_library_names_;
    /// What is_port and can_contain found (kind_table), and the declared kinds it was made for.
    std::optional<KindTable> kind_table_;
    std::span<const KindDef> kind_table_for_;
    /// The elements left out as their parent can't contain them, by id, each with the 0-based line
    /// of its error: a reference to one, or into one, says so rather than that it is unknown.
    std::map<ElementId, std::size_t, std::less<>> left_out_;
    /// The label of each `connector` in the view being lowered, by its hint's index.
    std::map<std::size_t, Span> connector_labels_;
    /// What the view being lowered draws, worked out by the first check that needs it and reset
    /// once the view is done, so `view` is read only on that first call.
    std::optional<ViewMembers> view_members_;
    /// While a view's arrows' ends are read: its decorations other than arrows, by name (the first
    /// of each), pointing into the view's list.
    std::unordered_map<std::string_view, std::size_t> decoration_names_;
    [[nodiscard]] const ViewMembers& view_members(const View& view);
    const ModelIndex& index();
    bool theme_known_ = false; // the document's `theme` that counts is one lowering knows
    const Node* theme_clause_ = nullptr; // and the clause that says it
    /// Fact values written in quotes where the kind takes a word, or the other way round, among
    /// others written as it takes them: by relationship or not, owner, fact and value index.
    std::set<std::tuple<bool, std::string, std::string, std::size_t>, std::less<>> misquoted_;
    /// Suggestions already worked out, by the unknown word (see `unknown_element`).
    std::map<std::string, std::optional<std::string>, std::less<>> near_style_key_;
    std::map<std::string, std::optional<std::string>, std::less<>> near_element_;
    static constexpr std::size_t kMaxElementSuggestions = 100;
    /// The warnings for bare kinds that are neither built in nor declared, by kind (unknown_kind).
    std::map<std::string, std::string, std::less<>> unknown_kind_messages_;
    /// Built-in libraries' element kinds (`er:entity`) as checked, by kind: what the library lacks,
    /// or nothing (check_library_kind).
    std::map<std::string, std::optional<library::KindMiss>, std::less<>> library_kinds_;
    /// Unknown kinds, where they are written, reported after the model is lowered.
    std::vector<std::pair<Span, std::string>> unknown_kinds_;
    /// An element written `x = note`: where its kind is, its id, and its words when it has a label.
    /// Reported once what it is `on` is resolved, so the line it shows names the element by its id.
    struct RetiredNote {
        Span at;
        std::string id;
        std::optional<std::string> words;
    };
    std::vector<RetiredNote> retired_notes_;
    void report_retired_notes();
    /// Every element's id, and a nested element's own name, for `unknown_element`'s suggestions.
    std::vector<std::string> element_names_;
    std::size_t element_names_for_ = static_cast<std::size_t>(-1);
    /// The kinds or elements of `style` selectors, checked once the model is known.
    std::vector<const Node*> selector_kinds_;
    /// The kinds after `style relationship`, checked as relationship kinds once all are known.
    std::vector<const Node*> relationship_selector_kinds_;
    /// The kinds the rules of declared themes name, and what each rule styles.
    std::vector<std::pair<const Node*, StyleTarget>> theme_selector_kinds_;
    struct RuleShape {
        std::size_t rule; // index into model.styles, or model.kinds for kind_label_ats_
        std::string shape;
        Span at;
    };
    std::vector<RuleShape> rule_shapes_;
    struct RuleSide {
        std::size_t rule; // index into model.styles
        std::string value;
        Span at;
    };
    /// The `side` keys of rules that name an element or a kind.
    std::vector<RuleSide> rule_sides_;
    /// A key that places a shape's label (is_label_position) in a look of `name`, an element or a
    /// kind: the document's rules', its kinds' and its themes'. It does nothing on a port.
    struct LabelPosition {
        std::string name;
        std::string key;
        Span at;
    };
    std::vector<LabelPosition> label_positions_;
    /// Whether the style key says where a label goes.
    static bool is_label_position(std::string_view key)
    {
        return std::ranges::find(kLabelPositionKeys, key) != kLabelPositionKeys.end();
    }
    /// Warns about label_positions_ on ports, whose name is drawn beside them whatever their
    /// shape, once the model is read. `in_use` is the kinds elements are written with.
    void check_port_label_positions(const NameSet& in_use);
    /// The `labelAt` keys of the document's rules, checked against what each rule picks (a line
    /// takes start, middle or end, a port inside or outside) once the model is read.
    std::vector<RuleSide> rule_label_ats_;
    /// The `labelOffset`, `anchor` and `anchorOffset` keys (`value`) of the document's rules,
    /// checked against the item each rule names once the model is read.
    std::vector<RuleSide> rule_places_;
    /// The `labelAt` words of the document's kinds (`rule` indexes model.kinds), checked once every
    /// kind is declared, so a kind built on one declared after it is judged by its whole lineage.
    std::vector<RuleSide> kind_label_ats_;
    /// The `align` and `verticalAlign` keys (`value`) of the document's kinds, checked then too.
    std::vector<RuleSide> kind_aligns_;
};

} // namespace dd::dsl::lowering

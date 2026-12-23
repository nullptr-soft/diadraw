// The Document: one open diagram, its text and session, and the edits the apps make through it.

#include "host/document.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "ascii.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/format.hpp"
#include "diadraw/dsl/names.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/export/export.hpp"
#include "diadraw/io/bpmn.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "document_detail.hpp"
#include "host/diagram.hpp"
#include "host/field_editors.hpp"
#include "host/libraries.hpp"
#include "host/styles.hpp"

namespace dd::host {

namespace {

    using detail::add_library;
    using detail::AddLibrary;
    using detail::facts_text;
    using detail::optional_text;
    using detail::split_trimmed;
    using detail::trimmed;

    /// `1 error`, `2 errors`: a count and its noun, as the status line and the web app write it.
    std::string counted(std::size_t n, std::string_view noun)
    {
        std::string out = std::to_string(n) + " ";
        out += noun;
        if (n != 1) {
            out += 's';
        }
        return out;
    }

    /// The problems of a Facts field: a line without a value, and what the item's kind says of its
    /// facts.
    template <class Item>
    std::vector<editor::FieldProblem> facts_problems(std::string_view text, const Model& model,
        const Item& edited, const library::LibrarySet& set)
    {
        std::vector<editor::FieldProblem> out;
        for (const auto& line : split_trimmed(text, '\n')) {
            if (auto [name, value] = detail::fact_line(line); value.empty()) {
                const std::string fact(name);
                out.push_back({ "facts", "Give \"" + fact + "\" a value: " + fact + " value" });
            }
        }
        for (auto& p : library::edited_fact_problems(model, edited, set)) {
            out.push_back({ "facts", std::move(p.message) });
        }
        return out;
    }

    /// What an item's own style block says, as the Shape and Style fields show it: the `shape` key
    /// and the other keys as `k=v;…`.
    std::pair<std::string, std::string> own_look(const Model& model, std::string_view id)
    {
        auto own = host::own_style(model, id);
        if (!own) {
            return { };
        }
        const Style& style = model.styles[*own].style;
        Style rest;
        for (const auto& [k, v] : style) {
            if (k != "shape") {
                rest.set(k, v);
            }
        }
        const std::string* shape = style.find("shape");
        return { shape ? *shape : "", rest.empty() ? "" : dsl::print_style_text(rest) };
    }

    /// The own block the Shape and Style fields ask for: `shape` first, then the typed keys.
    Style wanted_look(std::string_view shape, std::string_view style)
    {
        Style out;
        if (std::string s = trimmed(shape); !s.empty()) {
            out.set("shape", s);
        }
        if (std::string s = trimmed(style); !s.empty()) {
            for (const auto& [k, v] : dsl::parse_style_text(s)) {
                out.set(k, v);
            }
        }
        return out;
    }

} // namespace

Result<Imported> import_file(const std::string& path, bool keep_drawio_properties)
{
    auto bytes = read_file(path);
    std::string name = path_utf8(utf8_path(path).filename());
    if (!bytes) {
        return Error { "Cannot read " + name };
    }
    auto format = io::detect_format(path, *bytes);
    if (!format) {
        return Error { "Cannot tell the format of " + name };
    }
    auto result = import_text(*bytes, *format, path, true, keep_drawio_properties);
    if (!result) {
        return result.error();
    }
    Imported out { print_imported(result->model), "" };
    std::size_t dropped = result->report.dropped.size();
    if (dropped || !result->report.notes.empty()) {
        out.report = "Imported " + name + ": " + std::to_string(dropped) + " item"
            + (dropped == 1 ? "" : "s") + " not carried over";
        if (!result->report.notes.empty()) {
            out.report += " · " + result->report.notes[0];
        }
    }
    return out;
}

std::optional<std::string> selected_line(const editor::Selection& selection)
{
    if (selection.relationships.size() != 1 || !selection.elements.empty()) {
        return std::nullopt;
    }
    return selection.relationships.front();
}

Document::Document(std::string text, std::string file)
    : session_(std::move(text),
          [file](const Model& model) { return resolve_for_model(model, file).set.renderer(); })
    , file_(std::move(file))
{
    // The facts of a library on disk are read and checked as a built-in library's.
    session_.set_parse_options([file = file_](const Model& model) {
        return library::parse_options(
            std::make_shared<const library::LibrarySet>(resolve_for_model(model, file).set));
    });
}

void Document::set_text(const std::string& text)
{
    typing_parse_.reset();
    if (text != session_.source()) {
        session_.set_source(text);
    }
}

Document::Refreshed Document::refresh()
{
    views_ = session_.model().views.keys();
    if (std::find(views_.begin(), views_.end(), view_) == views_.end()) {
        view_ = views_.empty() ? "" : views_.front();
    }
    Refreshed out;
    std::string first;
    std::size_t errors = 0;
    for (const auto& d : session_.parsed().diagnostics) {
        if (d.severity == dsl::Severity::Error && errors++ == 0) {
            first = "line " + std::to_string(d.line) + ": " + d.message;
        }
    }
    if (!view_.empty()) {
        if (auto r = session_.render(view_)) {
            if (!r->geometry.ignored_hints.empty() && errors == 0) {
                out.status = counted(r->geometry.ignored_hints.size(), "layout hint")
                    + " could not be honoured.";
            }
            out.render = std::move(*r);
        } else {
            out.status = "Layout failed: " + r.error().message;
            out.error = true;
        }
    }
    if (errors) {
        out.status = counted(errors, "error") + ", first on " + first
            + ". The diagram shows what could be read.";
        out.error = true;
    }
    return out;
}

Result<std::optional<Change>> Document::changed(
    Result<dsl::SourceUpdate> update, const std::string& before)
{
    if (!update) {
        return update.error();
    }
    if (update->source == before) {
        return std::optional<Change> { };
    }
    Change change;
    change.edits = update->edits;
    if (change.edits.empty()) {
        change.edits.push_back({ 0, static_cast<std::uint32_t>(before.size()), update->source });
    }
    std::sort(change.edits.begin(), change.edits.end(),
        [](const auto& a, const auto& b) { return a.from > b.from; });
    if (!update->minimal) {
        change.note = "Reformatted the file to apply that change";
    }
    change.renamed_lines = std::move(update->renamed_lines);
    return std::optional(std::move(change));
}

Result<std::optional<Change>> Document::drop(
    const std::string& element, const Box& box, bool freeform)
{
    std::string before = session_.source();
    auto r = session_.drop(view_, element, box, freeform);
    if (!r) {
        return r.error();
    }
    if (!*r) {
        return std::optional<Change> { };
    }
    return changed(std::move(**r), before);
}

Result<std::optional<Change>> Document::reparent(const std::string& element,
    const std::string& parent, const Box& box, bool freeform, std::string* moved)
{
    std::string before = session_.source();
    auto r = session_.reparent(view_, element,
        parent.empty() ? std::nullopt : std::optional<ElementId>(parent), box, freeform);
    if (!r) {
        return r.error();
    }
    if (!*r) {
        return std::optional<Change> { };
    }
    if (moved) {
        *moved = (*r)->id;
    }
    return changed(std::move((*r)->update), before);
}

Result<std::optional<Change>> Document::move(
    const std::vector<std::string>& elements, const Point& offset)
{
    std::string before = session_.source();
    auto r = session_.move(view_, elements, offset);
    if (!r) {
        return r.error();
    }
    if (!*r) {
        return std::optional<Change> { };
    }
    return changed(std::move(**r), before);
}

Result<std::optional<Change>> Document::move_decoration(std::size_t index, const Point& at)
{
    if (view_.empty()) {
        return std::optional<Change> { };
    }
    std::string before = session_.source();
    auto r = session_.move_decoration(view_, index, at);
    if (!r) {
        return r.error();
    }
    if (!*r) {
        return std::optional<Change> { };
    }
    return changed(std::move(**r), before);
}

Result<std::optional<Change>> Document::resize(const std::string& element, const Box& box)
{
    std::string before = session_.source();
    auto r = session_.resize(view_, element, box);
    if (!r) {
        return r.error();
    }
    if (!*r) {
        return std::optional<Change> { };
    }
    return changed(std::move(**r), before);
}

Result<std::optional<Change>> Document::fit(const std::vector<std::string>& elements)
{
    if (view_.empty() || elements.empty()) {
        return std::optional<Change> { };
    }
    std::string before = session_.source();
    auto r = session_.fit(view_, elements);
    if (!r) {
        return r.error();
    }
    if (!*r) {
        return std::optional<Change> { };
    }
    return changed(std::move(**r), before);
}

std::vector<editor::StyleSwatch> Document::style_swatches(const editor::Selection& selection) const
{
    if (view_.empty()) {
        return { };
    }
    auto swatches = editor::style_swatches(session_.model(), selection, session_.tag_looks(view_));
    // As `#rrggbb`, which every shell's colour helper reads; a colour that is not one is not drawn.
    for (auto& s : swatches) {
        for (std::string* colour : { &s.fill, &s.stroke, &s.text }) {
            *colour = normalized_color(*colour).value_or("");
        }
    }
    return swatches;
}

Result<std::optional<Change>> Document::set_style_tag(
    const editor::Selection& selection, const std::string& tag)
{
    if (view_.empty()) {
        return std::optional<Change> { };
    }
    std::string before = session_.source();
    auto r = session_.set_tag_look(view_, selection, tag);
    if (!r) {
        return r.error();
    }
    if (!*r) {
        return std::optional<Change> { };
    }
    return changed(std::move(**r), before);
}

Result<std::optional<Change>> Document::rotate(const std::string& element, double degrees)
{
    std::string before = session_.source();
    auto r = session_.rotate(view_, element, degrees);
    if (!r) {
        return r.error();
    }
    if (!*r) {
        return std::optional<Change> { };
    }
    return changed(std::move(**r), before);
}

Result<std::optional<Change>> Document::reroute(
    const std::string& relationship, const std::vector<Point>& points)
{
    std::string before = session_.source();
    auto r = session_.reroute(view_, relationship, points);
    if (!r) {
        return r.error();
    }
    if (!*r) {
        return std::optional<Change> { };
    }
    return changed(std::move(**r), before);
}

Result<std::optional<Change>> Document::set_connector(
    const std::string& relationship, std::optional<std::string> label)
{
    if (view_.empty()) {
        return Error { "Lines are drawn as connectors in a view; add a view first" };
    }
    if (!label && session_.model().relationships.contains(relationship)
        && !connector_label(relationship)) {
        return Error { "This line has no connectors in this view" };
    }
    std::string before = session_.source();
    // A label typed with spaces around it is the label without them.
    if (label) {
        *label = trimmed(*label);
    }
    auto r = session_.set_connector(view_, relationship, label);
    if (!r) {
        return r.error();
    }
    if (!*r) {
        return std::optional<Change> { };
    }
    return changed(std::move(**r), before);
}

std::optional<std::string> Document::connector_label(const std::string& relationship) const
{
    return editor::connector_label(session_.model(), view_, relationship);
}

std::string Document::suggested_connector_label(const std::string& relationship) const
{
    if (auto label = connector_label(relationship)) {
        return *label;
    }
    return editor::free_connector_label(session_.model(), view_);
}

Result<std::optional<Change>> Document::connect(
    const std::string& source, const std::string& target)
{
    std::string before = session_.source();
    return changed(session_.connect(source, target), before);
}

Result<std::optional<Change>> Document::reconnect(const std::string& relationship, editor::End end,
    const std::string& element, std::string* reconnected)
{
    // Dropping an end back on its own element keeps it as it was, port and all.
    if (const Relationship* r = session_.model().relationships.find(relationship)) {
        if ((end == editor::End::Source ? r->source : r->target).element == element) {
            return std::optional<Change> { };
        }
    }
    std::string before = session_.source();
    auto r = session_.reconnect(relationship, end, Endpoint { element });
    if (!r) {
        return r.error();
    }
    if (!*r) {
        return std::optional<Change> { };
    }
    if (reconnected) {
        *reconnected = (*r)->id;
    }
    return changed(std::move((*r)->update), before);
}

Result<std::optional<Change>> Document::rename(const std::string& element, const std::string& name)
{
    std::string before = session_.source();
    return changed(session_.apply(op::RenameElement { element, name }), before);
}

Result<std::optional<Change>> Document::relabel(
    const std::string& relationship, const std::optional<std::string>& label)
{
    std::string before = session_.source();
    return changed(session_.apply(op::SetRelationshipLabel { relationship, label }), before);
}

Result<std::optional<Change>> Document::remove(const editor::Selection& selection)
{
    std::string before = session_.source();
    auto r = session_.remove(selection, view_);
    if (!r) {
        return r.error();
    }
    if (!*r) {
        return std::optional<Change> { };
    }
    return changed(std::move(**r), before);
}

Result<std::optional<Change>> Document::add(
    const std::string& kind, std::string* created, const editor::Selection& selection)
{
    if (view_.empty()) {
        return std::optional<Change> { };
    }
    const View* view = session_.model().views.find(view_);
    const std::optional<ElementId> scope = view ? view->scope : std::nullopt;
    // A row (an ER attribute) goes into the selected table or row; anything else into the scope.
    const std::optional<ElementId> selected
        = selection.elements.size() == 1 ? std::optional(selection.elements.front()) : std::nullopt;
    auto parent = [&](const std::string& written, std::optional<bool> row = { }) {
        std::optional<ElementId> into = session_.row_parent(view_, written, selected, row);
        return into ? into : scope;
    };
    std::string before = session_.source();
    auto colon = kind.find(':');
    if (colon == std::string::npos) {
        auto r = session_.create(kind, parent(kind));
        if (!r) {
            return r.error();
        }
        if (created) {
            *created = r->first;
        }
        return changed(std::move(r->second), before);
    }
    // A built-in library's kind, under the alias the document uses for the library or a new `use`.
    std::string_view name = std::string_view(kind).substr(0, colon),
                     id = std::string_view(kind).substr(colon + 1);
    const AddLibrary* library = add_library(name);
    if (!library || !library::builtin_kind_ids(name).contains(id)) {
        return Error { "Unknown kind " + kind };
    }
    const Model& model = session_.parsed().model;
    std::vector<Operation> operations;
    std::optional<std::string> alias = library_alias(model, name);
    std::optional<bool> row; // whether it is drawn as a row, when the session cannot say yet
    if (!alias) {
        LibraryUse use = library::new_library_use(model, name);
        alias = use.alias;
        // Measured as the library draws it once used, in the selected table.
        if (const Json* bundle = selected ? library::builtin_bundle(name) : nullptr) {
            const library::LibrarySet set({ { use, std::make_shared<const Json>(*bundle) } });
            const LibraryArt art = set.renderer();
            Element added;
            added.kind = *alias + ':' + std::string(id);
            row = create_measure(default_theme(), art.shapes, art.kinds).outline(added) == "row";
        }
        operations.emplace_back(op::UseLibrary { std::move(use), std::nullopt });
    }
    const std::string written = *alias + ':' + std::string(id);
    const std::optional<ElementId> into = parent(written, row);
    // Named after the manifest's label, or not at all for a kind that hides its name (a UML
    // initial node's dot), as Session::create names a kind whose library the document uses.
    const auto named = library::builtin_kind_name(name, id);
    const std::string element_name
        = editor::new_element_name(editor::fresh_element_id(model, id, into),
            named ? named->label : std::string(id), named && named->hide_name);
    editor::Created c = editor::create_operation(model, written, into, element_name);
    operations.push_back(std::move(c.operation));
    auto update = session_.apply(operations.size() == 1
            ? std::move(operations.front())
            : Operation { op::Batch { std::move(operations) } });
    if (!update) {
        return update.error();
    }
    if (created) {
        *created = c.id;
    }
    return changed(std::move(*update), before);
}

Result<std::optional<Change>> Document::open_inside(const std::string& element, std::string* opened)
{
    const Model& declared = session_.parsed().model;
    if (!declared.elements.contains(element)) {
        return Error { "Element \"" + element + "\" not found" };
    }
    // The view on the canvas when it is one of the element already, else the first one.
    const View* current = declared.views.find(view_);
    const View* found = current && current->scope == element ? current : nullptr;
    for (const View& view : declared.views) {
        if (!found && view.scope == element) {
            found = &view;
        }
    }
    if (found) {
        view_ = found->id;
        if (opened) {
            *opened = view_;
        }
        return std::optional<Change> { };
    }
    // Views the document draws without writing them (`default`, a scenario's) are taken too.
    const Model drawn = with_default_view(declared);
    std::string base(last_name(element)), id = base;
    for (int n = 2; drawn.views.contains(id); ++n) {
        id = base + std::to_string(n);
    }
    auto op = editor::add_view_operation(declared, id, element);
    if (!op) {
        return op.error();
    }
    std::string before = session_.source();
    auto change = changed(session_.apply(*op), before);
    if (change && *change) {
        view_ = id;
        if (opened) {
            *opened = id;
        }
    }
    return change;
}

Result<std::optional<Change>> Document::add_port(const std::string& owner, std::string* created)
{
    if (!session_.model().elements.contains(owner)) {
        return Error { "Element \"" + owner + "\" not found" };
    }
    // Session::create refuses a port as the owner.
    std::string before = session_.source();
    auto r = session_.create("port", owner);
    if (!r) {
        return r.error();
    }
    if (created) {
        *created = r->first;
    }
    return changed(std::move(r->second), before);
}

Result<std::optional<Change>> Document::add_interface(
    const std::string& owner, bool provided, std::string* created)
{
    std::string before = session_.source();
    auto r = session_.add_interface(owner, provided);
    if (!r) {
        return r.error();
    }
    if (created) {
        *created = r->first;
    }
    return changed(std::move(r->second), before);
}

Result<std::optional<Change>> Document::join_interfaces(
    const std::string& dropped, const std::string& onto)
{
    std::string before = session_.source();
    return changed(session_.join_interfaces(view(), dropped, onto), before);
}

bool Document::is_interface_line(const std::string& relationship) const
{
    return session_.is_interface_line(relationship);
}

Result<std::optional<Change>> Document::switch_interface_line(const std::string& relationship)
{
    std::string before = session_.source();
    return changed(session_.switch_interface_line(relationship), before);
}

std::string Document::scenario() const
{
    const View* view = session_.model().views.find(view_);
    return view && view->scenario ? *view->scenario : std::string();
}

std::vector<editor::StepRow> Document::steps() const
{
    std::string id = scenario();
    return id.empty() ? std::vector<editor::StepRow>()
                      : editor::scenario_steps(session_.parsed().model, id);
}

std::vector<editor::StepTemplate> Document::step_templates() const
{
    std::string id = scenario();
    return id.empty() ? std::vector<editor::StepTemplate>()
                      : editor::step_templates(session_.parsed().model, id);
}

Result<std::optional<Change>> Document::edit_steps(editor::StepEdit edit,
    std::optional<std::size_t> row, const std::string& text, std::optional<std::size_t>* selected)
{
    if (selected) {
        *selected = row;
    }
    std::string id = scenario();
    if (id.empty()) {
        return Error { "This view draws no scenario" };
    }
    std::string before = session_.source();
    auto change = session_.edit_steps(id, edit, row, text);
    if (!change) {
        return change.error();
    }
    if (!*change) {
        return std::optional<Change>();
    }
    if (selected) {
        *selected = (*change)->row;
    }
    return changed(std::move((*change)->update), before);
}

Result<std::optional<Change>> Document::edit_steps_on_canvas(
    const editor::StepGesture& gesture, std::optional<std::size_t>* selected)
{
    if (selected) {
        selected->reset();
    }
    std::string id = scenario();
    if (id.empty()) {
        return Error { "This view draws no scenario" };
    }
    std::string before = session_.source();
    auto change = session_.edit_steps_on_canvas(id, gesture);
    if (!change) {
        return change.error();
    }
    if (!*change) {
        return std::optional<Change>();
    }
    if (selected) {
        *selected = (*change)->row;
    }
    return changed(std::move((*change)->update), before);
}

std::string Document::fresh_view() const { return editor::fresh_view_id(session_.model()); }

Result<std::optional<Change>> Document::add_view(const std::string& id_typed)
{
    std::string id(dd::trim(id_typed));
    const View* current = session_.model().views.find(view_);
    auto op = editor::add_view_operation(
        session_.parsed().model, id, current ? current->scope : std::nullopt);
    if (!op) {
        return op.error();
    }
    std::string before = session_.source();
    auto change = changed(session_.apply(*op), before);
    if (change && *change) {
        view_ = id;
    }
    return change;
}

std::string Document::fresh_scenario() const
{
    return editor::fresh_scenario_id(session_.parsed().model);
}

Result<std::optional<Change>> Document::add_scenario(const std::string& id_typed)
{
    std::string id(dd::trim(id_typed));
    std::optional<editor::ViewRender> current;
    if (!view_.empty()) {
        if (auto r = session_.render(view_)) {
            current = std::move(*r);
        }
    }
    auto op = editor::add_scenario_operation(
        session_.parsed().model, id, current ? &*current : nullptr);
    if (!op) {
        return op.error();
    }
    std::string before = session_.source();
    auto change = changed(session_.apply(*op), before);
    if (change && *change) {
        view_ = id;
    }
    return change;
}

Result<std::optional<Change>> Document::remove_view()
{
    auto op = editor::remove_view_operation(session_.parsed().model, view_);
    if (!op) {
        return op.error();
    }
    std::string before = session_.source();
    return changed(session_.apply(*op), before); // refresh() moves to the first view left
}

Result<std::optional<Change>> Document::rename_view(const std::string& to_typed)
{
    std::string to(dd::trim(to_typed));
    auto op = editor::rename_view_operation(session_.parsed().model, view_, to);
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return std::optional<Change> { };
    }
    std::string before = session_.source();
    auto change = changed(session_.apply(**op), before);
    if (change && *change) {
        view_ = to;
    }
    return change;
}

Result<std::optional<Change>> Document::clear()
{
    if (session_.source() == kEmptyText) {
        return std::optional<Change> { };
    }
    auto size = static_cast<std::uint32_t>(session_.source().size());
    session_.set_source(std::string(kEmptyText));
    Change change;
    change.edits.push_back({ 0, size, std::string(kEmptyText) });
    return std::optional(std::move(change));
}

Result<std::optional<Change>> Document::format(const dsl::FormatOptions& options)
{
    const std::string& before = session_.source(); // read only before set_source below
    std::string after = dsl::format_source(before, options);
    if (after == before) {
        return std::optional<Change> { };
    }
    // One edit over what differs, so the caret and the scroll position stay put elsewhere.
    Change change;
    change.edits = dsl::diff_edit(before, after);
    session_.set_source(std::move(after));
    return std::optional(std::move(change));
}

Result<std::optional<Change>> Document::rename_element(
    const std::string& element, const std::string& to_typed, std::string* renamed)
{
    if (renamed) {
        *renamed = element;
    }
    std::string before = session_.source();
    auto r = session_.rename_element(element, dd::trim(to_typed));
    if (!r) {
        return r.error();
    }
    if (!*r) {
        return std::optional<Change> { };
    }
    if (renamed) {
        *renamed = (*r)->id;
    }
    return changed(std::move((*r)->update), before);
}

std::optional<std::string> Document::element_at(std::size_t offset) const
{
    auto target = editor::rename_target(session_.parsed(), offset);
    if (!target || target->relationship) {
        return std::nullopt; // a line is renamed in its inspector
    }
    return target->element;
}

std::optional<std::string> Document::element_to_rename(
    const editor::Selection& selection, bool text_focused, std::size_t caret) const
{
    if (!text_focused && selection.elements.size() == 1 && selection.relationships.empty()) {
        return selection.elements.front();
    }
    return element_at(caret);
}

editor::Selection Document::follow_rename(
    editor::Selection selection, const std::string& from, const std::string& to) const
{
    for (auto& id : selection.elements) {
        if (is_within(id, from)) {
            id = to + id.substr(from.size());
        }
    }
    const auto& model = session_.model();
    std::erase_if(selection.relationships,
        [&](const std::string& id) { return !model.relationships.contains(id); });
    return selection;
}

Result<std::optional<Change>> Document::update(const ElementFields& typed, std::string* renamed)
{
    if (renamed) {
        *renamed = typed.id;
    }
    if (!session_.model().elements.contains(typed.id)) {
        return Error { "Element \"" + typed.id + "\" not found" };
    }
    // A new id first, so the other fields apply to the renamed element; as one change.
    std::string before = session_.source();
    ElementFields fields = typed;
    std::optional<Change> rename;
    if (const Element* e = session_.model().elements.find(typed.id);
        trimmed(typed.local_id) != dsl::local_name(*e)) {
        std::string was_name = e->name;
        std::string id;
        auto r = rename_element(typed.id, typed.local_id, &id);
        if (!r) {
            return r.error();
        }
        rename = std::move(*r);
        fields.id = id;
        if (renamed) {
            *renamed = id;
        }
        // A name left as it was shown follows the id when the text writes none.
        if (trimmed(fields.name) == was_name) {
            fields.name = session_.model().elements.find(id)->name;
        }
    }
    auto rest = update_fields(fields);
    if (!rename) {
        return rest;
    }
    if (!rest) {
        // The rename stands (the session holds it), so the shell must still apply it.
        rename->note = rest.error().message;
        return rename;
    }
    if (!*rest) {
        return rename;
    }
    // Both: one change from the text before the rename to the text now.
    Change both;
    both.edits = dsl::diff_edit(before, session_.source());
    both.note = rename->note ? rename->note : (*rest)->note;
    return std::optional(std::move(both));
}

Result<std::optional<Change>> Document::update_fields(const ElementFields& fields)
{
    const Element* existing = session_.model().elements.find(fields.id);
    if (!existing) {
        return Error { "Element \"" + fields.id + "\" not found" };
    }
    Element updated = apply_fields(*existing, fields, &session_.model());
    library::mark_element_facts(session_.model(), *existing, updated, libraries().set);
    // Outside a draw.io import the Shape and Style fields are the element's own style block: only
    // when one of them was edited, as for Shared styles below.
    std::optional<Style> look;
    if (!keeps_inline_look(existing->properties)) {
        updated.shape = existing->shape;
        updated.style = existing->style;
        auto [shape, style] = own_look(session_.model(), existing->id);
        if (trimmed(fields.shape) != shape || trimmed(fields.style) != style) {
            look = wanted_look(fields.shape, fields.style);
        }
    }
    // A kind's name is not an id: no kind may take an element's, a line's or a scenario's name.
    if (updated.kind != existing->kind) {
        if (auto clash = editor::kind_name_problem(session_.model(), updated.kind)) {
            return Error { std::move(*clash) };
        }
    }
    std::vector<Operation> ops;
    if (!(updated == *existing)) {
        ops.push_back(op::UpdateElement { updated });
    }
    // Shared styles: only when the field was edited, so a kind or tag change alone never touches
    // them.
    const KindBaseResolver bases = kind_bases(session_.art().kinds);
    if (fields.shared_styles != shared_styles(session_.model(), *existing, bases)) {
        auto styles
            = shared_styles_operation(session_.model(), updated, fields.shared_styles, bases);
        if (!styles) {
            return styles.error();
        }
        if (*styles) {
            ops.push_back(std::move(**styles));
        }
    }
    if (look) {
        // The own block after the others, so the indices it uses are the ones they leave; all in
        // one operation, so an edit is applied whole or not at all.
        Model after = session_.model();
        if (!ops.empty()) {
            auto applied = apply_operation(
                after, ops.size() == 1 ? ops[0] : Operation { op::Batch { ops } });
            if (!applied) {
                return applied.error();
            }
            after = std::move(applied->model);
        }
        auto own = own_style_operation(after, fields.id, *look);
        if (!own) {
            return own.error();
        }
        if (*own) {
            ops.push_back(std::move(**own));
        }
    }
    if (ops.empty()) {
        return std::optional<Change> { };
    }
    std::string before = session_.source();
    return changed(
        session_.apply(ops.size() == 1 ? ops[0] : Operation { op::Batch { std::move(ops) } }),
        before);
}

std::vector<editor::FieldProblem> Document::problems(const ElementFields& typed) const
{
    const Element* existing = session_.model().elements.find(typed.id);
    if (!existing) {
        return { };
    }
    Element edited = apply_fields(*existing, typed, &session_.model());
    // The Id apart, so its dry run is kept while only other fields change.
    std::string own = dsl::local_name(*existing);
    std::string local = trimmed(typed.local_id);
    auto out = editor::element_problems(
        session_.source(), session_.parsed(), edited, own, session_.art().kinds);
    if (local != own) {
        const std::string& source = session_.source();
        if (!id_check_ || id_check_->element != typed.id || id_check_->local_id != local
            || id_check_->source != source) {
            id_check_ = IdCheck { source, typed.id, local,
                editor::element_id_problem(source, session_.parsed(), typed.id, local) };
        }
        if (id_check_->problem) {
            out.insert(out.begin(), { "id", *id_check_->problem });
        }
    }
    // As update_fields: shared styles count only when the field was edited.
    const KindBaseResolver bases = kind_bases(session_.art().kinds);
    if (typed.shared_styles != shared_styles(session_.model(), *existing, bases)) {
        if (auto styles
            = shared_styles_operation(session_.model(), edited, typed.shared_styles, bases);
            !styles) {
            out.push_back({ "shared-styles", std::move(styles.error().message) });
        }
    }
    if (typed.facts != facts_text(existing->facts)) {
        auto facts = facts_problems(typed.facts, session_.model(), edited, libraries().set);
        out.insert(out.end(), std::make_move_iterator(facts.begin()),
            std::make_move_iterator(facts.end()));
    }
    return out;
}

std::vector<editor::FieldProblem> Document::problems(const RelationshipFields& typed) const
{
    const Relationship* existing = session_.model().relationships.find(typed.id);
    if (!existing) {
        return { };
    }
    Relationship edited = apply_fields(*existing, typed);
    auto out = editor::relationship_problems(session_.model(), edited, optional_text(typed.name));
    if (typed.facts != facts_text(existing->facts)) {
        auto facts = facts_problems(typed.facts, session_.model(), edited, libraries().set);
        out.insert(out.end(), std::make_move_iterator(facts.begin()),
            std::make_move_iterator(facts.end()));
    }
    return out;
}

Result<std::optional<Change>> Document::apply(const Operation& operation)
{
    std::string before = session_.source();
    return changed(session_.apply(operation), before);
}

Result<std::optional<Change>> Document::update(
    const RelationshipFields& fields, std::string* renamed)
{
    if (renamed) {
        *renamed = fields.id;
    }
    const Relationship* existing = session_.model().relationships.find(fields.id);
    if (!existing) {
        return Error { "Relationship \"" + fields.id + "\" not found" };
    }
    std::string arrow = trimmed(fields.arrow);
    if (arrow != "->" && arrow != "<->") {
        return Error { "The arrow is -> or <->, not \"" + arrow + "\"" };
    }
    std::string before = session_.source();
    Relationship updated = apply_fields(*existing, fields);
    // Outside a draw.io import the Style field is the line's own style block, which needs a name.
    std::optional<Style> look;
    std::string name = trimmed(fields.name);
    if (!keeps_inline_look(existing->properties)) {
        updated.style = existing->style;
        std::string shown = dsl::is_identifier(existing->id)
            ? own_look(session_.model(), existing->id).second
            : "";
        if (trimmed(fields.style) != shown) {
            look = wanted_look("", fields.style);
        }
        // A line with no name, and none typed, gets the name a route would give it (from its label,
        // else its ends). A name typed is checked as typed.
        if (look && !look->empty() && name.empty()) {
            if (dsl::is_identifier(existing->id)) {
                return Error {
                    "A styled line keeps its name: its look is the style block that names it"
                };
            }
            name = dsl::routed_line_name(
                session_.model(), *existing, dsl::taken_line_names(session_.model()));
        }
    }
    std::string id = fields.id;
    auto edit = editor::update_relationship_operation(
        session_.model(), updated, optional_text(name), &id);
    if (!edit) {
        return edit.error();
    }
    std::vector<Operation> ops;
    if (*edit) {
        ops.push_back(std::move(**edit));
    }
    if (look && look->empty()) {
        // Clearing the style goes first, so that the name it needed may go with it.
        auto own = own_style_operation(session_.model(), fields.id, *look);
        if (!own) {
            return own.error();
        }
        if (*own) {
            ops.insert(ops.begin(), std::move(**own));
        }
    } else if (look && dsl::is_identifier(id)) {
        Model after = session_.model();
        if (!ops.empty()) {
            auto applied = apply_operation(after, ops.front());
            if (!applied) {
                return applied.error();
            }
            after = std::move(applied->model);
        }
        auto own = own_style_operation(after, id, *look);
        if (!own) {
            return own.error();
        }
        if (*own) {
            ops.push_back(std::move(**own));
        }
    }
    if (ops.empty()) {
        if (renamed) {
            *renamed = id;
        }
        return std::optional<Change> { };
    }
    auto change = changed(
        session_.apply(ops.size() == 1 ? ops[0] : Operation { op::Batch { std::move(ops) } }),
        before);
    if (change && renamed) {
        *renamed = id;
    }
    return change;
}

std::optional<RelationshipFields> Document::relationship_fields(
    const std::string& relationship) const
{
    const Relationship* r = session_.model().relationships.find(relationship);
    if (!r) {
        return std::nullopt;
    }
    RelationshipFields f = fields_of(*r);
    if (!keeps_inline_look(r->properties)) {
        f.style = dsl::is_identifier(r->id) ? own_look(session_.model(), r->id).second : "";
    }
    const auto& set = libraries().set;
    f.facts_hint = library::facts_hint(
        library::relationship_fact_specs(session_.model(), *r, set.lookup(), set.kind_bases()));
    return f;
}

std::optional<ElementFields> Document::fields(const std::string& element) const
{
    const Element* e = session_.model().elements.find(element);
    if (!e) {
        return std::nullopt;
    }
    ElementFields f = fields_of(*e);
    if (!keeps_inline_look(e->properties)) {
        std::tie(f.shape, f.style) = own_look(session_.model(), e->id);
    }
    f.shared_styles = shared_styles(session_.model(), *e, kind_bases(session_.art().kinds));
    const auto& set = libraries().set;
    f.facts_hint = library::facts_hint(library::element_fact_specs(
        session_.model().kinds, e->written_kind(), set.lookup(), set.kind_bases()));
    for (auto& found : library::element_fact_choices(session_.model(), *e, set)) {
        FactPicker& picker = f.fact_pickers.emplace_back();
        picker.fact = std::move(found.fact);
        picker.description = std::move(found.description);
        picker.choices.reserve(found.elements.size() + 1);
        picker.choices.push_back({ "", "(none)", "" });
        for (auto& option : found.elements) {
            picker.choices.push_back({ std::move(option.id), std::move(option.label), "" });
        }
    }
    f.port = session_.is_port(e->id);
    // A bodyFill the element already has stays in view, so it can be seen and cleared.
    f.body = session_.takes_body_fill(e->id) || style_value(f.style, "bodyFill").has_value();
    return f;
}

const Document::Libraries& Document::libraries() const
{
    std::string key = library_uses_key(session_.model().libraries);
    if (!libraries_ || libraries_->key != key) {
        auto set = resolve_for_file(
            session_.model().libraries.value_or(std::vector<LibraryUse> { }), file_)
                       .set;
        FieldChoices choices = library_choices(set);
        libraries_.emplace(
            Libraries { std::move(key), std::move(set), std::move(choices), std::nullopt });
    }
    return *libraries_;
}

complete::Result Document::complete(std::string_view text, std::size_t caret) const
{
    libraries(); // resolved for the document's `use` lines
    Libraries& libs = *libraries_;
    if (!libs.completion) {
        auto available = complete::builtin_available();
        for (const auto& [name, versions] : list_cache(cache_dir())) {
            if (std::ranges::none_of(available, [&](const auto& a) { return a.name == name; })) {
                available.push_back({ name, versions[0], std::nullopt });
            }
        }
        libs.completion.emplace(libs.set, std::move(available));
    }
    // The text view is a keystroke or so ahead of the document while the person types: its parse
    // is read up to the first change. A new line typed before the document has it is parsed once,
    // and the rest of that line reads that parse.
    const complete::Libraries* completion_libs = &*libs.completion;
    if (auto r = complete::complete_reading(
            text, caret, session_.parsed(), session_.source(), completion_libs)) {
        return std::move(*r);
    }
    if (typing_parse_) {
        if (auto r = complete::complete_reading(
                text, caret, typing_parse_->parsed, typing_parse_->text, completion_libs)) {
            return std::move(*r);
        }
    }
    typing_parse_.emplace(TypingParse { std::string(text), dsl::parse(text) });
    return complete::complete(text, caret, typing_parse_->parsed, completion_libs);
}

const std::vector<Choice>& Document::notations() const { return libraries().choices.notations; }

FieldChoices Document::choices() const
{
    FieldChoices out = libraries().choices;
    add_model_choices(out, session_.model());
    return out;
}

std::optional<LayoutHint> Document::preview_drop(
    const std::string& element, const Box& box, bool freeform)
{
    auto r = session_.drop_hint(view_, element, box, freeform);
    return r ? *r : std::nullopt;
}

std::string Document::name_of(const std::string& element) const
{
    const Element* e = session_.model().elements.find(element);
    return e ? e->name : element;
}

std::string Document::label_of(const std::string& relationship) const
{
    const Relationship* r = session_.model().relationships.find(relationship);
    return r && r->label ? *r->label : "";
}

std::optional<dsl::Span> Document::declaration_of(const std::string& element) const
{
    const auto& elements = session_.parsed().source_map.elements;
    auto it = elements.find(element);
    if (it == elements.end()) {
        return std::nullopt;
    }
    return it->second.name;
}

std::optional<dsl::Span> Document::revealed(const editor::Selection& selection) const
{
    if (selection.elements.size() == 1) {
        return declaration_of(selection.elements[0]);
    }
    if (!selection.elements.empty()) {
        return std::nullopt;
    }
    if (selection.groups.empty() && selection.decorations.size() == 1) {
        const auto& views = session_.parsed().source_map.views;
        auto v = views.find(view_);
        if (v == views.end() || selection.decorations[0] >= v->second.decorations.size()) {
            return std::nullopt;
        }
        return v->second.decorations[selection.decorations[0]];
    }
    if (selection.groups.size() != 1) {
        return std::nullopt;
    }
    const auto& groups = session_.parsed().source_map.groups;
    auto it = groups.find(selection.groups[0]);
    if (it == groups.end() || it->second.body.from < it->second.decl.from) {
        return std::nullopt;
    }
    // The head, up to the body's brace, without the blanks before it.
    const std::string& text = session_.source();
    std::uint32_t to = it->second.body.from;
    while (to > it->second.decl.from && (text[to - 1] == ' ' || text[to - 1] == '\t')) {
        --to;
    }
    return dsl::Span { it->second.decl.from, to };
}

void Document::attach(canvas::Canvas& canvas)
{
    canvas.callbacks.preview_drop = [this](const std::string& id, const Box& box, bool freeform) {
        return preview_drop(id, box, freeform);
    };
    canvas.callbacks.name_of = [this](const std::string& id) { return name_of(id); };
    canvas.callbacks.label_of = [this](const std::string& id) { return label_of(id); };
}

Result<std::string> Document::svg()
{
    if (view_.empty()) {
        return Error { "There is no view to export" };
    }
    return session_.export_svg(view_);
}

Result<std::string> Document::png()
{
    auto s = svg();
    if (!s) {
        return s.error();
    }
    auto rasterizer = exporting::make_rasterizer();
    if (!rasterizer) {
        return Error { "PNG export is not available in this build" };
    }
    return rasterizer->png(*s, { 2, std::nullopt });
}

Result<std::string> Document::pdf()
{
    auto s = svg();
    if (!s) {
        return s.error();
    }
    auto writer = exporting::make_pdf_writer();
    if (!writer) {
        return Error { "PDF export is not available in this build" };
    }
    return writer->pdf(*s);
}

namespace {

    std::vector<io::DrawioPage> pages(
        editor::Session& session, const std::vector<std::string>& views, const std::string& current)
    {
        std::vector<io::DrawioPage> out;
        for (const auto& id : views) {
            // The export writes the model's elements and lines: a notation that draws others
            // (Chen's diamonds) is written in the library's own drawing.
            const View* view = session.model().views.find(id);
            const bool own_drawing = view && notation_redraws(session.art(), view->notation);
            auto r = session.render(id, !own_drawing);
            if (r) {
                out.push_back({ id, std::move(r->geometry.nodes), std::move(r->geometry.edges),
                    std::move(r->geometry.lanes), own_drawing, std::move(r->geometry.sequence) });
            }
        }
        if (!current.empty()) {
            (void)session.render(current); // the canvas's view stays the last laid out
        }
        return out;
    }

} // namespace

std::string Document::drawio()
{
    return io::export_drawio(session_.model(), pages(session_, views_, view_), session_.art());
}
std::string Document::bpmn()
{
    return io::export_bpmn(session_.model(), pages(session_, views_, view_));
}

} // namespace dd::host

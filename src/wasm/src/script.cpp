// embind bindings for the gesture scripts' interpreter (diadraw/canvas/script.hpp): `ScriptRun`
// runs a script against a shell written in JavaScript, one step at a time, so the web app can
// draw between steps. Only the web app's test build calls it, but it is in every build of the
// module: 32 KB of the 7.8 MB .wasm file (0.4 %), which a second module is not worth.
//
// The shell is a JavaScript object with ScriptShell's methods in camelCase (`centerOf`,
// `pressStepButton`, …). Points cross as `{x, y}`, or null for none; modifiers as
// `{shift, snap, toggle}`; a selection as `{elements, relationships}`; fold markers as
// `{line, folded}`; field problems as `{field, message}`; step rows as `{depth, text}`. Unlike
// bindings.cpp's calls these cross as JavaScript objects, since the shell is called back so
// often. A number out of range is clamped, a list too long to be real reads as empty, and a value
// of the wrong type reads as none.

#include <emscripten/bind.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "diadraw/canvas/script.hpp"

namespace {

using dd::Point;
using dd::canvas::FoldMarker;
using dd::canvas::Modifiers;
using emscripten::val;

/// Whether a JavaScript value is `null` or `undefined`.
[[nodiscard]] bool absent(const val& v) { return v.isNull() || v.isUndefined(); }

/// A number the shell returned; 0 for anything that is not a finite number.
[[nodiscard]] double number(const val& v)
{
    if (!v.isNumber()) {
        return 0;
    }
    const double d = v.as<double>();
    return std::isfinite(d) ? d : 0;
}

/// A whole number the shell returned, in [lo, hi] (an infinity clamped, anything else not a
/// number read as lo): casting a double out of range is undefined.
[[nodiscard]] int whole(const val& v, int lo, int hi)
{
    const double d = v.isNumber() ? v.as<double>() : std::nan("");
    if (std::isnan(d)) {
        return lo;
    }
    return static_cast<int>(
        std::clamp(std::trunc(d), static_cast<double>(lo), static_cast<double>(hi)));
}

/// The most items a list from the shell may have.
constexpr std::size_t kMaxItems = std::size_t { 1 } << 16;

/// How deep a step row may be: the log indents it by twice this.
constexpr int kMaxDepth = 64;

/// A JavaScript string, or empty text for anything else.
[[nodiscard]] std::string string_of(const val& v)
{
    return v.isString() ? v.as<std::string>() : std::string();
}

/// Whether a JavaScript value is `true` itself.
[[nodiscard]] bool truth(const val& v) { return v.isTrue(); }

/// A point from a JavaScript object with `x` and `y`, or nothing for none.
[[nodiscard]] std::optional<Point> point(const val& v)
{
    if (absent(v)) {
        return std::nullopt;
    }
    return Point { number(v["x"]), number(v["y"]) };
}

/// A point for JavaScript.
[[nodiscard]] val js(Point p)
{
    val out = val::object();
    out.set("x", p.x);
    out.set("y", p.y);
    return out;
}

/// The modifier keys for JavaScript.
[[nodiscard]] val js(Modifiers m)
{
    val out = val::object();
    out.set("shift", m.shift);
    out.set("snap", m.snap);
    out.set("toggle", m.toggle);
    return out;
}

/// The items of a JavaScript array (none when it is not one), each read by `read`.
template <typename Read> [[nodiscard]] auto items(const val& array, Read read)
{
    std::vector<decltype(read(array))> out;
    if (!array.isArray()) {
        return out;
    }
    const auto n = array["length"].as<std::size_t>();
    // A shell answers with a handful of items: a longer array is a broken shell, read as none
    // (reserving for it would throw through the binding).
    if (n > kMaxItems) {
        return out;
    }
    out.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        out.push_back(read(array[i]));
    }
    return out;
}

/// A JavaScript array of strings.
[[nodiscard]] std::vector<std::string> strings(const val& array) { return items(array, string_of); }

/// A ScriptShell whose every call goes to a JavaScript object.
class JsScriptShell final : public dd::canvas::ScriptShell {
public:
    /// `shell` is the app's object with a method for each of ScriptShell's.
    explicit JsScriptShell(val shell)
        : js_(std::move(shell))
    {
    }

    std::optional<Point> center_of(const std::string& element) override
    {
        return point(call("centerOf", element));
    }
    std::optional<Point> label_point(const std::string& relationship) override
    {
        return point(call("labelPoint", relationship));
    }
    std::optional<Point> decoration_point(std::size_t index) override
    {
        return point(call("decorationPoint", static_cast<double>(index)));
    }
    std::optional<Point> group_point(const std::string& group) override
    {
        return point(call("groupPoint", group));
    }
    std::optional<Point> handle_point() override { return point(call("handlePoint")); }
    std::optional<Point> end_point(dd::editor::End end) override
    {
        return point(
            call("endPoint", std::string(end == dd::editor::End::Source ? "source" : "target")));
    }
    std::vector<Point> resize_points() override
    {
        return items(
            call("resizePoints"), [](const val& p) { return point(p).value_or(Point { }); });
    }
    std::optional<Point> rotate_point() override { return point(call("rotatePoint")); }
    Point to_view(double x, double y) override
    {
        return point(call("toView", x, y)).value_or(Point { });
    }
    double units_per_pixel() override
    {
        const double units = number(call("unitsPerPixel"));
        return units > 0 ? units : 1;
    }
    dd::editor::Selection selection() override
    {
        const val s = call("selection");
        if (absent(s)) {
            return { };
        }
        dd::editor::Selection out { .elements = strings(s["elements"]),
            .relationships = strings(s["relationships"]) };
        if (!absent(s["groups"])) {
            out.groups = strings(s["groups"]);
        }
        if (!absent(s["decorations"])) {
            out.decorations = items(s["decorations"], [](const val& i) {
                // Kept within what converts (NaN is 0).
                return static_cast<std::size_t>(std::max(0.0, std::min(number(i), 4294967295.0)));
            });
        }
        return out;
    }
    void clear_selection() override { call("clearSelection"); }
    std::optional<Point> step_point(std::size_t line) override
    {
        return point(call("stepPoint", static_cast<double>(line)));
    }
    std::optional<Point> lifeline_point(const std::string& element, std::size_t gap) override
    {
        return point(call("lifelinePoint", element, static_cast<double>(gap)));
    }

    std::vector<std::string> views() override { return strings(call("views")); }
    std::string current_view() override { return string_of(call("currentView")); }
    void choose_view(const std::string& id) override { call("chooseView", id); }

    void press(Point at, int clicks, Modifiers modifiers) override
    {
        call("press", js(at), clicks, js(modifiers));
    }
    void drag_to(Point at, Modifiers modifiers) override { call("dragTo", js(at), js(modifiers)); }
    void release(Point at, Modifiers modifiers) override { call("release", js(at), js(modifiers)); }
    bool commit_editing(const std::string& value) override
    {
        return truth(call("commitEditing", value));
    }
    void select_all() override { call("selectAll"); }
    void delete_selection() override { call("deleteSelection"); }
    void set_grid(double step) override { call("setGrid", step); }
    void set_guides(bool on) override { call("setGuides", on); }

    void undo() override { call("undo"); }
    void redo() override { call("redo"); }
    bool add_element(const std::string& kind) override { return truth(call("addElement", kind)); }
    bool add_port(const std::string& element) override { return truth(call("addPort", element)); }
    bool remove_from_view(const std::string& element) override
    {
        return truth(call("removeFromView", element));
    }
    bool group_selection() override { return truth(call("groupSelection")); }
    bool ungroup_selection() override { return truth(call("ungroupSelection")); }
    bool layer(const std::string& command, const std::string& tag) override
    {
        return truth(call("layer", command, tag));
    }
    bool reorder_selection(const std::string& way) override
    {
        return truth(call("reorderSelection", way));
    }
    bool add_interface(const std::string& element, bool provided) override
    {
        return truth(call("addInterface", element, provided));
    }
    bool switch_interface_line(const std::string& relationship) override
    {
        return truth(call("switchInterfaceLine", relationship));
    }
    std::string suggested_connector_label(const std::string& relationship) override
    {
        return string_of(call("suggestedConnectorLabel", relationship));
    }
    void set_connector(
        const std::string& relationship, const std::optional<std::string>& label) override
    {
        call("setConnector", relationship, label ? val(*label) : val::null());
    }
    void open_inside(const std::string& element) override { call("openInside", element); }
    void new_view(const std::string& name) override { call("newView", name); }
    void new_scenario(const std::string& name) override { call("newScenario", name); }
    void rename_view(const std::string& name) override { call("renameView", name); }
    void remove_view() override { call("removeView"); }
    bool move_view(const std::string& way) override { return truth(call("moveView", way)); }
    bool set_scenario_title(const std::string& title) override
    {
        return truth(call("setScenarioTitle", title));
    }
    bool remove_scenario() override { return truth(call("removeScenario")); }
    bool remove_theme() override { return truth(call("removeTheme")); }
    bool add_kind(const std::string& name, const std::string& base) override
    {
        return truth(call("addKind", name, base));
    }
    bool remove_kind(const std::string& name) override { return truth(call("removeKind", name)); }
    bool add_import(const std::string& name) override { return truth(call("addImport", name)); }
    bool remove_import(const std::string& name) override
    {
        return truth(call("removeImport", name));
    }
    void clear_canvas() override { call("clearCanvas"); }
    void remove_import_properties() override { call("removeImportProperties"); }
    std::optional<std::string> element_at_caret() override
    {
        return optional_text(call("elementAtCaret"));
    }
    std::optional<std::string> selected_element_to_rename() override
    {
        return optional_text(call("selectedElementToRename"));
    }
    void rename_element(const std::string& element, const std::string& name) override
    {
        call("renameElement", element, name);
    }
    void format_text() override { call("formatText"); }
    bool set_indent(int size) override { return truth(call("setIndent", size)); }
    bool set_wrap(const std::string& choice) override { return truth(call("setWrap", choice)); }
    void set_group(bool group) override { call("setGroup", group); }

    bool type_line(const std::string& line) override { return truth(call("typeLine", line)); }
    void place_caret(int line, int column) override { call("placeCaret", line, column); }
    bool type_keys(const std::string& text) override { return truth(call("typeKeys", text)); }
    bool press_text_key(const std::string& key) override
    {
        return truth(call("pressTextKey", key));
    }
    dd::canvas::CompletionList completions() override
    {
        const val list = call("completions");
        if (absent(list)) {
            return { };
        }
        return { .labels = strings(list["labels"]),
            .selected = static_cast<std::size_t>(
                whole(list["selected"], 0, std::numeric_limits<int>::max() - 1)) };
    }
    std::vector<FoldMarker> folds() override
    {
        return items(call("folds"), [](const val& f) {
            return FoldMarker { .line = whole(f["line"], 0, std::numeric_limits<int>::max() - 1),
                .folded = truth(f["folded"]) };
        });
    }
    bool toggle_fold(int line) override { return truth(call("toggleFold", line)); }

    bool inspecting() override { return truth(call("inspecting")); }
    bool set_inspector_field(const std::string& field, const std::string& value) override
    {
        return truth(call("setInspectorField", field, value));
    }
    bool type_inspector_field(const std::string& field, const std::string& value) override
    {
        return truth(call("typeInspectorField", field, value));
    }
    std::vector<dd::editor::FieldProblem> invalid_fields() override
    {
        return items(call("invalidFields"), [](const val& p) {
            return dd::editor::FieldProblem { .field = string_of(p["field"]),
                .message = string_of(p["message"]) };
        });
    }
    bool click_swatch(const std::string& tag) override { return truth(call("clickSwatch", tag)); }
    bool set_style_field(const std::string& field, const std::string& value) override
    {
        return truth(call("setStyleField", field, value));
    }

    std::vector<dd::editor::StepRow> step_rows() override
    {
        return items(call("stepRows"), [](const val& r) {
            return dd::editor::StepRow { .depth = whole(r["depth"], 0, kMaxDepth),
                .text = string_of(r["text"]) };
        });
    }
    std::optional<std::size_t> selected_step() override
    {
        const val row = call("selectedStep");
        if (!row.isNumber()) {
            return std::nullopt;
        }
        const double at = row.as<double>();
        // Written so that NaN, which fails every comparison, is none too.
        if (!(at >= 0 && at <= static_cast<double>(std::numeric_limits<std::uint32_t>::max()))) {
            return std::nullopt;
        }
        return static_cast<std::size_t>(at);
    }
    std::string step_error() override { return string_of(call("stepError")); }
    bool add_step(const std::string& label) override { return truth(call("addStep", label)); }
    void select_step(std::size_t row) override { call("selectStep", static_cast<double>(row)); }
    bool type_step(std::size_t row, const std::string& value) override
    {
        return truth(call("typeStep", static_cast<double>(row), value));
    }
    bool press_step_button(const std::string& button) override
    {
        return truth(call("pressStepButton", button));
    }

    void toggle_text_pane() override { call("toggleTextPane"); }
    void toggle_properties_panel() override { call("togglePropertiesPanel"); }
    bool text_pane_shown() override { return truth(call("textPaneShown")); }
    bool properties_panel_shown() override { return truth(call("propertiesPanelShown")); }
    bool panel_checks_agree() override { return truth(call("panelChecksAgree")); }

    std::string text() override { return string_of(call("text")); }
    std::string status() override { return string_of(call("status")); }

private:
    /// Calls a method of the app's object.
    template <typename... Args> val call(const char* method, Args&&... args)
    {
        return js_.call<val>(method, std::forward<Args>(args)...);
    }

    /// A JavaScript string, or nothing for anything else.
    [[nodiscard]] static std::optional<std::string> optional_text(const val& v)
    {
        if (!v.isString()) {
            return std::nullopt;
        }
        return v.as<std::string>();
    }

    val js_;
};

/// A script run against a JavaScript shell, one step at a time.
class Script {
public:
    Script(const Script&) = delete;
    Script& operator=(const Script&) = delete;
    /// A run in the app's `shell`.
    explicit Script(val shell)
        : shell_(std::move(shell))
        , run_(shell_)
    {
    }
    /// Runs one line of the script.
    void step(const std::string& line) { run_.step(line); }
    /// The log of the whole run.
    std::string finish() { return run_.finish(); }

private:
    JsScriptShell shell_;
    dd::canvas::ScriptRun run_;
};

} // namespace

EMSCRIPTEN_BINDINGS(diadraw_script)
{
    emscripten::class_<Script>("Script")
        .constructor<val>()
        .function("step", &Script::step)
        .function("finish", &Script::finish);
}

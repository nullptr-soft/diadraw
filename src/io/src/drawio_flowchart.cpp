#include "drawio_flowchart.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include "diadraw/base/text.hpp"

namespace dd::io::drawio_flowchart {

namespace {

    using drawio::value_of;

    /// Whether a style's key is on (`1`).
    bool is_on(const Values& style, std::string_view key)
    {
        const std::string* v = value_of(style, key);
        return v && *v == "1";
    }

    /// The shape a vertex names: its `shape` key, else a bare name draw.io reads as one.
    std::string_view shape_of(const Vertex& v)
    {
        if (const std::string* s = value_of(v.style, "shape")) {
            return *s;
        }
        for (std::string_view n : { "rhombus", "hexagon", "parallelogram" }) {
            if (std::find(v.names.begin(), v.names.end(), n) != v.names.end()) {
                return n;
            }
        }
        return { };
    }

    constexpr std::string_view kStencil = "mxgraph.flowchart.";

    struct Entry {
        std::string_view stencil;
        std::string_view kind;
        bool library;
    };

    /// The stencils of draw.io's Flowchart palette that are flowchart symbols, by the name after
    /// their `mxgraph.flowchart` prefix. Terminals are read by their lines (terminal()).
    constexpr std::array<Entry, 26> kStencils { {
        { "process", "process", false },
        { "decision", "decision", false },
        { "data", "data", true },
        { "document", "document", true },
        { "document2", "document", true },
        { "multi-document", "documents", true },
        { "predefined_process", "predefined", true },
        { "preparation", "preparation", true },
        { "manual_input", "manualinput", true },
        { "manual_operation", "manual", true },
        { "delay", "delay", true },
        { "display", "display", true },
        { "card", "card", true },
        { "paper_tape", "papertape", true },
        { "sequential_data", "tape", true },
        { "direct_data", "drum", true },
        { "database", "disk", true },
        { "stored_data", "stored", true },
        { "internal_storage", "internal", true },
        { "merge_or_storage", "merge", true },
        { "extract_or_measurement", "extract", true },
        { "collate", "collate", true },
        { "sort", "sort", true },
        { "parallel_mode", "parallel", true },
        { "annotation_1", "comment", true },
        { "annotation_2", "comment", true },
    } };

    /// The entry of a flowchart stencil, or nullptr.
    const Entry* stencil_entry(std::string_view name)
    {
        for (const auto& e : kStencils) {
            if (e.stencil == name) {
                return &e;
            }
        }
        return nullptr;
    }

    /// Whether a stencil is one of those for the start or the end.
    bool is_terminal_stencil(std::string_view tail)
    {
        return tail == "terminator" || tail == "start_1" || tail == "start_2";
    }

    /// The generic draw.io shapes the Flowchart palette draws with, read only on a flowchart page.
    std::optional<Kind> generic_kind(const Vertex& v, std::string_view shape)
    {
        struct Generic {
            std::string_view shape;
            std::string_view kind;
        };
        static constexpr std::array<Generic, 11> kGeneric { {
            { "parallelogram", "data" },
            { "process", "predefined" }, // the box with side bars
            { "hexagon", "preparation" },
            { "document", "document" },
            { "manualInput", "manualinput" },
            { "internalStorage", "internal" },
            { "card", "card" },
            { "tape", "papertape" },
            { "dataStorage", "stored" },
            { "delay", "delay" },
            { "display", "display" },
        } };
        for (const auto& g : kGeneric) {
            if (g.shape == shape) {
                return Kind { g.kind, true };
            }
        }
        // Manual operation: draw.io's trapezoid turned upside down, wide side on top.
        if (shape == "trapezoid" && is_on(v.style, "flipV")) {
            return Kind { "manual", true };
        }
        if (shape == "rhombus") {
            return Kind { "decision", false };
        }
        return std::nullopt;
    }

    /// A terminal: where flow lines only leave it, the start; only arrive, the end; else its label
    /// says, in English, the language of draw.io's palette.
    Kind terminal(const Vertex& v)
    {
        if (v.outgoing > 0 && v.incoming == 0) {
            return { "start", false };
        }
        if (v.incoming > 0 && v.outgoing == 0) {
            return { "end", false };
        }
        std::string word;
        for (char c : v.label) {
            const char l = ascii_lower(c);
            if (l < 'a' || l > 'z') {
                if (word.empty()) {
                    continue;
                }
                break;
            }
            word.push_back(l);
        }
        static constexpr std::array<std::string_view, 8> kEnds { "end", "stop", "exit", "return",
            "finish", "finished", "done", "halt" };
        const bool end = std::find(kEnds.begin(), kEnds.end(), word) != kEnds.end();
        return { end ? "end" : "start", false };
    }

    /// Whether a shape is a symbol only draw.io's Flowchart palette draws.
    bool is_flowchart_only(std::string_view shape)
    {
        if (shape.starts_with(kStencil)) {
            const std::string_view tail = shape.substr(kStencil.size());
            // The connectors and the loop limit are not read yet, but only a flowchart draws them.
            return stencil_entry(tail) || is_terminal_stencil(tail) || tail == "loop_limit"
                || tail == "on-page_reference" || tail == "off-page_reference";
        }
        for (std::string_view s :
            { "manualInput", "internalStorage", "dataStorage", "loopLimit", "offPageConnector" }) {
            if (shape == s) {
                return true;
            }
        }
        return false;
    }

} // namespace

bool is_comment(const Vertex& v)
{
    const std::string_view shape = shape_of(v);
    return shape == "mxgraph.flowchart.annotation_1" || shape == "mxgraph.flowchart.annotation_2";
}

Mark mark_of(const Vertex& v)
{
    const std::string_view shape = shape_of(v);
    if (shape == "mxgraph.flowchart.loop_limit" || shape == "loopLimit") {
        return is_on(v.style, "flipV") ? Mark::loop_end : Mark::loop_begin;
    }
    if (shape == "mxgraph.flowchart.on-page_reference") {
        return Mark::on_page;
    }
    if (shape == "mxgraph.flowchart.off-page_reference" || shape == "offPageConnector") {
        return Mark::off_page;
    }
    const std::string* aspect = value_of(v.style, "aspect");
    const bool ellipse = shape == "ellipse"
        || (shape.empty() && std::find(v.names.begin(), v.names.end(), "ellipse") != v.names.end());
    if (ellipse && aspect && *aspect == "fixed") {
        return Mark::on_page;
    }
    return Mark::none;
}

bool has_flowchart_symbol(std::span<const Vertex> vertices)
{
    return std::ranges::any_of(
        vertices, [](const Vertex& v) { return is_flowchart_only(shape_of(v)); });
}

bool is_flowchart_page(std::span<const Vertex> vertices)
{
    bool decision = false, symbol = false;
    for (const Vertex& v : vertices) {
        const std::string_view shape = shape_of(v);
        if (is_flowchart_only(shape)) {
            return true;
        }
        decision = decision || shape == "rhombus";
        symbol = symbol || shape == "parallelogram" || shape == "process" || shape == "hexagon";
    }
    return decision && symbol;
}

std::optional<Kind> vertex_kind(const Vertex& v, bool flowchart_page)
{
    const std::string_view shape = shape_of(v);
    if (shape.starts_with(kStencil)) {
        const std::string_view tail = shape.substr(kStencil.size());
        if (is_terminal_stencil(tail)) {
            return terminal(v);
        }
        if (const Entry* e = stencil_entry(tail)) {
            return Kind { e->kind, e->library };
        }
        return std::nullopt;
    }
    if (!flowchart_page) {
        return std::nullopt;
    }
    return generic_kind(v, shape);
}

std::string reversed_line_style(std::string_view style)
{
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 12> kTwins { {
        { "startArrow", "endArrow" },
        { "startFill", "endFill" },
        { "startSize", "endSize" },
        { "exitX", "entryX" },
        { "exitY", "entryY" },
        { "exitDx", "entryDx" },
        { "exitDy", "entryDy" },
        { "exitPerimeter", "entryPerimeter" },
        { "sourcePerimeterSpacing", "targetPerimeterSpacing" },
        { "sourcePortConstraint", "targetPortConstraint" },
        { "sourceJettySize", "targetJettySize" },
        { "sourcePort", "targetPort" },
    } };
    auto twin = [](std::string_view key) -> std::string_view {
        for (const auto& [a, z] : kTwins) {
            if (key == a) {
                return z;
            }
            if (key == z) {
                return a;
            }
        }
        return key;
    };
    std::string out;
    out.reserve(style.size() + 32);
    bool start = false, end = false; // whether the turned line names its arrowheads
    for (std::size_t at = 0; at < style.size();) {
        std::size_t semi = style.find(';', at);
        if (semi == std::string_view::npos) {
            semi = style.size();
        }
        const std::string_view item = style.substr(at, semi - at);
        at = semi + 1;
        if (item.empty()) {
            continue;
        }
        const std::size_t eq = item.find('=');
        const std::string_view key = twin(item.substr(0, eq));
        start = start || key == "startArrow";
        end = end || key == "endArrow";
        out.append(key);
        if (eq != std::string_view::npos) {
            out.append(item.substr(eq));
        }
        out.push_back(';');
    }
    // draw.io draws a classic head at the target and none at the source unless told otherwise.
    if (!start) {
        out.append("startArrow=classic;");
    }
    if (!end) {
        out.append("endArrow=none;");
    }
    return out;
}

std::optional<std::string_view> line_kind(
    const Values& style, std::string_view source_kind, std::string_view target_kind)
{
    // A comment annotates whatever it is drawn to; a line between two comments says nothing.
    if ((source_kind == "comment") != (target_kind == "comment")) {
        return "annotates";
    }
    if (source_kind == "comment") {
        return std::nullopt;
    }
    const std::string* start = value_of(style, "startArrow");
    const std::string* end = value_of(style, "endArrow");
    if ((start && *start == "doubleBlock") || (end && *end == "doubleBlock")) {
        return "transport";
    }
    const bool steps = !source_kind.empty() && !target_kind.empty();
    // An empty arrowhead is none, as draw.io draws it.
    const bool headless
        = end && (end->empty() || *end == "none") && (!start || start->empty() || *start == "none");
    if (steps && is_on(style, "dashed") && !headless) {
        return "deferred";
    }
    return std::nullopt;
}

} // namespace dd::io::drawio_flowchart

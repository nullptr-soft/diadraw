// Port of packages/import/src/drawio.ts (and the shape tables of drawio-shapes.ts).

#include "diadraw/io/drawio.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "aws_import.hpp"
#include "diadraw/base/color.hpp"
#include "diadraw/base/js_regex.hpp"
#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/io/codec.hpp"
#include "diadraw/io/xml.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/render/svg.hpp"
#include "drawio_aws.hpp"
#include "drawio_bpmn.hpp"
#include "drawio_c4.hpp"
#include "drawio_er.hpp"
#include "drawio_flowchart.hpp"
#include "drawio_gcp.hpp"
#include "drawio_labels.hpp"
#include "drawio_uml.hpp"
#include "gcp_import.hpp"

namespace dd::io {

// ── Shapes ────────────────────────────────────────────────────────────────────────────────────

namespace {

    /// The base shape of each draw.io shape whose whole name is known.
    const std::unordered_map<std::string_view, std::string_view>& exact_shapes()
    {
        static const std::unordered_map<std::string_view, std::string_view> m {
            { "rect", "rect" },
            { "rectangle", "rect" },
            { "label", "rect" },
            { "ellipse", "ellipse" },
            { "doubleEllipse", "ellipse" },
            { "rhombus", "rhombus" },
            { "triangle", "triangle" },
            { "hexagon", "hexagon" },
            { "cylinder", "cylinder" },
            { "cylinder2", "cylinder" },
            { "cylinder3", "cylinder" },
            { "datastore", "cylinder" },
            { "parallelogram", "parallelogram" },
            { "trapezoid", "trapezoid" },
            { "document", "document" },
            { "cloud", "cloud" },
            { "actor", "actor" },
            { "umlActor", "actor" },
            { "note", "note" },
            { "note2", "note" },
            { "card", "card" },
            { "step", "step" },
            { "singleArrow", "arrow" },
            { "doubleArrow", "arrow" },
            { "flexArrow", "arrow" },
            { "process", "process" },
            { "process2", "process" },
            { "cube", "cube" },
            { "swimlane", "swimlane" },
            { "folder", "folder" },
            { "text", "text" },
            { "image", "image" },
            { "line", "rect" },
            { "link", "rect" },
            { "callout", "note" },
            { "tape", "papertape" },
            { "dataStorage", "stored" },
            { "internalStorage", "internal" },
            { "corner", "rect" },
            { "tee", "rect" },
            { "cross", "rect" },
            { "plus", "rect" },
            { "orEllipse", "ellipse" },
            { "sumEllipse", "ellipse" },
            { "lineEllipse", "ellipse" },
            { "manualInput", "manualinput" },
            { "loopLimit", "looplimit" },
            { "offPageConnector", "step" },
            { "delay", "delay" },
            { "display", "display" },
            { "xor", "ellipse" },
            { "or", "ellipse" },
            { "and", "ellipse" },
            { "partialRectangle", "rect" },
            { "table", "rect" },
            { "tableRow", "rect" },
            { "group", "invisible" },
            { "waypoint", "invisible" },
            { "message", "card" },
            { "dimension", "rect" },
            { "smileyFace", "ellipse" },
            { "curlyBracket", "text" },
            { "switch", "rect" },
            { "umlState", "rounded" },
            { "umlFrame2", "rect" },
            { "mxRectangle", "rect" },
            { "mxgraph.flowchart.parallel_mode", "parallel" },
            { "module", "module" },
            { "component", "rect" },
            { "umlLifeline", "lifeline" },
            { "umlFrame", "frame" },
            { "umlBoundary", "circle" },
            { "umlEntity", "circle" },
            { "umlControl", "circle" },
            { "umlDestroy", "rect" },
            { "providedRequiredInterface", "interface" },
            { "requiredInterface", "interface" },
            { "lollipop", "interface" },
            { "startState", "circle" },
            { "endState", "circle" },
            { "ext", "rect" },
            { "associativeEntity", "rect" },
            { "isoCube", "cube" },
            { "isoCube2", "cube" },
            { "isoRectangle", "rhombus" },
            { "mxgraph.flowchart.terminator", "stadium" },
            { "mxgraph.flowchart.process", "rect" },
            { "mxgraph.flowchart.decision", "rhombus" },
            { "mxgraph.flowchart.data", "parallelogram" },
            { "mxgraph.flowchart.document", "document" },
            { "mxgraph.flowchart.multi-document", "documents" },
            { "mxgraph.flowchart.database", "cylinder" },
            { "mxgraph.flowchart.stored_data", "stored" },
            { "mxgraph.flowchart.direct_data", "drum" },
            { "mxgraph.flowchart.sequential_data", "tape" },
            { "mxgraph.flowchart.predefined_process", "process" },
            { "mxgraph.flowchart.manual_input", "manualinput" },
            { "mxgraph.flowchart.manual_operation", "manual" },
            { "mxgraph.flowchart.preparation", "hexagon" },
            { "mxgraph.flowchart.delay", "delay" },
            { "mxgraph.flowchart.display", "display" },
            { "mxgraph.flowchart.card", "card" },
            { "mxgraph.flowchart.paper_tape", "papertape" },
            { "mxgraph.flowchart.annotation_1", "bracket" },
            { "mxgraph.flowchart.annotation_2", "text" },
            { "mxgraph.flowchart.on-page_reference", "circle" },
            { "mxgraph.flowchart.off-page_reference", "step" },
            { "mxgraph.flowchart.start_1", "ellipse" },
            { "mxgraph.flowchart.start_2", "circle" },
            { "mxgraph.flowchart.extract_or_measurement", "extract" },
            { "mxgraph.flowchart.merge_or_storage", "merge" },
            { "mxgraph.flowchart.or", "circle" },
            { "mxgraph.flowchart.summing_function", "circle" },
            { "mxgraph.flowchart.collate", "collate" },
            { "mxgraph.flowchart.sort", "sort" },
            { "mxgraph.flowchart.loop_limit", "looplimit" },
            { "mxgraph.flowchart.internal_storage", "internal" },
            { "mxgraph.flowchart.transfer", "arrow" },
            { "mxgraph.bpmn.task", "rounded" },
            { "mxgraph.bpmn.gateway2", "rhombus" },
            { "mxgraph.bpmn.event", "circle" },
            { "mxgraph.bpmn.data", "note" },
            { "mxgraph.bpmn.data2", "note" },
            { "mxgraph.bpmn.conversation", "hexagon" },
            { "mxgraph.basic.rect", "rect" },
            { "mxgraph.basic.ellipse", "ellipse" },
            { "mxgraph.basic.triangle", "triangle" },
            { "mxgraph.basic.octagon2", "octagon" },
            { "mxgraph.basic.cloud_rect", "cloud" },
            { "mxgraph.basic.document", "document" },
            { "mxgraph.ios.iPin", "pushpin" },
        };
        return m;
    }

    /// A BPMN 1 shape's symbol that names a gateway, compiled once.
    const js::Regex& gateway_symbol()
    {
        static const js::Regex re("gw|gateway", "i");
        return re;
    }

    struct Family {
        js::Regex re;
        std::string base;
    };

    /// Patterns for draw.io shapes that come in families, such as the icons of a cloud, with the
    /// base shape each family is drawn as. The first that fits is taken.
    const std::vector<Family>& families()
    {
        static const std::vector<Family> f = [] {
            const std::pair<const char*, const char*> patterns[] = {
                { "^mxgraph\\.(aws\\d*|azure\\d*|gcp\\d*)\\.(group|groupCenter)", "rect" },
                { "^mxgraph\\.(aws\\d*|azure\\d*|gcp\\d*|alibaba_cloud|ibm|kubernetes|veeam\\d*|"
                  "citrix\\d*|cisco\\w*|"
                  "network\\d*|rack|office|vvd|sap\\w*|android|ios\\d*|eip|electrical|pid\\d*|"
                  "signs|weblogos|lean_mapping|"
                  "cabinets|floorplan|mscae|openstack|salesforce|webicons|atlassian|gmdl|dfd|"
                  "ios7\\w*|cisco_safe|"
                  "fluidpower|lean|kpi|infographic|networks\\d*|bootstrap|cloud_rack)\\.",
                    "image" },
                { "^mxgraph\\.bpmn\\.", "rounded" },
                { "^mxgraph\\.flowchart\\.", "rect" },
                { "^mxgraph\\.(arrows\\d*)\\.", "arrow" },
                { "^mxgraph\\.(basic|general)\\.", "rect" },
                { "^mxgraph\\.(er|uml\\d*|sysml|archimate\\d*|c4)\\.", "rect" },
                { "^mxgraph\\.(mockup|mockups|ios|android|bootstrap)\\.", "rect" },
                { "^mxgraph\\.lean_mapping\\.", "image" },
            };
            std::vector<Family> out;
            out.reserve(std::size(patterns));
            for (const auto& [pattern, base] : patterns) {
                out.push_back({ js::Regex(pattern), base });
            }
            return out;
        }();
        return f;
    }

    /// The built-in kind that an element drawn as a base shape stands for, such as a database for a
    /// cylinder.
    std::string kind_of(std::string_view base)
    {
        // The flowchart's sort was a rhombus before it had an outline of its own.
        if (base == "rhombus" || base == "sort") {
            return "decision";
        }
        // The flowchart's stored data and drum were cylinders before they had outlines of their
        // own.
        if (base == "cylinder" || base == "stored" || base == "drum") {
            return "database";
        }
        if (base == "queue") {
            return "queue";
        }
        if (base == "actor") {
            return "person";
        }
        if (base == "note" || base == "text" || base == "bracket") {
            return "note";
        }
        if (base == "swimlane") {
            return "system";
        }
        return "process";
    }

    using drawio::parse_style;
    using drawio::value_of;
    using drawio::Values;
    using drawio_labels::contains_icase;
    using drawio_labels::font_bit;
    using drawio_labels::font_runs;
    using drawio_labels::line_bits;
    using drawio_labels::mixed_within_lines;
    using drawio_labels::styled_lines;
    using drawio_labels::StyledLine;

} // namespace

ShapeInfo shape_for(const std::vector<std::string>& names, const Values& values)
{
    auto info = [](std::string base, std::optional<std::string> name, bool unknown = false) {
        ShapeInfo s;
        s.kind = kind_of(base);
        s.base = std::move(base);
        s.name = std::move(name);
        s.unknown = unknown;
        return s;
    };
    const std::string* shape = value_of(values, "shape");
    const std::string* perimeter = value_of(values, "perimeter");
    const std::string* rounded = value_of(values, "rounded");
    if (shape && (*shape == "mxgraph.bpmn.shape" || *shape == "mxgraph.bpmn.gateway2")) {
        // BPMN 1 shapes: the symbol says whether it is a gateway (diamond) or an event (circle).
        const std::string* symbol = value_of(values, "symbol");
        bool gateway = (shape->size() >= 8 && shape->compare(shape->size() - 8, 8, "gateway2") == 0)
            || (symbol && gateway_symbol().test(*symbol))
            || (perimeter && *perimeter == "rhombusPerimeter");
        return info(gateway ? "rhombus" : "circle", *shape);
    }
    // The perimeter tells round and diamond shapes apart when the name alone does not.
    auto by_perimeter = [&](const std::string& base) -> std::string {
        if (base != "rect" && base != "rounded") {
            return base;
        }
        if (perimeter && *perimeter == "ellipsePerimeter") {
            return "ellipse";
        }
        if (perimeter && *perimeter == "rhombusPerimeter") {
            return "rhombus";
        }
        return base;
    };
    const auto& exact = exact_shapes();
    // A cylinder on its side is a queue (what the export writes for one).
    if (shape && (*shape == "cylinder3" || *shape == "cylinder")) {
        const std::string* direction = value_of(values, "direction");
        if (direction && (*direction == "south" || *direction == "north")) {
            return info("queue", *shape);
        }
    }
    if (shape) {
        if (auto it = exact.find(*shape); it != exact.end()) {
            return info(by_perimeter(std::string(it->second)), *shape);
        }
        if (shape->rfind("stencil(", 0) == 0) {
            return info("image", "stencil");
        }
        if (shape->starts_with("mxgraph.")) {
            // Every family is a `mxgraph.` name, matched at the start only.
            for (const auto& [re, base] : families()) {
                if (re.match_at(*shape, 0)) {
                    ShapeInfo s = info(by_perimeter(base), *shape);
                    s.stencil = base == "image";
                    return s;
                }
            }
            // Any other library stencil: an icon box with its label, like the known icon families.
            ShapeInfo s = info("image", *shape);
            s.stencil = true;
            return s;
        }
        return info(rounded && *rounded == "1" ? "rounded" : "rect", *shape, true);
    }
    if (value_of(values, "image")
        || std::find(names.begin(), names.end(), "image") != names.end()) {
        return info("image", "image");
    }
    // draw.io's `text` style is a box without fill or line: one that sets either is drawn as a box.
    if (std::find(names.begin(), names.end(), "text") != names.end()) {
        auto painted = [&](std::string_view key) {
            const std::string* v = value_of(values, key);
            return v && !v->empty() && *v != "none";
        };
        if (painted("fillColor") || painted("strokeColor")) {
            return info(
                by_perimeter(rounded && *rounded == "1" ? "rounded" : "rect"), std::nullopt);
        }
    }
    for (const auto& n : names) {
        if (auto it = exact.find(n); it != exact.end()) {
            const std::string* layout = value_of(values, "childLayout");
            return info(n == "swimlane" && layout && *layout == "stackLayout"
                    ? "swimlane"
                    : std::string(it->second),
                n);
        }
    }
    if (value_of(values, "ellipse")) {
        return info("ellipse", "ellipse");
    }
    return info(by_perimeter(rounded && *rounded == "1" ? "rounded" : "rect"), std::nullopt);
}

/// A line's style text without the export's stub mark (`diadrawStubs`), which is the layout's to
/// say again, not the line's look; text without it comes back as it was.
std::string without_stub_mark(const std::string& style)
{
    if (style.find("diadrawStubs") == std::string::npos) {
        return style;
    }
    std::string out;
    std::string_view rest(style);
    while (!rest.empty()) {
        const std::size_t end = std::min(rest.find(';'), rest.size());
        const std::string_view part = rest.substr(0, end);
        if (!part.empty() && !part.starts_with("diadrawStubs=")) {
            out.append(part).append(";");
        }
        rest.remove_prefix(std::min(end + 1, rest.size()));
    }
    return out;
}

bool is_known_style_key(std::string_view key)
{
    static const std::unordered_set<std::string_view> known = [] {
        static const char* const kList
            = "shape html whiteSpace rounded arcSize fillColor strokeColor strokeWidth dashed "
              "dashPattern opacity fillOpacity "
              "strokeOpacity textOpacity fontColor fontSize fontFamily fontStyle align "
              "verticalAlign labelPosition "
              "verticalLabelPosition labelBackgroundColor labelBorderColor spacing spacingTop "
              "spacingLeft spacingRight "
              "spacingBottom spacingTop gradientColor gradientDirection shadow glass sketch curved "
              "edgeStyle elbow orthogonal "
              "orthogonalLoop jettySize jettyWidth jettyHeight endArrow startArrow endFill "
              "startFill endSize startSize exitX exitY exitDx exitDy "
              "exitPerimeter entryX entryY entryDx entryDy entryPerimeter jumpStyle jumpSize image "
              "imageAspect imageWidth "
              "imageHeight imageAlign imageVerticalAlign imageBackground imageBorder aspect "
              "perimeter perimeterSpacing "
              "portConstraint direction rotation flipH flipV container collapsible childLayout "
              "horizontal startSize "
              "swimlaneLine swimlaneFillColor resizeParent resizeParentMax resizeLast "
              "horizontalStack marginBottom marginTop "
              "marginLeft marginRight connectable recursiveResize expand editable movable "
              "resizable deletable rotatable "
              "points overflow autosize fixedSize part dropTarget treeFolding treeMoving noLabel "
              "portConstraintRotation "
              "size backgroundOutline outline symbol isLoopStandard isLoopMultiParallel "
              "isLoopSequential isLoopComp "
              "isAdHoc bpmnShapeType gwType taskMarker verticalTextPosition comic jiggle fillStyle "
              "hachureGap hachureAngle "
              "disableMultiStroke disableMultiStrokeFill simplification curveFitting fillWeight "
              "sourcePerimeterSpacing "
              "targetPerimeterSpacing labelPadding textDirection fontFamilies strokeColor2 "
              "fillColor2 fillColor3 pinStemColor resIcon prIcon "
              "grIcon pathIcon resourceIcon sketchStyle boundedLbl darkOpacity darkOpacity1 "
              "darkOpacity2 dx dy notch "
              "tabWidth tabHeight tabPosition position position2 base arrowWidth arrowSize width "
              "endWidth snapToPoint "
              "pointerEvents allowArrows enumerate enumerateValue cloneable metaEdit "
              "editableCssRules moveCells "
              "targetPortConstraint sourcePortConstraint anchorPointDirection fixDash "
              "entityRelation segment "
              "mainMenuColor mainMenuStroke subMenuColor subMenuStroke strokeColor3 buttonText "
              "textSize barPos "
              "barHeight textColor textColor2 mainText subText icon line top bottom left right "
              "indent participant "
              "lifelineDashed lifelineColor lifelineMirror outlineConnect newEdgeStyle "
              "targetShapes libavoidRouting "
              "defaultLabelBackgroundColor diadrawStubs";
        std::unordered_set<std::string_view> set;
        std::string_view all(kList);
        std::size_t start = 0;
        while (start < all.size()) {
            auto end = all.find(' ', start);
            if (end == std::string_view::npos) {
                end = all.size();
            }
            set.insert(all.substr(start, end - start));
            start = end + 1;
        }
        return set;
    }();
    return known.count(key) > 0;
}

// ── Import ────────────────────────────────────────────────────────────────────────────────────

namespace {

    struct Geo {
        double x = 0, y = 0, width = 0, height = 0;
        bool relative = false;
        /// The `offset` point: a relative vertex's offset from its spot on the parent, in pixels.
        Point offset { 0, 0 };
        std::vector<Point> points;
        std::optional<Point> source_point, target_point;
    };

    struct Cell {
        std::string id;
        std::string value;
        std::string style_text;
        std::vector<std::string> names;
        Values style;
        std::optional<std::string> parent;
        bool vertex = false, edge = false;
        std::optional<std::string> source, target;
        bool visible = true, collapsed = false;
        std::optional<Geo> geometry;
        /// Attributes of an `object`/`UserObject` wrapper: custom data, tooltip, placeholders.
        Values data;
        /// Whether `value` already has its `%name%` placeholders filled (from its containers' data
        /// too).
        bool placeholders_filled = false;
        /// `value` before its placeholders were filled, when they were.
        std::string unfilled;

        /// A cell's label with its placeholders filled: once already (fill_container_placeholders),
        /// or from its own data.
        [[nodiscard]] std::string filled_value() const;
        /// Whether the label is HTML: the style says `html=1`, or `raw` (its filled_value(), passed
        /// in so it is not filled twice) has an HTML tag.
        [[nodiscard]] bool is_html_label(std::string_view raw) const;
        [[nodiscard]] std::string label() const;
    };

    /// An attribute read as JavaScript's `Number` reads it: 0 when it is missing or empty, NaN when
    /// it is not a number, and an infinity for `Infinity`.
    double number_attr(const XmlNode& n, std::string_view key)
    {
        const std::string* v = n.attr(key);
        return v ? js_to_number(*v) : 0;
    }

    /// The point in a node's `x` and `y`.
    Point point_of(const XmlNode& n) { return { number_attr(n, "x"), number_attr(n, "y") }; }

    // ── Sequence messages ──
    // draw.io routes an edge with edgeStyle=sequenceEdgeStyle (a UML message) itself, from its ends
    // and at most two waypoints (mxEdgeStyle.SequenceMessage in its Shapes.js). The import does the
    // same once and keeps the result as a route hint, as a fixed layout has no such style.

    /// One end of a message: its terminal's box in absolute coordinates, how the terminal's outline
    /// takes a connection, and the point a fixed exit or entry (exitX, entryDy, …) pins it to.
    struct MessageTerminal {
        double x = 0, y = 0, width = 0, height = 0;
        /// A lifeline takes connections on its line, below a head `head` deep; any other terminal
        /// (an activation bar) on the side of its box that faces the message, as
        /// orthogonalPerimeter does.
        bool lifeline = false;
        double head = 0;
        std::optional<Point> pinned;

        /// The middle across.
        [[nodiscard]] double center_x() const { return x + width / 2; }
        /// The middle down.
        [[nodiscard]] double center_y() const { return y + height / 2; }
        /// The highest y a message can leave or enter at.
        [[nodiscard]] double top() const { return lifeline ? y + std::min(head, height) : y; }
        /// The lowest y a message can leave or enter at.
        [[nodiscard]] double bottom() const { return y + height; }
        /// Where the outline takes a line that heads for `next` (lifelinePerimeter,
        /// orthogonalPerimeter).
        [[nodiscard]] Point anchor(Point next) const
        {
            const double at_y = std::clamp(next.y, top(), bottom());
            if (lifeline) {
                return { center_x(), at_y };
            }
            return { std::clamp(next.x, x, x + width), at_y };
        }
    };

    struct MessageRoute {
        Point start;
        std::vector<Point> via;
        Point end;
    };

    /// draw.io's route for a message from `s` to `t` with the waypoints `points` (absolute), or
    /// nothing for one it draws through its waypoints as they are (more than one, not a self-call).
    /// `self`: both ends are on one lifeline, so the message is a loop out to the right and back.
    std::optional<MessageRoute> message_route(const MessageTerminal& s, const MessageTerminal& t,
        bool self, const std::vector<Point>& points)
    {
        constexpr double kSelfCallSize
            = 30; // draw.io's sequenceSelfCallSize: the loop's width and height
        if (self && points.size() <= 2) {
            const std::optional<Point> first
                = points.empty() ? std::nullopt : std::optional(points.front());
            const std::optional<Point> last
                = points.size() > 1 ? std::optional(points.back()) : std::nullopt;
            const double y1 = s.pinned ? s.pinned->y : first ? first->y : s.center_y();
            const double y2 = t.pinned ? t.pinned->y : last ? last->y : y1 + kSelfCallSize;
            const double x = first
                ? first->x
                : s.anchor({ s.x + s.width + kSelfCallSize, y1 }).x + kSelfCallSize;
            return MessageRoute { s.pinned.value_or(s.anchor({ x, y1 })), { { x, y1 }, { x, y2 } },
                t.pinned.value_or(t.anchor({ x, y2 })) };
        }
        if (points.size() > 1) {
            return std::nullopt;
        }
        if (s.pinned && t.pinned) {
            return MessageRoute { *s.pinned, { }, *t.pinned };
        }
        // The x of draw.io's routed point: halfway between the centres, out of both terminals.
        double mx = (s.center_x() + t.center_x()) / 2;
        const double dir = s.center_x() <= t.center_x() ? 1 : -1;
        auto clear = [&](const MessageTerminal& end, double side) {
            if (mx > end.x && mx < end.x + end.width) {
                mx = side > 0 ? end.x + end.width : end.x;
            }
        };
        clear(s, dir);
        clear(t, -dir);
        if (s.pinned || t.pinned) {
            // A pinned end gives the y; out of the other end's reach, the line runs straight to the
            // pin.
            const Point pin = s.pinned ? *s.pinned : *t.pinned;
            const MessageTerminal& floating = s.pinned ? t : s;
            const Point other = floating.anchor(
                pin.y < floating.top() || pin.y > floating.bottom() ? pin : Point { mx, pin.y });
            return s.pinned ? MessageRoute { pin, { }, other } : MessageRoute { other, { }, pin };
        }
        // The waypoint holds the message's y (else it is halfway between the centres), kept where
        // both ends reach; ends that share no y get a straight line between them.
        double y = points.empty() ? (s.center_y() + t.center_y()) / 2 : points.front().y;
        const double top = std::max(s.top(), t.top());
        const double bottom = std::min(s.bottom(), t.bottom());
        if (!(top <= bottom)) {
            return MessageRoute { s.anchor({ t.center_x(), t.center_y() }), { },
                t.anchor({ s.center_x(), s.center_y() }) };
        }
        y = std::clamp(y, top, bottom);
        return MessageRoute { s.anchor({ mx, y }), { }, t.anchor({ mx, y }) };
    }

    /// `%name%` placeholders in labels, each filled with what `lookup(name)` gives (a null pointer
    /// leaves the placeholder as written).
    template <class Lookup>
    std::string fill_placeholders_by(const std::string& label, const Lookup& lookup)
    {
        auto word = [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                || c == '_' || c == '.' || c == '-';
        };
        std::string out;
        for (std::size_t i = 0; i < label.size();) {
            if (label[i] == '%') {
                std::size_t j = i + 1;
                while (j < label.size() && word(label[j])) {
                    ++j;
                }
                if (j > i + 1 && j < label.size() && label[j] == '%') {
                    const std::string* v = lookup(std::string_view(label).substr(i + 1, j - i - 1));
                    if (v) {
                        out += *v;
                    } else {
                        out.append(label, i, j - i + 1);
                    }
                    i = j + 1;
                    continue;
                }
            }
            out.push_back(label[i++]);
        }
        return out;
    }

    /// draw.io fills the placeholders of a cell marked `placeholders="1"` from its own attributes
    /// and then from its containers', nearest first (Graph.replacePlaceholders). Those cells get
    /// their label filled here, once, where every cell can be looked up.
    void fill_container_placeholders(std::vector<Cell>& cells)
    {
        auto asks = [](const Cell& c) {
            const std::string* marked = value_of(c.data, "placeholders");
            return marked && *marked == "1" && c.value.find('%') != std::string::npos;
        };
        if (std::ranges::none_of(cells, asks)) {
            return; // most pages: no map to build
        }
        std::unordered_map<std::string_view, const Cell*> by_id;
        by_id.reserve(cells.size());
        for (const Cell& c : cells) {
            by_id.emplace(c.id, &c);
        }
        std::vector<std::pair<std::size_t, std::string>> filled;
        for (std::size_t i = 0; i < cells.size(); ++i) {
            const Cell& c = cells[i];
            if (!asks(c)) {
                continue;
            }
            // The cell and its containers, nearest first, once; a cycle of parents ends at the
            // first cell met again.
            std::vector<const Cell*> chain { &c };
            std::unordered_set<const Cell*> seen { &c };
            for (const Cell* at = &c; at->parent;) {
                auto up = by_id.find(*at->parent);
                if (up == by_id.end() || !seen.insert(up->second).second) {
                    break;
                }
                at = up->second;
                chain.push_back(at);
            }
            filled.emplace_back(
                i, fill_placeholders_by(c.value, [&](std::string_view key) -> const std::string* {
                    for (const Cell* at : chain) {
                        if (const std::string* v = value_of(at->data, key)) {
                            return v;
                        }
                    }
                    return nullptr;
                }));
        }
        for (auto& [i, value] : filled) {
            cells[i].unfilled = std::exchange(cells[i].value, std::move(value));
            cells[i].placeholders_filled = true;
        }
    }

    /// The top left corner of a shape's text when it is drawn outside the shape
    /// (`labelPosition=left`, `verticalLabelPosition=top` or `bottom`), where the renderer draws it
    /// (node_label in svg.cpp): beside, above or below the shape, or off a corner, aligned in a box
    /// of the shape's size there less the style's spacing, which may be negative. Else the shape's
    /// corner.
    Point label_corner(const Cell& c, const Geo& g)
    {
        Point corner { g.x, g.y };
        if (c.value.empty()) {
            return corner;
        }
        auto word = [&](std::string_view key) {
            const std::string* v = value_of(c.style, key);
            return v ? std::string_view(*v) : std::string_view();
        };
        const std::string_view side = word("labelPosition"),
                               vertical = word("verticalLabelPosition");
        const bool left = side == "left", top = vertical == "top";
        const bool above_or_below = top || vertical == "bottom";
        if (!left && !above_or_below) {
            return corner;
        }
        auto number = [&](std::string_view key, double fallback) {
            const std::string* v = value_of(c.style, key);
            const double d = v ? js_to_number(*v) : fallback;
            return std::isfinite(d) ? d : fallback;
        };
        auto spacing = [&](std::string_view key) {
            return std::clamp(number(key, 0), -kMaxOutdent, kMaxOutdent);
        };
        const double size = std::clamp(number("fontSize", 12), 1.0, 1000.0);
        double width = 0, height = 0;
        for (const auto& paragraph : split_lines(c.label())) {
            for (const auto& line :
                wrap_text(paragraph, std::max(g.width + 80, 120.0), size, Face::Helvetica)) {
                width = std::max(width, text_width(line, size, Face::Helvetica));
                height += size * 1.25;
            }
        }
        if (above_or_below && (left || side == "right")) {
            // Where text `extent` long starts in the `span` from `lo`: `at` 0 at its start, 0.5 in
            // its middle, 1 at its end.
            auto start = [](double lo, double span, double extent, double at) {
                return lo + (std::max(span, 0.0) - extent) * at;
            };
            if (left) {
                const std::string_view align = word("align");
                const double before = spacing("spacingLeft"), after = spacing("spacingRight");
                corner.x = start(g.x - g.width + before, g.width - before - after, width,
                    align == "left"        ? 0
                        : align == "right" ? 1
                                           : 0.5);
            }
            if (top) {
                const std::string_view align = word("verticalAlign");
                const double before = spacing("spacingTop"), after = spacing("spacingBottom");
                corner.y = start(g.y - g.height + before, g.height - before - after, height,
                    align == "top"          ? 0
                        : align == "bottom" ? 1
                                            : 0.5);
            }
        } else if (left) {
            corner.x = g.x - 4 - width;
        } else {
            corner.x = g.x + (g.width - width) / 2;
            if (top) {
                corner.y = g.y - 2 - height;
            }
        }
        return corner;
    }

    /// Moves a page's drawing so that it starts at the origin, keeping it on the page's grid. A
    /// draw.io page keeps its shapes where they were drawn on the sheet, often far from its top
    /// left corner, and a fixed view framed from the origin then opens with most of it empty. Only
    /// cells in the page's coordinates move: the rest are placed in their parents.
    void move_to_origin(std::vector<Cell>& cells, const XmlNode& model)
    {
        std::unordered_map<std::string_view, const Cell*> by_id;
        by_id.reserve(cells.size());
        for (const auto& c : cells) {
            by_id[c.id] = &c; // a later cell with the same id wins, as in the import
        }
        auto find = [&](const std::optional<std::string>& id) -> const Cell* {
            const auto it = id ? by_id.find(*id) : by_id.end();
            return it == by_id.end() ? nullptr : it->second;
        };
        auto is_layer = [](const Cell* p) { return !p || (!p->vertex && !p->edge); };
        constexpr double inf = std::numeric_limits<double>::infinity();
        double min_x = inf, min_y = inf, max_x = -inf, max_y = -inf;
        auto take = [&](double x, double y) {
            min_x = std::min(min_x, x);
            min_y = std::min(min_y, y);
            max_x = std::max(max_x, x);
            max_y = std::max(max_y, y);
        };
        std::vector<std::pair<Geo*, bool>> moved; // and whether it is a shape
        moved.reserve(cells.size());
        for (auto& c : cells) {
            if (!c.geometry || (!c.vertex && !c.edge) || (c.vertex && c.geometry->relative)) {
                continue; // a relative shape is placed by fractions of its parent
            }
            // In the page's coordinates: a cell on a layer, and a shape on a line on one that is
            // not placed along it (a label cell draw.io keeps where it was dropped).
            const Cell* parent = find(c.parent);
            const Cell* layer = parent;
            if (!is_layer(parent)) {
                if (!c.vertex || !parent->edge) {
                    continue;
                }
                layer = find(parent->parent);
                if (!is_layer(layer)) {
                    continue;
                }
            }
            Geo& g = *c.geometry;
            moved.emplace_back(&g, c.vertex);
            // Hidden, on a hidden layer, or a label cell, which the import reads only for its
            // text: moved with the rest, but it does not hold the drawing where it is.
            if (!c.visible || (layer && !layer->visible) || parent != layer) {
                continue;
            }
            if (c.vertex) {
                const Point label = label_corner(c, g);
                take(std::min(g.x, label.x), std::min(g.y, label.y));
                take(g.x + g.width, g.y + g.height);
            } else {
                // A line's ends are on its shapes, or at its points when they are loose or name
                // no cell on the page (an end on a cell that makes no element is not counted).
                for (const Point& p : g.points) {
                    take(p.x, p.y);
                }
                if (g.source_point && !find(c.source)) {
                    take(g.source_point->x, g.source_point->y);
                }
                if (g.target_point && !find(c.target)) {
                    take(g.target_point->x, g.target_point->y);
                }
            }
        }
        if (!std::isfinite(min_x) || !std::isfinite(min_y)) {
            return;
        }
        // draw.io's grid is at most 999; past that, or unset, its default.
        const double n = number_attr(model, "gridSize");
        const double grid = std::isfinite(n) && n >= 1 && n <= 999 ? n : 10;
        const double dx = std::floor(min_x / grid) * grid, dy = std::floor(min_y / grid) * grid;
        // So far out that the drawing would not fit in a double once moved, it stays.
        if ((dx == 0 && dy == 0) || !std::isfinite(max_x - dx) || !std::isfinite(max_y - dy)) {
            return;
        }
        auto shift = [&](Point& p) {
            p.x -= dx;
            p.y -= dy;
        };
        for (auto [g, shape] : moved) {
            if (shape) {
                g->x -= dx; // a line's x and y place its label along it
                g->y -= dy;
            }
            std::ranges::for_each(g->points, shift);
            if (g->source_point) {
                shift(*g->source_point);
            }
            if (g->target_point) {
                shift(*g->target_point);
            }
        }
    }

    /// Reads every cell of a page: the plain ones, and those wrapped in an element that carries
    /// their data.
    std::vector<Cell> cells_of(const XmlNode& model)
    {
        std::vector<Cell> cells;
        walk_xml(model, [&](const XmlNode& node) {
            const XmlNode* cell = nullptr;
            Values attrs;
            Values data;
            if (node.name == "mxCell") {
                const std::string* id = node.attr("id");
                if (!id || id->empty()) {
                    return;
                }
                cell = &node;
                attrs = node.attrs;
            } else if (node.name == "object" || node.name == "UserObject") {
                // Wrappers carry the id, label and custom data; the inner mxCell carries the rest.
                cell = node.child("mxCell");
                if (!cell) {
                    return;
                }
                attrs = cell->attrs;
                std::string id, label;
                for (const auto& [k, v] : node.attrs) {
                    if (k == "id") {
                        id = v;
                    } else if (k == "label") {
                        label = v;
                    } else {
                        data.emplace_back(k, v);
                    }
                }
                auto set = [&](const std::string& key, const std::string& value) {
                    for (auto& [k, v] : attrs) {
                        if (k == key) {
                            v = value;
                            return;
                        }
                    }
                    attrs.emplace_back(key, value);
                };
                set("id", id);
                set("value", label);
            } else {
                return;
            }
            auto get = [&](std::string_view key) -> const std::string* {
                for (const auto& [k, v] : attrs) {
                    if (k == key) {
                        return &v;
                    }
                }
                return nullptr;
            };
            Cell c;
            c.id = get("id") ? *get("id") : "";
            c.value = get("value") ? *get("value") : "";
            c.style_text = get("style") ? *get("style") : "";
            parse_style(c.style_text, c.names, c.style);
            c.vertex = get("vertex") && *get("vertex") == "1";
            c.edge = get("edge") && *get("edge") == "1";
            c.visible = !(get("visible") && *get("visible") == "0");
            c.collapsed = get("collapsed") && *get("collapsed") == "1";
            c.data = std::move(data);
            if (get("parent")) {
                c.parent = *get("parent");
            }
            if (get("source")) {
                c.source = *get("source");
            }
            if (get("target")) {
                c.target = *get("target");
            }
            if (const XmlNode* g = cell->child("mxGeometry")) {
                Geo geo;
                geo.x = number_attr(*g, "x");
                geo.y = number_attr(*g, "y");
                geo.width = number_attr(*g, "width");
                geo.height = number_attr(*g, "height");
                const std::string* rel = g->attr("relative");
                geo.relative = rel && *rel == "1";
                // The first <Array as="points">, even when it is empty.
                for (const auto& child : g->children) {
                    const std::string* as = child->attr("as");
                    if (child->name == "Array" && as && *as == "points") {
                        for (const auto& p : child->children) {
                            if (p->name == "mxPoint") {
                                geo.points.push_back(point_of(*p));
                            }
                        }
                        break;
                    }
                }
                // The first child with as="sourcePoint" / "targetPoint", whatever its element name.
                for (const auto& child : g->children) {
                    const std::string* as = child->attr("as");
                    if (!as) {
                        continue;
                    }
                    if (*as == "sourcePoint" && !geo.source_point) {
                        geo.source_point = point_of(*child);
                    }
                    if (*as == "targetPoint" && !geo.target_point) {
                        geo.target_point = point_of(*child);
                    }
                    if (*as == "offset" && child->name == "mxPoint") {
                        geo.offset = point_of(*child);
                    }
                }
                c.geometry = std::move(geo);
            }
            cells.push_back(std::move(c));
        });
        fill_container_placeholders(cells);
        move_to_origin(cells, model);
        return cells;
    }

    /// `%name%` placeholders in labels, filled from the cell's data (as draw.io does).
    std::string fill_placeholders(const std::string& label, const Values& data)
    {
        return fill_placeholders_by(
            label, [&](std::string_view key) { return value_of(data, key); });
    }

    std::string Cell::filled_value() const
    {
        return placeholders_filled ? value : fill_placeholders(value, data);
    }

    bool Cell::is_html_label(std::string_view raw) const
    {
        const std::string* html = value_of(style, "html");
        if (html && *html == "1") {
            return true;
        }
        // The regex `<(br|div|span|b|i|font|p)\b`, ignoring case, scanned by hand as html_to_text
        // is.
        static constexpr std::array<std::string_view, 7> kNames { "br", "div", "span", "b", "i",
            "font", "p" };
        for (std::size_t at = raw.find('<'); at != std::string_view::npos;
            at = raw.find('<', at + 1)) {
            std::string_view rest = raw.substr(at + 1);
            for (std::string_view name : kNames) {
                if (starts_with_ascii_icase(rest, name)
                    && (rest.size() == name.size() || !is_ascii_word(rest[name.size()]))) {
                    return true;
                }
            }
        }
        return false;
    }

    /// Whether `value` holds a tag as the regex `<[a-z][^>]*>`, ignoring case, finds one: a '<' and
    /// a letter with a '>' anywhere after them. The first such pair has a '>' after it if any has.
    bool has_tag(std::string_view value)
    {
        for (std::size_t at = value.find('<'); at != std::string_view::npos;
            at = value.find('<', at + 1)) {
            if (at + 1 < value.size() && ascii_lower(value[at + 1]) >= 'a'
                && ascii_lower(value[at + 1]) <= 'z') {
                return value.find('>', at + 2) != std::string_view::npos;
            }
        }
        return false;
    }

    /// Whether an HTML label has markup a plain text loses: any tag but a line break, a plain
    /// block (`div`, `p` without attributes) or bold and italic, which the label's runs and line
    /// styles carry.
    bool has_markup_beyond_text(std::string_view value)
    {
        const std::size_t last_close = value.rfind('>'); // a tag closes only before it
        for (std::size_t at = value.find('<'); at != std::string_view::npos;
            at = value.find('<', at + 1)) {
            std::size_t i = at + 1;
            if (i < value.size() && value[i] == '/') {
                continue; // a closing tag: its opening one decides
            }
            const std::size_t start = i;
            while (
                i < value.size() && ascii_lower(value[i]) >= 'a' && ascii_lower(value[i]) <= 'z') {
                ++i;
            }
            if (i == start || last_close == std::string_view::npos || last_close < i) {
                continue;
            }
            const std::string_view name = value.substr(start, i - start);
            const bool attributes = i < value.size() && value[i] != '>' && value[i] != '/';
            const bool plain_block
                = (ascii_iequals(name, "div") || ascii_iequals(name, "p")) && !attributes;
            const bool carried = ascii_iequals(name, "br")
                || (!attributes
                    && (ascii_iequals(name, "b") || ascii_iequals(name, "i")
                        || ascii_iequals(name, "strong") || ascii_iequals(name, "em")));
            if (!plain_block && !carried) {
                return true;
            }
        }
        return false;
    }

    /// The label as plain text, with its placeholders filled in.
    std::string Cell::label() const
    {
        std::string raw = filled_value();
        if (is_html_label(raw)) {
            return html_to_text(raw);
        }
        return std::string(js_trim(raw));
    }

    /// How many a map of counts by cell holds for `id`; 0 when it has none.
    template <typename Counts> int count_in(const Counts& counts, std::string_view id)
    {
        auto it = counts.find(id);
        return it == counts.end() ? 0 : it->second;
    }

    /// draw.io's own value of a style key, for a key a library kind's look sets: what draw.io draws
    /// when the cell leaves the key out. It covers every key a `style` block of the flowchart
    /// manifest sets: a look that sets a new key adds it here.
    std::optional<std::string_view> drawio_default(std::string_view key)
    {
        static constexpr std::array<std::pair<std::string_view, std::string_view>, 6> kDefaults { {
            { "dashed", "0" },
            { "dashPattern", "3 3" },
            { "endArrow", "classic" },
            { "startArrow", "none" },
            { "align", "center" },
            { "spacingLeft", "0" },
        } };
        for (const auto& [k, v] : kDefaults) {
            if (k == key) {
                return v;
            }
        }
        return std::nullopt;
    }

    /// For each key the flowchart library's `kind` (in its manifest's `section`, `kinds` or
    /// `relationships`) sets in its look and `out` leaves out, writes what draw.io drew: the cell's
    /// own value when its style sets the key, else draw.io's default (an empty value is the
    /// default, an empty arrowhead none), so the kind's look does not change the drawing. A line
    /// keeps a pattern only when it is dashed.
    void keep_drawio_look(
        Style& out, const Values& cell, std::string_view section, std::string_view kind)
    {
        const Json* bundle = library::builtin_bundle("flowchart");
        const Json* kinds = bundle ? bundle->get(section) : nullptr;
        const Json* entry = kinds && kinds->is_object() ? kinds->get(kind) : nullptr;
        const Json* look = entry && entry->is_object() ? entry->get("style") : nullptr;
        if (!look || !look->is_object()) {
            return;
        }
        for (const auto& [key, _] : look->as_object()) {
            if (out.find(key)) {
                continue;
            }
            const std::string* own = value_of(cell, key);
            const bool arrow = key == "startArrow" || key == "endArrow";
            // An empty value is draw.io's default, an empty arrowhead none.
            if (own && (arrow || !own->empty())) {
                out.set(key, own->empty() ? std::string("none") : *own);
            } else if (auto value = drawio_default(key)) {
                out.set(key, std::string(*value));
            }
        }
        if (const std::string* dashed = out.find("dashed");
            section == "relationships" && (!dashed || *dashed != "1")) {
            out.erase("dashPattern");
        }
    }

    /// The room a cell's label keeps from its edges, which every shape honours.
    void add_label_spacing(Style& out, const Cell& c)
    {
        for (const char* k : { "spacingTop", "spacingLeft", "spacingRight", "spacingBottom" }) {
            if (const std::string* v = value_of(c.style, k); v && !v->empty()) {
                out.set(k, *v);
            }
        }
    }

    /// How far along an edge (draw.io's relative x, -1 to 1) a label on it sits at one of its ends.
    constexpr double kEndLabelAt = 0.8;

    /// The labels on an edge at each of its ends, in the order of the cells.
    struct EndLabels {
        std::vector<std::string> source, target;
    };

    /// What an edge says about its ends when it is a UML association: the facts, and the labels
    /// that are not end facts, which join the line's label as before.
    struct EndFacts {
        bool association = false;
        RelationshipEnd source, target;
        std::vector<std::string> rest;
    };

    /// An edge's UML association ends, from its arrows and the labels at its ends. A diamond says
    /// the end's aggregation (filled: composite, hollow: shared) and a cross that it is not
    /// navigable. An edge with either, or with a multiplicity at an end, is an association: then an
    /// open arrowhead says its end is navigable, and an end label that is not a multiplicity is the
    /// end's role. Otherwise the end labels join the line's label, and the arrows stay the look
    /// they were.
    EndFacts end_facts(const Values& style, const EndLabels& labels)
    {
        EndFacts out;
        auto arrow
            = [&](std::string_view arrow_key, std::string_view fill_key, RelationshipEnd& end) {
                  const std::string* kind = value_of(style, arrow_key);
                  if (!kind) {
                      return false;
                  }
                  const std::string* fill = value_of(style, fill_key);
                  if (*kind == "diamond" || *kind == "diamondThin") {
                      end.aggregation
                          = fill && *fill == "0" ? Aggregation::Shared : Aggregation::Composite;
                      return true;
                  }
                  if (*kind == "cross" || *kind == "sysMLx") {
                      end.navigable = false;
                      return true;
                  }
                  return false;
              };
        bool association = arrow("startArrow", "startFill", out.source);
        association = arrow("endArrow", "endFill", out.target) || association;
        // A multiplicity on its own line of a label, at either end.
        auto lines_of = [](const std::vector<std::string>& texts) {
            std::vector<std::string> lines;
            for (const auto& t : texts) {
                for (std::size_t start = 0; start <= t.size();) {
                    std::size_t end = t.find('\n', start);
                    if (end == std::string::npos) {
                        end = t.size();
                    }
                    if (auto line
                        = std::string(js_trim(std::string_view(t).substr(start, end - start)));
                        !line.empty()) {
                        lines.push_back(std::move(line));
                    }
                    start = end + 1;
                }
            }
            return lines;
        };
        const auto source_lines = lines_of(labels.source);
        const auto target_lines = lines_of(labels.target);
        // Without a diamond or a cross, a multiplicity at an end makes an association only on a
        // line drawn as one: no arrowhead or an open one at each end (draw.io draws a classic one
        // when the style names none). Numbered steps on a flowchart's arrows stay labels.
        auto plain = [&](std::string_view key, const char* unnamed) {
            const std::string* kind = value_of(style, key);
            const std::string_view k = kind ? std::string_view(*kind) : std::string_view(unnamed);
            return k == "none" || k.empty() || k == "open" || k == "openThin";
        };
        if (!association && plain("startArrow", "none") && plain("endArrow", "classic")) {
            for (const auto* lines : { &source_lines, &target_lines }) {
                association = association || std::ranges::any_of(*lines, [](const std::string& l) {
                    return drawio_er::is_multiplicity(l);
                });
            }
        }
        if (!association) {
            for (const auto* texts : { &labels.source, &labels.target }) {
                out.rest.insert(out.rest.end(), texts->begin(), texts->end());
            }
            return out;
        }
        out.association = true;
        // An open arrowhead on an association says the end is navigable; a dashed line is no
        // association.
        const std::string* dashed = value_of(style, "dashed");
        if (dashed && *dashed == "1") {
            out = { };
            for (const auto* texts : { &labels.source, &labels.target }) {
                out.rest.insert(out.rest.end(), texts->begin(), texts->end());
            }
            return out;
        }
        for (const auto& [arrow_key, end] :
            { std::pair { "startArrow", &out.source }, std::pair { "endArrow", &out.target } }) {
            if (const std::string* kind = value_of(style, arrow_key);
                kind && (*kind == "open" || *kind == "openThin") && !end->navigable) {
                end->navigable = true;
            }
        }
        for (const auto& [lines, end] : { std::pair { &source_lines, &out.source },
                 std::pair { &target_lines, &out.target } }) {
            for (const auto& line : *lines) {
                const bool multiplicity = drawio_er::is_multiplicity(line);
                if (multiplicity && !end->multiplicity) {
                    end->multiplicity = line;
                } else if (!multiplicity && !end->role) {
                    end->role = line;
                } else {
                    out.rest.push_back(line);
                }
            }
        }
        return out;
    }

    /// The shape keys of draw.io's cube, note, folder and module, its label spacing and its bounded
    /// labels, with draw.io's defaults where DiaDraw's own shape would draw differently without
    /// them.
    void add_shape_style(Style& out, const Cell& c, const std::string& base)
    {
        const std::string* shape = value_of(c.style, "shape");
        // `key` as `to` (itself when empty), or `fallback` when the cell has none.
        auto copy
            = [&](std::string_view key, std::optional<std::string_view> fallback = std::nullopt,
                  std::string_view to = { }) {
                  const std::string* value = value_of(c.style, key);
                  const std::string target(to.empty() ? key : to);
                  if (value && !value->empty()) {
                      out.set(target, *value);
                  } else if (fallback) {
                      out.set(target, std::string(*fallback));
                  }
              };
        const bool drawio_shape = shape && *shape == base;
        if (base == "cube") {
            copy("size", drawio_shape ? std::optional<std::string_view>("20") : std::nullopt);
            copy(
                "direction", drawio_shape ? std::optional<std::string_view>("east") : std::nullopt);
        } else if (base == "note") {
            // Only notes fold their corner by `size`; a callout's is the length of its pointer.
            if (shape && (*shape == "note" || *shape == "note2")) {
                copy("size", "30");
            } else if (shape && shape->rfind("mxgraph.bpmn.data", 0) == 0) {
                copy("size");
            }
        } else if (base == "folder") {
            copy("tabWidth", drawio_shape ? std::optional<std::string_view>("60") : std::nullopt);
            copy("tabHeight", drawio_shape ? std::optional<std::string_view>("20") : std::nullopt);
            copy("tabPosition",
                drawio_shape ? std::optional<std::string_view>("right") : std::nullopt);
        } else if (base == "pushpin") {
            // draw.io shades the head from fillColor2 to fillColor3, black without them, and reads
            // no fillColor. The pin is flat, in the colour the shading starts from, and its needle
            // takes the stroke rather than pinStemColor.
            const std::string* head = value_of(c.style, "fillColor2");
            const bool colour = head && !head->empty() && *head != "default" && *head != "inherit"
                && *head != "swimlane";
            out.set("fill", colour ? written_color(*head) : "#000000");
            // draw.io writes a pin's label over it unless its style says otherwise; DiaDraw's
            // default is below.
            if (!c.value.empty() && !out.find("verticalLabelPosition")) {
                out.set("verticalLabelPosition", "middle");
            }
        } else if (base == "module") {
            copy("jettyWidth");
            copy("jettyHeight");
        } else if (base == "frame") {
            // draw.io's umlFrame: a tab `width` × `height` and a body filled with
            // swimlaneFillColor. Without a size the tab keeps DiaDraw's, which fits the name
            // (draw.io's is 60 × 30). Only a size written as the DSL writes a non-negative number
            // (digits and a point) is kept; any other stays in drawio.style alone. The check is
            // stricter than is_number_text in src/dsl/src/lower_styles.cpp, so the imported file
            // warns about nothing its author wrote.
            auto plain_number = [](const std::string& v) {
                return std::any_of(v.begin(), v.end(), [](char ch) {
                    return ch >= '0' && ch <= '9';
                }) && std::all_of(v.begin(), v.end(), [](char ch) {
                    return (ch >= '0' && ch <= '9') || ch == '.';
                }) && std::isfinite(js_to_number(v));
            };
            for (const auto& [key, to] :
                { std::pair<const char*, const char*> { "width", "tabWidth" },
                    { "height", "tabHeight" } }) {
                if (const std::string* v = value_of(c.style, key); v && plain_number(*v)) {
                    out.set(to, *v);
                }
            }
            // draw.io's `default` body is white; DiaDraw's `default` is no fill, as for every
            // colour.
            if (const std::string* body = value_of(c.style, "swimlaneFillColor");
                body && !body->empty()) {
                out.set("bodyFill", *body == "default" ? std::string("#ffffff") : *body);
            }
        } else if (base == "swimlane") {
            // draw.io's swimlane fills only its header, startSize deep (23 in draw.io's stylesheet
            // for a `swimlane` style, mxGraph's 40 otherwise), and its body with swimlaneFillColor,
            // unfilled by default.
            const std::string* start = value_of(c.style, "startSize");
            const double depth = start && !start->empty()
                ? js_to_number(*start)
                : std::numeric_limits<double>::quiet_NaN();
            const bool named = std::ranges::find(c.names, "swimlane") != c.names.end();
            out.set("size",
                std::isfinite(depth) && depth >= 0 ? js_number_string(depth)
                                                   : std::string(named ? "23" : "40"));
            // draw.io's stylesheet makes a `swimlane` style's label bold.
            if (const std::string* own = value_of(c.style, "fontStyle");
                named && (!own || own->empty())) {
                out.set("fontStyle", "1");
            }
            // Written either way: a swimlane without a bodyFill fills its body as its header.
            const std::string* body = value_of(c.style, "swimlaneFillColor");
            out.set("bodyFill",
                !body || body->empty() || *body == "none" ? std::string("none")
                    : *body == "default"                  ? std::string("#ffffff")
                                                          : *body);
            // A header down the left side.
            if (const std::string* horizontal = value_of(c.style, "horizontal");
                horizontal && *horizontal == "0") {
                out.set("horizontal", "0");
            }
        } else if (base == "lifeline") {
            copy("size");
            copy("participant");
            copy("lifelineDashed");
        }
        add_label_spacing(out, c);
        if (const std::string* v = value_of(c.style, "boundedLbl"); v && !v->empty()) {
            out.set("boundedLbl", *v);
        }
    }

    /// A tag that styles text (`<b>`, `<strong>`, `<i>`, `<em>`, `<u>`, `<s>`, `<strike>`, `<del>`)
    /// in `html`, or inline CSS (which can set or clear the same bits); without either every line
    /// has the cell's own fontStyle, so most labels need no closer reading.
    bool has_font_tag(std::string_view html)
    {
        if (contains_icase(html, "style")) {
            return true;
        }
        for (auto at = html.find('<'); at != std::string_view::npos; at = html.find('<', at + 1)) {
            std::size_t start = at + 1 + (at + 1 < html.size() && html[at + 1] == '/' ? 1 : 0);
            std::size_t end = start;
            while (end < html.size() && end - start <= 6
                && std::isalpha(static_cast<unsigned char>(html[end]))) {
                ++end;
            }
            std::string name(html.substr(start, end - start));
            for (auto& ch : name) {
                ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            }
            if (font_bit(name) >= 0) {
                return true;
            }
        }
        return false;
    }

    /// Bold, italic, underlined and struck-through text of an HTML label: the whole label's
    /// fontStyle when all of it has the same, one fontStyle per line in lineFontStyles when each
    /// line has one, else runs of code points in fontRuns. `label` is what label_of gives for the
    /// cell.
    void add_line_font_styles(Style& out, const Cell& c, std::string_view label)
    {
        std::string raw = c.filled_value();
        if (!has_font_tag(raw) || !c.is_html_label(raw)) {
            return;
        }
        // The fontStyle the import gave the cell (a `swimlane` style's bold too), else its own.
        const std::string* font_style = out.find("fontStyle");
        if (!font_style) {
            font_style = value_of(c.style, "fontStyle");
        }
        const int base = font_style ? js_to_int32(js_to_number(*font_style)) & 15 : 0;
        const std::vector<StyledLine> styled = styled_lines(raw, base, label);
        if (styled.empty()) {
            return;
        }
        if (mixed_within_lines(styled)) {
            std::string list;
            for (const auto& run : font_runs(styled, base)) {
                list += (list.empty() ? "" : ",") + std::to_string(run.count) + ":"
                    + std::to_string(run.bits);
            }
            out.set("fontRuns", list);
            return;
        }
        std::vector<int> lines;
        for (const auto& line : styled) {
            lines.push_back(line_bits(line, base));
        }
        if (std::all_of(lines.begin(), lines.end(), [&](int b) { return b == lines.front(); })) {
            if (lines.front() != base) {
                out.set("fontStyle", std::to_string(lines.front()));
            }
            return;
        }
        std::string list;
        for (int b : lines) {
            list += (list.empty() ? "" : ",") + std::to_string(b);
        }
        out.set("lineFontStyles", list);
    }

    /// The largest offset an import writes, in pixels: under the layout's own bound
    /// (kMaxPlaceOffset) and far beyond any page.
    constexpr double kMaxImportedOffset = 1e6;

    /// Leaves out a word `align` or `verticalAlign` does not take (draw.io's `justify`), which
    /// draw.io draws centred.
    void keep_align_words(Style& look)
    {
        for (const char* k : { "align", "verticalAlign" }) {
            if (const std::string* word = look.find(k); word && !is_align_word(k, *word)) {
                look.erase(k);
            }
        }
    }

    /// A number of a place nearer 0 than this is what is left of draw.io's sums (`1.1e-16`).
    constexpr double kLeastPlace = 1e-6;

    /// A number of a place within `limit`: 0 for a malformed one or one nearer 0 than kLeastPlace.
    std::string place_number(double v, double limit)
    {
        return js_number_string(
            std::isfinite(v) && std::fabs(v) >= kLeastPlace ? std::clamp(v, -limit, limit) : 0);
    }

    /// "X,Y" within the bounds the layout reads.
    std::string place_pair(Point p, double limit)
    {
        return place_number(p.x, limit) + "," + place_number(p.y, limit);
    }

    /// The DiaDraw style for a draw.io style: the visual keys the renderer understands.
    Style style_for(const Values& v, bool edge)
    {
        Style out;
        auto copy = [&](std::string_view from, std::string_view to) {
            const std::string* value = value_of(v, from);
            if (value && !value->empty()) {
                out.set(std::string(to), *value);
            }
        };
        copy("fillColor", "fill");
        copy("strokeColor", "stroke");
        for (const char* k :
            { "strokeWidth", "dashed", "opacity", "fontColor", "fontSize", "fontStyle" }) {
            copy(k, k);
        }
        // A colour name as the document writes it (`White` → `white`, `#Orange` → `orange`).
        for (const char* k : { "fill", "stroke", "fontColor" }) {
            if (const std::string* c = out.find(k)) {
                out.set(k, written_color(*c));
            }
        }
        copy("fontFamily", "fontFamily");
        if (edge) {
            for (const char* k : { "startArrow", "endArrow", "startFill", "endFill", "edgeStyle",
                     "rounded", "curved" }) {
                copy(k, k);
            }
            // A dash pattern draws only on a dashed line, in draw.io as in DiaDraw.
            if (const std::string* dashed = value_of(v, "dashed"); dashed && *dashed == "1") {
                copy("dashPattern", "dashPattern");
            }
            // draw.io's double line (`shape=link`) is two lines with the background between them,
            // as `double` draws one, and draws no arrowheads whatever its style names.
            if (drawio::is_double_line(v)) {
                for (const char* k : { "startArrow", "startFill", "endArrow", "endFill" }) {
                    out.erase(k);
                }
                out.set("double", "1"); // in the same order whatever arrowheads the style named
                out.set("endArrow", "none");
            }
        } else {
            for (const char* k : { "dashPattern", "rounded", "align", "verticalAlign",
                     "labelPosition", "verticalLabelPosition", "whiteSpace" }) {
                copy(k, k);
            }
            keep_align_words(out);
        }
        return out;
    }

    /// Adds one to the count of a key.
    void count(std::vector<std::pair<std::string, int>>& into, const std::string& key)
    {
        for (auto& [k, n] : into) {
            if (k == key) {
                ++n;
                return;
            }
        }
        into.emplace_back(key, 1);
    }

    /// Rounds to four decimals.
    double round4(double v) { return js_round(v * 10000) / 10000; }

    /// A UML lifeline (shape=umlLifeline), which takes connections on its line.
    bool is_lifeline(const Cell& c)
    {
        const std::string* shape = value_of(c.style, "shape");
        const std::string* perimeter = value_of(c.style, "perimeter");
        return (shape && *shape == "umlLifeline")
            || (perimeter && *perimeter == "lifelinePerimeter")
            || std::find(c.names.begin(), c.names.end(), "umlLifeline") != c.names.end();
    }

    /// How a page reads before any element is made: its vertices (edge labels left out), the cells
    /// that hold others, its class boxes and their rows, its UML facts and diagram, the cells the
    /// import keeps (the first of each id, outermost first) and whether it draws a flowchart. The
    /// connector pre-scan and the page's own pass both read a page with it, so they agree.
    struct PageReading {
        std::vector<const Cell*> vertices;
        std::set<std::string, std::less<>> containers;
        std::map<std::string_view, std::string_view, std::less<>>
            row_owner; // row cell → class box cell
        std::map<std::string_view, drawio_uml::ClassBox, std::less<>> class_boxes;
        std::map<std::string_view, std::vector<const Cell*>, std::less<>> box_rows;
        std::vector<drawio_uml::Vertex> facts;
        std::vector<std::size_t> fact_of; // by cell index; kNoFact for none
        drawio_uml::Page uml;
        std::vector<const Cell*> ordered; // vertices, outermost first
        std::vector<int> depth_of; // by cell index: how many cells hold each vertex (-1 for others)
        std::vector<const Cell*> kept; // the first of each id in `ordered`
        std::vector<drawio_flowchart::Vertex> shapes; // shapes[i] is kept[i]
        // Which reading a page takes, by the first that holds: UML (drawio_uml::page_of, which only
        // certain marks say), entity relation (drawio_er::is_er_page), BPMN, flowchart
        // (is_flowchart_page).
        bool er = false; // an entity relation page: not UML, and is_er_page
        bool er_overruled = false; // a UML page that is_er_page too, read as UML
        bool bpmn = false; // a BPMN page: neither UML nor entity relation, and draws a BPMN shape
                           // other than a start or end event (which other notations borrow)
        bool flowchart = false; // a flowchart page: none of the above, and is_flowchart_page
        // What a BPMN container holds: draw.io makes a boundary event a child of its activity,
        // which does not make a task a sub-process.
        std::set<std::string_view, std::less<>> bpmn_content;
        static constexpr std::size_t kNoFact = static_cast<std::size_t>(-1);
    };

    /// In ErInput::line_of: a cell that is no line the er rules read.
    constexpr std::size_t kNoErLine = static_cast<std::size_t>(-1);

    /// A page as the er rules look at it: its vertices, its lines attached at both ends (`line_of`
    /// gives each line's index among them by cell index), and the labels at each line's ends. A
    /// line's own label is one of them where it sits at an end, as on a UML line: Chen's `N`
    /// dragged to the entity's end is that end's. Views into the page's cells and labels, and into
    /// `end_labels`.
    struct ErInput {
        std::vector<drawio_er::Vertex> vertices;
        std::vector<drawio_er::Line> lines;
        std::vector<std::size_t> line_of;
        std::vector<EndLabels> with_own; // reserved up front: lines point into it

        // Move-only: a copy's lines would point into the original's `with_own` (their labels point
        // into the caller's `labels`). A move keeps the vectors' buffers, and with them what the
        // lines point to.
        ErInput() = default;
        ErInput(const ErInput&) = delete;
        ErInput& operator=(const ErInput&) = delete;
        ErInput(ErInput&&) = default;
        ErInput& operator=(ErInput&&) = default;
        ~ErInput() = default;
    };

    /// Whether a page has a cell that may make it an entity relation page, so that it is worth
    /// reading closer (drawio_er::is_er_page).
    bool may_be_er_page(const std::vector<Cell>& cells, const std::vector<const Cell*>& vertices,
        const std::vector<std::string>& labels)
    {
        return std::any_of(vertices.begin(), vertices.end(), [&](const Cell* v) {
            const std::string& label = labels[static_cast<std::size_t>(v - cells.data())];
            return drawio_er::may_be_er(v->names, v->style, label);
        }) || std::any_of(cells.begin(), cells.end(), [](const Cell& c) {
            return c.edge && drawio_er::is_er_line(c.style);
        });
    }

    /// The ErInput of a page. `labels` holds each vertex's and edge's own label by cell index (an
    /// edge's is read only with `end_labels`); without `end_labels`, the lines have no labels
    /// (enough to tell an entity relation page).
    template <class Find, class IsLayer>
    ErInput er_input(const std::vector<Cell>& cells, const std::vector<const Cell*>& vertices,
        const std::vector<std::string>& labels, const std::map<std::string, EndLabels>* end_labels,
        const Find& find, const IsLayer& is_layer)
    {
        ErInput in;
        in.vertices.reserve(vertices.size());
        for (const Cell* v : vertices) {
            drawio_er::Vertex x { v->id, std::nullopt, &v->names, &v->style,
                labels[static_cast<std::size_t>(v - cells.data())] };
            if (!is_layer(v->parent)) {
                x.parent = *v->parent;
            }
            if (v->geometry) {
                x.x = v->geometry->x;
                x.width = v->geometry->width;
                x.y = v->geometry->y;
                x.height = v->geometry->height;
            }
            in.vertices.push_back(x);
        }
        in.line_of.assign(cells.size(), kNoErLine);
        if (end_labels) {
            const auto edges = static_cast<std::size_t>(
                std::count_if(cells.begin(), cells.end(), [](const Cell& c) { return c.edge; }));
            in.with_own.reserve(edges);
        }
        static const EndLabels kNone;
        for (const auto& c : cells) {
            const Cell* source = c.edge ? find(c.source) : nullptr;
            const Cell* target = c.edge ? find(c.target) : nullptr;
            if (!source || !target || !source->vertex || !target->vertex) {
                continue;
            }
            const EndLabels* at = nullptr;
            std::string_view own_label;
            if (end_labels) {
                const auto found = end_labels->find(c.id);
                at = found == end_labels->end() ? &kNone : &found->second;
                const double own_at
                    = c.geometry && std::isfinite(c.geometry->x) ? c.geometry->x : 0;
                own_label = labels[static_cast<std::size_t>(&c - cells.data())];
                if ((own_at <= -kEndLabelAt || own_at >= kEndLabelAt) && !own_label.empty()) {
                    EndLabels& with = in.with_own.emplace_back(*at);
                    auto& side = own_at < 0 ? with.source : with.target;
                    side.emplace(side.begin(), own_label);
                    at = &with;
                }
            }
            in.line_of[static_cast<std::size_t>(&c - cells.data())] = in.lines.size();
            in.lines.push_back({ c.id, source->id, target->id, &c.style, at ? &at->source : nullptr,
                at ? &at->target : nullptr, own_label });
        }
        return in;
    }

    /// `labels` holds each vertex's and edge's own label by cell index; when empty, it is filled
    /// here. The reading holds views into `cells` and `labels`, which must outlive it.
    PageReading read_page(const std::vector<Cell>& cells,
        const std::map<std::string, const Cell*, std::less<>>& by_id,
        std::vector<std::string>& labels)
    {
        PageReading r;
        auto find = [&](const std::optional<std::string>& id) -> const Cell* {
            if (!id) {
                return nullptr;
            }
            auto it = by_id.find(*id);
            return it == by_id.end() ? nullptr : it->second;
        };
        auto is_layer = [&](const std::optional<std::string>& id) {
            const Cell* c = find(id);
            return !c || (!c->vertex && !c->edge);
        };
        for (const auto& c : cells) {
            if (!c.vertex) {
                continue;
            }
            if (const Cell* parent = find(c.parent); parent && parent->edge) {
                continue;
            }
            r.vertices.push_back(&c);
        }
        auto index_of = [&](const Cell& c) { return static_cast<std::size_t>(&c - cells.data()); };
        if (labels.empty()) {
            labels.resize(cells.size());
            for (const Cell* v : r.vertices) {
                labels[index_of(*v)] = v->label();
            }
            // An edge's own label too, converted once for the er rules and the import.
            for (const auto& c : cells) {
                if (c.edge) {
                    labels[index_of(c)] = c.label();
                }
            }
        }
        auto label_at = [&](const Cell& c) -> const std::string& { return labels[index_of(c)]; };
        for (const Cell* v : r.vertices) {
            if (v->parent && !is_layer(v->parent)) {
                r.containers.insert(*v->parent);
                if (!drawio_bpmn::is_boundary_event(v->style)) {
                    r.bpmn_content.insert(*v->parent);
                }
            }
        }
        std::map<std::string_view, int, std::less<>> incoming, outgoing, marked, plain;
        for (const auto& c : cells) {
            if (c.edge) {
                if (c.target && drawio_uml::interface_mark(c.style)) {
                    ++marked[*c.target];
                }
                const std::string* dashed = value_of(c.style, "dashed");
                if (drawio_uml::has_no_heads(c.style) && !(dashed && *dashed == "1")
                    && !drawio_uml::split_keyword(label_at(c)).first) {
                    for (const auto* end : { &c.source, &c.target }) {
                        if (*end) {
                            ++plain[**end]; // a view of the cell's own id
                        }
                    }
                }
                if (c.source) {
                    ++outgoing[*c.source];
                }
                if (c.target) {
                    ++incoming[*c.target];
                }
            }
        }
        auto is_divider = [](const Cell& c) {
            const std::string* shape = value_of(c.style, "shape");
            return std::find(c.names.begin(), c.names.end(), "line") != c.names.end()
                || (shape && *shape == "line");
        };
        if (std::any_of(r.vertices.begin(), r.vertices.end(),
                [](const Cell* v) { return drawio_uml::is_class_box(v->names, v->style); })) {
            std::map<std::string_view, std::vector<const Cell*>, std::less<>> children;
            for (const Cell* v : r.vertices) {
                if (v->parent) {
                    children[*v->parent].push_back(v);
                }
            }
            for (const Cell* v : r.vertices) {
                if (!drawio_uml::is_class_box(v->names, v->style)) {
                    continue;
                }
                auto kids = children.find(v->id);
                if (kids == children.end() || kids->second.empty()) {
                    continue;
                }
                auto is_row = [&](const Cell* c) {
                    if (r.containers.count(c->id)) {
                        return false;
                    }
                    if (is_divider(*c)) {
                        return true;
                    }
                    const std::string* shape = value_of(c->style, "shape");
                    const std::string* stroke = value_of(c->style, "strokeColor");
                    const bool text
                        = std::find(c->names.begin(), c->names.end(), "text") != c->names.end()
                        || std::find(c->names.begin(), c->names.end(), "label") != c->names.end()
                        || (stroke && *stroke == "none");
                    return text && !shape;
                };
                if (!std::all_of(kids->second.begin(), kids->second.end(), is_row)) {
                    continue;
                }
                std::vector<const Cell*> rows = std::move(kids->second); // each cell has one parent
                std::stable_sort(rows.begin(), rows.end(), [](const Cell* a, const Cell* c) {
                    return (a->geometry ? a->geometry->y : 0) < (c->geometry ? c->geometry->y : 0);
                });
                std::vector<drawio_uml::Row> texts;
                texts.reserve(rows.size());
                for (const Cell* row : rows) {
                    texts.push_back(is_divider(*row) ? drawio_uml::Row { { }, true }
                                                     : drawio_uml::Row { label_at(*row), false });
                }
                const std::string* font = value_of(v->style, "fontStyle");
                const int bits = font ? js_to_int32(js_to_number(*font)) : 0;
                auto box = drawio_uml::class_box(label_at(*v), texts, bits);
                if (!box) {
                    continue; // a list, not a class: its items stay elements
                }
                for (const Cell* row : rows) {
                    r.row_owner[row->id] = v->id;
                }
                r.class_boxes.emplace(v->id, std::move(*box));
                r.box_rows.emplace(v->id, std::move(rows));
            }
        }
        r.fact_of.assign(cells.size(), PageReading::kNoFact);
        for (const Cell* v : r.vertices) {
            if (r.row_owner.count(v->id)) {
                continue;
            }
            drawio_uml::Vertex f;
            f.names = &v->names;
            f.style = &v->style;
            f.label = label_at(*v);
            if (v->geometry) {
                f.width = v->geometry->width;
                f.height = v->geometry->height;
            }
            f.incoming = count_in(incoming, v->id);
            f.outgoing = count_in(outgoing, v->id);
            f.marked = count_in(marked, v->id);
            f.plain = count_in(plain, v->id);
            f.has_children = r.containers.count(v->id) > 0;
            if (auto cb = r.class_boxes.find(v->id); cb != r.class_boxes.end()) {
                f.class_box = cb->second.certain;
            }
            r.fact_of[index_of(*v)] = r.facts.size();
            r.facts.push_back(f);
        }
        r.uml = drawio_uml::page_of(r.facts);
        // A box that may be a list is a class only on a UML page; elsewhere its rows are its items.
        if (!r.uml.uml) {
            for (auto cb = r.class_boxes.begin(); cb != r.class_boxes.end();) {
                if (cb->second.certain) {
                    ++cb;
                    continue;
                }
                if (auto rows = r.box_rows.find(cb->first); rows != r.box_rows.end()) {
                    for (const Cell* row : rows->second) {
                        r.row_owner.erase(row->id);
                    }
                }
                cb = r.class_boxes.erase(cb);
            }
        }
        // Vertices outermost first, so a container is there before what it holds; of two cells with
        // one id, the first in this order is kept. Each cell's depth is worked out once, and kept
        // for the cells it holds (a cycle of parents is cut off by the guard).
        r.depth_of.assign(cells.size(), -1);
        std::function<int(const Cell&, int)> depth = [&](const Cell& c, int guard) -> int {
            int& known = r.depth_of[static_cast<std::size_t>(&c - cells.data())];
            if (known >= 0) {
                return known;
            }
            if (guard > 10000) {
                return 0;
            }
            return known = is_layer(c.parent) ? 0 : 1 + depth(*find(c.parent), guard + 1);
        };
        {
            std::vector<std::pair<int, const Cell*>> by_depth;
            by_depth.reserve(r.vertices.size());
            for (const Cell* v : r.vertices) {
                by_depth.emplace_back(depth(*v, 0), v);
            }
            std::ranges::stable_sort(by_depth, { }, &std::pair<int, const Cell*>::first);
            r.ordered.reserve(by_depth.size());
            for (const auto& [d, v] : by_depth) {
                r.ordered.push_back(v);
            }
        }
        std::unordered_set<std::string_view> seen;
        for (const Cell* v : r.ordered) {
            if (seen.insert(v->id).second) {
                r.kept.push_back(v);
            }
        }
        r.shapes.reserve(r.kept.size());
        for (const Cell* v : r.kept) {
            r.shapes.push_back({ v->names, v->style });
        }
        // A UML page is read as UML, as before the entity relation and flowchart rules: its
        // rhombuses and notes are the uml library's, and flowchart stencils keep their shapes. An
        // entity relation page is read as one before the flowchart rules: its double diamonds are
        // relationships, not decisions, unless a symbol only flowcharts draw is beside them and
        // nothing else says ER.
        if (may_be_er_page(cells, r.vertices, labels)) {
            const ErInput in = er_input(cells, r.vertices, labels, nullptr, find, is_layer);
            const bool er = drawio_er::is_er_page(
                in.vertices, in.lines, drawio_flowchart::has_flowchart_symbol(r.shapes));
            r.er = er && !r.uml.uml;
            r.er_overruled = er && r.uml.uml;
        }
        r.bpmn = !r.uml.uml && !r.er
            && std::any_of(r.vertices.begin(), r.vertices.end(), [](const Cell* v) {
                   return drawio_bpmn::is_bpmn_shape(v->style)
                       && !drawio_bpmn::is_start_or_end_event(v->style);
               });
        r.flowchart
            = !r.uml.uml && !r.er && !r.bpmn && drawio_flowchart::is_flowchart_page(r.shapes);
        return r;
    }

    /// The direction of the sum of the moves from the centre of each line's source to that of its
    /// target.
    Direction flow_direction(const std::vector<Cell>& cells,
        const std::map<std::string, const Cell*, std::less<>>& by_id)
    {
        double dx = 0, dy = 0;
        for (const auto& e : cells) {
            if (!e.edge) {
                continue;
            }
            auto geo = [&](const std::optional<std::string>& id) -> const Geo* {
                if (!id) {
                    return nullptr;
                }
                auto it = by_id.find(*id);
                return it == by_id.end() || !it->second->geometry ? nullptr
                                                                  : &*it->second->geometry;
            };
            const Geo* a = geo(e.source);
            const Geo* c = geo(e.target);
            if (!a || !c) {
                continue;
            }
            dx += c->x + c->width / 2 - (a->x + a->width / 2);
            dy += c->y + c->height / 2 - (a->y + a->height / 2);
        }
        if (std::fabs(dx) > std::fabs(dy)) {
            return dx >= 0 ? Direction::Right : Direction::Left;
        }
        return dy >= 0 ? Direction::Down : Direction::Up;
    }

    /// What the er rules read on a page, and each edge's index among the lines read (by cell
    /// index); all empty on a page that draws no entity relation diagram.
    struct ErPage {
        /// In `lines`: a cell that is no line read.
        static constexpr std::size_t kNoLine = kNoErLine;

        drawio_er::Reading reading;
        std::vector<std::size_t> lines;

        /// Whether the page is read as an entity relation page.
        [[nodiscard]] bool read() const
        {
            return !reading.shapes.empty() || !reading.lines.empty();
        }
        /// The reading of the edge `cells[cell]`, if any.
        [[nodiscard]] const drawio_er::LineReading* line(std::size_t cell) const
        {
            if (cell >= lines.size() || lines[cell] == kNoLine) {
                return nullptr;
            }
            auto it = reading.lines.find(lines[cell]);
            return it == reading.lines.end() ? nullptr : &it->second;
        }
        /// The category set (its circle's vertex) whose stem the edge `cells[cell]` is, which the
        /// set draws; null when it is none.
        [[nodiscard]] const std::string* stem(std::size_t cell) const
        {
            if (cell >= lines.size() || lines[cell] == kNoLine) {
                return nullptr;
            }
            auto it = reading.stems.find(lines[cell]);
            return it == reading.stems.end() ? nullptr : &it->second;
        }
        /// The attribute whose tie to its owner the edge `cells[cell]` is, if it is one.
        [[nodiscard]] const std::string* tie(std::size_t cell) const
        {
            if (cell >= lines.size() || lines[cell] == kNoLine) {
                return nullptr;
            }
            auto it = reading.ties.find(lines[cell]);
            return it == reading.ties.end() ? nullptr : &it->second;
        }
    };

    /// The er reading of an entity relation page (PageReading::er, which has told it is one, so it
    /// is not told again). `labels` holds each vertex's and edge's own label by cell index, and
    /// outlives the reading's use.
    template <class Find, class IsLayer>
    ErPage read_er(const std::vector<Cell>& cells, const std::vector<const Cell*>& vertices,
        const std::vector<std::string>& labels, const std::map<std::string, EndLabels>& end_labels,
        const Find& find, const IsLayer& is_layer)
    {
        ErInput in = er_input(cells, vertices, labels, &end_labels, find, is_layer);
        ErPage out;
        out.reading = drawio_er::read_page(in.vertices, in.lines); // read_page told it is one
        out.lines = std::move(in.line_of);
        return out;
    }

    /// The er library's attribute as the renderer draws it, read from the built-in manifest once:
    /// the marks its rows show and the looks its facts add (`art`), and those looks as draw.io's ER
    /// palette draws them on a table row (`row_looks`: a key row's underline bold too, fontStyle 5,
    /// or 21 for a partial key).
    struct ErAttributeArt {
        KindArt art;
        std::vector<std::pair<std::string, Style>> row_looks;
    };

    /// How the er library draws an attribute, read once. An import compares a cell's look with it,
    /// to leave out what the kind draws anyway.
    const ErAttributeArt& er_attribute_art()
    {
        static const ErAttributeArt art = [] {
            const auto resolved = library::resolve_uses(
                { LibraryUse { "er", "*", "er" } }, { library::builtin_source() });
            ErAttributeArt out { resolved.set.kind("er:attribute").value_or(KindArt { }), { } };
            out.row_looks = out.art.fact_styles;
            for (auto& [fact, look] : out.row_looks) {
                if (const std::string* font = look.find("fontStyle")) {
                    look.set("fontStyle", std::to_string(drawio::font_bits(*font) | 1));
                }
            }
            return out;
        }();
        return art;
    }

    /// An element read as an er kind: drawn as its kind (a table, a row), with its facts, whose
    /// looks are the kind's (its factStyles: a key's underline, a partial key's dotted one, a
    /// derived attribute's dashes; the canvas draws only the underline, the draw.io export writes
    /// them back on imported cells: underlines and dashes on a Chen ellipse or a text cell,
    /// underlines on a table row) and marks (`PK`). draw.io's looks beyond them stay: an
    /// attribute's text colour and size and a fontStyle that is more than its facts' (bold on a row
    /// that is no key, an underline not bold on a key row), and a table row's key column width and
    /// name cell width
    /// (`drawio.keyWidth`, `drawio.nameWidth`) and the column's text where it says more than the
    /// facts (`drawio.key`, `FK1`), which the draw.io export draws back. `shape` is copied: cells
    /// that share an id share it.
    void apply_er_shape(ElementInit& init, const drawio_er::Shape& shape, const std::string& alias)
    {
        init.kind = alias + ':' + shape.kind;
        if (shape.kind == "category") {
            // Its mark (d, o, a cup) is its facts', drawn by the kind; its name is the
            // discriminator, if any, and its look draw.io's colours. Its id is its stem entity's
            // with `Set` (the importer sets it once that is added), and never its name, which the
            // kind would hide as a name not written; without a discriminator, its name is its id's
            // once it is added.
            init.name = shape.name.value_or("");
            init.local = init.name == "category" ? "set" : "category";
            if (init.properties) {
                init.properties->erase("drawio.label");
            }
            Style kept;
            if (init.style) {
                for (const char* k : { "fill", "stroke", "strokeWidth", "fontColor" }) {
                    if (const std::string* v = init.style->find(k)) {
                        kept.set(k, *v);
                    }
                }
            }
            init.style = kept.empty() ? std::nullopt : std::optional<Style>(std::move(kept));
        } else if (shape.name) {
            init.name = *shape.name;
            init.local = init.name.substr(0, init.name.find('\n'));
            if (init.properties) {
                init.properties->erase("drawio.label");
            }
        }
        init.classifiers = shape.classifiers;
        init.facts = shape.facts;
        init.shape.reset();
        if (shape.kind == "attribute") {
            Style kept;
            if (init.style) {
                for (const char* k : { "fontColor", "fontSize", "fontStyle", "dashed" }) {
                    if (const std::string* v = init.style->find(k)) {
                        kept.set(k, *v);
                    }
                }
            }
            if (shape.font_style) {
                kept.set("fontStyle", *shape.font_style);
            }
            init.style = kept.empty() ? std::nullopt : std::optional<Style>(std::move(kept));
        }
        // The kind draws a holding fact's look (its factStyles: a key underlined, a derived
        // attribute dashed), so a style key that only restates it is the kind's to draw. On a table
        // row that look is draw.io's ER palette's key row, underlined and bold (fontStyle 5, or 21
        // for a partial key), which the export writes back; a row's plain underline (4) stays its
        // own. A row with no key column is a row too.
        if (init.style) {
            for (const auto& [fact, look] :
                shape.row ? er_attribute_art().row_looks : er_attribute_art().art.fact_styles) {
                if (!fact_holds(init.facts, fact)) {
                    continue;
                }
                for (const auto& [key, value] : look) {
                    if (const std::string* own = init.style->find(key); own && *own == value) {
                        init.style->erase(key);
                    }
                }
            }
        }
        if (init.style && init.style->empty()) {
            init.style.reset(); // all its kind's: nothing to print
        }
        if (shape.key && init.properties) {
            if (*shape.key != marks_text(shape.facts, er_attribute_art().art.marks)) {
                init.properties->set("drawio.key", *shape.key);
            }
            init.properties->set("drawio.keyWidth", js_number_string(round2(shape.key_width)));
            init.properties->set("drawio.nameWidth", js_number_string(round2(shape.name_width)));
        }
    }

    /// An er line's own style, as draw.io paints the line (`drawn`, its draw.io style; `reversed`
    /// when it is read the other way round, so that its arrowheads changed ends): an arrowhead its
    /// ends' multiplicities draw, or none, is left to the kind. A double line (`shape=link`) paints
    /// no arrowheads at all; on any other line draw.io's classic end, where the style names no
    /// endArrow, is drawn as one named (the reversed reading has written it at the start already).
    /// A solid line stays solid, as draw.io drew it (er:relates is dashed unless `identifying`,
    /// which a solid line does not say). The line's drawio.style keeps draw.io's own for the
    /// export.
    void keep_er_look(Style& style, const drawio_er::LineReading& line,
        const RelationshipEnd& source, const RelationshipEnd& target, const drawio::Values& drawn,
        bool reversed)
    {
        if (line.solid) {
            style.set("dashed", "0");
        }
        if (drawio::is_double_line(drawn)) {
            // The notation draws the double line (total participation), not the line's own style.
            for (const char* k : { "startArrow", "endArrow", "startFill", "endFill", "double" }) {
                style.erase(k);
            }
            return;
        }
        if (!reversed && !value_of(drawn, "endArrow")) {
            style.set("endArrow", "classic");
        }
        for (const auto& [arrow, fill, end] : { std::tuple { "startArrow", "startFill", &source },
                 std::tuple { "endArrow", "endFill", &target } }) {
            const std::string* painted = style.find(arrow);
            if (!painted) {
                continue;
            }
            if (*painted == "none" || painted->empty()
                || (end->multiplicity
                    && drawio_er::arrow_multiplicity(*painted) == end->multiplicity)) {
                style.erase(arrow);
                style.erase(fill);
            }
        }
    }

} // namespace

namespace {

    /// A colour's everyday name, from its hue: "blue" for draw.io's `#dae8fc` and `#6c8ebf` alike,
    /// "grey" for an unsaturated one. Nothing for what is not hex or a web colour name.
    std::optional<std::string> colour_word(std::string_view colour)
    {
        const auto rgb = color_rgb(colour);
        if (!rgb) {
            return std::nullopt;
        }
        auto channel
            = [&](int i) { return static_cast<double>((*rgb >> (8 * (2 - i))) & 0xFFU) / 255; };
        const double r = channel(0), g = channel(1), b = channel(2);
        const double hi = std::max({ r, g, b }), lo = std::min({ r, g, b }), light = (hi + lo) / 2,
                     range = hi - lo;
        const double saturation = range == 0 ? 0 : range / (1 - std::abs(2 * light - 1));
        if (saturation < 0.15 || range < 0.03) {
            return light > 0.97 ? "white" : light < 0.15 ? "black" : "grey";
        }
        double hue = hi == r ? std::fmod((g - b) / range, 6.0)
            : hi == g        ? (b - r) / range + 2
                             : (r - g) / range + 4;
        hue *= 60;
        if (hue < 0) {
            hue += 360;
        }
        for (const auto& [below, word] :
            std::initializer_list<std::pair<double, const char*>> { { 15, "red" }, { 45, "orange" },
                { 65, "yellow" }, { 160, "green" }, { 190, "teal" }, { 250, "blue" },
                { 290, "purple" }, { 335, "pink" }, { 361, "red" } }) {
            if (hue < below) {
                return std::string(word);
            }
        }
        return std::nullopt;
    }

    /// Moves each item's shape and style into style blocks, where the text writes a look: what
    /// items share into one `style tag "…"` block a look (`style relationship tag "…"` for a line),
    /// named by its colour and shape ("blue ellipse", "green dashed line"), with the tag on the
    /// items that have it, and what is one item's alone (is_item_style_key) into a block that names
    /// it. A view reads the blocks back as the item's own look (ImportedLooks).
    void share_looks(Model& model)
    {
        std::set<std::string, std::less<>> taken;
        for (const auto& e : model.elements) {
            taken.insert(e.tags.begin(), e.tags.end());
        }
        for (const auto& r : model.relationships) {
            taken.insert(r.tags.begin(), r.tags.end());
        }
        // Each look's tag, by the shape its name gives and its keys in key order (two looks are one
        // whatever their keys' order, and a look on two shapes is two, so that a name says the
        // shape).
        using Keys = std::map<std::string, std::string, std::less<>>;
        std::array<std::map<std::pair<std::string, Keys>, std::string>, 2> looks; // elements, lines
        // An item's look in two: what others may share, and what is its own.
        struct Parts {
            Style shared, own;
        };
        auto parts_of = [](const std::optional<Style>& style) {
            Parts out;
            if (style) {
                for (const auto& [k, v] : *style) {
                    (is_item_style_key(k) ? out.own : out.shared).set(k, v);
                }
            }
            return out;
        };
        std::vector<StyleRule> naming; // the blocks that name an item, after the shared ones
        auto name_own = [&](const std::string& id, Style own) {
            if (!own.empty()) {
                naming.push_back({ StyleTarget::Elements, id, std::nullopt, std::move(own) });
            }
        };
        std::map<std::string, int, std::less<>> next_number; // the next number to try for each name
        auto tag_for
            = [&](const Style& shared, bool line, const std::string& base) -> const std::string& {
            std::pair<std::string, Keys> keys { base, Keys(shared.begin(), shared.end()) };
            auto& known = looks[line ? 1 : 0];
            if (auto it = known.find(keys); it != known.end()) {
                return it->second;
            }
            // Numbered from where the last look of this name stopped: counting up from 2 for each
            // would grow with the square of the looks that share a name.
            std::string name = base;
            for (int& n = next_number.try_emplace(base, 2).first->second; taken.contains(name);
                ++n) {
                name = base + " " + std::to_string(n);
            }
            taken.insert(name);
            StyleRule rule;
            rule.target = line ? StyleTarget::Relationships : StyleTarget::Elements;
            rule.tag = name;
            rule.style = shared;
            model.styles.push_back(std::move(rule));
            return known.emplace(std::move(keys), std::move(name)).first->second;
        };
        auto word = [](const Style& style, std::initializer_list<const char*> keys,
                        const char* otherwise) {
            for (const char* k : keys) {
                if (const std::string* v = style.find(k)) {
                    if (auto w = colour_word(*v)) {
                        return *w;
                    }
                }
            }
            return std::string(otherwise);
        };
        // The word for a key the style turns on ("dashed ", "double "), or nothing.
        auto flag = [](const Style& style, const char* key) {
            const std::string* v = style.find(key);
            return v && *v == "1" ? std::string(key) + " " : std::string();
        };
        std::vector<Element> elements;
        elements.reserve(model.elements.size());
        for (const auto& e : model.elements) {
            if (!e.style && !e.shape) {
                continue;
            }
            Parts look = parts_of(e.style);
            name_own(e.id, std::move(look.own));
            Style& shared = look.shared;
            Element tagged = e;
            tagged.style.reset();
            tagged.shape.reset();
            if (shared.empty() && !e.shape) {
                elements.push_back(std::move(tagged));
                continue;
            }
            // The shape it is drawn as, else its kind, without a library's alias (`er:entity` →
            // entity), in the DSL's own word ("blue rect"); with no colon, npos + 1 is 0 and the
            // whole name stays.
            const std::string& drawn = e.shape ? *e.shape : e.kind;
            std::string shape = drawn.substr(drawn.rfind(':') + 1);
            std::replace(shape.begin(), shape.end(), '_', ' ');
            const std::string name = word(shared, { "fill", "stroke" }, "plain") + " "
                + flag(shared, "dashed") + shape;
            if (e.shape) {
                Style with_shape { { "shape", *e.shape } }; // first, as the text reads best
                for (const auto& [k, v] : shared) {
                    with_shape.set(k, v);
                }
                shared = std::move(with_shape);
            }
            tagged.tags.push_back(tag_for(shared, false, name));
            elements.push_back(std::move(tagged));
        }
        for (auto& e : elements) {
            std::string id = e.id; // before the move: the order arguments are built in is not fixed
            model.elements.set(std::move(id), std::move(e));
        }
        std::vector<Relationship> lines;
        lines.reserve(model.relationships.size());
        for (const auto& r : model.relationships) {
            if (!r.style) {
                continue;
            }
            Parts look = parts_of(r.style);
            name_own(r.id, std::move(look.own));
            const Style& shared = look.shared;
            Relationship tagged = r;
            tagged.style.reset();
            if (shared.empty()) {
                lines.push_back(std::move(tagged));
                continue;
            }
            tagged.tags.push_back(tag_for(shared, true,
                word(shared, { "stroke" }, "black") + " " + flag(shared, "dashed")
                    + flag(shared, "double") + "line"));
            lines.push_back(std::move(tagged));
        }
        for (auto& r : lines) {
            std::string id = r.id;
            model.relationships.set(std::move(id), std::move(r));
        }
        if (!naming.empty()) {
            std::vector<StyleRule>& styles = model.styles.edit();
            styles.insert(styles.end(), std::make_move_iterator(naming.begin()),
                std::make_move_iterator(naming.end()));
        }
    }

} // namespace

void drop_drawio_properties(Model& model)
{
    // drawio.id goes too: it is only the cell's id, which a trip back to draw.io keeps; the look is
    // the drawio theme's (is_drawio_theme).
    auto bookkeeping = [](const auto& property) { return is_drawio_property(property.first); };
    auto strip = [&](auto& items) {
        std::vector<std::string> ids;
        for (const auto& item : items) {
            if (std::ranges::any_of(item.properties, bookkeeping)) {
                ids.push_back(item.id);
            }
        }
        for (const std::string& id : ids) {
            auto item = *items.find(id);
            Properties kept;
            for (const auto& property : item.properties) {
                if (!bookkeeping(property)) {
                    kept.set(property.first, property.second);
                }
            }
            item.properties = std::move(kept);
            items.set(id, std::move(item));
        }
    };
    strip(model.elements);
    strip(model.relationships);
}

namespace {

    /// A UML page's ports, by cell id, each with the shape it is on.
    using EdgeOwners = std::map<std::string_view, const Cell*, std::less<>>;

    /// The shape each of a UML page's pins and entry and exit points is drawn on the edge of: the
    /// smallest one whose edge its box reaches and that is larger than it. None for a port that
    /// holds cells of its own, which a port cannot.
    template <typename IndexOf, typename BoundsOf>
    EdgeOwners uml_edge_owners(
        const PageReading& reading, const IndexOf& index_of, const BoundsOf& bounds_of)
    {
        struct Placed {
            const Cell* cell;
            Box box;
            bool named_port = false; // a port of a component only
        };
        EdgeOwners owners;
        if (!reading.uml.uml) {
            return owners;
        }
        std::vector<Placed> ports, shapes;
        std::vector<const Cell*> others;
        for (const Cell* v : reading.kept) {
            const std::size_t f = reading.fact_of[index_of(*v)];
            if (f == PageReading::kNoFact) {
                continue; // a class box's row
            }
            const auto kind = drawio_uml::vertex_kind(reading.facts[f], reading.uml);
            const bool named_port
                = !kind && drawio_uml::is_named_port_square(reading.facts[f], reading.uml);
            if (!named_port && (!kind || !drawio_uml::is_port(kind->kind))) {
                // A component's corner icon is no owner: a port across the edge may touch it.
                const std::string* shape = value_of(v->style, "shape");
                const bool icon = shape && (*shape == "module" || *shape == "component")
                    && reading.facts[f].label.empty() && reading.facts[f].width <= 30
                    && reading.facts[f].height <= 30;
                if (!icon && (!kind || kind->kind != "comment")) {
                    others.push_back(v);
                }
            } else if (!reading.containers.contains(v->id)) {
                if (const auto box = bounds_of(*v)) {
                    ports.push_back({ v, *box, named_port });
                }
            }
        }
        if (ports.empty()) {
            return owners; // most UML pages: no other box is worked out
        }
        for (const Cell* v : others) {
            const bool drawn = std::ranges::none_of(v->names,
                [](const std::string& name) { return name == "text" || name == "group"; });
            if (const auto box = drawn ? bounds_of(*v) : std::nullopt) {
                shapes.push_back({ v, *box });
            }
        }
        // The smallest first, so the first a port reaches is its owner.
        std::ranges::stable_sort(shapes, { }, [](const Placed& s) { return s.box.area(); });
        constexpr double kReach = 1; // a port drawn beside the edge, a rounding away from it
        // draw.io's templates draw a component as a box headed «component», which reads as a class.
        auto is_component = [&](const Cell& shape) {
            const auto cb = reading.class_boxes.find(shape.id);
            const auto kind = cb != reading.class_boxes.end()
                ? std::optional(cb->second.kind)
                : drawio_uml::vertex_kind(
                      reading.facts[reading.fact_of[index_of(shape)]], reading.uml);
            return kind
                && (kind->kind == "component"
                    || std::ranges::any_of(kind->classifiers, [](const std::string& keyword) {
                           return ascii_iequals(keyword, "component");
                       }));
        };
        for (const auto& [port, p, named_port] : ports) {
            const auto owner = std::ranges::find_if(shapes, [&](const Placed& shape) {
                const Box& b = shape.box;
                const bool larger = b.width > p.width && b.height > p.height;
                const bool meets = p.x <= b.x + b.width + kReach && p.x + p.width >= b.x - kReach
                    && p.y <= b.y + b.height + kReach && p.y + p.height >= b.y - kReach;
                const bool inside = p.x > b.x + kReach && p.x + p.width < b.x + b.width - kReach
                    && p.y > b.y + kReach && p.y + p.height < b.y + b.height - kReach;
                return larger && meets && !inside;
            });
            if (owner != shapes.end() && (!named_port || is_component(*owner->cell))) {
                owners.emplace(port->id, owner->cell);
            }
        }
        return owners;
    }

    /// What a page's vertices mean in Google Cloud (drawio_gcp::read_page) and in AWS
    /// (drawio_aws::read_page).
    struct CloudPages {
        drawio_gcp::Page gcp;
        drawio_aws::Page aws;
    };

    /// What a page's vertices mean in Google Cloud and AWS, and `ordered` sorted so that a zone or
    /// group goes before the boxes drawn inside it, and a draw.io container (or a C4 boundary,
    /// `c4_holder`) before its cells, as they were. Leaves `ordered` alone on a page with no zone.
    template <typename LabelAt, typename IsLayer>
    CloudPages read_cloud_pages(const std::vector<const Cell*>& vertices, LabelAt&& label_at,
        IsLayer&& is_layer, std::vector<const Cell*>& ordered,
        const std::map<std::string_view, std::string_view, std::less<>>& c4_holder)
    {
        std::vector<drawio_gcp::Vertex> seen;
        seen.reserve(vertices.size());
        for (const Cell* v : vertices) {
            drawio_gcp::Vertex g { .id = v->id,
                .parent = v->parent ? std::string_view(*v->parent) : std::string_view(),
                .names = &v->names,
                .style = &v->style,
                .label = label_at(*v) };
            if (v->geometry && !v->geometry->relative) {
                g.box = true;
                g.x = v->geometry->x;
                g.y = v->geometry->y;
                g.width = v->geometry->width;
                g.height = v->geometry->height;
            }
            seen.push_back(g);
        }
        CloudPages pages { drawio_gcp::read_page(seen), drawio_aws::read_page(seen) };
        if (pages.gcp.holder.empty() && pages.aws.holder.empty()) {
            return pages;
        }
        // Each cell's depth under the cells it is in: its zone, else its C4 boundary, else its
        // draw.io container. A zone holds a strictly larger sibling's box, so the chains end; the
        // walk keeps its own stack, and a broken file's cycle counts as 0.
        std::unordered_map<std::string_view, const Cell*> by_id;
        for (const Cell* v : ordered) {
            by_id.try_emplace(v->id, v);
        }
        auto up = [&](const Cell* v) -> const Cell* {
            std::string_view holder;
            if (auto z = pages.gcp.holder.find(v->id); z != pages.gcp.holder.end()) {
                holder = z->second;
            } else if (auto g = pages.aws.holder.find(v->id); g != pages.aws.holder.end()) {
                holder = g->second;
            } else if (auto c = c4_holder.find(v->id); c != c4_holder.end()) {
                holder = c->second;
            } else if (v->parent && !is_layer(v->parent)) {
                holder = *v->parent;
            }
            auto found = holder.empty() ? by_id.end() : by_id.find(holder);
            return found == by_id.end() ? nullptr : found->second;
        };
        std::unordered_map<const Cell*, int> depth; // -1 while on the walk
        std::vector<const Cell*> path;
        for (const Cell* v : ordered) {
            path.clear();
            int base = 0;
            for (const Cell* at = v; at; at = up(at)) {
                auto [known, fresh] = depth.try_emplace(at, -1);
                if (!fresh) {
                    base = known->second + 1; // a cycle meets -1: counted from 0
                    break;
                }
                path.push_back(at);
            }
            for (auto it = path.rbegin(); it != path.rend(); ++it) {
                depth[*it] = base++;
            }
        }
        std::ranges::stable_sort(ordered, { }, [&](const Cell* v) { return depth.at(v); });
        return pages;
    }

} // namespace

namespace {

    /// import_drawio's work: the file's pages read, the flowchart connectors joined across them
    /// decided, each page imported in its turn, then what spans pages (the joined connectors, C4
    /// instances, the views) and the notes on what the import read.
    class DrawioImport {
    public:
        /// An import of one file. `bytes` must outlive it.
        DrawioImport(std::string_view bytes, const DrawioOptions& opts)
            : bytes_(bytes)
            , options(opts)
        {
        }
        DrawioImport(const DrawioImport&)
            = delete; // pages, cells and readings point into its members
        DrawioImport& operator=(const DrawioImport&) = delete;

        /// The import, once.
        [[nodiscard]] ImportResult run() &&;

    private:
        // C4 instances on deployment pages: the element, and the name and kind of what it is an
        // instance of.
        struct C4Instance {
            ElementId id;
            std::string name, kind;
        };
        struct Page {
            std::string name;
            const XmlNode* model;
        };
        // Flowchart connectors (draw.io's on-page circles and off-page pentagons) that the import
        // joins into the line they stand for: see prescan_connectors.
        struct ConnectorHalf {
            std::size_t page = 0;
            Endpoint step; // the step the line leaves or reaches
            std::string kind; // that step's flowchart kind, if any
            const Cell* edge = nullptr; // the line as drawn (page_cells lives to the end)
            RelationshipInit rel; // and as it was read
        };
        struct ConnectorPair {
            std::vector<ConnectorHalf> from,
                to; // the halves the line leaves a step by and reaches one by
        };
        struct PageConnectors {
            std::unordered_map<std::string_view, std::pair<bool, std::string>>
                joined; // connector → (off-page, label)
            std::unordered_set<std::string_view> halves; // the lines into or out of them
        };

        /// The alias of the c4, aws or gcp library, which the first call adds to the document's
        /// uses.
        [[nodiscard]] const std::string& c4_alias();
        [[nodiscard]] const std::string& aws_alias();
        [[nodiscard]] const std::string& gcp_alias();
        double& stat(std::string_view key);
        [[nodiscard]] ImportResult finish();

        /// The file's pages, decompressed within the shared budget, with the per-page vectors sized
        /// for them; false when it is no draw.io file.
        [[nodiscard]] bool read_pages();
        /// Reads early the pages that may draw a connector, and decides which connectors are
        /// joined.
        void prescan_connectors();
        /// Imports a page's cells, then lets them go unless a joined connector still needs them.
        void import_page(std::size_t page_index);
        /// Each connector's halves join into the line it stands for, drawn as a connector by the
        /// views of the pages its halves were on.
        void join_connectors();
        /// A C4 instance is `of` the element of its name and kind that is no instance: draw.io
        /// draws an instance as a copy of its container's box, on another page. Pages repeat boxes,
        /// so of several the ones inside another element (a system, on the container page) count;
        /// any other number than one is unmatched.
        void match_c4_instances();
        /// Each page's view, once its connectors are joined.
        void add_views();
        /// The notes on what the import read, in one wording each.
        void add_notes();

        std::string_view bytes_;
        const DrawioOptions& options;
        const bool keep = options.keep_geometry;
        ModelBuilder b;
        std::vector<std::pair<std::string, int>> unknown_shapes, unknown_styles;
        std::vector<std::pair<std::string, double>> stats { { "pages", 0 }, { "vertices", 0 },
            { "edges", 0 }, { "elements", 0 }, { "relationships", 0 }, { "anchors", 0 },
            { "hidden", 0 }, { "stencils", 0 }, { "artwork", 0 }, { "flowchart symbols", 0 },
            { "flowchart lines", 0 }, { "flowchart connectors", 0 }, { "loop lines", 0 },
            { "attachments", 0 } };
        double uml_shapes = 0, uml_lines = 0; // read as the uml library's kinds
        double scenario_pages = 0, scenario_messages = 0; // sequence diagrams read as scenarios
        double er_shapes = 0, er_lines = 0; // read as the er library's kinds
        double er_moved = 0; // labels at a relationship's end that are no multiplicity
        double er_subset_marks = 0; // EER's subset marks on subtype lines, which no kind draws yet
        double er_stems = 0; // specialization circles' stems, which their sets draw
        double er_stem_labels
            = 0; // stems whose labels besides the discriminator became the set's description
        double er_anchors = 0; // Barker's anchors, read as their supertype's name
        double er_overruled = 0; // UML pages that would be entity relation pages too
        double self_lines = 0; // lines from a shape to itself, which DiaDraw does not draw yet
        double bpmn_shapes = 0, bpmn_lines = 0; // read as the bpmn library's kinds
        double c4_shapes = 0, c4_lines = 0; // read from draw.io's C4 data (drawio_c4)
        double c4_own_labels = 0; // C4 cells whose label says more than their data
        std::vector<C4Instance> c4_instances;
        std::string c4_library; // the c4 library's alias, once a kind or shape of it is used
        std::string aws_library; // the aws library's alias, once a kind of it is used (drawio_aws)
        std::string gcp_library; // the gcp library's alias, once a kind of it is used (drawio_gcp)
        double bpmn_participants = 0; // choreography participants drawn without a pool
        double bpmn_borrowed
            = 0; // BPMN shapes on other pages (a UML final node), read as bpmn kinds
        std::vector<std::string> bpmn_approximate; // shapes BPMN does not define, by their cell id
        std::vector<std::string>
            unattached_boundaries; // boundary events on no activity, by cell id
        std::vector<std::string>
            loose_ports; // UML pins and points read as plain shapes, by cell id
        const DrawioIndex* stencil_index = options.stencils;
        bool collapsed_seen = false;

        // The pages and what keeps them alive.
        std::unique_ptr<XmlNode> doc;
        std::vector<std::unique_ptr<XmlNode>> inflated; // keeps decompressed pages alive
        std::vector<Page> pages;

        // Per page, by its index.
        std::vector<std::vector<Cell>> page_cells;
        std::vector<bool> read_early;
        std::map<std::tuple<bool, std::size_t, std::string>, ConnectorPair>
            connector_pairs; // (off-page, page, label)
        std::vector<std::optional<ViewInit>> page_views; // added once connectors are joined
        std::vector<PageConnectors> page_connectors;
        // Each page's vertex labels by cell index, when the pre-scan worked them out, for its own
        // pass.
        std::vector<std::vector<std::string>> page_labels;
        // And how it read each page it looked at (views into the page's cells and labels, which
        // live on).
        std::vector<std::optional<PageReading>> page_readings;
        std::vector<std::map<std::string, const Cell*, std::less<>>> page_by_id;
    };

    const std::string& DrawioImport::c4_alias()
    {
        if (c4_library.empty()) {
            c4_library = b.use_library("c4", "*", "c4");
        }
        return c4_library;
    }

    /// The alias of the aws library, which is imported at the first call.
    const std::string& DrawioImport::aws_alias()
    {
        if (aws_library.empty()) {
            const std::string name(kAwsLibrary);
            aws_library = b.use_library(name, "*", name);
        }
        return aws_library;
    }

    /// The alias of the gcp library, which is imported at the first call.
    const std::string& DrawioImport::gcp_alias()
    {
        if (gcp_library.empty()) {
            const std::string name(kGcpLibrary);
            gcp_library = b.use_library(name, "*", name);
        }
        return gcp_library;
    }

    /// The count of a statistic, by a key that must be there.
    double& DrawioImport::stat(std::string_view key)
    {
        for (auto& [k, v] : stats) {
            if (k == key) {
                return v;
            }
        }
        assert(false && "every stat has its key in `stats`");
        return stats.front().second;
    }

    /// Ends the import: gives cells that look alike one shared style rule, drops the draw.io
    /// properties unless they are to be kept, and fills in the report.
    ImportResult DrawioImport::finish()
    {
        ImportResult r = b.result();
        share_looks(r.model);
        if (!options.keep_properties) {
            drop_drawio_properties(r.model);
        }
        r.report.unknown_shapes = unknown_shapes;
        r.report.unknown_styles = unknown_styles;
        r.report.stats = stats;
        return r;
    }

    bool DrawioImport::read_pages()
    {
        // Local: the parsed document owns its text, so the decompressed file goes before the pages
        // are read.
        const DrawioFile file = read_drawio_file(bytes_, options.max_inflated);
        if (!file.xml) {
            b.drop(file.problem.value_or("Not a draw.io file"));
            return false;
        }
        doc = parse_xml(*file.xml);
        // Everything one import decompresses (the file, then each compressed page) shares one
        // budget, counted before URI decoding, so many pages cannot add up to more than one could.
        std::size_t budget = options.max_inflated - std::min(options.max_inflated, file.inflated);
        walk_xml(*doc, [&](const XmlNode& node) {
            if (node.name != "diagram") {
                return;
            }
            std::string name = node.attr("name") ? *node.attr("name")
                                                 : "Page-" + std::to_string(pages.size() + 1);
            if (const XmlNode* inline_model = node.child("mxGraphModel")) {
                pages.push_back({ name, inline_model });
            } else if (!js_trim(node.text).empty()) {
                std::size_t page_size = 0;
                auto xml = inflate_page(node.text, budget, &page_size);
                if (!xml) {
                    if (is_too_large(xml.error())) {
                        b.drop("Page \"" + name
                            + "\" could not be decompressed: the file would decompress to more "
                              "than "
                            + describe_size(options.max_inflated) + " in all");
                    } else {
                        b.drop("Page \"" + name + "\" could not be decompressed");
                    }
                    return;
                }
                budget -= std::min(budget, page_size);
                auto inner = parse_xml(*xml);
                const XmlNode* model = inner->child("mxGraphModel");
                if (model) {
                    pages.push_back({ name, model });
                    inflated.push_back(std::move(inner));
                } else {
                    b.drop("Page \"" + name + "\" has no diagram");
                }
            }
        });
        if (pages.empty()) {
            const XmlNode* bare = nullptr;
            walk_xml(*doc, [&](const XmlNode& n) {
                if (!bare && n.name == "mxGraphModel") {
                    bare = &n;
                }
            });
            if (bare) {
                pages.push_back({ "Page-1", bare });
            }
        }
        if (pages.empty()) {
            b.drop("No draw.io diagram found; nothing imported");
        }
        // Sized once: nothing adds a page later, so views into these stay valid.
        page_cells.resize(pages.size());
        read_early.assign(pages.size(), false);
        page_views.resize(pages.size());
        page_connectors.resize(pages.size());
        page_labels.resize(pages.size());
        page_readings.resize(pages.size());
        page_by_id.resize(pages.size());
        return true;
    }

    void DrawioImport::prescan_connectors()
    {
        // Only a page that may draw a connector is read before the others: its connectors are
        // joined across pages, and its cells live until they are. Every other page is read in its
        // turn and let go after it, so the import holds one such page at a time.
        auto may_draw_connector = [](const XmlNode& model) {
            bool any = false;
            walk_xml(model, [&](const XmlNode& n) {
                if (any) {
                    return;
                }
                if (const std::string* s = n.attr("style")) {
                    any = s->find("page_reference") != std::string::npos
                        || s->find("offPageConnector") != std::string::npos
                        || s->find("ellipse") != std::string::npos;
                }
            });
            return any;
        };
        for (std::size_t p = 0; p < pages.size(); ++p) {
            if (may_draw_connector(*pages[p].model)) {
                page_cells[p] = cells_of(*pages[p].model);
                read_early[p] = true;
            }
        }
        // Flowchart connectors (draw.io's on-page circles and off-page pentagons) that the import
        // joins into the line they stand for: on a page by their label, and off-page ones across
        // pages. A label's connectors are joined when lines go into one or more of them and out of
        // exactly one, by exactly one line, so each line in has one line out to join. Decided over
        // every page first, from the same flows on both sides, so no half waits for a partner that
        // is never joined.
        struct Candidate {
            std::size_t page;
            const Cell* cell;
            bool leaves; // lines leave it (the line's second half), else reach it
            std::vector<const Cell*> lines;
        };
        std::map<std::tuple<bool, std::size_t, std::string>, std::vector<Candidate>> candidates;
        for (std::size_t p = 0; p < page_cells.size(); ++p) {
            const std::vector<Cell>& cells = page_cells[p];
            // A cheap look first: a page with no connector shape is not read here.
            if (std::ranges::none_of(cells, [](const Cell& c) {
                    if (!c.vertex) {
                        return false;
                    }
                    const auto m = drawio_flowchart::mark_of({ c.names, c.style });
                    return m == drawio_flowchart::Mark::on_page
                        || m == drawio_flowchart::Mark::off_page;
                })) {
                continue;
            }
            // Only on a page its own pass reads as a flowchart, read here as that pass reads it
            // (and the reading kept for it), and of the cells that pass keeps.
            std::map<std::string, const Cell*, std::less<>>& by_id = page_by_id[p];
            for (const auto& c : cells) {
                by_id[c.id] = &c;
            }
            const PageReading& reading
                = page_readings[p].emplace(read_page(cells, by_id, page_labels[p]));
            if (!reading.flowchart) {
                continue;
            }
            // A vertex id drawn twice is left alone: which cell a line's end names is not certain.
            std::unordered_map<std::string_view, int> drawn;
            for (const Cell* v : reading.vertices) {
                ++drawn[v->id];
            }
            std::unordered_map<std::string_view, const Cell*> vertex;
            for (const Cell* v : reading.kept) {
                if (drawn[v->id] == 1) {
                    vertex.emplace(v->id, v);
                }
            }
            std::unordered_map<std::string_view, drawio_flowchart::Mark> marks;
            for (const auto& [id, c] : vertex) {
                if (const auto m = drawio_flowchart::mark_of({ c->names, c->style });
                    m == drawio_flowchart::Mark::on_page || m == drawio_flowchart::Mark::off_page) {
                    marks.emplace(id, m);
                }
            }
            if (marks.empty()) {
                continue;
            }
            // Flows: lines between two kept vertices (not edge labels), neither a comment, and not
            // both connectors.
            auto step = [&](const std::optional<std::string>& id) -> const Cell* {
                if (!id) {
                    return nullptr;
                }
                auto it = vertex.find(*id);
                if (it == vertex.end()
                    || drawio_flowchart::is_comment({ it->second->names, it->second->style })) {
                    return nullptr;
                }
                return it->second;
            };
            std::unordered_map<std::string_view,
                std::pair<std::vector<const Cell*>, std::vector<const Cell*>>>
                lines;
            for (const auto& c : cells) {
                if (!c.edge) {
                    continue;
                }
                const Cell* from = step(c.source);
                const Cell* to = step(c.target);
                if (!from || !to || (marks.contains(from->id) && marks.contains(to->id))) {
                    continue;
                }
                lines[to->id].first.push_back(&c);
                lines[from->id].second.push_back(&c);
            }
            for (const auto& [id, m] : marks) {
                auto it = lines.find(id);
                if (it == lines.end() || it->second.first.empty() == it->second.second.empty()) {
                    continue;
                }
                const Cell& c = *vertex.at(id);
                std::string label = c.label();
                if (label.empty()) {
                    continue;
                }
                const bool off = m == drawio_flowchart::Mark::off_page;
                const bool leaves = it->second.first.empty();
                candidates[{ off, off ? 0 : p, std::move(label) }].push_back(
                    Candidate { p, &c, leaves, leaves ? it->second.second : it->second.first });
            }
        }
        for (const auto& [where, found] : candidates) {
            const auto out
                = std::ranges::count_if(found, [](const Candidate& c) { return c.leaves; });
            if (out != 1 || std::cmp_equal(out, found.size())) {
                continue;
            }
            if (std::ranges::any_of(
                    found, [](const Candidate& c) { return c.leaves && c.lines.size() != 1; })) {
                continue;
            }
            for (const Candidate& c : found) {
                PageConnectors& on = page_connectors[c.page];
                on.joined.emplace(c.cell->id, std::pair { std::get<0>(where), std::get<2>(where) });
                for (const Cell* line : c.lines) {
                    on.halves.insert(line->id);
                }
            }
        }
    }

    void DrawioImport::import_page(std::size_t page_index)
    {
        const Page& page = pages[page_index];
        stat("pages")++;
        if (!read_early[page_index]) {
            page_cells[page_index] = cells_of(*page.model);
        }
        // Lines drawn through a joined connector are joined after the last page; the rest go now.
        struct LetGo {
            std::vector<Cell>& cells;
            bool keep;
            ~LetGo()
            {
                if (!keep) {
                    std::vector<Cell>().swap(cells);
                }
            }
        } let_go { page_cells[page_index], !page_connectors[page_index].joined.empty() };
        std::vector<Cell>& cells = page_cells[page_index];
        // A later cell with the same id wins, as in a Map; built here unless the pre-scan built it.
        std::map<std::string, const Cell*, std::less<>> by_id = std::move(page_by_id[page_index]);
        if (by_id.empty()) {
            for (const auto& c : cells) {
                by_id[c.id] = &c;
            }
        }
        auto find_id = [&](std::string_view id) -> const Cell* {
            auto it = by_id.find(id);
            return it == by_id.end() ? nullptr : it->second;
        };
        auto find = [&](const std::optional<std::string>& id) -> const Cell* {
            return id ? find_id(*id) : nullptr;
        };
        auto key = [&](std::string_view id) {
            return std::to_string(page_index) + ":" + std::string(id);
        };
        // A key for an element the import makes up, which no draw.io cell id (any text) may take.
        auto fresh_key = [&](const std::string& id) {
            std::string candidate = id;
            for (int n = 2; b.has(key(candidate)) || by_id.count(candidate); ++n) {
                candidate = id + "#" + std::to_string(n);
            }
            return key(candidate);
        };
        // Any parent that is neither a vertex nor an edge is a layer (or the root).
        auto is_layer = [&](const std::optional<std::string>& id) {
            const Cell* c = find(id);
            return !c || (!c->vertex && !c->edge);
        };
        std::vector<const Cell*> layers;
        for (const auto& c : cells) {
            if (!c.vertex && !c.edge && c.parent && by_id.count(*c.parent)) {
                layers.push_back(&c);
            }
        }
        auto layer_of = [&](const Cell& c) -> const Cell* {
            const Cell* cur = &c;
            int guard = 0;
            while (cur && !is_layer(cur->parent) && guard++ < 10000) {
                cur = find(cur->parent);
            }
            return cur && cur->parent ? find(cur->parent) : nullptr;
        };
        // A vertex's position in its parent. A relative one (an icon pinned to its container's
        // corner) sits at a fraction of the parent's size plus its offset.
        auto local = [&](const Cell& c) -> Point {
            const Geo& g = *c.geometry;
            if (!g.relative) {
                return { g.x, g.y };
            }
            const Cell* parent = find(c.parent);
            if (!parent || !parent->vertex || !parent->geometry) {
                return { 0, 0 };
            }
            return { g.x * parent->geometry->width + g.offset.x,
                g.y * parent->geometry->height + g.offset.y };
        };
        // Absolute position of a vertex's origin: the sum of its containers' positions.
        auto origin = [&](const std::optional<std::string>& id) {
            Point o { 0, 0 };
            int guard = 0;
            for (const Cell* cur = find(id); cur && cur->vertex && guard++ < 10000;
                cur = find(cur->parent)) {
                if (cur->geometry) {
                    Point at = local(*cur);
                    o.x += at.x;
                    o.y += at.y;
                }
            }
            return o;
        };
        auto hidden = [&](const Cell& c) {
            if (!c.visible) {
                return true;
            }
            int guard = 0;
            for (const Cell* cur = find(c.parent.value_or("")); cur && guard++ < 10000;
                cur = find(cur->parent.value_or(""))) {
                if (!cur->visible) {
                    return true;
                }
                if (cur->vertex && cur->collapsed) {
                    collapsed_seen = true;
                    return true;
                }
            }
            return false;
        };

        // One end of a UML message `edge` at vertex `c`, which has a geometry: its box on the page,
        // whether it is a lifeline (and its head), and the point the edge's `prefix` (exit or
        // entry) pins it to.
        auto message_end = [&](const Cell& c, const Cell& edge, std::string_view prefix) {
            const Point o = origin(c.parent); // a layer adds nothing: it is no vertex
            const Point l = local(c);
            MessageTerminal m;
            m.x = o.x + l.x;
            m.y = o.y + l.y;
            // A negative size would turn the clamps in MessageTerminal::anchor around.
            m.width = std::max(c.geometry->width, 0.0);
            m.height = std::max(c.geometry->height, 0.0);
            m.lifeline = is_lifeline(c);
            if (m.lifeline) {
                const std::string* size = value_of(c.style, "size");
                // As the renderer reads it: a missing, negative or unreadable size is draw.io's 40.
                const double head = size && !size->empty() ? js_to_number(*size) : 40;
                m.head = std::isfinite(head) && head >= 0 ? head : 40;
            }
            auto num = [&](std::string_view suffix) -> std::optional<double> {
                const std::string* v
                    = value_of(edge.style, std::string(prefix) + std::string(suffix));
                if (!v) {
                    return std::nullopt;
                }
                const double d = js_to_number(*v);
                return std::isfinite(d) ? std::optional<double>(d) : std::nullopt;
            };
            if (auto fx = num("X"), fy = num("Y"); fx && fy) {
                m.pinned = Point { m.x + *fx * m.width + num("Dx").value_or(0),
                    m.y + *fy * m.height + num("Dy").value_or(0) };
            }
            return m;
        };

        // Labels that sit on edges (child vertices of an edge) belong to that edge. Those at an end
        // (draw.io's relative x of -1 or 1, where its UML association puts a role and a
        // multiplicity) may say what the line says about that end; see end_facts.
        std::map<std::string, std::vector<std::string>>
            edge_labels; // labels along an edge, in order
        // The first label cell along each edge, whose spot is the line's label's when it is the
        // only text the line has (the edge's own value empty, or read as an end's).
        std::map<std::string, const Cell*> first_edge_label;
        std::map<std::string, EndLabels> end_labels;
        for (const auto& c : cells) {
            if (!c.vertex) {
                continue;
            }
            const Cell* parent = find(c.parent);
            if (!parent || !parent->edge) {
                continue;
            }
            std::string text = c.label();
            if (text.empty()) {
                continue;
            }
            const double along = c.geometry && c.geometry->relative ? c.geometry->x : 0;
            if (along <= -kEndLabelAt) {
                end_labels[parent->id].source.push_back(std::move(text));
            } else if (along >= kEndLabelAt) {
                end_labels[parent->id].target.push_back(std::move(text));
            } else {
                first_edge_label.try_emplace(parent->id, &c);
                edge_labels[parent->id].push_back(std::move(text));
            }
        }
        // The page's vertices, class boxes, UML facts, kept cells and whether it draws a flowchart,
        // read as the connector pre-scan read them; each vertex's label is worked out once (the
        // pre-scan's, if it read them).
        // Moving the labels moves their buffer, so the reading's views into them stay valid.
        std::vector<std::string> labels = std::move(page_labels[page_index]);
        PageReading reading = page_readings[page_index] ? std::move(*page_readings[page_index])
                                                        : read_page(cells, by_id, labels);
        page_readings[page_index].reset();
        const std::vector<const Cell*>& vertices = reading.vertices;
        stat("vertices") += static_cast<double>(vertices.size());
        const std::set<std::string, std::less<>>& containers = reading.containers;
        const std::set<std::string_view, std::less<>>& bpmn_content = reading.bpmn_content;
        auto index_of = [&](const Cell& c) { return static_cast<std::size_t>(&c - cells.data()); };
        auto label_at = [&](const Cell& c) -> const std::string& { return labels[index_of(c)]; };
        // What an element keeps of its cell for the way back to draw.io: its id, style, HTML label,
        // layer and custom data.
        auto drawio_properties = [&](const Cell& v) {
            Properties properties;
            properties.set(std::string(kDrawioIdProperty), v.id);
            properties.set("drawio.style", v.style_text);
            const std::string* html = value_of(v.style, "html");
            if (html && *html == "1" && has_tag(v.value)) {
                properties.set("drawio.label", v.value);
            }
            if (const Cell* layer = layer_of(v); layers.size() > 1 && layer) {
                properties.set("drawio.layer", layer->value.empty() ? layer->id : layer->value);
            }
            for (const auto& [k, val] : v.data) {
                properties.set(k, val);
            }
            return properties;
        };
        // A page that draws only a UML sequence diagram (lifelines, the activation bars and
        // destructions on them, and messages between them) is read as a scenario: its lifelines are
        // the participants, and its messages and bars the steps, in the order they run down the
        // page. Anything else on the page (a frame, a note, a caption, a marker on a lifeline, a
        // label at a message's end, a repeated id) keeps the page as drawn.
        auto read_as_scenario = [&]() -> bool {
            if (!page_connectors[page_index].joined.empty()) {
                return false;
            }
            if (!std::ranges::any_of(vertices, [](const Cell* v) { return is_lifeline(*v); })) {
                return false;
            }
            if (reading.kept.size() != vertices.size()) {
                return false; // a repeated id: which cell a line names is not certain
            }
            auto shape_is = [](const Cell& c, std::string_view name) {
                const std::string* shape = value_of(c.style, "shape");
                return (shape && *shape == name)
                    || std::ranges::find(c.names, name) != c.names.end();
            };
            // The lifeline a cell is drawn on: the lifeline itself, or the one its bars sit on.
            auto lifeline_of = [&](const Cell* c) -> const Cell* {
                for (int guard = 0; c && c->vertex && guard < 10000; ++guard, c = find(c->parent)) {
                    if (is_lifeline(*c)) {
                        return is_layer(c->parent) ? c : nullptr;
                    }
                }
                return nullptr;
            };
            auto top_left = [&](const Cell& c) {
                const Point o = origin(c.parent), l = local(c);
                return Point { o.x + l.x, o.y + l.y };
            };
            // What the steps are made of, each at its y on the page; at one y a message comes
            // before a bar's start or end, and those before a destruction (rank).
            enum class Step { Message, Activate, Deactivate, Destroy };
            struct Event {
                double y;
                Step step;
                const Cell* cell; // the message's edge, or the bar or destruction
                const Cell* from = nullptr;
                const Cell* to = nullptr;
            };
            bool looks = false; // a colour, font, width or end mark a scenario does not keep
            // Whether a cell has a look the scenario does not keep; `found`: a message with no
            // sender.
            auto has_look = [&](const Cell& c, bool found = false) {
                for (const char* k :
                    { "fillColor", "strokeColor", "fontColor", "strokeWidth", "fontSize",
                        "fontStyle", "fontFamily", "gradientColor", "opacity", "startArrow" }) {
                    const std::string* v = value_of(c.style, k);
                    if (!v || v->empty() || *v == "none" || *v == "default" || *v == "0") {
                        continue;
                    }
                    const std::string_view name(k);
                    if (name == "opacity" && *v == "100") {
                        continue;
                    }
                    // A found message's dot is the scenario's own, and so is draw.io's own
                    // destruction's width (its palette writes strokeWidth=3).
                    if (name == "startArrow" && found) {
                        continue;
                    }
                    if (name == "strokeWidth" && *v == "3" && shape_is(c, "umlDestroy")) {
                        continue;
                    }
                    return true;
                }
                // A message's head: draw.io's call (block, classic) and asynchronous message
                // (open).
                if (const std::string* head = value_of(c.style, "endArrow");
                    c.edge && head && *head != "block" && *head != "classic" && *head != "open") {
                    return true;
                }
                return false;
            };
            std::vector<Event> events;
            events.reserve(2 * vertices.size());
            std::vector<std::pair<double, const Cell*>> lifelines; // by x
            for (const Cell* v : vertices) {
                if (hidden(*v) || !v->geometry) {
                    return false;
                }
                const Point at = top_left(*v);
                if (!std::isfinite(at.x) || !std::isfinite(at.y)
                    || !std::isfinite(v->geometry->height)) {
                    return false;
                }
                if (is_lifeline(*v)) {
                    if (!is_layer(v->parent)) {
                        return false;
                    }
                    lifelines.emplace_back(at.x, v);
                    continue;
                }
                const Cell* on = lifeline_of(find(v->parent));
                if (!on || !label_at(*v).empty()) {
                    return false;
                }
                looks = looks || has_look(*v);
                if (shape_is(*v, "umlDestroy")) {
                    events.push_back({ at.y + v->geometry->height / 2, Step::Destroy, v, on });
                    continue;
                }
                // draw.io's activation bar is a plain box: no shape and no bare style names.
                if (value_of(v->style, "shape") || !v->names.empty()) {
                    return false;
                }
                // A message into a bar's top starts it, and one out of its foot comes before its
                // end: draw.io puts both 5 pixels inside the bar.
                const double height = std::max(v->geometry->height, 0.0);
                const double inside = std::min(10.0, height / 2);
                events.push_back({ at.y + inside, Step::Activate, v, on });
                events.push_back({ at.y + height, Step::Deactivate, v, on });
            }
            // An edge's id must name it alone: its labels are found by it.
            std::set<std::string_view> edge_ids;
            for (const Cell* v : vertices) {
                edge_ids.insert(v->id);
            }
            for (const auto& c : cells) {
                if (!c.edge) {
                    continue;
                }
                // A label at an end, custom data or a repeated id (whose labels are not certain)
                // has no place on a message.
                if (hidden(c) || !c.geometry || end_labels.contains(c.id) || !c.data.empty()
                    || !edge_ids.insert(c.id).second) {
                    return false;
                }
                const Cell* source = find(c.source);
                const Cell* target = find(c.target);
                const Cell* from = lifeline_of(source);
                const Cell* to = lifeline_of(target);
                if ((source && !from) || (target && !to) || (!from && !to)) {
                    return false;
                }
                // The y it runs at, as draw.io routes it (message_route); a found or lost message's
                // at the end it has.
                const Point offset = origin(is_layer(c.parent) ? std::nullopt : c.parent);
                std::vector<Point> points;
                points.reserve(c.geometry->points.size());
                for (const auto& p : c.geometry->points) {
                    points.push_back({ offset.x + p.x, offset.y + p.y });
                }
                double y = 0;
                if (source && target) {
                    const MessageTerminal s = message_end(*source, c, "exit");
                    const MessageTerminal t = message_end(*target, c, "entry");
                    const auto route = message_route(s, t, from == to, points);
                    y = route ? route->start.y
                              : points.front().y; // no route: drawn through its waypoints
                } else {
                    const Cell& at = source ? *source : *target;
                    const MessageTerminal m = message_end(at, c, source ? "exit" : "entry");
                    const std::optional<Point>& loose
                        = source ? c.geometry->target_point : c.geometry->source_point;
                    y = m.pinned ? m.pinned->y : loose ? offset.y + loose->y : m.center_y();
                }
                if (!std::isfinite(y)) {
                    return false;
                }
                events.push_back({ y, Step::Message, &c, from, to });
            }
            if (std::ranges::none_of(
                    events, [](const Event& e) { return e.step == Step::Message; })) {
                return false;
            }
            // Through the parameter's type: MSVC 19.51 does not find `Step` itself in this body
            // (C2653).
            auto rank = [](Step s) {
                using S = decltype(s);
                return s == S::Message ? 0 : s == S::Destroy ? 2 : 1;
            };
            std::ranges::stable_sort(events, [&](const Event& a, const Event& e) {
                return a.y != e.y ? a.y < e.y : rank(a.step) < rank(e.step);
            });
            std::ranges::stable_sort(lifelines, { }, &std::pair<double, const Cell*>::first);

            // The participants, left to right, as the PlantUML importer writes them.
            std::map<const Cell*, ElementId> ids;
            std::vector<std::string> include;
            for (const auto& [x, v] : lifelines) {
                ElementInit init;
                const std::string* participant = value_of(v->style, "participant");
                const bool actor = participant && *participant == "umlActor";
                init.kind = actor ? "person" : "component";
                init.shape = actor ? "actor" : "rect";
                init.name = label_at(*v);
                const std::string first_line = init.name.substr(0, init.name.find('\n'));
                init.local = first_line.empty() ? std::string("lifeline") : first_line;
                init.properties = drawio_properties(*v);
                looks = looks || has_look(*v);
                ids.emplace(v, b.add_element(key(v->id), std::move(init)));
                include.push_back(key(v->id));
                stat("elements")++;
            }

            // The steps. A message into the head of a lifeline drawn lower than its sender, before
            // the lifeline takes any part, creates it; a destruction ends a lifeline that takes no
            // part after it. The last event each lifeline takes part in, a bar's end aside: a
            // destruction drawn inside its bar ends the bar too.
            std::map<const Cell*, std::size_t> last;
            for (std::size_t i = 0; i < events.size(); ++i) {
                if (events[i].step == Step::Deactivate) {
                    continue;
                }
                if (events[i].from) {
                    last[events[i].from] = i;
                }
                if (events[i].to) {
                    last[events[i].to] = i;
                }
            }
            std::vector<SequenceItem> steps;
            std::set<const Cell*> seen, destroyed;
            std::map<const Cell*, int> open_bars; // by lifeline
            std::size_t lost_destroys = 0;
            for (std::size_t i = 0; i < events.size(); ++i) {
                const Event& ev = events[i];
                switch (ev.step) {
                case Step::Message: {
                    const Cell& c = *ev.cell;
                    looks = looks || has_look(c, !ev.from);
                    SequenceMessage m;
                    if (ev.from) {
                        m.from = ids.at(ev.from);
                    } else {
                        m.from_end = dd::MessageEnd::Found;
                    }
                    if (ev.to) {
                        m.to = ids.at(ev.to);
                    } else {
                        m.to_end = dd::MessageEnd::Lost;
                    }
                    std::string label = label_at(c);
                    if (auto el = edge_labels.find(c.id); el != edge_labels.end()) {
                        for (const auto& text : el->second) {
                            label = label.empty() ? text : label + " " + text;
                        }
                    }
                    if (!label.empty()) {
                        m.label = std::move(label);
                    }
                    // draw.io's return is dashed; otherwise an open head is an asynchronous
                    // message.
                    const std::string* dashed = value_of(c.style, "dashed");
                    const std::string* arrow = value_of(c.style, "endArrow");
                    m.style = dashed && *dashed == "1" ? MessageStyle::Reply
                        : arrow && *arrow == "open"    ? MessageStyle::Async
                                                       : MessageStyle::Sync;
                    if (ev.from && ev.to && ev.from != ev.to && !seen.contains(ev.to)
                        && find(c.target) == ev.to) {
                        // The line takes no point above the head's foot (MessageTerminal::top), so
                        // one at the foot was drawn to the head. Only a lifeline whose head starts
                        // below the middle of its sender's was drawn lower (a pixel or two is a
                        // hand's slip).
                        const MessageTerminal head = message_end(*ev.to, c, "entry");
                        const MessageTerminal sender = message_end(*ev.from, c, "exit");
                        m.create = head.y > (sender.y + sender.top()) / 2 && ev.y <= head.top();
                    }
                    if (ev.from) {
                        seen.insert(ev.from);
                    }
                    if (ev.to) {
                        seen.insert(ev.to);
                    }
                    steps.emplace_back(std::move(m));
                    ++scenario_messages;
                    break;
                }
                case Step::Activate:
                case Step::Deactivate:
                    if (destroyed.contains(ev.from)) {
                        break; // ended by its destruction
                    }
                    seen.insert(ev.from);
                    open_bars[ev.from] += ev.step == Step::Activate ? 1 : -1;
                    steps.emplace_back(
                        SequenceActivation { ev.step == Step::Activate, ids.at(ev.from) });
                    break;
                case Step::Destroy:
                    if (last.at(ev.from) == i) {
                        // The bars it is drawn in end at it.
                        for (int k = open_bars[ev.from]; k > 0; --k) {
                            steps.emplace_back(SequenceActivation { false, ids.at(ev.from) });
                        }
                        steps.emplace_back(SequenceDestroy { ids.at(ev.from) });
                        destroyed.insert(ev.from);
                    } else {
                        ++lost_destroys;
                    }
                    break;
                }
            }
            if (lost_destroys > 0) {
                b.drop("Page \"" + page.name
                    + "\": " + js_number_string(static_cast<double>(lost_destroys))
                    + " destructions with steps after them on their lifeline, which a scenario "
                      "cannot have");
            }
            if (looks) {
                b.note("Page \"" + page.name
                    + "\" is read as a scenario: the colours, fonts, widths and end marks of its "
                      "lifelines, bars and "
                      "messages are not kept");
            }
            ViewInit view;
            view.algorithm = "sequence";
            view.include = std::move(include);
            view.sequence = std::move(steps);
            page_views[page_index] = std::move(view);
            ++scenario_pages;
            return true;
        };
        if (read_as_scenario()) {
            return;
        }
        auto& row_owner = reading.row_owner;
        auto& class_boxes = reading.class_boxes;
        const std::vector<drawio_uml::Vertex>& facts = reading.facts;
        const std::vector<std::size_t>& fact_of = reading.fact_of;
        constexpr std::size_t kNoFact = PageReading::kNoFact;
        const drawio_uml::Page& uml_page = reading.uml;
        std::map<std::string_view, std::string, std::less<>>
            uml_kinds; // cell → its uml kind, for the lines
        // An entity relation page (neither UML nor a flowchart) is read as the er library.
        const ErPage er_page = reading.er
            ? read_er(cells, vertices, labels, end_labels, find, is_layer)
            : ErPage { };
        const drawio_er::Reading& er = er_page.reading;
        if (reading.er_overruled) {
            ++er_overruled;
        }
        const std::string er_alias
            = er_page.read() ? b.use_library("er", "*", "er") : std::string();
        std::set<std::string_view, std::less<>> er_owned; // attributes nested in their tied owner

        // BPMN: whether the page draws BPMN, and draw.io's choreography activities, whose bands and
        // inner task are drawn parts of one element: like a class box's rows they are not elements,
        // and a line drawn to one of them is drawn to the activity.
        // A page that borrows only BPMN's start or end event (a UML activity diagram's final node)
        // is not BPMN (PageReading::bpmn). Those events are still read as bpmn kinds.
        const bool bpmn_page = reading.bpmn;
        std::map<std::string_view, std::string, std::less<>>
            bpmn_kinds; // cell → its bpmn kind, for the lines
        struct ChoreographyCell {
            drawio_bpmn::Choreography meaning;
            std::string name; // the inner task's label
        };
        std::map<std::string_view, ChoreographyCell, std::less<>> choreographies;
        if (bpmn_page) {
            std::map<std::string_view, std::vector<const Cell*>, std::less<>> children;
            for (const Cell* v : vertices) {
                if (v->parent && !row_owner.count(v->id)) {
                    children[*v->parent].push_back(v);
                }
            }
            for (const Cell* v : vertices) {
                auto kids = children.find(v->id);
                if (kids == children.end() || row_owner.count(v->id)) {
                    continue;
                }
                // draw.io stacks a choreography's parts: only a stack is asked about them.
                const std::string* layout = value_of(v->style, "childLayout");
                if (!layout || *layout != "stackLayout") {
                    continue;
                }
                std::vector<const drawio_bpmn::Values*> styles;
                styles.reserve(kids->second.size());
                for (const Cell* c : kids->second) {
                    styles.push_back(&c->style);
                }
                if (!drawio_bpmn::is_choreography(v->style, styles)) {
                    continue;
                }
                // The stack layout draws the parts in their order in the file, top to bottom.
                const Cell* task = nullptr;
                std::vector<drawio_bpmn::Band> bands;
                for (const Cell* c : kids->second) {
                    const std::string* shape = value_of(c->style, "shape");
                    if (shape && *shape == "mxgraph.bpmn.task2") {
                        task = c;
                        continue;
                    }
                    const std::string* fill = value_of(c->style, "fillColor");
                    bands.push_back({ label_at(*c), fill && ascii_iequals(*fill, "#c0c0c0") });
                }
                if (!task) {
                    continue; // is_choreography found exactly one
                }
                for (const Cell* c : kids->second) {
                    row_owner[c->id] = v->id;
                }
                choreographies.emplace(v->id,
                    ChoreographyCell {
                        drawio_bpmn::choreography(v->style, task->style, bands), label_at(*task) });
            }
        }
        // Boundary events not drawn inside their activity: attached `on` the activity they sit on
        // once every shape is added.
        std::vector<const Cell*> loose_boundaries;

        std::vector<std::string> include;
        std::vector<LayoutHint> hints;
        // The page's notes and free texts: the view's, not the model's (ViewInit::decorations).
        std::vector<Decoration> notes;
        // The cells a line starts or ends at. A note or a text with a line stays an element, so
        // that the line is kept: a view's note is no line's end.
        std::unordered_set<std::string_view> line_ends;
        for (const auto& c : cells) {
            if (c.edge) {
                if (c.source) {
                    line_ends.insert(*c.source);
                }
                if (c.target) {
                    line_ends.insert(*c.target);
                }
            }
        }
        std::vector<const Cell*>& ordered
            = reading.ordered; // sorted again below on a page with loops
        // draw.io's C4 entries: what each says in its data, and the boundary (a scope boundary or a
        // deployment node) each top-level box sits inside, which draw.io does not make its parent.
        std::map<std::string_view, drawio_c4::Element, std::less<>> c4;
        std::map<std::string_view, std::string_view, std::less<>> c4_parent;
        {
            std::vector<const Cell*> loose; // top-level vertices with a box
            std::vector<drawio_c4::PageBox> boxes;
            for (const Cell* v : vertices) {
                const std::string_view label = v->placeholders_filled ? v->unfilled : v->value;
                if (auto meaning = drawio_c4::vertex_element(v->names, v->style, v->data, label)) {
                    c4.emplace(v->id, std::move(*meaning));
                }
            }
            if (!c4.empty()) {
                for (const Cell* v : vertices) {
                    if (!is_layer(v->parent) || !v->geometry || v->geometry->relative) {
                        continue;
                    }
                    const auto meaning = c4.find(v->id);
                    loose.push_back(v);
                    boxes.push_back({ { v->geometry->x, v->geometry->y, v->geometry->width,
                                          v->geometry->height },
                        meaning != c4.end() && meaning->second.boundary });
                }
                const std::vector<int> inside = drawio_c4::enclosing(boxes);
                for (std::size_t i = 0; i < loose.size(); ++i) {
                    if (inside[i] >= 0) {
                        c4_parent.emplace(
                            loose[i]->id, loose[static_cast<std::size_t>(inside[i])]->id);
                    }
                }
                if (!c4_parent.empty()) {
                    // A boundary goes before what it holds, and a draw.io container before its
                    // children: each vertex is ranked by the boundaries round its top-level cell,
                    // then by its own depth. A boundary's holder has a strictly larger, finite area
                    // (enclosing), so taking the boxes largest first counts each boundary's ring
                    // before what it holds, without recursion; a plain box holds nothing, so its
                    // ring is counted whenever it comes.
                    std::vector<std::pair<double, std::size_t>> largest(loose.size());
                    for (std::size_t i = 0; i < largest.size(); ++i) {
                        const double area = boxes[i].box.area(); // not finite: in no ring
                        largest[i] = { std::isfinite(area) ? area : 0.0, i };
                    }
                    std::ranges::sort(largest, std::greater<> { });
                    std::vector<int> rings(loose.size(), 0);
                    for (const auto& [_, i] : largest) {
                        if (boxes[i].boundary && inside[i] >= 0) {
                            rings[i] = rings[static_cast<std::size_t>(inside[i])] + 1;
                        }
                    }
                    for (std::size_t i = 0; i < loose.size(); ++i) {
                        if (!boxes[i].boundary && inside[i] >= 0) {
                            rings[i] = rings[static_cast<std::size_t>(inside[i])] + 1;
                        }
                    }
                    std::vector<int> around(cells.size(), 0); // by cell index
                    for (std::size_t i = 0; i < loose.size(); ++i) {
                        around[index_of(*loose[i])] = rings[i];
                    }
                    // `ordered` lists a cell's container before it, so the container's count is
                    // already set.
                    for (const Cell* v : ordered) {
                        if (!is_layer(v->parent)) {
                            if (const Cell* p = find(v->parent)) {
                                around[index_of(*v)] = around[index_of(*p)];
                            }
                        }
                    }
                    std::vector<std::pair<std::pair<int, int>, const Cell*>> ranked;
                    ranked.reserve(ordered.size());
                    for (const Cell* v : ordered) {
                        ranked.push_back(
                            { { around[index_of(*v)], reading.depth_of[index_of(*v)] }, v });
                    }
                    std::ranges::stable_sort(ranked, { }, &decltype(ranked)::value_type::first);
                    for (std::size_t i = 0; i < ranked.size(); ++i) {
                        ordered[i] = ranked[i].second;
                    }
                }
            }
        }
        // draw.io's Google Cloud shapes, cards and zones (drawio_gcp) and AWS shapes and groups
        // (drawio_aws), and the zone or group each box is drawn inside, which goes before it.
        const CloudPages cloud = read_cloud_pages(vertices, label_at, is_layer, ordered, c4_parent);
        const drawio_gcp::Page& gcp = cloud.gcp;
        const drawio_aws::Page& aws = cloud.aws;
        // An attribute tied to its owner by a line (a Chen ellipse) goes after its owner too: the
        // er rules rank every vertex after its owner, or the vertex it sits in.
        if (!er.ranks.empty()) {
            std::vector<std::pair<int, const Cell*>> ranked;
            ranked.reserve(ordered.size());
            for (const Cell* v : ordered) {
                auto it = er.ranks.find(v->id);
                ranked.emplace_back(
                    it == er.ranks.end() ? reading.depth_of[index_of(*v)] : it->second, v);
            }
            std::ranges::stable_sort(ranked, { }, &std::pair<int, const Cell*>::first);
            for (std::size_t i = 0; i < ranked.size(); ++i) {
                ordered[i] = ranked[i].second;
            }
        }

        // Absolute bounds of a vertex, for the UML and BPMN rules that go by where a shape is
        // drawn.
        auto bounds_of = [&](const Cell& c) -> std::optional<Box> {
            if (!c.geometry) {
                return std::nullopt;
            }
            const Point o = origin(is_layer(c.parent) ? std::nullopt : c.parent);
            const Point at = local(c);
            return Box { o.x + at.x, o.y + at.y, c.geometry->width, c.geometry->height };
        };
        // UML's pins and entry and exit points are ports: each is a child of the shape whose edge
        // it is drawn on, which goes before it. One on no shape's edge is no port (see below).
        const EdgeOwners edge_owners = uml_edge_owners(reading, index_of, bounds_of);
        if (!edge_owners.empty()) {
            std::ranges::stable_partition(
                ordered, [&](const Cell* v) { return !edge_owners.contains(v->id); });
        }

        // Flowchart: whether the page draws one, and how many flow lines meet each cell (a
        // terminal is a start or an end by them). Lines to or from a comment are not flows.
        // Only the cells add_element keeps (the first of each id in `ordered`) are read.
        const std::vector<const Cell*>& kept = reading.kept;
        const std::vector<drawio_flowchart::Vertex>& page_shapes = reading.shapes;
        // Off a flowchart page no vertex has a flowchart kind (every stencil vertex_kind reads
        // marks the page), so the rest is worked out only on one.
        const bool flowchart_page = reading.flowchart;
        std::unordered_map<std::string_view, int> flows_in, flows_out;
        if (flowchart_page) {
            std::unordered_set<std::string_view> comments; // page_shapes[i] is kept[i]
            for (std::size_t i = 0; i < kept.size(); ++i) {
                if (drawio_flowchart::is_comment(page_shapes[i])) {
                    comments.insert(kept[i]->id);
                }
            }
            for (const auto& c : cells) {
                if (c.edge && !(c.source && comments.contains(*c.source))
                    && !(c.target && comments.contains(*c.target))) {
                    if (c.source) {
                        ++flows_out[*c.source];
                    }
                    if (c.target) {
                        ++flows_in[*c.target];
                    }
                }
            }
        }
        // The flowchart's structure (only on a flowchart page). A loop limit and a flipped one with
        // one label are one fc:loop, which owns the steps between them; a lane (a swimlane in a
        // pool) is a group its steps are `in`; connectors with one label are the one line they
        // stand for. A loop's cell is its begin limit, or the unlabelled group that holds both
        // limits and the steps between them (as the export writes a loop).
        struct LoopLimits {
            const Cell* begin;
            const Cell* end;
        };
        std::unordered_map<std::string_view, LoopLimits> loops_at; // loop's cell → its limits
        // A limit that is not the loop's cell → the loop's cell.
        std::unordered_map<std::string_view, std::string_view> loop_of;
        std::unordered_map<std::string_view, std::string_view> loop_owner; // step → its loop's cell
        std::unordered_map<std::string_view, std::vector<std::string_view>>
            loop_body; // loop's cell → all its steps
        // Flows into and out of each step of a loop from its own loop's other steps.
        std::unordered_map<std::string_view, int> inner_in, inner_out;
        std::unordered_set<std::string_view> lanes;
        std::unordered_map<std::string_view, std::string_view> lane_of; // step → its lane
        // The pre-scan read the page as this pass does, so this only guards: a page that is not a
        // flowchart keeps its connectors as drawn.
        if (!flowchart_page) {
            page_connectors[page_index] = { };
        }
        const auto& joined = page_connectors[page_index].joined;
        const auto& halves = page_connectors[page_index].halves;
        if (flowchart_page) {
            // The page's flows as a graph over the cells lines join, numbered once, so each loop's
            // two searches below allocate nothing.
            std::unordered_map<std::string_view, std::uint32_t> node_of;
            std::vector<std::string_view> node_id;
            std::vector<const Cell*> node_cell;
            std::vector<std::vector<std::uint32_t>> next, prev;
            auto node = [&](std::string_view id) {
                auto [it, fresh]
                    = node_of.try_emplace(id, static_cast<std::uint32_t>(node_id.size()));
                if (fresh) {
                    node_id.push_back(id);
                    node_cell.push_back(find_id(id));
                    next.emplace_back();
                    prev.emplace_back();
                }
                return it->second;
            };
            for (const auto& c : cells) {
                if (c.edge && c.source && c.target) {
                    const std::uint32_t from = node(*c.source);
                    const std::uint32_t to = node(*c.target);
                    next[from].push_back(to);
                    prev[to].push_back(from);
                }
            }
            std::map<std::string, std::pair<std::vector<const Cell*>, std::vector<const Cell*>>,
                std::less<>>
                limits;
            std::unordered_map<std::string_view, int>
                limits_in; // parent → the loop limits it holds
            for (std::size_t i = 0; i < kept.size(); ++i) {
                const Cell& v = *kept[i];
                const drawio_flowchart::Mark mark = drawio_flowchart::mark_of(page_shapes[i]);
                if (mark == drawio_flowchart::Mark::none) {
                    continue;
                }
                if ((mark == drawio_flowchart::Mark::loop_begin
                        || mark == drawio_flowchart::Mark::loop_end)
                    && v.parent) {
                    ++limits_in[*v.parent];
                }
                const std::string& label = label_at(v);
                if (label.empty()) {
                    continue;
                }
                if (mark == drawio_flowchart::Mark::loop_begin) {
                    limits[label].first.push_back(&v);
                }
                if (mark == drawio_flowchart::Mark::loop_end) {
                    limits[label].second.push_back(&v);
                }
            }
            // A loop's body: the steps on a flow from its begin limit to its end limit, between the
            // two limits. `seen[n] == stamp` marks what one search reached; each loop has its own
            // stamp, so the marks are never cleared. A search goes on only from a step between the
            // limits, so it covers the loop's own area, not the whole page a flow back to its start
            // leads to.
            std::vector<std::uint32_t> seen_ahead(node_id.size(), 0),
                seen_behind(node_id.size(), 0), todo, reached;
            std::uint32_t stamp = 0;
            auto reach = [&](std::uint32_t from, std::uint32_t stop, const auto& adjacent,
                             std::vector<std::uint32_t>& seen, const auto& goes_on) {
                reached.clear();
                todo.assign(1, from);
                while (!todo.empty()) {
                    const std::uint32_t at = todo.back();
                    todo.pop_back();
                    for (const std::uint32_t n : adjacent[at]) {
                        if (n != stop && n != from && seen[n] != stamp) {
                            seen[n] = stamp;
                            reached.push_back(n);
                            if (goes_on(n)) {
                                todo.push_back(n);
                            }
                        }
                    }
                }
            };
            struct Loop {
                const Cell* begin;
                const Cell* end;
                std::vector<std::string_view> body;
                const Cell* group = nullptr; // the export's group, which is the loop
            };
            std::vector<Loop> loops;
            // The export's loop: an unlabelled group holding the two limits, no others, and the
            // body. The export draws a line into the loop to its begin limit and one out of it from
            // its end limit, so a line from a step in the group into the begin limit, or from the
            // end limit to a step in the group, is a user's: a group drawn round a chart, read by
            // its flows.
            auto export_group = [&](const Cell* begin, const Cell* end) -> const Cell* {
                const Cell* group = find(begin->parent);
                if (!group || !group->vertex
                    || std::ranges::find(group->names, "group") == group->names.end()
                    || !label_at(*group).empty() || count_in(limits_in, group->id) != 2) {
                    return nullptr;
                }
                auto inside = [&](std::uint32_t n) {
                    const Cell* other = node_cell[n];
                    return other && other != begin && other != end && other->parent
                        && *other->parent == group->id;
                };
                if (auto at = node_of.find(begin->id);
                    at != node_of.end() && std::ranges::any_of(prev[at->second], inside)) {
                    return nullptr;
                }
                if (auto at = node_of.find(end->id);
                    at != node_of.end() && std::ranges::any_of(next[at->second], inside)) {
                    return nullptr;
                }
                return group;
            };
            for (const auto& [label, ends] : limits) {
                const auto& [begins, finishes] = ends;
                if (begins.size() != 1 || finishes.size() != 1
                    || begins[0]->parent != finishes[0]->parent) {
                    continue;
                }
                const Cell* begin = begins[0];
                const Cell* end = finishes[0];
                if (const Cell* group = export_group(begin, end)) {
                    // Its body is the rest of the group: the flows from the limits are the loop's
                    // own.
                    Loop loop { begin, end, { }, group };
                    for (const Cell* c : kept) {
                        if (c != begin && c != end && c->parent && *c->parent == group->id) {
                            loop.body.push_back(c->id);
                        }
                    }
                    if (!loop.body.empty()) {
                        loops.push_back(std::move(loop));
                    }
                    continue;
                }
                const auto begin_at = node_of.find(begin->id);
                const auto end_at = node_of.find(end->id);
                if (begin_at == node_of.end() || end_at == node_of.end()) {
                    continue;
                }
                Loop loop { begin, end, { } };
                bool ok = true;
                // A step on such a flow is in the body only between the two limits: a flow back to
                // a step before the loop ("next day") does not take that step in.
                auto between = [&](const Cell* step) {
                    if (!begin->geometry || !end->geometry || !step->geometry) {
                        return true;
                    }
                    const Point a = local(*begin), z = local(*end), at = local(*step);
                    const double x = at.x + step->geometry->width / 2,
                                 y = at.y + step->geometry->height / 2;
                    return x >= std::min(a.x, z.x)
                        && x <= std::max(a.x + begin->geometry->width, z.x + end->geometry->width)
                        && y >= std::min(a.y, z.y)
                        && y
                        <= std::max(a.y + begin->geometry->height, z.y + end->geometry->height);
                };
                auto inside = [&](std::uint32_t n) {
                    const Cell* step = node_cell[n];
                    return !step || !step->vertex || between(step);
                };
                ++stamp;
                reach(end_at->second, begin_at->second, prev, seen_behind, inside);
                reach(begin_at->second, end_at->second, next, seen_ahead, inside);
                std::ranges::sort(reached); // the body in the page's order of lines
                for (const std::uint32_t n : reached) {
                    if (seen_behind[n] != stamp || !inside(n)) {
                        continue;
                    }
                    const std::string_view id = node_id[n];
                    const Cell* step = node_cell[n];
                    ok = ok && step && step->vertex && step->parent == begin->parent
                        && !joined.contains(id);
                    loop.body.push_back(id);
                }
                if (ok && !loop.body.empty()) {
                    loops.push_back(std::move(loop));
                }
            }
            // Outer loops first, so a step in two is owned by the inner one.
            std::stable_sort(loops.begin(), loops.end(),
                [](const Loop& a, const Loop& c) { return a.body.size() > c.body.size(); });
            // Two loops whose limits sit in each other's bodies cannot both own the other: the one
            // that would close a ring of owners (its cell, or a loop that owns it, is a step of its
            // body) is not a loop. One walk up the owners per loop.
            std::unordered_set<std::string_view> in_body;
            auto closes_ring
                = [&](std::string_view cell, const std::vector<std::string_view>& body) {
                      in_body.clear();
                      in_body.insert(body.begin(), body.end());
                      std::string_view owner = cell;
                      for (std::size_t hops = 0; hops <= loops.size(); ++hops) {
                          if (in_body.contains(owner)) {
                              return true;
                          }
                          auto it = loop_owner.find(owner);
                          if (it == loop_owner.end()) {
                              return false;
                          }
                          owner = it->second;
                      }
                      return true; // a ring already: never taken
                  };
            for (const Loop& loop : loops) {
                const std::string_view cell = loop.group ? std::string_view(loop.group->id)
                                                         : std::string_view(loop.begin->id);
                if (closes_ring(cell, loop.body)) {
                    continue;
                }
                if (loop.group) {
                    loop_of.emplace(loop.begin->id, cell);
                }
                loops_at.emplace(cell, LoopLimits { loop.begin, loop.end });
                loop_of.emplace(loop.end->id, cell);
                for (std::string_view id : loop.body) {
                    loop_owner[id] = cell;
                }
                loop_body.emplace(cell, loop.body);
            }
            for (const auto& c : cells) {
                if (c.edge && c.source && c.target) {
                    auto from = loop_owner.find(*c.source), to = loop_owner.find(*c.target);
                    if (from != loop_owner.end() && to != loop_owner.end()
                        && from->second == to->second) {
                        ++inner_out[*c.source];
                        ++inner_in[*c.target];
                    }
                }
            }
            if (!loops_at.empty()) {
                // A loop is added before the steps it owns.
                auto loop_depth = [&](std::string_view id) {
                    std::size_t d = 0;
                    for (auto it = loop_owner.find(id);
                        it != loop_owner.end() && d <= loops_at.size();
                        it = loop_owner.find(it->second)) {
                        ++d;
                    }
                    return d;
                };
                std::stable_sort(ordered.begin(), ordered.end(), [&](const Cell* a, const Cell* c) {
                    const int da = reading.depth_of[static_cast<std::size_t>(a - cells.data())];
                    const int dc = reading.depth_of[static_cast<std::size_t>(c - cells.data())];
                    return da != dc ? da < dc : loop_depth(a->id) < loop_depth(c->id);
                });
            }
        }
        // Lanes, on a page not read as UML: a swimlane in a swimlane (a pool) that holds no
        // swimlane itself, when the page draws a flowchart or BPMN, or the lane has draw.io's lane
        // look (the lane or its pool titled at the side, or the pool stacking its lanes). Elsewhere
        // a swimlane in a swimlane is draw.io's container in a container. A lane's steps are `in`
        // it, and are the pool's children.
        if (!uml_page.uml) {
            auto stacked = [](const Cell& c) {
                const std::string* layout = value_of(c.style, "childLayout");
                return layout && *layout == "stackLayout";
            };
            auto sideways = [](const Cell& c) {
                const std::string* horizontal = value_of(c.style, "horizontal");
                return horizontal && *horizontal == "0";
            };
            // shape_for runs draw.io's family patterns: ask it once per cell, and only of a cell
            // whose style can make a swimlane (the `swimlane` shape or name).
            std::unordered_set<const Cell*> swimlanes;
            for (const auto& c : cells) {
                if (!c.vertex) {
                    continue;
                }
                const std::string* shape = value_of(c.style, "shape");
                if (shape ? *shape != "swimlane"
                          : std::ranges::find(c.names, "swimlane") == c.names.end()) {
                    continue;
                }
                if (shape_for(c.names, c.style).base == "swimlane") {
                    swimlanes.insert(&c);
                }
            }
            auto is_swimlane = [&](const Cell* c) { return c && swimlanes.contains(c); };
            // A stacked swimlane is a list, not a lane; one that holds swimlanes is a pool.
            std::unordered_set<std::string_view> pools;
            if (swimlanes.size() >= 2) {
                for (const Cell* v : kept) {
                    if (is_swimlane(v) && v->parent && !stacked(*v)) {
                        pools.insert(*v->parent);
                    }
                }
            }
            // On a BPMN page every swimlane in a swimlane is a lane, as drawio_bpmn::vertex_kind
            // reads it: a stacked one too, and one that holds lanes (BPMN's child lane set).
            if (!pools.empty() || bpmn_page) {
                for (const Cell* v : kept) {
                    if (!is_swimlane(v) || (!bpmn_page && (stacked(*v) || pools.contains(v->id)))) {
                        continue;
                    }
                    const Cell* pool = find(v->parent);
                    if (!is_swimlane(pool)) {
                        continue;
                    }
                    if (bpmn_page || flowchart_page || sideways(*v) || sideways(*pool)
                        || stacked(*pool)) {
                        lanes.insert(v->id);
                    }
                }
            }
            // A step in a lane's cell is in the lane; so is a step drawn as the pool's child over a
            // lane, as draw.io leaves a step dropped on a pool, or one a lane was drawn over later.
            std::unordered_map<std::string_view, std::vector<const Cell*>> pool_lanes;
            for (const Cell* v : kept) {
                if (lanes.contains(v->id)) {
                    pool_lanes[*v->parent].push_back(v);
                }
            }
            for (const Cell* v : kept) {
                if (!v->parent || is_swimlane(v)) {
                    continue;
                }
                if (lanes.contains(*v->parent)) {
                    lane_of.emplace(v->id, *v->parent);
                    continue;
                }
                auto pool = pool_lanes.find(*v->parent);
                if (pool == pool_lanes.end() || !v->geometry || v->geometry->relative) {
                    continue;
                }
                const Point at = local(*v);
                const double x = at.x + v->geometry->width / 2, y = at.y + v->geometry->height / 2;
                for (const Cell* lane : pool->second) {
                    if (!lane->geometry) {
                        continue;
                    }
                    const Point l = local(*lane);
                    if (x >= l.x && x <= l.x + lane->geometry->width && y >= l.y
                        && y <= l.y + lane->geometry->height) {
                        lane_of.emplace(v->id, lane->id);
                        break;
                    }
                }
            }
        }
        // The cell a line's end stands for: a limit's is its loop's.
        auto loop_cell = [&](const std::optional<std::string>& id) -> std::optional<std::string> {
            if (id) {
                if (auto it = loop_of.find(*id); it != loop_of.end()) {
                    return std::string(it->second);
                }
            }
            return id;
        };
        // Whether `step` is inside the loop whose begin limit is `loop`, at any depth.
        auto in_loop = [&](std::string_view step, std::string_view loop) {
            if (!loops_at.contains(loop)) {
                return false;
            }
            std::size_t hops = 0; // owners form no ring, but a bound costs nothing
            for (auto it = loop_owner.find(step);
                it != loop_owner.end() && hops++ <= loops_at.size();
                it = loop_owner.find(it->second)) {
                if (it->second == loop) {
                    return true;
                }
            }
            return false;
        };
        std::unordered_map<std::string_view, std::string_view>
            flow_kinds; // cell → its flowchart kind
        std::optional<std::string> fc_alias;
        auto flowchart_alias = [&]() -> const std::string& {
            if (!fc_alias) {
                fc_alias = b.use_library("flowchart", "*", "fc");
            }
            return *fc_alias;
        };

        // The colour each container lends an `inherit` (fillColor, strokeColor, fontColor), worked
        // out once per container: null for none.
        std::array<std::unordered_map<const Cell*, const std::string*>, 3> lent;
        auto lent_colour
            = [&](const Cell* up, std::size_t k, const char* style_key) -> const std::string* {
            std::vector<const Cell*> path;
            const std::string* found = nullptr;
            for (; up && up->vertex && path.size() < 10000; up = find(up->parent)) {
                if (auto known = lent[k].find(up); known != lent[k].end()) {
                    found = known->second;
                    break;
                }
                path.push_back(up);
                if (const std::string* c = value_of(up->style, style_key);
                    c && !c->empty() && *c != "inherit") {
                    found = c;
                    break;
                }
            }
            for (const Cell* c : path) {
                lent[k].emplace(c, found);
            }
            return found;
        };
        // The swimlane a cell is in, or is (mxGraph.getSwimlane): worked out once per cell along
        // the way up, as lent_colour does; null for none.
        std::unordered_map<const Cell*, const Cell*> swimlane_of;
        auto nearest_lane = [&](const Cell* up) -> const Cell* {
            std::vector<const Cell*> path;
            const Cell* found = nullptr;
            for (; up && up->vertex && path.size() < 10000; up = find(up->parent)) {
                if (auto known = swimlane_of.find(up); known != swimlane_of.end()) {
                    found = known->second;
                    break;
                }
                path.push_back(up);
                const std::string* shape = value_of(up->style, "shape");
                if (shape ? *shape == "swimlane"
                          : std::ranges::find(up->names, "swimlane") != up->names.end()) {
                    found = up;
                    break;
                }
            }
            for (const Cell* c : path) {
                swimlane_of.emplace(c, found);
            }
            return found;
        };
        // The colour a `swimlane` colour stands for: the nearest swimlane's own; null when there is
        // none, or it has none.
        auto swimlane_colour = [&](const Cell* c, const char* style_key) -> const std::string* {
            const Cell* lane = nearest_lane(c);
            const std::string* colour = lane ? value_of(lane->style, style_key) : nullptr;
            return colour && !colour->empty() && *colour != "swimlane" && *colour != "inherit"
                ? colour
                : nullptr;
        };
        for (const Cell* vp : ordered) {
            const Cell& v = *vp;
            if (row_owner.count(v.id)) {
                continue; // a class box's row: one of its members
            }
            if (gcp.absorbed.contains(v.id)) {
                continue; // a Google Cloud card's icon: the card is the product
            }
            const auto gcp_meaning = gcp.meanings.find(v.id);
            const auto aws_meaning = aws.meanings.find(v.id);
            if (er.absorbed.count(v.id)) {
                continue; // a table row's cell, an Entity's text: its attributes
            }
            // An end limit is its loop's (the begin limit's element); a joined connector is the
            // line.
            if (loop_of.contains(v.id) || joined.contains(v.id)) {
                continue;
            }
            ShapeInfo shape = shape_for(v.names, v.style);
            if (shape.unknown && shape.name && !shape.name->empty()) {
                count(unknown_shapes, *shape.name);
            }
            // Stencils draw with draw.io's own artwork from the drawio-* libraries.
            std::optional<std::pair<std::string, Style>> artwork;
            if (shape.stencil && stencil_index && gcp_meaning == gcp.meanings.end()
                && aws_meaning == aws.meanings.end()) {
                // Tiles: AWS resource/product icons and Cisco 2019 icons draw a glyph on a coloured
                // tile.
                const std::string* icon = value_of(v.style, "resIcon");
                if (!icon) {
                    icon = value_of(v.style, "prIcon");
                }
                const std::string* style_shape = value_of(v.style, "shape");
                static const js::Regex tile_re(
                    "^mxgraph\\.(aws4\\.(resourceIcon|productIcon)|cisco19\\.rect)$", "i");
                bool tile = icon && style_shape && tile_re.match_at(*style_shape, 0);
                std::optional<std::string> name;
                if (tile) {
                    name = icon->find('.') != std::string::npos
                        ? *icon
                        : style_shape->substr(0, style_shape->rfind('.')) + "." + *icon;
                } else if (style_shape) {
                    name = *style_shape;
                }
                if (name && !name->empty()) {
                    std::string lower = *name;
                    for (auto& ch : lower) {
                        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                    }
                    auto hit = stencil_index->styles.find(lower);
                    if (hit != stencil_index->styles.end()
                        && hit->second.first < stencil_index->sets.size()) {
                        const auto& set = stencil_index->sets[hit->second.first];
                        std::string major = set.version.substr(0, set.version.find('.'));
                        // The core's alias for the set (`aws4` for `drawio-aws4`), as the web
                        // palette gives it.
                        std::string alias = b.use_library(
                            set.name, "^" + major, library::preferred_library_alias(set.name));
                        Style style = style_for(v.style, false);
                        if (tile) {
                            // A resource icon: the glyph in the stroke colour on a tile of the fill
                            // colour.
                            Style tiled;
                            const std::string* fill = style.find("fill");
                            std::optional<std::string> icon_background;
                            if (fill && !fill->empty()) {
                                icon_background = *fill;
                            }
                            const std::string* stroke_color = value_of(v.style, "strokeColor");
                            bool fill_set = false;
                            for (const auto& [k, val] : style) {
                                if (k == "stroke") {
                                    continue;
                                }
                                if (k == "fill") {
                                    tiled.set("fill", stroke_color ? *stroke_color : "#ffffff");
                                    fill_set = true;
                                } else {
                                    tiled.set(k, val);
                                }
                            }
                            if (icon_background) {
                                tiled.set("iconBackground", *icon_background);
                            }
                            if (!fill_set) {
                                tiled.set("fill", stroke_color ? *stroke_color : "#ffffff");
                            }
                            style = std::move(tiled);
                        }
                        const std::string* aspect = value_of(v.style, "aspect");
                        if (aspect && *aspect == "fixed") {
                            style.set("aspect", "fixed");
                        }
                        artwork = std::pair { alias + ':' + hit->second.second, std::move(style) };
                        stat("artwork")++;
                    }
                }
            }
            if (shape.stencil && !artwork && aws_meaning == aws.meanings.end()) {
                stat("stencils")++;
            }
            // A umlFrame's `height` is its tab's; on any other shape it is not read.
            const bool uml_frame = shape.base == "frame";
            for (const auto& [k, _] : v.style) {
                if (!is_known_style_key(k) && !(uml_frame && k == "height")) {
                    count(unknown_styles, k);
                }
            }
            std::optional<std::string> container = is_layer(v.parent) ? std::nullopt : v.parent;
            const std::string& label = label_at(v);
            Properties properties = drawio_properties(v);
            ElementInit init;
            init.kind = shape.kind;
            init.name = label;
            std::string first_line = label.substr(0, label.find('\n'));
            std::string shape_tail;
            if (shape.name) {
                auto dot = shape.name->rfind('.');
                shape_tail = dot == std::string::npos ? *shape.name : shape.name->substr(dot + 1);
            }
            init.local = !first_line.empty() ? first_line
                : !shape_tail.empty()        ? shape_tail
                                             : "shape";
            // A symbol from draw.io's Flowchart palette is a flowchart kind. A library kind draws
            // its own symbol, so it takes no shape and none of the shape's keys; a built-in kind
            // (process, decision, start, end) keeps draw.io's shape as its look.
            std::optional<drawio_flowchart::Kind> flow_kind;
            // A second cell with a kept cell's id is dropped (add_element), so it gives no kind.
            if (!artwork && flowchart_page && !b.has(key(v.id)) && gcp_meaning == gcp.meanings.end()
                && aws_meaning == aws.meanings.end()) {
                flow_kind = drawio_flowchart::vertex_kind(
                    { v.names, v.style, label, count_in(flows_in, v.id),
                        count_in(flows_out, v.id) },
                    flowchart_page);
            }
            const bool own_symbol = flow_kind && flow_kind->library;
            init.shape = artwork ? std::optional<std::string>(artwork->first)
                : own_symbol     ? std::nullopt
                                 : std::optional<std::string>(shape.base);
            init.style = artwork ? artwork->second : style_for(v.style, false);
            // draw.io's `inherit` colour is the one the cell's container has (its own default where
            // it has none); it is no colour of its own.
            static constexpr std::array<std::pair<const char*, const char*>, 3> kInherited {
                { { "fillColor", "fill" }, { "strokeColor", "stroke" },
                    { "fontColor", "fontColor" } }
            };
            for (std::size_t k = 0; k < kInherited.size(); ++k) {
                const auto [from, to] = kInherited[k];
                const std::string* own = init.style->find(to);
                if (own && *own == "swimlane") {
                    // draw.io's `swimlane` colour is the one of the swimlane the cell is in (or
                    // is): a card takes its column's colour. Without one it is white for a fill,
                    // black otherwise (mxCellRenderer.resolveColor).
                    const std::string* found = swimlane_colour(&v, from);
                    init.style->set(to,
                        found ? *found
                              : std::string(
                                    std::string_view(from) == "fillColor" ? "#ffffff" : "#000000"));
                    continue;
                }
                if (!own || *own != "inherit") {
                    continue;
                }
                if (const std::string* found = lent_colour(find(v.parent), k, from)) {
                    init.style->set(to, *found);
                } else {
                    init.style->erase(to);
                }
            }
            if (!artwork) {
                if (own_symbol) {
                    add_label_spacing(*init.style, v);
                    keep_drawio_look(*init.style, v.style, "kinds", flow_kind->kind);
                } else {
                    add_shape_style(*init.style, v, shape.base);
                }
                add_line_font_styles(*init.style, v, label);
                // draw.io centres a container's label unless its style says otherwise; DiaDraw
                // would put it in a header at the top. Tables, lifelines and anything with a
                // startSize keep their label in a header, as draw.io draws them.
                const std::string* start = value_of(v.style, "startSize");
                const bool header
                    = (shape.name && (*shape.name == "table" || *shape.name == "umlLifeline"))
                    || (start && js_to_number(*start) > 0);
                // A BPMN activity that holds only its boundary events holds nothing (bpmn_content).
                // Nor does Barker's supertype, whose subtypes are beside it in the model.
                const auto barker = er.shapes.find(v.id);
                const std::string* vertical = value_of(v.style, "verticalAlign");
                const bool placed = vertical && is_align_word("verticalAlign", *vertical);
                const bool holds = containers.count(v.id)
                    && (!drawio_bpmn::is_bpmn_shape(v.style) || bpmn_content.count(v.id))
                    && (barker == er.shapes.end() || !barker->second.named_by_anchor);
                if (holds && !header && !placed && shape.base != "swimlane" && shape.base != "frame"
                    && shape.base != "invisible") {
                    init.style->set("verticalAlign", "middle");
                }
            }
            init.properties = std::move(properties);
            if (container && b.has(key(*container))) {
                init.parent = key(*container);
            }
            // A vertex placed relative to its container (an icon on a component's corner) stays on
            // that spot of it: an adornment, kept there when the container moves or is resized.
            const Cell* container_cell = container ? find(container) : nullptr;
            // Not on one that can't contain it, which it goes beside (add_element): it is pinned.
            const bool adornment = init.parent && v.geometry && v.geometry->relative
                && container_cell && container_cell->vertex && container_cell->geometry
                && b.can_hold(*init.parent);
            if (adornment) {
                if (!init.style) {
                    init.style = Style { };
                }
                init.style->set("anchor", place_pair({ v.geometry->x, v.geometry->y }, kMaxAnchor));
                const std::string offset = place_pair(v.geometry->offset, kMaxImportedOffset);
                if (offset != "0,0") {
                    init.style->set("anchorOffset", offset);
                }
            }
            if (flow_kind) {
                if (flow_kind->library) {
                    init.kind = flowchart_alias() + ':' + std::string(flow_kind->kind);
                    if (label.empty()) {
                        init.local = std::string(flow_kind->kind);
                    }
                } else {
                    init.kind = std::string(flow_kind->kind);
                }
                flow_kinds.emplace(v.id, flow_kind->kind);
                if (flow_kind->library) {
                    stat("flowchart symbols")++;
                }
            }
            // A begin limit with its end limit is the loop, drawn round its steps by the kind.
            const auto loop_at = loops_at.find(v.id);
            const bool loop = loop_at != loops_at.end();
            // The export's group holding the loop.
            const bool loop_group = loop && loop_at->second.begin != &v;
            if (loop) {
                init.kind = flowchart_alias() + ":loop";
                init.shape.reset();
                if (loop_group) {
                    init.name = label_at(*loop_at->second.begin);
                    const std::string first = init.name.substr(0, init.name.find('\n'));
                    init.local = first.empty() ? std::string("loop") : first;
                    init.style = style_for(loop_at->second.begin->style, false);
                }
                // The export writes the loop again, with both its limits.
                init.properties->erase("drawio.style");
                if (!own_symbol) {
                    stat("flowchart symbols")++;
                }
                flow_kinds.insert_or_assign(v.id, std::string_view("loop"));
            }
            // A lane is a group its steps are `in`.
            if (lanes.contains(v.id)) {
                init.kind = "group";
                flow_kinds.erase(v.id);
            }
            // A loop's steps are its children; a lane's steps are its pool's, and `in` the lane.
            std::optional<std::string_view> lane;
            if (!adornment) {
                if (auto owner = loop_owner.find(v.id); owner != loop_owner.end()) {
                    init.parent = key(owner->second);
                } else if (auto in = lane_of.find(v.id); in != lane_of.end()) {
                    // The pool: the nearest cell holding the lane that is no lane itself (a lane in
                    // a lane is BPMN's child lane set).
                    const Cell* pool = find_id(in->second);
                    for (std::size_t hops = 0;
                        pool && lanes.contains(pool->id) && hops <= lanes.size(); ++hops) {
                        pool = is_layer(pool->parent) ? nullptr : find(pool->parent);
                    }
                    init.parent.reset();
                    if (pool && !lanes.contains(pool->id) && b.has(key(pool->id))) {
                        init.parent = key(pool->id);
                    }
                }
                // A loop's step is in the loop's lane through the loop; a step over another lane is
                // in it.
                if (auto in = lane_of.find(v.id); in != lane_of.end() && b.has(key(in->second))) {
                    const auto owner = loop_owner.find(v.id);
                    const auto loop_lane
                        = owner == loop_owner.end() ? lane_of.end() : lane_of.find(owner->second);
                    if (loop_lane == lane_of.end() || loop_lane->second != in->second) {
                        lane = in->second;
                    }
                }
            }
            // A shape from draw.io's UML palettes is the uml library's kind; a class box takes its
            // rows as members.
            std::optional<drawio_uml::Kind> uml;
            drawio_uml::ClassBox* box = nullptr;
            if (auto cb = class_boxes.find(v.id); cb != class_boxes.end()) {
                box = &cb->second;
                uml = box->kind;
            } else if (!artwork && !flow_kind) { // never both: a flowchart page is not a UML page
                if (const std::size_t f = fact_of[index_of(v)]; f != kNoFact) {
                    uml = drawio_uml::vertex_kind(facts[f], uml_page);
                    if (!uml && edge_owners.contains(v.id)) { // a component's port, named
                        uml = drawio_uml::Kind { "port", { }, std::nullopt };
                    }
                }
            }
            // A port is a child of the shape it is drawn on the edge of, placed by its `pin`. On no
            // shape's edge it keeps draw.io's drawing and has no kind of UML's.
            bool on_edge = false;
            if (uml && drawio_uml::is_port(uml->kind)) {
                const auto owner = edge_owners.find(v.id);
                on_edge = owner != edge_owners.end() && b.has(key(owner->second->id));
                if (on_edge) {
                    init.parent = key(owner->second->id);
                    if (init.style) {
                        init.style->erase("anchor");
                        init.style->erase("anchorOffset");
                        // A port's name goes beside it, wherever draw.io had it.
                        for (const std::string_view placed : kLabelPositionKeys) {
                            init.style->erase(placed);
                        }
                    }
                    init.shape.reset(); // its kind draws the same symbol
                } else {
                    // A small square on no edge may be anything; a pin off its shape is reported.
                    if (uml->kind != "port") {
                        loose_ports.push_back(v.id);
                    }
                    uml.reset();
                }
            }
            if (uml) {
                init.kind = uml->kind == "port"
                    ? uml->kind
                    : b.use_library("uml", "*", "uml") + ':' + uml->kind;
                if (uml->name) {
                    // The «keyword» line left the name for a classifier: its line's font style goes
                    // too.
                    const auto lines = [](std::string_view t) {
                        return std::count(t.begin(), t.end(), '\n') + 1;
                    };
                    const auto gone = lines(init.name) - lines(*uml->name);
                    init.name = *uml->name;
                    std::string first = init.name.substr(0, init.name.find('\n'));
                    if (!first.empty()) {
                        init.local = first;
                    }
                    // Runs over the code points of the old label no longer add up to the name.
                    if (init.style) {
                        init.style->erase("fontRuns");
                    }
                    if (init.style) {
                        if (const std::string* fonts = init.style->find("lineFontStyles")) {
                            std::string rest = *fonts;
                            for (auto i = gone; i > 0 && !rest.empty(); --i) {
                                const auto comma = rest.find(',');
                                rest = comma == std::string::npos ? std::string()
                                                                  : rest.substr(comma + 1);
                            }
                            if (rest.empty() || rest.find(',') == std::string::npos) {
                                init.style->erase("lineFontStyles");
                                if (!rest.empty()) {
                                    init.style->set("fontStyle", rest);
                                }
                            } else {
                                init.style->set("lineFontStyles", rest);
                            }
                        }
                    }
                }
                if (init.name.empty()) {
                    init.local = uml->kind; // `initial`, not draw.io's `ellipse`
                }
                init.classifiers = uml->classifiers;
                // The drawing keeps draw.io's look (a folder, a note's fold, a box for an
                // interface); the kind says what it is. A class or an object is always drawn as a
                // class box, by its kind.
                const bool joint = uml->kind == "interface" && init.shape == "ellipse";
                if (box || uml->kind == "class" || uml->kind == "object" || joint) {
                    init.shape.reset();
                }
                // An ellipse read as an interface is drawn by its kind, as a ball and its sockets.
                // Where draw.io's is unpainted, its lines' ends drew them.
                if (joint && init.style) {
                    for (const char* k : { "fill", "stroke" }) {
                        if (const std::string* paint = init.style->find(k);
                            paint && *paint == "none") {
                            init.style->erase(k);
                        }
                    }
                }
                uml_kinds[v.id] = uml->kind;
                ++uml_shapes;
            }
            // A shape of draw.io's Entity Relation palette is the er library's kind.
            const auto er_shape = er.shapes.find(v.id);
            // An attribute is drawn as a row of its owner's table, which places it; one tied to its
            // owner by a line (a Chen ellipse) on a page in Chen's notation keeps its place, where
            // that notation draws it outside its owner. In the library's own drawing a pin of a row
            // is not honoured, which render warns about, so a page without the notation gives it
            // none.
            bool row = false;
            if (er_shape != er.shapes.end()) {
                apply_er_shape(init, er_shape->second, er_alias);
                if (const auto& owner = er_shape->second.owner; owner && b.has(key(*owner))) {
                    init.parent = key(*owner);
                    er_owned.insert(v.id);
                }
                row = er_shape->second.kind == "attribute"
                    && !(er_owned.count(v.id) && er.notation == "chen");
                if (er_shape->second.named_by_anchor) {
                    ++er_anchors;
                }
                if (const auto& stem = er_shape->second.stem) {
                    if (const auto sid = b.id(key(*stem))) {
                        if (std::string named = std::string(last_name(*sid)) + "Set";
                            named != init.name) {
                            init.local = std::move(named);
                        }
                    }
                }
                // Barker's subtype, drawn inside its supertype: beside it in the model, with a line
                // to it.
                if (const auto& supertype = er_shape->second.supertype) {
                    init.parent.reset();
                    if (const auto sid = b.id(key(*supertype))) {
                        if (const Element* above = b.model().elements.find(*sid);
                            above && above->parent) {
                            init.parent = b.key_of(*above->parent);
                        }
                    }
                }
                ++er_shapes;
            }
            // A shape from draw.io's BPMN palette is the bpmn library's kind, its markers the
            // kind's facts. The kind draws it, in the drawing's colours.
            std::optional<drawio_bpmn::Kind> bpmn;
            const ChoreographyCell* choreography = nullptr;
            // A second cell with a kept cell's id is dropped (add_element), so it gives no kind.
            if (!uml && !artwork && !flow_kind && !b.has(key(v.id))) {
                if (auto ch = choreographies.find(v.id); ch != choreographies.end()) {
                    choreography = &ch->second;
                    bpmn = choreography->meaning.kind;
                } else {
                    drawio_bpmn::Context context;
                    context.bpmn_page = bpmn_page;
                    context.in_swimlane = container_cell && container_cell->vertex
                        && drawio_bpmn::is_swimlane(container_cell->names, container_cell->style);
                    context.has_children = bpmn_content.count(v.id) > 0;
                    bpmn = drawio_bpmn::vertex_kind(v.names, v.style, context);
                }
            }
            std::optional<ElementId> host; // the activity a boundary event drawn inside it is `on`
            if (bpmn) {
                const std::string alias = b.use_library("bpmn", "*", "bpmn");
                init.kind = alias + ':' + bpmn->kind;
                init.shape.reset();
                if (choreography && init.name.empty()) {
                    init.name = choreography->name;
                }
                for (auto& [name, value] : bpmn->facts) {
                    init.facts.push_back(
                        Fact { std::move(name), { std::move(value) }, FactValueKind::Word });
                }
                if (drawio_bpmn::is_data(bpmn->kind) && bpmn->kind != "datastore") {
                    // `Order [approved]`: the data's state is a fact, not part of its name.
                    auto [name, state] = drawio_bpmn::split_state(init.name);
                    if (state) {
                        init.name = std::move(name);
                        init.facts.push_back(
                            Fact { "state", { std::move(*state) }, FactValueKind::Text });
                    }
                }
                {
                    std::string first = init.name.substr(0, init.name.find('\n'));
                    init.local = first.empty() ? bpmn->kind : first;
                }
                if (bpmn->boundary) {
                    auto host_kind
                        = container_cell ? bpmn_kinds.find(container_cell->id) : bpmn_kinds.end();
                    if (host_kind != bpmn_kinds.end()
                        && drawio_bpmn::is_activity(host_kind->second)) {
                        host = b.id(key(container_cell->id));
                    }
                    if (host) {
                        // As BPMN's own importer writes it: beside its activity, with the
                        // activity's parent (its pool when a lane holds it).
                        init.parent.reset();
                        if (const Element* activity = b.model().elements.find(*host);
                            activity && activity->parent) {
                            init.parent = b.key_of(*activity->parent);
                        }
                        if (init.style) {
                            init.style->erase("anchor");
                            init.style->erase("anchorOffset");
                        }
                    } else {
                        loose_boundaries.push_back(&v);
                    }
                }
                if (bpmn->markerless) {
                    // BPMN's plain diamond: an exclusive gateway without its marker, in the
                    // spelling the library's look reads (`unlessStyle gatewayMarker 0`).
                    if (!init.style) {
                        init.style = Style { };
                    }
                    init.style->set("gatewayMarker", "0");
                }
                if (bpmn->approximate) {
                    bpmn_approximate.push_back(v.id);
                }
                // draw.io's shape was all its style said: the kind draws it now.
                if (init.style && init.style->empty()) {
                    init.style.reset();
                }
                bpmn_kinds[v.id] = bpmn->kind;
                ++(bpmn_page ? bpmn_shapes : bpmn_borrowed);
            }
            // A shape from draw.io's C4 palette (or with its data) is the C4 kind its data says.
            // When its label says only what its data says, its name, technology and description are
            // the model's; a label of its own stays the name, and the data stays as properties
            // beside it. The drawing keeps draw.io's look. A second cell with a kept cell's id is
            // dropped (add_element), so it is read as nothing.
            auto c4_meaning = c4.end();
            if (!uml && !artwork && !flow_kind && !bpmn && er_shape == er.shapes.end()) {
                if (auto found = c4.find(v.id); found != c4.end() && !b.has(key(v.id))) {
                    c4_meaning = found;
                }
            }
            std::optional<std::string> c4_enterprise; // the enterprise drawn round a C4 cell
            if (c4_meaning != c4.end()) {
                drawio_c4::Element& m = c4_meaning->second;
                init.kind = m.kind.library ? c4_alias() + ':' + std::string(m.kind.kind)
                                           : std::string(m.kind.kind);
                if (m.external) {
                    if (!init.tags) {
                        init.tags.emplace();
                    }
                    init.tags->push_back("external");
                }
                if (m.templated) {
                    init.name = m.name ? std::move(*m.name) : std::string();
                    std::string first = init.name.substr(0, init.name.find('\n'));
                    init.local = first.empty() ? std::string(m.kind.kind) : std::move(first);
                    init.classifiers.insert(init.classifiers.end(),
                        std::make_move_iterator(m.technologies.begin()),
                        std::make_move_iterator(m.technologies.end()));
                    if (m.description) {
                        init.description = std::move(*m.description);
                    }
                    if (m.instances) {
                        init.facts.push_back(
                            Fact { "instances", { std::move(*m.instances) }, FactValueKind::Text });
                    }
                    if (init.style) {
                        // The label's lines and runs were draw.io's filled-in template, not the
                        // name.
                        init.style->erase("lineFontStyles");
                        init.style->erase("fontRuns");
                    }
                    if (init.properties) {
                        init.properties->erase("drawio.label");
                        for (const auto& [k, _] : v.data) {
                            if (k == "placeholders"
                                || std::ranges::find(m.reads, k) != m.reads.end()) {
                                init.properties->erase(k);
                            }
                        }
                    }
                } else {
                    ++c4_own_labels;
                }
                // The kind draws its own outline (a person, a cylinder, a browser); another outline
                // (a microservice's hexagon) is a look and stays.
                static constexpr std::array<std::string_view, 6> kOwnOutlines {
                    "",
                    "cylinder",
                    "person",
                    "queue",
                    "rect",
                    "rounded",
                };
                if (m.kind.library || !init.shape
                    || std::find(kOwnOutlines.begin(), kOwnOutlines.end(), *init.shape)
                        != kOwnOutlines.end()) {
                    init.shape.reset();
                }
                // draw.io's C4 person is a filled head and body with its text inside, which the c4
                // library's person shape draws; the built-in stick figure would hide the text.
                if (m.kind.kind == "person" && !m.kind.library) {
                    if (const std::string* outline = value_of(v.style, "shape");
                        outline && outline->starts_with("mxgraph.c4.person")) {
                        init.shape = c4_alias() + ":person";
                    }
                }
                ++c4_shapes;
            }
            // A Google Cloud icon, card or zone is the gcp kind it stands for (drawio_gcp). A
            // product draws Google's icon, so draw.io's look of the card goes; a zone keeps its
            // look. What is drawn inside a zone is its child.
            if (gcp_meaning != gcp.meanings.end() && !uml && !flow_kind && !bpmn
                && er_shape == er.shapes.end() && c4_meaning == c4.end() && !b.has(key(v.id))) {
                drawio_gcp::apply(init, gcp_meaning->second,
                    gcp_meaning->second.library ? gcp_alias() : std::string());
            }
            if (!adornment && !uml && !bpmn && er_shape == er.shapes.end()) {
                if (auto zone = gcp.holder.find(v.id);
                    zone != gcp.holder.end() && b.has(key(zone->second))) {
                    init.parent = key(zone->second);
                }
            }
            // An AWS icon or group is the aws kind it stands for (drawio_aws): an icon draws AWS's
            // icon, so draw.io's look goes; a group keeps its look. What is drawn inside a group is
            // its child. A cell Google Cloud read stays Google's (a page may draw both).
            if (aws_meaning != aws.meanings.end() && gcp_meaning == gcp.meanings.end() && !uml
                && !flow_kind && !bpmn && er_shape == er.shapes.end() && c4_meaning == c4.end()
                && !b.has(key(v.id))) {
                const drawio_aws::Meaning& m = aws_meaning->second;
                drawio_aws::apply(init, m, m.library || m.shape ? aws_alias() : std::string());
            }
            // A Google Cloud zone holds it before an AWS group does, as read_cloud_pages orders
            // them.
            if (!adornment && !uml && !bpmn && er_shape == er.shapes.end()
                && !gcp.holder.contains(v.id)) {
                if (auto group = aws.holder.find(v.id);
                    group != aws.holder.end() && b.has(key(group->second))) {
                    init.parent = key(group->second);
                }
            }
            // A note, a callout, a bracket or a free text with words, drawn on the page itself (in
            // no other shape, holding none) and joined to nothing by a line, is the view's note or
            // text, where draw.io drew it when the page keeps its geometry. Its look is the keys a
            // decoration draws; draw.io's bold and italic fontStyle bits become `bold` and
            // `italic`. Any other is an element with the note's or the text's shape, and so is a
            // hidden one, a BPMN shape, and one a decoration would lose part of: data of its own
            // (draw.io's object attributes), its layer, or styled words, links or colours in its
            // label.
            const std::string* raw_shape
                = init.kind == "note" ? value_of(v.style, "shape") : nullptr;
            const std::string* html = init.kind == "note" ? value_of(v.style, "html") : nullptr;
            if (init.kind == "note" && !adornment && !container && !init.parent && !hidden(v)
                && !init.name.empty() && !line_ends.contains(v.id) && !containers.count(v.id)
                && !c4_parent.contains(v.id) && !b.has(key(v.id)) && v.data.empty()
                && !(init.properties && init.properties->find("drawio.layer"))
                && !(html && *html == "1" && has_markup_beyond_text(v.value))
                && !(init.style
                    && (init.style->find("fontRuns") || init.style->find("lineFontStyles")))
                && !(raw_shape && raw_shape->starts_with("mxgraph.bpmn."))) {
                Decoration note { shape.base == "text" ? DecorationKind::Text
                                                       : DecorationKind::Note };
                note.text = std::move(init.name);
                if (keep && v.geometry) {
                    const Point at = local(v); // on the page: the note is in no other shape
                    note.at = Point { round2(at.x), round2(at.y) };
                    const double width = round2(v.geometry->width);
                    const double height = round2(v.geometry->height);
                    if (width > 0 && height > 0) { // else as large as its text
                        note.width = width;
                        note.height = height;
                    }
                }
                if (init.style) {
                    Style look;
                    for (const std::string& k : decoration_style_keys()) {
                        if (k == "fontStyle" || k == "bold" || k == "italic") {
                            continue; // fontStyle's bits are bold, italic and the rest, below
                        }
                        const std::string* value = init.style->find(k);
                        // draw.io's text is a box without fill or line, its words in the middle,
                        // as a view's text is.
                        const bool text_default = note.kind == DecorationKind::Text && value
                            && ((k == "fill" || k == "stroke") ? *value == "none"
                                    : k == "rounded"           ? *value == "0"
                                    : k == "align"             ? *value == "center"
                                                   : k == "verticalAlign" && *value == "middle");
                        if (value && !text_default) {
                            look.set(k, *value);
                        }
                    }
                    if (const std::string* bits = init.style->find("fontStyle")) {
                        const int font = drawio::font_bits(*bits);
                        if (font & 1) {
                            look.set("bold", "1");
                        }
                        if (font & 2) {
                            look.set("italic", "1");
                        }
                        if (const int rest = font & ~3) { // underlined, struck through
                            look.set("fontStyle", std::to_string(rest));
                        }
                    }
                    if (!look.empty()) {
                        note.style = std::move(look);
                    }
                }
                notes.push_back(std::move(note));
                continue;
            }
            if (init.kind == "note") {
                init.kind = "process";
            }
            // What is inside a C4 boundary's outline (a C4 cell, a note, a plain box) is in it: a
            // child of a system, a container or a node, and `in` an enterprise's group, which
            // groups systems without owning them (as PlantUML's Enterprise_Boundary does), so their
            // ids do not depend on it.
            if (!init.parent && !adornment && !uml && !bpmn && er_shape == er.shapes.end()) {
                if (auto holder = c4_parent.find(v.id);
                    holder != c4_parent.end() && b.has(key(holder->second))) {
                    if (auto boundary = c4.find(holder->second);
                        boundary != c4.end() && boundary->second.kind.kind == "group") {
                        c4_enterprise = key(holder->second);
                    } else {
                        init.parent = key(holder->second);
                    }
                }
            }
            const bool first_of_id = c4_enterprise && !b.has(key(v.id));
            ElementId id = b.add_element(key(v.id), std::move(init));
            if (first_of_id) {
                if (auto group = b.id(*c4_enterprise)) {
                    b.patch(key(v.id), [&](Element& el) { el.member_of.push_back(*group); });
                }
            }
            if (c4_meaning != c4.end() && c4_meaning->second.instance) {
                if (const Element* added = b.model().elements.find(id)) {
                    c4_instances.push_back({ id, added->name, added->kind });
                }
            }
            if (er_shape != er.shapes.end() && er_shape->second.kind == "category"
                && !er_shape->second.name) {
                b.patch(key(v.id), [](Element& el) { el.name = std::string(last_name(el.id)); });
            }
            if (lane) {
                if (auto group = b.id(key(*lane))) {
                    b.patch(key(v.id), [&](Element& el) { el.member_of.push_back(*group); });
                }
            }
            if (host) {
                // `on` its activity, and in the activity's lanes, as a boundary event drawn loose
                // over the lane would be.
                const Element* activity = b.model().elements.find(*host);
                std::vector<ElementId> lanes_of
                    = activity ? activity->member_of : std::vector<ElementId> { };
                b.patch(key(v.id), [&](Element& el) {
                    el.on = std::move(*host);
                    el.member_of = std::move(lanes_of);
                });
            }
            if (box && (!box->attributes.empty() || !box->methods.empty())) {
                b.patch(key(v.id), [&](Element& el) {
                    // The rows go in the compartments the kind has (an object's slots, an
                    // enumeration's literals, a component's interfaces); the box is not read again.
                    // Every kind a class box reads as has them; a class's are the fallback.
                    const auto members = box->kind.kind == "component"
                        ? drawio_uml::kInterfaceLists
                        : library::builtin_member_compartments("uml", box->kind.kind)
                              .value_or(
                                  library::MemberCompartments { "attribute", "method", true });
                    const std::string& above = members.attributes;
                    const std::string& below = members.operations;
                    std::vector<std::string> lines = std::move(box->attributes);
                    if (above == below) {
                        lines.insert(lines.end(), std::make_move_iterator(box->methods.begin()),
                            std::make_move_iterator(box->methods.end()));
                    }
                    el.set_compartment_lines(above, std::move(lines));
                    if (above != below) {
                        el.set_compartment_lines(below, std::move(box->methods));
                    }
                });
            }
            stat("elements")++;
            if (hidden(v)) {
                stat("hidden")++;
            } else {
                include.push_back(key(v.id));
            }
            if (auto lines = er.text_attributes.find(v.id); lines != er.text_attributes.end()) {
                for (const auto& attribute : lines->second) {
                    ElementInit line;
                    line.kind = er_alias + ":attribute";
                    line.local = attribute.name;
                    line.name = attribute.name;
                    line.parent = key(v.id);
                    b.add_element(key(attribute.key), std::move(line));
                    stat("elements")++;
                    ++er_shapes;
                    if (!hidden(v)) {
                        include.push_back(key(attribute.key));
                    }
                }
            }
            if (keep && v.geometry && adornment && !host && !on_edge) {
                hints.emplace_back(
                    SizeHint { id, round2(v.geometry->width), round2(v.geometry->height) });
            } else if (keep && v.geometry && loop && !loop_group) {
                // The loop's box takes in both limits and every step between them.
                Point o = origin(container);
                double x0 = std::numeric_limits<double>::infinity(), y0 = x0, x1 = -x0, y1 = -x0;
                auto take = [&](const Cell* c) {
                    if (!c || !c->geometry) {
                        return;
                    }
                    const Point at = local(*c);
                    x0 = std::min(x0, at.x);
                    y0 = std::min(y0, at.y);
                    x1 = std::max(x1, at.x + c->geometry->width);
                    y1 = std::max(y1, at.y + c->geometry->height);
                };
                take(&v);
                take(loop_at->second.end);
                for (std::string_view step : loop_body.at(v.id)) {
                    take(find_id(step));
                }
                hints.emplace_back(PinAtHint {
                    id, round2(o.x + x0), round2(o.y + y0), round2(x1 - x0), round2(y1 - y0) });
            } else if (keep && v.geometry && !row) { // a row's table places it
                Point o = origin(container);
                Point at = local(v);
                double width = v.geometry->width, height = v.geometry->height;
                // A socket alone is drawn in its half of the box round the ball it is drawn for:
                // the interface is that box, its centre in the middle of the socket's open side.
                const std::string* cell_shape = value_of(v.style, "shape");
                const auto socket_kind = cell_shape && *cell_shape == "requiredInterface"
                    ? uml_kinds.find(v.id)
                    : uml_kinds.end();
                if (socket_kind != uml_kinds.end() && socket_kind->second == "interface") {
                    const std::string_view d = drawio_uml::facing(v.style);
                    if (d == "south" || d == "north") {
                        if (d == "south") {
                            at.y -= height;
                        }
                        height *= 2;
                    } else {
                        if (d != "west") {
                            at.x -= width;
                        }
                        width *= 2;
                    }
                }
                hints.emplace_back(PinAtHint {
                    id, round2(o.x + at.x), round2(o.y + at.y), round2(width), round2(height) });
            }
            // An event sub-process's corner marker is its start event, unless it holds one already
            // (draw.io drawn from an export of a start event a line was drawn to).
            auto holds_start = [&] {
                return std::any_of(vertices.begin(), vertices.end(), [&](const Cell* c) {
                    if (c->parent != v.id) {
                        return false;
                    }
                    const auto k
                        = drawio_bpmn::vertex_kind(c->names, c->style, drawio_bpmn::Context { });
                    return k && k->kind == "start";
                });
            };
            if (bpmn && bpmn->start && !holds_start()) {
                ElementInit start;
                start.kind = b.use_library("bpmn", "*", "bpmn") + ":start";
                start.local = bpmn->start->trigger.empty() ? std::string("start")
                                                           : bpmn->start->trigger + "_start";
                start.parent = key(v.id);
                // Not drawn by draw.io as a shape of its own: the export leaves it to the corner
                // marker.
                start.properties = Properties { { std::string(kDrawioDerivedProperty), "1" } };
                if (!bpmn->start->trigger.empty()) {
                    start.facts.push_back(
                        Fact { "trigger", { bpmn->start->trigger }, FactValueKind::Word });
                }
                if (!bpmn->start->interrupting) {
                    start.facts.push_back(
                        Fact { "interrupting", { "false" }, FactValueKind::Word });
                }
                const std::string start_key = fresh_key(v.id + "#start");
                ElementId start_id = b.add_element(start_key, std::move(start));
                stat("elements")++;
                if (!hidden(v)) {
                    include.push_back(start_key);
                }
                if (keep && v.geometry) {
                    Point o = origin(container);
                    Point at = local(v);
                    // Where draw.io draws an event sub-process's start event marker.
                    constexpr double kMarkerInset = 6, kMarkerSize = 20;
                    hints.emplace_back(PinAtHint { start_id, round2(o.x + at.x + kMarkerInset),
                        round2(o.y + at.y + kMarkerInset), kMarkerSize, kMarkerSize });
                }
            }
        }

        // A boundary event drawn over its activity's edge rather than inside it: `on` the smallest
        // activity its centre lies in or on. Each activity's box is worked out once.
        struct ActivityBox {
            const Cell* cell;
            Box box;
        };
        std::vector<ActivityBox> activities;
        if (!loose_boundaries.empty()) {
            for (const auto& [cell_id, kind] : bpmn_kinds) {
                if (drawio_bpmn::is_activity(kind)) {
                    if (const Cell* c = find_id(cell_id)) {
                        if (auto box = bounds_of(*c)) {
                            activities.push_back({ c, *box });
                        }
                    }
                }
            }
        }
        for (const Cell* event : loose_boundaries) {
            const auto at = bounds_of(*event);
            if (!at) {
                continue;
            }
            const auto [cx, cy] = at->center();
            const Cell* host = nullptr;
            double area = 0;
            for (const auto& [c, box] : activities) {
                if (c == event || cx < box.x || cx > box.x + box.width || cy < box.y
                    || cy > box.y + box.height) {
                    continue;
                }
                if (!host || box.area() < area) {
                    host = c;
                    area = box.area();
                }
            }
            std::optional<ElementId> on = host ? b.id(key(host->id)) : std::nullopt;
            if (!on) {
                unattached_boundaries.push_back(event->id);
                continue;
            }
            b.patch(key(event->id), [&](Element& el) { el.on = std::move(*on); });
        }
        // A choreography's participants are the pools of their names; one drawn only as a band is a
        // pool the page does not show.
        if (!choreographies.empty()) {
            std::map<std::string, std::string, std::less<>> pools; // name → source key
            for (const auto& [cell_id, kind] : bpmn_kinds) {
                if (kind == "pool") {
                    if (const Cell* c = find_id(cell_id)) {
                        pools.emplace(label_at(*c), key(c->id));
                    }
                }
            }
            auto pool_for = [&](const std::string& name) -> ElementId {
                auto it = pools.find(name);
                if (it == pools.end()) {
                    ElementInit pool;
                    pool.kind = b.use_library("bpmn", "*", "bpmn") + ":pool";
                    pool.name = name;
                    pool.local = name;
                    const std::string pool_key = fresh_key("party:" + name);
                    b.add_element(pool_key, std::move(pool));
                    stat("elements")++;
                    ++bpmn_participants;
                    it = pools.emplace(name, pool_key).first;
                }
                return *b.id(it->second);
            };
            for (const auto& [cell_id, c] : choreographies) {
                if (!bpmn_kinds.count(cell_id)) {
                    continue; // read as something else
                }
                // The fact's name as the bpmn library declares it (see specs/kind-facts/shape.md).
                constexpr const char* kParty = "party";
                Fact party { kParty, { }, FactValueKind::Element };
                for (const std::string& name : c.meaning.participants) {
                    party.values.push_back(pool_for(name));
                }
                std::optional<Fact> initiator;
                if (c.meaning.initiator) {
                    initiator = Fact { "initiator", { pool_for(*c.meaning.initiator) },
                        FactValueKind::Element };
                }
                if (party.values.empty() && !initiator) {
                    continue;
                }
                b.patch(key(std::string(cell_id)), [&](Element& el) {
                    if (!party.values.empty()) {
                        el.facts.push_back(std::move(party));
                    }
                    if (initiator) {
                        el.facts.push_back(std::move(*initiator));
                    }
                });
            }
        }

        // Edges come after the edges they end on (an association class's link, a note on a line):
        // their ends name the lines those became. Edges that end on each other in a ring are
        // dropped.
        std::vector<const Cell*> edges;
        std::set<std::string, std::less<>> ended_on; // the edges other edges end on
        {
            std::vector<const Cell*> later;
            std::set<std::string_view> placed;
            auto ends_on_edge = [&](const Cell& e) {
                for (const auto* end : { &e.source, &e.target }) {
                    if (const Cell* c = find(*end); c && c->edge && !placed.contains(c->id)) {
                        return true;
                    }
                }
                return false;
            };
            for (const auto& e : cells) {
                if (e.edge) {
                    (ends_on_edge(e) ? later : edges).push_back(&e);
                }
            }
            if (!later.empty()) {
                for (const Cell* e : edges) {
                    placed.insert(e->id);
                }
            }
            for (const Cell* e : later) {
                for (const auto* end : { &e->source, &e->target }) {
                    if (const Cell* c = find(*end); c && c->edge) {
                        ended_on.insert(c->id);
                    }
                }
            }
            // One pass per level of edges on edges, which UML keeps to one or two.
            while (!later.empty()) {
                std::vector<const Cell*> waiting;
                for (const Cell* e : later) {
                    if (ends_on_edge(*e)) {
                        waiting.push_back(e);
                        continue;
                    }
                    placed.insert(e->id);
                    edges.push_back(e);
                }
                if (waiting.size() == later.size()) {
                    break;
                }
                later = std::move(waiting);
            }
            for (const Cell* e : later) {
                stat("edges")++;
                b.drop("Line " + e->id + " on \"" + page.name + "\" ends on lines that end on it");
            }
        }
        // The line each edge became, by the edge's cell id.
        std::map<std::string, RelationshipId, std::less<>> edge_lines;

        // Barker's subtypes, drawn inside their supertype: a subtype line each, which Barker's
        // notation draws as that nesting.
        for (const auto& [cell, shape] : er.shapes) {
            if (shape.supertype && b.has(key(cell)) && b.has(key(*shape.supertype))) {
                RelationshipInit line;
                line.kind = er_alias + ":subtype";
                if (b.add_relationship(key(cell), key(*shape.supertype), std::move(line))) {
                    stat("relationships")++;
                    ++er_lines;
                }
            }
        }

        for (const Cell* edge : edges) {
            const Cell& e = *edge;
            stat("edges")++;
            // An attribute's tie to its owner, which its nesting says, unless it could not be
            // nested.
            const auto cell_index = static_cast<std::size_t>(&e - cells.data());
            if (const std::string* tie = er_page.tie(cell_index); tie && er_owned.count(*tie)) {
                continue;
            }
            if (const std::string* set = er_page.stem(cell_index)) {
                // Its category set draws it, and its own label is the set's name (the
                // discriminator); without one, the first label along it is. Any other label on it
                // says something of the set: its description. A subset mark on it says nothing of
                // the set; it is counted as one on a subtype line is.
                ++er_stems;
                const auto shape = er.shapes.find(*set);
                bool named = shape != er.shapes.end() && shape->second.name;
                std::string name, said;
                auto read = [&](std::string_view text, bool along) {
                    text = js_trim(text);
                    if (text.empty()) {
                        return;
                    }
                    if (drawio_er::is_subset_mark(text)) {
                        ++er_subset_marks;
                    } else if (along && !named) {
                        name = std::string(text);
                        named = true;
                    } else {
                        said += (said.empty() ? "" : " ") + std::string(text);
                    }
                };
                if (drawio_er::is_subset_mark(label_at(e))) {
                    ++er_subset_marks;
                }
                if (auto el = edge_labels.find(e.id); el != edge_labels.end()) {
                    for (const auto& text : el->second) {
                        read(text, true);
                    }
                }
                if (auto at = end_labels.find(e.id); at != end_labels.end()) {
                    for (const auto* texts : { &at->second.source, &at->second.target }) {
                        for (const auto& text : *texts) {
                            read(text, false);
                        }
                    }
                }
                if (!name.empty()) {
                    b.patch(key(*set), [&](Element& el) { el.name = name; });
                }
                if (!said.empty()) {
                    b.patch(key(*set), [&](Element& el) { el.description = said; });
                    ++er_stem_labels;
                }
                continue;
            }
            const drawio_er::LineReading* er_line = er_page.line(cell_index);
            for (const auto& [k, _] : e.style) {
                if (!is_known_style_key(k)) {
                    count(unknown_styles, k);
                }
            }
            Point offset = origin(is_layer(e.parent) ? std::nullopt : e.parent);
            auto at = [&](const Point& p) {
                return Point { round2(offset.x + p.x), round2(offset.y + p.y) };
            };
            // Whether each end is its cell's element (not a loose end's anchor).
            bool attached_from = false, attached_to = false;
            auto end
                = [&](const std::optional<std::string>& cell_id, const std::optional<Point>& point,
                      const char* which, bool& attached) -> std::optional<Endpoint> {
                if (cell_id) {
                    if (auto line = edge_lines.find(*cell_id); line != edge_lines.end()) {
                        attached = true;
                        return Endpoint { ElementId { }, line->second };
                    }
                    // A line drawn from a class box's row leaves the class; one on a table row's
                    // cell ends on its row.
                    std::string_view cell = er.end_of(*cell_id);
                    // A Google Cloud card's icon is read into its card: a line on it is the card's.
                    if (auto card = gcp.absorbed.find(cell); card != gcp.absorbed.end()) {
                        cell = card->second;
                    }
                    auto owner = row_owner.find(cell);
                    if (auto id = b.id(key(owner == row_owner.end() ? cell : owner->second))) {
                        attached = true;
                        return Endpoint { *id };
                    }
                }
                if (!keep || !point) {
                    return std::nullopt;
                }
                // A loose end: an invisible anchor keeps the connector where it was drawn.
                std::string anchor_key = key(e.id + "#" + which);
                Point p = at(*point);
                ElementInit init;
                init.kind = "process";
                init.name = "";
                init.local = "anchor";
                init.shape = "invisible";
                init.properties = Properties { { "drawio.anchor", "1" } };
                ElementId anchor = b.add_element(anchor_key, std::move(init));
                hints.emplace_back(PinAtHint { anchor, p.x, p.y, 0.0, 0.0 });
                if (!hidden(e)) {
                    include.push_back(anchor_key);
                }
                stat("anchors")++;
                return Endpoint { anchor };
            };
            // A line into or out of an end limit is its loop's, and one between a loop and a step
            // in it is what the loop draws already. A line into or out of a joined connector is
            // half of the line the connector stands for, joined with its other half after the last
            // page.
            const std::optional<std::string> source_id = loop_cell(e.source),
                                             target_id = loop_cell(e.target);
            if (source_id && target_id
                && (in_loop(*target_id, *source_id) || in_loop(*source_id, *target_id)
                    || (*source_id == *target_id && loops_at.contains(*source_id)))) {
                // The loop draws a flow from its begin limit to each of its steps no flow in it
                // reaches, and to its end limit from each no flow in it leaves; such a line,
                // unlabelled, is that flow. Any other line between the loop and its body (a
                // labelled one, a break to the end limit from a step that also goes on in the loop)
                // cannot be kept beside the loop, and the report says so.
                const std::string_view loop
                    = loops_at.contains(*source_id) ? *source_id : *target_id;
                const LoopLimits& limits = loops_at.at(loop);
                auto owned = [&](const std::optional<std::string>& step) {
                    auto it = step ? loop_owner.find(*step) : loop_owner.end();
                    return it != loop_owner.end() && it->second == loop;
                };
                // The label is read last: it is built (placeholders, HTML) only for a line the loop
                // draws.
                const bool drawn = ((e.source == limits.begin->id && owned(e.target)
                                        && count_in(inner_in, *e.target) == 0)
                                       || (e.target == limits.end->id && owned(e.source)
                                           && count_in(inner_out, *e.source) == 0))
                    && !edge_labels.contains(e.id) && !end_labels.contains(e.id)
                    && label_at(e).empty();
                if (drawn) {
                    stat("loop lines")++;
                } else {
                    b.drop("Line " + e.id + " on \"" + page.name + "\" runs between the loop \""
                        + label_at(*limits.begin)
                        + "\" and itself or a step in it, which the loop cannot draw; it is not "
                          "kept");
                }
                continue;
            }
            const bool joined_source = source_id && joined.contains(*source_id);
            const bool joined_target = target_id && joined.contains(*target_id);
            if ((joined_source || joined_target) && !halves.contains(e.id)) {
                // A comment's line, or one between two connectors: the connector is the line now.
                b.drop("Line " + e.id + " on \"" + page.name
                    + "\" goes to a connector that stands for a line; it is not kept");
                continue;
            }
            std::optional<Endpoint> from, to;
            if (!joined_source) {
                from = end(source_id, e.geometry ? e.geometry->source_point : std::nullopt,
                    "source", attached_from);
            }
            if (!joined_target) {
                to = end(target_id, e.geometry ? e.geometry->target_point : std::nullopt, "target",
                    attached_to);
            }
            // The connector's end stands in for the step at the other half's end until they are
            // joined.
            const Cell* joined_at = nullptr;
            if (joined_source) {
                joined_at = find(source_id);
                from = to;
            } else if (joined_target) {
                joined_at = find(target_id);
                to = from;
            }
            if (!from || !to) {
                b.drop("Line " + e.id + " on \"" + page.name + "\" is not attached at both ends");
                continue;
            }
            // A specialization circle's line to a subtype is the subtype's line to its supertype,
            // in the category set the circle is.
            std::optional<ElementId> in_set;
            if (er_line && er_line->in) {
                auto sub = b.id(key(*er_line->source)), super = b.id(key(*er_line->target));
                in_set = b.id(key(*er_line->in));
                if (sub && super && in_set) {
                    from = Endpoint { *sub };
                    to = Endpoint { *super };
                } else {
                    in_set.reset();
                }
            }
            // An anchor: a dashed, arrowless, unlabelled link from a shape to a line, as UML draws
            // an association class's and a note's. The shape sits on the line (`on`); the link is
            // drawn from that.
            if (from->relationship.has_value() != to->relationship.has_value()) {
                const Endpoint& line = from->relationship ? *from : *to;
                const Endpoint& owner = from->relationship ? *to : *from;
                const Element* el = b.model().elements.find(owner.element);
                const std::string* dashed = value_of(e.style, "dashed");
                auto arrowless = [&](std::string_view k, bool by_default) {
                    const std::string* v = value_of(e.style, k);
                    return v ? v->empty() || *v == "none" : by_default;
                };
                if (el && !el->on && !el->on_relationship && !el->properties.find("drawio.anchor")
                    && dashed && *dashed == "1" && arrowless("startArrow", true)
                    && arrowless("endArrow", false) && label_at(e).empty()
                    && !edge_labels.contains(e.id) && !end_labels.contains(e.id)) {
                    if (auto k = b.key_of(owner.element)) {
                        b.attach_to_line(*k, *line.relationship);
                        b.set_property(*k, "drawio.attachment", e.id);
                        stat("attachments")++;
                        continue;
                    }
                }
            }
            // The edge's own label, before the labels on it join it; a subtype line's subset mark
            // (EER's ⊂) says only that it is one. One at an end is among the er rules' end labels,
            // which count it.
            const double own_at = e.geometry && std::isfinite(e.geometry->x) ? e.geometry->x : 0;
            const bool own_mark = er_line && er_line->in && drawio_er::is_subset_mark(label_at(e));
            int subset_marks = (er_line ? er_line->subset_marks : 0)
                + (own_mark && own_at > -kEndLabelAt && own_at < kEndLabelAt ? 1 : 0);
            const std::string own = own_mark ? std::string() : label_at(e);
            // The labels along it, but a set line's subset marks, which count as its own does.
            std::string middle;
            if (auto el = edge_labels.find(e.id); el != edge_labels.end()) {
                for (const auto& text : el->second) {
                    if (er_line && er_line->in && drawio_er::is_subset_mark(text)) {
                        ++subset_marks;
                    } else {
                        middle = middle.empty() ? text : middle + " " + text;
                    }
                }
            }
            std::string label = own;
            if (!middle.empty()) {
                label = label.empty() ? middle : label + " " + middle;
            }
            // A UML association's ends: its diamonds, crosses, roles and multiplicities. draw.io's
            // own UML templates put the source's end label on the edge itself, at its end.
            static const EndLabels kNoEndLabels;
            auto found_end_labels = end_labels.find(e.id);
            const EndLabels& child_end_labels
                = found_end_labels == end_labels.end() ? kNoEndLabels : found_end_labels->second;
            // A flowchart line's kind. An annotation runs from its comment, whichever way it was
            // drawn.
            bool reversed = false;
            // A double line draws no arrowheads, so none of those its style names says a kind or an
            // end: the flowchart and UML readers read its style as drawn, with none at either end.
            const bool double_line = drawio::is_double_line(e.style);
            const Values without_heads
                = double_line ? drawio::without_arrowheads(e.style) : Values { };
            const Values& drawn_heads = double_line ? without_heads : e.style;
            std::optional<std::string_view> flow_line;
            // A line from or to a flowchart step has no UML ends, whatever kind it reads as.
            // A loose end is no step.
            auto kind_at
                = [&](const std::optional<std::string>& cell, bool attached) -> std::string_view {
                if (!cell || !attached) {
                    return { };
                }
                auto it = flow_kinds.find(*cell);
                return it == flow_kinds.end() ? std::string_view() : it->second;
            };
            const std::string_view source_kind = kind_at(source_id, attached_from);
            const std::string_view target_kind = kind_at(target_id, attached_to);
            const bool flow_ends = !source_kind.empty() || !target_kind.empty();
            if (!flow_kinds.empty() && attached_from && attached_to) {
                flow_line = drawio_flowchart::line_kind(drawn_heads, source_kind, target_kind);
                if (flow_line) {
                    stat("flowchart lines")++;
                    // line_kind gives `annotates` only when exactly one end is a comment.
                    reversed = *flow_line == "annotates" && target_kind == "comment";
                    if (reversed) {
                        std::swap(from, to);
                    }
                }
            }
            // An er:participates line runs from the entity.
            if (er_line && er_line->reverse) {
                reversed = true;
                std::swap(from, to);
            }
            // The kind (in `kinds`) of the element a line end is drawn to: a row's is its class
            // box's.
            auto kind_of_end = [&](const auto& kinds,
                                   const std::optional<std::string>& cell) -> std::string_view {
                if (!cell) {
                    return { };
                }
                auto owner = row_owner.find(*cell);
                auto it = kinds.find(
                    owner == row_owner.end() ? std::string_view(*cell) : owner->second);
                return it == kinds.end() ? std::string_view() : std::string_view(it->second);
            };
            // A line from or to a BPMN shape on a BPMN page: the bpmn library's line kind and
            // facts, or a sequence flow (a plain line) with its own. Its ends are BPMN's notation,
            // not UML's.
            std::optional<drawio_bpmn::Line> bpmn_line;
            if (bpmn_page && !flow_line && !er_line && !joined_at) {
                const std::string_view bpmn_source = kind_of_end(bpmn_kinds, e.source);
                const std::string_view bpmn_target = kind_of_end(bpmn_kinds, e.target);
                if (!bpmn_source.empty() || !bpmn_target.empty()) {
                    bpmn_line = drawio_bpmn::line_kind(e.style, label, bpmn_source, bpmn_target);
                    // Only a line from a BPMN shape is a sequence flow, which has facts.
                    if (bpmn_line->kind.empty() && bpmn_source.empty()) {
                        bpmn_line->facts.clear();
                        bpmn_line->notation_start = false;
                    }
                    if (bpmn_line->reversed) {
                        reversed = true;
                        std::swap(from, to);
                    }
                }
            }
            const bool uml_ends = !flow_line && !flow_ends && !joined_at && !er_line && !bpmn_line;
            bool interface_mark
                = false; // the line's end mark says only its kind at an interface shape
            EndFacts ends;
            bool own_at_end = false;
            if (uml_ends && !own.empty() && (own_at <= -kEndLabelAt || own_at >= kEndLabelAt)) {
                EndLabels with_own = child_end_labels;
                auto& side = own_at < 0 ? with_own.source : with_own.target;
                side.insert(side.begin(), own);
                ends = end_facts(drawn_heads, with_own);
                own_at_end = ends.association;
            }
            if (er_line) {
                ends.rest = er_line->rest; // the end labels the er rules did not read
                // The line's own label at an end was the er rules' to read as that end's
                // (er_input).
                own_at_end = !own.empty() && (own_at <= -kEndLabelAt || own_at >= kEndLabelAt);
            } else if (!uml_ends) {
                // A flowchart line has no UML ends: the labels at its ends join its label.
                for (const auto* texts : { &child_end_labels.source, &child_end_labels.target }) {
                    ends.rest.insert(ends.rest.end(), texts->begin(), texts->end());
                }
            } else if (!own_at_end) {
                ends = end_facts(drawn_heads, child_end_labels);
            }
            if (own_at_end) {
                label = middle;
            }
            for (const auto& rest : ends.rest) {
                label = label.empty() ? rest : label + " " + rest;
            }
            Properties properties;
            properties.set(std::string(kDrawioIdProperty), e.id);
            properties.set("drawio.style", without_stub_mark(e.style_text));
            for (const auto& [k, val] : e.data) {
                properties.set(k, val);
            }
            const std::string* start = value_of(e.style, "startArrow");
            const std::string* end_style = value_of(e.style, "endArrow");
            // An empty arrowhead is none, as draw.io draws it.
            std::string end_arrow = !end_style ? "classic"
                : end_style->empty()           ? "none"
                                               : *end_style;
            RelationshipInit rel;
            if (!label.empty()) {
                rel.label = label;
            }
            // A line from draw.io's C4 palette: its description is the label, its technology the
            // classifier. A label written by hand (not the palette's template) stays, with the
            // data.
            std::optional<drawio_c4::Line> c4_line
                = drawio_c4::line_of(e.data, e.placeholders_filled ? e.unfilled : e.value);
            if (c4_line) {
                // The template shows the description and nothing else: none shows no label.
                if (c4_line->description) {
                    rel.label = std::move(*c4_line->description);
                } else {
                    rel.label.reset();
                }
                rel.classifiers.insert(rel.classifiers.end(),
                    std::make_move_iterator(c4_line->technologies.begin()),
                    std::make_move_iterator(c4_line->technologies.end()));
                properties.erase("drawio.label");
                for (const auto& [k, _] : e.data) {
                    if (k == "placeholders"
                        || std::ranges::find(c4_line->reads, k) != c4_line->reads.end()) {
                        properties.erase(k);
                    }
                }
                ++c4_lines;
            }
            if (er_line) {
                rel.kind = er_alias + ':' + er_line->kind;
                rel.source_end = er_line->source_end;
                rel.target_end = er_line->target_end;
                er_moved += er_line->moved;
                ++er_lines;
            } else if (flow_line) {
                rel.kind = flowchart_alias() + ':' + std::string(*flow_line);
            } else if (bpmn_line) {
                if (!bpmn_line->kind.empty()) {
                    rel.kind = b.use_library("bpmn", "*", "bpmn") + ':' + bpmn_line->kind;
                }
                // A sequence flow's `condition` is text: draw.io has no condition expression, so
                // its label is the condition, and stays the line's label, which layout places and
                // BPMN shows.
                for (auto& [name, value] : bpmn_line->facts) {
                    const FactValueKind as
                        = name == "condition" ? FactValueKind::Text : FactValueKind::Word;
                    rel.facts.push_back(Fact { std::move(name), { std::move(value) }, as });
                }
                if (rel.kind || !rel.facts.empty()) {
                    ++bpmn_lines;
                }
            } else if (ends.association) {
                rel.kind = b.use_library("uml", "*", "uml") + ":associates";
                // The note speaks of UML pages only; there, a «keyword» is a classifier.
                if (uml_page.uml) {
                    ++uml_lines;
                    if (rel.label) {
                        auto [keyword, rest] = drawio_uml::split_keyword(*rel.label);
                        if (keyword) {
                            rel.classifiers.push_back(std::move(*keyword));
                            if (rest.empty()) {
                                rel.label.reset();
                            } else {
                                rel.label = std::move(rest);
                            }
                        }
                    }
                }
                rel.source_end = std::move(ends.source);
                rel.target_end = std::move(ends.target);
            } else if (uml_ends) {
                // A plain line (no arrowheads, not dashed, no «keyword») between an element and one
                // of draw.io's ball or socket shapes provides or requires that interface, and runs
                // from the element, whichever way it was drawn. Any other line says what it is by
                // its marks.
                auto interface_shape = [&](const std::optional<std::string>& id) -> const Cell* {
                    const Cell* c = find(id);
                    if (!c || !c->geometry) {
                        return nullptr;
                    }
                    const std::string* shape = value_of(c->style, "shape");
                    const bool drawn = std::ranges::find(c->names, "ellipse") != c->names.end()
                        || (shape && *shape == "ellipse");
                    if (!drawn && (!shape || !drawio_uml::is_interface_shape(*shape))) {
                        return nullptr;
                    }
                    return kind_of_end(uml_kinds, id) == "interface" ? c : nullptr;
                };
                auto centre = [&](const Cell& c) {
                    const Point o = origin(c.parent), corner = local(c);
                    return Point { o.x + corner.x + c.geometry->width / 2,
                        o.y + corner.y + c.geometry->height / 2 };
                };
                const std::string* dashed_line = value_of(e.style, "dashed");
                const bool plain_line = !(dashed_line && *dashed_line == "1")
                    && drawio_uml::has_no_heads(drawn_heads)
                    && !drawio_uml::split_keyword(label).first;
                const Cell* shape_at_target = attached_to ? interface_shape(e.target) : nullptr;
                const Cell* ball_at_source
                    = plain_line && attached_from ? interface_shape(e.source) : nullptr;
                const Cell* ball_at_target = plain_line ? shape_at_target : nullptr;
                std::optional<std::string_view> joined_kind;
                if ((ball_at_source == nullptr) != (ball_at_target == nullptr)
                    && kind_of_end(uml_kinds, ball_at_target ? e.source : e.target) != "comment") {
                    const Cell* other = ball_at_target ? find(e.source) : find(e.target);
                    const Cell& ball = ball_at_target ? *ball_at_target : *ball_at_source;
                    if (other && other->geometry) {
                        const Point a = centre(ball), b2 = centre(*other);
                        const std::string* shape = value_of(ball.style, "shape");
                        // A plain line to a circle drawn by hand is a lollipop's stick, from what
                        // provides it: a port or a shape beside it.
                        joined_kind = drawio_uml::interface_line(
                            shape && drawio_uml::is_interface_shape(*shape)
                                ? std::string_view(*shape)
                                : std::string_view("lollipop"),
                            ball.style, b2.x - a.x, b2.y - a.y);
                    }
                }
                if (joined_kind) {
                    rel.kind = b.use_library("uml", "*", "uml") + ':' + std::string(*joined_kind);
                    ++uml_lines;
                    if (ball_at_source) {
                        reversed = true;
                        std::swap(from, to);
                    }
                } else if (auto line
                    = drawio_uml::line_kind(drawn_heads, label, kind_of_end(uml_kinds, e.source),
                        kind_of_end(uml_kinds, e.target), uml_page)) {
                    // A socket or hollow ball at a ball or socket shape only says the line's kind
                    // there (as the export writes it), which the shape draws: it is no look of the
                    // line's.
                    interface_mark
                        = shape_at_target && (line->kind == "provides" || line->kind == "requires");
                    rel.kind = b.use_library("uml", "*", "uml") + ':' + line->kind;
                    ++uml_lines;
                    rel.classifiers = line->classifiers;
                    if (line->label) {
                        rel.label = *line->label;
                    } else {
                        rel.label.reset();
                    }
                }
            }
            // An association's arrowheads are what its ends say, not a second direction; an er
            // line's are its ends' multiplicities; a BPMN line's are its kind's or facts' notation.
            const bool notation_ends
                = bpmn_line && (!bpmn_line->kind.empty() || bpmn_line->notation_start);
            rel.bidirectional = !ends.association && !er_line && !notation_ends && !double_line
                && start && !start->empty() && *start != "none" && end_arrow != "none";
            rel.style = style_for(e.style, true);
            if (interface_mark) { // drawn as the plain lines to the shape are
                rel.style->set("endArrow", "none");
                rel.style->erase("endFill");
            }
            if (flow_line) {
                keep_drawio_look(*rel.style, e.style, "relationships", *flow_line);
            }
            // An association's arrowheads that its ends read (a diamond, a cross, an open one) are
            // the ends' facts now: kept in its own style as well, they would hide an edit to an
            // end. An arrowhead no end reads (a classic or a block one) stays in its style, and so
            // is drawn; draw.io's classic end, drawn where the style names no endArrow, is written
            // out, because the association's own look draws none.
            if (ends.association) {
                for (const auto& [said, arrow, fill] :
                    { std::tuple { &rel.source_end, "startArrow", "startFill" },
                        std::tuple { &rel.target_end, "endArrow", "endFill" } }) {
                    const std::string* kind = value_of(e.style, arrow);
                    const bool read = said->aggregation != Aggregation::None || said->navigable;
                    if (read || (kind && (*kind == "none" || kind->empty()))) {
                        rel.style->erase(arrow);
                        rel.style->erase(fill);
                    } else if (!kind && !double_line && std::string_view(arrow) == "endArrow") {
                        rel.style->set(arrow, "classic");
                    }
                }
            }
            if (reversed && !double_line) {
                // The look stays as drawn: the arrowheads change ends with the line.
                auto value = [&](std::string_view k) {
                    const std::string* v = value_of(e.style, k);
                    return v ? *v : std::string();
                };
                rel.style->set("startArrow", end_arrow);
                rel.style->set("endArrow", start && !start->empty() ? *start : "none");
                const std::string start_fill = value("startFill"), end_fill = value("endFill");
                rel.style->erase("startFill");
                rel.style->erase("endFill");
                if (!end_fill.empty()) {
                    rel.style->set("startFill", end_fill);
                }
                if (!start_fill.empty()) {
                    rel.style->set("endFill", start_fill);
                }
            }
            if (er_line) {
                keep_er_look(
                    *rel.style, *er_line, rel.source_end, rel.target_end, e.style, reversed);
            }
            // A BPMN line's notation is its kind's or its facts' to draw (a message flow's oval, an
            // association's arrows by `towards`, a condition's diamond, a default's slash): kept in
            // its own style as well, it would hide an edit to the kind or the fact. A sequence flow
            // keeps its arrowhead, which is draw.io's look, not notation.
            if (bpmn_line) {
                const bool kind_draws_ends = !bpmn_line->kind.empty();
                if (kind_draws_ends || bpmn_line->notation_start) {
                    for (const char* k : { "startArrow", "startFill" }) {
                        rel.style->erase(k);
                    }
                }
                if (kind_draws_ends) { // and its dashes: a message flow's, an association's
                    for (const char* k :
                        { "endArrow", "endFill", "dashed", "dashPattern", "double" }) {
                        rel.style->erase(k);
                    }
                }
            }
            // Which side of its spot the label sits on; a line with no text has none to place. A
            // conditional flow's text is its condition.
            const Fact* condition = find_fact(rel.facts, "condition");
            const bool shows_text = rel.label
                || (condition && !condition->values.empty() && !condition->values.back().empty());
            if (shows_text) {
                for (const char* k : { "align", "verticalAlign" }) {
                    if (const std::string* v = value_of(e.style, k); v && !v->empty()) {
                        rel.style->set(k, *v);
                    }
                }
                keep_align_words(*rel.style);
            }
            // The label's spot: draw.io's relative x along the line (-1..1), its y off it, its
            // offset. A category set's line is drawn from its subtype to the circle the layout
            // places, not as draw.io drew it, so a spot along draw.io's line says nothing of where
            // its label goes. A label that is one cell on the line (draw.io's edgeLabel, as a label
            // dragged off the middle is written) has that cell's spot; the edge's own label has the
            // edge's. When the edge's own text was read as an end's (a UML association's or an er
            // line's), its spot is that end's, and the line's label can only have a cell's. A
            // cell's size is not read: draw.io's edgeLabel has none.
            const Geo* spot = !own_at_end && e.geometry ? &*e.geometry : nullptr;
            if ((own.empty() || own_at_end) && ends.rest.empty()) {
                if (auto el = edge_labels.find(e.id);
                    el != edge_labels.end() && el->second.size() == 1) {
                    if (const Cell* cell = first_edge_label.at(e.id);
                        cell->geometry && cell->geometry->relative) {
                        spot = &*cell->geometry;
                        // And its look: draw.io writes the label's font and side on the cell. The
                        // middle, where a label is without them, goes unsaid.
                        if (shows_text) {
                            Style look = style_for(cell->style, true);
                            for (const char* k : { "align", "verticalAlign" }) {
                                if (const std::string* v = value_of(cell->style, k)) {
                                    look.set(k, *v);
                                }
                            }
                            keep_align_words(look);
                            for (const char* k : { "align", "verticalAlign", "fontSize",
                                     "fontColor", "fontStyle", "fontFamily" }) {
                                const std::string* v = look.find(k);
                                if (v && *v != "center" && *v != "middle") {
                                    rel.style->set(k, *v);
                                } else {
                                    rel.style->erase(k); // the line's own is not the cell's
                                }
                            }
                        }
                    }
                }
            }
            if (spot && shows_text && !in_set) {
                const Geo& g = *spot;
                // Within the bounds the layout reads (label_anchor_of), so neither number is
                // dropped.
                if (std::isfinite(g.x) && std::isfinite(g.y) && (g.x != 0 || g.y != 0)) {
                    // A turned line runs the other way: along and away both change sign.
                    const double along = reversed ? -g.x : g.x, away = reversed ? -g.y : g.y;
                    const std::string off = place_number(away, kMaxImportedOffset);
                    rel.style->set("labelAt",
                        place_number(along, 1) + (off != "0" ? "," + off : std::string()));
                }
                if (std::isfinite(g.offset.x) && std::isfinite(g.offset.y)
                    && (g.offset.x != 0 || g.offset.y != 0)) {
                    rel.style->set("labelOffset", place_pair(g.offset, kMaxImportedOffset));
                }
            }
            if (reversed) {
                properties.set("drawio.style",
                    drawio_flowchart::reversed_line_style(without_stub_mark(e.style_text)));
            }
            // An er line whose look is all its kind's has no style of its own to print.
            if (er_line && rel.style && rel.style->empty()) {
                rel.style.reset();
            }
            rel.properties = std::move(properties);
            // A line another line ends on, or a shape sits on, gets a name at once, which they
            // write.
            const bool named = ended_on.contains(e.id);
            rel.named = named;
            if (joined_at) {
                const auto& [off, mark] = joined.at(joined_at->id);
                ConnectorPair& pair = connector_pairs[{ off, off ? 0 : page_index, mark }];
                const std::optional<std::string>& step = joined_source ? target_id : source_id;
                std::string step_kind;
                if (auto it = step ? flow_kinds.find(*step) : flow_kinds.end();
                    it != flow_kinds.end()) {
                    step_kind = it->second;
                }
                (joined_source ? pair.to : pair.from)
                    .push_back(ConnectorHalf { page_index,
                        joined_source ? std::move(*to) : std::move(*from), std::move(step_kind), &e,
                        std::move(rel) });
                continue;
            }
            const bool to_itself = *from == *to && !from->relationship;
            auto rid = b.add_relationship(*from, *to, std::move(rel));
            if (!rid) {
                continue;
            }
            if (in_set) {
                b.patch_relationship(
                    *rid, [&](Relationship& r) { r.member_of.push_back(*in_set); });
            }
            // On a Google Cloud page, a path's colour and dots say what it is
            // (drawio_gcp::line_tags).
            if (gcp.google) {
                if (auto tags = drawio_gcp::line_tags(e.style); !tags.empty()) {
                    b.patch_relationship(*rid, [&](Relationship& r) {
                        r.tags.insert(r.tags.end(), tags.begin(), tags.end());
                    });
                }
            }
            er_subset_marks += subset_marks;
            if (to_itself) {
                ++self_lines;
            }
            // A line that another ends on, or that a class sits on, is named, so that they can name
            // it.
            if (named) {
                edge_lines.emplace(e.id, *rid);
            }
            stat("relationships")++;
            // A line on a row leaves its table from the row's side, as the layout routes it.
            // A category set's line is drawn to its circle, not where draw.io drew it.
            if (keep && e.geometry && !(er_line && (er_line->row_end || er_line->in))) {
                auto num = [&](std::string_view k) -> std::optional<double> {
                    const std::string* v = value_of(e.style, k);
                    if (!v) {
                        return std::nullopt;
                    }
                    double d = js_to_number(*v);
                    return std::isfinite(d) ? std::optional<double>(d) : std::nullopt;
                };
                auto pair = [&](std::string_view x, std::string_view y) -> std::optional<Point> {
                    auto a = num(x), c = num(y);
                    if (!a || !c) {
                        return std::nullopt;
                    }
                    return Point { *a, *c };
                };
                // On a class box's row, draw.io's exit and entry are fractions of the row, not the
                // box.
                auto on_row = [&](const std::optional<std::string>& c) {
                    return c && row_owner.count(*c) > 0;
                };
                auto exit = on_row(e.source) ? std::nullopt : pair("exitX", "exitY");
                auto entry = on_row(e.target) ? std::nullopt : pair("entryX", "entryY");
                std::vector<Point> points;
                for (const auto& p : e.geometry->points) {
                    points.push_back(at(p));
                }
                if (reversed) { // the line now runs from the drawing's target
                    std::swap(exit, entry);
                    std::reverse(points.begin(), points.end());
                }
                const std::string* edge_style = value_of(e.style, "edgeStyle");
                // A turned annotation is routed by its points, not as a message measured on the
                // drawn ends.
                const bool message = edge_style && *edge_style == "sequenceEdgeStyle"
                    && attached_from && attached_to && !reversed;
                // Only messages pay for looking their terminals up.
                const Cell* source = message ? find(e.source) : nullptr;
                const Cell* target = message ? find(e.target) : nullptr;
                if (source && target && source->vertex && target->vertex && source->geometry
                    && target->geometry) {
                    // A UML message: routed as draw.io routes it, its ends kept as fractions of
                    // their boxes.
                    const MessageTerminal s = message_end(*source, e, "exit");
                    const MessageTerminal t = message_end(*target, e, "entry");
                    // draw.io's lifeline of a terminal: the terminal or the lifeline it sits on.
                    auto lifeline_of = [&](const Cell& c, bool lifeline) {
                        if (lifeline) {
                            return &c;
                        }
                        const Cell* parent = find(c.parent);
                        return parent && parent->vertex && is_lifeline(*parent) ? parent : &c;
                    };
                    if (auto route = message_route(s, t,
                            lifeline_of(*source, s.lifeline) == lifeline_of(*target, t.lifeline),
                            points)) {
                        auto fraction = [](const MessageTerminal& m, Point p) {
                            return Point { m.width > 0 ? round4((p.x - m.x) / m.width) : 0.5,
                                m.height > 0 ? round4((p.y - m.y) / m.height) : 0.5 };
                        };
                        for (auto& p : route->via) {
                            p = Point { round2(p.x), round2(p.y) };
                        }
                        hints.emplace_back(RouteHint { *rid, std::move(route->via),
                            fraction(s, route->start), fraction(t, route->end) });
                        continue;
                    }
                }
                // A `perpendicular` line's stubs are written as its first and last waypoints, so
                // that draw.io, which has no such style, draws it through them, and the style says
                // so with `diadrawStubs=1`; the layout adds them again. Without the mark (a line on
                // a line) every waypoint is a bend point and stays.
                if (const std::string* stubs = value_of(e.style, "diadrawStubs"); stubs
                    && *stubs == "1" && edge_style && *edge_style == "perpendicular"
                    && points.size() >= 2) {
                    points.pop_back();
                    points.erase(points.begin());
                }
                if (!points.empty() || exit || entry) {
                    hints.emplace_back(RouteHint { *rid, std::move(points), exit, entry });
                }
            }
        }

        if (include.empty() && notes.empty()) {
            b.note("Page \"" + page.name + "\" is empty and has no view");
            return;
        }
        ViewInit view;
        view.decorations = std::move(notes);
        if (er.notation) {
            view.notation = er_alias + ':' + *er.notation;
        }
        view.algorithm = keep ? "fixed" : "layered";
        view.direction = keep ? Direction::Down : flow_direction(cells, by_id);
        view.include = std::move(include);
        view.hints = std::move(hints);
        page_views[page_index] = std::move(view);
    }

    void DrawioImport::join_connectors()
    {
        for (auto& [where, pair] : connector_pairs) {
            const std::string& mark = std::get<2>(where);
            // Both sides were decided from the same flows, so a half is alone only when the other's
            // line could not be read (its step was not imported). The pre-scan reads each page as
            // its own pass does (read_page), so no page it joined turns out not to be a flowchart.
            if (pair.from.empty() || pair.to.empty()) {
                for (const auto* lone : { &pair.from, &pair.to }) {
                    for (const auto& half : *lone) {
                        b.drop("Line " + half.edge->id + " on \"" + pages[half.page].name
                            + "\" goes to connector \"" + mark
                            + "\", whose other half was not read as a flow; it is not kept");
                    }
                }
                continue;
            }
            const ConnectorHalf& reach
                = pair.to.front(); // exactly one: the joining rule asks for it
            // The line keeps the look of its first half: the second half's own look, where it
            // differs other than at the connector (the export draws each half's arrowhead at its
            // own end), is reported once.
            auto look = [](const Values& style) {
                Values out;
                for (const auto& kv : style) {
                    // Not a look: each half's arrowhead at its own end (as the export draws them),
                    // where it meets its shapes, and keys that draw nothing different.
                    if (kv.first != "startArrow" && kv.first != "startFill"
                        && kv.first != "endArrow" && kv.first != "endFill"
                        && !kv.first.starts_with("exit") && !kv.first.starts_with("entry")
                        && kv.first != "html" && kv.first != "diadrawStubs"
                        && kv.first != "jettySize" && kv.first != "orthogonalLoop"
                        && !(kv.first == "rounded" && kv.second == "0")) {
                        out.push_back(kv);
                    }
                }
                std::ranges::sort(out);
                return out;
            };
            if (look(reach.edge->style) != look(pair.from.front().edge->style)) {
                b.drop("The look of line " + reach.edge->id + " on \"" + pages[reach.page].name
                    + "\", after connector \"" + mark
                    + "\", is not kept: the joined line is drawn like line "
                    + pair.from.front().edge->id);
            }
            bool label_reported = false;
            for (ConnectorHalf& leave : pair.from) {
                RelationshipInit rel = std::move(leave.rel);
                // The second half's label joins an unlabelled line; one that differs is reported
                // once.
                if (!rel.label) {
                    rel.label = reach.rel.label;
                } else if (reach.rel.label && *reach.rel.label != *rel.label
                    && !std::exchange(label_reported, true)) {
                    b.drop("The label \"" + *reach.rel.label + "\" of line " + reach.edge->id
                        + " on \"" + pages[reach.page].name + "\", after connector \"" + mark
                        + "\", is not kept: the joined line keeps \"" + *rel.label + "\"");
                }
                // The joined line's flowchart kind, from its two steps, as an unbroken line would
                // read.
                const bool doubled = drawio::is_double_line(leave.edge->style);
                const Values without_heads
                    = doubled ? drawio::without_arrowheads(leave.edge->style) : Values { };
                if (auto kind = drawio_flowchart::line_kind(
                        doubled ? without_heads : leave.edge->style, leave.kind, reach.kind);
                    kind && *kind != "annotates") {
                    rel.kind = b.use_library("flowchart", "*", "fc") + ':' + std::string(*kind);
                    if (!rel.style) {
                        rel.style = Style { };
                    }
                    keep_drawio_look(*rel.style, leave.edge->style, "relationships", *kind);
                    stat("flowchart lines")++;
                }
                auto rid = b.add_relationship(leave.step, reach.step, std::move(rel));
                if (!rid) {
                    continue;
                }
                stat("relationships")++;
                stat("flowchart connectors")++;
                if (auto& v = page_views[leave.page]) {
                    v->hints.emplace_back(ConnectorHint { *rid, mark });
                }
                if (auto& v = page_views[reach.page]; v && reach.page != leave.page) {
                    v->hints.emplace_back(ConnectorHint { *rid, mark });
                }
            }
        }
    }

    void DrawioImport::match_c4_instances()
    {
        if (!c4_instances.empty()) {
            std::set<ElementId, std::less<>> instance_ids;
            for (const C4Instance& i : c4_instances) {
                instance_ids.insert(i.id);
            }
            // Views into the model's elements: only instances, which are not in the map, are
            // patched.
            std::map<std::pair<std::string_view, std::string_view>, std::vector<const Element*>>
                by_name;
            for (const Element& el : b.model().elements) {
                if (!instance_ids.contains(el.id)) {
                    by_name[{ el.name, el.kind }].push_back(&el);
                }
            }
            std::vector<std::pair<ElementId, ElementId>> matched; // instance, what it is of
            double unmatched = 0;
            for (const C4Instance& i : c4_instances) {
                const auto found = by_name.find({ i.name, i.kind });
                const Element* of = nullptr;
                if (found != by_name.end()) {
                    const std::vector<const Element*>& all = found->second;
                    if (all.size() == 1) {
                        of = all.front();
                    } else if (std::ranges::count_if(
                                   all, [](const Element* el) { return el->parent.has_value(); })
                        == 1) {
                        of = *std::ranges::find_if(
                            all, [](const Element* el) { return el->parent.has_value(); });
                    }
                }
                if (of) {
                    matched.emplace_back(i.id, of->id);
                } else {
                    ++unmatched;
                }
            }
            by_name.clear(); // before the patches replace any element
            if (!matched.empty()) {
                const std::string kind = c4_alias() + ":instance";
                for (const auto& match : matched) {
                    if (const auto source = b.key_of(match.first)) {
                        b.patch(*source, [&](Element& el) {
                            el.kind = kind;
                            el.facts.push_back(
                                Fact { "of", { match.second }, FactValueKind::Element });
                        });
                    }
                }
            }
            if (unmatched > 0) {
                b.note(js_number_string(unmatched)
                    + " C4 instance(s) name no single container or system of the document and are "
                      "kept as boxes of their kind");
            }
        }
    }

    void DrawioImport::add_views()
    {
        for (std::size_t i = 0; i < pages.size(); ++i) {
            if (page_views[i]) {
                b.add_view(pages[i].name, std::move(*page_views[i]));
            }
        }
    }

    void DrawioImport::add_notes()
    {
        auto js_count = [](double n) { return js_number_string(n); };
        // The first ten of a list, comma-separated, for a note.
        auto first_ten = [](const auto& items, auto&& text) {
            std::string list;
            for (std::size_t i = 0; i < items.size() && i < 10; ++i) {
                list += (i ? ", " : "") + text(items[i]);
            }
            return list;
        };
        auto itself = [](const std::string& s) -> const std::string& { return s; };
        if (stat("hidden") > 0) {
            b.note(js_count(stat("hidden"))
                + " shapes on hidden layers or in collapsed containers are imported but not shown");
        }
        if (collapsed_seen) {
            b.note("Collapsed containers are shown collapsed");
        }
        // What each page reading read, in one wording.
        auto read_as = [&](double shapes, double lines, std::string_view page_kind,
                           std::string_view library) {
            if (shapes + lines > 0) {
                b.note(js_count(shapes) + " shapes and " + js_count(lines) + " lines on "
                    + std::string(page_kind) + " pages were read as kinds of the "
                    + std::string(library) + " library");
            }
        };
        read_as(er_shapes, er_lines, "entity relation", "er");
        if (er_moved > 0) {
            b.note(js_count(er_moved)
                + " label(s) at the relationship end of participation lines are not "
                  "multiplicities; they were read as "
                  "the entity end's role or joined the line's label");
        }
        if (er_subset_marks > 0) {
            b.note(js_count(er_subset_marks)
                + " subset mark(s) on a specialization's lines were read as what the line is "
                  "(er:subtype), not as its "
                  "label; no notation draws them yet");
        }
        if (er_stems > 0) {
            b.note(js_count(er_stems)
                + " line(s) that are a category set's stem (a specialization circle's line to its "
                  "supertype, a union's to "
                  "its subtype) were read as the set, which draws them: their draw.io id and look "
                  "are not kept, as a line "
                  "the set draws has no style of its own");
        }
        if (er_stem_labels > 0) {
            b.note(js_count(er_stem_labels)
                + " set stem(s) had labels besides the discriminator, which became their set's "
                  "description");
        }
        if (er_anchors > 0) {
            b.note(js_count(er_anchors)
                + " Barker supertype name(s) (draw.io's mxgraph.er.anchor) were read as their "
                  "box's name: the anchor's "
                  "draw.io id and look are not kept");
        }
        if (er_overruled > 0) {
            b.note(js_count(er_overruled)
                + " pages with entity relation marks were read as UML pages, which their UML marks "
                  "make them");
        }
        read_as(uml_shapes, uml_lines, "UML", "uml");
        if (scenario_pages > 0) {
            b.note(js_count(scenario_pages)
                + " pages that draw only a sequence diagram were read as scenarios, with "
                + js_count(scenario_messages)
                + " messages as their steps: the sequence layout draws them, and a message, bar or "
                  "destruction keeps no "
                  "draw.io id");
        }
        read_as(bpmn_shapes, bpmn_lines, "BPMN", "bpmn");
        if (bpmn_borrowed > 0) {
            b.note(js_count(bpmn_borrowed)
                + " BPMN shapes on pages that are not BPMN pages (a UML final node) were read as "
                  "kinds of the bpmn library");
        }
        if (bpmn_participants > 0) {
            b.note(js_count(bpmn_participants)
                + " choreography participants drawn only as bands were added as pools that no view "
                  "shows");
        }
        if (!unattached_boundaries.empty()) {
            b.note(js_count(static_cast<double>(unattached_boundaries.size()))
                + " boundary events sit on no activity and are attached to none: "
                + first_ten(unattached_boundaries, itself));
        }
        if (!loose_ports.empty()) {
            b.note(js_count(static_cast<double>(loose_ports.size()))
                + " UML pins and entry and exit points sit on no shape's edge, or hold shapes, "
                  "and were read as plain shapes: "
                + first_ten(loose_ports, itself));
        }
        if (!bpmn_approximate.empty()) {
            b.note("Gateways with markers BPMN does not define were read as exclusive gateways "
                   "without a marker: "
                + first_ten(bpmn_approximate, itself));
        }
        if (c4_shapes + c4_lines > 0) {
            b.note(js_count(c4_shapes) + " shapes and " + js_count(c4_lines)
                + " lines from draw.io's C4 palette were read as C4 kinds, with their names, "
                  "technologies and descriptions");
        }
        if (c4_own_labels > 0) {
            b.note(js_count(c4_own_labels)
                + " C4 shapes have a label of their own, which stays their name; their C4 data "
                  "stays as properties");
        }
        read_as(stat("flowchart symbols"), stat("flowchart lines"), "flowchart", "flowchart");
        if (stat("flowchart connectors") > 0) {
            b.note(js_count(stat("flowchart connectors"))
                + " lines drawn through connectors were joined into one line each");
        }
        if (stat("loop lines") > 0) {
            b.note(js_count(stat("loop lines"))
                + " lines between a loop limit and the loop's steps are drawn by the loop");
        }
        if (self_lines > 0) {
            b.note(js_count(self_lines)
                + " lines from a shape to itself are kept, but DiaDraw does not draw them yet");
        }
        if (stat("anchors") > 0) {
            b.note(js_count(stat("anchors"))
                + " loose connector ends were kept with invisible anchors");
        }
        if (!unknown_shapes.empty()) {
            b.note("Unknown shapes were drawn as rectangles: "
                + first_ten(unknown_shapes,
                    [](const auto& shape) -> const std::string& { return shape.first; }));
        }
        if (stat("artwork") > 0) {
            b.note(js_count(stat("artwork"))
                + " stencil shapes are drawn with draw.io's artwork from the drawio-* libraries "
                  "(Apache-2.0; not for use in "
                  "Atlassian products; vendor icons are the vendors' trademarks)");
        }
        if (stat("stencils") > 0) {
            b.note(js_count(stat("stencils"))
                + " stencil shapes (icons from shape libraries) are drawn as plain icon boxes");
        }
        if (!keep) {
            b.note("Positions and sizes were not imported; DiaDraw lays the diagram out");
        }
    }

    ImportResult DrawioImport::run() &&
    {
        if (!read_pages()) {
            return finish();
        }
        // Drawn with draw.io's defaults, whatever its style blocks leave unsaid.
        b.set_theme(std::string(kDrawioTheme));
        prescan_connectors();
        for (std::size_t page_index = 0; page_index < pages.size(); ++page_index) {
            import_page(page_index);
        }
        join_connectors();
        match_c4_instances();
        add_views();
        add_notes();
        return finish();
    }

} // namespace

ImportResult import_drawio(std::string_view bytes, const DrawioOptions& options)
{
    return DrawioImport(bytes, options).run();
}

} // namespace dd::io

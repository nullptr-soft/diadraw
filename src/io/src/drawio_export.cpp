// Port of packages/import/src/drawio-export.ts.

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "aws_import.hpp"
#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/model.hpp"
#include "diadraw/render/svg.hpp"
#include "drawio_aws.hpp"
#include "drawio_c4.hpp"
#include "drawio_cloud.hpp"
#include "drawio_er.hpp"
#include "drawio_flowchart.hpp"
#include "drawio_gcp.hpp"
#include "drawio_labels.hpp"
#include "drawio_style.hpp"
#include "drawio_uml.hpp"
#include "gcp_import.hpp"

namespace dd::io {

namespace {

    const std::vector<std::string> kNoLines;
    const library::MemberCompartments kAttributesAndMethods { "attribute", "method", false };
    /// Whether the element is a UML component that lists its interfaces, which draw.io draws in a
    /// box of its own.
    bool lists_interfaces(const Element& e, std::string_view library_kind)
    {
        return library_kind == "uml:component"
            && (e.compartment_lines(drawio_uml::kInterfaceLists.attributes)
                || e.compartment_lines(drawio_uml::kInterfaceLists.operations));
    }

    /// Text as the value of an XML attribute.
    std::string attr(std::string_view v)
    {
        std::string out;
        for (char c : v) {
            switch (c) {
            case '&':
                out += "&amp;";
                break;
            case '"':
                out += "&quot;";
                break;
            case '<':
                out += "&lt;";
                break;
            case '>':
                out += "&gt;";
                break;
            case '\n':
                out += "&#10;";
                break;
            default:
                out.push_back(c);
            }
        }
        return out;
    }

    /// A number with at most two decimals.
    std::string num(double v) { return js_number_string(js_round(v * 100) / 100); }

    /// A fraction of a box, fine enough to place a point on a large one.
    std::string fraction(double v) { return js_number_string(js_round(v * 10000) / 10000); }

    /// ``k.replace(/[^\w.-]/g, '_')``, one `_` per UTF-16 unit as in JavaScript.
    std::string data_key(std::string_view k)
    {
        std::string out;
        for (std::size_t i = 0; i < k.size();) {
            std::size_t start = i;
            std::uint32_t cp = next_code_point(k, i);
            bool keep = (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z')
                || (cp >= '0' && cp <= '9') || cp == '_' || cp == '.' || cp == '-';
            if (keep) {
                out.append(k, start, i - start);
            } else {
                out.append(cp >= 0x10000 ? 2 : 1, '_');
            }
        }
        return out;
    }

    /// The start of a draw.io style that draws a base shape.
    std::string shape_style(std::string_view shape)
    {
        static const std::map<std::string, std::string, std::less<>> m {
            { "rect", "rounded=0" },
            { "rounded", "rounded=1" },
            { "stadium", "rounded=1;arcSize=50" },
            { "ellipse", "ellipse" },
            { "circle", "ellipse;aspect=fixed" },
            { "interface", "ellipse;aspect=fixed;verticalLabelPosition=bottom;verticalAlign=top" },
            { "rhombus", "rhombus" },
            { "triangle", "triangle" },
            { "hexagon", "shape=hexagon;perimeter=hexagonPerimeter2" },
            { "octagon", "shape=mxgraph.basic.octagon2" },
            { "cylinder", "shape=cylinder3;boundedLbl=1" },
            { "queue", "shape=cylinder3;direction=south" },
            { "parallelogram", "shape=parallelogram;perimeter=parallelogramPerimeter" },
            { "trapezoid", "shape=trapezoid;perimeter=trapezoidPerimeter" },
            { "document", "shape=document;boundedLbl=1" },
            { "cloud", "ellipse;shape=cloud" },
            { "actor", "shape=umlActor;verticalLabelPosition=bottom;verticalAlign=top" },
            { "person", "shape=umlActor;verticalLabelPosition=bottom;verticalAlign=top" },
            { "note", "shape=note" },
            { "card", "shape=card" },
            { "step", "shape=step;perimeter=stepPerimeter" },
            { "arrow", "shape=singleArrow" },
            { "process", "shape=process" },
            { "cube", "shape=cube" },
            { "swimlane", "swimlane;startSize=26" },
            { "folder", "shape=folder" },
            { "frame", "shape=umlFrame" },
            { "lifeline",
                "shape=umlLifeline;perimeter=lifelinePerimeter;collapsible=0;recursiveResize=0" },
            { "module", "shape=module" },
            { "pushpin", "shape=mxgraph.ios.iPin" },
            // draw.io has no category set or exclusive arc: a circle, and the arc's name as text.
            { "category", "ellipse;aspect=fixed" },
            { "arc", "text;strokeColor=none;fillColor=none" },
            { "text", "text;strokeColor=none;fillColor=none" },
            { "image", "rounded=0" },
            { "invisible", "group" },
            { "looplimit", "shape=loopLimit" },
            // The flowchart outlines, as draw.io's flowchart stencils draw them.
            { "delay", "shape=mxgraph.flowchart.delay" },
            { "display", "shape=mxgraph.flowchart.display" },
            { "stored", "shape=mxgraph.flowchart.stored_data" },
            { "internal", "shape=mxgraph.flowchart.internal_storage" },
            { "tape", "shape=mxgraph.flowchart.sequential_data" },
            { "drum", "shape=mxgraph.flowchart.direct_data" },
            { "documents", "shape=mxgraph.flowchart.multi-document" },
            { "papertape", "shape=mxgraph.flowchart.paper_tape" },
            { "manualinput", "shape=mxgraph.flowchart.manual_input" },
            { "manual", "shape=mxgraph.flowchart.manual_operation" },
            { "merge", "shape=mxgraph.flowchart.merge_or_storage" },
            { "offline", "shape=mxgraph.flowchart.merge_or_storage" },
            { "extract", "shape=mxgraph.flowchart.extract_or_measurement" },
            { "collate", "shape=mxgraph.flowchart.collate" },
            { "sort", "shape=mxgraph.flowchart.sort" },
            { "parallel", "shape=mxgraph.flowchart.parallel_mode" },
            { "bracket", "shape=mxgraph.flowchart.annotation_1" },
            { "cardfile", "shape=card" },
            { "table", "swimlane;startSize=30;fontStyle=1" },
            { "row", "text;strokeColor=none;fillColor=none;align=left;spacingLeft=8" },
        };
        auto it = m.find(shape);
        return it == m.end() ? "rounded=0" : it->second;
    }

    /// Whether a style value would end its entry in draw.io's `key=value;` text, and so add keys of
    /// its own.
    bool ends_entry(std::string_view value) { return value.find(';') != std::string_view::npos; }

    /// What an element holds on the page: nothing, only adornments (children anchored to a spot of
    /// it, as an icon on its corner), or shapes of its own.
    enum class Holds : std::uint8_t { Nothing, Adornments, Shapes };

    /// The fontStyle bits a label's tags write: bold, italic, underline and strike-through.
    constexpr int kLabelFontBits = 15;

    /// `name` as HTML when `look` styles parts of it (fontRuns, else lineFontStyles), as the
    /// renderer reads them; empty when it does not, or what it says does not fit the name.
    std::string styled_name(const Style& look, std::string_view name)
    {
        std::vector<int> bits;
        if (const std::string* runs = look.find("fontRuns")) {
            bits = font_run_bits(*runs, name);
        }
        if (const std::string* lines = look.find("lineFontStyles"); bits.empty() && lines) {
            const std::vector<int> styles = line_font_styles(*lines);
            if (std::cmp_not_equal(styles.size(), std::ranges::count(name, '\n') + 1)) {
                return "";
            }
            std::size_t line = 0;
            for (std::size_t at = 0; at < name.size();) {
                bits.push_back(styles[line]);
                if (name[at] == '\n') {
                    ++line;
                }
                next_code_point(name, at);
            }
        }
        return bits.empty() ? "" : drawio_labels::styled_html(name, bits);
    }

    /// A draw.io style for an element that did not come from draw.io; `style` blocks under its own,
    /// its kind's look (built in or declared in the document) under those.
    /// `rules` indexes the model's style blocks, a kind's block reaching the kinds built on it.
    /// `shape_out`, when given, is set to the outline the element draws as. `side_header`, for a
    /// lane the layout placed: whether its name runs down its side. `html_out`, when given, is set
    /// to the name as HTML when parts of it have a font style of their own (a cell with that label
    /// takes its style from font_in_label).
    std::string element_style(const Element& written, Holds holds, const Model& model,
        const KindResolver& kinds, const RuleIndex& rules, bool* shows_name_out = nullptr,
        std::string* shape_out = nullptr, std::optional<bool> side_header = std::nullopt,
        std::string* html_out = nullptr)
    {
        const bool container = holds != Holds::Nothing;
        Element e = written;
        apply_rule_shape(rules, e); // a style block's shape, before the kind's
        apply_declared_kind(model.kinds, e);
        // The library kind, looked up once: its shape, its notation and (in kind_style) its style.
        const std::optional<KindArt> art = library_kind(e, kinds);
        const std::string notation = notation_of(e, art);
        // As the SVG draws it: a kind that hides names (a UML initial node), unless the element has
        // a shape of its own.
        if (shows_name_out) {
            *shows_name_out = e.shape || shows_name(e, art ? &*art : nullptr);
        }
        // A kind's own outline, as the SVG draws it (a library shape by its kind's outline: a BPMN
        // task's rounded box, an event's ellipse); other boxes stay rounded leaves and square
        // containers.
        std::string shape;
        if (e.shape || (art && art->shape)) {
            shape = outline_of(e, art, kinds);
        } else if (auto own = kind_shape(e.kind); own && *own != "rect" && *own != "rounded") {
            shape = *own;
        } else {
            shape = container ? "rect" : "rounded";
        }
        if (shape_out) {
            *shape_out = shape;
        }
        if (!e.shape && art && art->shape) {
            e.shape = art->shape; // with_kind, without a copy
        }
        std::vector<std::string> parts { shape_style(shape) };
        // A push pin is far narrower than its name, which is not wrapped to it.
        const bool pushpin = shape == "pushpin";
        if (!pushpin) {
            parts.emplace_back("whiteSpace=wrap");
        }
        parts.emplace_back("html=1");
        static const std::map<std::string, std::string, std::less<>> map { { "fill", "fillColor" },
            { "stroke", "strokeColor" }, { "fontColor", "fontColor" }, { "fontSize", "fontSize" },
            { "fontStyle", "fontStyle" }, { "strokeWidth", "strokeWidth" }, { "dashed", "dashed" },
            { "dashPattern", "dashPattern" }, { "opacity", "opacity" }, { "align", "align" },
            { "verticalAlign", "verticalAlign" }, { "labelPosition", "labelPosition" },
            { "verticalLabelPosition", "verticalLabelPosition" }, { "size", "size" },
            { "direction", "direction" }, { "tabWidth", "tabWidth" }, { "tabHeight", "tabHeight" },
            { "tabPosition", "tabPosition" }, { "jettyWidth", "jettyWidth" },
            { "jettyHeight", "jettyHeight" }, { "spacingTop", "spacingTop" },
            { "spacingLeft", "spacingLeft" }, { "spacingRight", "spacingRight" },
            { "spacingBottom", "spacingBottom" }, { "boundedLbl", "boundedLbl" },
            { "participant", "participant" }, { "lifelineDashed", "lifelineDashed" },
            { "horizontal", "horizontal" }, { "fontFamily", "fontFamily" } };
        Style look = rule_style(rules, e, kind_style(model.kinds, e, art));
        // UML's initial node, fork, join and junction are solid; draw.io's default fill is white.
        if (notation == "uml:initial" || notation == "uml:fork" || notation == "uml:join"
            || notation == "uml:junction") {
            for (const char* key : { "fill", "stroke" }) {
                if (!look.find(key)) {
                    look.set(key, "#000000");
                }
            }
        }
        if (e.style) {
            for (const auto& [k, v] : *e.style) {
                look.set(k, v);
            }
        }
        if (side_header) {
            look.set("horizontal", *side_header ? "0" : "1");
        }
        if (html_out) {
            *html_out = styled_name(look, e.name);
        }
        // As the renderer places a container's name: where its style says when it is drawn as its
        // own shape (a draw.io import's), else at the top.
        if (container) {
            const std::string* placed = look.find("verticalAlign");
            const bool own_shape = e.style || shape == "swimlane";
            if (!own_shape || !placed || placed->empty() || *placed == "default") {
                look.set("verticalAlign", "top");
            }
        }
        // A frame's tab is draw.io's umlFrame `width` and `height`, its body fill
        // swimlaneFillColor.
        static constexpr std::array<std::pair<std::string_view, std::string_view>, 3> kFrameKeys {
            { { "tabWidth", "width" }, { "tabHeight", "height" },
                { "bodyFill", "swimlaneFillColor" } }
        };
        const bool frame = shape == "frame";
        // A swimlane's header depth is draw.io's startSize (written after the 26 its shape style
        // has, so it wins), its body fill swimlaneFillColor.
        static constexpr std::array<std::pair<std::string_view, std::string_view>, 2>
            kSwimlaneKeys { { { "size", "startSize" }, { "bodyFill", "swimlaneFillColor" } } };
        // draw.io's pin has no fillColor: its head is shaded from fillColor2 to fillColor3, and its
        // needle has a colour of its own. The same colour in each keeps it flat; a head without a
        // fill is white, as draw.io's other shapes are.
        if (pushpin) {
            const auto colour_or = [&](std::string_view key, std::string_view fallback) {
                const std::string* v = look.find(key);
                return v && !v->empty() && *v != "default" && !ends_entry(*v)
                    ? *v
                    : std::string(fallback);
            };
            const std::string head = colour_or("fill", "#ffffff");
            parts.push_back("fillColor2=" + head);
            parts.push_back("fillColor3=" + head);
            parts.push_back("pinStemColor=" + colour_or("stroke", "#000000"));
            // DiaDraw writes the name below unless the look places it; draw.io over the pin.
            if (const std::string* at = look.find("verticalLabelPosition");
                !at || at->empty() || *at == "bottom") {
                parts.emplace_back("verticalLabelPosition=bottom;verticalAlign=top");
            }
        }
        const bool swimlane = shape == "swimlane";
        // Without a bodyFill a swimlane's body takes its fill; draw.io's would be unfilled, so it
        // is said.
        if (const std::string* body = look.find("bodyFill");
            swimlane && (!body || *body == "default")) {
            if (const std::string* fill = look.find("fill");
                fill && !fill->empty() && *fill != "default") {
                parts.push_back("swimlaneFillColor=" + *fill);
            }
        }
        for (const auto& [k, v] : look) {
            if (ends_entry(v)) {
                continue; // no value DiaDraw draws has one
            }
            if (pushpin && k == "fill") {
                continue; // its head's colours, above
            }
            if (swimlane) {
                const auto lane_key = std::ranges::find(kSwimlaneKeys, std::string_view(k),
                    &std::pair<std::string_view, std::string_view>::first);
                if (lane_key != kSwimlaneKeys.end()) {
                    if (v != "default") {
                        parts.push_back(std::string(lane_key->second) + "=" + v);
                    }
                    continue;
                }
            }
            const auto frame_key = frame
                ? std::ranges::find(kFrameKeys, std::string_view(k),
                      &std::pair<std::string_view, std::string_view>::first)
                : kFrameKeys.end();
            // DiaDraw's `default` body is unfilled; draw.io's is white.
            if (frame_key != kFrameKeys.end()) {
                parts.push_back(std::string(frame_key->second) + "="
                    + (k == "bodyFill" && v == "default" ? "none" : v));
            } else if (auto it = map.find(k); it != map.end()) {
                parts.push_back(it->second + "=" + v);
            }
        }
        // draw.io gives a container a button that folds it, which a box with only an icon on its
        // corner does not have.
        if (holds == Holds::Shapes) {
            parts.emplace_back("container=1");
        }
        std::string out;
        for (const auto& p : parts) {
            out += p + ";";
        }
        return out;
    }

    /// Calls `f` with each `;`-separated entry of a draw.io style, in order.
    template <class F> void for_each_style_entry(std::string_view style, F&& f)
    {
        for (std::size_t start = 0; start < style.size();) {
            std::size_t end = style.find(';', start);
            if (end == std::string_view::npos) {
                end = style.size();
            }
            f(style.substr(start, end - start));
            start = end + 1;
        }
    }

    /// The side of a ball a line to it comes from, from the end of its route (on the ball's
    /// outline), or the point before the end when the end is the centre; as render places a socket.
    enum class BallSide : std::uint8_t { East, South, West, North };

    /// The side of a ball that the route's end comes from.
    BallSide side_from(Point centre, const std::vector<Point>& route)
    {
        Point from = route.back();
        if (std::hypot(from.x - centre.x, from.y - centre.y) < 1e-6 && route.size() >= 2) {
            from = route[route.size() - 2];
        }
        const double dx = from.x - centre.x, dy = from.y - centre.y;
        if (std::abs(dx) >= std::abs(dy)) {
            return dx < 0 ? BallSide::West : BallSide::East;
        }
        return dy < 0 ? BallSide::North : BallSide::South;
    }

    constexpr std::array<std::string_view, 4> kBallDirection { "east", "south", "west", "north" };

    /// A ball's lines on a page: whether any provides it and any requires it, the votes of its
    /// lines for the side a socket's back faces (a requiring line's side, the side across from a
    /// providing one's), the side it faces, and the lines drawn plain, each with the arrowhead
    /// (draw.io's socket or hollow ball) that says its kind where the side it comes from cannot.
    struct BallLines {
        struct Line {
            std::string_view id;
            bool provides = false;
            bool keyword = false; // its label starts with a «keyword»: no plain line, then
            std::optional<Point> from; // the centre of the element it comes from
        };
        bool provided = false, required = false;
        std::array<int, 4> votes { };
        BallSide side = BallSide::East;
        std::vector<Line> lines;
        std::unordered_map<std::string_view, std::string_view>
            plain; // line → its end mark, or none

        /// The side a ball's socket faces, and the mark of each line the import would not read as
        /// its kind from the shape alone: a line with a «keyword» (only a plain line takes the
        /// shape's kind), and a ball in a socket's line from a side that reads as the other kind
        /// (drawio_uml::reads_provides). The mark is draw.io's socket or hollow ball at its end.
        void settle(Point centre);
        /// The draw.io cell of a ball with lines to it, in `box` round the ball: draw.io's
        /// `lollipop` with no stick (a ball only provided), `requiredInterface` (a socket alone) or
        /// `providedRequiredInterface` (a ball in a socket), the last two turned (`direction`) to
        /// the side settle_ball chose. Its paint (`style`'s other keys) stays; the bounds of a
        /// socket alone are its half of the box. None when no line provides or requires it.
        [[nodiscard]] std::optional<std::string> style(std::string_view style, Box& box) const;
    };

    void BallLines::settle(Point centre)
    {
        side = static_cast<BallSide>(std::ranges::max_element(votes) - votes.begin());
        const std::string_view d = kBallDirection[static_cast<std::size_t>(side)];
        for (const auto& line : lines) {
            bool misread = line.keyword;
            if (!misread && provided && required) {
                misread = !line.from
                    || drawio_uml::reads_provides(
                           d, line.from->x - centre.x, line.from->y - centre.y)
                        != line.provides;
            }
            plain.emplace(
                line.id, misread ? (line.provides ? "oval" : "halfCircle") : std::string_view());
        }
    }

    std::optional<std::string> BallLines::style(std::string_view style, Box& box) const
    {
        if (!required && !provided) {
            return std::nullopt;
        }
        std::string out;
        if (!required) {
            out = "shape=lollipop;size=" + num(std::min(box.width, box.height)) + ";";
        } else {
            out = provided ? "shape=providedRequiredInterface;" : "shape=requiredInterface;";
            if (side != BallSide::East) {
                out.append("direction=")
                    .append(kBallDirection[static_cast<std::size_t>(side)])
                    .append(";");
            }
        }
        for_each_style_entry(style, [&](std::string_view part) {
            if (!part.empty() && part != "ellipse" && !part.starts_with("aspect=")
                && !part.starts_with("shape=") && !part.starts_with("direction=")
                && !part.starts_with("size=")) {
                out.append(part).push_back(';');
            }
        });
        if (!provided) {
            const double cx = box.x + box.width / 2, cy = box.y + box.height / 2;
            if (side == BallSide::East || side == BallSide::West) {
                box.width /= 2;
                if (side == BallSide::East) {
                    box.x = cx;
                }
            } else {
                box.height /= 2;
                if (side == BallSide::South) {
                    box.y = cy;
                }
            }
        }
        return out;
    }

    /// The value of `key` in draw.io's `key=value;` style text, or nothing. A repeated key's last
    /// value counts, as draw.io reads it.
    std::optional<std::string_view> style_key(std::string_view style, std::string_view key)
    {
        std::optional<std::string_view> found;
        for_each_style_entry(style, [&](std::string_view part) {
            if (const std::size_t eq = part.find('=');
                eq != std::string_view::npos && part.substr(0, eq) == key) {
                found = part.substr(eq + 1);
            }
        });
        return found;
    }

    /// `style` (draw.io's `key=value;` text) with `key` set to `value`, in place when it is there.
    std::string with_style_key(
        const std::string& style, std::string_view key, std::string_view value)
    {
        std::string out;
        bool done = false;
        for_each_style_entry(style, [&](std::string_view part) {
            if (part.empty()) {
                return;
            }
            if (const std::size_t eq = part.find('=');
                eq != std::string_view::npos && part.substr(0, eq) == key) {
                out.append(key).append("=").append(value).append(";");
                done = true;
            } else {
                out.append(part).append(";");
            }
        });
        if (!done) {
            out.append(key).append("=").append(value).append(";");
        }
        return out;
    }

    /// The arrowhead `notation` draws for an end's multiplicity (a crow's foot), unless the end
    /// draws a mark of its own (a diamond, an open arrowhead, a cross: put_end_arrows).
    const std::string* multiplicity_arrow(const LineNotation* notation, const RelationshipEnd& end)
    {
        if (!notation || !end.multiplicity || end.aggregation != Aggregation::None
            || end.navigable) {
            return nullptr;
        }
        return notation->end_arrows.find(*end.multiplicity);
    }

    /// The draw.io style of a line: what the renderer would draw, put in draw.io's keys.
    std::string relationship_style(const Relationship& r, const Model& model, const LibraryArt& art,
        const LineNotation* notation, const RuleIndex& rules, const RelationshipEnd& source_end,
        const RelationshipEnd& target_end)
    {
        const RelationshipKindResolver& library = art.relationships;
        // What the kind's notation draws (each multiplicity as a crow's foot, the look a fact adds)
        // and the arrowheads the ends draw go over the kind's look, under the style blocks, as the
        // renderer draws them.
        Style look = relationship_kind_style(model.kinds, r.kind, library);
        if (notation) {
            if (const std::string* a = multiplicity_arrow(notation, source_end)) {
                look.set("startArrow", *a);
            }
            if (const std::string* a = multiplicity_arrow(notation, target_end)) {
                look.set("endArrow", *a);
            }
            for (const auto& [fact, style] : notation->fact_styles) {
                if (fact_holds(r.facts, fact)) {
                    for (const auto& [k, v] : style) {
                        look.set(k, v);
                    }
                }
            }
        }
        put_end_arrows(look, source_end, target_end);
        const Style from_rules = rule_style(rules, r, look);
        auto st = [&](std::string_view k) -> const std::string* {
            const std::string* v = r.style ? r.style->find(k) : nullptr;
            if (!v) {
                v = from_rules.find(k);
            }
            return v && !ends_entry(*v) ? v : nullptr;
        };
        const std::string* rounded = st("rounded");
        // In a document drawn with the drawio theme a line without an edgeStyle is straight, as
        // draw.io's default is: one imported without its `drawio.style` must not come back as an
        // elbow, whether a block gives it a look or none does.
        const char* fallback = r.style || is_drawio_theme(model.theme, model.themes)
            ? "none"
            : "orthogonalEdgeStyle";
        std::vector<std::string> parts { "edgeStyle="
                + (st("edgeStyle") ? *st("edgeStyle") : std::string(fallback)),
            std::string("rounded=") + (rounded && *rounded == "1" ? "1" : "0"), "html=1" };
        if (st("endArrow") && !st("endArrow")->empty()) {
            parts.push_back("endArrow=" + *st("endArrow"));
        }
        if (st("endFill") && !st("endFill")->empty()) {
            parts.push_back("endFill=" + *st("endFill"));
        }
        if (st("startArrow") && !st("startArrow")->empty()) {
            parts.push_back("startArrow=" + *st("startArrow"));
        } else if (r.bidirectional) {
            parts.emplace_back("startArrow=classic");
        }
        if (st("startFill") && !st("startFill")->empty()) {
            parts.push_back("startFill=" + *st("startFill"));
        }
        bool dashed = st("dashed") && *st("dashed") == "1";
        if (dashed) {
            parts.emplace_back("dashed=1");
        }
        for (const char* k : { "opacity", "fontColor", "fontSize", "fontStyle" }) {
            if (const std::string* v = st(k); v && !v->empty()) {
                parts.push_back(std::string(k) + "=" + *v);
            }
        }
        const std::string* pattern = st("dashPattern");
        if (dashed && pattern && !pattern->empty()) {
            parts.push_back("dashPattern=" + *pattern);
        }
        const std::string* curved = st("curved");
        if (curved && *curved == "1") {
            parts.emplace_back("curved=1");
        }
        if (st("stroke") && !st("stroke")->empty()) {
            parts.push_back("strokeColor=" + *st("stroke"));
        }
        if (st("strokeWidth") && !st("strokeWidth")->empty()) {
            parts.push_back("strokeWidth=" + *st("strokeWidth"));
        }
        if (st("fontFamily") && !st("fontFamily")->empty()) {
            parts.push_back("fontFamily=" + *st("fontFamily"));
        }
        // Which side of its spot the label is on, as the layout reads it.
        for (const char* k : { "align", "verticalAlign" }) {
            if (const std::string* v = st(k); v && !v->empty()) {
                parts.push_back(std::string(k) + "=" + *v);
            }
        }
        std::string out;
        for (const auto& p : parts) {
            out += p + ";";
        }
        return out;
    }

    /// `style` for a cell whose label's tags say all of its bold, italic, underline and
    /// strike-through: without those bits of its fontStyle, draw.io's own bold for a swimlane too,
    /// which would add to them.
    std::string font_in_label(const std::string& style)
    {
        const auto font = style_key(style, "fontStyle");
        if (!font && !style.starts_with("swimlane")) {
            return style;
        }
        const int bits = font ? js_to_int32(js_to_number(*font)) : 0;
        return with_style_key(style, "fontStyle", std::to_string(bits & ~kLabelFontBits));
    }

    /// Whether a draw.io style routes the edge as a sequence message.
    bool sequence_message(std::string_view style)
    {
        return style_key(style, "edgeStyle") == "sequenceEdgeStyle";
    }

    /// `style` (draw.io's `key=value;` text) without `key`, every time it is there.
    std::string without_style_key(const std::string& style, std::string_view key)
    {
        std::string out;
        for_each_style_entry(style, [&](std::string_view part) {
            if (part.empty()) {
                return;
            }
            const std::size_t eq = part.find('=');
            if (eq != std::string_view::npos && part.substr(0, eq) == key) {
                return;
            }
            out.append(part).append(";");
        });
        return out;
    }

    /// Whether `a` and `b` say the same of what a key column says: key, partial key, foreign key
    /// and alternate keys.
    bool same_key_facts(const Facts& a, const Facts& b)
    {
        for (const char* fact : { "key", "partial", "foreign" }) {
            if (fact_holds(a, fact) != fact_holds(b, fact)) {
                return false;
            }
        }
        const Fact* x = fact_holds(a, "alternate") ? find_fact(a, "alternate") : nullptr;
        const Fact* y = fact_holds(b, "alternate") ? find_fact(b, "alternate") : nullptr;
        return !x == !y && (!x || x->values == y->values);
    }

    /// A row's key column text: draw.io's text the import kept (`kept`, such as `FK1,FK2` or
    /// `pk, fk1`) while it says the row's facts, else the marks the kind draws for them (`marks`,
    /// `PK,FK`), with the kept numbered foreign keys (`FK1`) in place of `FK` while the row is
    /// still one.
    std::string key_column(const std::string* kept, const Facts& facts, std::string marks)
    {
        if (!kept) {
            return marks;
        }
        if (same_key_facts(drawio_er::key_facts(*kept), facts)) {
            return *kept;
        }
        if (!fact_holds(facts, "foreign")) {
            return marks;
        }
        std::string numbered; // the kept foreign keys, as written
        for (const std::string_view mark : drawio_er::key_marks(*kept)) {
            if (!drawio_er::is_foreign_mark(mark)) {
                continue;
            }
            if (!numbered.empty()) {
                numbered += ',';
            }
            numbered += mark;
        }
        if (numbered.empty()) {
            return marks;
        }
        std::string out;
        for (std::size_t start = 0; start <= marks.size();) {
            std::size_t end = marks.find(',', start);
            if (end == std::string::npos) {
                end = marks.size();
            }
            const std::string_view mark = std::string_view(marks).substr(start, end - start);
            if (!out.empty()) {
                out += ',';
            }
            out += mark == "FK" ? std::string_view(numbered) : mark;
            start = end + 1;
        }
        return out;
    }

    /// Whether draw.io's `style` names an ellipse (`ellipse;` or `shape=ellipse`).
    bool ellipse_style(const std::string& style)
    {
        const auto shape = style_key(style, "shape");
        if (shape) {
            return *shape == "ellipse";
        }
        bool bare = false;
        for_each_style_entry(
            style, [&](std::string_view part) { bare = bare || part == "ellipse"; });
        return bare;
    }

    /// An imported Chen shape's kept draw.io style (`style`), with each part of its look that
    /// restates a fact made to say what the element says now: an er:attribute's underline
    /// (fontStyle 4) its key, with a dotted underline (16) too a partial key, its dashed border
    /// derived, each as its own style states it, else as its facts do (the kind's factStyles draw
    /// them so), and its double ellipse multivalued; an er:relationship's double rhombus
    /// identifying. A part that already agrees is left as draw.io wrote it.
    std::string reconcile_er_look(std::string style, const Element& e, std::string_view kind)
    {
        if (kind == "er:attribute") {
            const std::string* own_font = e.style ? e.style->find("fontStyle") : nullptr;
            const auto font = style_key(style, "fontStyle");
            const int bits = font ? drawio::font_bits(*font) : 0;
            const int want = own_font            ? drawio::font_bits(*own_font) & (4 | 16)
                : fact_holds(e.facts, "partial") ? 4 | 16
                : fact_holds(e.facts, "key")     ? 4
                                                 : 0;
            if ((bits & (4 | 16)) != want) {
                const int now = (bits & ~(4 | 16)) | want;
                style = now ? with_style_key(style, "fontStyle", std::to_string(now))
                            : without_style_key(style, "fontStyle");
            }
            const bool multivalued = fact_holds(e.facts, "multivalued");
            bool doubled = style_key(style, "shape") == "doubleEllipse";
            bool bare = false; // the bare `doubleEllipse;` name, without `shape=`
            for_each_style_entry(
                style, [&](std::string_view part) { bare = bare || part == "doubleEllipse"; });
            if (!multivalued && (doubled || bare)) {
                std::string out; // an ellipse, without the room its inner ring kept (`margin`)
                for_each_style_entry(style, [&](std::string_view part) {
                    if (!part.empty()) {
                        out.append(part == "doubleEllipse" ? std::string_view("ellipse") : part)
                            .append(";");
                    }
                });
                out = without_style_key(out, "margin");
                style = doubled ? with_style_key(out, "shape", "ellipse") : std::move(out);
            } else if (multivalued && !doubled && !bare && ellipse_style(style)) {
                style = with_style_key(style, "shape", "doubleEllipse");
            }
            const std::string* own_dashed = e.style ? e.style->find("dashed") : nullptr;
            const bool want_dashed
                = own_dashed ? *own_dashed == "1" : fact_holds(e.facts, "derived");
            const bool dashed = style_key(style, "dashed") == "1";
            if (want_dashed != dashed) {
                style = dashed ? without_style_key(style, "dashed")
                               : with_style_key(style, "dashed", "1");
            }
        } else if (kind == "er:relationship") {
            const bool doubled = style_key(style, "double") == "1";
            if (fact_holds(e.facts, "identifying") != doubled) {
                style = doubled ? without_style_key(style, "double")
                                : with_style_key(style, "double", "1");
            }
        }
        return style;
    }

    /// `text` for an `html=1` cell: draw.io reads its markup, so the text's own is escaped.
    std::string html_text(std::string_view text)
    {
        std::string out;
        for (std::size_t start = 0;;) {
            const std::size_t end = text.find('\n', start);
            out += escape_xml(text.substr(start, end - start)); // substr clamps npos
            if (end == std::string_view::npos) {
                return out;
            }
            out += "<br>";
            start = end + 1;
        }
    }

    /// Plain text as the label of a cell in `style`: as it is, unless draw.io would read a part of
    /// it as markup (`List<T>` in an `html=1` cell).
    std::string plain_label(const std::string& text, std::string_view style)
    {
        return style_key(style, "html") == "1" && text.find_first_of("<&") != std::string::npos
            ? html_text(text)
            : text;
    }

    /// The cells of an imported er:attribute table row (draw.io's Entity Relation tables): its key
    /// column, as wide as the importer kept it (`drawio.keyWidth`), showing the marks its facts
    /// draw or draw.io's numbered text of them (`drawio.key`); its name, in the row's own
    /// fontStyle, else the key row's bold and its facts' look (an underlined key), as wide as kept
    /// (`drawio.nameWidth`); and a cell for each of its classifiers (its type), sharing what is
    /// left. `kind` is the row's kind art; `new_id` gives each cell an id of its own.
    template <class NewId>
    void table_row_cells(std::vector<std::string>& out, const Element& e, const Box& box,
        const std::string& row, const std::optional<KindArt>& kind, const NewId& new_id)
    {
        constexpr std::string_view kCell = "shape=partialRectangle;connectable=0;fillColor=none;"
                                           "top=0;left=0;bottom=0;right=0;overflow=hidden;"
                                           "whiteSpace=wrap;html=1;";
        auto cell = [&](const std::string& id, const std::string& value, const std::string& style,
                        double x, double width) {
            out.push_back("      <mxCell id=\"" + attr(new_id(id)) + "\" value=\"" + attr(value)
                + "\" style=\"" + attr(style) + "\" vertex=\"1\" parent=\"" + attr(row)
                + "\"><mxGeometry x=\"" + num(x) + "\" width=\"" + num(width) + "\" height=\""
                + num(box.height) + "\" as=\"geometry\"/></mxCell>");
        };
        // A kept width, within what is left of the row; `fallback` when there is none or it is not
        // a width (negative, or not a number). A width of 0 is kept only where `zero` says it may
        // be (a key column drawn hidden).
        auto width_of = [&](const char* property, double fallback, double left, bool zero) {
            const std::string* text = e.properties.find(property);
            const double w = text ? js_to_number(*text) : fallback;
            const bool ok = std::isfinite(w) && (zero ? w >= 0 : w > 0);
            return std::clamp(ok ? w : fallback, 0.0, std::max(0.0, left));
        };
        // The key column: the marks the kind draws for the row's facts (`PK,FK`), as the SVG's
        // marks column, or draw.io's text the import kept while it says those same facts
        // (`FK1,FK2`): once the facts change, the kept text is stale and the facts win.
        double key_width = 0;
        const std::string* key = e.properties.find("drawio.key");
        if (key || e.properties.find("drawio.keyWidth")) {
            key_width = width_of("drawio.keyWidth", 40, box.width, true);
            cell(row + "-key",
                key_column(key, e.facts, kind ? marks_text(e.facts, kind->marks) : std::string()),
                std::string(kCell) + "fontStyle=1;", 0, key_width);
        }
        const double left = box.width - key_width;
        // The kept name width when it leaves the type cells a quarter of what is left or more; half
        // of it when the name took the whole row (imported without type cells), else three
        // quarters.
        double name_width = std::max(0.0, left);
        if (!e.classifiers.empty() && left > 0) {
            name_width = width_of("drawio.nameWidth", left / 2, left, false);
            if (name_width >= left) {
                name_width = left / 2;
            } else if (left - name_width < left / 4) {
                name_width = left * 3 / 4;
            }
        }
        std::string name_style = std::string(kCell) + "align=left;spacingLeft=6;";
        // The name's own fontStyle, else the one its facts add to the kind's look (a key's
        // underline), bold as draw.io's ER palette draws a key row (fontStyle 5), as its key cell
        // is.
        if (const std::string* font = e.style ? e.style->find("fontStyle") : nullptr) {
            name_style += "fontStyle=" + std::to_string(drawio::font_bits(*font)) + ";";
        } else if (kind) {
            int bits = 0;
            for (const auto& [fact, look] : kind->fact_styles) {
                if (const std::string* f
                    = fact_holds(e.facts, fact) ? look.find("fontStyle") : nullptr) {
                    bits |= drawio::font_bits(*f);
                }
            }
            if (bits) {
                name_style += "fontStyle=" + std::to_string(bits | 1) + ";";
            }
        }
        cell(row + "-name", plain_label(e.name, name_style), name_style, key_width, name_width);
        const double each = e.classifiers.empty()
            ? 0
            : std::max(0.0, left - name_width) / static_cast<double>(e.classifiers.size());
        for (std::size_t i = 0; i < e.classifiers.size(); ++i) {
            cell(row + "-type" + (i ? std::to_string(i + 1) : std::string()),
                plain_label(e.classifiers[i], kCell),
                std::string(kCell) + "align=left;spacingLeft=6;",
                key_width + name_width + each * static_cast<double>(i), each);
        }
    }

    /// An item's properties as its `<object>`'s attributes: custom data, tooltip and link. Empty
    /// when there are none, so the cell stays a plain `mxCell`. `label` and `id` are the object's
    /// own (see cell_line), and a second key that maps to a name already written (`a b` after
    /// `a_b`) is left out, so no attribute is written twice.
    std::string data_attributes(const Properties& properties)
    {
        std::string out;
        if (properties.empty()) {
            return out;
        }
        std::set<std::string, std::less<>> written { "label", "id" };
        for (const auto& [k, v] : properties) {
            if (is_drawio_property(k)) {
                continue;
            }
            const auto [name, added] = written.insert(data_key(k));
            if (!added) {
                continue;
            }
            out += " " + *name + "=\"" + attr(v) + "\"";
        }
        return out;
    }

    const Properties kNoProperties;

    /// A cell line: a plain `mxCell`, or one in an `<object>` carrying the item's `properties`
    /// (custom data, tooltip, link) when there are any. `rest` is everything after the cell's id
    /// and value: its attributes, `>`, its geometry and `</mxCell>`. The object writes only `label`
    /// and `id`, the two names data_attributes leaves out.
    std::string cell_line(const std::string& id, const std::string& value,
        const Properties& properties, const std::string& rest)
    {
        const std::string extra = data_attributes(properties);
        if (extra.empty()) {
            return "      <mxCell id=\"" + attr(id) + "\" value=\"" + attr(value) + "\" " + rest;
        }
        return "      <object label=\"" + attr(value) + "\" id=\"" + attr(id) + "\"" + extra
            + "><mxCell " + rest + "</object>";
    }

    // draw.io's UML palette class box: a stacked swimlane, its rows and the line between them.
    constexpr const char* kClassBoxStyle
        = "swimlane;align=center;verticalAlign=top;childLayout=stackLayout;horizontal=1;startSize="
          "26;"
          "horizontalStack=0;resizeParent=1;resizeParentMax=0;resizeLast=0;collapsible=1;"
          "marginBottom=0;whiteSpace=wrap;"
          "html=1;";
    constexpr const char* kClassRowStyle
        = "text;strokeColor=none;fillColor=none;align=left;verticalAlign=top;spacingLeft=4;"
          "spacingRight=4;overflow=hidden;"
          "rotatable=0;points=[[0,0.5],[1,0.5]];portConstraint=eastwest;whiteSpace=wrap;html=1;";
    constexpr const char* kClassDividerStyle
        = "line;strokeWidth=1;fillColor=none;align=left;verticalAlign=middle;spacingTop=-1;"
          "spacingLeft=3;spacingRight=3;"
          "rotatable=0;labelPosition=right;points=[];portConstraint=eastwest;strokeColor=inherit;";
    constexpr double kClassRowHeight = 26;
    constexpr double kClassDividerHeight = 8;
    /// The heading over one of a component's lists of interfaces.
    constexpr const char* kClassHeadingStyle
        = "text;strokeColor=none;fillColor=none;align=center;verticalAlign=top;spacingLeft=4;"
          "spacingRight=4;overflow=hidden;fontStyle=2;"
          "rotatable=0;points=[[0,0.5],[1,0.5]];portConstraint=eastwest;whiteSpace=wrap;html=1;";
    constexpr double kClassLeastRowHeight = 16; // one line of text
    // A component's header: its lines and the room round them.
    constexpr double kHeaderLineHeight = 14, kHeaderInset = 8;

    /// The height of a class box's header: its style's startSize, or the palette's 26.
    double class_header(std::string_view style)
    {
        const auto text = style_key(style, "startSize");
        double v = 0;
        if (!text || text->empty()) {
            return kClassRowHeight;
        }
        const auto [end, ec] = from_chars_double(text->data(), text->data() + text->size(), v);
        return ec == std::errc() && end == text->data() + text->size() && std::isfinite(v) && v >= 0
            ? v
            : kClassRowHeight;
    }

    /// Whether a draw.io style draws a stacked list, as a class box is.
    bool is_stack_box(std::string_view style)
    {
        bool swimlane = false;
        for_each_style_entry(
            style, [&](std::string_view part) { swimlane = swimlane || part == "swimlane"; });
        return swimlane && style_key(style, "childLayout") == "stackLayout"
            && style_key(style, "horizontal") != "0";
    }

    /// The keyword the uml library's kind (`uml:interface`, resolved through the document's
    /// `import`) shows above a class box's name, as draw.io's palette writes it.
    std::optional<std::string_view> box_keyword(std::string_view library_kind)
    {
        const std::string_view bare = library_local(library_kind, "uml");
        if (bare.empty()) {
            return std::nullopt;
        }
        if (bare == "datatype") {
            return "dataType"; // the library's stereotype
        }
        for (std::string_view k : { "enumeration", "signal" }) {
            if (bare == k) {
                return k;
            }
        }
        return std::nullopt;
    }

    /// The header of a component's class box, with room for a line per «keyword» above its name.
    double interfaces_header(const Element& e)
    {
        const auto shown = std::ranges::count_if(e.classifiers,
            [](const std::string& c) { return c != "abstract" && c != "component"; });
        const auto breaks = std::ranges::count(e.name, '\n');
        return kHeaderInset + kHeaderLineHeight * static_cast<double>(shown + 2 + breaks);
    }

    /// A class box's header as draw.io's palette writes it: each «keyword» on a line of its own
    /// above the name, as HTML when the style says `html=1`. Abstract is the header's italics, not
    /// a keyword. `keyword` is the kind's own, written first.
    std::string class_box_header(
        const Element& e, bool html_label, std::optional<std::string_view> keyword)
    {
        std::string out;
        auto line = [&](std::string_view text) {
            if (!out.empty()) {
                out += html_label ? "<br>" : "\n";
            }
            out += html_label ? escape_xml(text) : std::string(text);
        };
        const bool listed = keyword
            && std::find(e.classifiers.begin(), e.classifiers.end(), *keyword)
                != e.classifiers.end();
        if (keyword && !listed) {
            line("\u00AB" + std::string(*keyword) + "\u00BB");
        }
        for (const auto& c : e.classifiers) {
            if (c != "abstract") {
                line("\u00AB" + c + "\u00BB");
            }
        }
        line(e.name);
        return out;
    }

} // namespace

namespace {

    /// The model with each item's style as a view draws it (ImportedLooks) in a document drawn with
    /// the drawio theme: what the export reads of an item's own style is then the same after a text
    /// round trip, which moves the shared keys into tag blocks, as on the model the import made.
    /// Nothing in another document or when no item's style changes, and the model is copied only
    /// when one does.
    std::optional<Model> with_imported_looks(const Model& model, const KindBaseResolver& bases)
    {
        if (!is_drawio_theme(model.theme, model.themes)) {
            return std::nullopt;
        }
        std::optional<ImportedLooks> looks;
        std::optional<Model> out;
        auto fold = [&](const auto& item, auto items) {
            if (!looks) {
                looks.emplace(model.styles, model.kinds, bases);
            }
            std::optional<Style> drawn = looks->look(item, item.style);
            if (drawn == item.style) {
                return;
            }
            if (!out) {
                out = model;
            }
            auto changed = item;
            changed.style = std::move(drawn);
            const std::string id
                = changed.id; // read before the move: argument order is unspecified
            ((*out).*items).set(id, std::move(changed));
        };
        for (const auto& e : model.elements) {
            fold(e, &Model::elements);
        }
        for (const auto& r : model.relationships) {
            fold(r, &Model::relationships);
        }
        return out;
    }

} // namespace

namespace {

    // ── Views of scenarios ──
    // draw.io's UML sequence diagram: each participant a lifeline (shape=umlLifeline) as tall as
    // the view's, its activation bars and destructions inside it, and the messages between them
    // routed by draw.io's sequenceEdgeStyle through one waypoint at their y. The import reads such
    // a page back as a scenario (read_as_scenario in drawio.cpp).

    constexpr std::string_view kSequenceEdgeStyle
        = "newEdgeStyle={\"edgeStyle\":\"sequenceEdgeStyle\",\"libavoidRouting\":0,\"curved\":0,"
          "\"rounded\":0};";

    // ── A view's notes, texts and boxes ──

    /// The draw.io style of a note, text or box: in the default theme's colours (a note's folded
    /// corner, a box's dashed, rounded frame with its bold label at the top left), with the keys of
    /// its own look that draw.io has laid over. A value draw.io could not read as one (empty,
    /// `default`, or holding `;` or `=`) is left out.
    std::string decoration_style(const Decoration& d)
    {
        const Theme& theme = default_theme();
        std::vector<std::pair<std::string_view, std::string>> keys;
        auto set = [&](std::string_view key, std::string value) {
            auto it
                = std::ranges::find(keys, key, &std::pair<std::string_view, std::string>::first);
            if (it != keys.end()) {
                it->second = std::move(value);
            } else {
                keys.emplace_back(key, std::move(value));
            }
        };
        std::string head;
        switch (d.kind) {
        case DecorationKind::Note:
            head = "shape=note;size=14;whiteSpace=wrap;html=1;";
            set("align", "left");
            set("verticalAlign", "top");
            set("spacingLeft", "6");
            set("spacingTop", "2");
            set("fillColor", theme.note.fill);
            set("strokeColor", theme.note.stroke);
            set("fontColor", theme.note.text);
            set("fontSize", num(theme.small_font_size));
            break;
        case DecorationKind::Text:
            // Free text breaks only at its newlines unless it has a width.
            head = d.width ? "text;whiteSpace=wrap;html=1;" : "text;html=1;";
            set("align", "center");
            set("verticalAlign", "middle");
            set("strokeColor", "none");
            set("fillColor", "none");
            set("fontColor", theme.edge_text);
            set("fontSize", num(theme.font_size));
            break;
        case DecorationKind::Box:
        case DecorationKind::Legend:
        case DecorationKind::Arrow: // not written (write_decorations)
            head = "whiteSpace=wrap;html=1;";
            set("rounded", "1");
            set("absoluteArcSize", "1");
            set("arcSize", "16");
            set("dashed", "1");
            set("fillColor", "none");
            set("strokeColor", theme.boundary);
            set("strokeWidth", "1.25");
            set("fontColor", theme.boundary_text);
            set("fontSize", num(theme.small_font_size));
            set("fontStyle", "1");
            set("align", "left");
            set("verticalAlign", "top");
            set("spacingLeft", "10");
            break;
        }
        if (d.style) {
            auto value = [&](std::string_view key) { return d.style->find(key); };
            // A look's key and the draw.io key it is written as.
            static constexpr std::pair<std::string_view, std::string_view> kKeys[] = {
                { "fill", "fillColor" },
                { "stroke", "strokeColor" },
                { "strokeWidth", "strokeWidth" },
                { "fontColor", "fontColor" },
                { "fontSize", "fontSize" },
                { "dashed", "dashed" },
                { "dashPattern", "dashPattern" },
                { "rounded", "rounded" },
                { "opacity", "opacity" },
                { "align", "align" },
                { "verticalAlign", "verticalAlign" },
            };
            for (const auto& [look, drawio] : kKeys) {
                const std::string* v = value(look);
                if (v && !v->empty() && *v != "default"
                    && v->find_first_of(";=") == std::string::npos) {
                    set(drawio, *v);
                }
            }
            // Bold and italic are bits of draw.io's fontStyle, as are the bits a look keeps in its
            // own `fontStyle`. A box's label is always bold, as the canvas draws it.
            const std::string* own = value("fontStyle");
            int bits = 0;
            if (own) {
                std::from_chars(own->data(), own->data() + own->size(), bits);
            }
            const std::string* bold = value("bold");
            const std::string* italic = value("italic");
            if (bold) {
                bits = *bold == "1" ? bits | 1 : bits & ~1;
            }
            if (italic) {
                bits = *italic == "1" ? bits | 2 : bits & ~2;
            }
            if (d.kind == DecorationKind::Box) {
                bits |= 1;
            }
            if (own || bold || italic) {
                set("fontStyle", std::to_string(bits));
            }
        }
        std::string out = std::move(head);
        for (const auto& [key, value] : keys) {
            out.append(key).append("=").append(value).append(";");
        }
        return out;
    }

    /// A decoration's draw.io cell id, by its index in its view; its attached note's line is the
    /// same with `-line`. export_drawio reserves both before any element takes its own.
    std::string decoration_cell(std::size_t index)
    {
        return "dd-decoration-" + std::to_string(index);
    }

    /// A view's boxes (`behind`), or its notes and texts, as draw.io cells on the page's top level,
    /// in the view's order. A note attached to an element gets its dashed line, in the theme's
    /// boundary colour as the canvas draws it, to that element's cell (`cells`, by element id), or,
    /// when the element has none, to where the layout drew the line's end.
    void write_decorations(std::vector<std::string>& out, const View& view, const DrawioPage& page,
        bool behind, const std::map<std::string, std::string, std::less<>>& cells)
    {
        // One cell per decoration, so its id stays unique even if the page lists it twice.
        std::set<std::size_t> written;
        for (const auto& g : page.decorations) {
            if (g.index >= view.decorations.size()) {
                continue;
            }
            const Decoration& d = view.decorations[g.index];
            // A legend and an arrow have no cell of their own yet.
            if (d.kind == DecorationKind::Legend || d.kind == DecorationKind::Arrow
                || (d.kind == DecorationKind::Box) != behind || !written.insert(g.index).second) {
                continue;
            }
            const std::string cell = decoration_cell(g.index);
            out.push_back("      <mxCell id=\"" + attr(cell) + "\" value=\""
                + attr(html_text(d.text.value_or(""))) + "\" style=\"" + attr(decoration_style(d))
                + "\" vertex=\"1\" parent=\"1\"><mxGeometry x=\"" + num(g.box.x) + "\" y=\""
                + num(g.box.y) + "\" width=\"" + num(g.box.width) + "\" height=\""
                + num(g.box.height) + "\" as=\"geometry\"/></mxCell>");
            if (d.kind != DecorationKind::Note || g.connector.size() < 2) {
                continue;
            }
            const auto target = d.reference ? cells.find(*d.reference) : cells.end();
            std::string line = "      <mxCell id=\"" + attr(cell + "-line")
                + "\" value=\"\" style=\"endArrow=none;dashed=1;html=1;strokeColor="
                + attr(default_theme().boundary) + ";\" edge=\"1\" parent=\"1\" source=\""
                + attr(cell) + "\"";
            if (target != cells.end()) {
                line += " target=\"" + attr(target->second) + "\"";
            }
            line += "><mxGeometry relative=\"1\" as=\"geometry\">";
            if (target == cells.end()) {
                const Point& end = g.connector.back();
                line += "<mxPoint x=\"" + num(end.x) + "\" y=\"" + num(end.y)
                    + "\" as=\"targetPoint\"/>";
            }
            out.push_back(line + "</mxGeometry></mxCell>");
        }
    }

    /// Writes a sequence diagram's own cells: the lifelines, activations, frames and messages.
    /// `seq` says where each goes.
    void write_sequence(std::vector<std::string>& out, const Model& model, const DrawioPage& page,
        const SequenceGeometry& seq, const KindResolver& kinds, const RuleIndex& rules)
    {
        std::set<std::string, std::less<>> taken { "0", "1" };
        auto fresh = [&](const std::string& preferred, const std::string& fallback) {
            std::string c = !preferred.empty() && !taken.contains(preferred) ? preferred : fallback;
            for (int n = 2; taken.contains(c); ++n) {
                c = fallback + "-" + std::to_string(n);
            }
            taken.insert(c);
            return c;
        };
        // A vertex; in an `<object>` carrying `properties` when there are any (cell_line).
        auto vertex = [&](const std::string& id, const std::string& value, const std::string& style,
                          const std::string& parent, const Box& b,
                          const Properties& properties = kNoProperties) {
            out.push_back(cell_line(id, value, properties,
                "style=\"" + attr(style) + "\" vertex=\"1\" parent=\"" + attr(parent)
                    + "\"><mxGeometry x=\"" + num(b.x) + "\" y=\"" + num(b.y) + "\" width=\""
                    + num(b.width) + "\" height=\"" + num(b.height)
                    + "\" as=\"geometry\"/></mxCell>"));
        };
        auto contains = [](const Box& b, Point p) {
            constexpr double kSlack = 1;
            return p.x >= b.x - kSlack && p.x <= b.x + b.width + kSlack && p.y >= b.y - kSlack
                && p.y <= b.y + b.height + kSlack;
        };

        // The lifelines take their cell ids first (an imported one its draw.io id), so no frame or
        // note written before them takes one.
        std::map<std::string, std::string, std::less<>> lifeline_cells;
        for (const auto& id : seq.lifelines.keys()) {
            if (!page.nodes.contains(id)) {
                continue;
            }
            const Element* e = model.elements.find(id);
            const std::string* own_id = e ? e->properties.find(kDrawioIdProperty) : nullptr;
            lifeline_cells.emplace(id, fresh(own_id ? *own_id : std::string(), id));
        }

        // Frames and refs first, behind the lifelines, as draw.io stacks them.
        constexpr double kTag = 60; // draw.io's umlFrame tab width
        const std::string frame_style = "shape=umlFrame;whiteSpace=wrap;html=1;pointerEvents=0;";
        for (const auto& f : seq.frames) {
            vertex(
                fresh("", "frame"), html_text(frame_kind_name(f.frame)), frame_style, "1", f.box);
            auto guard = [&](const std::string& text, double x, double y) {
                vertex(fresh("", "guard"), "[" + text + "]",
                    "text;align=left;verticalAlign=middle;", "1",
                    Box { x, y, std::max(40.0, f.box.width - (x - f.box.x) - 4), 20 });
            };
            if (f.label && !f.label->empty()) {
                guard(*f.label, f.box.x + kTag + 4, f.box.y);
            }
            for (const auto& sep : f.separators) {
                // A dashed line across the frame, loose at both ends.
                out.push_back("      <mxCell id=\"" + attr(fresh("", "section"))
                    + "\" value=\"\" style=\"endArrow=none;dashed=1;html=1;\" edge=\"1\" "
                      "parent=\"1\"><mxGeometry "
                      "relative=\"1\" as=\"geometry\"><mxPoint x=\""
                    + num(f.box.x) + "\" y=\"" + num(sep.y) + "\" as=\"sourcePoint\"/><mxPoint x=\""
                    + num(f.box.x + f.box.width) + "\" y=\"" + num(sep.y)
                    + "\" as=\"targetPoint\"/></mxGeometry></mxCell>");
                if (sep.label && !sep.label->empty()) {
                    guard(*sep.label, f.box.x + 8, sep.y + 2);
                }
            }
        }
        for (const auto& [box, label] : seq.refs) {
            vertex(fresh("", "ref"), "ref", frame_style, "1", box);
            vertex(fresh("", "ref-text"), label, "text;align=center;verticalAlign=middle;", "1",
                Box { box.x, box.y + 20, box.width, std::max(box.height - 20, 20.0) });
        }

        // The lifelines, each as tall as its line, with its bars and destruction in it.
        struct Line {
            std::string cell;
            Box head;
        };
        std::map<std::string, Line, std::less<>> lines;
        for (const auto& id : seq.lifelines.keys()) {
            const Box* head = page.nodes.find(id);
            if (!head) {
                continue;
            }
            const Lifeline& l = *seq.lifelines.find(id);
            const Element* e = model.elements.find(id);
            const std::string* kept = e ? e->properties.find("drawio.style") : nullptr;
            const std::string root = e
                ? library_named(model.libraries, kind_root(model.kinds, e->kind))
                : std::string();
            // Its look as the view draws its head (a style block's shape included).
            std::string drawn_shape;
            const std::string drawn = e
                ? element_style(*e, Holds::Nothing, model, kinds, rules, nullptr, &drawn_shape)
                : std::string();
            const bool actor = e
                && (root == "person" || root == "uml:actor" || e->shape == "actor"
                    || drawn_shape == "actor");
            constexpr double kHead = 40; // draw.io's lifeline head
            std::string style;
            if (kept && style_key(*kept, "shape") == "umlLifeline") {
                style = *kept;
            } else {
                style = "shape=umlLifeline;perimeter=lifelinePerimeter;whiteSpace=wrap;html=1;"
                        "container=1;dropTarget=0;"
                        "collapsible=0;recursiveResize=0;outlineConnect=0;portConstraint=eastwest;"
                    + std::string(kSequenceEdgeStyle) + (actor ? "participant=umlActor;" : "");
                // Its colours, line and font.
                if (e) {
                    for (std::string_view k : { "fillColor", "strokeColor", "strokeWidth", "dashed",
                             "fontColor", "fontSize", "fontStyle", "fontFamily" }) {
                        if (auto v = style_key(drawn, k)) {
                            style = with_style_key(style, k, *v);
                        }
                    }
                }
            }
            // The head as deep as the view draws it.
            if (!actor && head->height != kHead) {
                style = with_style_key(style, "size", num(head->height));
            }
            const std::string name = e ? e->name : id;
            const bool html = style_key(style, "html") == "1";
            const std::string label = html ? html_text(name) : name;
            auto reserved = lifeline_cells.find(id);
            if (reserved == lifeline_cells.end()) {
                continue;
            }
            const std::string& cell = reserved->second;
            const Box box { head->x, head->y, head->width,
                std::max(l.bottom - head->y, head->height) };
            // Its custom data, tooltip and link, as on any other element's cell.
            vertex(cell, label, style, "1", box, e ? e->properties : kNoProperties);
            lines.emplace(id, Line { cell, *head });
        }
        struct Bar {
            std::string element, cell;
            Box box;
        };
        std::vector<Bar> bars;
        const std::string bar_style
            = "html=1;points=[[0,0,0,0,5],[0,1,0,0,-5],[1,0,0,0,5],[1,1,0,0,-5]];"
              "perimeter=orthogonalPerimeter;outlineConnect=0;targetShapes=umlLifeline;"
              "portConstraint=eastwest;"
            + std::string(kSequenceEdgeStyle);
        for (const auto& [element, box] : seq.activations) {
            auto line = lines.find(element);
            if (line == lines.end()) {
                continue;
            }
            const Box& head = line->second.head;
            std::string cell = fresh("", element + "-bar");
            vertex(cell, "", bar_style, line->second.cell,
                Box { box.x - head.x, box.y - head.y, box.width, box.height });
            bars.push_back({ element, std::move(cell), box });
        }
        for (const Point& p : seq.destroys) {
            // On the lifeline whose line it crosses.
            const Line* nearest = nullptr;
            double best = 0;
            for (const auto& [id, line] : lines) {
                const double d = std::abs(seq.lifelines.find(id)->x - p.x);
                if (!nearest || d < best) {
                    nearest = &line;
                    best = d;
                }
            }
            if (!nearest) {
                continue;
            }
            constexpr double kCross = 30;
            vertex(fresh("", "destroy"), "",
                "shape=umlDestroy;whiteSpace=wrap;html=1;strokeWidth=3;targetShapes=umlLifeline;",
                nearest->cell,
                Box { p.x - kCross / 2 - nearest->head.x, p.y - kCross / 2 - nearest->head.y,
                    kCross, kCross });
        }

        // The messages: from and to the bar they start or end on, else the lifeline.
        auto terminal = [&](const std::string& element, Point at) -> std::string {
            // The sequence layout starts a bar just below the message that starts it: that message
            // ends on the bar's top, as draw.io draws a call.
            constexpr double kBarStart = 12;
            const Bar* inner = nullptr;
            for (const auto& b : bars) {
                if (b.element == element
                    && (contains(b.box, at)
                        || contains(
                            Box { b.box.x, b.box.y - kBarStart, b.box.width, kBarStart }, at))) {
                    inner = &b; // a later bar is drawn over
                }
            }
            if (inner) {
                return inner->cell;
            }
            auto line = lines.find(element);
            return line == lines.end() ? std::string() : line->second.cell;
        };
        for (const auto& m : seq.messages) {
            if (m.points.size() < 2) {
                continue;
            }
            const Point start = m.points.front(), end = m.points.back();
            const std::string source
                = m.from_end == MessageEnd::Lifeline ? terminal(m.from, start) : std::string();
            const std::string target
                = m.to_end == MessageEnd::Lifeline ? terminal(m.to, end) : std::string();
            // As draw.io's palette writes them: a self-call's label is right of its loop.
            const bool loop = m.points.size() > 2;
            std::string style = std::string("html=1;")
                + (loop ? "align=left;spacingLeft=2;" : "verticalAlign=bottom;")
                + "edgeStyle=sequenceEdgeStyle;libavoidRouting=0;curved=0;rounded=0;";
            if (m.style == MessageStyle::Reply || m.create) {
                style += "dashed=1;endArrow=open;endSize=8;";
            } else if (m.style == MessageStyle::Async) {
                style += "endArrow=open;";
            } else {
                style += "endArrow=block;";
            }
            if (m.from_end == MessageEnd::Found) {
                style += "startArrow=oval;startFill=1;";
            }
            if (m.to_end == MessageEnd::Lost) {
                style = with_style_key(style, "endArrow", "oval") + "endFill=1;";
            }
            std::string geometry = "<mxGeometry relative=\"1\" as=\"geometry\">";
            if (source.empty()) {
                geometry += "<mxPoint x=\"" + num(start.x) + "\" y=\"" + num(start.y)
                    + "\" as=\"sourcePoint\"/>";
            }
            if (target.empty()) {
                geometry += "<mxPoint x=\"" + num(end.x) + "\" y=\"" + num(end.y)
                    + "\" as=\"targetPoint\"/>";
            }
            // draw.io keeps a straight message's y in its one waypoint, and a self-call's loop in
            // two.
            std::vector<Point> via;
            if (m.points.size() == 2) {
                via.push_back({ (start.x + end.x) / 2, (start.y + end.y) / 2 });
            } else {
                via.assign(m.points.begin() + 1, m.points.end() - 1);
            }
            geometry += "<Array as=\"points\">";
            for (const Point& p : via) {
                geometry += "<mxPoint x=\"" + num(p.x) + "\" y=\"" + num(p.y) + "\"/>";
            }
            geometry += "</Array></mxGeometry>";
            out.push_back("      <mxCell id=\"" + attr(fresh("", "message")) + "\" value=\""
                + attr(html_text(m.text.value_or(""))) + "\" style=\"" + attr(style)
                + "\" edge=\"1\" parent=\"1\""
                + (source.empty() ? "" : " source=\"" + attr(source) + "\"")
                + (target.empty() ? "" : " target=\"" + attr(target) + "\"") + ">" + geometry
                + "</mxCell>");
        }
        for (const auto& [box, text] : seq.notes) {
            vertex(fresh("", "note"), text,
                "shape=note;size=14;align=left;verticalAlign=top;spacingLeft=6;spacingTop=2;", "1",
                box);
        }
    }

} // namespace

std::string own_drawing_note(const View& view)
{
    return "view \"" + view.id + "\" is exported as its library draws it without `notation "
        + view.notation.value_or("")
        + "`: the file's shapes are the model's elements, lines and facts, which that notation "
          "draws otherwise";
}

std::string export_drawio(const Model& as_written, const std::vector<DrawioPage>& pages,
    const LibraryArt& library_art, std::vector<std::string>* notes)
{
    // One index for the whole export: each kind's lineage is worked out once.
    const KindBaseResolver bases = kind_bases(library_art.kinds);
    const std::optional<Model> folded = with_imported_looks(as_written, bases);
    const Model& model = folded ? *folded : as_written;
    const RuleIndex rules(model.styles, model.kinds, bases);
    const NamedLooks named_looks(model.styles);
    // Whether the document uses the aws library: only then is an element's shape looked up for one
    // of AWS's (drawio_aws::vertex_cell).
    const bool uses_aws = model.libraries
        && std::ranges::any_of(
            *model.libraries, [](const LibraryUse& use) { return use.name == kAwsLibrary; });
    std::vector<std::string> out { "<mxfile host=\"DiaDraw\" type=\"device\">" };
    for (std::size_t index = 0; index < pages.size(); ++index) {
        const DrawioPage& page = pages[index];
        const View* view = model.views.find(page.view);
        if (page.own_drawing && view && view->notation && notes) {
            notes->push_back(own_drawing_note(*view));
        }
        // A page draws its view's notation, as its layout did.
        const LibraryArt art
            = notation_art(library_art, view && !page.own_drawing ? view->notation : std::nullopt);
        out.push_back("  <diagram id=\"page-" + std::to_string(index + 1) + "\" name=\""
            + attr(view ? view->id : page.view) + "\">");
        out.emplace_back("    <mxGraphModel><root>");
        out.emplace_back("      <mxCell id=\"0\"/>");
        out.emplace_back("      <mxCell id=\"1\" parent=\"0\"/>");
        // A view of a scenario is written as draw.io's sequence diagram, which the import reads
        // back as the scenario; its notes, texts and boxes are left out, since cells beside the
        // lifelines would make it read the page as shapes instead.
        if (page.sequence) {
            write_sequence(out, model, page, *page.sequence, art.kinds, rules);
            out.emplace_back("    </root></mxGraphModel>");
            out.emplace_back("  </diagram>");
            continue;
        }

        auto visible = [&](const std::string& id) {
            return page.nodes.contains(id) && model.elements.contains(id);
        };
        std::set<std::string, std::less<>> anchors;
        for (const auto& e : model.elements) {
            if (const std::string* a = e.properties.find("drawio.anchor"); a && *a == "1") {
                anchors.insert(e.id);
            }
        }
        std::set<std::string, std::less<>> derived; // drawn by their parent's draw.io shape
        for (const auto& e : model.elements) {
            if (const std::string* d = e.properties.find(kDrawioDerivedProperty); d && *d == "1") {
                derived.insert(e.id);
            }
        }
        // One that a line was drawn to is a shape of its own again, so the line has an end.
        for (const auto& r : model.relationships) {
            derived.erase(r.source.element);
            derived.erase(r.target.element);
        }
        std::map<std::string, std::string, std::less<>> cell_ids;
        std::set<std::string, std::less<>> taken { "0", "1" };
        // A free cell id, `preferred` if it is: reserved, and recorded as the cell of the model's
        // `id`.
        auto reserve_id = [&](const std::string& id, const std::string* preferred) {
            std::string c
                = preferred && !preferred->empty() && !taken.count(*preferred) ? *preferred : id;
            for (int n = 2; taken.count(c); ++n) {
                c = id + "-" + std::to_string(n);
            }
            taken.insert(c);
            return c;
        };
        auto cell_id = [&](const std::string& id, const std::string* preferred) {
            std::string c = reserve_id(id, preferred);
            cell_ids[id] = c;
            return c;
        };
        // The decorations' cell ids are reserved before any element or line takes its own (an
        // imported one keeps its draw.io id, which may be one an earlier export gave a decoration).
        // The view's boxes go first, so draw.io draws them behind the elements they frame.
        if (view) {
            for (const auto& g : page.decorations) {
                if (g.index >= view->decorations.size()
                    || view->decorations[g.index].kind == DecorationKind::Legend
                    || view->decorations[g.index].kind == DecorationKind::Arrow) {
                    continue;
                }
                taken.insert(decoration_cell(g.index));
                if (view->decorations[g.index].kind == DecorationKind::Note
                    && g.connector.size() >= 2) {
                    taken.insert(decoration_cell(g.index) + "-line");
                }
            }
            write_decorations(out, *view, page, true, cell_ids);
        }
        // Containers on this page: those with a child on it. One whose children the view leaves out
        // (a closed predefined process) is drawn as itself.
        // `holders` are those with a child of their own, not only adornments (an icon on a corner).
        std::set<std::string, std::less<>> parents, holders;
        for (const auto& e : model.elements) {
            // A port sits on its owner's edge and does not make it a container.
            if (e.parent && visible(e.id) && !is_port_kind(model.kinds, e.kind, bases)) {
                parents.insert(*e.parent);
                if (!anchor_of(e, named_looks)) {
                    holders.insert(*e.parent);
                }
            }
        }
        // Each loop round its body: the cells of its begin and end limits, which its lines go into
        // and out of.
        std::map<std::string, std::pair<std::string, std::string>, std::less<>> loop_limits_of;
        // The elements whose cell is not their box: a loop's limits, a socket, a square icon.
        std::set<std::string, std::less<>> reshaped;

        // Parents before children, so draw.io sees containers first.
        // A lane's step goes in the lane's cell, as draw.io draws a lane, and the importer reads it
        // back as `in` the lane: the lane it is in beside it, drawn as a swimlane.
        // Each element's style, as element_style draws it, worked out once: a lane's question
        // (whether an element is drawn as a swimlane) and the cell's own style share it.
        struct Styled {
            std::string style; // moved out when the element's cell is written
            bool named = true;
            std::string shape;
            std::string html; // the name, when parts of it have a font style of their own
        };
        std::unordered_map<std::string_view, Styled> styled;
        auto styled_of = [&](const Element& g) -> Styled& {
            auto [it, fresh] = styled.try_emplace(g.id);
            if (fresh) {
                // A lane the layout placed has its name where the layout put it.
                auto lane = page.lanes.find(g.id);
                it->second.style = element_style(g,
                    holders.contains(g.id)       ? Holds::Shapes
                        : parents.contains(g.id) ? Holds::Adornments
                                                 : Holds::Nothing,
                    model, art.kinds, rules, &it->second.named, &it->second.shape,
                    lane == page.lanes.end() ? std::nullopt : std::optional<bool>(lane->second),
                    &it->second.html);
            }
            return it->second;
        };
        auto is_swimlane = [&](const Element& g) { return styled_of(g).shape == "swimlane"; };
        // A step goes in the cell of the first lane it is in beside it, where the import reads it
        // back as `in` that lane: a swimlane in a swimlane pool, on a page not read as UML, when
        // the page draws BPMN or a flowchart, or the lane has draw.io's lane look (the lane or its
        // pool titled at the side, or the pool stacking its lanes). Elsewhere a swimlane in a
        // swimlane is a container, so the step stays its pool's child. draw.io's lanes are one
        // level inside their pool, so a lane is never put in another lane (a lane in a lane, or a
        // ring of them, is written as its pool's child), nor in a swimlane that holds a swimlane
        // (the import reads that as a pool).
        std::vector<const Element*> elements;
        for (const auto& e : model.elements) {
            if (visible(e.id) && !anchors.count(e.id) && !derived.count(e.id)) {
                elements.push_back(&e);
            }
        }
        // The style a cell is written with; asked only before any cell is written.
        auto written = [&](const Element& e) -> const std::string& {
            const std::string* prop = e.properties.find("drawio.style");
            return prop ? *prop : styled_of(e).style;
        };
        // The import reads a page as UML by its shapes; a page with a kind of the uml library (or
        // one built on it) is drawn with them. This is a near guess: a `drawio.style` with a uml
        // shape on another kind is not counted.
        const bool uml_page = std::ranges::any_of(elements, [&](const Element* e) {
            return library_named(model.libraries, kind_root(model.kinds, e->kind))
                .starts_with("uml:");
        });
        // A UML interface drawn as a ball (one with no members, drawn as the uml library's
        // interface) is a ball, a socket, or a ball in a socket by the lines that provide and
        // require it, as a view draws it; its lines are plain. draw.io's socket shapes open to one
        // side: the side most of its lines say (settle_ball) is the one it turns to.
        std::unordered_map<std::string_view, BallLines> balls;
        // The interfaces an import read from a circle drawn by hand, whose style it kept, and
        // whether each is unpainted: there the lines' ends draw the ball and the socket.
        std::unordered_map<std::string_view, bool> circles;
        if (uml_page) {
            for (const Element* e : elements) {
                if (const std::string* kept = e->properties.find("drawio.style"); kept
                    && library_named(model.libraries, kind_root(model.kinds, e->kind))
                        == "uml:interface") {
                    bool ellipse = false;
                    for_each_style_entry(*kept, [&](std::string_view part) {
                        ellipse |= part == "ellipse" || part == "shape=ellipse";
                    });
                    if (ellipse) {
                        circles.emplace(e->id, style_key(*kept, "strokeColor") == "none");
                    }
                }
                if (e->compartments.empty() && !e->properties.find("drawio.style")
                    && styled_of(*e).shape == "interface"
                    && library_named(model.libraries, kind_root(model.kinds, e->kind))
                        == "uml:interface") {
                    balls.try_emplace(e->id);
                }
            }
            if (!balls.empty()) {
                std::map<std::string, std::string, std::less<>> line_kinds;
                for (const auto& r : model.relationships) {
                    if (!r.kind || r.target.relationship) {
                        continue;
                    }
                    const auto ball = balls.find(r.target.element);
                    const EdgeRoute* route = ball == balls.end() ? nullptr : page.edges.find(r.id);
                    if (!route || route->points.empty()) {
                        continue;
                    }
                    auto kind = line_kinds.find(*r.kind);
                    if (kind == line_kinds.end()) {
                        kind = line_kinds
                                   .emplace(*r.kind,
                                       library_named(model.libraries,
                                           relationship_kind_root(model.kinds, *r.kind)))
                                   .first;
                    }
                    const bool provides = kind->second == "uml:provides";
                    if (!provides && kind->second != "uml:requires") {
                        continue;
                    }
                    BallLines& lines = ball->second;
                    const Box& b = *page.nodes.find(ball->first);
                    const auto side = static_cast<std::size_t>(
                        side_from(Point { b.x + b.width / 2, b.y + b.height / 2 }, route->points));
                    ++lines.votes[provides ? (side + 2) % 4 : side];
                    (provides ? lines.provided : lines.required) = true;
                    const Box* from = page.nodes.find(r.source.element);
                    // The import's own test of a «keyword», which only a plain line has none of.
                    const bool keyword = !r.classifiers.empty()
                        || (r.label && drawio_uml::split_keyword(*r.label).first);
                    lines.lines.push_back({ r.id, provides, keyword,
                        from ? std::optional<Point>(
                                   Point { from->x + from->width / 2, from->y + from->height / 2 })
                             : std::nullopt });
                }
                for (auto& [id, lines] : balls) {
                    const Box& b = *page.nodes.find(id);
                    lines.settle(Point { b.x + b.width / 2, b.y + b.height / 2 });
                }
            }
        }
        // Whether the import reads the page as a flowchart, from the styles it is written with.
        // Worked out only when a lane is asked about.
        std::optional<bool> flowchart_page;
        auto draws_flowchart = [&] {
            if (!flowchart_page) {
                std::vector<std::vector<std::string>> names(elements.size());
                std::vector<drawio::Values> values(elements.size());
                std::vector<drawio_flowchart::Vertex> shapes;
                shapes.reserve(elements.size());
                for (std::size_t i = 0; i < elements.size(); ++i) {
                    drawio::parse_style(written(*elements[i]), names[i], values[i]);
                    shapes.push_back({ names[i], values[i] });
                }
                flowchart_page = drawio_flowchart::is_flowchart_page(shapes);
            }
            return *flowchart_page;
        };
        // Whether the import reads the page as BPMN (PageReading::bpmn): a bpmn kind other than a
        // start or end event, which other notations borrow, on a page with no entity relation kind
        // (a near guess, as for UML). There every swimlane in a swimlane is a lane.
        bool bpmn_kind = false, er_kind = false;
        if (!uml_page) {
            for (const Element* e : elements) {
                const std::string kind
                    = library_named(model.libraries, kind_root(model.kinds, e->kind));
                er_kind = er_kind || kind.starts_with("er:");
                bpmn_kind = bpmn_kind
                    || (kind.starts_with("bpmn:") && kind != "bpmn:start" && kind != "bpmn:end");
            }
        }
        const bool bpmn_page = bpmn_kind && !er_kind;
        // Swimlanes that hold a swimlane: the import reads them as pools, not lanes.
        std::unordered_set<std::string_view> holds_swimlane;
        auto lane_look = [&](const Element& lane, const Element& pool) {
            const std::string& l = written(lane);
            const std::string& p = written(pool);
            return style_key(l, "horizontal") == "0" || style_key(p, "horizontal") == "0"
                || style_key(p, "childLayout") == "stackLayout";
        };
        // Worked out for every element before any cell is written, and kept for the cells. Whether
        // a cell is a swimlane comes from the shape DiaDraw draws, its other keys from the style
        // written; they differ only for a cell whose `drawio.style` was kept under a changed
        // `shape` (then the rule is a near guess).
        std::unordered_map<std::string_view, const Element*> lanes;
        auto find_lane = [&](const Element& e) -> const Element* {
            for (const ElementId& g : e.member_of) {
                // A lane is a drawn group beside the step, in a drawn parent; both are swimlanes.
                const Element* lane = model.elements.find(g);
                if (!lane || !visible(g) || lane->parent != e.parent) {
                    continue;
                }
                if (!lane->parent || !visible(*lane->parent)) {
                    continue;
                }
                const Element* pool = model.elements.find(*lane->parent);
                if (!pool || !is_swimlane(*lane) || !is_swimlane(*pool)
                    || holds_swimlane.contains(lane->id)) {
                    continue;
                }
                if (bpmn_page) {
                    return is_swimlane(e) ? nullptr : lane; // a stacked one too
                }
                if (style_key(written(*lane), "childLayout") == "stackLayout") {
                    continue; // a list, not a lane
                }
                if (lane_look(*lane, *pool) || draws_flowchart()) {
                    return is_swimlane(e) ? nullptr : lane;
                }
            }
            return nullptr;
        };
        // Groups a step is beside, from ids alone: a page with none asks no element its style here.
        std::unordered_set<std::string_view> beside;
        if (!uml_page) {
            for (const Element* e : elements) {
                for (const ElementId& g : e->member_of) {
                    if (const Element* l = model.elements.find(g);
                        l && visible(g) && l->parent == e->parent) {
                        beside.insert(l->id);
                    }
                }
            }
        }
        if (!beside.empty()) {
            for (const Element* e :
                elements) { // only such a group's children are asked their style
                if (e->parent && beside.contains(*e->parent) && is_swimlane(*e)
                    && style_key(written(*e), "childLayout") != "stackLayout") {
                    holds_swimlane.insert(*e->parent);
                }
            }
            for (const Element* e : elements) {
                if (!e->member_of.empty()) {
                    if (const Element* lane = find_lane(*e)) {
                        lanes.emplace(e->id, lane);
                    }
                }
            }
        }
        auto lane_of = [&](const Element& e) -> const Element* {
            auto it = lanes.find(e.id);
            return it == lanes.end() ? nullptr : it->second;
        };
        // A cell comes after its parent and after every group it is `in` (a lane, nested lanes
        // too), so a lane is painted under what it lists and a click picks the member. Each depth
        // is worked out once, before the sort, so the order is consistent. The walk keeps its own
        // stack, so a long `in` chain cannot overflow the call stack, and a membership cycle (a in
        // b, b in a) meets an element still being visited and counts it as 0.
        std::unordered_map<std::string_view, int> depths; // -1 while visiting
        auto for_each_above = [&](const Element& e, auto&& visit) { // e's visible parent and groups
            if (e.parent && visible(*e.parent)) {
                if (const Element* p = model.elements.find(*e.parent)) {
                    visit(*p);
                }
            }
            for (const auto& g : e.member_of) {
                if (const Element* q = visible(g) ? model.elements.find(g) : nullptr) {
                    visit(*q);
                }
            }
        };
        auto depth_of = [&](const Element& root) {
            std::vector<const Element*> stack { &root };
            while (!stack.empty()) {
                const Element& e = *stack.back();
                auto [it, fresh] = depths.try_emplace(e.id, -1);
                if (fresh) {
                    for_each_above(e, [&](const Element& u) {
                        if (!depths.contains(u.id)) {
                            stack.push_back(&u);
                        }
                    });
                    continue;
                }
                stack.pop_back();
                if (it->second >= 0) {
                    continue;
                }
                int d = 0;
                for_each_above(e, [&](const Element& u) {
                    auto found = depths.find(u.id);
                    d = std::max(d, 1 + (found == depths.end() ? 0 : std::max(found->second, 0)));
                });
                it->second = d;
            }
        };
        for (const Element* e : elements) {
            if (!depths.contains(e->id)) {
                depth_of(*e);
            }
        }
        std::ranges::stable_sort(elements, { }, [&](const Element* e) { return depths.at(e->id); });
        // What each line kind's library notation draws (er's crow's feet), looked up once per kind.
        std::map<std::string, std::optional<LineNotation>, std::less<>> notations;
        auto line_notation_for = [&](const Relationship& r) -> const LineNotation* {
            if (!r.kind) {
                return nullptr;
            }
            auto found = notations.find(*r.kind);
            if (found == notations.end()) {
                found = notations
                            .emplace(*r.kind,
                                kind_line_notation(model.kinds, *r.kind, art.line_notations))
                            .first;
            }
            return found->second ? &*found->second : nullptr;
        };
        // A name a component lists is left out where the page draws a line that says the same, as
        // the view does (draw_names_once): those elements are written from a copy without it.
        DrawnNames drawn_names;
        for (const auto& r : model.relationships) {
            const LineNotation* drawn = line_notation_for(r);
            if (!drawn || !drawn->row || r.source.relationship || r.target.relationship
                || !page.edges.contains(r.id)) {
                continue;
            }
            const Element* source = model.elements.find(r.source.element);
            const Element* target = model.elements.find(r.target.element);
            if (source && source->parent && is_port_kind(model.kinds, source->kind, bases)) {
                source = model.elements.find(*source->parent);
            }
            if (source && target) {
                drawn_names.add(*source, *drawn->row, *target);
            }
        }
        std::deque<Element> without_drawn; // which stay where they are
        for (const Element*& e : elements) {
            if (auto kept = drawn_names.without(*e)) {
                Element& copy = without_drawn.emplace_back(*e);
                copy.compartments = std::move(*kept);
                e = &copy;
            }
        }
        // The components written as class boxes, each with the element its cell is in.
        std::map<std::string, std::optional<std::string>, std::less<>> interface_boxes;
        for (const Element* ep : elements) {
            const Element& e = *ep;
            const Box& box = *page.nodes.find(e.id);
            std::optional<std::string> parent
                = e.parent && visible(*e.parent) ? e.parent : std::nullopt;
            if (const Element* lane = lane_of(e)) {
                parent = lane->id;
            }
            // draw.io stacks whatever is in a class box as its rows, so a port of a component that
            // is one goes beside it, on its edge, where the import finds whose it is.
            if (const auto owner = parent ? interface_boxes.find(*parent) : interface_boxes.end();
                owner != interface_boxes.end()) {
                parent = owner->second;
            }
            Box origin = parent ? *page.nodes.find(*parent) : Box { };
            std::string id = cell_id(e.id, e.properties.find(kDrawioIdProperty));
            std::string parent_cell = parent ? cell_ids[*parent] : "1";
            const std::string kind_name
                = library_named(model.libraries, kind_root(model.kinds, e.kind));
            const bool container = parents.count(e.id) > 0;
            // A component that lists its interfaces is a class box headed «component», each list
            // under a heading. With children it stays the box around them, without the lists: a
            // class box holds only rows.
            const bool listing = lists_interfaces(e, kind_name);
            const bool interfaces = listing && !container;
            if (listing && container && notes) {
                notes->push_back("view \"" + page.view + "\": the interfaces listed by \""
                    + (e.name.empty() ? e.id : e.name)
                    + "\" are left out, as draw.io's box for them cannot hold other elements");
            }
            // The style and label an import kept, unless it kept another shape than a class box,
            // which has no room for the lists (written since).
            const std::string* kept_style = e.properties.find("drawio.style");
            const bool outgrown = interfaces && kept_style && !is_stack_box(*kept_style);
            const std::string* style_prop = outgrown ? nullptr : kept_style;
            bool named = true;
            std::string shape;
            std::string style;
            std::string html;
            if (style_prop) {
                style = *style_prop;
            } else {
                Styled& own = styled_of(e);
                style = std::move(own.style);
                named = own.named;
                shape = own.shape;
                html = std::move(own.html);
            }
            // The compartments a class box's rows hold, as the importer reads them back: the kind's
            // first member compartment, a divider, its operations. A uml kind's come from its
            // manifest, and it is a class box when it always draws its compartments (a class, an
            // object, an enumeration …) or has attributes or operations (an interface with them); a
            // state's behaviours or a use case's extension points are not rows. A kind of the
            // document's own is its uml base's.
            const std::string_view uml_kind = library_local(kind_name, "uml");
            const auto uml_members = uml_kind.empty()
                ? std::nullopt
                : library::builtin_member_compartments("uml", uml_kind);
            const bool uml_rows
                = uml_members && (uml_members->box || uml_members->attributes == "attribute");
            // Any other kind, a document's kind over a uml kind without rows among them, exports
            // its attribute and method lines.
            const library::MemberCompartments& where = interfaces ? drawio_uml::kInterfaceLists
                : uml_rows                                        ? *uml_members
                                                                  : kAttributesAndMethods;
            auto lines_of_compartment
                = [&](const std::string& name) -> const std::vector<std::string>& {
                const std::vector<std::string>* lines = e.compartment_lines(name);
                return lines ? *lines : kNoLines;
            };
            const std::vector<std::string>& above = lines_of_compartment(where.attributes);
            const std::vector<std::string>& below = where.operations != where.attributes
                ? lines_of_compartment(where.operations)
                : kNoLines;
            const bool members = !above.empty() || !below.empty();
            // A class with members is draw.io's class box, in the element's colours: italic when
            // abstract, underlined when an object.
            if (!style_prop && members) {
                const bool abstract
                    = std::find(e.classifiers.begin(), e.classifiers.end(), "abstract")
                    != e.classifiers.end();
                const bool object = kind_name == "uml:object";
                std::string box_style = interfaces
                    ? with_style_key(kClassBoxStyle, "startSize", num(interfaces_header(e)))
                    : kClassBoxStyle;
                box_style += object ? "fontStyle=5;" : abstract ? "fontStyle=3;" : "fontStyle=1;";
                for_each_style_entry(style, [&](std::string_view part) {
                    if (part.starts_with("fillColor=") || part.starts_with("strokeColor=")
                        || part.starts_with("fontColor=")) {
                        box_style.append(part).push_back(';');
                    }
                });
                style = std::move(box_style);
            }
            const bool stacked = members && is_stack_box(style);
            if (stacked && interfaces) {
                interface_boxes.emplace(e.id, parent);
            }
            const std::string* label_prop = outgrown ? nullptr : e.properties.find("drawio.label");
            // A class box without rows keeps its «keywords» too, above its name.
            const bool keywords = !style_prop && !stacked && uml_members && uml_members->box
                && (box_keyword(kind_name) || !e.classifiers.empty());
            std::string label = label_prop ? *label_prop
                : stacked || keywords
                ? class_box_header(e, style_key(style, "html") == "1",
                      interfaces ? std::optional<std::string_view>("component")
                                 : box_keyword(kind_name))
                : e.name;
            // An imported er shape. A Chen shape's kept look follows its facts.
            const bool er_shape
                = style_prop && (kind_name == "er:attribute" || kind_name == "er:relationship");
            // An imported er:attribute table row: its text is in its cells, written after it. A row
            // of another kind, or one holding elements, keeps its label and gets no cells.
            const bool table_row = er_shape && kind_name == "er:attribute" && !container
                && style_key(*style_prop, "shape") == "tableRow";
            const std::optional<KindArt> er_art
                = table_row ? library_kind(e, art.kinds) : std::nullopt;
            if (table_row) {
                label.clear();
            } else if (er_shape) {
                style = reconcile_er_look(std::move(style), e, kind_name);
            }
            // A C4 instance without a name of its own is named by what it is `of`, as a view draws
            // it (its kind hides only the name it does not have); a kind that draws no name (a UML
            // initial node) exports none either.
            const Element* of
                = label_prop || !e.written_without_name() ? nullptr : model.c4_instance_target(e);
            if (of) {
                label = of->name;
            } else if (!label_prop && !named) {
                label.clear();
            }
            // The name with its bold, italic, underlined and struck-through parts, where the label
            // is the name.
            const bool marked
                = !html.empty() && !label_prop && !stacked && !keywords && !of && !label.empty();
            const std::string plain = label;
            if (marked) {
                label = std::move(html);
                style = font_in_label(style);
            } else if (!label_prop && !stacked && !keywords) {
                label = plain_label(label, style);
            }
            // A loop round its body goes as draw.io draws one: an unpainted group holding the body,
            // with a loop limit, named, at its top and another, flipped, at its bottom.
            std::string limits;
            if (!style_prop && container && shape == "looplimit") {
                std::string limit = element_style(e, Holds::Nothing, model, art.kinds, rules);
                if (marked) {
                    limit = font_in_label(limit);
                }
                const LoopLimits at = loop_limits(
                    Box { 0, 0, box.width, box.height }, plain, default_theme().font_size);
                // `#` is in no element's id, so a step called `begin` keeps its own.
                auto limit_cell
                    = [&](const std::string& cell, const Box& b, std::string_view flip) {
                          return "      <mxCell id=\"" + attr(cell) + "\" value=\"" + attr(label)
                              + "\" style=\"" + attr(limit) + std::string(flip)
                              + "\" vertex=\"1\" parent=\"" + attr(id) + "\"><mxGeometry x=\""
                              + num(b.x) + "\" y=\"" + num(b.y) + "\" width=\"" + num(b.width)
                              + "\" height=\"" + num(b.height) + "\" as=\"geometry\"/></mxCell>";
                      };
                std::string begin = cell_id(e.id + "#begin", nullptr),
                            end = cell_id(e.id + "#end", nullptr);
                limits
                    = limit_cell(begin, at.begin, "") + "\n" + limit_cell(end, at.end, "flipV=1;");
                reshaped.insert(e.id);
                loop_limits_of.emplace(e.id, std::pair { std::move(begin), std::move(end) });
                style = "group;container=1;";
                label.clear();
            }
            // A ball that lines require is a socket, or a ball in one.
            Box cell_box = box;
            if (const auto ball = balls.find(e.id); ball != balls.end()) {
                if (auto socket = ball->second.style(style, cell_box)) {
                    style = std::move(*socket);
                    reshaped.insert(e.id);
                }
            }
            std::string geometry = "<mxGeometry x=\"" + num(cell_box.x - origin.x) + "\" y=\""
                + num(cell_box.y - origin.y) + "\" width=\"" + num(cell_box.width) + "\" height=\""
                + num(cell_box.height) + "\" as=\"geometry\"/>";
            // An adornment goes back as draw.io's relative geometry: a spot on its parent and an
            // offset.
            if (auto anchor = parent ? anchor_of(e, named_looks) : std::nullopt) {
                geometry = "<mxGeometry x=\"" + num(anchor->at.x) + "\" y=\"" + num(anchor->at.y)
                    + "\" width=\"" + num(box.width) + "\" height=\"" + num(box.height)
                    + "\" relative=\"1\" as=\"geometry\"><mxPoint x=\"" + num(anchor->offset.x)
                    + "\" y=\"" + num(anchor->offset.y) + "\" as=\"offset\"/></mxGeometry>";
            }
            // A cell from draw.io's C4 palette goes back as one: its label the palette's, filled
            // from the model's name, technology and description as data.
            const Properties* cell_properties = &e.properties;
            Properties c4_properties;
            std::string_view c4_kind = kind_name;
            const bool c4_library = c4_kind.starts_with("c4:");
            if (c4_library) {
                c4_kind.remove_prefix(3);
            }
            // A c4 library kind (a deployment node) has no palette entry: an imported one goes back
            // the same way too. A group drawn with the palette's style is an enterprise's boundary.
            const bool own_label = e.properties.find("c4Type") != nullptr;
            const bool c4_shaped = c4_library || c4_kind.find(':') == std::string_view::npos;
            const bool external = std::ranges::find(e.tags, "external") != e.tags.end();
            std::vector<std::string> style_names;
            drawio::Values style_values;
            const bool palette
                = style_prop && c4_shaped && from_c4_palette(e.properties, c4_library);
            if (style_prop && (own_label || palette)) {
                drawio::parse_style(*style_prop, style_names, style_values);
            }
            if (own_label) {
                // A cell whose label was its own kept its C4 data, and goes back with its label and
                // data as it came, unless the data no longer reads as the element (its kind or
                // `external` tag changed in DiaDraw): then its type is the element's. With no
                // `drawio.style`, the outline and fill say nothing.
                drawio::Values data;
                for (const auto& [k, v] : e.properties) {
                    data.emplace_back(k, v);
                }
                if (auto change = drawio_c4::kept_change(c4_shaped ? c4_kind : std::string_view { },
                        c4_library, container, external, style_names, style_values, data)) {
                    c4_properties = e.properties;
                    if (change->type) {
                        c4_properties.set("c4Type", *change->type);
                    } else {
                        c4_properties.erase("c4Type");
                    }
                    if (change->application) {
                        c4_properties.set("c4Application", *change->application);
                    } else {
                        c4_properties.erase("c4Application");
                    }
                    cell_properties = &c4_properties;
                }
            } else if (palette) {
                const Fact* instances = find_fact(e.facts, "instances");
                if (auto cell = drawio_c4::vertex_cell(c4_kind, container, external, style_values,
                        e.name, e.classifiers, e.description,
                        instances && !instances->values.empty()
                            ? std::optional(instances->values.back())
                            : std::nullopt)) {
                    c4_properties = e.properties;
                    for (auto& [k, v] : cell->data) {
                        // An enterprise's group keeps an application of its own.
                        if (k != "c4Application" || c4_kind != "group" || !e.properties.find(k)) {
                            c4_properties.set(k, std::move(v));
                        }
                    }
                    cell_properties = &c4_properties;
                    label = std::move(cell->label);
                    // The palette's label is HTML.
                    if (style_key(style, "html") != "1") {
                        style = with_style_key(style, "html", "1");
                    }
                }
            }
            // An element of a gcp kind not read from draw.io's own look (a product, a zone made in
            // DiaDraw) goes back as draw.io's Google Cloud icon or zone (drawio_gcp::vertex_cell).
            std::optional<drawio_gcp::Cell> gcp_cell;
            bool keep_aspect = false;
            if (const std::string_view product = library_local(kind_name, kGcpLibrary);
                !style_prop && !product.empty()) {
                gcp_cell = drawio_gcp::vertex_cell(product,
                    drawio_cloud::written_name(
                        e, drawio_cloud::draws_kind_label(kGcpLibrary, product)),
                    e.classifiers, e.description, e.facts, container);
            }
            if (gcp_cell) {
                style = std::move(gcp_cell->style);
                label = std::move(gcp_cell->label);
                keep_aspect = style.find("shape=mxgraph.gcp3.") != std::string::npos;
            }
            // An element of an aws kind, or one an aws shape draws (AWS's users), not read from
            // draw.io's own look goes back as draw.io's AWS icon or group
            // (drawio_aws::vertex_cell).
            std::optional<drawio_aws::Cell> aws_cell;
            if (!style_prop && !gcp_cell && uses_aws) {
                // Its shape, its own or a style block's (`style user { shape aws:users }`).
                std::optional<std::string> own = e.shape;
                if (!own) {
                    Element shaped = e;
                    apply_rule_shape(rules, shaped);
                    own = shaped.shape.take();
                }
                const std::string aws_shape
                    = own ? library_named(model.libraries, *own) : std::string();
                const std::string_view own_shape = library_local(aws_shape, kAwsLibrary);
                const std::string_view own_kind = library_local(kind_name, kAwsLibrary);
                if (!own_shape.empty() || !own_kind.empty()) {
                    aws_cell = drawio_aws::vertex_cell(own_kind, own_shape,
                        drawio_cloud::written_name(e,
                            !own_kind.empty() && own_shape.empty()
                                && drawio_cloud::draws_kind_label(kAwsLibrary, own_kind)),
                        e.classifiers, e.description, e.facts, container);
                }
            }
            if (aws_cell) {
                style = std::move(aws_cell->style);
                label = std::move(aws_cell->label);
                keep_aspect = aws_cell->icon;
            }
            // A cloud vendor's icon (drawio_gcp, drawio_aws) keeps its aspect: the largest square
            // in the box, centred.
            if (keep_aspect && !(parent && anchor_of(e, named_looks))) {
                const double side = std::min(box.width, box.height);
                if (box.width != box.height) {
                    reshaped.insert(e.id);
                }
                geometry = "<mxGeometry x=\"" + num(box.x - origin.x + (box.width - side) / 2)
                    + "\" y=\"" + num(box.y - origin.y + (box.height - side) / 2) + "\" width=\""
                    + num(side) + "\" height=\"" + num(side) + "\" as=\"geometry\"/>";
            }
            out.push_back(cell_line(id, label, *cell_properties,
                "style=\"" + attr(style) + "\" vertex=\"1\" parent=\"" + attr(parent_cell) + "\">"
                    + geometry + "</mxCell>"));
            if (gcp_cell
                && !gcp_cell->logo.empty()) { // the Google Cloud logo at its zone's top left
                const std::string logo = reserve_id(id + "-logo", nullptr);
                out.push_back("      <mxCell id=\"" + attr(logo) + "\" value=\"\" style=\""
                    + attr(gcp_cell->logo) + "\" vertex=\"1\" parent=\"" + attr(id)
                    + "\"><mxGeometry width=\"23\" height=\"20\" relative=\"1\" "
                      "as=\"geometry\"><mxPoint x=\"20\" "
                      "y=\"10\" as=\"offset\"/></mxGeometry></mxCell>");
            }
            if (!limits.empty()) {
                out.push_back(std::move(limits));
            }
            // A class's members go back as draw.io's class box rows: attributes, a divider,
            // methods.
            if (stacked) {
                double y = class_header(style);
                int row = 0;
                // A component's heading already sets the only list it has apart.
                const bool divided = !below.empty() && !(interfaces && above.empty());
                // A component's rows, headings included, fit its box, which draw.io does not grow.
                double row_height = kClassRowHeight;
                if (interfaces) {
                    const auto rows = static_cast<double>(above.size() + below.size()
                        + (above.empty() ? 0 : 1) + (below.empty() ? 0 : 1));
                    row_height
                        = std::clamp((box.height - y - (divided ? kClassDividerHeight : 0)) / rows,
                            kClassLeastRowHeight, kClassRowHeight);
                }
                auto add_row = [&](const std::string& value, const char* row_style, double height) {
                    // A row's id is no element's: taken, but not mapped to one.
                    std::string row_id = id + "-m" + std::to_string(++row);
                    for (int n = 2; taken.count(row_id); ++n) {
                        row_id = id + "-m" + std::to_string(row) + "-" + std::to_string(n);
                    }
                    taken.insert(row_id);
                    out.push_back("      <mxCell id=\"" + attr(row_id) + "\" value=\""
                        + attr(escape_xml(value)) + "\" style=\"" + row_style
                        + "\" vertex=\"1\" parent=\"" + attr(id) + "\"><mxGeometry y=\"" + num(y)
                        + "\" width=\"" + num(box.width) + "\" height=\"" + num(height)
                        + "\" as=\"geometry\"/></mxCell>");
                    y += height;
                };
                if (interfaces && !above.empty()) {
                    add_row(
                        std::string(drawio_uml::kProvidedHeading), kClassHeadingStyle, row_height);
                }
                for (const auto& a : above) {
                    add_row(a, kClassRowStyle, row_height);
                }
                if (divided) {
                    add_row("", kClassDividerStyle, kClassDividerHeight);
                }
                if (interfaces && !below.empty()) {
                    add_row(
                        std::string(drawio_uml::kRequiredHeading), kClassHeadingStyle, row_height);
                }
                for (const auto& m : below) {
                    add_row(m, kClassRowStyle, row_height);
                }
            }
            if (table_row) {
                table_row_cells(out, e, box, id, er_art,
                    [&](const std::string& c) { return reserve_id(c, nullptr); });
            }
        }

        std::map<std::string, const RouteHint*, std::less<>> routes;
        if (view) {
            for (const auto& h : view->hints) {
                if (const auto* r = std::get_if<RouteHint>(&h)) {
                    routes[r->relationship] = r;
                }
            }
        }
        // The cells of the lines written so far: a line that ends on a line names that line's cell.
        std::map<std::string, std::string, std::less<>> line_cells;
        auto shown = [&](const Endpoint& end) {
            return end.relationship ? line_cells.contains(*end.relationship) : visible(end.element);
        };
        // An imported line keeps draw.io's style, but a line with a kind (an association, say) or
        // with ends has its arrowheads from the kind, its ends and the style rules, as a fresh
        // export writes them: an end edited since the import, a fact added or removed, is written
        // as it is now. A fill is written only with its arrowhead (put_end_arrows writes both).
        // The end draw.io needs on a line to an interface drawn by hand (`circles`): a socket when
        // it requires it, a hollow ball when it provides an unpainted one or had such an end
        // before. Empty for any other line, and for a circle's plain stick.
        auto circle_mark = [&](const Relationship& r, const std::string* kept) -> std::string_view {
            if (!r.kind || r.target.relationship) {
                return { };
            }
            const auto circle = circles.find(r.target.element);
            if (circle == circles.end()) {
                return { };
            }
            const std::string kind
                = library_named(model.libraries, relationship_kind_root(model.kinds, *r.kind));
            if (kind == "uml:requires") {
                return "halfCircle";
            }
            if (kind != "uml:provides") {
                return { };
            }
            const bool ball = circle->second
                || (kept
                    && (style_key(*kept, "endArrow") == "halfCircle"
                        || (style_key(*kept, "endArrow") == "oval"
                            && style_key(*kept, "endFill") == "0")));
            return ball ? "oval" : "";
        };
        auto line_style = [&](const Relationship& r, const RelationshipEnd& source_end,
                              const RelationshipEnd& target_end) {
            const std::string* style_prop = r.properties.find("drawio.style");
            const LineNotation* notation = line_notation_for(r);
            std::string style = style_prop
                ? *style_prop
                : relationship_style(r, model, art, notation, rules, source_end, target_end);
            if (style_prop && notation && !notation->end_arrows.empty()) {
                // A line of a notation that draws crow's feet (er) keeps draw.io's: only a crow's
                // foot that says another multiplicity than its end (edited since) becomes the one
                // the notation draws for the end now, or none. A style with no crow's foot keeps
                // its own ends.
                for (const auto& [end, key, fill] :
                    { std::tuple { &source_end, "startArrow", "startFill" },
                        std::tuple { &target_end, "endArrow", "endFill" } }) {
                    const auto says
                        = drawio_er::arrow_multiplicity(style_key(style, key).value_or(""));
                    if (!says || says == end->multiplicity) {
                        continue;
                    }
                    const std::string* arrow = multiplicity_arrow(notation, *end);
                    style = with_style_key(
                        style, key, arrow ? std::string_view(*arrow) : std::string_view("none"));
                    style
                        = arrow ? with_style_key(style, fill, "0") : without_style_key(style, fill);
                }
            } else if (style_prop && (r.kind || !source_end.empty() || !target_end.empty())) {
                const std::string fresh
                    = relationship_style(r, model, art, notation, rules, source_end, target_end);
                for (const std::string_view k :
                    { "startArrow", "endArrow", "startFill", "endFill" }) {
                    std::optional<std::string_view> v = style_key(fresh, k);
                    // draw.io draws no start and a classic end where the style names none, as
                    // DiaDraw does.
                    if (!v && k == "startArrow") {
                        v = "none";
                    }
                    if (!v && k == "endArrow") {
                        v = "classic";
                    }
                    if (v) {
                        style = with_style_key(style, k, *v);
                    }
                }
            }
            // A double line draws the total participation of the kind's `participationEnd`
            // (er:participates' relationship end); once that end has no lower bound of 1 or more,
            // the line is no longer double.
            if (style_prop && notation && notation->participation_end != LineEnd::None
                && style_key(style, "shape") == "link") {
                const std::optional<std::string>& m
                    = (notation->participation_end == LineEnd::Source ? source_end : target_end)
                          .multiplicity;
                if (!m || drawio_er::least_of(*m) < 1) {
                    style = without_style_key(style, "shape");
                }
            }
            // At an interface kept as draw.io's circle, the line's end draws the ball and the
            // socket.
            if (const std::string_view mark = circle_mark(r, style_prop); !mark.empty()) {
                style = with_style_key(with_style_key(style, "endArrow", mark), "endFill", "0");
            }
            // A line that provides or requires a ball is plain, as a view draws it, unless draw.io
            // needs its end mark to say which it is (settle_ball).
            if (const auto ball = balls.find(r.target.element); ball != balls.end()) {
                if (const auto line = ball->second.plain.find(r.id);
                    line != ball->second.plain.end()) {
                    style = without_style_key(without_style_key(style, "dashed"), "endFill");
                    style = with_style_key(style, "endArrow",
                        line->second.empty() ? std::string_view("none") : line->second);
                    if (line->second == "oval") {
                        style = with_style_key(style, "endFill", "0");
                    }
                }
            }
            // A kept style's stub mark is the import's: whether the line has stubs now is the
            // route's.
            return without_style_key(style, "diadrawStubs");
        };
        // An end's role and multiplicity are labels on the line at that end, as draw.io's UML
        // association draws them: the role above the line, the multiplicity under it.
        // A multiplicity the line's style draws as that end's arrowhead (a crow's foot) is not
        // written as a label too; a style block's other arrowhead brings it back.
        auto end_labels = [&](const std::string& id, const Relationship& r,
                              const RelationshipEnd& end, bool at_source, std::string_view style) {
            const char* along = at_source ? "-1" : "1";
            const char* side = at_source ? "source" : "target";
            const char* align = at_source ? "left" : "right";
            const LineNotation* notation = line_notation_for(r);
            const std::string* foot = multiplicity_arrow(notation, end);
            const std::optional<std::string_view> arrow
                = style_key(style, at_source ? "startArrow" : "endArrow");
            bool drawn = foot && arrow == std::string_view(*foot);
            // The end the kind writes as Chen's (min,max) pair (`participationEnd`,
            // er:participates' relationship end).
            const bool pair_end = notation
                && notation->participation_end == (at_source ? LineEnd::Source : LineEnd::Target);
            if (notation && !notation->end_arrows.empty() && end.multiplicity) {
                // A crow's foot draw.io's style kept says the multiplicity too, and a double line
                // the pair end's total participation, which the importer read as `1..*`.
                drawn = drawn
                    || drawio_er::arrow_multiplicity(arrow.value_or("")) == end.multiplicity
                    || (pair_end && drawio_er::range_of(*end.multiplicity) == "1..*"
                        && style_key(style, "shape") == "link");
            }
            for (const auto& [text, valign, what] : { std::tuple { &end.role, "bottom", "role" },
                     std::tuple { &end.multiplicity, "top", "multiplicity" } }) {
                if (!*text || (drawn && std::string_view(what) == "multiplicity")) {
                    continue;
                }
                // Text that is no multiplicity goes as written: the import reads it as a role and
                // notes it.
                const bool pair = pair_end && std::string_view(what) == "multiplicity";
                out.push_back("      <mxCell id=\"" + attr(id + "-" + side + "-" + what)
                    + "\" value=\""
                    + attr(plain_label(
                        pair ? drawio_er::pair_of(**text).value_or(**text) : **text, "html=1"))
                    + "\" style=\"edgeLabel;resizable=0;html=1;align=" + align
                    + ";verticalAlign=" + valign + ";\" vertex=\"1\" connectable=\"0\" parent=\""
                    + attr(id) + "\"><mxGeometry x=\"" + along
                    + "\" relative=\"1\" as=\"geometry\"><mxPoint "
                      "as=\"offset\"/></mxGeometry></mxCell>");
            }
        };
        // The label of the connector that wins (the last) for each line the view draws as
        // connectors.
        std::map<std::string, std::string, std::less<>> connector_labels;
        if (view) {
            for (const auto& h : view->hints) {
                if (const auto* cut = std::get_if<ConnectorHint>(&h)) {
                    connector_labels[cut->relationship] = cut->label;
                }
            }
        }
        // A line the view draws as connectors (`connector "A" a -> b`): draw.io's on-page reference
        // (a circle) at each end, or its off-page reference at the one end the page shows, each
        // with a line between it and its end that draws that end (its arrowhead, role and
        // multiplicity). The source's line has the label, unless only the target has one. A line or
        // a link that ends on the line ends on the source's line, else the target's.
        auto write_connector = [&](const Relationship& r, const std::string& text) {
            const std::string at_source = connector_id(r.id, ConnectorEnd::Source);
            const std::string at_target = connector_id(r.id, ConnectorEnd::Target);
            const bool off_page
                = !page.nodes.contains(at_source) || !page.nodes.contains(at_target);
            // As for any line, one whose drawn end is a visible ancestor of its own end is left
            // out: the page has no cell for the end it names. Decided for both parts, so no half
            // pair.
            if ((page.nodes.contains(at_source) && !cell_ids.count(r.source.element))
                || (page.nodes.contains(at_target) && !cell_ids.count(r.target.element))) {
                return;
            }
            const auto [source_end, target_end]
                = effective_ends(model.kinds, r, art.relationship_ends);
            const RelationshipEnd none;
            // At its connector a part repeats the line's arrowhead at the other end, as the SVG
            // draws it; no other mark is drawn at a connector. draw.io draws a classic end and no
            // start where the style names none.
            const std::string whole = line_style(r, source_end, target_end);
            auto head = [&](std::string_view arrow_key, std::string_view fill_key,
                            std::string_view unnamed)
                -> std::optional<std::pair<std::string, std::string>> {
                const std::string_view arrow = style_key(whole, arrow_key).value_or(unnamed);
                const std::optional<std::string_view> fill = style_key(whole, fill_key);
                if (!is_arrowhead(arrow, fill)) {
                    return std::nullopt;
                }
                return std::pair { std::string(arrow), std::string(fill.value_or("1")) };
            };
            const auto end_head = head("endArrow", "endFill", "classic");
            const auto start_head = head("startArrow", "startFill", "none");
            for (ConnectorEnd end : { ConnectorEnd::Source, ConnectorEnd::Target }) {
                const bool source = end == ConnectorEnd::Source;
                const std::string& part = source ? at_source : at_target;
                const Box* box = page.nodes.find(part);
                const EdgeRoute* stub = page.edges.find(part);
                const std::string& element = source ? r.source.element : r.target.element;
                if (!box || !stub || !cell_ids.count(element)) {
                    continue;
                }
                const std::string shape = off_page
                    ? "shape=offPageConnector;whiteSpace=wrap;html=1;"
                    : "ellipse;whiteSpace=wrap;html=1;aspect=fixed;";
                const std::string node = cell_id(part, nullptr);
                out.push_back("      <mxCell id=\"" + attr(node) + "\" value=\"" + attr(text)
                    + "\" style=\"" + attr(shape) + "\" vertex=\"1\" parent=\"1\"><mxGeometry x=\""
                    + num(box->x) + "\" y=\"" + num(box->y) + "\" width=\"" + num(box->width)
                    + "\" height=\"" + num(box->height) + "\" as=\"geometry\"/></mxCell>");
                std::string label = source || off_page ? r.label.value_or("") : "";
                if (source || off_page) {
                    if (auto classifiers
                        = relationship_classifier_line(r, model.kinds, model.libraries)) {
                        label = label.empty() ? *classifiers : label + "\n" + *classifiers;
                    }
                }
                // At a loop, the part leaves from its end limit or goes in at its begin limit.
                const auto loop = loop_limits_of.find(element);
                const std::string& at_element = loop == loop_limits_of.end() ? cell_ids[element]
                    : source                                                 ? loop->second.second
                                                                             : loop->second.first;
                const std::string& from = source ? at_element : node;
                const std::string& to = source ? node : at_element;
                const std::string line = cell_id(part + ":line", nullptr);
                const RelationshipEnd& part_source = source ? source_end : none;
                const RelationshipEnd& part_target = source ? none : target_end;
                const auto& repeat = source ? end_head : start_head;
                std::string style = with_style_key(line_style(r, part_source, part_target),
                    source ? "endArrow" : "startArrow",
                    repeat ? std::string_view(repeat->first) : std::string_view("none"));
                if (repeat) {
                    style = with_style_key(style, source ? "endFill" : "startFill", repeat->second);
                }
                out.push_back("      <mxCell id=\"" + attr(line) + "\" value=\""
                    + attr(plain_label(label, style)) + "\" style=\"" + attr(style)
                    + "\" edge=\"1\" parent=\"1\" source=\"" + attr(from) + "\" target=\""
                    + attr(to) + "\"><mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>");
                end_labels(line, r, source ? source_end : target_end, source, style);
                if (!line_cells.contains(r.id)) {
                    line_cells[r.id] = line;
                }
            }
        };
        // Lines after the lines they end on, which the model allows in either order.
        const std::vector<const Relationship*> lines
            = model.ends_first([](std::string_view) { return true; });
        for (const Relationship* rp : lines) {
            const Relationship& r = *rp;
            const EdgeRoute* route = page.edges.find(r.id);
            if (!route) {
                if (auto c = connector_labels.find(r.id); c != connector_labels.end()) {
                    write_connector(r, c->second);
                }
                continue;
            }
            if (!shown(r.source) || !shown(r.target)) {
                continue;
            }
            std::string id = cell_id(r.id, r.properties.find(kDrawioIdProperty));
            line_cells[r.id] = id;
            // A kind's preset ends count, for the arrowheads and the labels at the ends.
            const auto [source_end, target_end]
                = effective_ends(model.kinds, r, art.relationship_ends);
            std::string style = line_style(r, source_end, target_end);
            // Where the route fixes the line's ends, as draw.io's connection points; a kept style
            // has them. They are fractions of the element's box, so not for one drawn as another.
            if (const auto fixed = routes.find(r.id);
                fixed != routes.end() && !r.properties.find("drawio.style")) {
                auto pin_end = [&](const std::optional<Point>& at, const Endpoint& end,
                                   std::string_view name) {
                    if (at && !end.relationship && !reshaped.contains(end.element)) {
                        style += std::string(name) + "X=" + fraction(at->x) + ";"
                            + std::string(name) + "Y=" + fraction(at->y) + ";" + std::string(name)
                            + "Dx=0;" + std::string(name) + "Dy=0;";
                    }
                };
                pin_end(fixed->second->exit, r.source, "exit");
                pin_end(fixed->second->entry, r.target, "entry");
            }
            std::string array;
            auto add_point = [&](double x, double y) {
                array += "<mxPoint x=\"" + num(x) + "\" y=\"" + num(y) + "\"/>";
            };
            if (route->stubs && route->points.size() >= 4) {
                // draw.io has no `perpendicular` style: the stubs' tips are written as waypoints,
                // so it draws the line as the layout does, and `diadrawStubs=1` marks them for the
                // import, which takes them off again. A line with a written route is written with
                // the bends it was given, not as it is drawn aside from the lines on its track
                // (EdgeRoute::routed).
                style = with_style_key(style, "diadrawStubs", "1");
                const auto& pts = route->routed.empty() || !routes.contains(r.id) ? route->points
                                                                                  : route->routed;
                for (std::size_t i = 1; i + 1 < pts.size(); ++i) {
                    add_point(pts[i].x, pts[i].y);
                }
            } else if (auto it = routes.find(r.id); it != routes.end()) {
                for (const auto& p : it->second->points) {
                    add_point(p.x, p.y);
                }
            } else if (route->points.size() > 2) {
                for (std::size_t i = 1; i + 1 < route->points.size(); ++i) {
                    add_point(route->points[i].x, route->points[i].y);
                }
            }
            // draw.io keeps a straight sequence message's y in its one waypoint.
            if (array.empty() && route->points.size() == 2 && sequence_message(style)) {
                add_point((route->points[0].x + route->points[1].x) / 2, route->points[0].y);
            }
            if (!array.empty()) {
                array = "<Array as=\"points\">" + array + "</Array>";
            }
            // Loose ends (anchors) are written back as points, not as connections.
            auto term = [&](const Endpoint& end, const char* as) -> std::string {
                if (end.relationship) {
                    return std::string(" ") + as + "=\"" + attr(line_cells.at(*end.relationship))
                        + "\"";
                }
                if (anchors.count(end.element)) {
                    return "";
                }
                // A line leaves a loop from its end limit and goes into it at its begin limit; one
                // between the loop and its body goes the other way.
                if (auto loop = loop_limits_of.find(end.element); loop != loop_limits_of.end()) {
                    const bool source = std::string_view(as) == "source";
                    const std::string& other = source ? r.target.element : r.source.element;
                    const bool body = model.is_inside(other, end.element);
                    return std::string(" ") + as + "=\""
                        + attr(source != body ? loop->second.second : loop->second.first) + "\"";
                }
                auto it = cell_ids.find(end.element);
                return std::string(" ") + as + "=\""
                    + attr(it == cell_ids.end() ? end.element : it->second) + "\"";
            };
            auto loose = [&](const std::string& end, const char* as) -> std::string {
                if (end.empty() || !anchors.count(end)) {
                    return "";
                }
                const Box& b = *page.nodes.find(end);
                return "<mxPoint x=\"" + num(b.x) + "\" y=\"" + num(b.y) + "\" as=\"" + as + "\"/>";
            };
            // The label's spot on the line: draw.io's relative x and y and its offset.
            std::string label_at, label_offset;
            if (auto anchor = label_anchor_of(r, named_looks)) {
                if (anchor->along != 0) {
                    label_at += " x=\"" + num(anchor->along) + "\"";
                }
                if (anchor->away != 0) {
                    label_at += " y=\"" + num(anchor->away) + "\"";
                }
                if (anchor->offset.x != 0 || anchor->offset.y != 0) {
                    label_offset = "<mxPoint x=\"" + num(anchor->offset.x) + "\" y=\""
                        + num(anchor->offset.y) + "\" as=\"offset\"/>";
                }
            }
            std::string geometry = "<mxGeometry" + label_at + " relative=\"1\" as=\"geometry\">"
                + loose(r.source.element, "sourcePoint") + loose(r.target.element, "targetPoint")
                + array + label_offset + "</mxGeometry>";
            std::string head = "style=\"" + attr(style) + "\" edge=\"1\" parent=\"1\""
                + term(r.source, "source") + term(r.target, "target");
            // The classifiers on a line of their own under the label, as the renderer draws them.
            std::string label = r.label.value_or("");
            // A line with no label shows its condition (a BPMN conditional flow's), which draw.io
            // keeps as the line's text. The importer keeps that text as the label too, so a line
            // with both writes its label.
            if (!r.label) {
                if (const Fact* condition = find_fact(r.facts, "condition");
                    condition && !condition->values.empty()) {
                    label = condition->values.back();
                }
            }
            // A line from draw.io's C4 palette goes back as one, its description and technology as
            // data (a line labelled by hand kept its `c4Type`, and goes back as it came).
            const std::string* own_style = r.properties.find("drawio.style");
            const bool c4_line = own_style && !r.kind && !r.properties.find("c4Type")
                && drawio_c4::is_palette_style(*own_style);
            if (!c4_line) {
                if (auto line = relationship_classifier_line(r, model.kinds, model.libraries)) {
                    label = label.empty() ? *line : label + "\n" + *line;
                }
            }
            const Properties* line_properties = &r.properties;
            Properties c4_line_properties;
            if (c4_line) {
                drawio_c4::Cell cell = drawio_c4::line_cell(r.label, r.classifiers);
                c4_line_properties = r.properties;
                for (auto& [k, v] : cell.data) {
                    c4_line_properties.set(k, std::move(v));
                }
                label = std::move(cell.label);
                line_properties = &c4_line_properties;
            } else {
                label = plain_label(label, style);
            }
            out.push_back(
                cell_line(id, label, *line_properties, head + ">" + geometry + "</mxCell>"));
            end_labels(id, r, source_end, true, style);
            end_labels(id, r, target_end, false, style);
        }
        // A class on a line (a UML association class) is linked to it by a dashed line.
        for (const Element* ep : elements) {
            if (!ep->on_relationship) {
                continue;
            }
            auto line = line_cells.find(*ep->on_relationship);
            if (line == line_cells.end()) {
                continue;
            }
            const std::string* own = ep->properties.find("drawio.attachment");
            std::string id = cell_id(ep->id + "-attachment", own);
            out.push_back("      <mxCell id=\"" + attr(id)
                + "\" value=\"\" style=\"endArrow=none;dashed=1;html=1;\" edge=\"1\" parent=\"1\" "
                  "source=\""
                + attr(cell_ids.at(ep->id)) + "\" target=\"" + attr(line->second)
                + "\"><mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>");
        }
        // Notes and texts go last, above what they annotate.
        if (view) {
            write_decorations(out, *view, page, false, cell_ids);
        }
        out.emplace_back("    </root></mxGraphModel>");
        out.emplace_back("  </diagram>");
    }
    out.emplace_back("</mxfile>");
    std::string text;
    for (std::size_t i = 0; i < out.size(); ++i) {
        if (i) {
            text.push_back('\n');
        }
        text += out[i];
    }
    return text + "\n";
}

} // namespace dd::io

#include "omg_di.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"

namespace dd::io::omg {

Nodes kids(const XmlNode& n, std::string_view name)
{
    Nodes out;
    for (const auto& c : n.children) {
        if (local(c->name) == name) {
            out.push_back(c.get());
        }
    }
    return out;
}

const XmlNode* kid(const XmlNode& n, std::string_view name)
{
    for (const auto& c : n.children) {
        if (local(c->name) == name) {
            return c.get();
        }
    }
    return nullptr;
}

std::string text_of(const XmlNode* n)
{
    if (!n) {
        return { };
    }
    std::string out = n->text;
    for (const auto& c : n->children) {
        out += text_of(c.get());
    }
    return out;
}

std::string attr_or(const XmlNode& n, std::string_view key)
{
    const std::string* v = n.attr(key);
    return v ? *v : std::string();
}

std::string href_id(std::string_view href)
{
    const auto hash = href.find('#');
    return std::string(js_trim(hash == std::string_view::npos ? href : href.substr(hash + 1)));
}

std::string label_of(std::string_view name)
{
    return std::string(js_trim(collapse_whitespace(name)));
}

const XmlNode* root_named(const XmlNode& document, std::string_view name)
{
    for (const auto& c : document.children) {
        if (local(c->name) == name) {
            return c.get();
        }
    }
    return nullptr;
}

namespace {

    /// `Number(v) || 0`, as the BPMN importer reads DI numbers (so `-0` is 0 too).
    double number_or_zero(const std::string* v)
    {
        if (!v) {
            return 0;
        }
        const double d = js_to_number(*v);
        return std::isnan(d) || d == 0 ? 0 : d;
    }

    /// Where `p` is on `box`, as a fraction of its width and height, kept on the box.
    Point relative(const Box& box, const Point& p)
    {
        return { box.width != 0 ? std::clamp(round2((p.x - box.x) / box.width), 0.0, 1.0) : 0.5,
            box.height != 0 ? std::clamp(round2((p.y - box.y) / box.height), 0.0, 1.0) : 0.5 };
    }

} // namespace

Box bounds_in(const XmlNode& bounds)
{
    return Box { number_or_zero(bounds.attr("x")), number_or_zero(bounds.attr("y")),
        number_or_zero(bounds.attr("width")), number_or_zero(bounds.attr("height")) };
}

Point point_in(const XmlNode& point)
{
    return { number_or_zero(point.attr("x")), number_or_zero(point.attr("y")) };
}

std::optional<Box> bounds_of(const XmlNode& shape)
{
    const XmlNode* bounds = kid(shape, "Bounds");
    if (!bounds) {
        return std::nullopt;
    }
    return bounds_in(*bounds);
}

std::vector<Point> waypoints_of(const XmlNode& edge)
{
    std::vector<Point> points;
    for (const XmlNode* w : kids(edge, "waypoint")) {
        points.push_back(point_in(*w));
    }
    return points;
}

int add_fixed_views(ModelBuilder& b, const std::vector<DiDiagram>& diagrams,
    const std::function<std::optional<RelationshipId>(const DiEdge&)>& line_of,
    const std::function<bool(std::string_view)>& known)
{
    int views = 0;
    for (const DiDiagram& diagram : diagrams) {
        std::vector<std::string> include;
        std::vector<LayoutHint> hints;
        // The bounds of each element this diagram draws (the first shape of it wins).
        std::unordered_map<ElementId, const Box*> drawn;
        drawn.reserve(diagram.shapes.size());
        const auto drawn_bounds = [&](const ElementId& id) -> const Box* {
            const auto it = drawn.find(id);
            return it == drawn.end() ? nullptr : it->second;
        };
        for (const DiShape& shape : diagram.shapes) {
            const auto id = b.id(shape.ref);
            if (!id) {
                if (!known(shape.ref)) {
                    b.drop("Diagram \"" + diagram.name + "\" draws an unknown element " + shape.ref,
                        std::nullopt, "di shape");
                }
                continue;
            }
            if (!drawn.try_emplace(*id, &shape.bounds).second) {
                continue;
            }
            include.push_back(shape.ref);
            const Box& box = shape.bounds;
            hints.emplace_back(PinAtHint {
                *id, round2(box.x), round2(box.y), round2(box.width), round2(box.height) });
        }
        if (include.empty()) {
            continue;
        }
        for (const DiEdge& edge : diagram.edges) {
            const auto line = line_of(edge);
            if (!line || edge.points.size() < 2) {
                continue;
            }
            const Relationship* r = b.model().relationships.find(*line);
            if (!r) {
                continue;
            }
            // A route for a line the view does not draw would name nothing there.
            const Box* from = drawn_bounds(r->source.element);
            const Box* to = drawn_bounds(r->target.element);
            if (!from || !to) {
                continue;
            }
            RouteHint route { *line, { }, std::nullopt, std::nullopt };
            for (std::size_t i = 1; i + 1 < edge.points.size(); ++i) {
                route.points.push_back({ round2(edge.points[i].x), round2(edge.points[i].y) });
            }
            route.exit = relative(*from, edge.points.front());
            route.entry = relative(*to, edge.points.back());
            hints.emplace_back(std::move(route));
        }
        ViewInit view;
        view.algorithm = "fixed";
        view.include = std::move(include);
        view.hints = std::move(hints);
        b.add_view(diagram.name, std::move(view));
        ++views;
    }
    return views;
}

} // namespace dd::io::omg

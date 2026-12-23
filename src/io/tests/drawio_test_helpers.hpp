#pragma once

// What the tests of the draw.io readers of the cloud vendors' palettes (drawio_gcp_test,
// drawio_aws_test) build pages with and look the result up by; io_test_helpers.hpp shares its
// page, cell and edge lookups with the other importers' tests.

#include <optional>
#include <string>
#include <vector>

#include "../src/drawio_cloud.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace dd::test::drawio_pages {

/// A draw.io file of one page, "Main", holding `cells`.
inline std::string page(const std::string& cells)
{
    return R"(<mxfile><diagram name="Main"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>)"
        + cells + "</root></mxGraphModel></diagram></mxfile>";
}

inline std::string num(double d) { return std::to_string(static_cast<int>(d)); }

/// A vertex; `label` is raw XML attribute text.
inline std::string vertex(const std::string& id, const std::string& label, const std::string& style,
    double x, double y, double w, double h, const std::string& parent = "1")
{
    return "<mxCell id=\"" + id + "\" value=\"" + label + "\" style=\"" + style
        + "\" vertex=\"1\" parent=\"" + parent + "\"><mxGeometry x=\"" + num(x) + "\" y=\"" + num(y)
        + "\" width=\"" + num(w) + "\" height=\"" + num(h) + "\" as=\"geometry\"/></mxCell>";
}

/// The element read from the draw.io cell `id`, or null.
inline const Element* cell(const Model& m, const std::string& id)
{
    for (const auto& e : m.elements) {
        if (const std::string* p = e.properties.find("drawio.id"); p && *p == id) {
            return &e;
        }
    }
    return nullptr;
}

/// The line read from the draw.io cell `id`, or null.
inline const Relationship* edge(const Model& m, const std::string& id)
{
    for (const auto& r : m.relationships) {
        if (const std::string* p = r.properties.find("drawio.id"); p && *p == id) {
            return &r;
        }
    }
    return nullptr;
}

inline std::optional<std::string> fact(const Element& e, const std::string& name)
{
    for (const auto& f : e.facts) {
        if (f.name == name && !f.values.empty()) {
            return f.values.front();
        }
    }
    return std::nullopt;
}

/// The model exported to draw.io, its one view laid out.
inline std::string exported_drawio(const Model& m)
{
    auto view = ok(resolve_view(m, "Main"));
    auto geometry = ok(layout(view, create_measure()));
    return io::export_drawio(m, { io::DrawioPage { "Main", geometry.nodes, geometry.edges } });
}

/// A page's cells read straight from vertices (no importer) by `read_page`.
struct Raw {
    std::string id, parent, style, label;
    double x = 0, y = 0, w = 0, h = 0;
};
template <typename ReadPage> auto read_raw(const std::vector<Raw>& raws, ReadPage read_page)
{
    std::vector<std::vector<std::string>> names(raws.size());
    std::vector<io::drawio::Values> styles(raws.size());
    std::vector<io::drawio_cloud::Vertex> vertices;
    for (std::size_t i = 0; i < raws.size(); ++i) {
        io::drawio::parse_style(raws[i].style, names[i], styles[i]);
        vertices.push_back({ raws[i].id, raws[i].parent, &names[i], &styles[i], raws[i].label,
            raws[i].w > 0, raws[i].x, raws[i].y, raws[i].w, raws[i].h });
    }
    return read_page(vertices);
}

} // namespace dd::test::drawio_pages

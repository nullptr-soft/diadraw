#pragma once

// What the tests of the importers build their inputs with and look their results up by: draw.io
// pages and cells, raw deflate streams, and the looks and compartments an import wrote. Each test
// file names the ones it uses with a using-declaration. What checks an import's report and printed
// text is in import_report_helpers.hpp.

#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/io/codec.hpp"
#include "diadraw/model/model.hpp"
#include "drawio_test_helpers.hpp"
#include "helpers.hpp"

namespace dd::test::io_helpers {

/// The lines of the compartment `name` of `e`.
inline std::vector<std::string> lines_in(const Element& e, std::string_view name)
{
    return test::compartment_lines_of(e, name);
}

/// The look an importer gave an item, as the style block that names it (`style db { … }`).
inline const Style* own_rule(const Model& model, const std::string& id)
{
    for (const auto& rule : model.styles) {
        if (rule.kind == id && !rule.tag) {
            return &rule.style;
        }
    }
    return nullptr;
}

/// Raw deflate of `bytes`: the gzip body without its 10-byte header and 8-byte trailer.
inline std::string deflate_raw(std::string_view bytes)
{
    std::string gz = io::gzip(bytes);
    return gz.substr(10, gz.size() - 18);
}

/// Raw deflate of `kMaxInflatedSize + 1` bytes of '<': a few tens of KB. Built once, as
/// compressing it takes a while under the sanitizers.
inline const std::string& deflate_bomb()
{
    static const std::string bomb = deflate_raw(std::string(io::kMaxInflatedSize + 1, '<'));
    return bomb;
}

/// The `y` of the text whose content is `content` in `svg`, or NaN.
inline double text_y(const std::string& svg, const std::string& content)
{
    auto end = svg.find(">" + content + "</text>");
    if (end == std::string::npos) {
        return std::nan("");
    }
    auto start = svg.rfind("<text ", end);
    auto y = svg.find(" y=\"", start);
    return std::stod(svg.substr(y + 4));
}

/// A draw.io page of `cells` (mxCell elements) on the default layer.
inline std::string drawio_page(const std::string& cells) { return drawio_pages::page(cells); }

/// A vertex cell, `style` as draw.io writes it.
inline std::string vertex(const std::string& id, const std::string& value, const std::string& style,
    double x, double y, double w, double h, const std::string& parent = "1")
{
    return "<mxCell id=\"" + id + "\" value=\"" + value + "\" style=\"" + style
        + "\" vertex=\"1\" parent=\"" + parent + "\"><mxGeometry x=\"" + std::to_string(x)
        + "\" y=\"" + std::to_string(y) + "\" width=\"" + std::to_string(w) + "\" height=\""
        + std::to_string(h) + "\" as=\"geometry\"/></mxCell>";
}

/// An edge cell from `source` to `target`.
inline std::string edge(const std::string& id, const std::string& value, const std::string& style,
    const std::string& source, const std::string& target)
{
    return "<mxCell id=\"" + id + "\" value=\"" + value + "\" style=\"" + style
        + "\" edge=\"1\" parent=\"1\" source=\"" + source + "\" target=\"" + target
        + "\"><mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>";
}

/// The relationship drawn by the draw.io cell `id`.
inline const Relationship* line(const Model& m, const std::string& id)
{
    return drawio_pages::edge(m, id);
}

/// The element drawn by the draw.io cell `id`.
using drawio_pages::cell;

/// A label on the edge `edge`, at `along` (-1 its source, 1 its target).
inline std::string edge_label(
    const std::string& id, const std::string& edge, const std::string& text, double along)
{
    return "<mxCell id=\"" + id + "\" value=\"" + text
        + "\" vertex=\"1\" connectable=\"0\" parent=\"" + edge
        + "\" style=\"edgeLabel;html=1;\"><mxGeometry x=\"" + js_number_string(along)
        + "\" relative=\"1\" as=\"geometry\"><mxPoint as=\"offset\"/></mxGeometry></mxCell>";
}

} // namespace dd::test::io_helpers

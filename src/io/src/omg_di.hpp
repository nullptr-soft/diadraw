#pragma once

// What the DMN and CMMN importers share: reading their XML without namespace prefixes, and
// turning their diagram interchange (OMG's DI: shapes with bounds, edges with waypoints) into
// fixed views, as the BPMN importer does with its own. BPMN keeps its own fixed views, as it also
// routes a line one of whose ends its plane does not draw, where these draw both ends or no route.

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/io/bpmn.hpp"
#include "diadraw/io/builder.hpp"
#include "diadraw/io/xml.hpp"

namespace dd::io::omg {

using Nodes = std::vector<const XmlNode*>;

/// The local part of a qualified name: `dmn:decision` → `decision`.
using bpmn::local;
/// Child elements by local name.
Nodes kids(const XmlNode& n, std::string_view name);
const XmlNode* kid(const XmlNode& n, std::string_view name);
/// The element's text and its descendants', joined.
std::string text_of(const XmlNode* n);
/// An attribute, or "" when it is missing.
std::string attr_or(const XmlNode& n, std::string_view key);
/// The id an `href="#id"` (or `href="other.dmn#id"`) points to: what follows the `#`.
std::string href_id(std::string_view href);
/// A name as a label: trimmed, with runs of white space, line breaks too, made one space.
std::string label_of(std::string_view name);

/// The first child of `parent` whose local name is `name`: the root element of a document.
const XmlNode* root_named(const XmlNode& document, std::string_view name);

struct Bounds {
  double x = 0, y = 0, width = 0, height = 0;
};

struct DiShape {
  /// The element it draws.
  std::string ref;
  Bounds bounds;
};

struct DiEdge {
  /// The line it draws, when the format names it (DMN's requirements, CMMN's on parts).
  std::string ref;
  /// The shapes or elements it joins, when the format names them (CMMN).
  std::string source, target;
  std::vector<Point2> points;
};

/// One diagram of a file, its shapes and edges in document order.
struct DiDiagram {
  std::string name;
  std::vector<DiShape> shapes;
  std::vector<DiEdge> edges;
};

/// The `x`, `y`, `width` and `height` attributes of an element (`<dc:Bounds>`).
Bounds bounds_in(const XmlNode& bounds);
/// The `x` and `y` attributes of an element (`<di:waypoint>`).
Point2 point_in(const XmlNode& point);
/// `<dc:Bounds>` of a DI shape, or nothing.
std::optional<Bounds> bounds_of(const XmlNode& shape);
/// `<di:waypoint>`s of a DI edge.
std::vector<Point2> waypoints_of(const XmlNode& edge);

/// Adds a fixed view for each diagram that draws an element the builder has: a `pin … at … size`
/// for each shape and a `route` for each edge that `line_of` finds a line for whose ends the
/// diagram draws, with its ends relative to the shapes it leaves and enters. A shape of an element neither added nor known
/// (`known` says whether the file declares it) is reported. Returns how many views were added.
int add_fixed_views(ModelBuilder& b, const std::vector<DiDiagram>& diagrams,
                    const std::function<std::optional<RelationshipId>(const DiEdge&)>& line_of,
                    const std::function<bool(std::string_view)>& known);

}  // namespace dd::io::omg

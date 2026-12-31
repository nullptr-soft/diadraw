#include "drawio_uml.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/library/builtin.hpp"

namespace dd::io::drawio_uml {

namespace {

    /// Whether a style's key has this value.
    bool is(const Values& values, std::string_view key, std::string_view want)
    {
        const std::string* v = value_of(values, key);
        return v && *v == want;
    }

    /// Whether the name is in the list.
    bool has_name(const std::vector<std::string>& names, std::string_view name)
    {
        return std::find(names.begin(), names.end(), name) != names.end();
    }

    /// A style number as draw.io reads it (JavaScript's Number); `fallback` when absent or not one.
    double number(const Values& style, std::string_view key, double fallback)
    {
        const std::string* v = value_of(style, key);
        if (!v || v->empty()) {
            return fallback;
        }
        const double d = js_to_number(*v);
        return std::isfinite(d) ? d : fallback;
    }

    using drawio::font_bits;

    /// The shape of a vertex: its `shape`, or else the first name in its style.
    std::string_view shape_of(const Vertex& v)
    {
        const std::string* shape = value_of(*v.style, "shape");
        if (shape && !shape->empty()) {
            return *shape;
        }
        return v.names->empty() ? std::string_view() : std::string_view(v.names->front());
    }

    /// Filled in the stroke's colour or in black: an initial node, a junction, a fork bar.
    bool filled_dark(const Values& style)
    {
        const std::string* fill = value_of(style, "fillColor");
        if (!fill) {
            return false;
        }
        return ascii_iequals(*fill, "strokeColor") || ascii_iequals(*fill, "#000000")
            || ascii_iequals(*fill, "#000") || ascii_iequals(*fill, "black");
    }

    /// Whether a vertex with this shape is drawn as an ellipse.
    bool is_ellipse(const Vertex& v, std::string_view shape)
    {
        return shape == "ellipse" || has_name(*v.names, "ellipse");
    }

    /// Whether a vertex is drawn as a plain rectangle.
    bool is_rect(const Vertex& v)
    {
        const std::string* shape = value_of(*v.style, "shape");
        return (!shape || *shape == "rect" || *shape == "rectangle")
            && !has_name(*v.names, "ellipse") && !has_name(*v.names, "rhombus")
            && !has_name(*v.names, "swimlane") && !has_name(*v.names, "text")
            && !has_name(*v.names, "triangle") && !has_name(*v.names, "line");
    }

    /// Whether a shape on a component page is the size and form a component's port is drawn in.
    bool is_port_square(const Vertex& v, const Page& page)
    {
        constexpr double kPortSize = 20;
        return page.component && !page.state && !page.activity && !v.has_children && v.width > 0
            && v.width <= kPortSize && std::abs(v.width - v.height) < 1;
    }

    /// The uml element kind a «keyword» names, from the uml library's stereotypes (`dataType`,
    /// `device`, `deployment spec`, …). `interface`, `component` and `actor` name none: as in the
    /// PlantUML importer, a box with one is a class that keeps the keyword.
    std::optional<std::string_view> keyword_kind(std::string_view keyword)
    {
        return library::uml_keyword_kind(keyword, false);
    }

    /// Whether a «keyword» only UML writes on a shape: a kind's, or a classifier's UML names.
    bool is_uml_keyword(std::string_view keyword)
    {
        return keyword_kind(keyword) || ascii_iequals(keyword, "interface")
            || ascii_iequals(keyword, "component") || ascii_iequals(keyword, "actor")
            || ascii_iequals(keyword, "abstract");
    }

    /// The kind of relationship a line's «keyword» names: the uml library's keyword dependencies,
    /// and a plain dependency for `access` (which replaces «import») and `create`, which stay
    /// classifiers.
    std::optional<std::string_view> line_keyword_kind(std::string_view keyword)
    {
        if (auto kind = library::uml_keyword_kind(keyword, true)) {
            return kind;
        }
        if (ascii_iequals(keyword, "access") || ascii_iequals(keyword, "create")) {
            return "depends";
        }
        return std::nullopt;
    }

    /// Whether the word is a UML keyword for a constraint, such as `precondition`.
    bool is_constraint_keyword(std::string_view k)
    {
        return ascii_iequals(k, "precondition") || ascii_iequals(k, "postcondition")
            || ascii_iequals(k, "localprecondition") || ascii_iequals(k, "localpostcondition")
            || ascii_iequals(k, "constraint");
    }

    /// A kind drawn with a «keyword» before its name: the name is what follows the keyword, and the
    /// keyword is a classifier unless it is the kind's own, which the kind draws.
    Kind with_keyword(
        std::string_view kind, const std::optional<std::string>& keyword, std::string rest)
    {
        Kind out { std::string(kind), { }, std::nullopt };
        if (keyword) {
            if (keyword_kind(*keyword) != kind) {
                out.classifiers.push_back(*keyword);
            }
            out.name = std::move(rest);
        }
        return out;
    }

    /// The leading «keyword» of a label, without copying the label.
    std::optional<std::string_view> keyword_of(
        std::string_view label, std::string_view* rest = nullptr)
    {
        std::string_view s = js_trim(label);
        std::string_view open, close;
        if (s.starts_with("\xC2\xAB")) { // «
            open = "\xC2\xAB";
            close = "\xC2\xBB"; // »
        } else if (s.starts_with("<<")) {
            open = "<<";
            close = ">>";
        } else {
            return std::nullopt;
        }
        const auto end = s.find(close, open.size());
        if (end == std::string_view::npos) {
            return std::nullopt;
        }
        std::string_view keyword = js_trim(s.substr(open.size(), end - open.size()));
        if (keyword.empty()) {
            return std::nullopt;
        }
        if (rest) {
            *rest = js_trim(s.substr(end + close.size()));
        }
        return keyword;
    }

    /// A row only UML writes: a public, protected or package mark before a typed attribute or an
    /// operation (`+ id: UUID`, `# place()`), or an operation's name right before its '('. A `-`
    /// row may be a bullet (`- Owner: Alice`), so it is no evidence on its own.
    bool is_member(std::string_view row)
    {
        std::string_view t = js_trim(row);
        if (t.empty()) {
            return false;
        }
        if (t.front() == '+' || t.front() == '#' || t.front() == '~') {
            return t.size() > 1 && t.find_first_of(":(") != std::string_view::npos;
        }
        if (t.front() == '-') {
            return false;
        }
        std::size_t i = 0;
        while (i < t.size() && (std::isalnum(static_cast<unsigned char>(t[i])) || t[i] == '_')) {
            ++i;
        }
        return i > 0 && i < t.size() && t[i] == '('
            && !std::isdigit(static_cast<unsigned char>(t[0]));
    }

} // namespace

std::pair<std::optional<std::string>, std::string> split_keyword(std::string_view label)
{
    std::string_view rest;
    if (auto keyword = keyword_of(label, &rest)) {
        return { std::string(*keyword), std::string(rest) };
    }
    return { std::nullopt, std::string(js_trim(label)) };
}

bool is_class_box(const std::vector<std::string>& names, const Values& style)
{
    return has_name(names, "swimlane") && is(style, "childLayout", "stackLayout")
        && !is(style, "horizontal", "0");
}

Page page_of(const std::vector<Vertex>& vertices)
{
    Page page;
    bool actors = false, ellipses = false;
    for (const Vertex& v : vertices) {
        const std::string_view shape = shape_of(v);
        const std::string_view label = js_trim(v.label);
        const auto keyword = keyword_of(v.label);
        if (shape.starts_with("uml") || shape.starts_with("mxgraph.uml25.") || shape == "endState"
            || shape == "startState" || shape == "providedRequiredInterface"
            || shape == "requiredInterface" || shape == "lollipop" || v.class_box
            || (keyword && (is_uml_keyword(*keyword) || is_constraint_keyword(*keyword)))) {
            page.uml = true;
        }
        if (shape == "component" || (keyword && ascii_iequals(*keyword, "component"))) {
            page.component = true;
        }
        if (shape == "umlState" || ((label == "H" || label == "H*") && is_ellipse(v, shape))) {
            page.state = true;
        }
        if (shape.starts_with("mxgraph.uml25.") || shape == "mxgraph.infographic.ribbonSimple"
            || shape == "collate") {
            page.activity = true;
        }
        if (shape == "umlLifeline") {
            page.sequence = true;
        }
        if (shape == "umlActor") {
            actors = true;
        }
        if (is_ellipse(v, shape) && !label.empty()) {
            ellipses = true;
        }
    }
    page.use_case = actors && ellipses;
    return page;
}

bool is_named_port_square(const Vertex& v, const Page& page)
{
    return is_rect(v) && !js_trim(v.label).empty() && is_port_square(v, page);
}

bool is_port(std::string_view kind)
{
    // As the library's manifest says it: the kinds it builds on `port`.
    static const std::set<std::string, std::less<>> kPorts = [] {
        std::set<std::string, std::less<>> ports;
        const KindBaseResolver bases = library::builtin_kind_bases(
            std::vector<LibraryUse> { { .name = "uml", .range = "*", .alias = "uml" } });
        for (const std::string& id : library::builtin_kind_ids("uml")) {
            if (is_port_kind({ }, "uml:" + id, bases)) {
                ports.insert(id);
            }
        }
        return ports;
    }();
    return kind == "port" || kPorts.contains(kind);
}

std::optional<std::string_view> interface_mark(const Values& style)
{
    const std::string* end = value_of(style, "endArrow");
    if (end && *end == "halfCircle") {
        return "requires";
    }
    if (end && *end == "oval" && is(style, "endFill", "0")) {
        return "provides";
    }
    return std::nullopt;
}

bool has_no_heads(const Values& style)
{
    const std::string* end = value_of(style, "endArrow");
    const std::string* start = value_of(style, "startArrow");
    return end && (end->empty() || *end == "none")
        && (!start || start->empty() || *start == "none");
}

std::optional<Kind> vertex_kind(const Vertex& v, const Page& page)
{
    constexpr double kInterfaceSize = 20;
    if (!page.uml) {
        return std::nullopt;
    }
    const Values& style = *v.style;
    const std::string_view shape = shape_of(v);
    const std::string_view label = js_trim(v.label);
    const auto [keyword, rest] = split_keyword(v.label);
    const bool small = v.width <= 40 && v.height <= 40;
    auto plain
        = [](std::string_view kind) { return Kind { std::string(kind), { }, std::nullopt }; };

    // draw.io's UML shapes say what they are.
    if (shape == "umlActor") {
        return plain("actor");
    }
    // Robustness analysis's stereotyped classes, with their icons.
    if (shape == "umlBoundary") {
        return Kind { "class", { "boundary" }, std::nullopt };
    }
    if (shape == "umlEntity") {
        return Kind { "class", { "entity" }, std::nullopt };
    }
    if (shape == "umlControl") {
        return Kind { "class", { "control" }, std::nullopt };
    }
    // draw.io's ball, socket and ball-in-socket shapes are one interface each, which the lines to
    // them provide or require (interface_line).
    if (is_interface_shape(shape)) {
        return plain("interface");
    }
    if (shape == "endState") {
        return plain("final");
    }
    if (shape == "startState") {
        return plain("initial");
    }
    if (shape == "umlState") {
        return plain("state");
    }
    if (shape == "umlDestroy") {
        if (page.sequence) {
            return std::nullopt; // a lifeline's destruction: part of the interaction
        }
        return plain("terminate");
    }
    if (shape == "sumEllipse") {
        return plain((page.state && !page.activity) || v.outgoing > 0 ? "exitpoint" : "flowfinal");
    }
    if (shape == "mxgraph.uml25.behaviorAction") {
        return plain("callbehavior");
    }
    if (shape == "mxgraph.uml25.action" || shape == "mxgraph.uml25.actionParams") {
        return plain("action");
    }
    if (shape == "mxgraph.uml25.inputPin") {
        return plain(is(style, "flipH", "1") ? "outputpin" : "inputpin");
    }
    if (shape == "mxgraph.infographic.ribbonSimple") {
        const double before = number(style, "notch1", 0), after = number(style, "notch2", 0);
        if (before > 0 && after > 0) {
            return plain("objectnode");
        }
        if (after > 0) {
            return plain("sendsignal");
        }
        if (before > 0) {
            return plain("acceptevent");
        }
        return std::nullopt;
    }
    if (shape == "collate") {
        return plain("accepttime");
    }
    if (shape == "folder") {
        if (keyword && ascii_iequals(*keyword, "profile")) {
            return with_keyword("profile", keyword, rest);
        }
        if (is(style, "folderSymbol", "triangle")) {
            return with_keyword("model", keyword, rest);
        }
        if (page.state && !label.empty() && is(style, "labelInHeader", "1")
            && is(style, "rounded", "1")) {
            return plain("state"); // UML 2.5's state with a name tab
        }
        return with_keyword("package", keyword, rest);
    }
    if (shape == "component" || shape == "module") {
        if (label.empty() && small) {
            return std::nullopt; // the component icon on a box's corner
        }
        return with_keyword("component", keyword, rest);
    }
    if (shape == "cube") {
        if (keyword) {
            if (auto k = keyword_kind(*keyword);
                k && (*k == "device" || *k == "executionenvironment")) {
                return with_keyword(*k, keyword, rest);
            }
        }
        return with_keyword("node", keyword, rest);
    }
    if (shape == "process2") { // draw.io's active class: a box with side bars
        Kind k = with_keyword("class", keyword, rest);
        k.classifiers.insert(k.classifiers.begin(), "active");
        return k;
    }
    if (shape == "note2" || shape == "note") {
        if ((keyword && is_constraint_keyword(*keyword)) || label.starts_with("{")) {
            return with_keyword("constraint", keyword, rest);
        }
        return with_keyword("comment", keyword, rest);
    }

    // Generic shapes, read by what the page draws.
    if (is_ellipse(v, shape) && !has_name(*v.names, "swimlane")) {
        if (label == "H") {
            return plain("shallowhistory");
        }
        if (label == "H*") {
            return plain("deephistory");
        }
        if (label.empty() && small && filled_dark(style)) {
            return plain(v.incoming == 0 ? "initial" : "junction");
        }
        if (label.empty() && small && page.state) {
            return plain("entrypoint");
        }
        // An interface drawn by hand, as draw.io's component templates do: a small circle, or an
        // unpainted one, that lines end at in a ball or a socket, or a circle on a plain line.
        const bool unpainted = is(style, "strokeColor", "none");
        if (page.component && v.width <= kInterfaceSize && v.height <= kInterfaceSize
            && !filled_dark(style) && (v.marked > 0 || (v.plain > 0 && !unpainted))) {
            return plain("interface");
        }
        if (!label.empty() && is(style, "dashed", "1")) {
            return plain("collaboration");
        }
        if (!label.empty() && page.use_case) {
            return plain("usecase");
        }
        return std::nullopt;
    }
    if (has_name(*v.names, "rhombus") && label.empty() && (page.state || page.activity)) {
        return plain(v.incoming > 1 && v.outgoing <= 1 ? "merge" : "decision");
    }
    // A bar: a thin dark rectangle, or draw.io's thick line.
    const bool thin
        = v.width > 0 && v.height > 0 && (v.width >= 4 * v.height || v.height >= 4 * v.width);
    if (label.empty() && thin
        && ((is_rect(v) && filled_dark(style))
            || (shape == "line" && number(style, "strokeWidth", 1) >= 3))) {
        return plain(v.incoming > 1 ? "join" : "fork");
    }
    if (has_name(*v.names, "swimlane")) {
        if (page.activity && is(style, "horizontal", "0")) {
            return plain("partition");
        }
        if (page.state && v.has_children) {
            return plain("state");
        }
        return std::nullopt;
    }
    if (is_rect(v)) {
        if (keyword) { // a stereotyped box: its kind, or a class that keeps the keyword
            if (auto k = keyword_kind(*keyword)) {
                return with_keyword(*k, keyword, rest);
            }
            return with_keyword("class", keyword, rest);
        }
        // A component's port: a small square, which the import reads as one only on a shape's edge.
        if (label.empty() && is_port_square(v, page)) {
            return plain("port");
        }
        if ((font_bits(style) & 4) && label.find(':') != std::string_view::npos && !page.sequence) {
            return plain("object");
        }
        if (is(style, "rounded", "1")) {
            const bool dashed = is(style, "dashed", "1");
            if (page.activity) {
                if (dashed) {
                    return plain(label.empty() ? "interruptible" : "structured");
                }
                return plain(v.has_children ? "activity" : "action");
            }
            if (page.state && !dashed) {
                return plain("state");
            }
        }
    }
    return std::nullopt;
}

namespace {

    /// Reads `rows` into `box` as the interfaces a component lists (see ClassBox), when the
    /// header's `keywords` and the first row say it is one; else leaves `box` as it is.
    bool read_interface_lists(
        ClassBox& box, const std::vector<std::string>& keywords, const std::vector<Row>& rows)
    {
        auto is_component = [](std::string_view k) { return ascii_iequals(k, "component"); };
        if (box.kind.kind != "class" || std::ranges::none_of(keywords, is_component)) {
            return false;
        }
        std::vector<std::string>* list = nullptr;
        bool section = true; // a heading may come next: at the top, or after a divider
        for (const Row& row : rows) {
            const std::string_view text = js_trim(row.text);
            if (row.divider || text.empty()) {
                section = section || row.divider;
                continue;
            }
            if (section && text == kProvidedHeading) {
                list = &box.attributes;
            } else if (section && text == kRequiredHeading) {
                list = &box.methods;
            } else if (list) {
                list->emplace_back(text);
            } else {
                return false; // a class box of members
            }
            section = false;
        }
        if (!list) {
            return false;
        }
        box.kind.kind = "component";
        std::erase_if(box.kind.classifiers, is_component); // the kind says it
        return true;
    }

} // namespace

std::optional<ClassBox> class_box(
    std::string_view header, const std::vector<Row>& rows, int font_style)
{
    const bool divided
        = std::any_of(rows.begin(), rows.end(), [](const Row& r) { return r.divider; });
    // Every leading «keyword» line: draw.io's palette and the exporter write one per classifier.
    std::vector<std::string> keywords;
    std::string_view name = js_trim(header);
    for (std::string_view rest; auto k = keyword_of(name, &rest); name = rest) {
        keywords.emplace_back(*k);
    }
    const bool keyword = !keywords.empty();
    const bool members = std::any_of(rows.begin(), rows.end(), [](const Row& r) {
        return r.text.find_first_of(":(=")
            != std::string::npos; // a typed attribute, an operation, a slot
    });
    if (!divided && !keyword && !members) {
        return std::nullopt; // a list or a kanban column
    }

    ClassBox box;
    box.certain = keyword
        || std::any_of(rows.begin(), rows.end(), [](const Row& r) { return is_member(r.text); });
    const bool underlined = (font_style & 4) != 0;
    box.kind.kind = underlined ? "object" : "class";
    if ((font_style & 2) != 0 && !underlined) {
        box.kind.classifiers.push_back("abstract");
    }
    if (keyword) {
        for (const std::string& k : keywords) {
            if (auto kind = keyword_kind(k); kind && box.kind.kind == "class"
                && (*kind == "enumeration" || *kind == "datatype" || *kind == "signal")) {
                box.kind.kind = std::string(*kind);
            }
            if (keyword_kind(k) != std::string_view(box.kind.kind)) {
                box.kind.classifiers.push_back(k); // the kind draws its own
            }
        }
        box.kind.name = std::string(name);
    }
    if (read_interface_lists(box, keywords, rows)) {
        return box;
    }
    bool below = false;
    for (const Row& row : rows) {
        if (row.divider) {
            below = true;
            continue;
        }
        std::string text(js_trim(row.text));
        if (text.empty()) {
            continue;
        }
        const bool method = divided ? below : text.find('(') != std::string::npos;
        (method ? box.methods : box.attributes).push_back(std::move(text));
    }
    return box;
}

bool is_interface_shape(std::string_view shape)
{
    return shape == "lollipop" || shape == "requiredInterface"
        || shape == "providedRequiredInterface";
}

std::string_view facing(const Values& style)
{
    const std::string* direction = value_of(style, "direction");
    const std::string_view d
        = direction && (*direction == "south" || *direction == "west" || *direction == "north")
        ? std::string_view(*direction)
        : "east";
    const bool across = d == "east" || d == "west";
    if (across && is(style, "flipH", "1")) {
        return d == "east" ? "west" : "east";
    }
    if (!across && is(style, "flipV", "1")) {
        return d == "south" ? "north" : "south";
    }
    return d;
}

std::optional<std::string_view> interface_line(
    std::string_view shape, const Values& style, double toward_x, double toward_y)
{
    if (shape == "lollipop") {
        return "provides";
    }
    if (shape == "requiredInterface") {
        return "requires";
    }
    if (shape != "providedRequiredInterface") {
        return std::nullopt;
    }
    return reads_provides(facing(style), toward_x, toward_y) ? "provides" : "requires";
}

bool reads_provides(std::string_view facing, double toward_x, double toward_y)
{
    // The ball is on the side the shape faces away from: on the left as drawn facing east.
    const double along = facing == "south" ? toward_y
        : facing == "west"                 ? -toward_x
        : facing == "north"                ? -toward_y
                                           : toward_x;
    return along < 0;
}

std::optional<Line> line_kind(const Values& style, std::string_view label, std::string_view source,
    std::string_view target, const Page& page)
{
    if (!page.uml || page.sequence) {
        return std::nullopt;
    }
    const std::string* shape = value_of(style, "shape");
    const auto split = split_keyword(label);
    const auto& keyword = split.first;
    const auto& rest = split.second;
    // A line's «keyword» is its kind's (which the kind draws) or a classifier; the label is the
    // rest.
    auto line = [&](std::string_view kind) {
        Line out { std::string(kind), { }, std::nullopt };
        const bool own = keyword && library::uml_keyword_kind(*keyword, true) == kind;
        if (keyword && !own) {
            out.classifiers.push_back(*keyword);
        }
        if (!rest.empty()) {
            out.label = rest;
        }
        return out;
    };
    if (shape && *shape == "mxgraph.lean_mapping.electronic_info_flow_edge") {
        return line("interrupts");
    }
    const std::string* start_v = value_of(style, "startArrow");
    const std::string* end_v = value_of(style, "endArrow");
    const std::string_view start = start_v ? std::string_view(*start_v) : "none";
    const std::string_view end = end_v ? std::string_view(*end_v) : "classic";
    // An association's ends (diamonds, crosses) say more than its kind; they are read as ends.
    for (std::string_view a : { start, end }) {
        if (a == "diamond" || a == "diamondThin" || a == "sysMLx" || a == "cross") {
            return std::nullopt;
        }
    }
    const bool dashed = is(style, "dashed", "1");
    const bool hollow = is(style, "endFill", "0");
    if (end == "block" && hollow) {
        return line(dashed ? "realizes" : "inherits");
    }
    // A socket or a ball at the end of a line says it requires or provides the interface it ends
    // at; to anything else (the joint of a ball-and-socket drawn as an ellipse) it is the line's
    // look.
    if (const auto mark = interface_mark(style); mark && target == "interface") {
        return line(*mark);
    }
    auto note = [](std::string_view k) { return k == "comment" || k == "constraint"; };
    if (dashed && (end == "none" || end.empty()) && (note(source) || note(target))) {
        return line("annotates");
    }
    if (dashed && (end == "open" || end == "classic" || end == "block")) {
        if (keyword) {
            return line(line_keyword_kind(*keyword).value_or("depends"));
        }
        if (note(source) || note(target)) {
            return line("annotates");
        }
        return line("depends");
    }
    if (!dashed && (end == "open" || end == "classic")) {
        auto object = [](std::string_view k) {
            return k == "objectnode" || k == "inputpin" || k == "outputpin";
        };
        if (page.activity && !source.empty() && !target.empty()) {
            return line(object(source) || object(target) ? "objectflow" : "controlflow");
        }
        if (page.state && !source.empty() && !target.empty()) {
            return line("transition");
        }
    }
    return std::nullopt;
}

} // namespace dd::io::drawio_uml

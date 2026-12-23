#include "drawio_c4.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <utility>

#include "diadraw/base/text.hpp"
#include "diadraw/io/builder.hpp" // plain_text
#include "diadraw/io/drawio.hpp"

namespace dd::io::drawio_c4 {

namespace {

    using drawio::value_of;

    /// `text` lower-cased with its spaces, underscores and dashes left out: draw.io's palette
    /// writes `Software System` and `SystemScopeBoundary`, and people type `software_system`.
    std::string squeezed(std::string_view text)
    {
        std::string out;
        out.reserve(text.size());
        for (char c : text) {
            if (c != ' ' && c != '_' && c != '-') {
                out.push_back(ascii_lower(c));
            }
        }
        return out;
    }

    /// The data's value for `key` as plain, trimmed text, or none when it is empty.
    std::optional<std::string> text_of(const Values& data, std::string_view key)
    {
        const std::string* v = value_of(data, key);
        if (!v) {
            return std::nullopt;
        }
        std::string t = plain_text(*v);
        const std::string_view trimmed = trim(t);
        if (trimmed.empty()) {
            return std::nullopt;
        }
        if (trimmed.size() != t.size()) {
            t = std::string(trimmed);
        }
        return t;
    }

    /// `c4Technology` as the classifier: one, as the PlantUML and Structurizr importers read a C4
    /// technology (`Java, Spring` included).
    std::vector<std::string> technologies_of(const Values& data)
    {
        std::vector<std::string> out;
        if (std::optional<std::string> all = text_of(data, "c4Technology")) {
            out.push_back(std::move(*all));
        }
        return out;
    }

    /// The kind a box's outline says for a data store or a queue (a cylinder, on its side for a
    /// queue), or for a container, a browser or a phone (draw.io's C4 artwork). `fallback`
    /// otherwise.
    Kind outline_kind(const Values& style, Kind fallback, bool container)
    {
        const std::string* shape = value_of(style, "shape");
        if (!shape) {
            return fallback;
        }
        if (*shape == "cylinder3" || *shape == "cylinder" || *shape == "datastore") {
            const std::string* direction = value_of(style, "direction");
            const bool on_side = direction && (*direction == "south" || *direction == "north");
            return { on_side ? "queue" : "database" };
        }
        if (container
            && (*shape == "mxgraph.c4.webBrowserContainer2"
                || *shape == "mxgraph.c4.webBrowserContainer")) {
            return { "browserapp", true };
        }
        if (container
            && (*shape == "mxgraph.c4.mobileDeviceContainer"
                || *shape == "mxgraph.c4.mobileDeviceContainer2")) {
            return { "mobileapp", true };
        }
        return fallback;
    }

    /// A deployment node's count from `c4Instances` (draw.io's palette writes `x3` in the label and
    /// `3` in the data; people type either).
    std::optional<std::string> instances_of(const Values& data)
    {
        if (auto n = text_of(data, "c4Instances")) {
            if (n->size() > 1 && (n->front() == 'x' || n->front() == 'X')) {
                n->erase(0, 1);
            }
            return n;
        }
        return std::nullopt;
    }

    /// draw.io's `c4Type` for a kind the export writes (`Software System`): a built-in kind, or a
    /// c4 library kind without its alias (`node`). Empty for none.
    std::string_view type_name(std::string_view kind)
    {
        static constexpr std::array<std::pair<std::string_view, std::string_view>, 12> kTypes { {
            { "browserapp", "Container" },
            { "component", "Component" },
            { "container", "Container" },
            { "database", "Container" },
            { "environment", "Deployment Environment" },
            { "infrastructure", "Infrastructure Node" },
            { "instance", "Container Instance" },
            { "mobileapp", "Container" },
            { "node", "Deployment Node" },
            { "person", "Person" },
            { "queue", "Container" },
            { "system", "Software System" },
        } };
        for (const auto& [k, name] : kTypes) {
            if (k == kind) {
                return name;
            }
        }
        return { };
    }

    std::string joined(std::span<const std::string> items)
    {
        std::string out;
        for (const auto& item : items) {
            if (!out.empty()) {
                out += ", ";
            }
            out += item;
        }
        return out;
    }

    /// draw.io's `c4Type` and `c4Application` for an element of `kind` (a built-in kind, or a c4
    /// library kind without its alias), drawn round its children or not, external or not, drawn in
    /// `style`. A database or a queue is a `Container` drawn as a cylinder, as the palette draws
    /// it, and says its kind in its type otherwise. The look still speaks on the next import
    /// (vertex_cell). An empty type for a kind that has none.
    std::pair<std::string, std::optional<std::string>> c4_type_of(
        std::string_view kind, bool boundary, bool external, const Values& style)
    {
        std::pair<std::string, std::optional<std::string>> out;
        if (kind == "group") {
            out = { "SystemScopeBoundary", "Enterprise" };
        } else if (boundary && kind == "system") {
            out = { "SystemScopeBoundary", "Software System" };
        } else if (boundary && kind == "container") {
            out = { "ContainerScopeBoundary", "Container" };
        } else if ((kind == "database" || kind == "queue")
            && outline_kind(style, { "container" }, true).kind != kind) {
            out.first = kind == "database" ? "Database" : "Queue";
        } else {
            out.first = std::string(type_name(kind));
        }
        // The reader takes `External` before any type; a grey fill says it already.
        if (!out.first.empty() && external && !is_external_fill(style)) {
            out.first = "External " + out.first;
        }
        return out;
    }

} // namespace

bool is_external_fill(const Values& style)
{
    const std::string* fill = value_of(style, "fillColor");
    return fill && (ascii_iequals(*fill, "#6C6477") || ascii_iequals(*fill, "#8C8496"));
}

bool is_template(std::string_view label, const Values& data, std::span<const std::string_view> keys)
{
    // The palette's templates are short: a longer label is the cell's own, which also bounds the
    // searches below.
    static constexpr std::size_t kLongest = 4096;
    if (label.size() > 4 * kLongest) {
        return false;
    }
    const std::string html = plain_text(label);
    if (html.size() > kLongest) {
        return false;
    }
    auto is_read = [&](std::string_view key) { return std::ranges::find(keys, key) != keys.end(); };
    // A node's count may follow an `x` of its own (`x%c4Instances%`, `x3`): the `x` goes with it.
    auto drop_x = [](std::string& text) {
        if (!text.empty() && text.back() == 'x'
            && (text.size() == 1 || !is_ascii_word(text[text.size() - 2]))) {
            text.pop_back();
        }
    };
    // The placeholders of what the model reads first (a count of `4` is no part of `%c4Name%`); any
    // other placeholder (`%c4Owner%`, or `%c4Instances%` on a container) is text of the cell's own.
    std::string text;
    text.reserve(html.size());
    bool spoken = false;
    for (std::size_t i = 0; i < html.size();) {
        if (html[i] == '%') {
            const std::size_t close = html.find('%', i + 1);
            const std::string_view key = close == std::string::npos
                ? std::string_view { }
                : std::string_view(html).substr(i + 1, close - i - 1);
            if (!key.empty() && is_read(key)) {
                if (key == "c4Instances") {
                    drop_x(text);
                }
                text.push_back(' ');
                spoken = true;
                i = close + 1;
                continue;
            }
        }
        text.push_back(html[i++]);
    }
    // Then what the data says, which a label may also spell out (`[Deployment Node: Ubuntu]`):
    // longest first, so a name is taken whole before a type inside it, each as a whole word.
    std::vector<std::pair<std::string_view, std::string_view>> said; // key, value
    for (const auto& [k, v] : data) {
        if (is_read(k) && !trim(v).empty()) {
            said.emplace_back(k, trim(v));
        }
    }
    std::ranges::sort(said, std::greater<> { }, [](const auto& kv) { return kv.second.size(); });
    std::string next;
    for (const auto& [key, value] : said) {
        next.clear();
        next.reserve(text.size());
        std::size_t from = 0;
        for (std::size_t at = text.find(value); at != std::string::npos;
            at = text.find(value, at)) {
            const std::size_t end = at + value.size();
            const bool whole
                = (at == 0 || !is_ascii_word(text[at - 1]) || !is_ascii_word(value.front())
                      || (key == "c4Instances" && text[at - 1] == 'x'
                          && (at == 1 || !is_ascii_word(text[at - 2]))))
                && (end == text.size() || !is_ascii_word(text[end])
                    || !is_ascii_word(value.back()));
            if (!whole) {
                ++at;
                continue;
            }
            next.append(text, from, at - from);
            if (key == "c4Instances") {
                drop_x(next);
            }
            next.push_back(' ');
            spoken = true;
            from = at = end;
        }
        next.append(text, from, std::string::npos);
        text.swap(next);
    }
    // What is left is space and the palette's brackets round the type; a label of nothing else
    // (cleared, or only space) says nothing of its own either.
    bool bare = true;
    for (std::size_t i = 0; i < text.size();) {
        std::size_t space = 0;
        if (is_js_space(text, i, &space)) {
            i += space;
            continue;
        }
        if (text[i] != '[' && text[i] != ']' && text[i] != ':') {
            return false;
        }
        bare = false;
        ++i;
    }
    return spoken || bare;
}

std::optional<Element> vertex_element(const std::vector<std::string>& names, const Values& style,
    const Values& data, std::string_view label)
{
    const std::string* type = value_of(data, "c4Type");
    if (!type) {
        return std::nullopt;
    }
    // draw.io's diagram titles are text cells (one of them says it is a ContainerScopeBoundary).
    if (std::find(names.begin(), names.end(), "text") != names.end()) {
        return std::nullopt;
    }
    std::string t = squeezed(*type);
    Element e;
    if (t.starts_with("external")) {
        e.external = true;
        t.erase(0, 8);
    }
    e.external = e.external || is_external_fill(style);
    if (t == "person") {
        e.kind = { "person" };
    } else if (t == "softwaresystem" || t == "system") {
        e.kind = outline_kind(style, { "system" }, false);
    } else if (t == "container") {
        e.kind = outline_kind(style, { "container" }, true);
    } else if (t == "component") {
        e.kind = outline_kind(style, { "component" }, false);
    } else if (t == "database" || t == "datacontainer") {
        e.kind = { "database" };
    } else if (t == "queue" || t == "messagebuscontainer") {
        e.kind = { "queue" };
    } else if (t == "systemscopeboundary" || t == "containerscopeboundary" || t == "boundary") {
        // A boundary is the system or the container it outlines; draw.io's palette says which in
        // `c4Application` (an enterprise or anything else is a group).
        const std::optional<std::string> what = text_of(data, "c4Application");
        const std::string a = what          ? squeezed(*what)
            : t == "containerscopeboundary" ? "container"
                                            : "softwaresystem";
        e.kind = a == "container"                    ? Kind { "container" }
            : a == "softwaresystem" || a == "system" ? Kind { "system" }
                                                     : Kind { "group" };
        e.boundary = true;
    } else if (t == "deploymentnode" || t == "node") {
        e.kind = { "node", true };
        e.boundary = true;
        e.instances = instances_of(data);
    } else if (t == "infrastructurenode") {
        e.kind = { "infrastructure", true };
    } else if (t == "containerinstance") {
        e.kind = outline_kind(style, { "container" }, true);
        e.instance = true;
    } else if (t == "softwaresysteminstance" || t == "systeminstance") {
        e.kind = outline_kind(style, { "system" }, false);
        e.instance = true;
    } else if (t == "deploymentenvironment" || t == "environment") {
        e.kind = { "environment", true };
        e.boundary = true;
    } else {
        return std::nullopt;
    }
    e.name = text_of(data, "c4Name");
    e.technologies = technologies_of(data);
    e.description = text_of(data, "c4Description");
    e.reads.assign({ "c4Description", "c4Name", "c4Technology", "c4Type" });
    if (e.kind.kind == "node") {
        e.reads.push_back("c4Instances");
    }
    const bool scope
        = t == "systemscopeboundary" || t == "containerscopeboundary" || t == "boundary";
    // A system's or a container's boundary says its application by its kind. An enterprise's
    // group keeps `c4Application` as data, which no kind says, though its label shows it too.
    if (scope && e.kind.kind != "group") {
        e.reads.push_back("c4Application");
    }
    if (scope && e.kind.kind == "group") {
        std::vector<std::string_view> shown = e.reads;
        shown.push_back("c4Application");
        e.templated = is_template(label, data, shown);
    } else {
        e.templated = is_template(label, data, e.reads);
    }
    return e;
}

std::optional<Line> line_of(const Values& data, std::string_view label)
{
    const std::string* type = value_of(data, "c4Type");
    static constexpr std::array<std::string_view, 3> kReads { "c4Description", "c4Technology",
        "c4Type" };
    if (!type || squeezed(*type) != "relationship" || !is_template(label, data, kReads)) {
        return std::nullopt;
    }
    return Line { text_of(data, "c4Description"), technologies_of(data),
        { kReads.begin(), kReads.end() } };
}

std::vector<int> enclosing(std::span<const PageBox> boxes)
{
    std::vector<int> out(boxes.size(), -1);
    auto area = [&](std::size_t k) { return boxes[k].box.area(); };
    // A box of no finite size (`width="Infinity"` in a broken file) holds nothing and is in
    // nothing: its area would not order, and two such boundaries would hold each other.
    auto finite = [&](std::size_t k) {
        const Box& b = boxes[k].box;
        return std::isfinite(b.x) && std::isfinite(b.y) && std::isfinite(b.width)
            && std::isfinite(b.height) && std::isfinite(area(k));
    };
    // Only a boundary holds, so the inner loop runs over the boundaries, smallest first (stable, so
    // of two of one size the first written): the first that holds a box is its smallest.
    std::vector<std::size_t> bounds;
    for (std::size_t j = 0; j < boxes.size(); ++j) {
        if (boxes[j].boundary && finite(j)) {
            bounds.push_back(j);
        }
    }
    if (bounds.empty()) {
        return out;
    }
    std::ranges::stable_sort(bounds, { }, area);
    for (std::size_t i = 0; i < boxes.size(); ++i) {
        if (!finite(i)) {
            continue;
        }
        for (const std::size_t j : bounds) {
            if (i == j || !boxes[i].box.within(boxes[j].box)) {
                continue;
            }
            // A holder is strictly larger, so no two boundaries hold each other.
            if (boxes[i].boundary && !(area(j) > area(i))) {
                continue;
            }
            out[i] = static_cast<int>(j);
            break;
        }
    }
    return out;
}

std::optional<Cell> vertex_cell(std::string_view kind, bool boundary, bool external,
    const Values& style, const std::string& name, std::span<const std::string> classifiers,
    const std::optional<std::string>& description, const std::optional<std::string>& instances)
{
    // draw.io's palette labels.
    static constexpr std::string_view kPlain
        = "<font style=\"font-size: "
          "16px\"><b>%c4Name%</b></font><div>[%c4Type%]</div><br><div><font "
          "style=\"font-size: 11px\"><font color=\"#cccccc\">%c4Description%</font></div>";
    static constexpr std::string_view kTechnology
        = "<font style=\"font-size: 16px\"><b>%c4Name%</b></font><div>[%c4Type%: "
          "%c4Technology%]</div><br><div><font "
          "style=\"font-size: 11px\"><font color=\"#E6E6E6\">%c4Description%</font></div>";
    static constexpr std::string_view kBoundary
        = "<font style=\"font-size: 16px\"><b><div style=\"text-align: "
          "left\">%c4Name%</div></b></font><div "
          "style=\"text-align: left\">[%c4Application%]</div>";
    static constexpr std::string_view kNode
        = "<b>%c4Name%</b><div>[%c4Type%: %c4Technology%]</div>";
    const std::string technology = joined(classifiers);
    Cell cell;
    cell.data.emplace_back("placeholders", "1");
    cell.data.emplace_back("c4Name", name);
    auto [type, application] = c4_type_of(kind, boundary, external, style);
    if (type.empty()) {
        return std::nullopt;
    }
    cell.data.emplace_back("c4Type", std::move(type));
    if (application) {
        cell.label = kBoundary;
        cell.data.emplace_back("c4Application", std::move(*application));
        return cell;
    }
    // Only a deployment node reads a count back (Element::reads).
    const bool counted = kind == "node" && instances;
    if (kind == "node" || kind == "infrastructure" || kind == "environment") {
        cell.label = kNode;
        if (counted) {
            cell.label += "<div>x%c4Instances%</div>";
        }
    } else {
        cell.label = kind == "person" || kind == "system" ? kPlain : kTechnology;
    }
    if (cell.label.find("%c4Technology%") != std::string::npos || !technology.empty()) {
        cell.data.emplace_back("c4Technology", technology);
    }
    cell.data.emplace_back("c4Description", description.value_or(""));
    if (counted) {
        cell.data.emplace_back("c4Instances", *instances);
    }
    return cell;
}

std::optional<Kept> kept_change(std::string_view kind, bool library, bool boundary, bool external,
    const std::vector<std::string>& names, const Values& style, const Values& data)
{
    auto reads_as_it = [&](const Element& read) {
        const bool same_kind = read.kind.library == library && read.kind.kind == kind;
        const bool same_instance = read.instance && library && kind == "instance";
        return (same_kind || same_instance) && read.external == external;
    };
    // Data that was never a C4 element's (a diagram title, a type this does not read) goes as it
    // came, and so does data that still reads as this element.
    const std::optional<Element> read = vertex_element(names, style, data, { });
    if (!read || reads_as_it(*read)) {
        return std::nullopt;
    }
    auto [type, application] = c4_type_of(kind, boundary, external, style);
    if (type.empty()) {
        return Kept { }; // no C4 kind now: the cell is no longer C4's
    }
    // A group keeps an application of its own (`Division`) that still reads as a group.
    if (kind == "group" && read->kind.kind == "group") {
        if (const std::string* own = value_of(data, "c4Application")) {
            application = *own;
        }
    }
    return Kept { std::move(type), std::move(application) };
}

Cell line_cell(const std::optional<std::string>& label, std::span<const std::string> classifiers)
{
    Cell cell;
    cell.data.emplace_back("placeholders", "1");
    cell.data.emplace_back("c4Type", "Relationship");
    cell.data.emplace_back("c4Description", label.value_or(""));
    cell.label = "<div style=\"text-align: left\"><div style=\"text-align: "
                 "center\"><b>%c4Description%</b></div>";
    if (!classifiers.empty()) {
        cell.data.emplace_back("c4Technology", joined(classifiers));
        cell.label += "<div style=\"text-align: center\">[%c4Technology%]</div>";
    }
    cell.label += "</div>";
    return cell;
}

bool is_palette_style(std::string_view style)
{
    for (std::size_t at = style.find("metaEdit=1"); at != std::string_view::npos;
        at = style.find("metaEdit=1", at + 1)) {
        if ((at == 0 || style[at - 1] == ';')
            && (at + 10 == style.size() || style[at + 10] == ';')) {
            return true;
        }
    }
    return false;
}

} // namespace dd::io::drawio_c4

namespace dd::io {

bool from_c4_palette(const Properties& properties, bool c4_library_kind)
{
    if (properties.find("c4Type")) {
        return false;
    }
    const std::string* style = properties.find("drawio.style");
    // A swimlane (a flowchart's lane, read as a group) is no enterprise.
    if (style
        && (style->starts_with("swimlane") || style->find(";swimlane") != std::string::npos)) {
        return false;
    }
    return c4_library_kind || (style && drawio_c4::is_palette_style(*style));
}

} // namespace dd::io

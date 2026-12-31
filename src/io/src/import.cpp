// Port of the dispatch in packages/import/src/index.ts.

#include "diadraw/io/import.hpp"

#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/js_regex.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/syntax.hpp"
#include "diadraw/io/plantuml.hpp"
#include "diadraw/io/xml.hpp"
#include "mermaid/mermaid.hpp"

namespace dd::io {

namespace {

    /// The start tag of an XML document's root element, past its declaration, comments and doctype;
    /// "" when there is none. A doctype with an internal subset (`[<!ENTITY …>]`) is not read.
    std::string_view root_tag(std::string_view text)
    {
        std::size_t at = 0;
        while ((at = text.find('<', at)) != std::string_view::npos) {
            const std::string_view rest = text.substr(at);
            std::string_view close = ">";
            if (rest.starts_with("<?")) {
                close = "?>";
            } else if (rest.starts_with("<!--")) {
                close = "-->";
            } else if (!rest.starts_with("<!")) {
                return rest.substr(0, rest.find('>'));
            }
            const auto end = text.find(close, at);
            if (end == std::string_view::npos) {
                return { };
            }
            at = end + close.size();
        }
        return { };
    }

    /// The namespace the root's start tag (as root_tag gives it, without its `>`) binds for the
    /// root's own prefix (`xmlns`, or `xmlns:prefix`); "" when it binds none.
    std::string tag_namespace(std::string_view tag)
    {
        if (tag.empty()) {
            return { };
        }
        const auto doc = parse_xml(std::string(tag) + ">");
        if (doc->children.empty()) {
            return { };
        }
        const XmlNode& root = *doc->children.front();
        const auto colon = root.name.find(':');
        const std::string* ns
            = root.attr(colon == std::string::npos ? std::string("xmlns")
                                                   : "xmlns:" + root.name.substr(0, colon));
        return ns ? *ns : std::string();
    }

    /// Whether the namespace is DMN's, 1.1 (`…/DMN/20151101/dmn.xsd`) to 1.5
    /// (`…/DMN/20230324/MODEL/`).
    bool is_dmn_namespace(std::string_view ns)
    {
        constexpr std::string_view kSpec = "spec/DMN/20";
        for (auto at = ns.find(kSpec); at != std::string_view::npos; at = ns.find(kSpec, at + 1)) {
            const std::string_view rest = ns.substr(at + kSpec.size());
            if (rest.size() >= 6
                && std::ranges::all_of(
                    rest.substr(0, 6), [](char c) { return c >= '0' && c <= '9'; })
                && (rest.substr(6).starts_with("/MODEL")
                    || rest.substr(6).starts_with("/dmn.xsd"))) {
                return true;
            }
        }
        return false;
    }

} // namespace

std::optional<Format> detect_format(std::string_view file_name, std::string_view text_view)
{
    std::string name(file_name);
    for (auto& c : name) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    // Each pattern is compiled the first time the checks reach it.
    auto ends_with_any = [&](std::initializer_list<std::string_view> suffixes) {
        return std::ranges::any_of(suffixes, [&](std::string_view s) { return name.ends_with(s); });
    };
    if (ends_with_any({ ".mmd", ".mermaid" })) {
        return Format::Mermaid;
    }
    if (ends_with_any({ ".puml", ".plantuml", ".pu", ".iuml" })) {
        return Format::PlantUml;
    }
    if (name.ends_with(".dsl")) {
        return Format::Structurizr;
    }
    static const js::Regex kBpmnName("\\.bpmn(2|20)?(\\.xml)?$");
    if (kBpmnName.test(name)) {
        return Format::Bpmn;
    }
    static const js::Regex kDmnName("\\.dmn(1[1-5])?(\\.xml)?$");
    if (kDmnName.test(name)) {
        return Format::Dmn;
    }
    static const js::Regex kCmmnName("\\.cmmn(11)?(\\.xml)?$");
    if (kCmmnName.test(name)) {
        return Format::Cmmn;
    }
    // Structurizr workspace JSON.
    if (name.ends_with(".json")) {
        static const js::Regex kModelKey("\"model\"\\s*:");
        static const js::Regex kWorkspaceKey("\"(softwareSystems|people|views)\"\\s*:");
        if (kModelKey.test(text_view) && kWorkspaceKey.test(text_view)) {
            return Format::Structurizr;
        }
    }
    if (ends_with_any(
            { ".drawio", ".dio", ".drawio.xml", ".drawio.svg", ".drawio.png", ".vsdx" })) {
        return Format::Drawio;
    }
    std::string_view head = js_trim(text_view);
    head = text_view.substr(static_cast<std::size_t>(head.data() - text_view.data()));
    if (!head.empty() && head.front() == '<') {
        // DMN and CMMN by the root element's own namespace first: a file may name the others' (a
        // CMMN decision task imports a DMN model, a DMN file a BPMN process, a root binds a prefix
        // to another standard), which the checks below look for anywhere.
        const std::string ns = tag_namespace(root_tag(text_view));
        if (is_dmn_namespace(ns)) {
            return Format::Dmn;
        }
        if (ns.find("spec/CMMN/20151109/MODEL") != std::string_view::npos) {
            return Format::Cmmn;
        }
        // `<mxfile` first: a compressed file starts with it and holds no `mxGraphModel` to scan
        // for.
        if (text_view.find("<mxfile") != std::string_view::npos
            || text_view.find("mxGraphModel") != std::string_view::npos) {
            return Format::Drawio;
        }
        if (text_view.find("spec/BPMN/20100524/MODEL") != std::string_view::npos) {
            return Format::Bpmn;
        }
        return std::nullopt;
    }
    if (head.rfind("@startuml", 0) == 0) {
        return Format::PlantUml;
    }
    // /^\s*workspace\b/m and /^\s*(flowchart|graph)\b/m. The blanks stop at a line break: the
    // same matches, since the last break of a longer run is itself a line start, but linear on a
    // run of blank lines, where \s* would rescan the run from every line.
    static const js::Regex structurizr(R"(^[^\S\n\r\u2028\u2029]*workspace\b)", "m");
    static const js::Regex mermaid(R"(^[^\S\n\r\u2028\u2029]*(flowchart|graph)\b)", "m");
    if (structurizr.test(text_view)) {
        return Format::Structurizr;
    }
    if (mermaid.test(text_view)) {
        return Format::Mermaid;
    }
    // Another Mermaid header on the first line that says anything: only the words no other text
    // starts with (`sequenceDiagram`, `C4Context`, `xychart-beta`, `gantt`), not `pie` or `info`.
    if (auto type = mermaid::header_type(text_view)) {
        const bool distinctive
            = std::ranges::any_of(*type,
                  [](char c) { return std::isupper(static_cast<unsigned char>(c)) || c == '-'; })
            || *type == "gantt" || *type == "mindmap" || *type == "zenuml";
        if (distinctive) {
            return Format::Mermaid;
        }
    }
    return std::nullopt;
}

namespace {

    /// How many blocks surround the deepest item in the text of an imported `model`: the elements
    /// and groups that hold it, or its scenario and the frames in it, and the `model` block. An
    /// element that holds nothing is printed without a block of its own.
    std::size_t nesting(const Model& model)
    {
        std::unordered_map<std::string_view, std::size_t> group_depth;
        std::vector<const Group*> groups;
        for (const auto& first : model.groups) {
            for (const Group* g = &first; g && !group_depth.contains(g->id);
                g = g->parent ? model.groups.find(*g->parent) : nullptr) {
                groups.push_back(g);
            }
            for (; !groups.empty(); groups.pop_back()) {
                const Group& g = *groups.back();
                const auto outer = g.parent ? group_depth.find(*g.parent) : group_depth.end();
                group_depth[g.id] = 1 + (outer == group_depth.end() ? 0 : outer->second);
            }
        }
        std::size_t deepest = 0;
        std::unordered_map<std::string_view, std::size_t> element_depth;
        std::vector<const Element*> elements;
        for (const auto& first : model.elements) {
            for (const Element* e = &first; e && !element_depth.contains(e->id);
                e = e->parent ? model.elements.find(*e->parent) : nullptr) {
                elements.push_back(e);
            }
            for (; !elements.empty(); elements.pop_back()) {
                const Element& e = *elements.back();
                const auto outer = e.parent ? element_depth.find(*e.parent) : element_depth.end();
                const auto group = e.group ? group_depth.find(*e.group) : group_depth.end();
                const std::size_t depth = 1 + (outer == element_depth.end() ? 0 : outer->second)
                    + (group == group_depth.end() ? 0 : group->second);
                element_depth[e.id] = depth;
                deepest = std::max(deepest, depth); // the parents above it, and `model`
            }
        }
        std::vector<std::pair<const std::vector<SequenceItem>*, std::size_t>> steps;
        for (const auto& scenario : model.scenarios) {
            steps.emplace_back(&scenario.steps, 1);
        }
        while (!steps.empty()) {
            const auto [items, depth] = steps.back();
            steps.pop_back();
            deepest = std::max(deepest, depth + 1); // and `model`
            for (const auto& item : *items) {
                if (const auto* frame = std::get_if<SequenceFrame>(&item)) {
                    for (const auto& section : frame->sections) {
                        steps.emplace_back(&section.items, depth + 1);
                    }
                } else if (const auto* coregion = std::get_if<SequenceCoregion>(&item)) {
                    steps.emplace_back(&coregion->items, depth + 1);
                }
            }
        }
        return deepest;
    }

    /// Reads the file with the importer of its format.
    Result<ImportResult> import_as(
        std::string_view data, Format format, const ImportOptions& options)
    {
        switch (format) {
        case Format::Mermaid:
            return import_mermaid(data);
        case Format::Drawio:
            return import_drawio(data, options.drawio);
        case Format::Bpmn:
            return import_bpmn(data, options.bpmn);
        case Format::Dmn:
            return import_dmn(data, options.keep_geometry);
        case Format::Cmmn:
            return import_cmmn(data, options.keep_geometry);
        case Format::PlantUml:
            try {
                std::optional<std::string> file_name = options.file_name;
                return import_plantuml(data, { file_name, options.resolve });
            } catch (const std::exception& e) {
                return fail(std::string("PlantUML import failed: ") + e.what());
            }
        case Format::Structurizr:
            return import_structurizr(
                data, { options.keep_geometry, options.file_name, options.resolve });
        default:
            return fail("Importing this format is not available in the C++ core yet");
        }
    }

} // namespace

Result<ImportResult> import_diagram(
    std::string_view data, Format format, const ImportOptions& options)
{
    auto imported = import_as(data, format, options);
    // Its text could not be read back, and what prints and draws a model follows its nesting.
    if (imported && nesting(imported->model) > dsl::kMaxNesting) {
        return fail("The diagram nests its blocks more than " + std::to_string(dsl::kMaxNesting)
            + " levels deep, more than DiaDraw text can");
    }
    return imported;
}

} // namespace dd::io

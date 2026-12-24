#pragma once

// The small, forgiving XML reader of packages/import/src/drawio.ts (`parseXml`): elements,
// attributes and text, nothing else. Malformed markup is skipped, never fatal. The importers that
// share it (draw.io, BPMN) depend on its exact behaviour, so it is a port, not a general parser.

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dd::io {

struct XmlNode {
    std::string name;
    /// In document order; a repeated attribute keeps its first place and takes the last value.
    std::vector<std::pair<std::string, std::string>> attrs;
    std::vector<std::unique_ptr<XmlNode>> children;
    std::string text;

    [[nodiscard]] const std::string* attr(std::string_view key) const
    {
        for (const auto& [k, v] : attrs) {
            if (k == key) {
                return &v;
            }
        }
        return nullptr;
    }
    /// First child element with this name, or nullptr.
    [[nodiscard]] const XmlNode* child(std::string_view child_name) const
    {
        for (const auto& c : children) {
            if (c->name == child_name) {
                return c.get();
            }
        }
        return nullptr;
    }
    /// The attribute, or `fallback` when it is missing.
    [[nodiscard]] std::string attr_or(std::string_view key, std::string_view fallback = { }) const
    {
        const std::string* v = attr(key);
        return v ? *v : std::string(fallback);
    }
    /// Whether the attribute is there and equals `value`.
    [[nodiscard]] bool attr_is(std::string_view key, std::string_view value) const
    {
        const std::string* v = attr(key);
        return v && *v == value;
    }
    /// Child elements whose local name (the name without its namespace prefix) is `local`.
    [[nodiscard]] std::vector<const XmlNode*> local_children(std::string_view local) const;
    /// The first child element whose local name is `local`, or nullptr.
    [[nodiscard]] const XmlNode* local_child(std::string_view local) const;
    /// The element's text and its descendants', joined in document order.
    [[nodiscard]] std::string text_content() const;
};

/// The local part of a qualified name: `bpmn:task` → `task`.
[[nodiscard]] std::string_view local_name(std::string_view name);

/// `n->text_content()`, or "" for no node.
[[nodiscard]] inline std::string text_of(const XmlNode* n)
{
    return n ? n->text_content() : std::string();
}

/// Parses XML into a `#document` root node.
std::unique_ptr<XmlNode> parse_xml(std::string_view xml);

/// Calls `f` on the node and every descendant, parents first.
template <class F> void walk_xml(const XmlNode& node, F&& f)
{
    f(node);
    for (const auto& c : node.children) {
        walk_xml(*c, f);
    }
}

} // namespace dd::io

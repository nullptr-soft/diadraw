// The themes: the built-in ones, a document's own laid over one, and the tag looks they give.

#include "diadraw/render/svg.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/color.hpp"
#include "diadraw/base/text.hpp"

namespace dd {

namespace {

    /// A NodeStyle's colours as constants.
    struct NodeStyleView {
        std::string_view fill, stroke, text;
        /// The three colours as a style of a node.
        [[nodiscard]] NodeStyle node() const
        {
            return { std::string(fill), std::string(stroke), std::string(text) };
        }
    };

    /// A built-in theme's rules from its colour table: `default` is `style *`, `note` the note
    /// decorations', the others a kind's; then the external tag's, and every relationship's.
    std::vector<StyleRule> theme_rules(const std::vector<std::pair<std::string, NodeStyle>>& nodes,
        const NodeStyle& external, const std::string& edge, const std::string& edge_text)
    {
        auto look = [](const NodeStyle& n) {
            Style s;
            s.set("fill", n.fill);
            s.set("stroke", n.stroke);
            s.set("fontColor", n.text);
            return s;
        };
        std::vector<StyleRule> out;
        for (const auto& [kind, n] : nodes) {
            out.push_back({ StyleTarget::Elements,
                kind == "default" ? std::nullopt : std::optional<std::string>(kind), std::nullopt,
                look(n) });
        }
        out.push_back(
            { StyleTarget::Elements, std::nullopt, std::string("external"), look(external) });
        Style line;
        line.set("stroke", edge);
        line.set("fontColor", edge_text);
        out.push_back({ StyleTarget::Relationships, std::nullopt, std::nullopt, std::move(line) });
        return out;
    }

    /// The looks every built-in theme gives the colour tags (`tag "blue"`), for elements and for
    /// lines: a light fill, a stronger line and dark text on a light theme, the other way round on
    /// a dark one. Each is fill, stroke and text; a line takes the stroke and the text.
    struct TagColour {
        std::string_view tag;
        NodeStyleView light;
        NodeStyleView dark;
    };
    constexpr std::array<TagColour, 9> kTagColours { {
        { "grey", { "#e5e7eb", "#374151", "#111827" }, { "#374151", "#d1d5db", "#f3f4f6" } },
        { "red", { "#fee2e2", "#dc2626", "#7f1d1d" }, { "#7f1d1d", "#f87171", "#fee2e2" } },
        { "orange", { "#ffedd5", "#ea580c", "#7c2d12" }, { "#7c2d12", "#fb923c", "#ffedd5" } },
        { "yellow", { "#fef9c3", "#ca8a04", "#713f12" }, { "#713f12", "#facc15", "#fef9c3" } },
        { "green", { "#dcfce7", "#16a34a", "#14532d" }, { "#14532d", "#4ade80", "#dcfce7" } },
        { "teal", { "#ccfbf1", "#0d9488", "#134e4a" }, { "#134e4a", "#2dd4bf", "#ccfbf1" } },
        { "blue", { "#dbeafe", "#2563eb", "#1e3a8a" }, { "#1e3a8a", "#60a5fa", "#dbeafe" } },
        { "purple", { "#f3e8ff", "#9333ea", "#581c87" }, { "#581c87", "#c084fc", "#f3e8ff" } },
        { "pink", { "#fce7f3", "#db2777", "#831843" }, { "#831843", "#f472b6", "#fce7f3" } },
    } };

    /// Whether a theme's background is dark (a colour darker than mid-grey), so its colour tags
    /// take the dark shades.
    bool is_dark(std::string_view background)
    {
        // Only a background known to be dark takes the dark shades.
        const auto rgb = color_rgb(background);
        if (!rgb) {
            return false;
        }
        const auto r = (*rgb >> 16) & 0xFFU, g = (*rgb >> 8) & 0xFFU, b = *rgb & 0xFFU;
        return 299 * r + 587 * g + 114 * b < 128U * 1000;
    }

    /// Adds the colour tags' rules to a built-in theme, after its own (see kTagColours).
    void add_tag_colours(Theme& t, bool dark)
    {
        for (const auto& colour : kTagColours) {
            const NodeStyle n = (dark ? colour.dark : colour.light).node();
            Style element;
            element.set("fill", n.fill);
            element.set("stroke", n.stroke);
            element.set("fontColor", n.text);
            t.rules.push_back({ StyleTarget::Elements, std::nullopt, std::string(colour.tag),
                std::move(element) });
            Style line;
            line.set("stroke", n.stroke);
            line.set("fontColor", n.text);
            t.rules.push_back({ StyleTarget::Relationships, std::nullopt, std::string(colour.tag),
                std::move(line) });
        }
    }

    /// The default theme's element and line colours, which finish_theme gives a theme whose rules
    /// leave one out. Plain elements are neutral slate, so a diagram's colour comes from its kinds
    /// and tags rather than from every box.
    constexpr NodeStyleView kDefaultBase { "#f1f5f9", "#64748b", "#0f172a" };
    constexpr std::string_view kDefaultEdge = "#475569";
    constexpr std::string_view kDefaultEdgeText = "#334155";

} // namespace

const Theme& default_theme()
{
    static const Theme theme = [] {
        Theme t;
        t.name = "default";
        t.background = "#ffffff";
        t.font_family = "Inter, system-ui, -apple-system, Segoe UI, sans-serif";
        t.font_size = 13;
        t.small_font_size = 11;
        const std::string edge(kDefaultEdge);
        const std::string edge_text(kDefaultEdgeText);
        t.boundary = "#94a3b8";
        t.boundary_text = "#475569";
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", kDefaultBase.node() },
            { "person", { "#1e3a8a", "#1e3a8a", "#ffffff" } },
            { "system", { "#1d4ed8", "#1e40af", "#ffffff" } },
            { "container", { "#3b82f6", "#2563eb", "#ffffff" } },
            { "component", { "#93c5fd", "#3b82f6", "#0f172a" } },
            { "database", { "#3b82f6", "#2563eb", "#ffffff" } },
            { "queue", { "#3b82f6", "#2563eb", "#ffffff" } },
            { "start", { "#dcfce7", "#16a34a", "#14532d" } },
            { "end", { "#fee2e2", "#dc2626", "#7f1d1d" } },
            { "decision", { "#fef9c3", "#ca8a04", "#422006" } },
            { "note", { "#fefce8", "#a16207", "#422006" } },
        };
        t.rules = theme_rules(nodes, { "#94a3b8", "#64748b", "#ffffff" }, edge, edge_text);
        add_tag_colours(t, false);
        finish_theme(t);
        return t;
    }();
    return theme;
}

namespace {

    /// The built-in dark theme.
    Theme dark_theme()
    {
        Theme t = default_theme();
        t.name = "dark";
        t.background = "#0f172a";
        const std::string edge = "#94a3b8";
        const std::string edge_text = "#cbd5e1";
        t.boundary = "#64748b";
        t.boundary_text = "#94a3b8";
        t.surface = "#1e293b";
        t.divider_fill = "#334155";
        t.label_text = "#e2e8f0";
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", { "#1e293b", "#94a3b8", "#e2e8f0" } },
            { "person", { "#1e40af", "#60a5fa", "#ffffff" } },
            { "system", { "#1d4ed8", "#60a5fa", "#ffffff" } },
            { "container", { "#2563eb", "#93c5fd", "#ffffff" } },
            { "component", { "#1e3a8a", "#93c5fd", "#e0f2fe" } },
            { "database", { "#2563eb", "#93c5fd", "#ffffff" } },
            { "queue", { "#2563eb", "#93c5fd", "#ffffff" } },
            { "start", { "#14532d", "#4ade80", "#dcfce7" } },
            { "end", { "#7f1d1d", "#f87171", "#fee2e2" } },
            { "decision", { "#713f12", "#facc15", "#fef9c3" } },
            { "note", { "#422006", "#ca8a04", "#fef3c7" } },
        };
        t.rules = theme_rules(nodes, { "#334155", "#64748b", "#e2e8f0" }, edge, edge_text);
        return t;
    }

    /// Black on white with grey fills, for print and for documents that bring their own colours.
    Theme mono_theme()
    {
        Theme t = default_theme();
        t.name = "mono";
        const std::string edge = "#333333";
        const std::string edge_text = "#333333";
        t.boundary = "#888888";
        t.boundary_text = "#555555";
        t.label_text = "#111111";
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", { "#ffffff", "#333333", "#111111" } },
            { "person", { "#e5e5e5", "#333333", "#111111" } },
            { "system", { "#d4d4d4", "#333333", "#111111" } },
            { "container", { "#e5e5e5", "#333333", "#111111" } },
            { "component", { "#f5f5f5", "#333333", "#111111" } },
            { "database", { "#e5e5e5", "#333333", "#111111" } },
            { "queue", { "#e5e5e5", "#333333", "#111111" } },
            { "start", { "#ffffff", "#333333", "#111111" } },
            { "end", { "#d4d4d4", "#333333", "#111111" } },
            { "decision", { "#f5f5f5", "#333333", "#111111" } },
            { "note", { "#fafafa", "#666666", "#111111" } },
        };
        t.rules = theme_rules(nodes, { "#ffffff", "#999999", "#555555" }, edge, edge_text);
        return t;
    }

    /// Cyan and teal on a pale blue-white page.
    Theme ocean_theme()
    {
        Theme t = default_theme();
        t.name = "ocean";
        t.background = "#f5fdff";
        const std::string edge = "#0e7490";
        const std::string edge_text = "#164e63";
        t.boundary = "#22d3ee";
        t.boundary_text = "#0e7490";
        t.surface = "#ffffff";
        t.divider_fill = "#cffafe";
        t.label_text = "#083344";
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", { "#ffffff", "#0891b2", "#083344" } },
            { "person", { "#164e63", "#083344", "#ffffff" } },
            { "system", { "#155e75", "#164e63", "#ffffff" } },
            { "container", { "#0e7490", "#155e75", "#ffffff" } },
            { "component", { "#a5f3fc", "#0891b2", "#083344" } },
            { "database", { "#0e7490", "#164e63", "#ffffff" } },
            { "queue", { "#0e7490", "#164e63", "#ffffff" } },
            { "start", { "#dcfce7", "#16a34a", "#14532d" } },
            { "end", { "#fee2e2", "#dc2626", "#7f1d1d" } },
            { "decision", { "#fef3c7", "#d97706", "#451a03" } },
            { "note", { "#fefce8", "#a16207", "#422006" } },
        };
        t.rules = theme_rules(nodes, { "#cbd5e1", "#64748b", "#0f172a" }, edge, edge_text);
        return t;
    }

    /// Emerald greens on a soft green-white page.
    Theme forest_theme()
    {
        Theme t = default_theme();
        t.name = "forest";
        t.background = "#f6fbf7";
        const std::string edge = "#047857";
        const std::string edge_text = "#064e3b";
        t.boundary = "#34d399";
        t.boundary_text = "#047857";
        t.surface = "#ffffff";
        t.divider_fill = "#d1fae5";
        t.label_text = "#022c22";
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", { "#ffffff", "#059669", "#022c22" } },
            { "person", { "#064e3b", "#022c22", "#ffffff" } },
            { "system", { "#065f46", "#064e3b", "#ffffff" } },
            { "container", { "#047857", "#065f46", "#ffffff" } },
            { "component", { "#a7f3d0", "#059669", "#022c22" } },
            { "database", { "#047857", "#064e3b", "#ffffff" } },
            { "queue", { "#047857", "#064e3b", "#ffffff" } },
            { "start", { "#ecfccb", "#65a30d", "#365314" } },
            { "end", { "#fee2e2", "#dc2626", "#7f1d1d" } },
            { "decision", { "#fef3c7", "#d97706", "#451a03" } },
            { "note", { "#fefce8", "#a16207", "#422006" } },
        };
        t.rules = theme_rules(nodes, { "#d6d3d1", "#78716c", "#1c1917" }, edge, edge_text);
        return t;
    }

    /// Warm oranges and rose on a cream page.
    Theme sunset_theme()
    {
        Theme t = default_theme();
        t.name = "sunset";
        t.background = "#fffaf5";
        const std::string edge = "#c2410c";
        const std::string edge_text = "#7c2d12";
        t.boundary = "#fb923c";
        t.boundary_text = "#c2410c";
        t.surface = "#ffffff";
        t.divider_fill = "#ffedd5";
        t.label_text = "#431407";
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", { "#ffffff", "#ea580c", "#431407" } },
            { "person", { "#9f1239", "#881337", "#ffffff" } },
            { "system", { "#9a3412", "#7c2d12", "#ffffff" } },
            { "container", { "#c2410c", "#9a3412", "#ffffff" } },
            { "component", { "#fed7aa", "#f97316", "#431407" } },
            { "database", { "#c2410c", "#7c2d12", "#ffffff" } },
            { "queue", { "#c2410c", "#7c2d12", "#ffffff" } },
            { "start", { "#dcfce7", "#16a34a", "#14532d" } },
            { "end", { "#ffe4e6", "#e11d48", "#881337" } },
            { "decision", { "#fef9c3", "#ca8a04", "#422006" } },
            { "note", { "#fffbeb", "#b45309", "#451a03" } },
        };
        t.rules = theme_rules(nodes, { "#d6d3d1", "#78716c", "#1c1917" }, edge, edge_text);
        return t;
    }

    /// Violet and purple on a lilac-white page.
    Theme lavender_theme()
    {
        Theme t = default_theme();
        t.name = "lavender";
        t.background = "#fbfaff";
        const std::string edge = "#6d28d9";
        const std::string edge_text = "#4c1d95";
        t.boundary = "#a78bfa";
        t.boundary_text = "#6d28d9";
        t.surface = "#ffffff";
        t.divider_fill = "#ede9fe";
        t.label_text = "#2e1065";
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", { "#ffffff", "#7c3aed", "#2e1065" } },
            { "person", { "#581c87", "#3b0764", "#ffffff" } },
            { "system", { "#5b21b6", "#4c1d95", "#ffffff" } },
            { "container", { "#6d28d9", "#5b21b6", "#ffffff" } },
            { "component", { "#ddd6fe", "#7c3aed", "#2e1065" } },
            { "database", { "#6d28d9", "#4c1d95", "#ffffff" } },
            { "queue", { "#6d28d9", "#4c1d95", "#ffffff" } },
            { "start", { "#dcfce7", "#16a34a", "#14532d" } },
            { "end", { "#fee2e2", "#dc2626", "#7f1d1d" } },
            { "decision", { "#fef3c7", "#d97706", "#451a03" } },
            { "note", { "#fefce8", "#a16207", "#422006" } },
        };
        t.rules = theme_rules(nodes, { "#cbd5e1", "#64748b", "#0f172a" }, edge, edge_text);
        return t;
    }

    /// Earthy browns and stone greys on a warm beige page.
    Theme sand_theme()
    {
        Theme t = default_theme();
        t.name = "sand";
        t.background = "#fbf7f0";
        const std::string edge = "#57534e";
        const std::string edge_text = "#292524";
        t.boundary = "#a8a29e";
        t.boundary_text = "#57534e";
        t.surface = "#ffffff";
        t.divider_fill = "#e7e5e4";
        t.label_text = "#1c1917";
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", { "#fffdf8", "#d97706", "#451a03" } },
            { "person", { "#78350f", "#451a03", "#ffffff" } },
            { "system", { "#92400e", "#78350f", "#ffffff" } },
            { "container", { "#57534e", "#44403c", "#ffffff" } },
            { "component", { "#fde68a", "#d97706", "#451a03" } },
            { "database", { "#44403c", "#292524", "#ffffff" } },
            { "queue", { "#44403c", "#292524", "#ffffff" } },
            { "start", { "#dcfce7", "#16a34a", "#14532d" } },
            { "end", { "#fee2e2", "#dc2626", "#7f1d1d" } },
            { "decision", { "#fef9c3", "#ca8a04", "#422006" } },
            { "note", { "#fafaf9", "#44403c", "#0c0a09" } },
        };
        t.rules = theme_rules(nodes, { "#d6d3d1", "#78716c", "#1c1917" }, edge, edge_text);
        return t;
    }

    /// Neutral greys with a sky-blue accent, for technical documents.
    Theme graphite_theme()
    {
        Theme t = default_theme();
        t.name = "graphite";
        t.background = "#fafafa";
        const std::string edge = "#3f3f46";
        const std::string edge_text = "#18181b";
        t.boundary = "#a1a1aa";
        t.boundary_text = "#52525b";
        t.surface = "#ffffff";
        t.divider_fill = "#f4f4f5";
        t.label_text = "#09090b";
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", { "#ffffff", "#52525b", "#09090b" } },
            { "person", { "#18181b", "#09090b", "#ffffff" } },
            { "system", { "#27272a", "#18181b", "#ffffff" } },
            { "container", { "#3f3f46", "#27272a", "#ffffff" } },
            { "component", { "#e0f2fe", "#0ea5e9", "#082f49" } },
            { "database", { "#0369a1", "#075985", "#ffffff" } },
            { "queue", { "#0369a1", "#075985", "#ffffff" } },
            { "start", { "#dcfce7", "#16a34a", "#14532d" } },
            { "end", { "#fee2e2", "#dc2626", "#7f1d1d" } },
            { "decision", { "#fef3c7", "#d97706", "#451a03" } },
            { "note", { "#fefce8", "#a16207", "#422006" } },
        };
        t.rules = theme_rules(nodes, { "#d4d4d8", "#71717a", "#18181b" }, edge, edge_text);
        return t;
    }

    /// A different soft pastel per kind, with dark text.
    Theme pastel_theme()
    {
        Theme t = default_theme();
        t.name = "pastel";
        t.background = "#fffdfa";
        const std::string edge = "#475569";
        const std::string edge_text = "#334155";
        t.boundary = "#cbd5e1";
        t.boundary_text = "#475569";
        t.surface = "#ffffff";
        t.divider_fill = "#f1f5f9";
        t.label_text = "#1e293b";
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", { "#f0f9ff", "#7dd3fc", "#0c4a6e" } },
            { "person", { "#fbcfe8", "#f472b6", "#500724" } },
            { "system", { "#ddd6fe", "#a78bfa", "#2e1065" } },
            { "container", { "#bae6fd", "#38bdf8", "#082f49" } },
            { "component", { "#ccfbf1", "#2dd4bf", "#134e4a" } },
            { "database", { "#fde68a", "#fbbf24", "#451a03" } },
            { "queue", { "#fde68a", "#fbbf24", "#451a03" } },
            { "start", { "#bbf7d0", "#4ade80", "#14532d" } },
            { "end", { "#fecdd3", "#fb7185", "#881337" } },
            { "decision", { "#fef08a", "#facc15", "#713f12" } },
            { "note", { "#fff7ed", "#fdba74", "#7c2d12" } },
        };
        t.rules = theme_rules(nodes, { "#f1f5f9", "#cbd5e1", "#334155" }, edge, edge_text);
        return t;
    }

    /// A different saturated colour per kind, with white text.
    Theme vivid_theme()
    {
        Theme t = default_theme();
        t.name = "vivid";
        t.background = "#ffffff";
        const std::string edge = "#27272a";
        const std::string edge_text = "#18181b";
        t.boundary = "#a1a1aa";
        t.boundary_text = "#52525b";
        t.surface = "#ffffff";
        t.divider_fill = "#f4f4f5";
        t.label_text = "#18181b";
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", { "#ffffff", "#2563eb", "#172554" } },
            { "person", { "#a21caf", "#86198f", "#ffffff" } },
            { "system", { "#1d4ed8", "#1e40af", "#ffffff" } },
            { "container", { "#c2410c", "#9a3412", "#ffffff" } },
            { "component", { "#0f766e", "#115e59", "#ffffff" } },
            { "database", { "#6d28d9", "#5b21b6", "#ffffff" } },
            { "queue", { "#6d28d9", "#5b21b6", "#ffffff" } },
            { "start", { "#15803d", "#166534", "#ffffff" } },
            { "end", { "#b91c1c", "#991b1b", "#ffffff" } },
            { "decision", { "#facc15", "#ca8a04", "#422006" } },
            { "note", { "#fef3c7", "#f59e0b", "#451a03" } },
        };
        t.rules = theme_rules(nodes, { "#71717a", "#52525b", "#ffffff" }, edge, edge_text);
        return t;
    }

    /// Black on white with bold fills and larger text, for accessibility and projectors.
    Theme contrast_theme()
    {
        Theme t = default_theme();
        t.name = "contrast";
        t.background = "#ffffff";
        t.font_size = 14;
        t.small_font_size = 12;
        const std::string edge = "#000000";
        const std::string edge_text = "#000000";
        t.boundary = "#000000";
        t.boundary_text = "#000000";
        t.surface = "#ffffff";
        t.divider_fill = "#ffffff";
        t.label_text = "#000000";
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", { "#ffffff", "#000000", "#000000" } },
            { "person", { "#000000", "#000000", "#ffffff" } },
            { "system", { "#003399", "#000000", "#ffffff" } },
            { "container", { "#ffffff", "#000000", "#000000" } },
            { "component", { "#fff4a3", "#000000", "#000000" } },
            { "database", { "#dbe7ff", "#000000", "#000000" } },
            { "queue", { "#dbe7ff", "#000000", "#000000" } },
            { "start", { "#d6f5d6", "#000000", "#000000" } },
            { "end", { "#000000", "#000000", "#ffffff" } },
            { "decision", { "#ffe14d", "#000000", "#000000" } },
            { "note", { "#ffffff", "#000000", "#000000" } },
        };
        t.rules = theme_rules(nodes, { "#ffffff", "#595959", "#000000" }, edge, edge_text);
        return t;
    }

    /// White lines on blueprint blue.
    Theme blueprint_theme()
    {
        Theme t = default_theme();
        t.name = "blueprint";
        t.background = "#123a6b";
        const std::string edge = "#e0f2fe";
        const std::string edge_text = "#ffffff";
        t.boundary = "#7dd3fc";
        t.boundary_text = "#bae6fd";
        t.surface = "#123a6b";
        t.divider_fill = "#1a4a85";
        t.label_text = "#ffffff";
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", { "#17457f", "#bae6fd", "#f0f9ff" } },
            { "person", { "#0b2a52", "#ffffff", "#ffffff" } },
            { "system", { "#1d5aa6", "#ffffff", "#ffffff" } },
            { "container", { "#1a4f94", "#e0f2fe", "#ffffff" } },
            { "component", { "#15417a", "#7dd3fc", "#e0f2fe" } },
            { "database", { "#1a4f94", "#e0f2fe", "#ffffff" } },
            { "queue", { "#1a4f94", "#e0f2fe", "#ffffff" } },
            { "start", { "#123a6b", "#86efac", "#dcfce7" } },
            { "end", { "#123a6b", "#fca5a5", "#fee2e2" } },
            { "decision", { "#123a6b", "#fde047", "#fef9c3" } },
            { "note", { "#0f3360", "#93c5fd", "#e0f2fe" } },
        };
        t.rules = theme_rules(nodes, { "#123a6b", "#94a3b8", "#cbd5e1" }, edge, edge_text);
        return t;
    }

    /// Violet and fuchsia on a near-black indigo page.
    Theme midnight_theme()
    {
        Theme t = default_theme();
        t.name = "midnight";
        t.background = "#0c0a1f";
        const std::string edge = "#a78bfa";
        const std::string edge_text = "#ddd6fe";
        t.boundary = "#7c3aed";
        t.boundary_text = "#c4b5fd";
        t.surface = "#17142e";
        t.divider_fill = "#1e293b";
        t.label_text = "#ede9fe";
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", { "#17142e", "#a78bfa", "#ede9fe" } },
            { "person", { "#86198f", "#e879f9", "#ffffff" } },
            { "system", { "#5b21b6", "#a78bfa", "#ffffff" } },
            { "container", { "#6d28d9", "#c4b5fd", "#ffffff" } },
            { "component", { "#4c1d95", "#c4b5fd", "#ede9fe" } },
            { "database", { "#5b21b6", "#c4b5fd", "#ffffff" } },
            { "queue", { "#5b21b6", "#c4b5fd", "#ffffff" } },
            { "start", { "#14532d", "#4ade80", "#dcfce7" } },
            { "end", { "#7f1d1d", "#f87171", "#fee2e2" } },
            { "decision", { "#713f12", "#facc15", "#fef9c3" } },
            { "note", { "#422006", "#ca8a04", "#fef3c7" } },
        };
        t.rules = theme_rules(nodes, { "#334155", "#64748b", "#f1f5f9" }, edge, edge_text);
        return t;
    }

    /// Teal and violet on a dark sea-green page.
    Theme aurora_theme()
    {
        Theme t = default_theme();
        t.name = "aurora";
        t.background = "#06181a";
        const std::string edge = "#2dd4bf";
        const std::string edge_text = "#99f6e4";
        t.boundary = "#0d9488";
        t.boundary_text = "#5eead4";
        t.surface = "#0c2a2d";
        t.divider_fill = "#1e293b";
        t.label_text = "#ccfbf1";
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", { "#0c2a2d", "#2dd4bf", "#ccfbf1" } },
            { "person", { "#6d28d9", "#a78bfa", "#ffffff" } },
            { "system", { "#115e59", "#2dd4bf", "#ffffff" } },
            { "container", { "#0f766e", "#5eead4", "#ffffff" } },
            { "component", { "#164e63", "#67e8f9", "#cffafe" } },
            { "database", { "#115e59", "#5eead4", "#ffffff" } },
            { "queue", { "#115e59", "#5eead4", "#ffffff" } },
            { "start", { "#14532d", "#4ade80", "#dcfce7" } },
            { "end", { "#7f1d1d", "#f87171", "#fee2e2" } },
            { "decision", { "#713f12", "#facc15", "#fef9c3" } },
            { "note", { "#422006", "#ca8a04", "#fef3c7" } },
        };
        t.rules = theme_rules(nodes, { "#334155", "#64748b", "#f1f5f9" }, edge, edge_text);
        return t;
    }

    /// Orange and red embers on a dark brown page.
    Theme ember_theme()
    {
        Theme t = default_theme();
        t.name = "ember";
        t.background = "#1a120d";
        const std::string edge = "#fb923c";
        const std::string edge_text = "#fed7aa";
        t.boundary = "#ea580c";
        t.boundary_text = "#fdba74";
        t.surface = "#2a1c14";
        t.divider_fill = "#292524";
        t.label_text = "#ffedd5";
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", { "#2a1c14", "#fb923c", "#ffedd5" } },
            { "person", { "#991b1b", "#f87171", "#ffffff" } },
            { "system", { "#9a3412", "#fb923c", "#ffffff" } },
            { "container", { "#c2410c", "#fdba74", "#ffffff" } },
            { "component", { "#7c2d12", "#fdba74", "#ffedd5" } },
            { "database", { "#9a3412", "#fdba74", "#ffffff" } },
            { "queue", { "#9a3412", "#fdba74", "#ffffff" } },
            { "start", { "#14532d", "#4ade80", "#dcfce7" } },
            { "end", { "#7f1d1d", "#f87171", "#fee2e2" } },
            { "decision", { "#713f12", "#facc15", "#fef9c3" } },
            { "note", { "#422006", "#ca8a04", "#fef3c7" } },
        };
        t.rules = theme_rules(nodes, { "#44403c", "#78716c", "#f5f5f4" }, edge, edge_text);
        return t;
    }

    /// Phosphor green on black.
    Theme terminal_theme()
    {
        Theme t = default_theme();
        t.name = "terminal";
        t.background = "#0a0f0a";
        const std::string edge = "#22c55e";
        const std::string edge_text = "#86efac";
        t.boundary = "#15803d";
        t.boundary_text = "#4ade80";
        t.surface = "#0a0f0a";
        t.divider_fill = "#052e16";
        t.label_text = "#bbf7d0";
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", { "#04140a", "#22c55e", "#bbf7d0" } },
            { "person", { "#14532d", "#4ade80", "#f0fdf4" } },
            { "system", { "#166534", "#4ade80", "#f0fdf4" } },
            { "container", { "#052e16", "#4ade80", "#dcfce7" } },
            { "component", { "#04140a", "#16a34a", "#86efac" } },
            { "database", { "#052e16", "#22c55e", "#dcfce7" } },
            { "queue", { "#052e16", "#22c55e", "#dcfce7" } },
            { "start", { "#052e16", "#a3e635", "#ecfccb" } },
            { "end", { "#450a0a", "#f87171", "#fee2e2" } },
            { "decision", { "#1a2e05", "#facc15", "#fef9c3" } },
            { "note", { "#0a1a0f", "#15803d", "#86efac" } },
        };
        t.rules = theme_rules(nodes, { "#111811", "#3f6212", "#a3e635" }, edge, edge_text);
        return t;
    }

    /// draw.io's own defaults, which a draw.io import is drawn with (`theme drawio`): black on
    /// white in 12px Helvetica, 1px outlines and lines, and no colour for a kind. An item with a
    /// look of its own (its draw.io style) is drawn as draw.io draws it whatever the theme.
    Theme drawio_theme()
    {
        Theme t = default_theme();
        t.name = std::string(kDrawioTheme);
        t.background = "#ffffff";
        t.font_family = "Helvetica, Arial, sans-serif";
        t.font_size = 12;
        const std::string black = "#000000";
        t.boundary = black;
        t.boundary_text = black;
        t.surface = "#ffffff";
        t.label_text = black;
        const std::vector<std::pair<std::string, NodeStyle>> nodes = {
            { "default", { "#ffffff", black, black } },
            // draw.io's note, from its General palette.
            { "note", { "#fff2cc", "#d6b656", black } },
        };
        t.rules = theme_rules(nodes, { "#ffffff", black, black }, black, black);
        for (auto& rule : t.rules) {
            if (!rule.kind && !rule.tag) {
                rule.style.set("strokeWidth", "1"); // `*` and every line
            }
        }
        return t;
    }

    /// The built-in themes, made once.
    const std::vector<Theme>& builtin_themes()
    {
        static const std::vector<Theme> themes = [] {
            std::vector<Theme> out {
                default_theme(),
                dark_theme(),
                mono_theme(),
                ocean_theme(),
                forest_theme(),
                sunset_theme(),
                lavender_theme(),
                sand_theme(),
                graphite_theme(),
                pastel_theme(),
                vivid_theme(),
                contrast_theme(),
                blueprint_theme(),
                midnight_theme(),
                aurora_theme(),
                ember_theme(),
                terminal_theme(),
                drawio_theme(),
            };
            // default_theme() comes finished; the others are built on it and finished here.
            // Each gets the colour tags, in its light or dark shades by its background.
            for (auto it = out.begin() + 1; it != out.end(); ++it) {
                add_tag_colours(*it, is_dark(it->background));
                finish_theme(*it);
            }
            return out;
        }();
        return themes;
    }

} // namespace

const Theme* find_theme(std::string_view name)
{
    for (const auto& t : builtin_themes()) {
        if (t.name == name) {
            return &t;
        }
    }
    return nullptr;
}

std::vector<std::string> theme_names()
{
    std::vector<std::string> out;
    for (const auto& t : builtin_themes()) {
        out.push_back(t.name);
    }
    return out;
}

const std::vector<std::string>& theme_keys()
{
    static const std::vector<std::string> keys { "background", "fontFamily", "fontSize",
        "smallFontSize", "boundary", "boundaryText", "surface", "dividerFill", "labelText" };
    return keys;
}

void finish_theme(Theme& t)
{
    // The rules for every element, every note and every relationship, in order: an element no
    // other rule reaches, a note (`style note` over `*`), and a line no kind or tag rule reaches.
    Style base, note, line;
    for (const auto& rule : t.rules) {
        if (rule.tag) {
            continue;
        }
        Style* into = rule.target == StyleTarget::Relationships ? (rule.kind ? nullptr : &line)
            : !rule.kind                                        ? &base
            : *rule.kind == kNoteBase                           ? &note
                                                                : nullptr;
        if (into) {
            for (const auto& [k, v] : rule.style) {
                into->set(k, v);
            }
        }
    }
    auto pick = [](const Style& s, std::string_view key, const std::string& fallback) {
        const std::string* v = s.find(key);
        return v && !v->empty() ? *v : fallback;
    };
    // Fallbacks for a theme whose rules leave a colour out: the default theme's.
    const NodeStyle fallback = kDefaultBase.node();
    t.base = { pick(base, "fill", fallback.fill), pick(base, "stroke", fallback.stroke),
        pick(base, "fontColor", fallback.text) };
    t.note = { pick(note, "fill", t.base.fill), pick(note, "stroke", t.base.stroke),
        pick(note, "fontColor", t.base.text) };
    t.edge = pick(line, "stroke", std::string(kDefaultEdge));
    t.edge_text = pick(line, "fontColor", std::string(kDefaultEdgeText));
}

bool takes_tag_step(const StyleRule& rule)
{
    // `external` says what an element is (a C4 importer writes it and the draw.io export reads
    // it); the themes colour it, but it is not a look to pick, and it stays in the theme's layer.
    return rule.tag && *rule.tag != "external";
}

bool is_predefined_style(const StyleRule& rule) { return takes_tag_step(rule) && !rule.kind; }

std::vector<TagLook> tag_looks(const Theme& t)
{
    std::vector<TagLook> out;
    for (const auto& rule : t.rules) {
        if (!is_predefined_style(rule)) {
            continue;
        }
        auto it = std::ranges::find(out, *rule.tag, &TagLook::tag);
        if (it == out.end()) {
            it = out.insert(out.end(), TagLook { *rule.tag, { }, { } });
        }
        Style& into = rule.target == StyleTarget::Relationships ? it->line : it->element;
        for (const auto& [k, v] : rule.style) {
            into.set(k, v);
        }
    }
    return out;
}

namespace {

    /// Puts what a declared theme says over `t`. A size that is not above zero is left out.
    void apply_theme(Theme& t, const ThemeDef& def)
    {
        auto text = [&](std::string_view key, std::string& into) {
            if (const std::string* v = def.values.find(key)) {
                into = *v;
            }
        };
        auto number = [&](std::string_view key, double& into) {
            if (const std::string* v = def.values.find(key)) {
                double n = js_to_number(*v);
                if (n > 0) {
                    into = n;
                }
            }
        };
        text("background", t.background);
        text("fontFamily", t.font_family);
        number("fontSize", t.font_size);
        number("smallFontSize", t.small_font_size);
        text("boundary", t.boundary);
        text("boundaryText", t.boundary_text);
        text("surface", t.surface);
        text("dividerFill", t.divider_fill);
        text("labelText", t.label_text);
        // Its rules go after its base's, so of two as specific the theme's own wins.
        t.rules.insert(t.rules.end(), def.rules.begin(), def.rules.end());
        finish_theme(t);
    }

    /// A theme by its name, on top of the one it extends: a declared theme, a library's, or a
    /// built-in one. Nothing when the name is unknown, or when its chain of `extends` is longer
    /// than kMaxThemeExtends, as a circle is.
    std::optional<Theme> resolve_theme_at(std::string_view name,
        const std::vector<ThemeDef>& declared, const ThemeResolver& library, int depth)
    {
        if (depth > kMaxThemeExtends) {
            return std::nullopt; // an `extends` cycle
        }
        std::optional<ThemeDef> def;
        for (const auto& d : declared) {
            if (d.name == name) {
                def = d;
            }
        }
        if (!def && name.find(':') != std::string_view::npos && library) {
            def = library(std::string(name));
        }
        if (!def) {
            const Theme* builtin = find_theme(name);
            return builtin ? std::optional<Theme>(*builtin) : std::nullopt;
        }
        auto base = resolve_theme_at(def->base.value_or("default"), declared, library, depth + 1);
        if (!base) {
            return std::nullopt;
        }
        apply_theme(*base, *def);
        base->name = std::string(name);
        return base;
    }

} // namespace

std::optional<Theme> resolve_theme(
    std::string_view name, const std::vector<ThemeDef>& declared, const ThemeResolver& library)
{
    return resolve_theme_at(name, declared, library, 0);
}

Theme theme_for(const ResolvedView& view, const ThemeResolver& library)
{
    if (!view.theme) {
        return default_theme();
    }
    return resolve_theme(*view.theme, view.themes, library).value_or(default_theme());
}

} // namespace dd

// A view's legend: what the view draws, listed with a sample of each drawn as the view draws it.
//
// The samples are a small view of their own, rendered by render_samples in the view's theme with
// the document's style rules, kinds and libraries, so a sample is exactly what the diagram draws
// for its kind or tag. The frame and its labels are that view's box and text decorations, so the
// legend's look takes the keys a box and a text take.

#include "legend.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "c4.hpp"
#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"

namespace dd {

namespace {

    constexpr double kPad = 10; // inside the frame, left and right
    constexpr double kHeader = 26; // the heading's row, at least
    constexpr double kRow = 32; // one entry's row, at least
    constexpr double kSampleW = 44; // the samples' column
    constexpr double kSampleH = 24; // a sample's height at most
    constexpr double kSampleGap = 10; // between a sample and its label
    constexpr double kBottom = 6; // under the last row
    constexpr std::string_view kHeading = "Legend";
    constexpr std::string_view kPlainLine = "Relationship"; // a line of no kind
    constexpr std::string_view kSampleId
        = "~legend."; // drawn_only: no host takes it for the model's

    /// One thing the legend lists, and the element or line its sample draws.
    struct Entry {
        std::string label;
        std::optional<Element> element;
        std::optional<Relationship> line;

        /// The sample's box in its cell, at the kind's own proportions where it has them.
        [[nodiscard]] Box sample_box(const Box& cell, const RenderOptions& options) const;
    };

    /// `user_task` → `User task`, `c4:browserapp` → `Browserapp`: the last part of a kind's name.
    std::string title_case(std::string_view kind)
    {
        if (auto dot = kind.rfind(':'); dot != std::string_view::npos) {
            kind.remove_prefix(dot + 1);
        }
        std::string out(kind);
        std::ranges::replace(out, '_', ' ');
        if (!out.empty() && out[0] >= 'a' && out[0] <= 'z') {
            out[0] = static_cast<char>(out[0] - 'a' + 'A');
        }
        return out;
    }

    /// An element kind's name in the legend: a library kind's label, a built-in C4 kind's type as
    /// C4 writes it (`Software System`), else the kind as written.
    std::string kind_label(const Element& e, const std::optional<KindArt>& art)
    {
        const std::string& written = e.written_kind();
        if (art && written == e.kind && !art->label.empty()) {
            return art->label;
        }
        if (auto type = c4_type(written, nullptr)) {
            return *type;
        }
        return title_case(written);
    }

    /// Base shapes whose drawing needs the layout's geometry or a table round it: not listed.
    bool listable(std::string_view base)
    {
        static constexpr std::array<std::string_view, 4> kNot { "row", "arc", "category",
            "lifeline" };
        return std::ranges::find(kNot, base) == kNot.end();
    }

    /// `e` with only its kind as it is written, and the tag the entry is about if `e` has it.
    Element kind_only(const Element& e, const std::optional<std::string>& tag)
    {
        Element s;
        s.kind = e.kind;
        s.declared_kinds = e.declared_kinds;
        s.kind_compartments = e.kind_compartments;
        if (tag && std::ranges::find(e.tags, *tag) != e.tags.end()) {
            s.tags.push_back(*tag);
        }
        return s;
    }

    /// The sample of an element: its kind as it is written, with no name, look, facts or place of
    /// its own, and only the tag the entry is about. A c4 instance's sample is an instance of a
    /// sample of what it is an instance of, so it is styled as the diagram styles it: as that kind,
    /// then the blocks for the instance's own kind and that tag over it.
    Element element_sample(const Element& e, const std::optional<std::string>& tag)
    {
        Element s = kind_only(e, tag); // the drawn element's tags hold the instance's own too
        if (const InstanceLook* look = e.instance.look.get()) {
            auto sample = std::make_shared<InstanceLook>();
            sample->written = kind_only(look->written, tag);
            sample->of = std::make_shared<const Element>(kind_only(*look->of, tag));
            sample->declared = look->declared;
            s.instance.look = std::move(sample);
        }
        return s;
    }

    /// The sample of a line: its kind, with no label, ends, look or facts of its own, and only the
    /// tag the entry is about.
    Relationship line_sample(
        const std::optional<std::string>& kind, const std::optional<std::string>& tag)
    {
        Relationship s;
        s.kind = kind;
        if (tag) {
            s.tags.push_back(*tag);
        }
        return s;
    }

    /// What the legend explains: the kinds of elements in the view, the tags with a look of their
    /// own, and the lines, each once. A plain line is listed only beside lines that look different.
    std::vector<Entry> entries(const ResolvedView& view, const Theme& theme,
        const ShapeResolver& shapes, const KindResolver& kinds)
    {
        // The rules a tag's look can come from: the theme's, then the document's, as render_scene
        // draws them. The samples' shape comes from the document's, as resolve_view gives it.
        std::vector<StyleRule> rules = theme.rules;
        rules.insert(rules.end(), view.styles.begin(), view.styles.end());
        const KindBaseResolver bases = kind_bases(kinds);
        const RuleIndex looks(rules, view.kinds, bases);
        const RuleIndex shaping(view.styles, view.kinds, bases);
        // Whether the rules draw an element or a line with the tag otherwise than without it,
        // worked out once for each kind and tag (`key`).
        std::map<std::string, bool, std::less<>> tag_looks;
        auto tag_has_look = [&](const std::string& key, const auto& with, const auto& without) {
            auto it = tag_looks.find(key);
            if (it == tag_looks.end()) {
                it = tag_looks
                         .emplace(key,
                             rule_style(looks, with, Style { })
                                 != rule_style(looks, without, Style { }))
                         .first;
            }
            return it->second;
        };

        // An element with children is drawn as a boundary round them, not as its kind's box.
        std::set<std::string_view, std::less<>> parents;
        for (const Element& e : view.elements) {
            if (e.parent && !view.is_port(e.id)) {
                parents.insert(*e.parent);
            }
        }

        std::vector<Entry> element_kinds, element_tags, line_kinds, line_tags;
        std::set<std::string, std::less<>> seen_kinds, seen_tags, seen_line_kinds, seen_line_tags,
            seen_untagged;
        for (const Element& e : view.elements) {
            if (drawn_only(e.id) || parents.contains(e.id)) {
                continue;
            }
            // A c4 instance is drawn as what it is an instance of, with the blocks for its own kind
            // over that, so its rows are keyed by both (`base`): it is listed as that kind, unless
            // its own kind gives it a look or shape of its own (`Container instance`, `Container
            // replica`).
            const InstanceLook* look = e.instance.look.get();
            std::string base;
            if (look) {
                base = e.written_kind() + "\n~instance " + look->written.written_kind();
            }
            const std::string& untagged_key = look ? base : e.written_kind();
            // An untagged element already listed adds nothing: its library kind, label and sample
            // are not looked up again (this runs for every element, twice a frame).
            if (e.tags.empty() && seen_untagged.contains(untagged_key)) {
                continue;
            }
            const std::optional<KindArt> art = kinds ? library_kind(e, kinds) : std::nullopt;
            if (art && (art->hidden || art->abstract)) {
                continue;
            }
            std::optional<std::string> shape = e.shape ? e.shape : art ? art->shape : std::nullopt;
            if (shape && shape->find(':') != std::string::npos && shapes) {
                if (auto drawn = shapes(*shape); drawn && drawn->base) {
                    shape = drawn->base;
                }
            }
            if (!listable(base_shape(shape, e.kind))) {
                continue;
            }
            const std::string kind = kind_label(e, art);
            // `instance`, or the kind declared on it: `replica`. (A kind another library builds on
            // c4:instance is not declared in the document, so it reads `instance` too.)
            std::string instance_kind;
            if (look) {
                instance_kind = look->written.declared_kinds.empty()
                    ? "instance"
                    : title_case(look->written.written_kind());
                instance_kind[0]
                    = static_cast<char>(std::tolower(static_cast<unsigned char>(instance_kind[0])));
            }
            // The key of what decides an element's look with `tag`: for an instance, also whether
            // the tag is its own or what it is an instance of's, which the cascade styles
            // differently.
            auto tag_key = [&](const std::optional<std::string>& tag) {
                std::string key = untagged_key;
                if (!tag) {
                    return key;
                }
                key += '\n';
                key += *tag;
                if (look) {
                    if (std::ranges::find(look->written.tags, *tag) != look->written.tags.end()) {
                        key += "\n~own";
                    }
                    if (std::ranges::find(look->of->tags, *tag) != look->of->tags.end()) {
                        key += "\n~of";
                    }
                }
                return key;
            };
            // The shape an instance's own blocks (with `tag`) and declared kind give it, as
            // views_c4 does.
            auto instance_shape
                = [&](const std::optional<std::string>& tag) -> std::optional<std::string> {
                if (!look) {
                    return std::nullopt;
                }
                Element written;
                written.kind = look->written.written_kind();
                if (tag
                    && std::ranges::find(look->written.tags, *tag) != look->written.tags.end()) {
                    written.tags.push_back(*tag);
                }
                apply_rule_shape(shaping, written, 1);
                apply_declared_kind(view.kinds, written);
                return written.shape.take();
            };
            // The shape its kind's blocks (with `tag`, where the kind's element has it) and
            // declared kind give it, as resolve_view does.
            auto kind_shape
                = [&](const std::optional<std::string>& tag) -> std::optional<std::string> {
                Element as_kind;
                as_kind.kind = e.written_kind();
                const auto& tags = look ? look->of->tags : e.tags;
                if (tag && std::ranges::find(tags, *tag) != tags.end()) {
                    as_kind.tags.push_back(*tag);
                }
                apply_rule_shape(shaping, as_kind);
                apply_declared_kind(view.kinds, as_kind);
                return as_kind.shape.take();
            };
            // Its shape as the view gives it; an instance's own first.
            auto shaped = [&](Element sample, const std::optional<std::string>& tag) {
                auto own = instance_shape(tag);
                sample.shape = own ? std::move(own) : kind_shape(tag);
                return sample;
            };
            // Whether an instance's sample (with `tag`) is drawn otherwise than its kind's, in look
            // or in shape: its key and label are then the instance's.
            auto own_look = [&](const Element& sample, const std::optional<std::string>& tag) {
                if (!look) {
                    return false;
                }
                if (tag_has_look(tag_key(tag) + "\n~instance look", sample, kind_only(e, tag))) {
                    return true;
                }
                const auto own = instance_shape(tag);
                return own && own != kind_shape(tag);
            };
            auto label_of = [&](bool own) { return own ? kind + ' ' + instance_kind : kind; };
            // An instance's own row for a tag says whose tag it is: `Container instance (hot)` for
            // its own, `Container (hot) instance` for what it is an instance of's, both for both.
            auto tag_label = [&](bool own, const std::string& tag) {
                const std::string tagged = " (" + tag + ")";
                if (!own) {
                    return kind + tagged;
                }
                const bool on_instance
                    = std::ranges::find(look->written.tags, tag) != look->written.tags.end();
                const bool on_kind = std::ranges::find(look->of->tags, tag) != look->of->tags.end();
                return kind + (on_kind ? tagged : "") + ' ' + instance_kind
                    + (on_instance ? tagged : "");
            };
            // Each tag that gives it a look is listed with its kind; an element with none is its
            // kind's.
            const Element plain = element_sample(e, std::nullopt);
            bool tagged = false;
            for (const auto& tag : e.tags) {
                Element with = element_sample(e, tag);
                if (!tag_has_look(tag_key(tag), with, plain)) {
                    continue;
                }
                tagged = true;
                const bool own = own_look(with, tag);
                if (!seen_tags.insert(own ? tag_key(tag) : e.written_kind() + '\n' + tag).second) {
                    continue;
                }
                element_tags.push_back(
                    { tag_label(own, tag), shaped(std::move(with), tag), std::nullopt });
            }
            if (tagged) {
                continue;
            }
            seen_untagged.insert(untagged_key);
            const bool own = own_look(plain, std::nullopt);
            if (seen_kinds.insert(own ? base : e.written_kind()).second) {
                element_kinds.push_back(
                    { label_of(own), shaped(plain, std::nullopt), std::nullopt });
            }
        }
        bool plain_lines = false;
        auto add_line = [&](const Relationship& r) {
            if (drawn_only(r.id)) {
                return;
            }
            const std::string kind = r.kind.value_or("");
            const Relationship plain = line_sample(r.kind, std::nullopt);
            bool tagged = false;
            for (const auto& tag : r.tags) {
                // `-` cannot start a kind, so a line's keys never meet an element's.
                const std::string key = "-" + kind + '\n' + tag;
                Relationship with = line_sample(r.kind, tag);
                if (!tag_has_look(key, with, plain)) {
                    continue;
                }
                tagged = true;
                if (!seen_line_tags.insert(key).second) {
                    continue;
                }
                const std::string label
                    = (r.kind ? title_case(kind) : std::string(kPlainLine)) + " (" + tag + ")";
                line_tags.push_back({ label, std::nullopt, std::move(with) });
            }
            if (tagged) {
                return;
            }
            if (!r.kind) {
                plain_lines = true;
            } else if (seen_line_kinds.insert(kind).second) {
                line_kinds.push_back({ title_case(kind), std::nullopt, plain });
            }
        };
        for (const Relationship& r : view.relationships) {
            add_line(r);
        }
        for (const auto& c : view.connectors) {
            add_line(c.relationship);
        }

        std::vector<Entry> out = std::move(element_kinds);
        for (auto& e : element_tags) {
            out.push_back(std::move(e));
        }
        // A plain line is listed beside the lines that look otherwise, which it is told apart from.
        if (plain_lines && !(line_kinds.empty() && line_tags.empty())) {
            out.push_back(
                { std::string(kPlainLine), std::nullopt, line_sample(std::nullopt, std::nullopt) });
        }
        for (auto& e : line_kinds) {
            out.push_back(std::move(e));
        }
        for (auto& e : line_tags) {
            out.push_back(std::move(e));
        }
        return out;
    }

    /// The size the legend's text is drawn at, as its look writes it: its look's, else the theme's
    /// small size.
    std::string label_size_value(const Decoration& legend, const Theme& theme)
    {
        if (legend.style) {
            if (const std::string* v = legend.style->find("fontSize"); v && js_to_number(*v) > 0) {
                return *v;
            }
        }
        return js_number_string(theme.small_font_size);
    }

    /// The font size of the legend's labels, as a number.
    double label_size(const Decoration& legend, const Theme& theme)
    {
        return js_to_number(label_size_value(legend, theme));
    }

    /// The heights of the heading's row and of an entry's, which grow with the text's size.
    struct Rows {
        double header = kHeader;
        double row = kRow;
    };

    /// The heading's row is its text and 15 px round it, an entry's its line (1.25 of the font
    /// size) and 12 px; at the theme's 11 px these are kHeader and kRow.
    Rows rows_for(double font)
    {
        return { std::max(kHeader, std::ceil(font + 15)),
            std::max(kRow, std::ceil(font * 1.25 + 12)) };
    }

    /// The size of the box that holds the heading and all entries.
    Size size_of(const Decoration& legend, const std::vector<Entry>& listed, const Theme& theme)
    {
        const double font = label_size(legend, theme);
        double widest = 0;
        for (const auto& e : listed) {
            widest = std::max(widest, text_width(e.label, font));
        }
        const double width = std::max(kPad + kSampleW + kSampleGap + widest + kPad,
            kPad + text_width(kHeading, font) + 2 * kPad);
        const Rows rows = rows_for(font);
        return { std::ceil(width),
            rows.header + static_cast<double>(listed.size()) * rows.row + kBottom };
    }

    Box Entry::sample_box(const Box& cell, const RenderOptions& options) const
    {
        double w = kSampleW - 8, h = kSampleH;
        if (element) {
            const std::optional<KindArt> art
                = options.kinds ? library_kind(*element, options.kinds) : std::nullopt;
            std::optional<std::pair<double, double>> own;
            if (art && art->drawing) {
                own = { art->drawing->width, art->drawing->height };
            } else if (art && art->width && art->height) {
                own = { *art->width, *art->height };
            } else if (base_shape(element->shape ? element->shape
                               : art             ? art->shape
                                                 : std::nullopt,
                           element->kind)
                == "person") {
                own = { 1,
                    1 }; // a stick figure, which leaves room under it for the name it has not
            }
            if (own && own->first > 0 && own->second > 0) {
                const double scale = std::min(w / own->first, h / own->second);
                w = own->first * scale;
                h = own->second * scale;
            }
        }
        return { cell.x + (cell.width - w) / 2, cell.y + (cell.height - h) / 2, w, h };
    }

} // namespace

Size legend_size(const Decoration& legend, const ResolvedView& view, const Theme& theme,
    const ShapeResolver& shapes, const KindResolver& kinds)
{
    return size_of(legend, entries(view, theme, shapes, kinds), theme);
}

std::string legend_svg(const Decoration& legend, const Box& box, const ResolvedView& view,
    const RenderOptions& options, MarkerDefs& markers)
{
    std::optional<Theme> own;
    const Theme& theme
        = options.theme ? *options.theme : own.emplace(theme_for(view, options.themes));
    const std::vector<Entry> listed = entries(view, theme, options.shapes, options.kinds);
    const Rows rows = rows_for(label_size(legend, theme));

    // The samples' view: the document's looks, kinds and libraries, and the view's theme.
    ResolvedView samples;
    samples.view.id = view.view.id;
    samples.view.notation = view.view.notation;
    samples.view.layout.algorithm = "fixed";
    samples.theme = view.theme;
    samples.styles = view.styles;
    samples.themes = view.themes;
    samples.kinds = view.kinds;
    samples.libraries = view.libraries;
    Geometry geometry;

    // The frame, with the heading as its label: a box in the theme's background, solid and square
    // unless the legend's look says otherwise.
    Decoration frame;
    frame.kind = DecorationKind::Box;
    frame.text = std::string(kHeading);
    frame.at = Point { box.x, box.y };
    frame.width = box.width;
    frame.height = box.height;
    Style frame_look;
    frame_look.set("fill", theme.background);
    frame_look.set("dashed", "0");
    frame_look.set("rounded", "0");
    if (legend.style) {
        for (const auto& [k, v] : *legend.style) {
            if (k != "fontStyle") {
                frame_look.set(k, v); // of a fontStyle a legend draws only its italic
            }
        }
    }
    frame.style = std::move(frame_look);
    samples.view.decorations.push_back(std::move(frame));
    geometry.decorations.push_back({ 0, box, { } });

    Style label_look;
    label_look.set("fontSize", label_size_value(legend, theme));
    label_look.set("align", "left");
    label_look.set("verticalAlign", "middle");
    if (legend.style) {
        for (std::string_view key : { "fontColor", "italic", "opacity" }) {
            if (const std::string* v = legend.style->find(key)) {
                label_look.set(std::string(key), *v);
            }
        }
    }

    for (std::size_t i = 0; i < listed.size(); ++i) {
        const Entry& entry = listed[i];
        const double top = box.y + rows.header + static_cast<double>(i) * rows.row;
        const Box cell { box.x + kPad, top, kSampleW, rows.row };
        const std::string id = std::string(kSampleId) + std::to_string(i);
        if (entry.element) {
            Element e = *entry.element;
            e.id = id;
            geometry.nodes.set(id, entry.sample_box(cell, options));
            samples.elements.push_back(std::move(e));
        } else if (entry.line) {
            Relationship r = *entry.line;
            r.id = id;
            r.source.element = id + ".from";
            r.target.element = id + ".to";
            const double y = top + rows.row / 2;
            geometry.edges.set(id,
                EdgeRoute { { { cell.x + 2, y }, { cell.x + cell.width - 2, y } }, std::nullopt });
            samples.relationships.push_back(std::move(r));
        }
        Decoration label;
        label.kind = DecorationKind::Text;
        label.text = entry.label;
        label.style = label_look;
        const double x = cell.x + cell.width + kSampleGap;
        geometry.decorations.push_back({ samples.view.decorations.size(),
            { x, top, box.x + box.width - kPad - x, rows.row }, { } });
        samples.view.decorations.push_back(std::move(label));
    }
    geometry.width = box.x + box.width;
    geometry.height = box.y + box.height;

    return render_samples(samples, geometry, options, markers);
}

} // namespace dd

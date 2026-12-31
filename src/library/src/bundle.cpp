// Port of packages/library/src/bundle.ts: the bundle built from a library's manifest and files.

#include "diadraw/library/library.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string_view>
#include <utility>

#include "diadraw/base/js_regex.hpp"
#include "diadraw/base/text.hpp"
#include "library_json.hpp"
#include "svg_sanitize.hpp"

namespace dd::library {

using js::Regex;

namespace {

    /// `parseFloat(text)`.
    double parse_float(std::string_view text)
    {
        static const Regex kFloat(R"re(^[+-]?(Infinity|(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?))re");
        std::string_view t = js_trim(text);
        t = text.substr(static_cast<std::size_t>(t.data() - text.data()));
        auto m = kFloat.exec(t);
        if (!m) {
            return std::nan("");
        }
        return js_to_number(m->view(0));
    }

} // namespace

// ── bundles ────────────────────────────────────────────────────────────────────────────────────

std::optional<SvgArt> sanitize_svg(std::string_view svg, const std::string& id_prefix)
{
    auto clean = sanitize_svg_markup(svg, id_prefix);
    if (!clean) {
        return std::nullopt;
    }
    auto attr = [&](std::string_view name) -> std::optional<std::string> {
        for (const auto& [k, v] : clean->root_attributes) {
            if (js::to_lower(k) == js::to_lower(name)) {
                return v;
            }
        }
        return std::nullopt;
    };
    double w = parse_float(attr("width").value_or(""));
    double h = parse_float(attr("height").value_or(""));
    std::optional<std::string> view_box = attr("viewBox");
    if (!view_box && w > 0 && h > 0) {
        view_box = "0 0 " + js_number_string(w) + " " + js_number_string(h);
    }
    if (!view_box) {
        return std::nullopt;
    }
    static const Regex kSeparators("[\\s,]+");
    auto parts = kSeparators.split(*view_box);
    double vw = parts.size() > 2 ? js_to_number(parts[2]) : 0;
    double vh = parts.size() > 3 ? js_to_number(parts[3]) : 0;
    return SvgArt { std::move(clean->body), *view_box, w > 0 ? w : vw, h > 0 ? h : vh };
}

BuildResult build_bundle(const Json& manifest, const FileReader& read)
{
    BuildResult result;
    result.issues = validate_manifest(manifest);
    auto has_error = [&] {
        return std::any_of(result.issues.begin(), result.issues.end(),
            [](const ManifestIssue& i) { return i.error; });
    };
    if (has_error()) {
        return result;
    }
    static const Regex kNonName("[^a-z0-9]+", "gi");
    static const Regex kSvgTag("<svg\\b", "i");
    static const Regex kDrawFile("\\.draw$");
    static const Regex kTrailingSpace("\\s+$");
    std::string prefix = kNonName.replace(js_string(manifest.get("name")), "-", true) + "-";
    Json shapes = Json::object();
    for (const auto& [id, s] : members(manifest.get("shapes"))) {
        Json entry = s;
        const std::string* svg = string_of(s.get("svg"));
        if (svg && !svg->empty()) {
            std::optional<std::string> text;
            if (kSvgTag.test(*svg)) {
                text = *svg;
            } else if (!js_trim(*svg).empty() && js_trim(*svg).front() == '<') {
                const std::string* vb = string_of(s.get("viewBox"));
                text = "<svg viewBox=\"" + (vb ? *vb : std::string("0 0 48 48")) + "\">" + *svg
                    + "</svg>";
            } else {
                text = read(*svg);
            }
            if (!text) {
                result.issues.push_back({ true, "Cannot read " + *svg, "shapes." + id + ".svg" });
                continue;
            }
            auto art = sanitize_svg(*text, prefix + id + "-");
            if (!art) {
                result.issues.push_back(
                    { true, "Not an SVG with a viewBox or size", "shapes." + id + ".svg" });
                continue;
            }
            entry = s;
            entry.set("svg", art->body);
            entry.set("viewBox", art->view_box);
            const Json* sw = s.get("width");
            const Json* sh = s.get("height");
            entry.set("width",
                sw && !sw->is_null()
                    ? *sw
                    : Json(art->width != 0 && !std::isnan(art->width) ? art->width : 48.0));
            entry.set("height",
                sh && !sh->is_null()
                    ? *sh
                    : Json(art->height != 0 && !std::isnan(art->height) ? art->height : 48.0));
        }
        shapes.set(id, entry);
    }
    // A kind's drawing's parts, read and sanitised as shapes are.
    Json parts = Json::object();
    for (const auto& [id, p] : members(manifest.get("parts"))) {
        const std::string* svg = string_of(p.get("svg"));
        std::optional<std::string> text;
        if (svg && kSvgTag.test(*svg)) {
            text = *svg;
        } else if (svg && !svg->empty()) {
            text = read(*svg);
        }
        if (!text) {
            result.issues.push_back({ true, "Cannot read " + (svg ? *svg : std::string("the part")),
                "parts." + id + ".svg" });
            continue;
        }
        auto art = sanitize_svg(*text, prefix + "part-" + id + "-");
        if (!art) {
            result.issues.push_back(
                { true, "Not an SVG with a viewBox or size", "parts." + id + ".svg" });
            continue;
        }
        Json entry = Json::object();
        entry.set("svg", art->body);
        entry.set("viewBox", art->view_box);
        parts.set(id, entry);
    }
    Json fragments = Json::object();
    for (const auto& [id, f] : members(manifest.get("fragments"))) {
        std::string raw = js_string(f.get("text"));
        std::string path = js_trimmed(raw);
        std::optional<std::string> text
            = kDrawFile.test(path) ? read(path) : std::optional<std::string>(raw);
        if (!text) {
            result.issues.push_back({ true, "Cannot read " + raw, "fragments." + id + ".text" });
            continue;
        }
        Json entry = f;
        entry.set("text", kTrailingSpace.replace(*text, "", false));
        fragments.set(id, entry);
    }
    Json bundle(
        Json::Object { { "format", Json("diadraw-library") }, { "formatVersion", Json(1) } });
    for (const auto& [k, v] : manifest.as_object()) {
        bundle.set(k, v);
    }
    if (js_truthy(manifest.get("shapes"))) {
        bundle.set("shapes", shapes);
    }
    if (js_truthy(manifest.get("fragments"))) {
        bundle.set("fragments", fragments);
    }
    if (js_truthy(manifest.get("parts"))) {
        bundle.set("parts", parts);
    }
    for (auto& i : validate_fragments(bundle)) {
        result.issues.push_back(std::move(i));
    }
    LicenseCheck license = check_license(manifest);
    if (license.status == LicenseStatus::Disallowed) {
        result.issues.push_back({ true, license.reason, "license" });
    } else if (license.status != LicenseStatus::Allowed) {
        result.issues.push_back({ false,
            std::string("Licence ") + to_string(license.status) + ": " + license.reason
                + ". Fine for local use; not for shipping with DiaDraw.",
            "license" });
    }
    if (!has_error()) {
        result.bundle = std::move(bundle);
    }
    return result;
}

namespace {
    /// The JSON of a built library, by its format and the version of it: nothing for other text.
    std::optional<Json> bundle_json(std::string_view text)
    {
        auto value = Json::parse(text);
        if (!value || !value->is_object()) {
            return std::nullopt;
        }
        const std::string* format = string_of(value->get("format"));
        const Json* version = value->get("formatVersion");
        if (!format || *format != "diadraw-library" || !version || !version->is_number()
            || version->as_number() != 1) {
            return std::nullopt;
        }
        return std::move(*value);
    }

    /// Whether a bundle with the issue is not read. A theme with errors (one written in an older
    /// form) leaves the rest of the library usable: LibrarySet::theme_problem reports it where a
    /// document picks it.
    bool refuses_bundle(const ManifestIssue& issue)
    {
        return issue.error && !(issue.path && issue.path->starts_with("themes."));
    }
} // namespace

std::optional<Json> parse_bundle(std::string_view text)
{
    auto value = bundle_json(text);
    if (!value) {
        return std::nullopt;
    }
    const auto issues = validate_manifest(*value);
    if (std::any_of(issues.begin(), issues.end(), refuses_bundle)) {
        return std::nullopt;
    }
    return value;
}

std::optional<std::string> bundle_fault(std::string_view text)
{
    const auto value = bundle_json(text);
    if (!value) {
        return std::nullopt;
    }
    const auto issues = validate_manifest(*value);
    const auto first = std::find_if(issues.begin(), issues.end(), refuses_bundle);
    if (first == issues.end()) {
        return std::nullopt;
    }
    return first->path ? *first->path + ": " + first->message : first->message;
}

std::string serialize_bundle(const Json& bundle) { return bundle.dump_pretty(1) + "\n"; }

} // namespace dd::library

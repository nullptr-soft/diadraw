// Port of packages/library/src/set.ts: the libraries a document uses, and the kinds, lines,
// themes, notations and palette they give it, with their drawings made safe.

#include "diadraw/library/library.hpp"
#include "diadraw/library/builtin.hpp"

#include <algorithm>
#include <deque>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string_view>
#include <unordered_map>
#include <utility>

#include "diadraw/base/text.hpp"
#include "diadraw/model/json.hpp"
#include "library_json.hpp"
#include "svg_sanitize.hpp"

namespace dd::library {

namespace {

    /// The notation `alias:name` of the library under `alias`: its manifest entry, or null for a
    /// notation of another library, or one the library does not have.
    const Json* notation_entry(const Json* lib, std::string_view alias, std::string_view notation)
    {
        auto dot = notation.find(':');
        if (!lib || dot == std::string_view::npos || notation.substr(0, dot) != alias) {
            return nullptr;
        }
        const Json* notations = lib->get("notations");
        const Json* entry = notations && notations->is_object()
            ? notations->get(notation.substr(dot + 1))
            : nullptr;
        return entry && entry->is_object() ? entry : nullptr;
    }

    /// Whether a notation draws the view's elements and lines in draw_in_notation's ways: it moves,
    /// leaves out or adds them, orders a table's rows, or draws a fact a line gives its target.
    bool redraws(const Json& lib, const Json& notation)
    {
        const auto given = given_facts(lib);
        for (const auto& [_, k] : members(notation.get("kinds"))) {
            if (!k.is_object()) {
                continue;
            }
            if (js_truthy(k.get("attached")) || js_truthy(k.get("hidden"))
                || js_truthy(k.get("keyArea"))) {
                return true;
            }
            for (const auto& [fact, look] : members(k.get("factStyles"))) {
                if (given.count(fact)) {
                    return true;
                }
            }
        }
        for (const auto& [_, r] : members(notation.get("relationships"))) {
            if (r.is_object() && (js_truthy(r.get("node")) || js_truthy(r.get("nest")))) {
                return true;
            }
        }
        return false;
    }

    /// A notation's drawing of the kind `id` (in `group`, `kinds` or `relationships`) laid over the
    /// kind's own entry, without the keys that are the kind's own; nullopt when it does not draw
    /// it.
    std::optional<Json> drawn_by(
        const Json& entry, const Json* notation, const char* group, std::string_view id)
    {
        const Json* drawings = notation ? notation->get(group) : nullptr;
        const Json* over = drawings && drawings->is_object() ? drawings->get(id) : nullptr;
        if (!over || !over->is_object()) {
            return std::nullopt;
        }
        return laid_over(entry, *over,
            std::string_view(group) == "relationships" ? relationship_kinds_own : kinds_own);
    }

} // namespace

// ── drawings ──────────────────────────────────────────────────────────────────────────────────

namespace {

    /// Drawings already sanitised, by id prefix and source text, in two generations: when the young
    /// one fills it becomes the old one, and a drawing found in the old one moves to the young. A
    /// working set up to the budget then stays cached however often a palette cycles through it.
    class DrawingCache {
    public:
        using Key = std::pair<std::string_view, std::string_view>; ///< prefix, source

        std::optional<std::string> find(Key key)
        {
            std::lock_guard lock(mutex_);
            if (auto it = young_.find(key); it != young_.end()) {
                return value(it->first, it->second);
            }
            auto it = old_.find(key);
            if (it == old_.end()) {
                return std::nullopt;
            }
            auto node = old_.extract(it);
            std::string clean = value(node.key(), node.mapped());
            make_room(cost(node.key(), node.mapped()));
            bytes_ += cost(node.key(), node.mapped());
            young_.insert(std::move(node));
            return clean;
        }
        void add(Key key, const std::string& clean)
        {
            std::lock_guard lock(mutex_);
            // Most drawings (every one without ids) come out as they went in: those keep no copy.
            std::optional<std::string> stored;
            if (clean != key.second) {
                stored = clean;
            }
            Owned owned(key.first, key.second);
            std::size_t size = cost(owned, stored);
            make_room(size);
            if (young_.try_emplace(std::move(owned), std::move(stored)).second) {
                bytes_ += size;
            }
        }

    private:
        /// Bytes of keys and results per generation: room for the drawings of every library a
        /// document is likely to use at once (the largest draw.io set is about 2 MB).
        static constexpr std::size_t kBudget = 16u << 20;
        using Owned = std::pair<std::string, std::string>;
        /// The sanitised drawing; nullopt when it is the source itself.
        using Stored = std::optional<std::string>;
        struct Hash {
            using is_transparent = void;
            std::size_t operator()(Key k) const
            {
                std::size_t h = std::hash<std::string_view> { }(k.first);
                std::size_t g = std::hash<std::string_view> { }(k.second);
                return h
                    ^ (g + static_cast<std::size_t>(0x9e3779b97f4a7c15ull) + (h << 6) + (h >> 2));
            }
            std::size_t operator()(const Owned& k) const { return (*this)(Key(k.first, k.second)); }
        };
        struct Equal {
            using is_transparent = void;
            static Key view(const Owned& k) { return { k.first, k.second }; }
            static Key view(Key k) { return k; }
            template <class A, class B> bool operator()(const A& a, const B& b) const
            {
                return view(a) == view(b);
            }
        };
        using Map = std::unordered_map<Owned, Stored, Hash, Equal>;

        static std::string value(const Owned& key, const Stored& stored)
        {
            return stored ? *stored : key.second;
        }
        static std::size_t cost(const Owned& key, const Stored& stored)
        {
            return key.first.size() + key.second.size() + (stored ? stored->size() : 0);
        }
        void make_room(std::size_t size)
        {
            if (bytes_ + size <= kBudget) {
                return;
            }
            old_ = std::move(young_);
            young_ = Map();
            bytes_ = 0;
        }

        std::mutex mutex_;
        Map young_, old_;
        std::size_t bytes_ = 0;
    };

    /// A shape's drawing as it may be inlined into a page. `lib build` sanitises drawings, but a
    /// bundle from disk, `lib add` or the web app's `addLibrary` was built by whoever made it, so
    /// every drawing is sanitised again on its way out, its ids prefixed so they cannot take over
    /// the page's own (markers, other drawings). Drawings come back on every render, so the results
    /// are cached; sanitising itself runs outside the lock.
    std::string safe_drawing(std::string_view svg, std::string_view prefix)
    {
        static DrawingCache cache;
        if (auto hit = cache.find({ prefix, svg })) {
            return std::move(*hit);
        }
        std::string clean = sanitize_svg_body(svg, prefix);
        cache.add({ prefix, svg }, clean);
        return clean;
    }

    /// `lib-<alias>-<shape>-`, kept to letters, digits and `_xx` codes, which ids and `url(#…)`
    /// take as they are.
    std::string drawing_prefix(std::string_view alias, std::string_view id)
    {
        std::string out = "lib-";
        for (std::string_view part : { alias, id }) {
            for (char c : part) {
                if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
                    out += c;
                } else { // `_` and its hex code, so `a.b` and `a_b` stay apart
                    constexpr char kHex[] = "0123456789abcdef";
                    auto u = static_cast<unsigned char>(c);
                    out += '_';
                    out += kHex[u >> 4];
                    out += kHex[u & 15];
                }
            }
            out += '-';
        }
        return out;
    }

    /// A library's recolourable colour: `#rgb` to `#rrggbbaa` or a colour name. Anything else could
    /// match across the drawing's markup when the renderer swaps colours as text.
    bool plain_color(std::string_view c)
    {
        auto letter = [](char ch) { return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z'); };
        auto hex = [](char ch) {
            return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F');
        };
        if (c.empty()) {
            return false;
        }
        if (c[0] != '#') {
            return std::all_of(c.begin(), c.end(), letter);
        }
        std::size_t digits = c.size() - 1;
        return (digits == 3 || digits == 4 || digits == 6 || digits == 8)
            && std::all_of(c.begin() + 1, c.end(), hex);
    }

} // namespace

// ── the libraries a document uses ──────────────────────────────────────────────────────────────

struct LibrarySet::KindCache {
    std::mutex mutex;
    std::map<std::string, KindArt, std::less<>> kinds; // only refs that are kinds
};

LibrarySet::LibrarySet()
    : kind_cache_(std::make_shared<KindCache>())
{
}

LibrarySet::LibrarySet(std::vector<ResolvedLibrary> libraries)
    : libraries_(std::move(libraries))
    , kind_cache_(std::make_shared<KindCache>())
{
    for (const auto& l : libraries_) {
        bool found = false;
        for (auto& [alias, bundle] : by_alias_) {
            if (alias == l.use.alias) {
                bundle = l.bundle;
                found = true;
            }
        }
        if (!found) {
            by_alias_.emplace_back(l.use.alias, l.bundle);
        }
    }
    auto is_set = [](const Json* v) {
        return v && v->is_string() && (v->as_string() == "category" || v->as_string() == "arc");
    };
    auto draws = [&](const ResolvedLibrary& l) {
        if (!l.bundle) {
            return false;
        }
        for (const char* section : { "kinds", "shapes" }) {
            if (const Json* entries = l.bundle->get(section); entries && entries->is_object()) {
                for (const auto& [_, entry] : entries->as_object()) {
                    if (is_set(entry.get("base")) || is_set(entry.get("outline"))
                        || is_set(entry.get("shape"))) {
                        return true;
                    }
                }
            }
        }
        return false;
    };
    draws_sets_ = std::ranges::any_of(libraries_, draws); // stops at the first one
}

std::vector<std::string> LibrarySet::aliases() const
{
    std::vector<std::string> out;
    for (const auto& [alias, _] : by_alias_) {
        out.push_back(alias);
    }
    return out;
}

LibraryLookup LibrarySet::lookup() const
{
    auto self = std::make_shared<LibrarySet>(*this);
    return [self](std::string_view alias) { return self->library(alias); };
}

KindBaseResolver LibrarySet::kind_bases() const
{
    auto self = std::make_shared<LibrarySet>(*this);
    return { [self](const std::string& ref) { return self->kind_base(ref); }, { },
        [self](const std::string& ref) { return self->kind_can_contain(ref); } };
}

const Json* LibrarySet::library(std::string_view alias) const
{
    for (const auto& [a, bundle] : by_alias_) {
        if (a == alias) {
            return bundle.get();
        }
    }
    return nullptr;
}

std::string LibrarySet::dependency_ref(const Json& lib, std::string_view ref) const
{
    auto dot = ref.find(':');
    std::string dep_alias(ref.substr(0, dot));
    std::string id(dot == std::string_view::npos ? std::string_view() : ref.substr(dot + 1));
    std::optional<std::string> name;
    for (const auto& [d, _] : members(lib.get("dependencies"))) {
        if (default_library_alias(d) == dep_alias) {
            name = d;
            break;
        }
    }
    std::string alias = dep_alias;
    if (name) {
        for (const auto& l : libraries_) {
            const std::string* n = string_of(l.bundle->get("name"));
            if (n && *n == *name) {
                alias = l.use.alias;
                break;
            }
        }
    }
    return alias + ':' + id;
}

std::optional<Art> LibrarySet::art(std::string_view ref, int depth) const
{
    auto dot = ref.find(':');
    if (dot == std::string_view::npos || dot == 0 || depth > 4) {
        return std::nullopt;
    }
    std::string alias(ref.substr(0, dot));
    std::string id(ref.substr(dot + 1));
    const Json* lib = library(alias);
    if (!lib) {
        return std::nullopt;
    }
    const Json* shapes = lib->get("shapes");
    if (const Json* shape = shapes ? shapes->get(id) : nullptr; js_truthy(shape)) {
        Art art;
        if (js_truthy(shape->get("svg"))) {
            const std::string* svg = string_of(shape->get("svg"));
            std::string prefix = drawing_prefix(alias, id);
            art.shape.body = svg ? safe_drawing(*svg, prefix)
                                 : safe_drawing(js_string(shape->get("svg")), prefix);
        }
        if (js_truthy(shape->get("viewBox"))) {
            art.shape.view_box = js_string(shape->get("viewBox"));
        }
        if (js_truthy(shape->get("base"))) {
            art.shape.base = js_string(shape->get("base"));
        }
        if (js_truthy(shape->get("width"))) {
            art.shape.width = js_number(shape->get("width"));
        }
        if (js_truthy(shape->get("height"))) {
            art.shape.height = js_number(shape->get("height"));
        }
        art.kind = kind_ref(*lib, alias, shape->get("kind"));
        const std::string* position = string_of(shape->get("labelPosition"));
        art.shape.label_inside = position && *position == "inside";
        if (const Json* colors = lib->get("colors"); js_truthy(colors)) {
            for (const auto& c : colors->get("fill") && colors->get("fill")->is_array()
                    ? colors->get("fill")->as_array()
                    : Json::Array { }) {
                if (std::string color = js_string(&c); plain_color(color)) {
                    art.shape.fill_colors.push_back(std::move(color));
                }
            }
            for (const auto& c : colors->get("stroke") && colors->get("stroke")->is_array()
                    ? colors->get("stroke")->as_array()
                    : Json::Array { }) {
                if (std::string color = js_string(&c); plain_color(color)) {
                    art.shape.stroke_colors.push_back(std::move(color));
                }
            }
        }
        const Json* label = shape->get("label");
        art.label = label && !label->is_null() ? js_string(label) : title_case(id);
        return art;
    }
    const Json* composites = lib->get("composites");
    if (const Json* composite = composites ? composites->get(id) : nullptr; js_truthy(composite)) {
        std::string body;
        const Json* parts = composite->get("parts");
        if (parts && parts->is_array()) {
            for (const auto& part : parts->as_array()) {
                std::string shape = js_string(part.get("shape"));
                auto inner = art(shape.find(':') != std::string::npos ? dependency_ref(*lib, shape)
                                                                      : alias + ':' + shape,
                    depth + 1);
                if (!inner || !inner->shape.body || inner->shape.body->empty()) {
                    continue;
                }
                std::string view_box = inner->shape.view_box
                    ? *inner->shape.view_box
                    : "0 0 " + js_number_string(inner->shape.width.value_or(48)) + " "
                        + js_number_string(inner->shape.height.value_or(48));
                auto attr = [](const std::string& v) { return escape_xml(v); };
                body += "<svg x=\"" + attr(js_string(part.get("x"))) + "\" y=\""
                    + attr(js_string(part.get("y"))) + "\" width=\""
                    + attr(js_string(part.get("width"))) + "\" height=\""
                    + attr(js_string(part.get("height"))) + "\" viewBox=\"" + attr(view_box)
                    + "\" preserveAspectRatio=\"xMidYMid meet\">" + *inner->shape.body + "</svg>";
            }
        }
        Art out;
        out.shape.body = body;
        out.shape.view_box = "0 0 " + js_string(composite->get("width")) + " "
            + js_string(composite->get("height"));
        out.shape.width = js_number(composite->get("width"));
        out.shape.height = js_number(composite->get("height"));
        out.kind = kind_ref(*lib, alias, composite->get("kind"));
        const Json* label = composite->get("label");
        out.label = label && !label->is_null() ? js_string(label) : title_case(id);
        return out;
    }
    if (const Json* open = lib->get("open"); js_truthy(open)) {
        Art out;
        const Json* base = open->get("base");
        out.shape.base = base && !base->is_null() ? js_string(base) : "image";
        out.kind = kind_ref(*lib, alias, open->get("kind"));
        out.label = title_case(id);
        return out;
    }
    return std::nullopt;
}

namespace {

    /// A manifest's `factStyles`: fact → the style keys it adds when it holds.
    std::vector<std::pair<std::string, Style>> fact_styles(const Json* entry)
    {
        std::vector<std::pair<std::string, Style>> out;
        for (const auto& [fact, look] : members(entry)) {
            Style style;
            for (const auto& [key, v] : members(&look)) {
                // Not `kindText` (see kind_entry).
                if (const std::string* value = string_of(&v); value && key != "kindText") {
                    style.set(key, *value);
                }
            }
            out.emplace_back(fact, std::move(style));
        }
        return out;
    }

} // namespace

// What the manifest entry says, built once per kind and notation: the renderer, layout and
// analysis call it per element. Facts are kind_facts(), computed where they are read.
std::optional<KindArt> LibrarySet::kind(std::string_view ref, std::string_view notation) const
{
    if (!kind_cache_) {
        return kind_entry(ref, notation); // a moved-from set
    }
    // Kept by the kind and the notation it is drawn in (none, or `alias:name`).
    std::string key(ref);
    if (!notation.empty()) {
        key += '\n';
        key += notation;
    }
    {
        std::lock_guard lock(kind_cache_->mutex);
        if (auto it = kind_cache_->kinds.find(key); it != kind_cache_->kinds.end()) {
            return it->second;
        }
    }
    // Built outside the lock, as safe_drawing does; a kind built twice at once is the same kind.
    std::optional<KindArt> built = kind_entry(ref, notation);
    // A ref that is no kind is not kept: a long-lived set sees every kind typed on the way.
    if (!built) {
        return built;
    }
    std::lock_guard lock(kind_cache_->mutex);
    return kind_cache_->kinds.emplace(std::move(key), std::move(*built)).first->second;
}

bool LibrarySet::has_kind(std::string_view ref) const
{
    auto dot = ref.find(':');
    if (dot == std::string_view::npos || dot == 0) {
        return false;
    }
    const Json* lib = library(ref.substr(0, dot));
    if (!lib) {
        return false;
    }
    const std::string id(ref.substr(dot + 1));
    const Json* kinds = lib->get("kinds");
    if (const Json* k = kinds ? kinds->get(id) : nullptr; js_truthy(k) && k->is_object()) {
        return true;
    }
    const Json* shapes = lib->get("shapes");
    const Json* shape = shapes && shapes->is_object() ? shapes->get(id) : nullptr;
    return shape && shape->is_object() && js_truthy(shape->get("kind"));
}

std::optional<std::string> LibrarySet::kind_base(std::string_view ref) const
{
    auto dot = ref.find(':');
    if (dot == std::string_view::npos || dot == 0) {
        return std::nullopt;
    }
    std::string alias(ref.substr(0, dot));
    const Json* lib = library(alias);
    if (!lib) {
        return std::nullopt;
    }
    const std::string id(ref.substr(dot + 1));
    const Json* kinds = lib->get("kinds");
    if (const Json* k = kinds ? kinds->get(id) : nullptr; js_truthy(k) && k->is_object()) {
        auto base = kind_ref(*lib, alias, k->get("kind"));
        if (base && *base == ref) {
            return std::nullopt; // built on itself, as kind_entry reads it
        }
        return base;
    }
    const Json* shapes = lib->get("shapes");
    const Json* shape = shapes && shapes->is_object() ? shapes->get(id) : nullptr;
    if (!shape || !shape->is_object() || !js_truthy(shape->get("kind"))) {
        return std::nullopt;
    }
    return kind_ref(*lib, alias, shape->get("kind"));
}

std::optional<bool> LibrarySet::kind_can_contain(std::string_view ref) const
{
    const auto dot = ref.find(':');
    const Json* lib = dot == std::string_view::npos ? nullptr : library(ref.substr(0, dot));
    const Json* kinds = lib ? lib->get("kinds") : nullptr;
    const Json* k = kinds && kinds->is_object() ? kinds->get(ref.substr(dot + 1)) : nullptr;
    return k ? said_can_contain(*k) : std::nullopt;
}

std::vector<FactSpec> LibrarySet::kind_facts(std::string_view ref) const
{
    auto lookup = [this](std::string_view alias) { return library(alias); };
    auto bases = [this](const std::string& r) { return kind_base(r); };
    return element_fact_specs({ }, ref, lookup, bases);
}

std::optional<KindArt> LibrarySet::kind_entry(std::string_view ref, std::string_view notation) const
{
    auto dot = ref.find(':');
    if (dot == std::string_view::npos || dot == 0) {
        return std::nullopt;
    }
    std::string alias(ref.substr(0, dot));
    std::string id(ref.substr(dot + 1));
    const Json* lib = library(alias);
    const Json* kinds = lib ? lib->get("kinds") : nullptr;
    const Json* k = kinds ? kinds->get(id) : nullptr;
    // The notation's drawings, laid over this kind and over the kinds it is built on.
    const Json* drawing = notation.empty() ? nullptr : notation_entry(lib, alias, notation);
    // Stable addresses for the kinds a drawing is laid over; made only with a notation, as this
    // runs for every element on every layout.
    std::optional<std::deque<Json>> drawn_kinds;
    auto drawn = [&](const Json* entry, std::string_view kind_id) -> const Json* {
        if (!drawing || !entry || !entry->is_object()) {
            return entry;
        }
        auto over = drawn_by(*entry, drawing, "kinds", kind_id);
        if (!over) {
            return entry;
        }
        if (!drawn_kinds) {
            drawn_kinds.emplace();
        }
        return &drawn_kinds->emplace_back(std::move(*over));
    };
    const Json* const own_entry = k; // the manifest's own, for telling a cycle
    k = drawn(k, id);
    if (!js_truthy(k) || !k->is_object()) {
        // A shape that says which kind of element it draws is a kind too: `team.store "Orders"`
        // draws the shape, as `database "Orders" shape team.store` does.
        const Json* shapes = lib ? lib->get("shapes") : nullptr;
        const Json* shape = shapes && shapes->is_object() ? shapes->get(id) : nullptr;
        if (!shape || !shape->is_object() || !js_truthy(shape->get("kind"))) {
            return std::nullopt;
        }
        KindArt out;
        out.shape = std::string(ref);
        out.base = kind_ref(*lib, alias, shape->get("kind"));
        out.notation = js_string(lib->get("name"));
        out.notation += ':';
        out.notation += id;
        // Its outline is that of the kind it draws: a user task's is a task's.
        // kind_ref qualified it, so it is this library's own: read its `base` without building a
        // second KindArt (this runs for every BPMN element on every re-layout).
        if (out.base && out.base->find(':') != std::string::npos && kinds) {
            if (const std::string* drawn_id = string_of(shape->get("kind"))) {
                if (const Json* drawn_kind = kinds->get(*drawn_id)) {
                    if (const std::string* b = string_of(drawn_kind->get("base"));
                        b && !b->empty()) {
                        out.outline = *b;
                    }
                }
            }
        }
        if (!out.outline && out.base) {
            out.outline = kind_shape(*out.base); // a built-in kind's
        }
        // And its compartments, as lowering reads them (manifest_kind_compartments): the drawn
        // kind's whole KindArt only when it has any, which most shapes' kinds do not.
        if (out.base && out.base->find(':') != std::string::npos) {
            if (const std::string* drawn_id = string_of(shape->get("kind"))) {
                if (auto names = manifest_kind_compartments(*lib, *drawn_id);
                    names && !names->empty()) {
                    if (auto drawn_art = this->kind(*out.base)) {
                        out.compartments = std::move(drawn_art->compartments);
                    }
                }
            }
        }
        const std::string* label = string_of(shape->get("label"));
        out.label = label && !label->empty() ? *label : title_case(id);
        return out;
    }
    auto text = [&](const char* key) -> std::optional<std::string> {
        const std::string* v = string_of(k->get(key));
        return v && !v->empty() ? std::optional<std::string>(*v) : std::nullopt;
    };
    KindArt out;
    // `base` is the outline either way: what a shape-less kind draws, and what layout and the
    // exporters use for a kind drawn by a library shape.
    out.outline = text("base");
    const std::optional<std::string> own_shape = text("shape");
    // A shape of this library, or a dependency's (`dep:shape`).
    auto qualify_shape = [&](const std::string& shape) {
        return shape.find(':') == std::string::npos ? alias + ':' + shape
                                                    : dependency_ref(*lib, shape);
    };
    if (own_shape) {
        out.shape = qualify_shape(*own_shape);
    } else {
        out.shape = out.outline;
    }
    out.fill = text("fill");
    out.stroke = text("stroke");
    out.text = text("fontColor");
    out.stereotype = text("stereotype");
    out.label = text("label").value_or(title_case(id));
    auto size = [](const Json& of, const char* key) -> std::optional<double> {
        const Json* v = of.get(key);
        return v && v->is_number() && v->as_number() > 0 ? std::optional<double>(v->as_number())
                                                         : std::nullopt;
    };
    out.width = size(*k, "width");
    out.height = size(*k, "height");
    const Json* hide = k->get("hideName");
    out.hide_name = hide && hide->is_bool() && hide->as_bool();
    const Json* kind_label = k->get("kindLabel");
    out.kind_label = kind_label && kind_label->is_bool() && kind_label->as_bool();
    const Json* closed = k->get("closed");
    out.closed = closed && closed->is_bool() && closed->as_bool();
    out.can_contain = said_can_contain(*k);
    const Json* attached = k->get("attached");
    out.attached = attached && attached->is_bool() && attached->as_bool();
    const Json* hidden = k->get("hidden");
    out.hidden = hidden && hidden->is_bool() && hidden->as_bool();
    out.key_area = text("keyArea");
    // The compartments a manifest kind declares, in order.
    auto compartments_of = [](const Json& of) {
        std::vector<KindCompartment> list;
        if (const Json* entries = of.get("compartments"); entries && entries->is_array()) {
            for (const Json& entry : entries->as_array()) {
                const std::string* name = compartment_entry_name(entry);
                if (!name || !is_compartment_name(*name)) {
                    continue;
                }
                KindCompartment c;
                c.name = *name;
                if (entry.is_object()) {
                    if (const std::string* title = string_of(entry.get("title"));
                        title && !title->empty()) {
                        c.title = *title;
                    }
                    const Json* keep = entry.get("keepEmpty");
                    c.keep_empty = keep && keep->is_bool() && keep->as_bool();
                    const std::string* placement = string_of(entry.get("placement"));
                    c.corner = placement && *placement == "corner";
                }
                list.push_back(std::move(c));
            }
        }
        return list;
    };
    out.compartments = compartments_of(*k);
    for (const auto& [key, v] : members(k->get("style"))) {
        // Not `kindText`: hiding the kind's text is the document's, as `lib build` says, and the
        // layout sizes a box by the document's blocks and kinds alone, so a library's would leave
        // room for text it hides.
        if (const std::string* value = string_of(&v); value && key != "kindText") {
            out.style.set(key, *value);
        }
    }
    for (const auto& [fact, m] : members(k->get("marks"))) {
        const std::string* mark_text = string_of(m.get("text"));
        out.marks.push_back({ fact, mark_text ? *mark_text : std::string() });
    }
    out.fact_styles = fact_styles(k->get("factStyles"));
    out.notation = js_string(lib->get("name"));
    out.notation += ':';
    out.notation += id;
    // The kind it is built on (`process` for `fc:merge`, `fc:data` for `fc:tape`), so that a style
    // block or a selector for that kind reaches it; a kind without an outline of its own draws that
    // kind's.
    if (const std::string* built_on = string_of(k->get("kind")); built_on && *built_on != id) {
        out.base = kind_ref(*lib, alias, k->get("kind"));
    }
    if (!out.outline && out.base) {
        // The nearest look up the kinds it is built on: the first of this library's own (which win,
        // as in kind_ref) with a `shape` or a `base`, else a built-in kind's outline. At most as
        // many steps as the library has kinds, so a cycle ends.
        std::optional<std::string> inherited_shape;
        const Json* at = k;
        for (std::size_t steps = kinds->as_object().size(); steps > 0; --steps) {
            const std::string* up = string_of(at->get("kind"));
            if (!up || up->empty()) {
                break;
            }
            const Json* parent = drawn(kinds->get(*up), *up);
            if (!parent || !parent->is_object()) {
                out.outline = kind_shape(*up);
                break;
            }
            const std::string* outline = string_of(parent->get("base"));
            const std::string* shape = string_of(parent->get("shape"));
            if (outline && !outline->empty()) {
                out.outline = *outline;
            }
            // The nearest shape wins, but the outline (layout, hit-testing, exports) still comes
            // from further up.
            if (!inherited_shape && shape && !shape->empty()) {
                inherited_shape = qualify_shape(*shape);
            }
            if (out.outline) {
                break;
            }
            at = parent;
        }
        if (!own_shape) {
            out.shape = inherited_shape ? inherited_shape : out.outline;
        }
    }
    if (out.base) {
        // What else it takes from this library's kinds it is built on, as a document's kind does
        // from its base: the nearest size (width and height together) and hideName, and their
        // compartments before its own (one it repeats keeps the base's place, which
        // validate_manifest warns about). Bounded by the number of kinds, so a cycle ends.
        bool hide_set = hide && hide->is_bool();
        bool kind_label_set = kind_label && kind_label->is_bool();
        const Json* at = own_entry; // the manifest's own entries, compared to stop at a cycle
        for (std::size_t steps = kinds->as_object().size(); steps > 0; --steps) {
            const std::string* up = string_of(at->get("kind"));
            if (!up || up->empty()) {
                break;
            }
            const Json* own_parent = kinds->get(*up);
            // A kind built on its own name, which validate_manifest rejects, or a cycle: stop.
            if (!own_parent || !own_parent->is_object() || own_parent == own_entry
                || own_parent == at) {
                break;
            }
            const Json* parent = drawn(own_parent, *up);
            if (!out.width && !out.height) { // a size goes as a pair
                out.width = size(*parent, "width");
                out.height = size(*parent, "height");
            }
            if (const Json* h = parent->get("hideName"); !hide_set && h && h->is_bool()) {
                out.hide_name = h->as_bool();
                hide_set = true;
            }
            if (const Json* l = parent->get("kindLabel"); !kind_label_set && l && l->is_bool()) {
                out.kind_label = l->as_bool();
                kind_label_set = true;
            }
            std::vector<KindCompartment> theirs = compartments_of(*parent);
            std::erase_if(out.compartments, [&](const KindCompartment& o) {
                return std::ranges::any_of(
                    theirs, [&](const KindCompartment& c) { return o.name == c.name; });
            });
            out.compartments.insert(out.compartments.begin(),
                std::make_move_iterator(theirs.begin()), std::make_move_iterator(theirs.end()));
            at = own_parent;
        }
    }
    const Json* abstract = k->get("abstract");
    out.abstract = abstract && abstract->is_bool() && abstract->as_bool();
    const Json* on = k->get("on");
    out.sits_on = on && on->is_bool() && on->as_bool();
    if (const Json* own = k->get("drawing"); own && own->is_object()) {
        out.drawing
            = std::make_shared<const KindDrawing>(kind_drawing(*lib, alias, kinds, id, *own));
    }
    return out;
}

KindDrawing LibrarySet::kind_drawing(const Json& lib, const std::string& alias, const Json* kinds,
    const std::string& id, const Json& drawing)
{
    KindDrawing out;
    auto number = [&](const Json* v, double fallback) {
        return v && v->is_number() ? v->as_number() : fallback;
    };
    out.width = number(drawing.get("width"), 48);
    out.height = number(drawing.get("height"), 48);
    const std::string* position = string_of(drawing.get("labelPosition"));
    out.label_inside = position && *position == "inside";
    if (const Json* row = drawing.get("row"); row && row->is_object()) {
        out.row_x = number(row->get("x"), out.width / 2);
        out.row_y = number(row->get("y"), out.height / 2);
        out.row_step = number(row->get("step"), 16);
    }
    const Json* parts = lib.get("parts");
    auto body_of = [&](const std::string& part, const Json* entry) -> std::optional<std::string> {
        const std::string* svg = entry ? string_of(entry->get("svg")) : nullptr;
        if (!svg) {
            return std::nullopt;
        }
        return safe_drawing(*svg, drawing_prefix(alias, "part_" + part));
    };
    const Json* layers = drawing.get("layers");
    if (!layers || !layers->is_array()) {
        return out;
    }
    for (const Json& l : layers->as_array()) {
        const std::string* name = string_of(l.get("part"));
        if (!name) {
            continue;
        }
        DrawingLayer layer;
        const auto open = name->find('{');
        const auto close = open == std::string::npos ? std::string::npos : name->find('}', open);
        if (close == std::string::npos) {
            if (auto body = body_of(*name, parts ? parts->get(*name) : nullptr)) {
                layer.bodies.emplace_back("", std::move(*body));
            }
        } else {
            // One body per value: the parts whose names fill the `{fact}` with a word.
            layer.fact = name->substr(open + 1, close - open - 1);
            const std::string_view prefix = std::string_view(*name).substr(0, open);
            const std::string_view suffix = std::string_view(*name).substr(close + 1);
            for (const auto& [part, entry] : members(parts)) {
                if (part.size() <= prefix.size() + suffix.size() || !part.starts_with(prefix)
                    || !part.ends_with(suffix)) {
                    continue;
                }
                std::string value
                    = part.substr(prefix.size(), part.size() - prefix.size() - suffix.size());
                if (value.find('_') != std::string::npos) {
                    continue; // `marker_timer_filled` is no `marker_{trigger}`
                }
                if (auto body = body_of(part, &entry)) {
                    layer.bodies.emplace_back(std::move(value), std::move(*body));
                }
            }
        }
        for (const auto& [fact, values] : members(l.get("if"))) {
            std::vector<std::string> allowed;
            if (values.is_array()) {
                for (const auto& v : values.as_array()) {
                    if (const std::string* word = string_of(&v)) {
                        allowed.push_back(*word);
                    }
                }
            } else if (const std::string* word = string_of(&values)) {
                allowed.push_back(*word);
            }
            layer.when.emplace_back(fact, std::move(allowed));
        }
        for (const auto& [key, value] : members(l.get("unlessStyle"))) {
            if (const std::string* v = string_of(&value)) {
                layer.unless_style.emplace_back(key, *v);
            }
        }
        const Json* row = l.get("row");
        layer.row = row && row->is_bool() && row->as_bool();
        out.layers.push_back(std::move(layer));
    }
    // The defaults of the facts it declares, then of those of the kinds it is built on: the
    // nearest declaration of a fact wins.
    std::set<std::string, std::less<>> seen_kinds;
    std::string at = id;
    while (kinds && !at.empty() && seen_kinds.insert(at).second) {
        const Json* k = kinds->get(at);
        if (!k || !k->is_object()) {
            break;
        }
        for (const auto& [fact, spec] : members(k->get("facts"))) {
            if (std::ranges::any_of(out.defaults, [&](const auto& d) { return d.first == fact; })) {
                continue;
            }
            const Json* d = spec.get("default");
            if (d && d->is_bool()) {
                out.defaults.emplace_back(fact, d->as_bool() ? "true" : "false");
            } else if (const std::string* word = string_of(d)) {
                out.defaults.emplace_back(fact, *word);
            }
        }
        const std::string* base = string_of(k->get("kind"));
        at = base ? *base : std::string();
    }
    return out;
}

std::optional<std::string> LibrarySet::kind_ref(
    const Json& lib, const std::string& alias, const Json* kind) const
{
    if (!js_truthy(kind)) {
        return std::nullopt;
    }
    std::string id = js_string(kind);
    const Json* kinds = lib.get("kinds");
    // A library's own kind wins over a built-in kind of the same name.
    if (js_truthy(kinds ? kinds->get(id) : nullptr)) {
        return alias + ':' + id;
    }
    return id;
}

std::optional<std::string> LibrarySet::renamed(
    std::string_view ref, bool relationship, bool kind_only) const
{
    auto dot = ref.find(':');
    if (dot == std::string_view::npos) {
        return std::nullopt;
    }
    const Json* lib = library(ref.substr(0, dot));
    if (!lib) {
        return std::nullopt;
    }
    return renamed_spelling(*lib, relationship, ref.substr(dot + 1), ref.substr(0, dot), kind_only);
}

std::vector<std::string> LibrarySet::kinds_built_on(std::string_view ref) const
{
    std::vector<std::string> out;
    auto dot = ref.find(':');
    if (dot == std::string_view::npos) {
        return out;
    }
    const std::string alias(ref.substr(0, dot));
    const Json* lib = library(alias);
    const Json* kinds = lib ? lib->get("kinds") : nullptr;
    for (const auto& [id, k] : members(kinds)) {
        const Json* abstract = k.get("abstract");
        if (abstract && abstract->is_bool() && abstract->as_bool()) {
            continue;
        }
        // Built on it directly or through other kinds of the library.
        std::set<std::string, std::less<>> seen;
        for (const std::string* base = string_of(k.get("kind"));
            base && seen.insert(*base).second;) {
            if (alias + ':' + *base == ref) {
                out.push_back(alias + ':' + id);
                break;
            }
            const Json* next = kinds->get(*base);
            base = next ? string_of(next->get("kind")) : nullptr;
        }
    }
    return out;
}

ShapeResolver LibrarySet::resolver() const
{
    auto self = std::make_shared<LibrarySet>(*this);
    return [self](const std::string& ref) -> std::optional<ShapeArt> {
        auto a = self->art(ref);
        return a ? std::optional<ShapeArt>(a->shape) : std::nullopt;
    };
}

namespace {
    /// The first error the manifest check finds in the theme `id` of a library, if any.
    std::optional<std::string> theme_error(const Json& lib, std::string_view id)
    {
        const std::string prefix = "themes." + std::string(id);
        for (const auto& issue : validate_manifest(lib)) {
            if (issue.error && issue.path
                && (*issue.path == prefix || issue.path->starts_with(prefix + "."))) {
                return issue.message;
            }
        }
        return std::nullopt;
    }

    /// A library's theme entry, when it has one by that name.
    const Json* theme_entry(const Json* lib, std::string_view id)
    {
        const Json* themes = lib ? lib->get("themes") : nullptr;
        const Json* entry = themes && themes->is_object() ? themes->get(id) : nullptr;
        return entry && entry->is_object() ? entry : nullptr;
    }
} // namespace

std::optional<std::string> LibrarySet::theme_problem(std::string_view ref) const
{
    auto dot = ref.find(':');
    if (dot == std::string_view::npos) {
        return std::nullopt;
    }
    const Json* lib = library(ref.substr(0, dot));
    if (!lib) {
        return std::nullopt; // the `import` is what is reported
    }
    if (!theme_entry(lib, ref.substr(dot + 1))) {
        return "No theme \"" + std::string(ref) + "\" in its library";
    }
    if (theme(ref)) {
        return std::nullopt;
    }
    auto error = theme_error(*lib, ref.substr(dot + 1));
    return "The library's theme \"" + std::string(ref) + "\" cannot be read"
        + (error ? ": " + *error + " (the library needs an update)" : "");
}

std::optional<ThemeDef> LibrarySet::theme(std::string_view ref) const
{
    auto dot = ref.find(':');
    if (dot == std::string_view::npos) {
        return std::nullopt;
    }
    std::string alias(ref.substr(0, dot));
    std::string id(ref.substr(dot + 1));
    const Json* lib = library(alias);
    const Json* entry = theme_entry(lib, id);
    if (!entry) {
        return std::nullopt;
    }
    // The old spelling (`nodes`, `edge`, `edgeText`) is not read: such a theme is not drawn half.
    for (const char* old : { "nodes", "edge", "edgeText" }) {
        if (entry->get(old)) {
            return std::nullopt;
        }
    }
    const Json* themes = lib->get("themes");
    Json named = *entry;
    named.set("name", std::string(ref));
    auto def = theme_from_json(named);
    if (!def) {
        return std::nullopt;
    }
    // Not `kindText`, as a document's theme does not take it (see kind_entry).
    for (auto& rule : def->rules) {
        rule.style.erase("kindText");
    }
    // A rule names a built-in kind, the library's own kind or line (`task`, which the document
    // reads as `alias:task`), or `dep:kind` of a dependency. A library's own kind is one of its
    // `kinds` or a shape that names the kind it draws.
    const Json* own_lines = lib->get("relationships");
    for (auto& rule : def->rules) {
        if (!rule.kind) {
            continue;
        }
        if (rule.kind->find(':') != std::string::npos) {
            rule.kind = dependency_ref(*lib, *rule.kind);
            continue;
        }
        std::string own_ref = alias + ':' + *rule.kind;
        bool own = rule.target == StyleTarget::Relationships
            ? own_lines && own_lines->is_object() && own_lines->get(*rule.kind)
            : has_kind(own_ref);
        if (own) {
            rule.kind = std::move(own_ref);
        }
    }
    // `extends` names another theme of this library, a built-in, or `dep:theme` of a dependency.
    // The library's own theme wins over a built-in of the same name, so a library written before
    // that built-in existed keeps its meaning; a theme extending its own name means the built-in.
    if (def->base) {
        if (def->base->find(':') != std::string::npos) {
            def->base = dependency_ref(*lib, *def->base);
        } else if (*def->base != id && themes->get(*def->base)) {
            def->base = alias + ':' + *def->base;
        }
    }
    return std::move(*def);
}

std::vector<std::string> LibrarySet::theme_refs() const
{
    std::vector<std::string> out;
    for (const auto& [alias, bundle] : by_alias_) {
        for (const auto& [id, _] : members(bundle->get("themes"))) {
            out.push_back(alias + ':' + id);
        }
    }
    return out;
}

std::optional<std::string> LibrarySet::two_way(std::string_view ref) const
{
    const Json* entry = relationship_entry(ref);
    const std::string* spelled = entry ? string_of(entry->get("twoWay")) : nullptr;
    return spelled ? std::optional<std::string>(*spelled) : std::nullopt;
}

const Json* LibrarySet::relationship_entry(std::string_view ref) const
{
    auto dot = ref.find(':');
    if (dot == std::string_view::npos || dot == 0) {
        return nullptr;
    }
    const Json* lib = library(ref.substr(0, dot));
    const Json* kinds = lib ? lib->get("relationships") : nullptr;
    const Json* entry = kinds && kinds->is_object() ? kinds->get(ref.substr(dot + 1)) : nullptr;
    return entry && entry->is_object() ? entry : nullptr;
}

const Json* LibrarySet::relationship_entry(
    std::string_view ref, std::string_view notation, std::optional<Json>& drawn) const
{
    const Json* entry = relationship_entry(ref);
    if (!entry || notation.empty()) {
        return entry;
    }
    auto dot = ref.find(':');
    const Json* n = notation_entry(library(ref.substr(0, dot)), ref.substr(0, dot), notation);
    return (drawn = drawn_by(*entry, n, "relationships", ref.substr(dot + 1))) ? &*drawn : entry;
}

std::optional<Style> LibrarySet::relationship_kind(
    std::string_view ref, std::string_view notation) const
{
    std::optional<Json> drawn;
    const Json* entry = relationship_entry(ref, notation, drawn);
    if (!entry) {
        return std::nullopt;
    }
    Style out;
    for (const auto& [k, v] : members(entry->get("style"))) {
        if (const std::string* value = string_of(&v)) {
            out.set(k, *value);
        }
    }
    return out;
}

std::optional<std::pair<RelationshipEnd, RelationshipEnd>> LibrarySet::relationship_ends(
    std::string_view ref) const
{
    const Json* entry = relationship_entry(ref);
    return entry ? relationship_ends_of(*entry) : std::nullopt;
}

std::optional<LineNotation> LibrarySet::line_notation(
    std::string_view ref, std::string_view notation) const
{
    std::optional<Json> drawn;
    const Json* entry = relationship_entry(ref, notation, drawn);
    if (!entry) {
        return std::nullopt;
    }
    LineNotation out;
    // `{ "arrow", "fill", "text" }` for each multiplicity.
    auto read_arrows = [](const Json* arrows, StringMap& names, StringMap& texts,
                           std::vector<std::string>& hollow) {
        for (const auto& [multiplicity, arrow] : members(arrows)) {
            if (!arrow.is_object()) {
                continue;
            }
            if (const std::string* a = string_of(arrow.get("arrow")); a && !a->empty()) {
                names.set(multiplicity, *a);
            }
            if (const Json* t = arrow.get("text"); t && t->is_string()) {
                texts.set(multiplicity, t->as_string());
            }
            if (const Json* f = arrow.get("fill"); f && f->is_bool() && !f->as_bool()) {
                hollow.push_back(multiplicity);
            }
        }
    };
    read_arrows(entry->get("endArrows"), out.end_arrows, out.end_texts, out.hollow_ends);
    read_arrows(
        entry->get("sourceArrows"), out.source_arrows, out.source_texts, out.hollow_sources);
    out.fact_styles = fact_styles(entry->get("factStyles"));
    if (const std::string* end = string_of(entry->get("participationEnd"))) {
        out.participation_end = *end == "source" ? LineEnd::Source
            : *end == "target"                   ? LineEnd::Target
                                                 : LineEnd::None;
    }
    auto flag = [&](const Json& of, const char* key) {
        const Json* v = of.get(key);
        return v && v->is_bool() && v->as_bool();
    };
    out.participation = flag(*entry, "participation");
    out.nest = flag(*entry, "nest");
    for (const auto& [fact, target] : members(entry->get("targetFacts"))) {
        if (const std::string* t = string_of(&target); t && !t->empty()) {
            out.target_facts.emplace_back(fact, *t);
        }
    }
    // The node names a kind of the same library: `alias:kind`, drawn as the notation draws it.
    if (const std::string* node = string_of(entry->get("node")); node && !node->empty()) {
        out.node = std::string(ref.substr(0, ref.find(':') + 1)) + *node;
    }
    if (out == LineNotation { }) {
        return std::nullopt;
    }
    return out;
}

std::vector<std::pair<std::string, std::string>> LibrarySet::end_multiplicities(
    std::string_view ref) const
{
    // What the usual multiplicities say, for a picker to show beside them.
    static constexpr std::pair<std::string_view, std::string_view> kSays[]
        = { { "1", "exactly one" }, { "0..1", "zero or one" }, { "1..*", "one or more" },
              { "0..*", "zero or more" }, { "*", "many" }, { "N", "many" }, { "M", "many" } };
    std::vector<std::pair<std::string, std::string>> out;
    const Json* entry = relationship_entry(ref);
    for (const auto& [multiplicity, arrow] : members(entry ? entry->get("endArrows") : nullptr)) {
        // `{ "arrow": "ERoneToMany" }`: only the multiplicities the kind draws as an arrowhead of
        // its own.
        const std::string* drawn = arrow.is_object() ? string_of(arrow.get("arrow")) : nullptr;
        if (!drawn || drawn->empty()) {
            continue;
        }
        std::string shown = multiplicity;
        if (auto says = std::ranges::find(
                kSays, multiplicity, &std::pair<std::string_view, std::string_view>::first);
            says != std::end(kSays)) {
            shown += "  " + std::string(says->second);
        }
        out.emplace_back(multiplicity, std::move(shown));
    }
    return out;
}

std::vector<LineConnection> LibrarySet::line_connections() const
{
    std::vector<LineConnection> out;
    for (const auto& [alias, bundle] : by_alias_) {
        const Json* kinds = bundle->get("kinds");
        for (const auto& [id, entry] : members(bundle->get("relationships"))) {
            const Json* connects = entry.get("connects");
            if (!connects || !connects->is_array()) {
                continue;
            }
            for (const auto& pair : connects->as_array()) {
                LineConnection c { alias + ':' + id, { }, { } };
                // The library's own kind under its alias; a built-in kind (`port`) as it is.
                auto read = [&](const char* side, std::vector<std::string>& into) {
                    const Json* list = pair.is_object() ? pair.get(side) : nullptr;
                    if (!list || !list->is_array()) {
                        return;
                    }
                    for (const auto& kind : list->as_array()) {
                        if (!kind.is_string()) {
                            continue;
                        }
                        into.push_back(library_has_kind(kinds, kind.as_string())
                                ? alias + ':' + kind.as_string()
                                : kind.as_string());
                    }
                };
                read("source", c.source);
                read("target", c.target);
                if (!c.source.empty() || !c.target.empty()) {
                    out.push_back(std::move(c));
                }
            }
        }
    }
    return out;
}

std::vector<std::pair<std::string, std::string>> LibrarySet::relationship_kinds() const
{
    std::vector<std::pair<std::string, std::string>> out;
    for (const auto& [alias, bundle] : by_alias_) {
        for (const auto& [id, entry] : members(bundle->get("relationships"))) {
            const std::string* label = string_of(entry.get("label"));
            out.emplace_back(alias + ':' + id, label && !label->empty() ? *label : title_case(id));
        }
    }
    return out;
}

RelationshipKindResolver LibrarySet::relationship_kind_resolver() const
{
    auto self = std::make_shared<LibrarySet>(*this);
    return [self](const std::string& ref) { return self->relationship_kind(ref); };
}

ThemeResolver LibrarySet::theme_resolver() const
{
    auto self = std::make_shared<LibrarySet>(*this);
    return [self](const std::string& ref) { return self->theme(ref); };
}

std::optional<NotationInfo> LibrarySet::notation(std::string_view ref) const
{
    auto dot = ref.find(':');
    if (dot == std::string_view::npos) {
        return std::nullopt;
    }
    const Json* entry = notation_entry(library(ref.substr(0, dot)), ref.substr(0, dot), ref);
    if (!entry) {
        return std::nullopt;
    }
    NotationInfo out;
    out.ref = std::string(ref);
    const std::string* label = string_of(entry->get("label"));
    out.label = label && !label->empty() ? *label : title_case(std::string(ref.substr(dot + 1)));
    if (const std::string* d = string_of(entry->get("description")); d && !d->empty()) {
        out.description = *d;
    }
    return out;
}

std::vector<NotationInfo> LibrarySet::notations() const
{
    std::vector<NotationInfo> out;
    for (const auto& [alias, bundle] : by_alias_) {
        for (const auto& [id, _] : members(bundle->get("notations"))) {
            if (auto n = notation(alias + ':' + id)) {
                out.push_back(std::move(*n));
            }
        }
    }
    return out;
}

std::optional<std::string> LibrarySet::notation_problem(std::string_view ref) const
{
    auto dot = ref.find(':');
    if (dot == std::string_view::npos || !library(ref.substr(0, dot))) {
        return std::nullopt; // the `import` is reported
    }
    if (notation(ref)) {
        return std::nullopt;
    }
    std::string known;
    for (const auto& [id, _] : members(library(ref.substr(0, dot))->get("notations"))) {
        known += (known.empty() ? "" : ", ") + std::string(ref.substr(0, dot)) + ':' + id;
    }
    return "No notation \"" + std::string(ref) + "\" in its library"
        + (known.empty() ? std::string(" (it has none)") : " (notations: " + known + ")");
}

LibraryArt LibrarySet::renderer() const
{
    // One copy of the set, shared by the resolvers.
    auto self = std::make_shared<const LibrarySet>(*this);
    LibraryArt out { [self](const std::string& ref) -> std::optional<ShapeArt> {
                        auto a = self->art(ref);
                        return a ? std::optional<ShapeArt>(a->shape) : std::nullopt;
                    },
        [self](const std::string& ref) { return self->kind(ref); },
        [self](const std::string& ref) { return self->theme(ref); },
        [self](const std::string& ref) { return self->relationship_kind(ref); },
        [self](const std::string& ref) { return self->relationship_ends(ref); },
        [self](const std::string& ref) { return self->line_notation(ref); } };
    out.kind_facts = [self](const std::string& ref) { return self->kind_facts(ref); };
    // A notation's drawings are merged from JSON, so each is worked out once per kind and kept: the
    // measure and the renderer ask for every element's kind on every layout.
    struct Drawn {
        std::mutex mutex;
        std::unordered_map<std::string, std::optional<KindArt>> kinds;
        std::unordered_map<std::string, std::optional<Style>> relationships;
        std::unordered_map<std::string, std::optional<LineNotation>> line_notations;
    };
    struct Notations {
        std::mutex mutex;
        std::unordered_map<std::string, std::optional<NotationArt>> arts;
    };
    auto notations = std::make_shared<Notations>();
    out.notations = [self, notations](const std::string& notation) -> std::optional<NotationArt> {
        std::lock_guard lock(notations->mutex);
        if (auto it = notations->arts.find(notation); it != notations->arts.end()) {
            return it->second;
        }
        // Only notations the libraries have are kept: a view may name any.
        auto dot = notation.find(':');
        const std::string_view alias
            = std::string_view(notation).substr(0, dot == std::string::npos ? 0 : dot);
        const Json* lib = dot == std::string::npos ? nullptr : self->library(alias);
        const Json* entry = notation_entry(lib, alias, notation);
        if (!entry) {
            return std::nullopt;
        }
        auto drawn = std::make_shared<Drawn>();
        auto it = notations->arts.try_emplace(notation).first;
        it->second = NotationArt { [self, notation, drawn](const std::string& ref) {
                                      std::lock_guard kinds_lock(drawn->mutex);
                                      auto [at, added] = drawn->kinds.try_emplace(ref);
                                      if (added) {
                                          at->second = self->kind(ref, notation);
                                      }
                                      return at->second;
                                  },
            [self, notation, drawn](const std::string& ref) {
                std::lock_guard lines_lock(drawn->mutex);
                auto [at, added] = drawn->relationships.try_emplace(ref);
                if (added) {
                    at->second = self->relationship_kind(ref, notation);
                }
                return at->second;
            },
            [self, notation, drawn](const std::string& ref) {
                std::lock_guard lines_lock(drawn->mutex);
                auto [at, added] = drawn->line_notations.try_emplace(ref);
                if (added) {
                    at->second = self->line_notation(ref, notation);
                }
                return at->second;
            } };
        it->second->redraws = redraws(*lib, *entry);
        return it->second;
    };
    out.line_connections = self->line_connections();
    return out;
}

std::vector<PaletteItem> LibrarySet::kind_items(const std::vector<PaletteItem>& palette)
{
    std::set<std::string, std::less<>> kinds;
    for (const auto& p : palette) {
        if (p.type == "kind") {
            kinds.insert(p.ref);
        }
    }
    std::vector<PaletteItem> out;
    for (const auto& p : palette) {
        if (p.type == "kind" || (p.type == "shape" && p.kind && !kinds.count(p.ref))) {
            out.push_back(p);
        }
    }
    return out;
}

std::vector<PaletteItem> LibrarySet::palette() const
{
    std::vector<PaletteItem> items;
    auto strings = [](const Json* v) {
        std::vector<std::string> out;
        if (v && v->is_array()) {
            for (const auto& x : v->as_array()) {
                out.push_back(js_string(&x));
            }
        }
        return out;
    };
    for (const auto& [use, bundle] : libraries_) {
        std::string library_name = js_string(bundle->get("name"));
        auto label_of = [](const Json& e, const std::string& id) {
            const Json* l = e.get("label");
            return l && !l->is_null() ? js_string(l) : title_case(id);
        };
        auto category_of = [&](const Json& e, const std::string& fallback) {
            const Json* c = e.get("category");
            return c && !c->is_null() ? js_string(c) : fallback;
        };
        for (const char* type : { "shape", "composite" }) {
            for (const auto& [id, s] :
                members(bundle->get(std::string(type) == "shape" ? "shapes" : "composites"))) {
                PaletteItem item;
                item.type = type;
                item.alias = use.alias;
                item.library = library_name;
                item.id = id;
                item.ref = use.alias + ':' + id;
                item.label = label_of(s, id);
                item.category = category_of(s, library_name);
                item.kind = kind_ref(*bundle, use.alias, s.get("kind"));
                item.keywords = strings(s.get("keywords"));
                item.art = art(item.ref);
                items.push_back(std::move(item));
            }
        }
        for (const auto& [id, k] : members(bundle->get("kinds"))) {
            auto kind = this->kind(use.alias + ':' + id);
            if (!kind || kind->abstract) {
                continue; // no element is of a kind only built on
            }
            PaletteItem item;
            item.type = "kind";
            item.alias = use.alias;
            item.library = library_name;
            item.id = id;
            item.ref = use.alias + ':' + id;
            item.label = kind->label;
            item.category = category_of(k, "Kinds");
            item.kind = item.ref;
            item.keywords = strings(k.get("keywords"));
            if (kind->drawing) {
                // Drawn as an element that states no facts.
                Art drawn;
                drawn.shape = draw_kind(*kind->drawing, { }, Style { });
                drawn.kind = item.ref;
                drawn.label = kind->label;
                item.art = std::move(drawn);
            } else if (kind->shape) {
                item.art = art(*kind->shape);
                if (!item.art) {
                    // A base shape: the palette draws its outline.
                    Art base;
                    base.shape.base = kind->shape;
                    base.kind = item.ref;
                    base.label = kind->label;
                    item.art = std::move(base);
                }
            }
            if (js_truthy(k.get("description"))) {
                item.description = js_string(k.get("description"));
            }
            items.push_back(std::move(item));
        }
        for (const auto& [id, f] : members(bundle->get("fragments"))) {
            PaletteItem item;
            item.type = "fragment";
            item.alias = use.alias;
            item.library = library_name;
            item.id = id;
            item.ref = use.alias + ':' + id;
            item.label = label_of(f, id);
            item.category = category_of(f, "Fragments");
            if (js_truthy(f.get("description"))) {
                item.description = js_string(f.get("description"));
            }
            items.push_back(std::move(item));
        }
    }
    return items;
}

const Json* LibrarySet::fragment(std::string_view alias, std::string_view id) const
{
    const Json* lib = library(alias);
    const Json* fragments = lib ? lib->get("fragments") : nullptr;
    return fragments ? fragments->get(id) : nullptr;
}

std::optional<std::string> LibrarySet::expand(std::string_view alias, std::string_view id,
    const std::map<std::string, std::string, std::less<>>& values) const
{
    const Json* f = fragment(alias, id);
    if (!f || !js_truthy(f)) {
        return std::nullopt;
    }
    return expand_fragment(*f, values, std::string(alias));
}

std::vector<std::pair<std::string, std::string>> LibrarySet::mapping(std::string_view format) const
{
    std::vector<std::pair<std::string, std::string>> out;
    for (const auto& [use, bundle] : libraries_) {
        const Json* mappings = bundle->get("mappings");
        for (const auto& [foreign, id] : members(mappings ? mappings->get(format) : nullptr)) {
            bool seen = std::any_of(
                out.begin(), out.end(), [&](const auto& p) { return p.first == foreign; });
            if (!seen) {
                out.emplace_back(foreign, use.alias + ':' + js_string(&id));
            }
        }
    }
    return out;
}

Json to_json(const PaletteItem& item)
{
    Json o(Json::Object { { "type", Json(item.type) }, { "alias", Json(item.alias) },
        { "library", Json(item.library) }, { "id", Json(item.id) }, { "ref", Json(item.ref) },
        { "label", Json(item.label) }, { "category", Json(item.category) } });
    if (item.kind) {
        o.set("kind", Json(*item.kind));
    }
    Json keywords = Json::array();
    for (const auto& k : item.keywords) {
        keywords.push(Json(k));
    }
    o.set("keywords", keywords);
    if (item.art) {
        const ShapeArt& s = item.art->shape;
        Json art = Json::object();
        if (s.body) {
            art.set("body", Json(*s.body));
        }
        if (s.view_box) {
            art.set("viewBox", Json(*s.view_box));
        }
        if (s.base) {
            art.set("base", Json(*s.base));
        }
        if (s.width) {
            art.set("width", Json(*s.width));
        }
        if (s.height) {
            art.set("height", Json(*s.height));
        }
        if (item.art->kind) {
            art.set("kind", Json(*item.art->kind));
        }
        if (s.label_inside) {
            art.set("labelPosition", Json("inside"));
        }
        if (!s.fill_colors.empty() || !s.stroke_colors.empty()) {
            Json colors = Json::object();
            Json fill = Json::array(), stroke = Json::array();
            for (const auto& c : s.fill_colors) {
                fill.push(Json(c));
            }
            for (const auto& c : s.stroke_colors) {
                stroke.push(Json(c));
            }
            if (!s.fill_colors.empty()) {
                colors.set("fill", fill);
            }
            if (!s.stroke_colors.empty()) {
                colors.set("stroke", stroke);
            }
            art.set("colors", colors);
        }
        art.set("label", Json(item.art->label));
        o.set("art", art);
    }
    if (item.description) {
        o.set("description", Json(*item.description));
    }
    return o;
}

} // namespace dd::library

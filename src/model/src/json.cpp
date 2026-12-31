#include "diadraw/model/json.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <unordered_map>

#include "diadraw/base/overloaded.hpp"

namespace dd {

namespace {

    // ── Enum names, as the TypeScript string unions spell them
    // ─────────────────────────────────────

    template <class E, std::size_t N> struct EnumNames {
        std::array<std::string_view, N> names;
        /// The word for `e`.
        [[nodiscard]] std::string_view name(E e) const
        {
            return names[static_cast<std::size_t>(e)];
        }
        /// The value that the word `s` stands for, if any.
        [[nodiscard]] std::optional<E> parse(std::string_view s) const
        {
            for (std::size_t i = 0; i < N; ++i) {
                if (names[i] == s) {
                    return static_cast<E>(i);
                }
            }
            return std::nullopt;
        }
    };

    constexpr EnumNames<Direction, 4> kDirection { kDirectionNames };
    constexpr EnumNames<Placement, 4> kPlacement { { "below", "above", "left-of", "right-of" } };
    constexpr EnumNames<Axis, 3> kAxis { { "horizontal", "vertical", "across" } };
    constexpr EnumNames<FlowEnd, 2> kFlowEnd { { "first", "last" } };
    constexpr EnumNames<FactValueKind, 3> kFactValueKind { { "word", "text", "element" } };
    constexpr EnumNames<Aggregation, 3> kAggregation { { "none", "shared", "composite" } };
    constexpr EnumNames<MessageStyle, 3> kMessageStyle { kMessageStyleNames };
    constexpr EnumNames<FrameKind, 13> kFrameKind { kFrameKindNames };
    constexpr EnumNames<MessageEnd, 4> kMessageEnd { kMessageEndNames };
    constexpr EnumNames<NotePosition, 3> kNotePosition { { "over", "left", "right" } };
    constexpr EnumNames<DecorationKind, 5> kDecorationKind { { "note", "text", "box", "legend",
        "arrow" } };

    // ── Writing
    // ────────────────────────────────────────────────────────────────────────────────────

    /// A JSON array of strings.
    Json strings(const std::vector<std::string>& v)
    {
        Json out = Json::array();
        for (const auto& s : v) {
            out.push(s);
        }
        return out;
    }

    /// A JSON object of the pairs, in their order.
    Json string_map(const StringMap& m)
    {
        Json out = Json::object();
        for (const auto& [k, v] : m) {
            out.set(k, v);
        }
        return out;
    }

    /// `{ x, y }`.
    Json point(const Point& p) { return Json(Json::Object { { "x", p.x }, { "y", p.y } }); }

    /// Sets `key` when there is a value; a missing one is left out, not written as null.
    void set_opt(Json& j, const char* key, const std::optional<std::string>& v)
    {
        if (v) {
            j.set(key, *v);
        }
    }

    /// One end of a line: an element or another line.
    Json endpoint(const Endpoint& e)
    {
        Json j = Json::object();
        j.set("element", e.element); // empty for an end that is a line
        if (e.relationship) {
            j.set("relationship", *e.relationship);
        }
        return j;
    }

    /// A view's `layout`.
    Json layout_options(const LayoutOptions& l)
    {
        Json j = Json::object();
        j.set("algorithm", l.algorithm);
        j.set("direction", kDirection.name(l.direction));
        if (l.spacing) {
            j.set("spacing", *l.spacing);
        }
        return j;
    }

    /// An `import` of a library.
    Json library_use(const LibraryUse& u)
    {
        Json j(Json::Object { { "name", u.name }, { "range", u.range }, { "alias", u.alias } });
        set_opt(j, "importedFrom", u.imported_from);
        return j;
    }

    // ── Reading
    // ────────────────────────────────────────────────────────────────────────────────────

    /// Reads fields of one JSON object, remembering the first problem. Missing optional fields read
    /// as absent; a wrong type is an error.
    class Reader {
    public:
        /// Reads `j`, which must be an object. `what` names it in errors.
        Reader(const Json& j, std::string what)
            : j_(j)
            , what_(std::move(what))
        {
            if (!j.is_object()) {
                problem("is not an object");
            }
        }

        /// Whether nothing was wrong so far.
        [[nodiscard]] bool ok() const { return !error_; }
        /// The first thing that was wrong. There must be one.
        [[nodiscard]] Error error() const { return *error_; }

        /// The string `key`; a problem when it is missing.
        std::string str(const char* key)
        {
            auto v = opt_str(key);
            if (!v && ok()) {
                problem(std::string("needs \"") + key + "\"");
            }
            return v.value_or("");
        }

        /// The string `key`, if it is there; a problem when it is not a string.
        std::optional<std::string> opt_str(const char* key)
        {
            const Json* v = field(key);
            if (!v) {
                return std::nullopt;
            }
            if (!v->is_string()) {
                problem(std::string("\"") + key + "\" must be a string");
                return std::nullopt;
            }
            return v->as_string();
        }

        /// The number `key`; a problem when it is missing.
        double num(const char* key)
        {
            auto v = opt_num(key);
            if (!v && ok()) {
                problem(std::string("needs \"") + key + "\"");
            }
            return v.value_or(0);
        }

        /// The number `key`, if it is there; a problem when it is not a number.
        std::optional<double> opt_num(const char* key)
        {
            const Json* v = field(key);
            if (!v) {
                return std::nullopt;
            }
            if (!v->is_number()) {
                problem(std::string("\"") + key + "\" must be a number");
                return std::nullopt;
            }
            return v->as_number();
        }

        /// The index `key`, if it is there: a whole number from 0.
        std::optional<std::size_t> opt_index(const char* key)
        {
            auto v = opt_num(key);
            if (!v) {
                return std::nullopt;
            }
            // Below a billion: far past any list, and within what converts to an index.
            if (*v < 0 || *v >= 1e9 || *v != std::floor(*v)) {
                problem(std::string("\"") + key + "\" must be a whole number below a billion");
                return std::nullopt;
            }
            return static_cast<std::size_t>(*v);
        }

        /// The boolean `key`; a problem when it is missing.
        bool boolean(const char* key)
        {
            auto v = opt_bool(key);
            if (!v && ok()) {
                problem(std::string("needs \"") + key + "\"");
            }
            return v.value_or(false);
        }

        /// The boolean `key`, if it is there; a problem when it is not a boolean.
        std::optional<bool> opt_bool(const char* key)
        {
            const Json* v = field(key);
            if (!v) {
                return std::nullopt;
            }
            if (!v->is_bool()) {
                problem(std::string("\"") + key + "\" must be true or false");
                return std::nullopt;
            }
            return v->as_bool();
        }

        /// The array of strings `key`, empty when it is missing.
        std::vector<std::string> strings(const char* key)
        {
            std::vector<std::string> out;
            const Json* v = array(key);
            if (!v) {
                return out;
            }
            for (const auto& item : v->as_array()) {
                if (!item.is_string()) {
                    problem(std::string("\"") + key + "\" must hold strings");
                    return out;
                }
                out.push_back(item.as_string());
            }
            return out;
        }

        /// The object of strings `key`, if it is there.
        std::optional<StringMap> opt_map(const char* key)
        {
            const Json* v = field(key);
            if (!v) {
                return std::nullopt;
            }
            if (!v->is_object()) {
                problem(std::string("\"") + key + "\" must be an object");
                return std::nullopt;
            }
            StringMap m;
            for (const auto& [k, item] : v->as_object()) {
                if (!item.is_string()) {
                    problem(std::string("\"") + key + "." + k + "\" must be a string");
                    return std::nullopt;
                }
                m.set(k, item.as_string());
            }
            return m;
        }

        /// The array at `key`, or nullptr when absent (an error when present but not an array).
        const Json* array(const char* key)
        {
            const Json* v = field(key);
            if (v && !v->is_array()) {
                problem(std::string("\"") + key + "\" must be an array");
                return nullptr;
            }
            return v;
        }

        /// The object `key`, or nullptr when it is missing or, which is a problem, something else.
        const Json* object(const char* key)
        {
            const Json* v = field(key);
            if (v && !v->is_object()) {
                problem(std::string("\"") + key + "\" must be an object");
                return nullptr;
            }
            return v;
        }

        /// The word `key` as the value it stands for, if it is there; a problem when it is no such
        /// word.
        template <class E, std::size_t N>
        std::optional<E> opt_enum(const char* key, const EnumNames<E, N>& names)
        {
            auto s = opt_str(key);
            if (!s) {
                return std::nullopt;
            }
            auto e = names.parse(*s);
            if (!e) {
                problem(std::string("\"") + key + "\" has unknown value \"" + *s + "\"");
            }
            return e;
        }

        /// The word `key` as the value it stands for, or `fallback` when it is missing.
        template <class E, std::size_t N>
        E enumeration(const char* key, const EnumNames<E, N>& names, E fallback)
        {
            return opt_enum(key, names).value_or(fallback);
        }

        /// Records what is wrong with this object, unless something already was.
        void problem(const std::string& message)
        {
            if (!error_) {
                error_ = Error { what_ + " " + message };
            }
        }
        /// Takes over an error found while reading a part of this object.
        void nested(const Error& e)
        {
            if (!error_) {
                error_ = e;
            }
        }

    private:
        /// The member `key` as it is, or nullptr.
        const Json* field(const char* key) const { return j_.is_object() ? j_.get(key) : nullptr; }

        const Json& j_;
        std::string what_;
        std::optional<Error> error_;
    };

    /// A point under the name `what`, if it is there.
    std::optional<Point> read_point(Reader& r, const Json* j, const char* what)
    {
        if (!j) {
            return std::nullopt;
        }
        Reader p(*j, what);
        Point out { p.num("x"), p.num("y") };
        if (!p.ok()) {
            r.nested(p.error());
            return std::nullopt;
        }
        return out;
    }

    /// One end of a line under the name `what`; a problem when it is missing.
    Endpoint read_endpoint(Reader& r, const Json* j, const char* what)
    {
        if (!j) {
            r.problem(std::string("needs \"") + what + "\"");
            return { };
        }
        Reader e(*j, what);
        if (auto line = e.opt_str("relationship")) {
            Endpoint out;
            out.relationship = std::move(line);
            if (!e.ok()) {
                r.nested(e.error());
            }
            return out;
        }
        Endpoint out { e.str("element") };
        if (!e.ok()) {
            r.nested(e.error());
        }
        return out;
    }

    /// What a line's end says: role, multiplicity, navigability and so on.
    RelationshipEnd read_end_fields(Reader& e)
    {
        RelationshipEnd out;
        out.role = e.opt_str("role");
        out.multiplicity = e.opt_str("multiplicity");
        out.navigable = e.opt_bool("navigable");
        out.aggregation = e.enumeration("aggregation", kAggregation, Aggregation::None);
        out.owned = e.opt_bool("owned").value_or(false);
        out.qualifiers = e.strings("qualifiers");
        return out;
    }

    /// The same from the object `j` under the name `what`, or nothing said when it is missing.
    RelationshipEnd read_end(Reader& r, const Json* j, const char* what)
    {
        if (!j) {
            return { };
        }
        Reader e(*j, what);
        RelationshipEnd out = read_end_fields(e);
        if (!e.ok()) {
            r.nested(e.error());
        }
        return out;
    }

    /// `[{"name": "trigger", "values": ["timer"]}, {"name": "condition", "values": ["ok"], "kind":
    /// "text"}]`: a word fact leaves out its kind.
    Json facts_json(const Facts& facts)
    {
        Json out = Json::array();
        for (const auto& f : facts) {
            Json fj = Json::object();
            fj.set("name", f.name);
            fj.set("values", strings(f.values));
            if (f.value_kind != FactValueKind::Word) {
                fj.set("valueKind", kFactValueKind.name(f.value_kind));
            }
            out.push(std::move(fj));
        }
        return out;
    }

    /// The facts of an element or a line.
    Facts read_facts(Reader& r)
    {
        Facts out;
        const Json* facts = r.array("facts");
        if (!facts) {
            return out;
        }
        for (const auto& fj : facts->as_array()) {
            Reader f(fj, "fact");
            Fact fact { f.str("name"), f.strings("values"),
                f.opt_enum("valueKind", kFactValueKind).value_or(FactValueKind::Word) };
            if (f.ok() && !is_name(fact.name)) {
                f.problem("\"name\" is not a name: \"" + fact.name + "\"");
            }
            if (f.ok() && is_clause_keyword(fact.name)) {
                f.problem("\"" + fact.name + "\" is a clause of the language, not a fact");
            }
            if (f.ok() && find_fact(out, fact.name)) {
                f.problem("fact \"" + fact.name + "\" is listed twice");
            }
            if (!f.ok()) {
                r.nested(f.error());
                continue;
            }
            out.push_back(std::move(fact));
        }
        return out;
    }

} // namespace

Json to_json(const RelationshipEnd& end)
{
    Json j = Json::object();
    set_opt(j, "role", end.role);
    set_opt(j, "multiplicity", end.multiplicity);
    if (end.navigable) {
        j.set("navigable", *end.navigable);
    }
    if (end.aggregation != Aggregation::None) {
        j.set("aggregation", std::string(kAggregation.name(end.aggregation)));
    }
    if (end.owned) {
        j.set("owned", true);
    }
    if (!end.qualifiers.empty()) {
        j.set("qualifiers", strings(end.qualifiers));
    }
    return j;
}

Result<RelationshipEnd> relationship_end_from_json(const Json& j)
{
    Reader r(j, "end");
    RelationshipEnd end = read_end_fields(r);
    if (!r.ok()) {
        return r.error();
    }
    return end;
}

// ── Model items ────────────────────────────────────────────────────────────────────────────────

Json to_json(const Element& e)
{
    Json j = Json::object();
    j.set("id", e.id);
    j.set("kind", e.kind);
    j.set("name", e.name);
    set_opt(j, "parent", e.parent);
    set_opt(j, "group", e.group);
    if (!e.classifiers.empty()) {
        j.set("classifiers", strings(e.classifiers));
    }
    set_opt(j, "description", e.description);
    set_opt(j, "shape", e.shape);
    j.set("tags", strings(e.tags));
    if (!e.compartments.empty()) {
        Json compartments = Json::array();
        for (const auto& c : e.compartments) {
            Json cj = Json::object();
            cj.set("name", c.name);
            cj.set("lines", strings(c.lines));
            compartments.push(std::move(cj));
        }
        j.set("compartments", std::move(compartments));
    }
    set_opt(j, "on", e.on);
    if (!e.member_of.empty()) {
        j.set("in", strings(e.member_of));
    }
    set_opt(j, "onRelationship", e.on_relationship);
    if (!e.facts.empty()) {
        j.set("facts", facts_json(e.facts));
    }
    j.set("properties", string_map(e.properties));
    if (e.style) {
        j.set("style", string_map(*e.style));
    }
    if (!e.declared_kinds.empty()) {
        j.set("declaredKinds", strings(e.declared_kinds));
    }
    set_opt(j, "importedFrom", e.imported_from);
    return j;
}

Result<Element> element_from_json(const Json& j)
{
    Reader r(j, "element");
    Element e;
    e.id = r.str("id");
    e.kind = r.str("kind");
    e.name = r.opt_str("name").value_or(e.id);
    e.parent = r.opt_str("parent");
    e.group = r.opt_str("group");
    e.classifiers = r.strings("classifiers");
    e.description = r.opt_str("description");
    e.shape = r.opt_str("shape");
    e.tags = r.strings("tags");
    if (const Json* compartments = r.array("compartments")) {
        for (const auto& cj : compartments->as_array()) {
            Reader c(cj, "compartment");
            Compartment compartment { c.str("name"), c.strings("lines") };
            if (c.ok() && !is_compartment_name(compartment.name)) {
                c.problem("\"name\" is not a compartment's name: \"" + compartment.name + "\"");
            }
            if (!c.ok()) {
                r.nested(c.error());
            }
            // Each compartment once, so a model read from JSON is one the DSL can write.
            for (auto& line : compartment.lines) {
                e.add_compartment_line(compartment.name, std::move(line));
            }
        }
    }
    e.on = r.opt_str("on");
    e.member_of = r.strings("in");
    e.on_relationship = r.opt_str("onRelationship");
    e.facts = read_facts(r);
    e.properties = r.opt_map("properties").value_or(StringMap { });
    e.style = r.opt_map("style");
    e.imported_from = r.opt_str("importedFrom");
    if (!r.ok()) {
        return r.error();
    }
    return e;
}

Json to_json(const Relationship& rel)
{
    Json j = Json::object();
    j.set("id", rel.id);
    j.set("source", endpoint(rel.source));
    j.set("target", endpoint(rel.target));
    set_opt(j, "label", rel.label);
    if (!rel.classifiers.empty()) {
        j.set("classifiers", strings(rel.classifiers));
    }
    set_opt(j, "kind", rel.kind);
    j.set("bidirectional", rel.bidirectional);
    j.set("tags", strings(rel.tags));
    if (!rel.source_end.empty()) {
        j.set("sourceEnd", to_json(rel.source_end));
    }
    if (!rel.target_end.empty()) {
        j.set("targetEnd", to_json(rel.target_end));
    }
    if (!rel.member_of.empty()) {
        j.set("in", strings(rel.member_of));
    }
    if (!rel.facts.empty()) {
        j.set("facts", facts_json(rel.facts));
    }
    j.set("properties", string_map(rel.properties));
    if (rel.style) {
        j.set("style", string_map(*rel.style));
    }
    if (rel.implied) {
        j.set("implied", true);
    }
    set_opt(j, "importedFrom", rel.imported_from);
    return j;
}

Result<Relationship> relationship_from_json(const Json& j)
{
    Reader r(j, "relationship");
    Relationship rel;
    rel.id = r.str("id");
    rel.source = read_endpoint(r, r.object("source"), "source");
    rel.target = read_endpoint(r, r.object("target"), "target");
    rel.label = r.opt_str("label");
    rel.classifiers = r.strings("classifiers");
    rel.kind = r.opt_str("kind");
    if (rel.kind && rel.kind->empty()) {
        rel.kind.reset();
    }
    if (rel.kind && !is_qualified_name(*rel.kind)) {
        r.problem("\"kind\" is not a name: \"" + *rel.kind + "\"");
    }
    rel.bidirectional = r.opt_bool("bidirectional").value_or(false);
    rel.tags = r.strings("tags");
    rel.source_end = read_end(r, r.object("sourceEnd"), "sourceEnd");
    rel.target_end = read_end(r, r.object("targetEnd"), "targetEnd");
    rel.member_of = r.strings("in");
    rel.facts = read_facts(r);
    rel.properties = r.opt_map("properties").value_or(StringMap { });
    rel.style = r.opt_map("style");
    rel.implied = r.opt_bool("implied").value_or(false);
    rel.imported_from = r.opt_str("importedFrom");
    if (!r.ok()) {
        return r.error();
    }
    return rel;
}

Json to_json(const Group& g)
{
    Json j = Json::object();
    j.set("id", g.id);
    j.set("name", g.name);
    set_opt(j, "parent", g.parent);
    set_opt(j, "importedFrom", g.imported_from);
    return j;
}

Result<Group> group_from_json(const Json& j)
{
    Reader r(j, "group");
    Group g { r.str("id"), r.str("name"), r.opt_str("parent") };
    g.imported_from = r.opt_str("importedFrom");
    if (!r.ok()) {
        return r.error();
    }
    return g;
}

// ── Hints and sequence items ───────────────────────────────────────────────────────────────────

Json to_json(const LayoutHint& hint)
{
    return std::visit(
        overloaded {
            [](const PinHint& h) {
                return Json(Json::Object { { "kind", "pin" }, { "element", h.element },
                    { "placement", kPlacement.name(h.placement) }, { "reference", h.reference } });
            },
            [](const PinAtHint& h) {
                Json j(Json::Object {
                    { "kind", "pinAt" }, { "element", h.element }, { "x", h.x }, { "y", h.y } });
                if (h.width) {
                    j.set("width", *h.width);
                }
                if (h.height) {
                    j.set("height", *h.height);
                }
                return j;
            },
            [](const RouteHint& h) {
                Json pts = Json::array();
                for (const auto& p : h.points) {
                    pts.push(point(p));
                }
                Json j(Json::Object {
                    { "kind", "route" }, { "relationship", h.relationship }, { "points", pts } });
                if (h.exit) {
                    j.set("exit", point(*h.exit));
                }
                if (h.entry) {
                    j.set("entry", point(*h.entry));
                }
                return j;
            },
            [](const AlignHint& h) {
                return Json(Json::Object { { "kind", "align" }, { "elements", strings(h.elements) },
                    { "axis", kAxis.name(h.axis) } });
            },
            [](const OrderHint& h) {
                return Json(
                    Json::Object { { "kind", "order" }, { "elements", strings(h.elements) } });
            },
            [](const SizeHint& h) {
                return Json(Json::Object { { "kind", "size" }, { "element", h.element },
                    { "width", h.width }, { "height", h.height } });
            },
            [](const RotateHint& h) {
                return Json(Json::Object {
                    { "kind", "rotate" }, { "element", h.element }, { "degrees", h.degrees } });
            },
            [](const ConnectorHint& h) {
                return Json(Json::Object { { "kind", "connector" },
                    { "relationship", h.relationship }, { "label", h.label } });
            },
            [](const DirectionHint& h) {
                return Json(Json::Object { { "kind", "direction" }, { "element", h.element },
                    { "direction", kDirection.name(h.direction) } });
            },
            [](const PinEndHint& h) {
                return Json(Json::Object { { "kind", "pinEnd" },
                    { "elements", strings(h.elements) }, { "end", kFlowEnd.name(h.end) } });
            },
        },
        hint);
}

Result<LayoutHint> hint_from_json(const Json& j)
{
    Reader r(j, "hint");
    std::string kind = r.str("kind");
    std::optional<LayoutHint> hint;
    if (kind == "pin") {
        hint = PinHint { r.str("element"), r.enumeration("placement", kPlacement, Placement::Below),
            r.str("reference") };
    } else if (kind == "pinAt") {
        hint = PinAtHint { r.str("element"), r.num("x"), r.num("y"), r.opt_num("width"),
            r.opt_num("height") };
    } else if (kind == "route") {
        RouteHint h { r.str("relationship"), { }, { }, { } };
        if (const Json* pts = r.array("points")) {
            for (const auto& p : pts->as_array()) {
                if (auto pt = read_point(r, &p, "point")) {
                    h.points.push_back(*pt);
                }
            }
        }
        h.exit = read_point(r, r.object("exit"), "exit");
        h.entry = read_point(r, r.object("entry"), "entry");
        hint = std::move(h);
    } else if (kind == "align") {
        hint = AlignHint { r.strings("elements"), r.enumeration("axis", kAxis, Axis::Horizontal) };
    } else if (kind == "order") {
        hint = OrderHint { r.strings("elements") };
    } else if (kind == "size") {
        hint = SizeHint { r.str("element"), r.num("width"), r.num("height") };
    } else if (kind == "rotate") {
        hint = RotateHint { r.str("element"), r.num("degrees") };
    } else if (kind == "connector") {
        hint = ConnectorHint { r.str("relationship"), r.str("label") };
    } else if (kind == "direction") {
        hint = DirectionHint { r.str("element"),
            r.enumeration("direction", kDirection, Direction::Down) };
    } else if (kind == "pinEnd") {
        hint = PinEndHint { r.strings("elements"), r.enumeration("end", kFlowEnd, FlowEnd::First) };
    } else if (r.ok()) {
        r.problem("has unknown kind \"" + kind + "\"");
    }
    if (!r.ok()) {
        return r.error();
    }
    return std::move(*hint);
}

Json to_json(const SequenceItem& item)
{
    return std::visit(
        overloaded {
            [](const SequenceMessage& m) {
                Json j(Json::Object { { "kind", "message" }, { "from", m.from }, { "to", m.to } });
                set_opt(j, "label", m.label);
                j.set("style", kMessageStyle.name(m.style));
                if (m.from_end != MessageEnd::Lifeline) {
                    j.set("fromEnd", kMessageEnd.name(m.from_end));
                }
                if (m.to_end != MessageEnd::Lifeline) {
                    j.set("toEnd", kMessageEnd.name(m.to_end));
                }
                if (m.create) {
                    j.set("create", true);
                }
                set_opt(j, "name", m.name);
                return j;
            },
            [](const SequenceDestroy& d) {
                return Json(Json::Object { { "kind", "destroy" }, { "element", d.element } });
            },
            [](const SequenceCoregion& c) {
                Json items = Json::array();
                for (const auto& i : c.items) {
                    items.push(to_json(i));
                }
                return Json(Json::Object { { "kind", "coregion" }, { "element", c.element },
                    { "items", std::move(items) } });
            },
            [](const SequenceContinuation& c) {
                return Json(Json::Object { { "kind", "continuation" }, { "over", strings(c.over) },
                    { "label", c.label } });
            },
            [](const SequenceInvariant& i) {
                return Json(Json::Object {
                    { "kind", "invariant" }, { "element", i.element }, { "text", i.text } });
            },
            [](const SequenceTime& t) {
                return Json(
                    Json::Object { { "kind", "time" }, { "text", t.text }, { "at", t.message } });
            },
            [](const SequenceDuration& d) {
                return Json(Json::Object { { "kind", "duration" }, { "text", d.text },
                    { "from", d.from }, { "to", d.to } });
            },
            [](const SequenceOrder& o) {
                return Json(Json::Object {
                    { "kind", "order" }, { "before", o.before }, { "after", o.after } });
            },
            [](const SequenceActivation& a) {
                return Json(Json::Object {
                    { "kind", a.activate ? "activate" : "deactivate" }, { "element", a.element } });
            },
            [](const SequenceNote& n) {
                return Json(Json::Object { { "kind", "note" },
                    { "position", kNotePosition.name(n.position) }, { "over", strings(n.over) },
                    { "text", n.text } });
            },
            [](const SequenceDivider& d) {
                Json j(Json::Object { { "kind", "divider" } });
                set_opt(j, "label", d.label);
                return j;
            },
            [](const SequenceDelay& d) {
                Json j(Json::Object { { "kind", "delay" } });
                set_opt(j, "label", d.label);
                return j;
            },
            [](const SequenceRef& r) {
                return Json(Json::Object {
                    { "kind", "ref" }, { "over", strings(r.over) }, { "label", r.label } });
            },
            [](const SequenceFrame& f) {
                Json sections = Json::array();
                for (const auto& s : f.sections) {
                    Json sj = Json::object();
                    set_opt(sj, "label", s.label);
                    Json items = Json::array();
                    for (const auto& i : s.items) {
                        items.push(to_json(i));
                    }
                    sj.set("items", std::move(items));
                    sections.push(std::move(sj));
                }
                return Json(Json::Object { { "kind", "frame" },
                    { "frame", kFrameKind.name(f.frame) }, { "sections", sections } });
            },
        },
        static_cast<const SequenceItem::variant&>(item));
}

Result<SequenceItem> sequence_item_from_json(const Json& j)
{
    Reader r(j, "sequence item");
    std::string kind = r.str("kind");
    std::optional<SequenceItem> item;
    if (kind == "message") {
        SequenceMessage m { .from = r.str("from"),
            .to = r.str("to"),
            .label = r.opt_str("label"),
            .style = r.enumeration("style", kMessageStyle, MessageStyle::Sync) };
        m.from_end = r.enumeration("fromEnd", kMessageEnd, MessageEnd::Lifeline);
        m.to_end = r.enumeration("toEnd", kMessageEnd, MessageEnd::Lifeline);
        m.create = r.opt_bool("create").value_or(false);
        m.name = r.opt_str("name");
        item = std::move(m);
    } else if (kind == "destroy") {
        item = SequenceDestroy { r.str("element") };
    } else if (kind == "coregion") {
        SequenceCoregion c { r.str("element"), { } };
        if (const Json* items = r.array("items")) {
            for (const auto& ij : items->as_array()) {
                auto child = sequence_item_from_json(ij);
                if (!child) {
                    r.nested(child.error());
                    break;
                }
                c.items.push_back(std::move(*child));
            }
        }
        item = std::move(c);
    } else if (kind == "continuation") {
        item = SequenceContinuation { r.strings("over"), r.str("label") };
    } else if (kind == "invariant") {
        item = SequenceInvariant { r.str("element"), r.str("text") };
    } else if (kind == "time") {
        item = SequenceTime { r.str("text"), r.str("at") };
    } else if (kind == "duration") {
        item = SequenceDuration { r.str("text"), r.str("from"), r.str("to") };
    } else if (kind == "order") {
        item = SequenceOrder { r.str("before"), r.str("after") };
    } else if (kind == "activate" || kind == "deactivate") {
        item = SequenceActivation { kind == "activate", r.str("element") };
    } else if (kind == "note") {
        item = SequenceNote { r.enumeration("position", kNotePosition, NotePosition::Over),
            r.strings("over"), r.str("text") };
    } else if (kind == "divider") {
        item = SequenceDivider { r.opt_str("label") };
    } else if (kind == "delay") {
        item = SequenceDelay { r.opt_str("label") };
    } else if (kind == "ref") {
        item = SequenceRef { r.strings("over"), r.str("label") };
    } else if (kind == "frame") {
        SequenceFrame f { r.enumeration("frame", kFrameKind, FrameKind::Group), { } };
        if (const Json* sections = r.array("sections")) {
            for (const auto& sj : sections->as_array()) {
                Reader s(sj, "frame section");
                FrameSection section { s.opt_str("label"), { } };
                if (const Json* items = s.array("items")) {
                    for (const auto& ij : items->as_array()) {
                        auto child = sequence_item_from_json(ij);
                        if (!child) {
                            s.nested(child.error());
                            break;
                        }
                        section.items.push_back(std::move(*child));
                    }
                }
                if (!s.ok()) {
                    r.nested(s.error());
                }
                f.sections.push_back(std::move(section));
            }
        }
        item = std::move(f);
    } else if (r.ok()) {
        r.problem("has unknown kind \"" + kind + "\"");
    }
    if (!r.ok()) {
        return r.error();
    }
    return std::move(*item);
}

// ── Decorations ────────────────────────────────────────────────────────────────────────────────

std::optional<Placement> placement_named(std::string_view side) { return kPlacement.parse(side); }

Json to_json(const Decoration& d)
{
    Json j(Json::Object { { "kind", kDecorationKind.name(d.kind) } });
    set_opt(j, "name", d.name);
    set_opt(j, "text", d.text);
    if (d.placement) {
        j.set("placement", kPlacement.name(*d.placement));
    }
    set_opt(j, "reference", d.reference);
    if (!d.around.empty()) {
        j.set("around", strings(d.around));
    }
    if (d.at) {
        j.set("at", point(*d.at));
    }
    if (d.width) {
        j.set("width", *d.width);
    }
    if (d.height) {
        j.set("height", *d.height);
    }
    if (d.style) {
        j.set("style", string_map(*d.style));
    }
    auto end = [&](const char* key, const std::optional<DecorationEnd>& e) {
        if (e) {
            Json ej(Json::Object { { "id", e->id } });
            if (e->decoration) {
                ej.set("decoration", true);
            }
            j.set(key, std::move(ej));
        }
    };
    end("from", d.from);
    end("to", d.to);
    return j;
}

Result<Decoration> decoration_from_json(const Json& j)
{
    Reader r(j, "decoration");
    Decoration d;
    d.kind = r.enumeration("kind", kDecorationKind, DecorationKind::Note);
    d.name = r.opt_str("name");
    d.text = r.opt_str("text");
    d.placement = r.opt_enum("placement", kPlacement);
    d.reference = r.opt_str("reference");
    d.around = r.strings("around");
    d.at = read_point(r, r.object("at"), "at");
    d.width = r.opt_num("width");
    d.height = r.opt_num("height");
    d.style = r.opt_map("style");
    auto end = [&](const char* key) -> std::optional<DecorationEnd> {
        const Json* e = r.object(key);
        if (!e) {
            return std::nullopt;
        }
        Reader er(*e, key);
        DecorationEnd out { er.str("id"), er.opt_bool("decoration").value_or(false) };
        if (!er.ok()) {
            r.nested(er.error());
            return std::nullopt;
        }
        return out;
    };
    d.from = end("from");
    d.to = end("to");
    if (!r.ok()) {
        return r.error();
    }
    // The text writes an arrow by its ends, so one without both has no way to be written.
    if (d.kind == DecorationKind::Arrow && (!d.from || !d.to)) {
        return fail("An arrow decoration needs both its ends, \"from\" and \"to\"");
    }
    if (d.kind != DecorationKind::Arrow && (d.from || d.to)) {
        return fail("Only an arrow decoration has ends, \"from\" and \"to\"");
    }
    return d;
}

// ── Views and the model ────────────────────────────────────────────────────────────────────────

Json to_json(const View& v)
{
    Json j = Json::object();
    j.set("id", v.id);
    set_opt(j, "type", v.type);
    set_opt(j, "scope", v.scope);
    j.set("include", strings(v.include));
    j.set("exclude", strings(v.exclude));
    j.set("layout", layout_options(v.layout));
    Json hints = Json::array();
    for (const auto& h : v.hints) {
        hints.push(to_json(h));
    }
    j.set("hints", std::move(hints));
    set_opt(j, "scenario", v.scenario);
    if (v.autonumber) {
        j.set("autonumber", *v.autonumber);
    }
    set_opt(j, "theme", v.theme);
    set_opt(j, "notation", v.notation);
    if (!v.decorations.empty()) {
        Json decorations = Json::array();
        for (const auto& d : v.decorations) {
            decorations.push(to_json(d));
        }
        j.set("decorations", std::move(decorations));
    }
    return j;
}

Result<View> view_from_json(const Json& j)
{
    Reader r(j, "view");
    View v;
    v.id = r.str("id");
    v.type = r.opt_str("type");
    v.scope = r.opt_str("scope");
    if (r.array("include")) {
        v.include = r.strings("include");
    }
    v.exclude = r.strings("exclude");
    if (const Json* layout = r.object("layout")) {
        Reader l(*layout, "layout");
        v.layout.algorithm = l.opt_str("algorithm").value_or("layered");
        v.layout.direction = l.enumeration("direction", kDirection, Direction::Down);
        v.layout.spacing = l.opt_num("spacing");
        if (!l.ok()) {
            r.nested(l.error());
        }
    }
    if (const Json* hints = r.array("hints")) {
        for (const auto& hj : hints->as_array()) {
            auto h = hint_from_json(hj);
            if (!h) {
                return h.error();
            }
            v.hints.push_back(std::move(*h));
        }
    }
    // A view's steps moved into a scenario in the model; dropping them silently would lose them.
    if (j.is_object() && j.get("sequence")) {
        r.problem("has \"sequence\": steps live in a scenario in the model, which the view names "
                  "in \"scenario\"");
    }
    v.scenario = r.opt_str("scenario");
    v.autonumber = r.opt_bool("autonumber");
    v.theme = r.opt_str("theme");
    v.notation = r.opt_str("notation");
    if (const Json* decorations = r.array("decorations")) {
        for (const auto& dj : decorations->as_array()) {
            auto d = decoration_from_json(dj);
            if (!d) {
                return d.error();
            }
            v.decorations.push_back(std::move(*d));
        }
    }
    if (!r.ok()) {
        return r.error();
    }
    return v;
}

Json to_json(const StyleRule& rule)
{
    Json s = Json::object();
    s.set("target", rule.target == StyleTarget::Relationships ? "relationships" : "elements");
    set_opt(s, "kind", rule.kind);
    set_opt(s, "tag", rule.tag);
    s.set("style", string_map(rule.style));
    set_opt(s, "importedFrom", rule.imported_from);
    return s;
}

Result<StyleRule> style_rule_from_json(const Json& j)
{
    Reader s(j, "style");
    StyleRule rule;
    rule.target = s.opt_str("target").value_or("elements") == "relationships"
        ? StyleTarget::Relationships
        : StyleTarget::Elements;
    rule.kind = s.opt_str("kind");
    rule.tag = s.opt_str("tag");
    rule.style = s.opt_map("style").value_or(Style { });
    rule.imported_from = s.opt_str("importedFrom");
    if (!s.ok()) {
        return s.error();
    }
    return rule;
}

Json to_json(const ThemeDef& t)
{
    Json j = Json::object();
    j.set("name", t.name);
    set_opt(j, "extends", t.base);
    for (const auto& [k, v] : t.values) {
        j.set(k, v);
    }
    if (!t.rules.empty()) {
        Json rules = Json::array();
        for (const auto& rule : t.rules) {
            rules.push(to_json(rule));
        }
        j.set("rules", std::move(rules));
    }
    set_opt(j, "importedFrom", t.imported_from);
    return j;
}

Json to_json(const KindDef& k)
{
    Json j = Json::object();
    j.set("name", k.name);
    set_opt(j, "base", k.base);
    set_opt(j, "shape", k.shape);
    if (!k.style.empty()) {
        j.set("style", string_map(k.style));
    }
    if (!k.compartments.empty()) {
        // A compartment that is only named is its name, as in a library's manifest.
        Json compartments = Json::array();
        for (const auto& c : k.compartments) {
            if (!c.has_options()) {
                compartments.push(c.name);
                continue;
            }
            Json cj = Json::object();
            cj.set("name", c.name);
            set_opt(cj, "title", c.title);
            if (c.keep_empty) {
                cj.set("keepEmpty", *c.keep_empty);
            }
            if (c.corner) {
                cj.set("placement", "corner");
            }
            compartments.push(std::move(cj));
        }
        j.set("compartments", std::move(compartments));
    }
    set_opt(j, "importedFrom", k.imported_from);
    return j;
}

Result<KindDef> kind_from_json(const Json& j)
{
    Reader r(j, "kind");
    KindDef k;
    k.name = r.str("name");
    k.base = r.opt_str("base");
    k.shape = r.opt_str("shape");
    k.style = r.opt_map("style").value_or(Style { });
    k.imported_from = r.opt_str("importedFrom");
    // Names the DSL can write back as `compartment name`, each once: the last one wins, as there.
    std::unordered_map<std::string, std::size_t> places;
    if (const Json* list = r.array("compartments")) {
        for (const auto& item : list->as_array()) {
            CompartmentDef def;
            if (item.is_string()) {
                def.name = item.as_string();
            } else {
                Reader c(item, "compartment");
                def.name = c.str("name");
                def.title = c.opt_str("title");
                def.keep_empty = c.opt_bool("keepEmpty");
                if (const auto placement = c.opt_str("placement")) {
                    def.corner = *placement == "corner";
                    if (!def.corner) {
                        c.problem("\"placement\" is \"corner\", or left out");
                    }
                }
                if (!c.ok()) {
                    r.nested(c.error());
                    continue;
                }
            }
            if (!is_compartment_name(def.name)) {
                r.problem(
                    "\"compartments\" holds a name no compartment can have: \"" + def.name + "\"");
            } else if (const auto [at, added] = places.try_emplace(def.name, k.compartments.size());
                added) {
                k.compartments.push_back(std::move(def));
            } else {
                k.compartments[at->second] = std::move(def);
            }
        }
    }
    if (!r.ok()) {
        return r.error();
    }
    return k;
}

Result<ThemeDef> theme_from_json(const Json& j)
{
    if (!j.is_object()) {
        return fail("theme is not an object");
    }
    ThemeDef t;
    for (const auto& [k, v] : j.as_object()) {
        if (k == "name" && v.is_string()) {
            t.name = v.as_string();
        } else if (k == "extends" && v.is_string()) {
            t.base = v.as_string();
        } else if (k == "importedFrom" && v.is_string()) {
            t.imported_from = v.as_string();
        } else if (k == "rules" && v.is_array()) {
            for (const auto& r : v.as_array()) {
                auto rule = style_rule_from_json(r);
                if (!rule.ok()) {
                    return rule.error();
                }
                t.rules.push_back(std::move(*rule));
            }
        } else if (v.is_string()) {
            t.values.set(k, v.as_string());
        } else if (v.is_number()) {
            t.values.set(k, format_number(v.as_number()));
        }
    }
    if (t.name.empty()) {
        return fail("theme has no name");
    }
    return t;
}

Json to_json(const Scenario& s)
{
    Json steps = Json::array();
    for (const auto& i : s.steps) {
        steps.push(to_json(i));
    }
    Json j(Json::Object { { "id", s.id }, { "name", s.name }, { "steps", std::move(steps) } });
    set_opt(j, "importedFrom", s.imported_from);
    return j;
}

Result<Scenario> scenario_from_json(const Json& j)
{
    Reader r(j, "scenario");
    Scenario s;
    s.id = r.str("id");
    // Like a declaration without a label: the name is the last part of the id.
    s.name = r.opt_str("name").value_or(s.id.substr(s.id.rfind('.') + 1));
    s.imported_from = r.opt_str("importedFrom");
    if (const Json* steps = r.array("steps")) {
        for (const auto& ij : steps->as_array()) {
            auto item = sequence_item_from_json(ij);
            if (!item) {
                return item.error();
            }
            s.steps.push_back(std::move(*item));
        }
    }
    if (!r.ok()) {
        return r.error();
    }
    return s;
}

/// Everything in the model, with elements, lines, groups and views as objects by id, in the model's
/// order.
Json to_json(const Model& m)
{
    Json elements = Json::object(), relationships = Json::object(), groups = Json::object(),
         views = Json::object();
    // Map keys are unique ids, so members are appended without a duplicate scan.
    for (const auto& e : m.elements) {
        elements.add(e.id, to_json(e));
    }
    for (const auto& r : m.relationships) {
        relationships.add(r.id, to_json(r));
    }
    for (const auto& g : m.groups) {
        groups.add(g.id, to_json(g));
    }
    for (const auto& v : m.views) {
        views.add(v.id, to_json(v));
    }
    Json j(Json::Object { { "elements", elements }, { "relationships", relationships },
        { "groups", groups }, { "views", views } });
    set_opt(j, "title", m.title);
    set_opt(j, "description", m.description);
    if (m.libraries) {
        Json libs = Json::array();
        for (const auto& u : *m.libraries) {
            libs.push(library_use(u));
        }
        j.set("libraries", std::move(libs));
    }
    if (!m.imports.empty()) {
        j.set("imports", strings(m.imports));
    }
    if (!m.scenarios.empty()) {
        Json scenarios = Json::array();
        for (const auto& s : m.scenarios) {
            scenarios.push(to_json(s));
        }
        j.set("scenarios", std::move(scenarios));
    }
    set_opt(j, "theme", m.theme);
    if (!m.styles.empty()) {
        Json styles = Json::array();
        for (const auto& rule : m.styles) {
            styles.push(to_json(rule));
        }
        j.set("styles", std::move(styles));
    }
    if (!m.themes.empty()) {
        Json themes = Json::array();
        for (const auto& t : m.themes) {
            themes.push(to_json(t));
        }
        j.set("themes", std::move(themes));
    }
    if (!m.kinds.empty()) {
        Json kinds = Json::array();
        for (const auto& k : m.kinds) {
            kinds.push(to_json(k));
        }
        j.set("kinds", std::move(kinds));
    }
    return j;
}

Result<Model> model_from_json(const Json& j)
{
    Reader r(j, "model");
    Model m;
    auto each = [&](const char* key, auto&& add) -> std::optional<Error> {
        const Json* obj = r.object(key);
        if (!obj) {
            return std::nullopt;
        }
        for (const auto& [_, item] : obj->as_object()) {
            if (auto err = add(item)) {
                return err;
            }
        }
        return std::nullopt;
    };
    auto err = each("elements", [&](const Json& item) -> std::optional<Error> {
        auto e = element_from_json(item);
        if (!e) {
            return e.error();
        }
        std::string id = e->id; // before the move: argument order is unspecified
        m.elements.set(std::move(id), std::move(*e));
        return std::nullopt;
    });
    if (!err) {
        err = each("relationships", [&](const Json& item) -> std::optional<Error> {
            auto rel = relationship_from_json(item);
            if (!rel) {
                return rel.error();
            }
            std::string id = rel->id; // before the move: argument order is unspecified
            m.relationships.set(std::move(id), std::move(*rel));
            return std::nullopt;
        });
    }
    if (!err) {
        err = each("groups", [&](const Json& item) -> std::optional<Error> {
            auto g = group_from_json(item);
            if (!g) {
                return g.error();
            }
            std::string id = g->id; // before the move: argument order is unspecified
            m.groups.set(std::move(id), std::move(*g));
            return std::nullopt;
        });
    }
    if (!err) {
        err = each("views", [&](const Json& item) -> std::optional<Error> {
            auto v = view_from_json(item);
            if (!v) {
                return v.error();
            }
            std::string id = v->id; // before the move: argument order is unspecified
            m.views.set(std::move(id), std::move(*v));
            return std::nullopt;
        });
    }
    if (err) {
        return *err;
    }
    if (const Json* scenarios = r.array("scenarios")) {
        for (const auto& sj : scenarios->as_array()) {
            auto s = scenario_from_json(sj);
            if (!s) {
                return s.error();
            }
            std::string id = s->id; // before the move: argument order is unspecified
            m.scenarios.set(std::move(id), std::move(*s));
        }
    }
    if (const Json* libs = r.array("libraries")) {
        m.libraries.emplace();
        for (const auto& lj : libs->as_array()) {
            Reader l(lj, "library");
            m.libraries->push_back({ l.str("name"), l.opt_str("range").value_or("*"),
                l.str("alias"), l.opt_str("importedFrom") });
            if (!l.ok()) {
                return l.error();
            }
        }
    }
    m.imports = r.strings("imports");
    m.title = r.opt_str("title");
    m.description = r.opt_str("description");
    m.theme = r.opt_str("theme");
    if (const Json* styles = r.array("styles")) {
        for (const auto& sj : styles->as_array()) {
            auto rule = style_rule_from_json(sj);
            if (!rule) {
                return rule.error();
            }
            m.styles.push_back(std::move(*rule));
        }
    }
    if (const Json* themes = r.array("themes")) {
        for (const auto& tj : themes->as_array()) {
            auto t = theme_from_json(tj);
            if (!t) {
                return t.error();
            }
            m.themes.push_back(std::move(*t));
        }
    }
    if (const Json* kinds = r.array("kinds")) {
        for (const auto& kj : kinds->as_array()) {
            auto k = kind_from_json(kj);
            if (!k) {
                return k.error();
            }
            m.kinds.push_back(std::move(*k));
        }
    }
    if (!r.ok()) {
        return r.error();
    }
    return m;
}

// ── Operations ─────────────────────────────────────────────────────────────────────────────────

namespace {

    /// The ids a change gives relationships and groups, old → new, as `[{ from, to }]` lists, as
    /// renameRelationships writes its renames; an empty map is left out.
    void write_renames(Json& j, const std::map<RelationshipId, RelationshipId>& relationships,
        const std::map<GroupId, GroupId>& groups)
    {
        for (const auto& [key, renames] :
            { std::pair { "relationships", &relationships }, std::pair { "groups", &groups } }) {
            if (renames->empty()) {
                continue;
            }
            Json list = Json::array();
            for (const auto& [from, to] : *renames) {
                list.push(Json(Json::Object { { "from", from }, { "to", to } }));
            }
            j.set(key, std::move(list));
        }
    }

    /// Writes the lists of an order that say something, as `order`.
    void write_order(Json& j, const op::ModelOrder& order)
    {
        Json lists = Json::object();
        for (const auto& [key, ids] : { std::pair { "elements", &order.elements },
                 std::pair { "lines", &order.lines }, std::pair { "groups", &order.groups } }) {
            if (!ids->empty()) {
                lists.set(key, strings(*ids));
            }
        }
        if (!lists.as_object().empty()) {
            j.set("order", std::move(lists));
        }
    }

    /// Reads what write_order writes; an error when it is not that.
    std::optional<Error> read_order(Reader& r, op::ModelOrder& order)
    {
        const Json* lists = r.object("order");
        if (!lists) {
            return std::nullopt;
        }
        Reader ro(*lists, "order");
        order = { ro.strings("elements"), ro.strings("lines"), ro.strings("groups") };
        return ro.ok() ? std::nullopt : std::optional(ro.error());
    }

    /// Reads what write_renames writes; the error of the first rename that cannot be read.
    std::optional<Error> read_renames(Reader& r,
        std::map<RelationshipId, RelationshipId>& relationships, std::map<GroupId, GroupId>& groups)
    {
        for (auto [key, into] :
            { std::pair { "relationships", &relationships }, std::pair { "groups", &groups } }) {
            const Json* renames = r.array(key);
            if (!renames) {
                continue;
            }
            for (const auto& item : renames->as_array()) {
                Reader ri(item, "rename");
                std::string from = ri.str("from"), to = ri.str("to");
                if (!ri.ok()) {
                    return ri.error();
                }
                (*into)[std::move(from)] = std::move(to);
            }
        }
        return std::nullopt;
    }

} // namespace

/// One case for each operation: its `type` and its fields.
Json to_json(const Operation& operation)
{
    return std::visit(
        overloaded {
            [](const op::AddElement& o) {
                return Json(
                    Json::Object { { "type", "addElement" }, { "element", to_json(o.element) } });
            },
            [](const op::RemoveElement& o) {
                return Json(Json::Object { { "type", "removeElement" }, { "id", o.id } });
            },
            [](const op::RenameElement& o) {
                return Json(Json::Object {
                    { "type", "renameElement" }, { "id", o.id }, { "name", o.name } });
            },
            [](const op::ChangeElementId& o) {
                Json j(
                    Json::Object { { "type", "changeElementId" }, { "id", o.id }, { "to", o.to } });
                write_renames(j, o.relationships, o.groups);
                set_opt(j, "name", o.name);
                return j;
            },
            [](const op::MoveElement& o) {
                Json j(Json::Object { { "type", "moveElement" }, { "id", o.id } });
                set_opt(j, "parent", o.parent);
                set_opt(j, "before", o.before);
                set_opt(j, "after", o.after);
                set_opt(j, "group", o.group);
                write_renames(j, o.relationships, o.groups);
                if (!o.lines.empty()) {
                    j.set("lines", strings(o.lines));
                }
                set_opt(j, "afterLine", o.after_line);
                set_opt(j, "afterGroup", o.after_group);
                return j;
            },
            [](const op::UpdateElement& o) {
                return Json(Json::Object {
                    { "type", "updateElement" }, { "element", to_json(o.element) } });
            },
            [](const op::AddRelationship& o) {
                return Json(Json::Object {
                    { "type", "addRelationship" }, { "relationship", to_json(o.relationship) } });
            },
            [](const op::RemoveRelationship& o) {
                return Json(Json::Object { { "type", "removeRelationship" }, { "id", o.id } });
            },
            [](const op::ReconnectRelationship& o) {
                Json j(Json::Object { { "type", "reconnectRelationship" }, { "id", o.id },
                    { "source", endpoint(o.source) }, { "target", endpoint(o.target) } });
                if (!o.renames.empty()) {
                    Json renames = Json::object();
                    for (const auto& [from, to] : o.renames) {
                        renames.set(from, to);
                    }
                    j.set("renames", std::move(renames));
                }
                return j;
            },
            [](const op::SetRelationshipLabel& o) {
                Json j(Json::Object { { "type", "setRelationshipLabel" }, { "id", o.id } });
                set_opt(j, "label", o.label);
                return j;
            },
            [](const op::UpdateRelationship& o) {
                return Json(Json::Object { { "type", "updateRelationship" },
                    { "relationship", to_json(o.relationship) } });
            },
            [](const op::RenameRelationships& o) {
                Json renames = Json::array();
                for (const auto& r : o.renames) {
                    renames.push(Json(Json::Object { { "from", r.from }, { "to", r.to } }));
                }
                return Json(
                    Json::Object { { "type", "renameRelationships" }, { "renames", renames } });
            },
            [](const op::AddGroup& o) {
                return Json(Json::Object { { "type", "addGroup" }, { "group", to_json(o.group) } });
            },
            [](const op::RemoveGroup& o) {
                return Json(Json::Object { { "type", "removeGroup" }, { "id", o.id } });
            },
            [](const op::GroupElements& o) {
                Json j(Json::Object { { "type", "groupElements" }, { "group", to_json(o.group) },
                    { "elements", strings(o.elements) } });
                if (!o.nested.empty()) {
                    j.set("nested", strings(o.nested));
                }
                write_renames(j, o.relationships, o.groups);
                write_order(j, o.order);
                return j;
            },
            [](const op::Ungroup& o) {
                Json j(Json::Object { { "type", "ungroup" }, { "ids", strings(o.ids) } });
                write_renames(j, o.relationships, o.groups);
                if (o.emptied) {
                    j.set("emptied", true);
                }
                return j;
            },
            [](const op::RenameGroup& o) {
                Json j(
                    Json::Object { { "type", "renameGroup" }, { "id", o.id }, { "name", o.name } });
                write_renames(j, { }, o.groups);
                return j;
            },
            [](const op::AddView& o) {
                return Json(Json::Object { { "type", "addView" }, { "view", to_json(o.view) } });
            },
            [](const op::RemoveView& o) {
                return Json(Json::Object { { "type", "removeView" }, { "id", o.id } });
            },
            [](const op::RenameView& o) {
                return Json(
                    Json::Object { { "type", "renameView" }, { "id", o.id }, { "to", o.to } });
            },
            [](const op::MoveView& o) {
                return Json(
                    Json::Object { { "type", "moveView" }, { "id", o.id }, { "past", o.past } });
            },
            [](const op::ReplaceView& o) {
                return Json(
                    Json::Object { { "type", "replaceView" }, { "view", to_json(o.view) } });
            },
            [](const op::SetLayout& o) {
                return Json(Json::Object { { "type", "setLayout" }, { "view", o.view },
                    { "layout", layout_options(o.layout) } });
            },
            [](const op::SetSelectors& o) {
                return Json(Json::Object { { "type", "setSelectors" }, { "view", o.view },
                    { "include", strings(o.include) }, { "exclude", strings(o.exclude) } });
            },
            [](const op::SetViewOf& o) {
                Json j(Json::Object { { "type", "setViewOf" }, { "view", o.view } });
                set_opt(j, "scope", o.scope);
                set_opt(j, "scenario", o.scenario);
                return j;
            },
            [](const op::SetAutonumber& o) {
                return Json(Json::Object { { "type", "setAutonumber" }, { "view", o.view },
                    { "autonumber", o.autonumber } });
            },
            [](const op::AddHint& o) {
                Json j(Json::Object {
                    { "type", "addHint" }, { "view", o.view }, { "hint", to_json(o.hint) } });
                if (o.index) {
                    j.set("index", *o.index);
                }
                return j;
            },
            [](const op::RemoveHint& o) {
                return Json(Json::Object {
                    { "type", "removeHint" }, { "view", o.view }, { "index", o.index } });
            },
            [](const op::ReplaceHint& o) {
                return Json(Json::Object { { "type", "replaceHint" }, { "view", o.view },
                    { "index", o.index }, { "hint", to_json(o.hint) } });
            },
            [](const op::AddDecoration& o) {
                Json j(Json::Object { { "type", "addDecoration" }, { "view", o.view },
                    { "decoration", to_json(o.decoration) } });
                if (o.index) {
                    j.set("index", *o.index);
                }
                return j;
            },
            [](const op::RemoveDecoration& o) {
                return Json(Json::Object {
                    { "type", "removeDecoration" }, { "view", o.view }, { "index", o.index } });
            },
            [](const op::ReplaceDecoration& o) {
                return Json(Json::Object { { "type", "replaceDecoration" }, { "view", o.view },
                    { "index", o.index }, { "decoration", to_json(o.decoration) } });
            },
            [](const op::UseLibrary& o) {
                Json j(Json::Object { { "type", "useLibrary" }, { "use", library_use(o.use) } });
                if (o.index) {
                    j.set("index", *o.index);
                }
                return j;
            },
            [](const op::UnuseLibrary& o) {
                return Json(Json::Object { { "type", "unuseLibrary" }, { "alias", o.alias } });
            },
            [](const op::RenameLibrary& o) {
                return Json(Json::Object {
                    { "type", "renameLibrary" }, { "alias", o.alias }, { "to", o.to } });
            },
            [](const op::SetLibraryRange& o) {
                return Json(Json::Object {
                    { "type", "setLibraryRange" }, { "alias", o.alias }, { "range", o.range } });
            },
            [](const op::AddImport& o) {
                return Json(Json::Object { { "type", "addImport" }, { "path", o.path } });
            },
            [](const op::RemoveImport& o) {
                return Json(Json::Object { { "type", "removeImport" }, { "path", o.path } });
            },
            [](const op::AddStyleRule& o) {
                Json j(Json::Object { { "type", "addStyleRule" }, { "rule", to_json(o.rule) } });
                if (o.index) {
                    j.set("index", *o.index);
                }
                return j;
            },
            [](const op::RemoveStyleRule& o) {
                return Json(Json::Object { { "type", "removeStyleRule" }, { "index", o.index } });
            },
            [](const op::UpdateStyleRule& o) {
                return Json(Json::Object { { "type", "updateStyleRule" }, { "index", o.index },
                    { "rule", to_json(o.rule) } });
            },
            [](const op::SetTheme& o) {
                Json j(Json::Object { { "type", "setTheme" } });
                set_opt(j, "view", o.view);
                set_opt(j, "theme", o.theme);
                return j;
            },
            [](const op::DescribeModel& o) {
                Json j(Json::Object { { "type", "describeModel" } });
                set_opt(j, "title", o.title);
                set_opt(j, "description", o.description);
                return j;
            },
            [](const op::SetNotation& o) {
                Json j(Json::Object { { "type", "setNotation" }, { "view", o.view } });
                set_opt(j, "notation", o.notation);
                return j;
            },
            [](const op::AddTheme& o) {
                Json j(Json::Object { { "type", "addTheme" }, { "theme", to_json(o.theme) } });
                if (o.index) {
                    j.set("index", *o.index);
                }
                return j;
            },
            [](const op::RemoveTheme& o) {
                return Json(Json::Object { { "type", "removeTheme" }, { "name", o.name } });
            },
            [](const op::RenameTheme& o) {
                return Json(
                    Json::Object { { "type", "renameTheme" }, { "name", o.name }, { "to", o.to } });
            },
            [](const op::UpdateTheme& o) {
                return Json(
                    Json::Object { { "type", "updateTheme" }, { "theme", to_json(o.theme) } });
            },
            [](const op::AddKind& o) {
                Json j(Json::Object { { "type", "addKind" }, { "kind", to_json(o.kind) } });
                if (o.index) {
                    j.set("index", *o.index);
                }
                return j;
            },
            [](const op::RemoveKind& o) {
                return Json(Json::Object { { "type", "removeKind" }, { "name", o.name } });
            },
            [](const op::RenameKind& o) {
                return Json(
                    Json::Object { { "type", "renameKind" }, { "name", o.name }, { "to", o.to } });
            },
            [](const op::UpdateKind& o) {
                return Json(Json::Object { { "type", "updateKind" }, { "kind", to_json(o.kind) } });
            },
            [](const op::AddScenario& o) {
                return Json(Json::Object {
                    { "type", "addScenario" }, { "scenario", to_json(o.scenario) } });
            },
            [](const op::RemoveScenario& o) {
                return Json(Json::Object { { "type", "removeScenario" }, { "id", o.id } });
            },
            [](const op::ReplaceScenario& o) {
                return Json(Json::Object {
                    { "type", "replaceScenario" }, { "scenario", to_json(o.scenario) } });
            },
            [](const op::Batch& o) {
                Json ops = Json::array();
                for (const auto& step : o.operations) {
                    ops.push(to_json(step));
                }
                return Json(Json::Object { { "type", "batch" }, { "operations", ops } });
            },
        },
        static_cast<const Operation::variant&>(operation));
}

/// The reverse of to_json: picks the operation by its `type`, then reads its fields.
Result<Operation> operation_from_json(const Json& j)
{
    Reader r(j, "operation");
    std::string type = r.str("type");
    if (!r.ok()) {
        return r.error();
    }

    auto nested = [&](const char* key, auto parse) -> decltype(parse(j)) {
        const Json* v = r.object(key);
        if (!v) {
            if (r.ok()) {
                r.problem(std::string("needs \"") + key + "\"");
            }
            return r.error();
        }
        return parse(*v);
    };

    if (type == "addElement") {
        auto e = nested("element", element_from_json);
        if (!e) {
            return e.error();
        }
        return Operation { op::AddElement { std::move(*e) } };
    }
    if (type == "removeElement") {
        auto id = r.str("id");
        if (!r.ok()) {
            return r.error();
        }
        return Operation { op::RemoveElement { std::move(id) } };
    }
    if (type == "renameElement") {
        op::RenameElement o { r.str("id"), r.str("name") };
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "changeElementId") {
        op::ChangeElementId o { r.str("id"), r.str("to"), { }, { }, r.opt_str("name") };
        if (auto failed = read_renames(r, o.relationships, o.groups)) {
            return *failed;
        }
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "moveElement") {
        op::MoveElement o { r.str("id"), r.opt_str("parent"), r.opt_str("before"),
            r.opt_str("group"), { }, { } };
        if (auto failed = read_renames(r, o.relationships, o.groups)) {
            return *failed;
        }
        o.lines = r.strings("lines");
        o.after_line = r.opt_str("afterLine");
        o.after_group = r.opt_str("afterGroup");
        o.after = r.opt_str("after");
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "updateElement") {
        auto e = nested("element", element_from_json);
        if (!e) {
            return e.error();
        }
        return Operation { op::UpdateElement { std::move(*e) } };
    }
    if (type == "addRelationship") {
        auto rel = nested("relationship", relationship_from_json);
        if (!rel) {
            return rel.error();
        }
        return Operation { op::AddRelationship { std::move(*rel) } };
    }
    if (type == "removeRelationship") {
        auto id = r.str("id");
        if (!r.ok()) {
            return r.error();
        }
        return Operation { op::RemoveRelationship { std::move(id) } };
    }
    if (type == "reconnectRelationship") {
        op::ReconnectRelationship o;
        o.id = r.str("id");
        o.source = read_endpoint(r, r.object("source"), "source");
        o.target = read_endpoint(r, r.object("target"), "target");
        for (const auto& [from, to] : r.opt_map("renames").value_or(StringMap { })) {
            o.renames[from] = to;
        }
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "setRelationshipLabel") {
        op::SetRelationshipLabel o { r.str("id"), r.opt_str("label") };
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "updateRelationship") {
        auto rel = nested("relationship", relationship_from_json);
        if (!rel) {
            return rel.error();
        }
        return Operation { op::UpdateRelationship { std::move(*rel) } };
    }
    if (type == "renameRelationships") {
        op::RenameRelationships o;
        if (const Json* renames = r.array("renames")) {
            for (const auto& item : renames->as_array()) {
                Reader ri(item, "rename");
                op::RenameRelationships::Rename rename { ri.str("from"), ri.str("to") };
                if (!ri.ok()) {
                    return ri.error();
                }
                o.renames.push_back(std::move(rename));
            }
        }
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "addGroup") {
        auto g = nested("group", group_from_json);
        if (!g) {
            return g.error();
        }
        return Operation { op::AddGroup { std::move(*g) } };
    }
    if (type == "removeGroup") {
        auto id = r.str("id");
        if (!r.ok()) {
            return r.error();
        }
        return Operation { op::RemoveGroup { std::move(id) } };
    }
    if (type == "groupElements") {
        auto g = nested("group", group_from_json);
        if (!g) {
            return g.error();
        }
        op::GroupElements o { std::move(*g), r.strings("elements"), r.strings("nested"), { }, { },
            { } };
        if (auto failed = read_renames(r, o.relationships, o.groups)) {
            return *failed;
        }
        if (auto failed = read_order(r, o.order)) {
            return *failed;
        }
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "ungroup") {
        op::Ungroup o { r.strings("ids"), { }, { } };
        if (auto failed = read_renames(r, o.relationships, o.groups)) {
            return *failed;
        }
        o.emptied = r.opt_bool("emptied").value_or(false);
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "renameGroup") {
        op::RenameGroup o { r.str("id"), r.str("name"), { } };
        std::map<RelationshipId, RelationshipId> none; // no line's id says a group's name
        if (auto failed = read_renames(r, none, o.groups)) {
            return *failed;
        }
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "addView" || type == "replaceView") {
        auto v = nested("view", view_from_json);
        if (!v) {
            return v.error();
        }
        if (type == "addView") {
            return Operation { op::AddView { std::move(*v) } };
        }
        return Operation { op::ReplaceView { std::move(*v) } };
    }
    if (type == "removeView") {
        auto id = r.str("id");
        if (!r.ok()) {
            return r.error();
        }
        return Operation { op::RemoveView { std::move(id) } };
    }
    if (type == "renameView") {
        auto id = r.str("id");
        auto to = r.str("to");
        if (!r.ok()) {
            return r.error();
        }
        return Operation { op::RenameView { std::move(id), std::move(to) } };
    }
    if (type == "moveView") {
        op::MoveView o { r.str("id"), r.str("past") };
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "setSelectors") {
        op::SetSelectors o { r.str("view"), r.strings("include"), r.strings("exclude") };
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "setViewOf") {
        op::SetViewOf o { r.str("view"), r.opt_str("scope"), r.opt_str("scenario") };
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "setAutonumber") {
        op::SetAutonumber o { r.str("view"), r.boolean("autonumber") };
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "setLayout") {
        op::SetLayout o { r.str("view"), { } };
        if (const Json* l = r.object("layout")) {
            Reader lr(*l, "layout");
            o.layout.algorithm = lr.opt_str("algorithm").value_or("layered");
            o.layout.direction = lr.enumeration("direction", kDirection, Direction::Down);
            o.layout.spacing = lr.opt_num("spacing");
            if (!lr.ok()) {
                return lr.error();
            }
        }
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "addHint") {
        auto h = nested("hint", hint_from_json);
        if (!h) {
            return h.error();
        }
        op::AddHint o { r.str("view"), std::move(*h), r.opt_index("index") };
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "removeHint") {
        op::RemoveHint o { r.str("view"), r.opt_index("index").value_or(0) };
        if (!r.opt_num("index") && r.ok()) {
            r.problem("needs \"index\"");
        }
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "replaceHint") {
        auto h = nested("hint", hint_from_json);
        if (!h) {
            return h.error();
        }
        op::ReplaceHint o { r.str("view"), r.opt_index("index").value_or(0), std::move(*h) };
        if (!r.opt_num("index") && r.ok()) {
            r.problem("needs \"index\"");
        }
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "addDecoration") {
        auto d = nested("decoration", decoration_from_json);
        if (!d) {
            return d.error();
        }
        op::AddDecoration o { r.str("view"), std::move(*d), r.opt_index("index") };
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "removeDecoration") {
        op::RemoveDecoration o { r.str("view"), r.opt_index("index").value_or(0) };
        if (!r.opt_num("index") && r.ok()) {
            r.problem("needs \"index\"");
        }
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "replaceDecoration") {
        auto d = nested("decoration", decoration_from_json);
        if (!d) {
            return d.error();
        }
        op::ReplaceDecoration o { r.str("view"), r.opt_index("index").value_or(0), std::move(*d) };
        if (!r.opt_num("index") && r.ok()) {
            r.problem("needs \"index\"");
        }
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "useLibrary") {
        const Json* u = r.object("use");
        if (!u) {
            return fail("operation needs \"use\"");
        }
        Reader ur(*u, "use");
        LibraryUse use { ur.str("name"), ur.opt_str("range").value_or("*"), ur.str("alias") };
        if (!ur.ok()) {
            return ur.error();
        }
        op::UseLibrary o { std::move(use), r.opt_index("index") };
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "unuseLibrary") {
        auto alias = r.str("alias");
        if (!r.ok()) {
            return r.error();
        }
        return Operation { op::UnuseLibrary { std::move(alias) } };
    }
    if (type == "renameLibrary") {
        auto alias = r.str("alias");
        auto to = r.str("to");
        if (!r.ok()) {
            return r.error();
        }
        return Operation { op::RenameLibrary { std::move(alias), std::move(to) } };
    }
    if (type == "setLibraryRange") {
        auto alias = r.str("alias");
        auto range = r.str("range");
        if (!r.ok()) {
            return r.error();
        }
        return Operation { op::SetLibraryRange { std::move(alias), std::move(range) } };
    }
    if (type == "addImport" || type == "removeImport") {
        auto path = r.str("path");
        if (!r.ok()) {
            return r.error();
        }
        return type == "addImport" ? Operation { op::AddImport { std::move(path) } }
                                   : Operation { op::RemoveImport { std::move(path) } };
    }
    if (type == "addStyleRule" || type == "updateStyleRule") {
        auto rule = nested("rule", style_rule_from_json);
        if (!rule) {
            return rule.error();
        }
        auto index = r.opt_index("index");
        if (type == "addStyleRule") {
            if (!r.ok()) {
                return r.error();
            }
            return Operation { op::AddStyleRule { std::move(*rule), index } };
        }
        if (!index && r.ok()) {
            r.problem("needs \"index\"");
        }
        if (!r.ok()) {
            return r.error();
        }
        return Operation { op::UpdateStyleRule { *index, std::move(*rule) } };
    }
    if (type == "removeStyleRule") {
        auto index = r.opt_index("index");
        if (!index && r.ok()) {
            r.problem("needs \"index\"");
        }
        if (!r.ok()) {
            return r.error();
        }
        return Operation { op::RemoveStyleRule { *index } };
    }
    if (type == "setTheme") {
        op::SetTheme o { r.opt_str("view"), r.opt_str("theme") };
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "describeModel") {
        op::DescribeModel o { r.opt_str("title"), r.opt_str("description") };
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "setNotation") {
        op::SetNotation o { r.str("view"), r.opt_str("notation") };
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "addTheme" || type == "updateTheme") {
        auto t = nested("theme", theme_from_json);
        if (!t) {
            return t.error();
        }
        if (type == "updateTheme") {
            return Operation { op::UpdateTheme { std::move(*t) } };
        }
        op::AddTheme o { std::move(*t), r.opt_index("index") };
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "addKind" || type == "updateKind") {
        auto k = nested("kind", kind_from_json);
        if (!k) {
            return k.error();
        }
        if (type == "updateKind") {
            return Operation { op::UpdateKind { std::move(*k) } };
        }
        op::AddKind o { std::move(*k), r.opt_index("index") };
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(o) };
    }
    if (type == "addScenario" || type == "replaceScenario") {
        auto s = nested("scenario", scenario_from_json);
        if (!s) {
            return s.error();
        }
        if (type == "addScenario") {
            return Operation { op::AddScenario { std::move(*s) } };
        }
        return Operation { op::ReplaceScenario { std::move(*s) } };
    }
    if (type == "removeScenario") {
        auto id = r.str("id");
        if (!r.ok()) {
            return r.error();
        }
        return Operation { op::RemoveScenario { std::move(id) } };
    }
    if (type == "removeKind") {
        auto name = r.str("name");
        if (!r.ok()) {
            return r.error();
        }
        return Operation { op::RemoveKind { std::move(name) } };
    }
    if (type == "renameKind") {
        auto name = r.str("name");
        auto to = r.str("to");
        if (!r.ok()) {
            return r.error();
        }
        return Operation { op::RenameKind { std::move(name), std::move(to) } };
    }
    if (type == "removeTheme") {
        auto name = r.str("name");
        if (!r.ok()) {
            return r.error();
        }
        return Operation { op::RemoveTheme { std::move(name) } };
    }
    if (type == "renameTheme") {
        auto name = r.str("name");
        auto to = r.str("to");
        if (!r.ok()) {
            return r.error();
        }
        return Operation { op::RenameTheme { std::move(name), std::move(to) } };
    }
    if (type == "batch") {
        op::Batch batch;
        if (const Json* ops = r.array("operations")) {
            for (const auto& oj : ops->as_array()) {
                auto step = operation_from_json(oj);
                if (!step) {
                    return step.error();
                }
                batch.operations.push_back(std::move(*step));
            }
        }
        if (!r.ok()) {
            return r.error();
        }
        return Operation { std::move(batch) };
    }
    return fail("operation has unknown type \"", type, "\"");
}

Json to_json(const ResolvedView& rv)
{
    Json elements = Json::array(), relationships = Json::array(), groups = Json::array();
    for (const auto& e : rv.elements) {
        elements.push(to_json(e));
    }
    for (const auto& r : rv.relationships) {
        relationships.push(to_json(r));
    }
    for (const auto& g : rv.groups) {
        groups.push(to_json(g));
    }
    Json j(Json::Object { { "view", to_json(rv.view) }, { "elements", elements },
        { "relationships", relationships }, { "groups", groups } });
    if (rv.sequence) {
        Json steps = Json::array();
        for (const auto& i : *rv.sequence) {
            steps.push(to_json(i));
        }
        j.set("sequence", std::move(steps));
    }
    // The elements drawn on their owner's edge, in the order of `elements`.
    if (!rv.ports.empty()) {
        Json ports = Json::array();
        for (const auto& e : rv.elements) {
            if (rv.is_port(e.id)) {
                ports.push(Json(e.id));
            }
        }
        j.set("ports", std::move(ports));
    }
    // Lines drawn as connectors are not in `relationships`: each comes with its label and the ends
    // the view draws a connector at (both for a pair, one for an off-page connector).
    if (!rv.connectors.empty()) {
        Json connectors = Json::array();
        for (const auto& c : rv.connectors) {
            connectors.push(Json(Json::Object { { "relationship", to_json(c.relationship) },
                { "label", c.label }, { "source", c.source }, { "target", c.target } }));
        }
        j.set("connectors", std::move(connectors));
    }
    return j;
}

} // namespace dd

#include "diadraw/layout/json.hpp"

#include <array>
#include <cmath>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/model/json.hpp"

namespace dd {

Json to_json(const Box& box)
{
    return Json(Json::Object {
        { "x", box.x }, { "y", box.y }, { "width", box.width }, { "height", box.height } });
}

Json to_json(const EdgeRoute& route)
{
    Json points = Json::array();
    for (const auto& p : route.points) {
        points.push(Json(Json::Object { { "x", p.x }, { "y", p.y } }));
    }
    Json out(Json::Object { { "points", std::move(points) } });
    if (route.label) {
        out.set("label", to_json(*route.label));
    }
    if (route.stubs) {
        out.set("stubs", Json(true));
    }
    if (!route.routed.empty()) {
        Json routed = Json::array();
        for (const auto& p : route.routed) {
            routed.push(Json(Json::Object { { "x", p.x }, { "y", p.y } }));
        }
        out.set("routed", std::move(routed));
    }
    return out;
}

Json to_json(const Geometry& geometry)
{
    Json nodes = Json::object(), edges = Json::object(), rotations = Json::object(),
         ignored = Json::array();
    for (const auto& id : geometry.nodes.keys()) {
        nodes.add(id, to_json(*geometry.nodes.find(id)));
    }
    for (const auto& id : geometry.edges.keys()) {
        edges.add(id, to_json(*geometry.edges.find(id)));
    }
    for (const auto& id : geometry.rotations.keys()) {
        rotations.add(id, Json(*geometry.rotations.find(id)));
    }
    for (const auto& hint : geometry.ignored_hints) {
        ignored.push(to_json(hint));
    }
    Json out(Json::Object { { "width", geometry.width }, { "height", geometry.height },
        { "nodes", std::move(nodes) }, { "edges", std::move(edges) },
        { "rotations", std::move(rotations) }, { "ignoredHints", std::move(ignored) } });
    // Only when an element hangs from a line, so geometry without one reads as before.
    if (!geometry.attachments.empty()) {
        Json attachments = Json::object();
        for (const auto& id : geometry.attachments.keys()) {
            Json points = Json::array();
            for (const auto& p : *geometry.attachments.find(id)) {
                points.push(Json(Json::Object { { "x", p.x }, { "y", p.y } }));
            }
            attachments.add(id, std::move(points));
        }
        out.set("attachments", std::move(attachments));
    }
    return out;
}

namespace {

    /// A point as `{ "x", "y" }`.
    Json point_json(Point p) { return Json(Json::Object { { "x", p.x }, { "y", p.y } }); }

    /// The number at `key`; 0 when there is none, when it is not a number, or when `j` is null.
    double number_at(const Json* j, std::string_view key)
    {
        const Json* v = j ? j->get(key) : nullptr;
        return v && v->is_number() ? v->as_number() : 0.0;
    }
    /// The box in `j`, with 0 for each number it lacks; an empty box when `j` is null.
    Box box_at(const Json* j)
    {
        return j ? Box { number_at(j, "x"), number_at(j, "y"), number_at(j, "width"),
            number_at(j, "height") }
                 : Box { };
    }
    /// The string at `key`; nothing when there is none.
    std::optional<std::string> optional_string_at(const Json& j, std::string_view key)
    {
        const Json* v = j.get(key);
        return v && v->is_string() ? std::optional<std::string>(v->as_string()) : std::nullopt;
    }
    /// The index of `word` in `names`, or 0.
    template <std::size_t N>
    std::size_t index_of(const std::array<std::string_view, N>& names, const std::string& word)
    {
        for (std::size_t i = 0; i < N; ++i) {
            if (names[i] == word) {
                return i;
            }
        }
        return 0;
    }
    /// Each entry of the array at `key`; none when it is not an array.
    template <class F> void each(const Json& j, std::string_view key, F&& f)
    {
        if (const Json* a = j.get(key); a && a->is_array()) {
            for (const auto& item : a->as_array()) {
                if (item.is_object()) {
                    f(item);
                }
            }
        }
    }

} // namespace

Json to_json(const SequenceGeometry& seq)
{
    Json lifelines = Json::object();
    for (const auto& id : seq.lifelines.keys()) {
        const Lifeline& l = *seq.lifelines.find(id);
        lifelines.add(
            id, Json(Json::Object { { "x", l.x }, { "top", l.top }, { "bottom", l.bottom } }));
    }
    Json activations = Json::array();
    for (const auto& [element, box] : seq.activations) {
        activations.push(Json(Json::Object { { "element", element }, { "box", to_json(box) } }));
    }
    Json messages = Json::array();
    for (const auto& m : seq.messages) {
        Json points = Json::array();
        for (const auto& p : m.points) {
            points.push(point_json(p));
        }
        Json message(Json::Object { { "from", m.from }, { "to", m.to },
            { "style", kMessageStyleNames[static_cast<std::size_t>(m.style)] },
            { "points", std::move(points) },
            { "fromEnd", kMessageEndNames[static_cast<std::size_t>(m.from_end)] },
            { "toEnd", kMessageEndNames[static_cast<std::size_t>(m.to_end)] },
            { "create", m.create } });
        if (m.text) {
            message.set("text", Json(*m.text));
        }
        messages.push(std::move(message));
    }
    Json destroys = Json::array();
    for (const auto& p : seq.destroys) {
        destroys.push(point_json(p));
    }
    Json frames = Json::array();
    for (const auto& f : seq.frames) {
        Json separators = Json::array();
        for (const auto& sep : f.separators) {
            Json s(Json::Object { { "y", sep.y } });
            if (sep.label) {
                s.set("label", Json(*sep.label));
            }
            separators.push(std::move(s));
        }
        Json frame(Json::Object { { "frame", frame_kind_name(f.frame) }, { "box", to_json(f.box) },
            { "separators", std::move(separators) } });
        if (f.label) {
            frame.set("label", Json(*f.label));
        }
        frames.push(std::move(frame));
    }
    Json notes = Json::array(), refs = Json::array();
    for (const auto& [box, text] : seq.notes) {
        notes.push(Json(Json::Object { { "box", to_json(box) }, { "text", text } }));
    }
    for (const auto& [box, label] : seq.refs) {
        refs.push(Json(Json::Object { { "box", to_json(box) }, { "label", label } }));
    }
    return Json(Json::Object { { "lifelines", std::move(lifelines) },
        { "activations", std::move(activations) }, { "messages", std::move(messages) },
        { "destroys", std::move(destroys) }, { "frames", std::move(frames) },
        { "notes", std::move(notes) }, { "refs", std::move(refs) } });
}

SequenceGeometry sequence_from_json(const Json& json)
{
    SequenceGeometry seq;
    if (!json.is_object()) {
        return seq;
    }
    if (const Json* lifelines = json.get("lifelines"); lifelines && lifelines->is_object()) {
        for (const auto& [id, l] : lifelines->as_object()) {
            seq.lifelines.set(
                id, Lifeline { number_at(&l, "x"), number_at(&l, "top"), number_at(&l, "bottom") });
        }
    }
    each(json, "activations", [&](const Json& a) {
        seq.activations.emplace_back(a.string_at("element"), box_at(a.get("box")));
    });
    each(json, "messages", [&](const Json& m) {
        SequenceMessageGeometry g;
        g.from = m.string_at("from");
        g.to = m.string_at("to");
        g.style = static_cast<MessageStyle>(index_of(kMessageStyleNames, m.string_at("style")));
        each(m, "points",
            [&](const Json& p) { g.points.push_back({ number_at(&p, "x"), number_at(&p, "y") }); });
        g.text = optional_string_at(m, "text");
        g.from_end = static_cast<MessageEnd>(index_of(kMessageEndNames, m.string_at("fromEnd")));
        g.to_end = static_cast<MessageEnd>(index_of(kMessageEndNames, m.string_at("toEnd")));
        const Json* create = m.get("create");
        g.create = create && create->is_bool() && create->as_bool();
        seq.messages.push_back(std::move(g));
    });
    each(json, "destroys",
        [&](const Json& p) { seq.destroys.push_back({ number_at(&p, "x"), number_at(&p, "y") }); });
    each(json, "frames", [&](const Json& f) {
        FrameGeometry g;
        g.frame = static_cast<FrameKind>(index_of(kFrameKindNames, f.string_at("frame")));
        g.box = box_at(f.get("box"));
        g.label = optional_string_at(f, "label");
        each(f, "separators", [&](const Json& s) {
            g.separators.push_back({ number_at(&s, "y"), optional_string_at(s, "label") });
        });
        seq.frames.push_back(std::move(g));
    });
    each(json, "notes",
        [&](const Json& n) { seq.notes.emplace_back(box_at(n.get("box")), n.string_at("text")); });
    each(json, "refs",
        [&](const Json& r) { seq.refs.emplace_back(box_at(r.get("box")), r.string_at("label")); });
    return seq;
}

Json to_json(const std::vector<DecorationGeometry>& decorations)
{
    Json out = Json::array();
    for (const auto& d : decorations) {
        Json decoration(Json::Object { { "index", d.index }, { "box", to_json(d.box) } });
        if (!d.connector.empty()) {
            Json points = Json::array();
            for (const auto& p : d.connector) {
                points.push(point_json(p));
            }
            decoration.set("connector", std::move(points));
        }
        out.push(std::move(decoration));
    }
    return out;
}

std::vector<DecorationGeometry> decorations_from_json(const Json& json)
{
    std::vector<DecorationGeometry> out;
    if (!json.is_array()) {
        return out;
    }
    for (const auto& d : json.as_array()) {
        const Json* index = d.get("index");
        const Json* box = d.get("box");
        if (!index || !index->is_number() || !box || !box->is_object()) {
            continue;
        }
        // Below a billion: far past any view's list, and within what converts to an index.
        const double n = index->as_number();
        if (!(n >= 0 && n < 1e9 && n == std::floor(n))) {
            continue;
        }
        DecorationGeometry g;
        g.index = static_cast<std::size_t>(n);
        g.box = box_at(box);
        each(d, "connector", [&](const Json& p) {
            g.connector.push_back({ number_at(&p, "x"), number_at(&p, "y") });
        });
        out.push_back(std::move(g));
    }
    return out;
}

} // namespace dd

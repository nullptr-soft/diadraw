#include "diadraw/model/operations.hpp"

#include "diadraw/model/views.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>

#include "diadraw/base/overloaded.hpp"

namespace dd {

namespace {

    using IdSet = std::unordered_set<std::string, StringHash, std::equal_to<>>;

    std::string quoted(std::string_view s) { return "\"" + std::string(s) + "\""; }

    /// Keys are written as `key value`, so they must be names.
    std::optional<Error> check_keys(const Style& style, std::string_view what)
    {
        for (const auto& [k, v] : style) {
            if (!is_name(k)) {
                return Error { "Key " + quoted(k) + " of " + std::string(what) + " is not a name" };
            }
        }
        return std::nullopt;
    }

    bool has(const IdSet& set, std::string_view id) { return set.find(id) != set.end(); }

    bool any_in(const std::vector<ElementId>& ids, const IdSet& set)
    {
        return std::any_of(ids.begin(), ids.end(), [&](const auto& id) { return has(set, id); });
    }

    bool mentions(const LayoutHint& hint, const IdSet& ids, const IdSet& relationships)
    {
        return std::visit(
            overloaded {
                [&](const RouteHint& h) { return has(relationships, h.relationship); },
                [&](const ConnectorHint& h) { return has(relationships, h.relationship); },
                [&](const PinHint& h) { return has(ids, h.element) || has(ids, h.reference); },
                [&](const PinAtHint& h) { return has(ids, h.element); },
                [&](const AlignHint& h) { return any_in(h.elements, ids); },
                [&](const OrderHint& h) { return any_in(h.elements, ids); },
                [&](const SizeHint& h) { return has(ids, h.element); },
                [&](const RotateHint& h) { return has(ids, h.element); },
                [&](const DirectionHint& h) { return has(ids, h.element); },
            },
            hint);
    }

    /// Whether `d` is placed by one of `ids`: beside it, or around it.
    bool mentions(const Decoration& d, const IdSet& ids)
    {
        return (d.reference && has(ids, *d.reference)) || any_in(d.around, ids);
    }

    /// Why the decoration at `index` cannot lose its name (`replacing`: the decoration that would
    /// take its place, nothing when it goes): an arrow of the view ends at it.
    std::optional<std::string> arrow_end_problem(
        const View& view, std::size_t index, const Decoration* replacing)
    {
        const Decoration& d = view.decorations[index];
        if (!d.name || d.kind == DecorationKind::Arrow
            || (replacing && replacing->name == d.name
                && replacing->kind != DecorationKind::Arrow)) {
            return std::nullopt;
        }
        const DecorationEnd end { *d.name, true };
        if (std::any_of(view.decorations.begin(), view.decorations.end(), [&](const auto& other) {
                return other.kind == DecorationKind::Arrow
                    && (other.from == end || other.to == end);
            })) {
            return "An arrow ends at " + quoted(*d.name) + ": remove the arrow first";
        }
        return std::nullopt;
    }

    /// Why arrow `d` (or the ends of another decoration, which has none) cannot stand in `view`.
    std::optional<std::string> arrow_problem(
        const Model& model, const View& view, const Decoration& d)
    {
        if (d.kind != DecorationKind::Arrow) {
            if (d.from || d.to) {
                return "Only an arrow has ends";
            }
            return std::nullopt;
        }
        if (d.text || d.placement || d.reference || !d.around.empty() || d.at || d.width) {
            return "An arrow has only its two ends: no text and no place of its own";
        }
        if (!d.from || !d.to) {
            return "An arrow needs both its ends";
        }
        if (!d.from->decoration && !d.to->decoration) {
            return "An arrow ends at a decoration: between two elements, add a relationship";
        }
        if (*d.from == *d.to) {
            return "An arrow joins two different things";
        }
        for (const auto* e : { &*d.from, &*d.to }) {
            if (!e->decoration) {
                // One that shares a decoration's name is written from the top level (`.memo`).
                if (!model.elements.contains(e->id)) {
                    return "Element " + quoted(e->id) + " not found";
                }
                continue;
            }
            auto it = std::find_if(view.decorations.begin(), view.decorations.end(),
                [&](const Decoration& other) { return other.name == e->id; });
            if (it == view.decorations.end()) {
                return "The view has no decoration named " + quoted(e->id);
            }
            if (it->kind == DecorationKind::Arrow) {
                return "An arrow ends at a note, text, box or legend, not at another arrow";
            }
        }
        return std::nullopt;
    }

    /// Why `d` cannot stand in `view` as the text writes decorations (`replacing`: the index it
    /// takes the place of), so that what an operation adds always prints and reads back the same;
    /// nothing when it can.
    std::optional<std::string> decoration_problem(const Model& model, const View& view,
        const Decoration& d, std::optional<std::size_t> replacing)
    {
        const std::string word(decoration_word(d.kind));
        const bool beside = d.placement || d.reference;
        if (d.placement.has_value() != d.reference.has_value()) {
            return "A " + word + "'s placement needs both a side and an element";
        }
        if (int(beside) + int(!d.around.empty()) + int(d.at.has_value()) > 1) {
            return "A " + word
                + " is placed one way: beside an element, around elements or at a point";
        }
        if (!d.around.empty() && d.kind != DecorationKind::Box) {
            return "Only a box is drawn around elements";
        }
        if (d.width.has_value() != d.height.has_value() || (d.width && !d.at)) {
            return "A " + word + "'s size goes with its point: at X, Y size W, H";
        }
        if (d.kind == DecorationKind::Box && d.around.empty() && !(d.at && d.width)) {
            return "A box is drawn around elements, or at a point with a size";
        }
        if (d.kind == DecorationKind::Legend && d.text) {
            return "A legend has no text of its own";
        }
        if (auto problem = arrow_problem(model, view, d)) {
            return problem;
        }
        // `note ""` reads back and draws, so only a missing text cannot print.
        if ((d.kind == DecorationKind::Note || d.kind == DecorationKind::Text) && !d.text) {
            return "A " + word + " needs its text";
        }
        if (d.reference && !model.elements.contains(*d.reference)) {
            return "Element " + quoted(*d.reference) + " not found";
        }
        for (const auto& id : d.around) {
            if (!model.elements.contains(id)) {
                return "Element " + quoted(id) + " not found";
            }
        }
        if (d.name) {
            for (std::size_t i = 0; i < view.decorations.size(); ++i) {
                if (i != replacing && view.decorations[i].name == d.name) {
                    return "The view already has a decoration named " + quoted(*d.name);
                }
            }
        }
        return std::nullopt;
    }

    /// Sequence steps without those that involve any of `ids`; nullopt when none do.
    std::optional<std::vector<SequenceItem>> strip_steps(
        const std::vector<SequenceItem>& items, const IdSet& ids)
    {
        bool changed = false;
        std::vector<SequenceItem> out;
        out.reserve(items.size());
        for (const auto& item : items) {
            bool involved = std::visit(
                overloaded {
                    [&](const SequenceMessage& m) {
                        return (m.from_end == MessageEnd::Lifeline && has(ids, m.from))
                            || (m.to_end == MessageEnd::Lifeline && has(ids, m.to));
                    },
                    [&](const SequenceActivation& a) { return has(ids, a.element); },
                    [&](const SequenceDestroy& d) { return has(ids, d.element); },
                    [&](const SequenceInvariant& i) { return has(ids, i.element); },
                    [&](const SequenceCoregion& c) { return has(ids, c.element); },
                    [&](const SequenceNote& n) { return any_in(n.over, ids); },
                    [&](const SequenceRef& r) { return any_in(r.over, ids); },
                    [&](const SequenceContinuation& c) { return any_in(c.over, ids); },
                    // Dividers, delays and frames name no element; constraints name messages.
                    [&](const auto&) { return false; },
                },
                static_cast<const SequenceItem::variant&>(item));
            if (involved) {
                changed = true;
                continue;
            }
            if (const auto* coregion = std::get_if<SequenceCoregion>(&item)) {
                if (auto stripped = strip_steps(coregion->items, ids)) {
                    out.emplace_back(SequenceCoregion { coregion->element, std::move(*stripped) });
                    changed = true;
                } else {
                    out.push_back(item);
                }
                continue;
            }
            if (const auto* frame = std::get_if<SequenceFrame>(&item)) {
                SequenceFrame copy = *frame;
                for (auto& section : copy.sections) {
                    if (auto stripped = strip_steps(section.items, ids)) {
                        section.items = std::move(*stripped);
                        changed = true;
                    }
                }
                out.emplace_back(std::move(copy));
            } else {
                out.push_back(item);
            }
        }
        if (!changed) {
            return std::nullopt;
        }
        return out;
    }

    /// Whether a message in `items` (frames and coregions included) is named `name`.
    bool has_message(const std::vector<SequenceItem>& items, std::string_view name)
    {
        for (const auto& item : items) {
            if (const auto* m = std::get_if<SequenceMessage>(&item); m && m->name == name) {
                return true;
            }
            if (const auto* f = std::get_if<SequenceFrame>(&item)) {
                for (const auto& section : f->sections) {
                    if (has_message(section.items, name)) {
                        return true;
                    }
                }
            }
            if (const auto* c = std::get_if<SequenceCoregion>(&item);
                c && has_message(c->items, name)) {
                return true;
            }
        }
        return false;
    }

    /// The names of the messages in `items`, frames and coregions included.
    void message_names(
        const std::vector<SequenceItem>& items, std::set<std::string, std::less<>>& out)
    {
        for (const auto& item : items) {
            if (const auto* m = std::get_if<SequenceMessage>(&item); m && m->name) {
                out.insert(*m->name);
            }
            if (const auto* f = std::get_if<SequenceFrame>(&item)) {
                for (const auto& section : f->sections) {
                    message_names(section.items, out);
                }
            }
            if (const auto* c = std::get_if<SequenceCoregion>(&item)) {
                message_names(c->items, out);
            }
        }
    }

    /// Sequence steps without those that involve any of `ids`, and without the constraints that
    /// named a message that went with them; nullopt when no step involves them.
    std::optional<std::vector<SequenceItem>> strip_sequence(
        const std::vector<SequenceItem>& items, const IdSet& ids)
    {
        auto out = strip_steps(items, ids);
        if (!out) {
            return out;
        }
        std::set<std::string, std::less<>> names;
        message_names(*out, names);
        drop_orphan_constraints(*out, names);
        return out;
    }

    /// The view without selectors and hints that name any of `ids`; nullopt when nothing changes.
    std::optional<View> strip_references(
        const View& view, const IdSet& ids, const IdSet& relationships)
    {
        View out = view;
        auto drop = [&](std::vector<Selector>& v) {
            v.erase(std::remove_if(v.begin(), v.end(), [&](const auto& s) { return has(ids, s); }),
                v.end());
        };
        drop(out.include);
        drop(out.exclude);
        out.hints.erase(std::remove_if(out.hints.begin(), out.hints.end(),
                            [&](const auto& h) { return mentions(h, ids, relationships); }),
            out.hints.end());
        // A decoration that goes takes the arrows that end at it.
        const auto going = decorations_going(
            view, [&](std::size_t, const Decoration& d) { return mentions(d, ids); },
            [&](std::string_view id) { return has(ids, id); });
        for (auto it = going.rbegin(); it != going.rend(); ++it) {
            out.decorations.erase(out.decorations.begin() + static_cast<std::ptrdiff_t>(*it));
        }
        if (out.include.size() == view.include.size() && out.exclude.size() == view.exclude.size()
            && out.hints.size() == view.hints.size()
            && out.decorations.size() == view.decorations.size()) {
            return std::nullopt;
        }
        return out;
    }

    /// Applies `element` (old id → new) to every element a sequence's steps name, frames included.
    template <class Rename>
    void rename_in_sequence(std::vector<SequenceItem>& items, const Rename& element)
    {
        for (auto& item : items) {
            std::visit(overloaded {
                           [&](SequenceMessage& m) {
                               if (m.from_end == MessageEnd::Lifeline) {
                                   m.from = element(m.from);
                               }
                               if (m.to_end == MessageEnd::Lifeline) {
                                   m.to = element(m.to);
                               }
                           },
                           [&](SequenceActivation& a) { a.element = element(a.element); },
                           [&](SequenceDestroy& d) { d.element = element(d.element); },
                           [&](SequenceInvariant& i) { i.element = element(i.element); },
                           [&](SequenceContinuation& c) {
                               for (auto& id : c.over) {
                                   id = element(id);
                               }
                           },
                           [&](SequenceCoregion& c) {
                               c.element = element(c.element);
                               rename_in_sequence(c.items, element);
                           },
                           [&](SequenceNote& n) {
                               for (auto& id : n.over) {
                                   id = element(id);
                               }
                           },
                           [&](SequenceRef& r) {
                               for (auto& id : r.over) {
                                   id = element(id);
                               }
                           },
                           [&](SequenceFrame& f) {
                               for (auto& section : f.sections) {
                                   rename_in_sequence(section.items, element);
                               }
                           },
                           [](auto&) { },
                       },
                static_cast<SequenceItem::variant&>(item));
        }
    }

    Operation one_or_batch(std::vector<Operation> ops)
    {
        if (ops.size() == 1) {
            return std::move(ops.front());
        }
        return op::Batch { std::move(ops) };
    }

    const View* find_view(const Model& m, std::string_view id) { return m.views.find(id); }

    /// Whether `kind` is a port, or may be one for all the model knows: it does not have the
    /// libraries, so a kind built on a library's (`uml:inputpin`) may be.
    bool maybe_port(const Model& model, const std::string& kind)
    {
        const auto lineage = kind_lineage(model.kinds, kind);
        return !lineage.empty()
            && (lineage.back() == kPortKind || lineage.back().find(':') != std::string::npos);
    }

    class Applier {
    public:
        Applier(Model& m, Inverse inverse)
            : m_(m)
            , inverse_(inverse)
        {
        }

        /// Why a scenario's steps cannot be added: one names an element the model does not have.
        /// Also what the language could not write back: a message's ends, `new`, and the names
        /// constraints refer to, as lowering checks them.
        [[nodiscard]] std::optional<std::string> steps_problem(const Scenario& s) const
        {
            for (const auto& id : sequence_participants(s.steps)) {
                if (!m_.elements.contains(id)) {
                    return "Element " + quoted(id) + " in scenario " + quoted(s.id) + " not found";
                }
            }
            std::set<std::string, std::less<>> names;
            std::vector<const std::string*> refs;
            std::optional<std::string> why;
            // A message's name reads as an element's or a scenario's where a constraint names it,
            // from the scenario's scope out, as lowering resolves it.
            auto names_an_element = [&](const std::string& name) {
                for (std::string_view scope = s.id;;) {
                    const auto dot = scope.rfind('.');
                    scope
                        = dot == std::string_view::npos ? std::string_view() : scope.substr(0, dot);
                    const std::string path = scope.empty() ? name : std::string(scope) + "." + name;
                    // The scenario's own id too: it is not in the model until it is added.
                    if (m_.elements.contains(path) || m_.scenarios.contains(path) || path == s.id) {
                        return true;
                    }
                    if (scope.empty()) {
                        return false;
                    }
                }
            };
            // In the order the steps are written: who has taken part, and who is destroyed.
            std::set<ElementId, std::less<>> seen, destroyed;
            std::optional<ElementId> coregion;
            auto take_part = [&](const std::vector<const ElementId*>& ids) {
                for (const ElementId* id : ids) {
                    if (destroyed.contains(*id)) {
                        why = "Element " + quoted(*id) + " takes part in scenario " + quoted(s.id)
                            + " after it is destroyed";
                        return;
                    }
                }
                for (const ElementId* id : ids) {
                    seen.insert(*id);
                }
            };
            auto all = [](const std::vector<ElementId>& v) {
                std::vector<const ElementId*> out;
                for (const auto& id : v) {
                    out.push_back(&id);
                }
                return out;
            };
            auto walk = [&](auto& self, const std::vector<SequenceItem>& items) -> void {
                for (const auto& item : items) {
                    if (why) {
                        return;
                    }
                    if (const auto* m = std::get_if<SequenceMessage>(&item)) {
                        if (m->from_end == MessageEnd::Lost || m->to_end == MessageEnd::Found) {
                            why = "A lost message ends at lost, and a found one starts at found";
                        } else if (m->from_end != MessageEnd::Lifeline
                            && m->to_end != MessageEnd::Lifeline) {
                            why = "A message has a participant at one end at least";
                        } else if (m->create && m->to_end != MessageEnd::Lifeline) {
                            why = "A message creates the participant it goes to";
                        } else if ((m->from_end == MessageEnd::Lifeline
                                       && (m->from == "lost" || m->from == "found"))
                            || (m->to_end == MessageEnd::Lifeline
                                && (m->to == "lost" || m->to == "found"))) {
                            why = "An element named lost or found reads as a message's end there: "
                                  "rename the element";
                        } else if (m->name && !is_name(*m->name)) {
                            why = "A message's name is a name: " + quoted(*m->name);
                        } else if (m->name && is_step_word(*m->name)) {
                            why = quoted(*m->name)
                                + " starts a step, so it cannot name a message: name it " + *m->name
                                + "_msg or another name";
                        } else if (m->name && names_an_element(*m->name)) {
                            why = quoted(*m->name)
                                + " is an element's or a scenario's name, so it cannot name a "
                                  "message: name it "
                                + *m->name + "_msg or another name";
                        } else if (m->name && !names.insert(*m->name).second) {
                            why = "Another message in scenario " + quoted(s.id) + " is named "
                                + quoted(*m->name);
                        } else if (m->create && (m->from == m->to || seen.contains(m->to))) {
                            why = "A message creates " + quoted(m->to)
                                + " after it takes part in scenario " + quoted(s.id);
                        } else if (coregion && m->from != *coregion && m->to != *coregion) {
                            why = "A message in the coregion over " + quoted(*coregion)
                                + " is not on its lifeline";
                        } else {
                            std::vector<const ElementId*> ends;
                            if (m->from_end == MessageEnd::Lifeline) {
                                ends.push_back(&m->from);
                            }
                            if (m->to_end == MessageEnd::Lifeline) {
                                ends.push_back(&m->to);
                            }
                            take_part(ends);
                        }
                    } else if (const auto* gone = std::get_if<SequenceDestroy>(&item)) {
                        take_part({ &gone->element });
                        if (!why && !destroyed.insert(gone->element).second) {
                            why = "Element " + quoted(gone->element)
                                + " is destroyed twice in scenario " + quoted(s.id);
                        }
                    } else if (const auto* a = std::get_if<SequenceActivation>(&item)) {
                        take_part({ &a->element });
                    } else if (const auto* n = std::get_if<SequenceNote>(&item)) {
                        take_part(all(n->over));
                    } else if (const auto* r = std::get_if<SequenceRef>(&item)) {
                        take_part(all(r->over));
                    } else if (const auto* cont = std::get_if<SequenceContinuation>(&item)) {
                        take_part(all(cont->over));
                    } else if (const auto* i = std::get_if<SequenceInvariant>(&item)) {
                        take_part({ &i->element });
                    } else if (const auto* t = std::get_if<SequenceTime>(&item)) {
                        refs.push_back(&t->message);
                    } else if (const auto* d = std::get_if<SequenceDuration>(&item)) {
                        refs.push_back(&d->from);
                        refs.push_back(&d->to);
                    } else if (const auto* o = std::get_if<SequenceOrder>(&item)) {
                        if (o->before == o->after) {
                            why = "A message cannot come before itself: " + quoted(o->before);
                        }
                        refs.push_back(&o->before);
                        refs.push_back(&o->after);
                    } else if (const auto* c = std::get_if<SequenceCoregion>(&item)) {
                        take_part({ &c->element });
                        std::optional<ElementId> outer = std::exchange(coregion, c->element);
                        if (!why) {
                            self(self, c->items);
                        }
                        coregion = std::move(outer);
                    } else if (const auto* f = std::get_if<SequenceFrame>(&item)) {
                        const bool one = f->frame == FrameKind::Neg || f->frame == FrameKind::Assert
                            || f->frame == FrameKind::Ignore || f->frame == FrameKind::Consider;
                        if (one && f->sections.size() > 1) {
                            why = "A "
                                + std::string(f->frame == FrameKind::Neg ? "neg"
                                        : f->frame == FrameKind::Assert  ? "assert"
                                        : f->frame == FrameKind::Ignore  ? "ignore"
                                                                         : "consider")
                                + " frame has one section";
                        }
                        for (const auto& section : f->sections) {
                            self(self, section.items);
                        }
                    }
                }
            };
            walk(walk, s.steps);
            if (why) {
                return why;
            }
            for (const std::string* r : refs) {
                if (!names.contains(*r)) {
                    return "No message is named " + quoted(*r) + " in scenario " + quoted(s.id);
                }
            }
            return std::nullopt;
        }

        /// Whether an element `id` would take the name of a message of a scenario in its scope,
        /// where a constraint naming the message would read as the element.
        [[nodiscard]] bool names_a_message(std::string_view id) const
        {
            if (m_.scenarios.empty()) {
                return false;
            }
            const auto dot = id.rfind('.');
            const std::string_view name = dot == std::string_view::npos ? id : id.substr(dot + 1);
            const std::string_view scope
                = dot == std::string_view::npos ? std::string_view() : id.substr(0, dot);
            for (const auto& sc : m_.scenarios) {
                if (!scope.empty()
                    && !(sc.id.size() > scope.size() && sc.id.starts_with(scope)
                        && sc.id[scope.size()] == '.')) {
                    continue;
                }
                if (has_message(sc.steps, name)) {
                    return true;
                }
            }
            return false;
        }

        /// Why `e` cannot be in `parent`, or, for an element already in the model (`existing`) that
        /// takes a kind that can't contain others, why it cannot: what is in it (contained_in).
        [[nodiscard]] std::optional<std::string> containment_problem(
            const Element& e, const std::optional<ElementId>& parent, bool existing) const
        {
            if (parent) {
                if (const Element* owner = m_.elements.find(*parent);
                    owner && !can_contain(m_.kinds, owner->kind) && !maybe_port(m_, e.kind)) {
                    return cannot_contain(*owner, e.id);
                }
            }
            if (existing && !can_contain(m_.kinds, e.kind)) {
                if (const Element* inside = contained_in(m_, e.id)) {
                    return cannot_contain(e, inside->id);
                }
            }
            return std::nullopt;
        }

        /// A port sits on its owner's edge and holds nothing, as the language says.
        /// Only an element already in the model can hold anything: `existing` says to look.
        std::optional<std::string> port_problem(const Element& e, bool existing) const
        {
            if (e.parent) {
                if (const Element* owner = m_.elements.find(*e.parent);
                    owner && is_port_kind(m_.kinds, owner->kind)) {
                    return "Port " + quoted(owner->id) + " holds nothing, so " + quoted(e.id)
                        + " cannot be in it";
                }
            }
            if (!is_port_kind(m_.kinds, e.kind)) {
                return std::nullopt;
            }
            if (!e.parent) {
                return "Port " + quoted(e.id) + " sits on an element's edge, so it needs a parent";
            }
            if (!e.member_of.empty()) {
                return "Port " + quoted(e.id) + " sits on its owner's edge, so it is in no group";
            }
            if (!existing) {
                return std::nullopt;
            }
            for (const auto& other : m_.elements) {
                if (other.parent == e.id
                    || std::find(other.member_of.begin(), other.member_of.end(), e.id)
                        != other.member_of.end()) {
                    return "Port " + quoted(e.id) + " holds nothing, and " + quoted(other.id)
                        + " is in it";
                }
            }
            for (const auto& r : m_.relationships) {
                if (std::find(r.member_of.begin(), r.member_of.end(), e.id) != r.member_of.end()) {
                    return "Port " + quoted(e.id) + " holds nothing, and " + quoted(r.id)
                        + " is in it";
                }
            }
            return std::nullopt;
        }

        /// Why a list of facts is not one an item can hold: each a name, once, with a value.
        static std::optional<std::string> facts_problem(const std::string& what, const Facts& facts)
        {
            for (std::size_t i = 0; i < facts.size(); ++i) {
                const Fact& f = facts[i];
                if (!is_name(f.name)) {
                    return what + " has a fact that is not a name: " + quoted(f.name);
                }
                if (is_clause_keyword(f.name)) {
                    return what + " has a fact " + quoted(f.name)
                        + ", which is a clause of the language";
                }
                if (f.values.empty()) {
                    return what + " has the fact " + quoted(f.name) + " without a value";
                }
                for (std::size_t j = 0; j < i; ++j) {
                    if (facts[j].name == f.name) {
                        return what + " has the fact " + quoted(f.name) + " twice";
                    }
                }
            }
            return std::nullopt;
        }

        Result<Operation> operator()(const op::AddElement& o)
        {
            const auto& e = o.element;
            if (e.id.empty() || e.id.ends_with('.')) {
                return fail(quoted(e.id), " is not an element name");
            }
            if (m_.elements.contains(e.id)) {
                return fail("Element ", quoted(e.id), " already exists");
            }
            if (m_.scenarios.contains(e.id)) {
                return fail(quoted(e.id), " is a scenario");
            }
            if (names_a_message(e.id)) {
                return fail(quoted(e.id), " is a message's name in a scenario");
            }
            if (auto why = takes_a_lines_name(e.id)) {
                return *why;
            }
            if (e.parent && !m_.elements.contains(*e.parent)) {
                return fail("Parent ", quoted(*e.parent), " of ", quoted(e.id), " not found");
            }
            if (e.group && !m_.groups.contains(*e.group)) {
                return fail("Group ", quoted(*e.group), " of ", quoted(e.id), " not found");
            }
            if (auto why = attachment_problem(m_, e)) {
                return fail(*why);
            }
            if (auto why = facts_problem("Element " + quoted(e.id), e.facts)) {
                return fail(*why);
            }
            if (auto why = membership_problem(m_, e.id, e.member_of, Member::Element)) {
                return fail(*why);
            }
            if (auto why = e.compartments_problem()) {
                return fail(*why);
            }
            if (auto why = port_problem(e, false)) {
                return fail(*why);
            }
            if (auto why = containment_problem(e, e.parent, false)) {
                return fail(*why);
            }
            // Removing the element takes the blocks that name it, so undo puts back those that were
            // already there.
            m_.elements.set(e.id, e);
            if (inverse_ == Inverse::Discarded) {
                return Operation { op::RemoveElement { e.id } };
            }
            return with_rules(op::RemoveElement { e.id },
                restoring(rules_naming_one(e.id, false))); // what it will take
        }

        Result<Operation> operator()(const op::RemoveElement& o)
        {
            if (!m_.elements.contains(o.id)) {
                return fail("Element ", quoted(o.id), " not found");
            }
            // Removing an element removes its descendants, what sits on them, and every
            // relationship touching them.
            auto ids = m_.removed_with(o.id);
            IdSet id_set(ids.begin(), ids.end());
            // The relationships touching them go, and the lines that end on those.
            std::set<std::string, std::less<>> touching_ids;
            for (const auto& r : m_.relationships) {
                if (has(id_set, r.source.element) || has(id_set, r.target.element)) {
                    touching_ids.insert(r.id);
                }
            }
            for (auto& id : m_.lines_on(touching_ids)) {
                touching_ids.insert(std::move(id));
            }
            IdSet rel_ids(touching_ids.begin(), touching_ids.end());
            std::vector<OrderedMap<Relationship>::Ptr> touching;
            for (const Relationship* r : ends_first(rel_ids)) {
                touching.push_back(m_.relationships.get(r->id));
            }
            // What is attached to one of those relationships and stays is no longer attached.
            std::vector<const Element*> detached = attached_to(rel_ids, id_set);

            // Restore parents before children, then relationships once their endpoints exist, then
            // what is attached to them, then views.
            std::vector<Operation> restore;
            std::vector<Operation> after_relationships;
            bool any_on = false;
            for (const auto& id : ids) {
                const Element* e = m_.elements.find(id);
                any_on = any_on || e->on.has_value()
                    || (e->on_relationship && has(rel_ids, *e->on_relationship));
            }
            if (!any_on) {
                for (const auto& id : ids) {
                    restore.emplace_back(op::AddElement { *m_.elements.find(id) });
                }
            } else {
                // Back in the model's order, so undo keeps it, each after its parent (a model from
                // JSON may list a child first). An element declared before what it is attached to
                // comes back without its `on`, which is set once that element is back.
                std::vector<const Element*> waiting;
                for (const auto& e : m_.elements) {
                    if (has(id_set, e.id)) {
                        waiting.push_back(&e);
                    }
                }
                IdSet back;
                std::vector<Operation> ons;
                while (!waiting.empty()) {
                    std::vector<const Element*> later;
                    for (const Element* e : waiting) {
                        if (e->parent && has(id_set, *e->parent) && !has(back, *e->parent)) {
                            later.push_back(e);
                            continue;
                        }
                        if (e->on_relationship && has(rel_ids, *e->on_relationship)) {
                            // Attached to a line that comes back after the elements.
                            Element bare = *e;
                            bare.on_relationship.reset();
                            restore.emplace_back(op::AddElement { std::move(bare) });
                            after_relationships.emplace_back(op::UpdateElement { *e });
                        } else if (e->on && has(id_set, *e->on) && !has(back, *e->on)) {
                            Element bare = *e;
                            bare.on.reset();
                            restore.emplace_back(op::AddElement { std::move(bare) });
                            ons.emplace_back(op::UpdateElement { *e });
                        } else {
                            restore.emplace_back(op::AddElement { *e });
                        }
                        back.insert(e->id);
                    }
                    if (later.size() == waiting.size()) {
                        // A parent loop, which no operation makes: these go back as they are, and
                        // undo reports it.
                        for (const Element* e : later) {
                            restore.emplace_back(op::AddElement { *e });
                        }
                        break;
                    }
                    waiting = std::move(later);
                }
                for (auto& update : ons) {
                    restore.push_back(std::move(update));
                }
            }
            for (const auto& r : touching) {
                restore.emplace_back(op::AddRelationship { *r });
            }
            for (auto& update : after_relationships) {
                restore.push_back(std::move(update));
            }
            for (const Element* e : detached) {
                restore.emplace_back(op::UpdateElement { *e });
            }
            // What is `in` a removed element leaves it. What comes back is in it again once every
            // removed element is back: it comes back without those groups, which are set after.
            std::vector<Operation> memberships;
            auto outside = [&](std::vector<ElementId> groups) {
                std::erase_if(groups, [&](const ElementId& g) { return has(id_set, g); });
                return groups;
            };
            for (auto& back : restore) {
                if (auto* add = std::get_if<op::AddElement>(&back);
                    add && any_in(add->element.member_of, id_set)) {
                    // The whole element: this AddElement may be the copy without its `on` (above).
                    memberships.emplace_back(
                        op::UpdateElement { *m_.elements.find(add->element.id) });
                    add->element.member_of = outside(std::move(add->element.member_of));
                } else if (auto* line = std::get_if<op::AddRelationship>(&back);
                    line && any_in(line->relationship.member_of, id_set)) {
                    memberships.emplace_back(op::UpdateRelationship { line->relationship });
                    line->relationship.member_of = outside(std::move(line->relationship.member_of));
                }
            }
            // An element or a line that stays leaves the removed groups, and drops a fact's values
            // that name a removed element (the fact when none is left); undo puts them back once
            // the elements are. One pass over each, one update each.
            auto strip_facts = [&](const Facts& facts) -> std::optional<Facts> {
                bool names = false;
                for (const auto& f : facts) {
                    if (f.value_kind == FactValueKind::Element) {
                        for (const auto& v : f.values) {
                            names = names || has(id_set, v);
                        }
                    }
                }
                if (!names) {
                    return std::nullopt;
                }
                Facts out;
                for (const auto& f : facts) {
                    Fact kept = f;
                    if (f.value_kind == FactValueKind::Element) {
                        std::erase_if(
                            kept.values, [&](const std::string& v) { return has(id_set, v); });
                    }
                    if (!kept.values.empty()) {
                        out.push_back(std::move(kept));
                    }
                }
                return out;
            };
            struct Left {
                std::string id;
                std::optional<std::vector<ElementId>> member_of;
                std::optional<Facts> facts;
            };
            std::vector<Left> left_elements;
            for (const auto& e : m_.elements) {
                if (has(id_set, e.id)) {
                    continue;
                }
                const bool leaves = any_in(e.member_of, id_set);
                auto facts = strip_facts(e.facts);
                if (!leaves && !facts) {
                    continue;
                }
                memberships.emplace_back(op::UpdateElement { e });
                left_elements.push_back(
                    { e.id, leaves ? std::optional(outside(e.member_of)) : std::nullopt,
                        std::move(facts) });
            }
            std::vector<Left> left_lines;
            for (const auto& r : m_.relationships) {
                if (has(rel_ids, r.id)) {
                    continue;
                }
                const bool leaves = any_in(r.member_of, id_set);
                auto facts = strip_facts(r.facts);
                if (!leaves && !facts) {
                    continue;
                }
                memberships.emplace_back(op::UpdateRelationship { r });
                left_lines.push_back(
                    { r.id, leaves ? std::optional(outside(r.member_of)) : std::nullopt,
                        std::move(facts) });
            }
            for (auto& update : memberships) {
                restore.push_back(std::move(update));
            }

            // A scenario declared in a removed element goes with it, and the others drop the steps
            // that involve the removed elements.
            std::vector<Scenario> stripped_scenarios;
            IdSet gone_scenarios;
            for (const auto& s : m_.scenarios) {
                if (auto dot = s.id.rfind('.'); dot != std::string::npos
                    && has(id_set, std::string_view(s.id).substr(0, dot))) {
                    restore.emplace_back(op::AddScenario { s });
                    gone_scenarios.insert(s.id);
                } else if (auto steps = strip_sequence(s.steps, id_set)) {
                    restore.emplace_back(op::ReplaceScenario { s });
                    stripped_scenarios.push_back({ s.id, s.name, std::move(*steps) });
                }
            }

            // Views drop every reference to the removed elements; a view scoped to one goes away.
            std::vector<std::pair<std::string, std::optional<View>>> view_changes;
            for (const auto& view : m_.views) {
                if ((view.scope && has(id_set, *view.scope))
                    || (view.scenario && has(gone_scenarios, *view.scenario))) {
                    restore.emplace_back(op::AddView { view });
                    view_changes.emplace_back(view.id, std::nullopt);
                    continue;
                }
                if (auto stripped = strip_references(view, id_set, rel_ids)) {
                    restore.emplace_back(op::ReplaceView { view });
                    view_changes.emplace_back(view.id, std::move(stripped));
                }
            }

            // A style block that names a removed element or line goes with it (a name that is a
            // kind in use stays: the block styles the kind).
            std::vector<std::size_t> gone_rules = rules_naming(id_set, rel_ids);
            for (auto& add : restoring(gone_rules)) {
                restore.push_back(std::move(add));
            }

            detach(detached);
            for (const auto& id : ids) {
                m_.elements.erase(id);
            }
            for (const auto& r : touching) {
                m_.relationships.erase(r->id);
            }
            // Only the groups and the facts change: the element may have been detached from a
            // removed line above.
            for (auto& left : left_elements) {
                Element now = *m_.elements.find(left.id);
                if (left.member_of) {
                    now.member_of = std::move(*left.member_of);
                }
                if (left.facts) {
                    now.facts = std::move(*left.facts);
                }
                m_.elements.set(left.id, std::move(now));
            }
            for (auto& left : left_lines) {
                Relationship now = *m_.relationships.find(left.id);
                if (left.member_of) {
                    now.member_of = std::move(*left.member_of);
                }
                if (left.facts) {
                    now.facts = std::move(*left.facts);
                }
                m_.relationships.set(left.id, std::move(now));
            }
            erase_rules(gone_rules);
            for (const auto& id : gone_scenarios) {
                m_.scenarios.erase(id);
            }
            for (auto& s : stripped_scenarios) {
                std::string id = s.id; // before the move: argument order is unspecified
                m_.scenarios.set(std::move(id), std::move(s));
            }
            for (auto& [id, change] : view_changes) {
                if (change) {
                    m_.views.set(id, std::move(*change));
                } else {
                    m_.views.erase(id);
                }
            }
            return one_or_batch(std::move(restore));
        }

        Result<Operation> operator()(const op::RenameElement& o)
        {
            const Element* existing = m_.elements.find(o.id);
            if (!existing) {
                return fail("Element ", quoted(o.id), " not found");
            }
            Element updated = *existing;
            Operation inverse = op::RenameElement { o.id, existing->name };
            updated.name = o.name;
            m_.elements.set(o.id, std::move(updated));
            return inverse;
        }

        Result<Operation> operator()(const op::ChangeElementId& o)
        {
            if (!m_.elements.contains(o.id)) {
                return fail("Element ", quoted(o.id), " not found");
            }
            // Only the last part changes: the element stays where it is in the hierarchy.
            auto dot = o.id.rfind('.');
            std::string_view head = dot == std::string::npos
                ? std::string_view { }
                : std::string_view(o.id).substr(0, dot + 1);
            std::string_view to(o.to);
            if (to.substr(0, head.size()) != head
                || to.find('.', head.size()) != std::string_view::npos) {
                return fail(
                    quoted(o.to), " must keep the place of ", quoted(o.id), " in the model");
            }
            if (!is_name(to.substr(head.size()))) {
                return fail(quoted(to.substr(head.size())), " is not an element name");
            }
            return change_id(o);
        }

        Result<Operation> operator()(const op::MoveElement& o)
        {
            const Element* element = m_.elements.find(o.id);
            if (!element) {
                return fail("Element ", quoted(o.id), " not found");
            }
            if (o.parent) {
                if (!m_.elements.contains(*o.parent)) {
                    return fail("Element ", quoted(*o.parent), " not found");
                }
                if (is_within(*o.parent, o.id) || m_.is_inside(*o.parent, o.id)) {
                    return fail(quoted(o.id), " cannot move into itself");
                }
                if (auto why = containment_problem(*element, o.parent, false)) {
                    return fail(*why);
                }
            }
            // `group` is an id the groups have afterwards: one that stays, or one a rename gives.
            if (o.group) {
                const bool stays = m_.groups.contains(*o.group) && !o.groups.count(*o.group);
                const bool given = std::any_of(o.groups.begin(), o.groups.end(),
                    [&](const auto& g) { return g.second == *o.group; });
                if (!stays && !given) {
                    return fail("Group ", quoted(*o.group), " not found");
                }
            }
            // Its own last part, under the new parent: `shop.web` into `edge` is `edge.web`.
            auto dot = o.id.rfind('.');
            std::string local = dot == std::string::npos ? o.id : o.id.substr(dot + 1);
            if (local.empty()
                || (element->parent ? *element->parent + "." + local : local) != o.id) {
                return fail(
                    quoted(o.id), " is not named by its place in the model: it cannot move");
            }
            ElementId to = o.parent ? *o.parent + "." + local : local;
            for (const auto& line : o.lines) {
                if (!m_.relationships.contains(line)) {
                    return fail("Relationship ", quoted(line), " not found");
                }
            }
            if (o.after_line
                && (!m_.relationships.contains(*o.after_line)
                    || std::ranges::find(o.lines, *o.after_line) != o.lines.end())) {
                return fail(
                    "Relationship ", quoted(*o.after_line), " is not one to put the lines after");
            }
            // Where its lines were, for the inverse: after the line before the first of them.
            const std::set<std::string_view> own_lines(o.lines.begin(), o.lines.end());
            std::optional<RelationshipId> line_before;
            if (!o.lines.empty()) {
                for (const auto& r : m_.relationships) {
                    if (own_lines.contains(r.id)) {
                        break;
                    }
                    line_before = r.id;
                }
            }
            if (o.before && (!m_.elements.contains(*o.before) || is_within(*o.before, o.id))) {
                return fail("Element ", quoted(*o.before), " is not one to move ", quoted(o.id),
                    " in front of");
            }
            // Where it was, for the inverse: in front of its next sibling in the same body (parent
            // and group), past its descendants and other groups' elements; none, as for its
            // parent's last child, and it goes back last.
            std::optional<ElementId> next;
            {
                bool past = false;
                for (const auto& e : m_.elements) {
                    if (e.id == o.id) {
                        past = true;
                        continue;
                    }
                    if (!past || is_within(e.id, o.id) || m_.is_inside(e.id, o.id)) {
                        continue;
                    }
                    if (element->parent && e.id != *element->parent
                        && !is_within(e.id, *element->parent)
                        && !m_.is_inside(e.id, *element->parent)) {
                        break; // out of its parent's subtree
                    }
                    if (e.parent == element->parent && e.group == element->group) {
                        next = e.id;
                        break;
                    }
                }
            }
            op::MoveElement inverse { to, element->parent, std::nullopt, element->group, { }, { } };
            auto moved = m_.renamed_ids(o.id, to);
            inverse.before = next; // never inside the element, so its id stays
            // The renames first (they check every new id), then the parent, group and place change.
            std::optional<ElementId> before = o.before;
            if (to != o.id) {
                auto changed = change_id(
                    op::ChangeElementId { o.id, to, o.relationships, o.groups, std::nullopt });
                if (!changed) {
                    return changed.error();
                }
                const auto& back = std::get<op::ChangeElementId>(*changed);
                inverse.relationships = back.relationships;
                inverse.groups = back.groups;
                if (before) {
                    auto it = moved.find(*before);
                    if (it != moved.end()) {
                        before = it->second;
                    }
                }
            }
            Element now = *m_.elements.find(to);
            now.parent = o.parent;
            now.group = o.group;
            m_.elements.set(to, std::move(now));
            // The subtree goes in front of `before`, else after the new parent's last descendant.
            std::vector<ElementId> subtree;
            std::vector<ElementId> rest;
            for (const auto& e : m_.elements) {
                (e.id == to || is_within(e.id, to) || m_.is_inside(e.id, to) ? subtree : rest)
                    .push_back(e.id);
            }
            std::size_t at = rest.size();
            // The last element of its group in the new body, and what that element holds: in a
            // group block it goes last in the block, as the text writes it.
            std::optional<std::size_t> group_end;
            if (!before && o.group) {
                const ElementId* last = nullptr;
                for (std::size_t i = 0; i < rest.size(); ++i) {
                    const Element* e = m_.elements.find(rest[i]);
                    if (e->parent == o.parent && e->group == o.group) {
                        last = &rest[i];
                    }
                    if (last
                        && (rest[i] == *last || is_within(rest[i], *last)
                            || m_.is_inside(rest[i], *last))) {
                        group_end = i + 1;
                    }
                }
            }
            if (before) {
                at = static_cast<std::size_t>(
                    std::find(rest.begin(), rest.end(), *before) - rest.begin());
            } else if (group_end) {
                at = *group_end;
            } else if (o.parent) {
                for (std::size_t i = 0; i < rest.size(); ++i) {
                    if (rest[i] == *o.parent || is_within(rest[i], *o.parent)
                        || m_.is_inside(rest[i], *o.parent)) {
                        at = i + 1;
                    }
                }
            }
            OrderedMap<Element> ordered;
            auto put = [&](const ElementId& id) { ordered.set(id, m_.elements.get(id)); };
            for (std::size_t i = 0; i < at; ++i) {
                put(rest[i]);
            }
            for (const auto& id : subtree) {
                put(id);
            }
            for (std::size_t i = at; i < rest.size(); ++i) {
                put(rest[i]);
            }
            m_.elements = std::move(ordered);
            // Its lines go where its declaration now is, in the relationships' order too.
            if (!o.lines.empty()) {
                // Through the renames change_id applied: none when the id stays.
                const auto* renames = to != o.id ? &o.relationships : nullptr;
                auto renamed_line = [&](const RelationshipId& id) -> const RelationshipId& {
                    if (!renames) {
                        return id;
                    }
                    auto it = renames->find(id);
                    return it == renames->end() ? id : it->second;
                };
                std::vector<RelationshipId> lines;
                for (const auto& line : o.lines) {
                    lines.push_back(renamed_line(line));
                }
                std::optional<RelationshipId> after;
                if (o.after_line) {
                    after = renamed_line(*o.after_line);
                }
                // Defensive: change_id renamed every line it was given to one that exists.
                for (const auto& line : lines) {
                    if (!m_.relationships.contains(line)) {
                        return fail("Relationship ", quoted(line), " not found");
                    }
                }
                if (after && !m_.relationships.contains(*after)) {
                    return fail("Relationship ", quoted(*after), " not found");
                }
                const std::set<std::string_view> moving(lines.begin(), lines.end());
                OrderedMap<Relationship> reordered;
                auto put_lines = [&] {
                    for (const auto& line : lines) {
                        reordered.set(line, m_.relationships.get(line));
                    }
                };
                if (!after) {
                    put_lines();
                }
                for (const auto& r : m_.relationships) {
                    if (moving.contains(r.id)) {
                        continue;
                    }
                    reordered.set(r.id, m_.relationships.get(r.id));
                    if (after && r.id == *after) {
                        put_lines();
                    }
                }
                m_.relationships = std::move(reordered);
                inverse.lines = std::move(lines);
                if (line_before) {
                    inverse.after_line = renamed_line(*line_before);
                }
            }
            return Operation { std::move(inverse) };
        }

        /// ChangeElementId once `o.to` is checked as a place for the element: the ids, references
        /// and derived ids change, and the inverse comes back.
        Result<Operation> change_id(const op::ChangeElementId& o)
        {
            if (auto why = takes_a_lines_name(o.to)) {
                return *why;
            }

            // The element and its descendants, each with its new id.
            auto moved = m_.renamed_ids(o.id, o.to);
            for (const auto& [from, now] : moved) {
                if (now != from && m_.elements.contains(now) && !moved.count(now)) {
                    return fail("Element ", quoted(now), " already exists");
                }
                if (now != from && m_.scenarios.contains(now)) {
                    return fail(quoted(now), " is a scenario");
                }
                if (now != from && names_a_message(now)) {
                    return fail(quoted(now), " is a message's name in a scenario");
                }
            }
            // A scenario declared in a moved element moves with it, as a child would.
            auto scenario_id = [&](const ElementId& id) -> ElementId {
                auto last_dot = id.rfind('.');
                if (last_dot == std::string::npos) {
                    return id;
                }
                auto it = moved.find(std::string_view(id).substr(0, last_dot));
                return it == moved.end() ? id : it->second + id.substr(last_dot);
            };
            std::vector<ElementId> scenario_ids; // each scenario's id after the change, in order
            scenario_ids.reserve(m_.scenarios.size());
            for (const auto& s : m_.scenarios) {
                ElementId now = scenario_id(s.id);
                if (now != s.id && (m_.elements.contains(now) || m_.scenarios.contains(now))) {
                    return fail(quoted(now), " already exists");
                }
                scenario_ids.push_back(std::move(now));
            }
            // A style block follows a renamed element only between names no element uses as a kind,
            // so that the rename back brings it back.
            for (const auto& [from, now] : moved) {
                if (m_.styles.empty()) {
                    break; // no block to keep or refuse
                }
                if (now == from || moved.count(now)) {
                    continue;
                }
                const bool now_is_kind = m_.kind_in_use(now);
                const bool from_is_kind = m_.kind_in_use(from);
                for (const auto& rule : m_.styles) {
                    if (!rule.names_by_id() || rule.imported_from) {
                        continue;
                    }
                    // A block of the new name would start naming the element, and leave with it on
                    // the way back.
                    if (*rule.kind == now && !now_is_kind) {
                        return fail("A style block already names ", quoted(now));
                    }
                    // The element's own block would land on a kind in use and stay there on the way
                    // back.
                    if (*rule.kind == from && !from_is_kind && now_is_kind) {
                        return fail("A style block names ", quoted(from), ", and ", quoted(now),
                            " is a kind in use");
                    }
                }
            }
            for (const auto& [from, now] : o.relationships) {
                if (!m_.relationships.contains(from)) {
                    return fail("Relationship ", quoted(from), " not found");
                }
                if (now.empty()) {
                    return fail("Relationship ", quoted(from), " cannot get an empty id");
                }
            }
            for (const auto& [from, now] : o.groups) {
                if (!m_.groups.contains(from)) {
                    return fail("Group ", quoted(from), " not found");
                }
                if (now.empty()) {
                    return fail("Group ", quoted(from), " cannot get an empty id");
                }
            }

            auto element = [&](const ElementId& id) -> const ElementId& {
                auto it = moved.find(id);
                return it == moved.end() ? id : it->second;
            };
            auto element_opt = [&](std::optional<ElementId>& id) {
                if (id) {
                    *id = element(*id);
                }
            };
            auto elements = [&](std::vector<ElementId>& ids) {
                for (auto& id : ids) {
                    id = element(id);
                }
            };
            // Facts that name an element follow it, as `on` does.
            auto names_moved = [&](const Facts& facts) {
                for (const auto& f : facts) {
                    if (f.value_kind == FactValueKind::Element) {
                        for (const auto& v : f.values) {
                            if (moved.count(v)) {
                                return true;
                            }
                        }
                    }
                }
                return false;
            };
            auto fact_elements = [&](Facts& facts) {
                for (auto& f : facts) {
                    if (f.value_kind == FactValueKind::Element) {
                        elements(f.values);
                    }
                }
            };
            auto renamed = [](const std::map<std::string, std::string>& renames,
                               const std::string& id) -> const std::string& {
                auto it = renames.find(id);
                return it == renames.end() ? id : it->second;
            };

            // Everything is rebuilt in the same order: derived ids count on the declaration order.
            OrderedMap<Group> groups;
            for (const auto& g : m_.groups) {
                const GroupId& id = renamed(o.groups, g.id);
                if (groups.contains(id)) {
                    return fail("Group ", quoted(id), " already exists");
                }
                if (id == g.id && !(g.parent && o.groups.count(*g.parent))) {
                    groups.set(id, m_.groups.get(g.id));
                    continue;
                }
                Group copy = g;
                copy.id = id;
                if (copy.parent) {
                    copy.parent = renamed(o.groups, *copy.parent);
                }
                groups.set(id, std::move(copy));
            }
            OrderedMap<Relationship> relationships;
            for (const auto& r : m_.relationships) {
                const RelationshipId& id = renamed(o.relationships, r.id);
                if (relationships.contains(id)) {
                    return fail("Relationship ", quoted(id), " already exists");
                }
                const bool grouped_moved = std::any_of(r.member_of.begin(), r.member_of.end(),
                    [&](const auto& g) { return moved.count(g) > 0; });
                // An end that is a line follows the line's new id.
                auto line_moved = [&](const Endpoint& e) {
                    return e.relationship && o.relationships.count(*e.relationship);
                };
                if (id == r.id && !moved.count(r.source.element) && !moved.count(r.target.element)
                    && !line_moved(r.source) && !line_moved(r.target) && !grouped_moved
                    && !names_moved(r.facts)) {
                    relationships.set(id, m_.relationships.get(r.id));
                    continue;
                }
                Relationship copy = r;
                copy.id = id;
                copy.source.element = element(r.source.element);
                copy.target.element = element(r.target.element);
                fact_elements(copy.facts);
                elements(copy.member_of);
                for (Endpoint* end : { &copy.source, &copy.target }) {
                    if (end->relationship) {
                        end->relationship = renamed(o.relationships, *end->relationship);
                    }
                }
                relationships.set(id, std::move(copy));
            }
            OrderedMap<Element> elements_after;
            for (const auto& e : m_.elements) {
                bool regrouped = e.group && o.groups.count(*e.group);
                const bool on_moved = (e.on && moved.count(*e.on))
                    || (e.on_relationship && o.relationships.count(*e.on_relationship))
                    || names_moved(e.facts);
                const bool grouped_moved = std::any_of(e.member_of.begin(), e.member_of.end(),
                    [&](const auto& g) { return moved.count(g) > 0; });
                if (!moved.count(e.id) && !regrouped && !on_moved && !grouped_moved) {
                    elements_after.set(e.id, m_.elements.get(e.id));
                    continue;
                }
                Element copy = e;
                copy.id = element(e.id);
                if (e.id == o.id && o.name) {
                    copy.name = *o.name;
                }
                element_opt(copy.parent);
                element_opt(copy.on);
                fact_elements(copy.facts);
                elements(copy.member_of);
                if (copy.on_relationship) {
                    copy.on_relationship = renamed(o.relationships, *copy.on_relationship);
                }
                if (copy.group) {
                    copy.group = renamed(o.groups, *copy.group);
                }
                std::string id = copy.id;
                elements_after.set(std::move(id), std::move(copy));
            }
            OrderedMap<View> views;
            for (const auto& v : m_.views) {
                View copy = v;
                element_opt(copy.scope);
                for (auto* selectors : { &copy.include, &copy.exclude }) {
                    for (auto& s : *selectors) {
                        if (!is_wildcard_selector(s)) {
                            s = element(s);
                        }
                    }
                }
                for (auto& hint : copy.hints) {
                    std::visit(overloaded {
                                   [&](RouteHint& h) {
                                       h.relationship = renamed(o.relationships, h.relationship);
                                   },
                                   [&](ConnectorHint& h) {
                                       h.relationship = renamed(o.relationships, h.relationship);
                                   },
                                   [&](PinHint& h) {
                                       h.element = element(h.element);
                                       h.reference = element(h.reference);
                                   },
                                   [&](AlignHint& h) { elements(h.elements); },
                                   [&](OrderHint& h) { elements(h.elements); },
                                   [&](auto& h) { h.element = element(h.element); },
                               },
                        hint);
                }
                if (copy.scenario) {
                    copy.scenario = scenario_id(*copy.scenario);
                }
                for (auto& d : copy.decorations) {
                    element_opt(d.reference);
                    elements(d.around);
                    for (auto* e : { &d.from, &d.to }) {
                        if (*e && !(*e)->decoration) {
                            (*e)->id = element((*e)->id);
                        }
                    }
                }
                if (copy == v) {
                    views.set(v.id, m_.views.get(v.id));
                } else {
                    views.set(v.id, std::move(copy));
                }
            }

            // A style block that names a moved element names it by its new id, unless the name is
            // also a kind in use: the block stays with the kind. Nothing fails from here on, so the
            // rules change in place, and only when one names a moved element.
            for (auto& rule : m_.styles) {
                if (rule.names_by_id() && !rule.imported_from && moved.count(*rule.kind)
                    && !m_.kind_in_use(*rule.kind)) {
                    rule.kind = element(*rule.kind);
                }
            }

            OrderedMap<Scenario> scenarios;
            std::size_t at = 0;
            for (const auto& s : m_.scenarios) {
                ElementId& now = scenario_ids[at++];
                // Most scenarios name none of the moved elements: those are shared, not copied.
                const auto names = sequence_participants(s.steps);
                auto is_moved = [&](const ElementId& id) { return moved.count(id) > 0; };
                if (now == s.id && std::none_of(names.begin(), names.end(), is_moved)) {
                    scenarios.set(s.id, m_.scenarios.get(s.id));
                    continue;
                }
                Scenario copy = s;
                copy.id = std::move(now);
                rename_in_sequence(copy.steps, element);
                if (copy == s) {
                    scenarios.set(s.id, m_.scenarios.get(s.id));
                } else {
                    std::string id = copy.id;
                    scenarios.set(std::move(id), std::move(copy));
                }
            }

            op::ChangeElementId inverse { o.to, o.id, { }, { }, { } };
            if (o.name) {
                inverse.name = m_.elements.find(o.id)->name;
            }
            m_.elements = std::move(elements_after);
            m_.relationships = std::move(relationships);
            m_.groups = std::move(groups);
            m_.views = std::move(views);
            m_.scenarios = std::move(scenarios);
            for (const auto& [from, now] : o.relationships) {
                inverse.relationships[now] = from;
            }
            for (const auto& [from, now] : o.groups) {
                inverse.groups[now] = from;
            }
            return Operation { std::move(inverse) };
        }

        Result<Operation> operator()(const op::UpdateElement& o)
        {
            const Element& e = o.element;
            const Element* existing = m_.elements.find(e.id);
            if (!existing) {
                return fail("Element ", quoted(e.id), " not found");
            }
            if (e.parent != existing->parent || e.group != existing->group) {
                return fail("Updating ", quoted(e.id), " cannot move it");
            }
            if (!is_qualified_name(e.kind)) {
                return fail("Kind ", quoted(e.kind), " of ", quoted(e.id), " is not a name");
            }
            if (e.shape && !is_qualified_name(*e.shape)) {
                return fail("Shape ", quoted(*e.shape), " of ", quoted(e.id), " is not a name");
            }
            for (const auto& tag : e.tags) {
                if (tag.empty()) {
                    return fail("Element ", quoted(e.id), " has an empty tag");
                }
            }
            if (e.style) {
                if (auto why = inline_style_problem(*e.style)) {
                    return fail("Element ", quoted(e.id), ": ", *why);
                }
            }
            if (auto why = attachment_problem(m_, e)) {
                return fail(*why);
            }
            if (auto why = facts_problem("Element " + quoted(e.id), e.facts)) {
                return fail(*why);
            }
            if (auto why = membership_problem(m_, e.id, e.member_of, Member::Element)) {
                return fail(*why);
            }
            if (auto why = e.compartments_problem()) {
                return fail(*why);
            }
            if (e.kind != existing->kind || e.member_of != existing->member_of) {
                if (auto why = port_problem(e, e.kind != existing->kind)) {
                    return fail(*why);
                }
            }
            if (e.kind != existing->kind) {
                if (auto why = containment_problem(e, e.parent, true)) {
                    return fail(*why);
                }
            }
            Operation inverse = op::UpdateElement { *existing };
            m_.elements.set(e.id, e);
            return inverse;
        }

        Result<Operation> operator()(const op::AddRelationship& o)
        {
            const auto& r = o.relationship;
            if (m_.relationships.contains(r.id)) {
                return fail("Relationship ", quoted(r.id), " already exists");
            }
            if (m_.elements.contains(r.id)) {
                return fail(quoted(r.id),
                    " is an element's id, so it cannot name a line: name the line otherwise");
            }
            if (auto bad = check_endpoints(r.id, r.source, r.target, false)) {
                return *bad;
            }
            if (r.kind && !is_qualified_name(*r.kind)) {
                return fail(
                    "Kind ", quoted(*r.kind), " of relationship ", quoted(r.id), " is not a name");
            }
            if (auto why = facts_problem("Relationship " + quoted(r.id), r.facts)) {
                return fail(*why);
            }
            if (auto why = membership_problem(m_, r.id, r.member_of, Member::Line)) {
                return fail(*why);
            }
            m_.relationships.set(r.id, r);
            if (inverse_ == Inverse::Discarded) {
                return Operation { op::RemoveRelationship { r.id } };
            }
            return with_rules(
                op::RemoveRelationship { r.id }, restoring(rules_naming_one(r.id, true)));
        }

        Result<Operation> operator()(const op::ReconnectRelationship& o)
        {
            const Relationship* existing = m_.relationships.find(o.id);
            if (!existing) {
                return fail("Relationship ", quoted(o.id), " not found");
            }
            if (auto bad = check_endpoints(o.id, o.source, o.target, true)) {
                return *bad;
            }
            auto renamed = [&](const RelationshipId& id) {
                auto it = o.renames.find(id);
                return it == o.renames.end() ? id : it->second;
            };
            for (const auto& [from, to] : o.renames) {
                if (!m_.relationships.contains(from)) {
                    return fail("Relationship ", quoted(from), " not found");
                }
                if (to.empty()) {
                    return fail("Relationship ", quoted(from), " cannot get an empty id");
                }
            }
            // The relationships in the same order, under their new ids.
            OrderedMap<Relationship> relationships;
            for (const auto& r : m_.relationships) {
                RelationshipId id = renamed(r.id);
                if (relationships.contains(id)) {
                    return fail("Relationship ", quoted(id), " already exists");
                }
                if (r.id == o.id) {
                    Relationship moved = r;
                    moved.id = id;
                    moved.source = o.source;
                    moved.target = o.target;
                    relationships.set(id, std::move(moved));
                } else if (id != r.id) {
                    Relationship copy = r;
                    copy.id = id;
                    relationships.set(id, std::move(copy));
                } else {
                    relationships.set(id, m_.relationships.get(r.id));
                }
            }
            op::ReconnectRelationship inverse { renamed(o.id), existing->source, existing->target,
                { } };
            for (const auto& [from, to] : o.renames) {
                if (from != to) {
                    inverse.renames[to] = from;
                }
            }
            // Routes and connectors follow their relationships.
            std::vector<View> rerouted;
            if (!o.renames.empty()) {
                for (const auto& view : m_.views) {
                    View copy = view;
                    bool changed = false;
                    for (auto& hint : copy.hints) {
                        if (RelationshipId* line = hint_line(hint)) {
                            RelationshipId id = renamed(*line);
                            if (id != *line) {
                                *line = std::move(id);
                                changed = true;
                            }
                        }
                    }
                    if (changed) {
                        rerouted.push_back(std::move(copy));
                    }
                }
            }
            m_.relationships = std::move(relationships);
            if (!o.renames.empty()) {
                follow_line_renames(renamed);
            }
            for (auto& v : rerouted) {
                std::string id = v.id;
                m_.views.set(std::move(id), std::move(v));
            }
            return Operation { std::move(inverse) };
        }

        Result<Operation> operator()(const op::RemoveRelationship& o)
        {
            auto existing = m_.relationships.get(o.id);
            if (!existing) {
                return fail("Relationship ", quoted(o.id), " not found");
            }
            // The lines that end on it go with it, and what is attached to it is no longer
            // attached.
            IdSet none;
            IdSet rel { o.id };
            for (auto& id : m_.lines_on({ o.id })) {
                rel.insert(std::move(id));
            }
            std::vector<Operation> restore;
            std::vector<OrderedMap<Relationship>::Ptr> gone;
            for (const Relationship* r : ends_first(rel)) {
                restore.emplace_back(op::AddRelationship { *r });
                gone.push_back(m_.relationships.get(r->id));
            }
            std::vector<const Element*> detached = attached_to(rel, none);
            for (const Element* e : detached) {
                restore.emplace_back(op::UpdateElement { *e });
            }
            // Routes and connectors for the relationships go with them.
            std::vector<View> stripped_views;
            for (const auto& view : m_.views) {
                if (auto stripped = strip_references(view, none, rel)) {
                    restore.emplace_back(op::ReplaceView { view });
                    stripped_views.push_back(std::move(*stripped));
                }
            }
            std::vector<std::size_t> gone_rules = rules_naming(none, rel);
            for (auto& add : restoring(gone_rules)) {
                restore.push_back(std::move(add));
            }
            detach(detached);
            for (const auto& r : gone) {
                m_.relationships.erase(r->id);
            }
            erase_rules(gone_rules);
            for (auto& v : stripped_views) {
                std::string id = v.id; // before the move: argument order is unspecified
                m_.views.set(std::move(id), std::move(v));
            }
            return one_or_batch(std::move(restore));
        }

        Result<Operation> operator()(const op::SetRelationshipLabel& o)
        {
            const Relationship* existing = m_.relationships.find(o.id);
            if (!existing) {
                return fail("Relationship ", quoted(o.id), " not found");
            }
            Operation inverse = op::SetRelationshipLabel { o.id, existing->label };
            Relationship updated = *existing;
            updated.label = o.label;
            m_.relationships.set(o.id, std::move(updated));
            return inverse;
        }

        Result<Operation> operator()(const op::UpdateRelationship& o)
        {
            const Relationship& r = o.relationship;
            const Relationship* existing = m_.relationships.find(r.id);
            if (!existing) {
                return fail("Relationship ", quoted(r.id), " not found");
            }
            if (r.source != existing->source || r.target != existing->target) {
                return fail("Updating ", quoted(r.id), " cannot reconnect it");
            }
            if (r.implied) {
                return fail("Relationship ", quoted(r.id), " cannot be implied in a model");
            }
            for (const auto& tag : r.tags) {
                if (tag.empty()) {
                    return fail("Relationship ", quoted(r.id), " has an empty tag");
                }
            }
            if (r.kind && !is_qualified_name(*r.kind)) {
                return fail(
                    "Kind ", quoted(*r.kind), " of relationship ", quoted(r.id), " is not a name");
            }
            if (r.style) {
                if (auto why = inline_style_problem(*r.style)) {
                    return fail("Relationship ", quoted(r.id), ": ", *why);
                }
            }
            if (auto why = facts_problem("Relationship " + quoted(r.id), r.facts)) {
                return fail(*why);
            }
            if (auto why = membership_problem(m_, r.id, r.member_of, Member::Line)) {
                return fail(*why);
            }
            Operation inverse = op::UpdateRelationship { *existing };
            m_.relationships.set(r.id, r);
            return inverse;
        }

        Result<Operation> operator()(const op::RenameRelationships& o)
        {
            std::map<std::string, std::string, std::less<>> renamed;
            for (const auto& r : o.renames) {
                if (!m_.relationships.contains(r.from)) {
                    return fail("Relationship ", quoted(r.from), " not found");
                }
                if (r.to.empty()) {
                    return fail("Relationship ", quoted(r.from), " needs an id");
                }
                if (!renamed.emplace(r.from, r.to).second) {
                    return fail("Relationship ", quoted(r.from), " is renamed twice");
                }
            }
            // An element's name wins over a line's, and a line that a line ends on, or that an
            // element is on, is named there: it keeps a name.
            for (const auto& [from, now] : renamed) {
                if (m_.elements.contains(now)) {
                    return fail(quoted(now),
                        " is an element's id, so it cannot name a line: name the line otherwise");
                }
                if (!is_name(now)) {
                    if (auto by = m_.named_by(from)) {
                        return fail("Relationship ", quoted(from), " is named by ", quoted(*by),
                            ": the line keeps a name while something names it");
                    }
                }
            }
            // An element on a renamed line still reaches it by the new name, in the block it is
            // declared in.
            for (const auto& e : m_.elements) {
                if (e.on_relationship) {
                    if (auto it = renamed.find(*e.on_relationship); it != renamed.end()) {
                        if (auto other = m_.element_named_instead(e.id, it->second)) {
                            return fail("Element ", quoted(e.id), " is on ", quoted(it->first),
                                ", and in its block ", quoted(it->second), " names ",
                                quoted(*other), ": name the line otherwise");
                        }
                    }
                }
            }
            std::set<std::string, std::less<>> taken;
            for (const auto& rel : m_.relationships) {
                auto it = renamed.find(rel.id);
                const std::string& id = it == renamed.end() ? rel.id : it->second;
                if (!taken.insert(id).second) {
                    return fail("Relationship ", quoted(id), " already exists");
                }
            }
            // A style block follows a renamed relationship, as it follows an element (between names
            // no item uses as a kind).
            for (const auto& [from, now] : renamed) {
                // A block of a name an element has too stays with the element.
                const bool from_is_kind = m_.kind_in_use(from) || m_.elements.contains(from);
                // A block landing on a kind in use would style that too, and stay with it on the
                // way back. (No line takes an element's id: refused above.)
                const bool now_is_kind = m_.kind_in_use(now);
                for (const auto& rule : m_.styles) {
                    if (!rule.names_by_id() || rule.imported_from) {
                        continue;
                    }
                    if (*rule.kind == now && !renamed.count(now) && !now_is_kind) {
                        return fail("A style block already names ", quoted(now));
                    }
                    if (*rule.kind != from || from_is_kind) {
                        continue;
                    }
                    // The line's own block follows it only to a name a block can have, and not onto
                    // an element or a kind in use.
                    if (!is_word_name(now)) {
                        return fail("A style block names ", quoted(from),
                            ": the line keeps a name while it has a style");
                    }
                    if (now_is_kind) {
                        return fail("A style block names ", quoted(from), ", and ", quoted(now),
                            " is a kind in use");
                    }
                }
            }
            for (auto& rule : m_.styles) {
                if (rule.names_by_id() && !rule.imported_from) {
                    if (auto it = renamed.find(*rule.kind); it != renamed.end()
                        && !m_.elements.contains(*rule.kind) && !m_.kind_in_use(*rule.kind)) {
                        rule.kind = it->second;
                    }
                }
            }
            // Rebuilt in the same order: the order is the declaration order, which derived ids
            // count on.
            OrderedMap<Relationship> relationships;
            for (const auto& rel : m_.relationships) {
                auto it = renamed.find(rel.id);
                if (it == renamed.end()) {
                    relationships.set(
                        rel.id, m_.relationships.get(rel.id)); // unchanged: the value is shared
                    continue;
                }
                Relationship moved = rel;
                moved.id = it->second;
                relationships.set(it->second, std::move(moved));
            }
            m_.relationships = std::move(relationships);
            follow_line_renames([&](const RelationshipId& id) -> RelationshipId {
                auto it = renamed.find(id);
                return it == renamed.end() ? id : it->second;
            });
            for (const auto& view : m_.views) {
                bool changed = false;
                View updated = view;
                for (auto& hint : updated.hints) {
                    RelationshipId* line = hint_line(hint);
                    if (!line) {
                        continue;
                    }
                    if (auto it = renamed.find(*line); it != renamed.end()) {
                        *line = it->second;
                        changed = true;
                    }
                }
                if (changed) {
                    std::string id = updated.id;
                    m_.views.set(std::move(id), std::move(updated));
                }
            }
            op::RenameRelationships inverse;
            for (const auto& r : o.renames) {
                inverse.renames.push_back({ r.to, r.from });
            }
            return Operation { std::move(inverse) };
        }

        Result<Operation> operator()(const op::AddGroup& o)
        {
            const auto& g = o.group;
            if (m_.groups.contains(g.id)) {
                return fail("Group ", quoted(g.id), " already exists");
            }
            if (g.parent && !m_.groups.contains(*g.parent)) {
                return fail("Parent group ", quoted(*g.parent), " not found");
            }
            m_.groups.set(g.id, g);
            return Operation { op::RemoveGroup { g.id } };
        }

        Result<Operation> operator()(const op::RemoveGroup& o)
        {
            const Group* existing = m_.groups.find(o.id);
            if (!existing) {
                return fail("Group ", quoted(o.id), " not found");
            }
            bool used = std::any_of(m_.elements.begin(), m_.elements.end(),
                            [&](const Element& e) { return e.group && *e.group == o.id; })
                || std::any_of(m_.groups.begin(), m_.groups.end(),
                    [&](const Group& g) { return g.parent && *g.parent == o.id; });
            if (used) {
                return fail("Group ", quoted(o.id), " is not empty");
            }
            Operation inverse = op::AddGroup { *existing };
            m_.groups.erase(o.id);
            return inverse;
        }

        /// What is wrong with what a view is of: a scope or a scenario that does not exist, or
        /// both.
        [[nodiscard]] std::optional<Error> bad_view_target(const View& v) const
        {
            if (v.scope && !m_.elements.contains(*v.scope)) {
                return fail("Scope ", quoted(*v.scope), " of view ", quoted(v.id), " not found");
            }
            if (v.scenario && !m_.scenarios.contains(*v.scenario)) {
                return fail(
                    "Scenario ", quoted(*v.scenario), " of view ", quoted(v.id), " not found");
            }
            if (v.scope && v.scenario) {
                return fail("View ", quoted(v.id), " is of a scenario and of an element");
            }
            return std::nullopt;
        }

        Result<Operation> operator()(const op::AddView& o)
        {
            const auto& v = o.view;
            if (m_.views.contains(v.id)) {
                return fail("View ", quoted(v.id), " already exists");
            }
            if (auto bad = bad_view_target(v)) {
                return *bad;
            }
            m_.views.set(v.id, v);
            return Operation { op::RemoveView { v.id } };
        }

        Result<Operation> operator()(const op::RemoveView& o)
        {
            const View* existing = find_view(m_, o.id);
            if (!existing) {
                return fail("View ", quoted(o.id), " not found");
            }
            Operation inverse = op::AddView { *existing };
            m_.views.erase(o.id);
            return inverse;
        }

        Result<Operation> operator()(const op::RenameView& o)
        {
            if (!m_.views.contains(o.id)) {
                return fail("View ", quoted(o.id), " not found");
            }
            // The id is written bare after `view`, so it must read back as one name.
            if (!is_name(o.to)) {
                return fail(quoted(o.to), " is not a view name");
            }
            if (o.to != o.id && m_.views.contains(o.to)) {
                return fail("View ", quoted(o.to), " already exists");
            }
            View renamed = *m_.views.find(o.id);
            renamed.id = o.to;
            m_.views.rename(o.id, o.to);
            m_.views.set(o.to, std::move(renamed)); // replaces the value where the key now stands
            return Operation { op::RenameView { o.to, o.id } };
        }

        Result<Operation> operator()(const op::ReplaceView& o)
        {
            const View* existing = find_view(m_, o.view.id);
            if (!existing) {
                return fail("View ", quoted(o.view.id), " not found");
            }
            if (auto bad = bad_view_target(o.view)) {
                return *bad;
            }
            Operation inverse = op::ReplaceView { *existing };
            m_.views.set(o.view.id, o.view);
            return inverse;
        }

        Result<Operation> operator()(const op::SetLayout& o)
        {
            const View* view = find_view(m_, o.view);
            if (!view) {
                return fail("View ", quoted(o.view), " not found");
            }
            Operation inverse = op::SetLayout { o.view, view->layout };
            View updated = *view;
            updated.layout = o.layout;
            m_.views.set(o.view, std::move(updated));
            return inverse;
        }

        /// Whether a selector by kind or tag means the same once it is written. A tag is quoted, so
        /// it may hold anything. A kind is written as it is: a name, not `tag`, which starts a tag.
        /// On its own it may not be an element's name; before a tag, any name stands for a kind.
        [[nodiscard]] bool reads_back(const KindSelector& by) const
        {
            if (!by.kind) {
                return true;
            }
            return *by.kind != kTagKeyword
                && (by.tag ? is_word_name(*by.kind)
                           : is_qualified_name(*by.kind) && !m_.elements.contains(*by.kind));
        }

        Result<Operation> operator()(const op::SetSelectors& o)
        {
            const View* view = find_view(m_, o.view);
            if (!view) {
                return fail("View ", quoted(o.view), " not found");
            }
            for (const auto* list : { &o.include, &o.exclude }) {
                for (const auto& s : *list) {
                    if (list == &o.exclude && s == kNeighboursSelector) {
                        return fail("View ", quoted(o.view),
                            " cannot exclude `**`: write `*`, which is all it shows");
                    }
                    const auto by = parse_kind_selector(s);
                    if (by && reads_back(*by)) {
                        continue;
                    }
                    if (by || (!is_wildcard_selector(s) && !m_.elements.contains(s))) {
                        return fail("View ", quoted(o.view), " cannot ",
                            list == &o.include ? "include " : "exclude ", quoted(s),
                            by ? ": that is not a kind's name" : ": there is no such element");
                    }
                }
            }
            Operation inverse = op::SetSelectors { o.view, view->include, view->exclude };
            View updated = *view;
            updated.include = o.include;
            updated.exclude = o.exclude;
            m_.views.set(o.view, std::move(updated));
            return inverse;
        }

        Result<Operation> operator()(const op::SetViewOf& o)
        {
            const View* view = find_view(m_, o.view);
            if (!view) {
                return fail("View ", quoted(o.view), " not found");
            }
            View updated = *view;
            updated.scope = o.scope;
            updated.scenario = o.scenario;
            if (auto bad = bad_view_target(updated)) {
                return *bad;
            }
            if (view->scenario.has_value() != updated.scenario.has_value()) {
                if (view->layout.algorithm == view->default_algorithm()) {
                    updated.layout = LayoutOptions { std::string(updated.default_algorithm()) };
                }
                if (updated.scenario) {
                    if (std::ranges::all_of(updated.include, is_wildcard_selector)) {
                        updated.include.clear();
                    }
                } else {
                    if (updated.include.empty()) {
                        updated.include = { "*" };
                    }
                    updated.autonumber.reset();
                }
            }
            Operation inverse = op::ReplaceView { *view };
            m_.views.set(o.view, std::move(updated));
            return inverse;
        }

        Result<Operation> operator()(const op::SetAutonumber& o)
        {
            const View* view = find_view(m_, o.view);
            if (!view) {
                return fail("View ", quoted(o.view), " not found");
            }
            if (o.autonumber && !view->scenario) {
                return fail("View ", quoted(o.view),
                    " has no messages to number: it is not a scenario's view");
            }
            Operation inverse = op::SetAutonumber { o.view, view->autonumber.value_or(false) };
            View updated = *view;
            updated.autonumber = o.autonumber ? std::optional(true) : std::nullopt;
            m_.views.set(o.view, std::move(updated));
            return inverse;
        }

        Result<Operation> operator()(const op::AddHint& o)
        {
            const View* view = find_view(m_, o.view);
            if (!view) {
                return fail("View ", quoted(o.view), " not found");
            }
            std::size_t index = o.index.value_or(view->hints.size());
            if (index > view->hints.size()) {
                return fail("Hint index ", std::to_string(index), " out of range");
            }
            View updated = *view;
            updated.hints.insert(
                updated.hints.begin() + static_cast<std::ptrdiff_t>(index), o.hint);
            m_.views.set(o.view, std::move(updated));
            return Operation { op::RemoveHint { o.view, index } };
        }

        Result<Operation> operator()(const op::RemoveHint& o)
        {
            const View* view = find_view(m_, o.view);
            if (!view) {
                return fail("View ", quoted(o.view), " not found");
            }
            if (o.index >= view->hints.size()) {
                return fail("Hint index ", std::to_string(o.index), " out of range");
            }
            View updated = *view;
            Operation inverse = op::AddHint { o.view, updated.hints[o.index], o.index };
            updated.hints.erase(updated.hints.begin() + static_cast<std::ptrdiff_t>(o.index));
            m_.views.set(o.view, std::move(updated));
            return inverse;
        }

        Result<Operation> operator()(const op::ReplaceHint& o)
        {
            const View* view = find_view(m_, o.view);
            if (!view) {
                return fail("View ", quoted(o.view), " not found");
            }
            if (o.index >= view->hints.size()) {
                return fail("Hint index ", std::to_string(o.index), " out of range");
            }
            View updated = *view;
            Operation inverse = op::ReplaceHint { o.view, o.index, updated.hints[o.index] };
            updated.hints[o.index] = o.hint;
            m_.views.set(o.view, std::move(updated));
            return inverse;
        }

        Result<Operation> operator()(const op::AddDecoration& o)
        {
            const View* view = find_view(m_, o.view);
            if (!view) {
                return fail("View ", quoted(o.view), " not found");
            }
            std::size_t index = o.index.value_or(view->decorations.size());
            if (index > view->decorations.size()) {
                return fail("Decoration index ", std::to_string(index), " out of range");
            }
            if (auto problem = decoration_problem(m_, *view, o.decoration, std::nullopt)) {
                return fail(*problem);
            }
            View updated = *view;
            updated.decorations.insert(
                updated.decorations.begin() + static_cast<std::ptrdiff_t>(index), o.decoration);
            m_.views.set(o.view, std::move(updated));
            return Operation { op::RemoveDecoration { o.view, index } };
        }

        Result<Operation> operator()(const op::RemoveDecoration& o)
        {
            const View* view = find_view(m_, o.view);
            if (!view) {
                return fail("View ", quoted(o.view), " not found");
            }
            if (o.index >= view->decorations.size()) {
                return fail("Decoration index ", std::to_string(o.index), " out of range");
            }
            if (auto problem = arrow_end_problem(*view, o.index, nullptr)) {
                return fail(*problem);
            }
            View updated = *view;
            Operation inverse = op::AddDecoration { o.view, updated.decorations[o.index], o.index };
            updated.decorations.erase(
                updated.decorations.begin() + static_cast<std::ptrdiff_t>(o.index));
            m_.views.set(o.view, std::move(updated));
            return inverse;
        }

        Result<Operation> operator()(const op::ReplaceDecoration& o)
        {
            const View* view = find_view(m_, o.view);
            if (!view) {
                return fail("View ", quoted(o.view), " not found");
            }
            if (o.index >= view->decorations.size()) {
                return fail("Decoration index ", std::to_string(o.index), " out of range");
            }
            if (auto problem = decoration_problem(m_, *view, o.decoration, o.index)) {
                return fail(*problem);
            }
            if (auto problem = arrow_end_problem(*view, o.index, &o.decoration)) {
                return fail(*problem);
            }
            View updated = *view;
            Operation inverse
                = op::ReplaceDecoration { o.view, o.index, updated.decorations[o.index] };
            updated.decorations[o.index] = o.decoration;
            m_.views.set(o.view, std::move(updated));
            return inverse;
        }

        Result<Operation> operator()(const op::UseLibrary& o)
        {
            auto uses = m_.libraries.value_or(std::vector<LibraryUse> { });
            if (std::any_of(uses.begin(), uses.end(),
                    [&](const LibraryUse& u) { return u.alias == o.use.alias; })) {
                return fail("Library alias ", quoted(o.use.alias), " is already in use");
            }
            if (o.use.alias == kTagKeyword || o.use.alias == kRelationshipBase) {
                return fail("Library alias ", quoted(o.use.alias), " is a keyword in a selector");
            }
            std::size_t at = std::min(o.index.value_or(uses.size()), uses.size());
            uses.insert(uses.begin() + static_cast<std::ptrdiff_t>(at), o.use);
            m_.libraries = std::move(uses);
            return Operation { op::UnuseLibrary { o.use.alias } };
        }

        Result<Operation> operator()(const op::UnuseLibrary& o)
        {
            auto uses = m_.libraries.value_or(std::vector<LibraryUse> { });
            auto it = std::find_if(
                uses.begin(), uses.end(), [&](const LibraryUse& u) { return u.alias == o.alias; });
            if (it == uses.end()) {
                return fail("Library alias ", quoted(o.alias), " not found");
            }
            auto index = static_cast<std::size_t>(it - uses.begin());
            Operation inverse = op::UseLibrary { *it, index };
            uses.erase(it);
            if (uses.empty()) {
                m_.libraries.reset();
            } else {
                m_.libraries = std::move(uses);
            }
            return inverse;
        }

        Result<Operation> operator()(const op::AddStyleRule& o)
        {
            if (auto err = check(o.rule)) {
                return *err;
            }
            std::size_t at = std::min(o.index.value_or(m_.styles.size()), m_.styles.size());
            m_.styles.insert(m_.styles.begin() + static_cast<std::ptrdiff_t>(at), o.rule);
            return Operation { op::RemoveStyleRule { at } };
        }

        Result<Operation> operator()(const op::RemoveStyleRule& o)
        {
            if (o.index >= m_.styles.size()) {
                return fail("Style block ", std::to_string(o.index), " not found");
            }
            Operation inverse = op::AddStyleRule { m_.styles[o.index], o.index };
            m_.styles.erase(m_.styles.begin() + static_cast<std::ptrdiff_t>(o.index));
            return inverse;
        }

        Result<Operation> operator()(const op::UpdateStyleRule& o)
        {
            if (o.index >= m_.styles.size()) {
                return fail("Style block ", std::to_string(o.index), " not found");
            }
            if (auto err = check(o.rule)) {
                return *err;
            }
            Operation inverse = op::UpdateStyleRule { o.index, m_.styles[o.index] };
            m_.styles[o.index] = o.rule;
            return inverse;
        }

        Result<Operation> operator()(const op::SetTheme& o)
        {
            if (o.theme && !is_qualified_name(*o.theme)) {
                return fail("Theme ", quoted(*o.theme), " is not a name");
            }
            if (o.view) {
                const View* view = m_.views.find(*o.view);
                if (!view) {
                    return fail("View ", quoted(*o.view), " not found");
                }
                Operation inverse = op::SetTheme { o.view, view->theme };
                View updated = *view;
                updated.theme = o.theme;
                m_.views.set(*o.view, std::move(updated));
                return inverse;
            }
            Operation inverse = op::SetTheme { std::nullopt, m_.theme };
            m_.theme = o.theme;
            return inverse;
        }

        Result<Operation> operator()(const op::DescribeModel& o)
        {
            Operation inverse = op::DescribeModel { m_.title, m_.description };
            m_.title = o.title;
            m_.description = o.description;
            return inverse;
        }

        Result<Operation> operator()(const op::SetNotation& o)
        {
            if (o.notation && !is_library_ref(*o.notation)) {
                return fail(
                    "Notation ", quoted(*o.notation), " is not a library's notation (alias:name)");
            }
            const View* view = m_.views.find(o.view);
            if (!view) {
                return fail("View ", quoted(o.view), " not found");
            }
            Operation inverse = op::SetNotation { o.view, view->notation };
            View updated = *view;
            updated.notation = o.notation;
            m_.views.set(o.view, std::move(updated));
            return inverse;
        }

        Result<Operation> operator()(const op::AddTheme& o)
        {
            if (auto err = check(o.theme)) {
                return *err;
            }
            if (find_theme(o.theme.name)) {
                return fail("Theme ", quoted(o.theme.name), " is already declared");
            }
            std::size_t at = std::min(o.index.value_or(m_.themes.size()), m_.themes.size());
            m_.themes.insert(m_.themes.begin() + static_cast<std::ptrdiff_t>(at), o.theme);
            return Operation { op::RemoveTheme { o.theme.name } };
        }

        Result<Operation> operator()(const op::RemoveTheme& o)
        {
            auto it = find_theme(o.name);
            if (!it) {
                return fail("Theme ", quoted(o.name), " not found");
            }
            auto index = static_cast<std::size_t>(it - m_.themes.data());
            Operation inverse = op::AddTheme { *it, index };
            m_.themes.erase(m_.themes.begin() + static_cast<std::ptrdiff_t>(index));
            return inverse;
        }

        Result<Operation> operator()(const op::UpdateTheme& o)
        {
            ThemeDef* it = find_theme(o.theme.name);
            if (!it) {
                return fail("Theme ", quoted(o.theme.name), " not found");
            }
            if (auto err = check(o.theme)) {
                return *err;
            }
            Operation inverse = op::UpdateTheme { *it };
            *it = o.theme;
            return inverse;
        }

        Result<Operation> operator()(const op::AddScenario& o)
        {
            const Scenario& s = o.scenario;
            if (!is_dotted_name(s.id)) {
                return fail(quoted(s.id), " is not a scenario name");
            }
            if (m_.scenarios.contains(s.id)) {
                return fail("Scenario ", quoted(s.id), " already exists");
            }
            if (m_.elements.contains(s.id)) {
                return fail(quoted(s.id), " is an element");
            }
            if (names_a_message(s.id)) {
                return fail(quoted(s.id), " is a message's name in a scenario");
            }
            if (auto dot = s.id.rfind('.');
                dot != std::string::npos && !m_.elements.contains(s.id.substr(0, dot))) {
                return fail("Parent ", quoted(s.id.substr(0, dot)), " of scenario ", quoted(s.id),
                    " not found");
            }
            if (auto why = steps_problem(s)) {
                return fail(*why);
            }
            m_.scenarios.set(s.id, s);
            return Operation { op::RemoveScenario { s.id } };
        }

        Result<Operation> operator()(const op::RemoveScenario& o)
        {
            const Scenario* existing = m_.scenarios.find(o.id);
            if (!existing) {
                return fail("Scenario ", quoted(o.id), " not found");
            }
            // The views that draw it go first on the way out, and come back after it.
            std::vector<Operation> restore { op::AddScenario { *existing } };
            std::vector<ViewId> drawing;
            for (const auto& v : m_.views) {
                if (v.scenario && *v.scenario == o.id) {
                    restore.emplace_back(op::AddView { v });
                    drawing.push_back(v.id);
                }
            }
            for (const auto& id : drawing) {
                m_.views.erase(id);
            }
            m_.scenarios.erase(o.id);
            return one_or_batch(std::move(restore));
        }

        Result<Operation> operator()(const op::ReplaceScenario& o)
        {
            const Scenario* existing = m_.scenarios.find(o.scenario.id);
            if (!existing) {
                return fail("Scenario ", quoted(o.scenario.id), " not found");
            }
            if (auto why = steps_problem(o.scenario)) {
                return fail(*why);
            }
            Operation inverse = op::ReplaceScenario { *existing };
            m_.scenarios.set(o.scenario.id, o.scenario);
            return inverse;
        }

        Result<Operation> operator()(const op::Batch& o)
        {
            // All or nothing: a failing step restores the snapshot taken before the first one.
            // (Replaying inverses would also work, but re-added items would move to the end of
            // their collections.)
            Model before = m_; // cheap: collections share their values
            std::vector<Operation> inverses;
            inverses.reserve(o.operations.size());
            for (const auto& step : o.operations) {
                auto result = std::visit(*this, static_cast<const Operation::variant&>(step));
                if (!result) {
                    m_ = std::move(before);
                    return result.error();
                }
                inverses.push_back(std::move(*result));
            }
            std::reverse(inverses.begin(), inverses.end());
            return Operation { op::Batch { std::move(inverses) } };
        }

    private:
        ThemeDef* find_theme(std::string_view name)
        {
            auto it = std::find_if(m_.themes.begin(), m_.themes.end(),
                [&](const ThemeDef& t) { return t.name == name; });
            return it == m_.themes.end() ? nullptr : &*it;
        }

        static std::optional<Error> check(const StyleRule& rule) { return rule.problem(); }

        static std::optional<Error> check(const ThemeDef& theme)
        {
            std::string what = "theme " + quoted(theme.name);
            if (!is_name(theme.name)) {
                return Error { "Theme name " + quoted(theme.name) + " is not a name" };
            }
            if (theme.base && !is_qualified_name(*theme.base)) {
                return Error { "Theme " + quoted(*theme.base) + " that " + what
                    + " extends is not a name" };
            }
            if (theme.base && *theme.base == theme.name) {
                return Error { "Theme " + quoted(theme.name) + " extends itself" };
            }
            if (auto err = check_keys(theme.values, what)) {
                return err;
            }
            for (const auto& rule : theme.rules) {
                if (auto err = rule.problem()) {
                    return err;
                }
                // A theme colours what a document draws; the shape is the document's.
                if (rule.style.find("shape")) {
                    return Error { "A rule of " + what + " sets a shape" };
                }
            }
            return std::nullopt;
        }

        /// Points each end that is a line, and each element attached to a line, at the line's id
        /// after `renamed`.
        template <typename Renamed> void follow_line_renames(const Renamed& renamed)
        {
            std::vector<Relationship> lines;
            for (const auto& r : m_.relationships) {
                if (!r.source.relationship && !r.target.relationship) {
                    continue;
                }
                Relationship copy = r;
                for (Endpoint* end : { &copy.source, &copy.target }) {
                    if (end->relationship) {
                        end->relationship = renamed(*end->relationship);
                    }
                }
                if (copy != r) {
                    lines.push_back(std::move(copy));
                }
            }
            for (auto& r : lines) {
                std::string id = r.id; // before the move: argument order is unspecified
                m_.relationships.set(std::move(id), std::move(r));
            }
            std::vector<Element> attached;
            for (const auto& e : m_.elements) {
                if (e.on_relationship) {
                    RelationshipId now = renamed(*e.on_relationship);
                    if (now == *e.on_relationship) {
                        continue;
                    }
                    attached.push_back(e);
                    attached.back().on_relationship = std::move(now);
                }
            }
            for (auto& e : attached) {
                std::string id = e.id;
                m_.elements.set(std::move(id), std::move(e));
            }
        }

        /// An error when an element would take a line's name: the text names one thing by a name,
        /// and an element's name wins over a line's, in the blocks it is declared in too. (A
        /// derived id, `a->b`, is never an element's.)
        std::optional<Error> takes_a_lines_name(std::string_view id) const
        {
            auto clash = [&](std::string_view line) {
                return fail(quoted(line),
                    " is a line's name, so it cannot name an element: give the element another "
                    "name");
            };
            if (m_.relationships.contains(id)) {
                return clash(id);
            }
            // `s.enrol` beside an element of `s` that is on the line `enrol`: there `on enrol`
            // would name it.
            if (auto dot = id.rfind('.'); dot != std::string_view::npos) {
                std::string_view line = id.substr(dot + 1);
                if (!m_.relationships.contains(line)) {
                    return std::nullopt;
                }
                const std::string_view block = id.substr(0, dot + 1);
                for (const auto& e : m_.elements) {
                    if (e.on_relationship && *e.on_relationship == line
                        && e.id.starts_with(block)) {
                        return fail(quoted(id), " cannot name an element: ", quoted(e.id),
                            " is on the line ", quoted(line), ", which `on ", line,
                            "` would no longer name in their block");
                    }
                }
            }
            return std::nullopt;
        }

        /// `ids` in the model's order, each after the relationships it ends on.
        std::vector<const Relationship*> ends_first(const IdSet& ids) const
        {
            return m_.ends_first([&](std::string_view id) { return has(ids, id); });
        }

        /// The elements attached to one of the relationships `ids`, other than those in `removed`.
        std::vector<const Element*> attached_to(const IdSet& ids, const IdSet& removed) const
        {
            std::vector<const Element*> out;
            for (const auto& e : m_.elements) {
                if (e.on_relationship && has(ids, *e.on_relationship) && !has(removed, e.id)) {
                    out.push_back(&e);
                }
            }
            return out;
        }

        /// Takes each of `elements` off the relationship it is attached to.
        void detach(const std::vector<const Element*>& elements)
        {
            std::vector<Element> bare;
            bare.reserve(elements.size());
            for (const Element* e : elements) {
                bare.push_back(*e);
                bare.back().on_relationship.reset();
            }
            for (auto& e : bare) {
                std::string id = e.id; // before the move: argument order is unspecified
                m_.elements.set(std::move(id), std::move(e));
            }
        }

        /// An error when an end names a missing element, or a relationship that is missing, is this
        /// one, or ends on this one.
        /// `existing`: the line is in the model already, so an end can lead back to it. A new one's
        /// cannot: every end names a line there, and none names the new id.
        std::optional<Error> check_endpoints(
            const RelationshipId& id, const Endpoint& source, const Endpoint& target, bool existing)
        {
            for (const Endpoint* end : { &source, &target }) {
                if (end->relationship) {
                    if (!end->element.empty()) {
                        return fail(
                            "An end of ", quoted(id), " names a relationship and an element");
                    }
                    if (!m_.relationships.contains(*end->relationship)) {
                        return fail("Relationship ", quoted(*end->relationship), " at an end of ",
                            quoted(id), " not found");
                    }
                    if (!is_line_name(*end->relationship)) {
                        return fail("Relationship ", quoted(*end->relationship), " at an end of ",
                            quoted(id),
                            " has no name; only a named line (name = a -> b) can be an end");
                    }
                    if (m_.elements.contains(*end->relationship)) {
                        return fail(quoted(*end->relationship),
                            " is an element's id, so it cannot name a line at an end of ",
                            quoted(id));
                    }
                    if (existing && m_.ends_on(*end->relationship, id)) {
                        return fail("Relationship ", quoted(id),
                            " cannot end on itself or on a line that ends on it");
                    }
                    continue;
                }
                if (!m_.elements.contains(end->element)) {
                    return fail(
                        "Endpoint ", quoted(end->element), " of ", quoted(id), " not found");
                }
            }
            return std::nullopt;
        }

        /// The style blocks, in order, that name one of these elements or relationships by id (and
        /// not a kind in use, which the block styles instead).
        std::vector<std::size_t> rules_naming(
            const IdSet& elements, const IdSet& relationships) const
        {
            std::vector<std::size_t> out;
            for (std::size_t i = 0; i < m_.styles.size(); ++i) {
                const auto& kind = m_.styles[i].kind;
                if (m_.styles[i].imported_from) {
                    continue; // another file's block: that file keeps it
                }
                // A line's name that an element has too names the element: the block stays with it.
                if (m_.styles[i].names_by_id()
                    && (has(elements, *kind)
                        || (has(relationships, *kind) && !m_.elements.contains(*kind)))
                    && !m_.kind_in_use(*kind)) {
                    out.push_back(i);
                }
            }
            return out;
        }
        /// rules_naming for one element or line (`line`), comparing names directly: no sets to
        /// build.
        std::vector<std::size_t> rules_naming_one(const std::string& id, bool line) const
        {
            std::vector<std::size_t> out;
            if (line && m_.elements.contains(id)) {
                return out;
            }
            for (std::size_t i = 0; i < m_.styles.size(); ++i) {
                if (m_.styles[i].names_by_id() && !m_.styles[i].imported_from
                    && m_.styles[i].kind == id) {
                    out.push_back(i);
                }
            }
            if (!out.empty() && m_.kind_in_use(id)) {
                out.clear();
            }
            return out;
        }
        /// The operations that put these blocks back where they are, in order.
        std::vector<Operation> restoring(const std::vector<std::size_t>& indices) const
        {
            std::vector<Operation> out;
            out.reserve(indices.size());
            for (std::size_t i : indices) {
                out.emplace_back(op::AddStyleRule { m_.styles[i], i });
            }
            return out;
        }
        /// `remove`, then the blocks it takes that were there before: the exact inverse of an add.
        static Operation with_rules(Operation remove, std::vector<Operation> restore)
        {
            if (restore.empty()) {
                return remove;
            }
            restore.insert(restore.begin(), std::move(remove));
            return op::Batch { std::move(restore) };
        }
        /// Erases the rules at `indices` (ascending) in one pass.
        void erase_rules(const std::vector<std::size_t>& indices)
        {
            if (indices.empty()) {
                return;
            }
            std::size_t out = indices.front(), next = 0;
            for (std::size_t i = indices.front(); i < m_.styles.size(); ++i) {
                if (next < indices.size() && indices[next] == i) {
                    ++next;
                    continue;
                }
                if (out != i) {
                    m_.styles[out] = std::move(m_.styles[i]);
                }
                ++out;
            }
            m_.styles.erase(m_.styles.begin() + static_cast<std::ptrdiff_t>(out), m_.styles.end());
        }

        Model& m_;
        Inverse inverse_;
    };

} // namespace

Result<Operation> apply_in_place(Model& model, const Operation& operation, Inverse inverse)
{
    Applier applier(model, inverse);
    return std::visit(applier, static_cast<const Operation::variant&>(operation));
}

bool is_line_name(std::string_view s) { return is_name(s); }

bool is_qualified_name(std::string_view s)
{
    auto colon = s.find(':');
    if (colon == std::string_view::npos) {
        return is_name(s);
    }
    return is_name(s.substr(0, colon)) && is_name(s.substr(colon + 1));
}

bool is_library_ref(std::string_view s)
{
    return s.find(':') != std::string_view::npos && is_qualified_name(s);
}

bool is_word_name(std::string_view s) { return is_dotted_name(s) || is_library_ref(s); }

std::optional<std::string> inline_style_problem(const Style& style)
{
    for (const auto& [k, v] : style) {
        if (k.empty()) {
            return std::string("A style key is empty");
        }
        if (k.find_first_of(";=") != std::string::npos) {
            return "Style key " + quoted(k) + " cannot hold \"=\" or \";\"";
        }
        if (v.find(';') != std::string::npos) {
            return "The value of style key " + quoted(k) + " cannot hold \";\"";
        }
    }
    return std::nullopt;
}

std::optional<Error> StyleRule::problem() const
{
    if (kind && (!is_word_name(*kind) || *kind == kRelationshipBase || *kind == kTagKeyword)) {
        return Error { "Kind " + quoted(*kind) + " of a style block is not a name" };
    }
    if (const std::string* shape = style.find("shape"); shape && !is_qualified_name(*shape)) {
        return Error { "Shape " + quoted(*shape) + " of a style block is not a name" };
    }
    if (tag && tag->empty()) {
        return Error { "A style block has an empty tag" };
    }
    return check_keys(style, "a style block");
}

std::string cannot_contain(const Element& owner, std::string_view inside)
{
    return quoted(owner.id) + " (" + owner.kind + ") can't contain other elements, so "
        + quoted(inside) + " can't be in it";
}

const Element* contained_in(
    const Model& model, std::string_view id, const KindBaseResolver& library)
{
    const auto it = std::ranges::find_if(model.elements, [&](const Element& e) {
        return std::ranges::find(e.member_of, id) != e.member_of.end()
            || (e.parent == id
                && !(library ? is_port_kind(model.kinds, e.kind, library)
                             : maybe_port(model, e.kind)));
    });
    return it == model.elements.end() ? nullptr : &*it;
}

std::optional<std::string> group_problem(
    const Model& model, const Element& edited, const KindBaseResolver& library)
{
    const Element* was = model.elements.find(edited.id);
    for (const ElementId& group : edited.member_of) {
        const Element* owner = model.elements.find(group);
        const bool added = !was || std::ranges::find(was->member_of, group) == was->member_of.end();
        if (owner && added && !can_contain(model.kinds, owner->kind, library)) {
            return cannot_contain(*owner, edited.id);
        }
    }
    return std::nullopt;
}

std::optional<std::string> membership_problem(
    const Model& model, std::string_view id, const std::vector<ElementId>& member_of, Member member)
{
    const bool element = member == Member::Element;
    for (auto it = member_of.begin(); it != member_of.end(); ++it) {
        const ElementId& group = *it;
        if (element && is_within(id, group)) {
            return "Element " + quoted(id) + " cannot be in itself or in what contains it";
        }
        if (element && is_within(group, id)) {
            return "Element " + quoted(id) + " cannot be in what it contains";
        }
        const Element* g = model.elements.find(group);
        if (!g) {
            return "Element " + quoted(group) + " that " + quoted(id) + " is in not found";
        }
        if (is_port_kind(model.kinds, g->kind)) {
            return "Port " + quoted(group) + " holds nothing, so " + quoted(id)
                + " cannot be in it";
        }
        if (element && !can_contain(model.kinds, g->kind)) {
            return cannot_contain(*g, id);
        }
        if (std::find(member_of.begin(), it, group) != it) {
            return quoted(id) + " is in " + quoted(group) + " twice";
        }
    }
    return std::nullopt;
}

std::optional<std::string> Element::compartments_problem() const
{
    for (std::size_t i = 0; i < compartments.size(); ++i) {
        const Compartment& c = compartments[i];
        if (!is_compartment_name(c.name)) {
            return "Element " + quoted(id) + " has a compartment named " + quoted(c.name)
                + ", which is not a compartment's name";
        }
        if (c.lines.empty()) {
            return "Element " + quoted(id) + " has an empty compartment " + quoted(c.name);
        }
        for (std::size_t j = 0; j < i; ++j) {
            if (compartments[j].name == c.name) {
                return "Element " + quoted(id) + " has the compartment " + quoted(c.name)
                    + " twice";
            }
        }
    }
    return std::nullopt;
}

std::optional<std::string> attachment_problem(const Model& model, const Element& e)
{
    if (e.on_relationship) {
        if (e.on) {
            return "Element " + quoted(e.id) + " is attached to an element and a relationship";
        }
        if (!model.relationships.contains(*e.on_relationship)) {
            return "Relationship " + quoted(*e.on_relationship) + " that " + quoted(e.id)
                + " is attached to not found";
        }
        if (!is_line_name(*e.on_relationship)) {
            return "Relationship " + quoted(*e.on_relationship) + " that " + quoted(e.id)
                + " is attached to has no name; only a named line (name = a -> b) can be named";
        }
        if (model.elements.contains(*e.on_relationship)) {
            return quoted(*e.on_relationship) + " is an element's id, so it cannot name the line "
                + quoted(e.id) + " is on";
        }
        if (auto other = model.element_named_instead(e.id, *e.on_relationship)) {
            return "Element " + quoted(e.id) + " cannot be on the line "
                + quoted(*e.on_relationship) + ": " + quoted(*other)
                + " takes that name where it is declared";
        }
        return std::nullopt;
    }
    if (!e.on) {
        return std::nullopt;
    }
    if (is_within(*e.on, e.id)) {
        return "Element " + quoted(e.id) + " cannot be attached to itself or to what it contains";
    }
    if (!model.elements.contains(*e.on)) {
        return "Element " + quoted(*e.on) + " that " + quoted(e.id) + " is attached to not found";
    }
    // At most one step per element, so a model read from JSON with a loop of its own still ends.
    std::size_t steps = model.elements.size();
    for (const Element* at = model.elements.find(*e.on); at && at->on && steps;
        at = model.elements.find(*at->on), --steps) {
        if (*at->on == e.id) {
            return "Element " + quoted(*e.on) + " is attached to " + quoted(e.id) + " already";
        }
    }
    return std::nullopt;
}

Result<ApplyResult> apply_operation(const Model& model, const Operation& operation)
{
    Model copy = model; // cheap: collections share their values
    auto inverse = apply_in_place(copy, operation);
    if (!inverse) {
        return inverse.error();
    }
    return ApplyResult { std::move(copy), std::move(*inverse) };
}

} // namespace dd

#include "diadraw/model/operations.hpp"

#include "diadraw/model/views.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "diadraw/base/overloaded.hpp"

namespace dd {

namespace {

    using IdSet = std::unordered_set<std::string, StringHash, std::equal_to<>>;

    /// `s` in quotes, for messages.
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

    /// Whether `set` has `id`.
    bool has(const IdSet& set, std::string_view id) { return set.find(id) != set.end(); }

    /// Whether any of `ids` is in `set`.
    bool any_in(const std::vector<ElementId>& ids, const IdSet& set)
    {
        return std::any_of(ids.begin(), ids.end(), [&](const auto& id) { return has(set, id); });
    }

    /// Whether the hint says something about one of these elements or lines.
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
                [&](const PinEndHint& h) { return any_in(h.elements, ids); },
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
            || (replacing && replacing->name && replacing->kind != DecorationKind::Arrow)) {
            return std::nullopt;
        }
        const DecorationEnd end { *d.name, true };
        if (std::any_of(view.decorations.begin(), view.decorations.end(), [&](const auto& other) {
                return other.kind == DecorationKind::Arrow
                    && (other.from == end || other.to == end);
            })) {
            return "An arrow ends at " + quoted(*d.name)
                + (replacing ? ", so it keeps a name" : ": remove the arrow first");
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
        if (d.width.has_value() != d.height.has_value()) {
            return "A " + word + "'s size needs both a width and a height: size W, H";
        }
        if (d.width && (*d.width <= 0 || *d.height <= 0)) {
            return "A " + word + "'s size must be wider and taller than 0";
        }
        if (d.width && !d.around.empty()) {
            return "A box around elements is as large as they need: it takes no size";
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
            if (!is_name(*d.name)) {
                return quoted(*d.name) + " is not a name for a " + word;
            }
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

    /// The view `id`, or nullptr.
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
        /// Changes `m` in place.
        explicit Applier(Model& m)
            : m_(m)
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

        /// Adds an element at the end of the model, after checking everything it says: its id is
        /// free, and what it refers to exists.
        Result<void> operator()(const op::AddElement& o)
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
            m_.elements.set(e.id, e);
            return { };
        }

        /// Removes an element with everything in it and on it, the lines that touch any of that,
        /// and what hints, views and `style` blocks say about them.
        Result<void> operator()(const op::RemoveElement& o)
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
            // What is attached to one of those relationships and stays is no longer attached.
            std::vector<const Element*> detached = attached_to(rel_ids, id_set);

            auto outside = [&](std::vector<ElementId> groups) {
                std::erase_if(groups, [&](const ElementId& g) { return has(id_set, g); });
                return groups;
            };
            // An element or a line that stays leaves the removed groups, and drops a fact's values
            // that name a removed element (the fact when none is left).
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
                left_lines.push_back(
                    { r.id, leaves ? std::optional(outside(r.member_of)) : std::nullopt,
                        std::move(facts) });
            }

            // A scenario declared in a removed element goes with it, and the others drop the steps
            // that involve the removed elements.
            std::vector<Scenario> stripped_scenarios;
            IdSet gone_scenarios;
            for (const auto& s : m_.scenarios) {
                if (auto dot = s.id.rfind('.'); dot != std::string::npos
                    && has(id_set, std::string_view(s.id).substr(0, dot))) {
                    gone_scenarios.insert(s.id);
                } else if (auto steps = strip_sequence(s.steps, id_set)) {
                    stripped_scenarios.push_back({ s.id, s.name, std::move(*steps) });
                }
            }

            // Views drop every reference to the removed elements; a view scoped to one goes away.
            std::vector<std::pair<std::string, std::optional<View>>> view_changes;
            for (const auto& view : m_.views) {
                if ((view.scope && has(id_set, *view.scope))
                    || (view.scenario && has(gone_scenarios, *view.scenario))) {
                    view_changes.emplace_back(view.id, std::nullopt);
                    continue;
                }
                if (auto stripped = strip_references(view, id_set, rel_ids)) {
                    view_changes.emplace_back(view.id, std::move(stripped));
                }
            }

            // A style block that names a removed element or line goes with it (a name that is a
            // kind in use stays: the block styles the kind).
            std::vector<std::size_t> gone_rules = rules_naming(id_set, rel_ids);

            detach(detached);
            m_.elements.erase_if(
                [&](const std::string& id, const Element&) { return has(id_set, id); });
            m_.relationships.erase_if(
                [&](const std::string& id, const Relationship&) { return has(rel_ids, id); });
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
            return { };
        }

        /// Changes the name shown, not the id.
        Result<void> operator()(const op::RenameElement& o)
        {
            const Element* existing = m_.elements.find(o.id);
            if (!existing) {
                return fail("Element ", quoted(o.id), " not found");
            }
            Element updated = *existing;
            updated.name = o.name;
            m_.elements.set(o.id, std::move(updated));
            return { };
        }

        /// Checks the new id, then changes it wherever it is used (change_id).
        Result<void> operator()(const op::ChangeElementId& o)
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

        /// Moves an element with all it holds into another parent, group or place in the order. Ids
        /// say where an element is, so they change, and so does everything that refers to them.
        Result<void> operator()(const op::MoveElement& o)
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
            ElementId to = moved_id(o.id, o.parent);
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
            for (const auto& beside : { o.before, o.after }) {
                if (beside && (!m_.elements.contains(*beside) || is_within(*beside, o.id))) {
                    return fail("Element ", quoted(*beside), " is not one to move ", quoted(o.id),
                        " beside");
                }
            }
            if (o.after_group && !m_.groups.contains(*o.after_group)) {
                return fail("Group ", quoted(*o.after_group), " not found");
            }
            auto moved = m_.renamed_ids(o.id, to);
            // The renames first (they check every new id), then the parent, group and place change.
            std::optional<ElementId> before = o.before, after = o.after;
            if (to != o.id || !o.relationships.empty() || !o.groups.empty()) {
                auto changed = change_id(
                    op::ChangeElementId { o.id, to, o.relationships, o.groups, std::nullopt });
                if (!changed) {
                    return changed.error();
                }
                for (auto* beside : { &before, &after }) {
                    if (auto it = *beside ? moved.find(**beside) : moved.end(); it != moved.end()) {
                        *beside = it->second;
                    }
                }
            }
            Element now = *m_.elements.find(to);
            now.parent = o.parent;
            now.group = o.group;
            m_.elements.set(to, std::move(now));
            // The subtree goes in front of `before`, else after `after` or the new parent's last
            // descendant.
            std::vector<ElementId> subtree;
            std::vector<ElementId> rest;
            std::size_t was_at = 0; // how many of the rest it came after
            for (const auto& e : m_.elements) {
                if (e.id == to || is_within(e.id, to) || m_.is_inside(e.id, to)) {
                    was_at = subtree.empty() ? rest.size() : was_at;
                    subtree.push_back(e.id);
                } else {
                    rest.push_back(e.id);
                }
            }
            std::size_t at = rest.size();
            // The last element in the block of the group it goes into or after, in a group inside
            // that too, and what that element holds: it goes after them, as the text writes it.
            std::optional<std::size_t> group_end;
            if (!before && !after && (o.group || o.after_group)) {
                const IdSet block
                    = with_inner(o.after_group ? renamed(o.groups, *o.after_group) : *o.group);
                const ElementId* last = nullptr;
                for (std::size_t i = 0; i < rest.size(); ++i) {
                    const Element* e = m_.elements.find(rest[i]);
                    if (e->group && has(block, *e->group)) {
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
            } else if (o.after_group && !after) {
                at = was_at; // it was alone in that group
            } else if (const auto& last_of = after ? after : o.parent) {
                for (std::size_t i = 0; i < rest.size(); ++i) {
                    if (rest[i] == *last_of || is_within(rest[i], *last_of)
                        || m_.is_inside(rest[i], *last_of)) {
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
                std::vector<RelationshipId> lines;
                for (const auto& line : o.lines) {
                    lines.push_back(renamed(o.relationships, line));
                }
                std::optional<RelationshipId> behind;
                if (o.after_line) {
                    behind = renamed(o.relationships, *o.after_line);
                }
                // Defensive: change_id renamed every line it was given to one that exists.
                for (const auto& line : lines) {
                    if (!m_.relationships.contains(line)) {
                        return fail("Relationship ", quoted(line), " not found");
                    }
                }
                if (behind && !m_.relationships.contains(*behind)) {
                    return fail("Relationship ", quoted(*behind), " not found");
                }
                const std::set<std::string_view> moving(lines.begin(), lines.end());
                OrderedMap<Relationship> reordered;
                auto put_lines = [&] {
                    for (const auto& line : lines) {
                        reordered.set(line, m_.relationships.get(line));
                    }
                };
                if (!behind) {
                    put_lines();
                }
                for (const auto& r : m_.relationships) {
                    if (moving.contains(r.id)) {
                        continue;
                    }
                    reordered.set(r.id, m_.relationships.get(r.id));
                    if (behind && r.id == *behind) {
                        put_lines();
                    }
                }
                m_.relationships = std::move(reordered);
            }
            return { };
        }

        /// ChangeElementId once `o.to` is checked as a place for the element: the ids, references
        /// and derived ids change.
        Result<void> change_id(const op::ChangeElementId& o)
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
            auto groups = renamed_groups(m_.groups, o.groups);
            if (!groups) {
                return groups.error();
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
            // Everything is rebuilt in the same order: derived ids count on the declaration order.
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
                if (copy.on) {
                    copy.on = element(*copy.on);
                }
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
                                   [&](PinEndHint& h) { elements(h.elements); },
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
            for (std::size_t i = 0; i < m_.styles.size(); ++i) {
                const StyleRule& rule = m_.styles[i];
                if (rule.names_by_id() && !rule.imported_from && moved.count(*rule.kind)
                    && !m_.kind_in_use(*rule.kind)) {
                    ElementId now = element(*rule.kind);
                    m_.styles.edit()[i].kind = std::move(now);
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

            m_.elements = std::move(elements_after);
            m_.relationships = std::move(relationships);
            m_.groups = std::move(*groups);
            m_.views = std::move(views);
            m_.scenarios = std::move(scenarios);
            return { };
        }

        /// The id that `renames`, old → new, gives `id`: another, or its own.
        static const std::string& renamed(
            const std::map<std::string, std::string>& renames, const std::string& id)
        {
            auto it = renames.find(id);
            return it == renames.end() ? id : it->second;
        }

        /// `were`, in their order, under the ids `renames` gives them (old → new, all at once),
        /// their parents too, or why they cannot have those.
        [[nodiscard]] static Result<OrderedMap<Group>> renamed_groups(
            const OrderedMap<Group>& were, const std::map<GroupId, GroupId>& renames)
        {
            for (const auto& [from, now] : renames) {
                if (!were.contains(from)) {
                    return fail("Group ", quoted(from), " not found");
                }
                if (now.empty()) {
                    return fail("Group ", quoted(from), " cannot get an empty id");
                }
            }
            if (renames.empty()) {
                return were;
            }
            OrderedMap<Group> groups;
            for (const auto& g : were) {
                const GroupId& id = renamed(renames, g.id);
                if (groups.contains(id)) {
                    return fail("Group ", quoted(id), " already exists");
                }
                if (id == g.id && !(g.parent && renames.count(*g.parent))) {
                    groups.set(id, were.get(g.id));
                    continue;
                }
                Group copy = g;
                copy.id = id;
                if (copy.parent) {
                    copy.parent = renamed(renames, *copy.parent);
                }
                groups.set(id, std::move(copy));
            }
            return groups;
        }

        /// Puts `items` in the order of `ids`, which names each of them once; an empty list leaves
        /// them as they are. Says why it cannot, with `what` for one of them.
        template <class V>
        static std::optional<Error> reorder(
            OrderedMap<V>& items, const std::vector<std::string>& ids, std::string_view what)
        {
            if (ids.empty()) {
                return std::nullopt;
            }
            OrderedMap<V> ordered;
            for (const std::string& id : ids) {
                auto item = items.get(id);
                if (!item) {
                    return fail(what, " ", quoted(id), " not found");
                }
                if (ordered.contains(id)) {
                    return fail(what, " ", quoted(id), " is in the order twice");
                }
                ordered.set(id, std::move(item));
            }
            if (ordered.size() != items.size()) {
                return fail("The order leaves out ", quoted(first_missing(items, ordered)));
            }
            items = std::move(ordered);
            return std::nullopt;
        }

        /// The key of the first of `items` that `others` lacks.
        template <class V>
        static std::string first_missing(const OrderedMap<V>& items, const OrderedMap<V>& others)
        {
            for (std::string& id : items.keys()) {
                if (!others.contains(id)) {
                    return std::move(id);
                }
            }
            return { };
        }

        /// Puts the elements, lines and groups in the order `order` gives, or says why it cannot.
        std::optional<Error> reorder(const op::ModelOrder& order)
        {
            if (auto why = reorder(m_.elements, order.elements, "Element")) {
                return why;
            }
            if (auto why = reorder(m_.relationships, order.lines, "Relationship")) {
                return why;
            }
            return reorder(m_.groups, order.groups, "Group");
        }

        /// Gives each element the group that `group_of` points at for it, or none for a null
        /// pointer.
        template <class GroupOf> void regroup(const GroupOf& group_of)
        {
            std::vector<Element> changed;
            for (const Element& e : m_.elements) {
                const GroupId* now = group_of(e);
                if (now ? e.group != *now : e.group.has_value()) {
                    changed.push_back(e);
                    changed.back().group = now ? std::optional(*now) : std::nullopt;
                }
            }
            for (Element& e : changed) {
                std::string id = e.id; // before the move: argument order is unspecified
                m_.elements.set(std::move(id), std::move(e));
            }
        }

        /// Gives lines the ids of `renames` (old → new), or says why they cannot have them.
        std::optional<Error> rename_lines(const std::map<RelationshipId, RelationshipId>& renames)
        {
            if (renames.empty()) {
                return std::nullopt;
            }
            op::RenameRelationships lines;
            for (const auto& [from, to] : renames) {
                lines.renames.push_back({ from, to });
            }
            auto done = (*this)(lines);
            return done ? std::nullopt : std::optional(done.error());
        }

        /// `group` and the groups inside it.
        [[nodiscard]] IdSet with_inner(const GroupId& group) const
        {
            std::unordered_map<std::string_view, std::vector<const GroupId*>> inside;
            for (const Group& g : m_.groups) {
                if (g.parent) {
                    inside[*g.parent].push_back(&g.id);
                }
            }
            IdSet out { group };
            std::vector<const GroupId*> open { &group };
            while (!open.empty()) {
                const auto in = inside.find(*open.back());
                open.pop_back();
                if (in == inside.end()) {
                    continue;
                }
                for (const GroupId* id : in->second) {
                    if (out.insert(*id).second) { // read from JSON, they may be in a ring
                        open.push_back(id);
                    }
                }
            }
            return out;
        }

        /// The first of `groups` that `in` is or is in, or none.
        [[nodiscard]] const GroupId* outer_group(const GroupId* in, const IdSet& groups) const
        {
            std::size_t steps = 0; // groups read from JSON may be parents in a cycle
            while (in && !has(groups, *in) && steps++ <= m_.groups.size()) {
                const Group* group = m_.groups.find(*in);
                in = group && group->parent ? &*group->parent : nullptr;
            }
            return in && has(groups, *in) ? in : nullptr;
        }

        /// The first of `ids` that comes again in them.
        static std::optional<std::string> repeated(const std::vector<std::string>& ids)
        {
            IdSet seen;
            for (const std::string& id : ids) {
                if (!seen.insert(id).second) {
                    return id;
                }
            }
            return std::nullopt;
        }

        /// Why the elements in the groups `nested` and `elements` are not all in one element's
        /// body, or all in none: a `group` block stands in one.
        std::optional<Error> in_two_bodies(
            const std::vector<ElementId>& elements, const std::vector<GroupId>& nested) const
        {
            const IdSet members(elements.begin(), elements.end());
            const IdSet groups(nested.begin(), nested.end());
            const Element* first = nullptr;
            for (const Element& e : m_.elements) {
                const bool goes = has(members, e.id)
                    || (!groups.empty() && e.group && outer_group(&*e.group, groups));
                if (!goes) {
                    continue;
                }
                first = first ? first : &e;
                if (e.parent != first->parent) {
                    return fail("Element ", quoted(e.id), " is not in the element that ",
                        quoted(first->id), " is in");
                }
            }
            return std::nullopt;
        }

        /// GroupElements, which may leave the model half changed when it fails.
        Result<void> group_elements(const op::GroupElements& o)
        {
            if (const auto id = repeated(o.elements)) {
                return fail("Element ", quoted(*id), " is put in the group twice");
            }
            if (const auto id = repeated(o.nested)) {
                return fail("Group ", quoted(*id), " is put in the group twice");
            }
            // The group they are all in, or none: known from the first of them.
            std::optional<std::optional<GroupId>> place;
            auto in_place = [&](const std::optional<GroupId>& group) {
                if (!place) {
                    place = group;
                }
                return *place == group;
            };
            for (const ElementId& id : o.elements) {
                const Element* e = m_.elements.find(id);
                if (!e) {
                    return fail("Element ", quoted(id), " not found");
                }
                if (!in_place(e->group)) {
                    return fail("Element ", quoted(id), " is not in the group the others are in");
                }
            }
            for (const GroupId& id : o.nested) {
                const Group* g = m_.groups.find(id);
                if (!g) {
                    return fail("Group ", quoted(id), " not found");
                }
                if (!in_place(g->parent)) {
                    return fail("Group ", quoted(id), " is not in the group the others are in");
                }
            }
            if (auto why = in_two_bodies(o.elements, o.nested)) {
                return *why;
            }
            if (auto why = rename_lines(o.relationships)) {
                return *why;
            }
            auto groups = renamed_groups(m_.groups, o.groups);
            if (!groups) {
                return groups.error();
            }
            if (o.group.id.empty()) {
                return fail("A group needs an id");
            }
            if (groups->contains(o.group.id)) {
                return fail("Group ", quoted(o.group.id), " already exists");
            }
            if (o.group.parent && !groups->contains(*o.group.parent)) {
                return fail("Parent group ", quoted(*o.group.parent), " not found");
            }
            if (place
                && (*place ? std::optional(renamed(o.groups, **place)) : std::nullopt)
                    != o.group.parent) {
                return fail("Group ", quoted(o.group.id),
                    " does not go where the elements and groups put in it are");
            }
            for (const GroupId& id : o.nested) {
                const GroupId& now = renamed(o.groups, id);
                Group inner = *groups->find(now);
                inner.parent = o.group.id;
                groups->set(now, std::move(inner));
            }
            groups->set(o.group.id, o.group);
            m_.groups = std::move(*groups);
            const IdSet members(o.elements.begin(), o.elements.end());
            regroup([&](const Element& e) {
                return has(members, e.id) ? &o.group.id
                    : e.group             ? &renamed(o.groups, *e.group)
                                          : nullptr;
            });
            if (auto why = reorder(o.order)) {
                return *why;
            }
            return { };
        }

        /// `done`, with the model put back to `before` when that is an error.
        Result<void> or_back(Model before, Result<void> done)
        {
            if (!done) {
                m_ = std::move(before);
            }
            return done;
        }

        /// Replaces what an element says about itself. Where it is stays: moving is MoveElement's
        /// job.
        Result<void> operator()(const op::UpdateElement& o)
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
            m_.elements.set(e.id, e);
            return { };
        }

        /// Adds a line at the end of the model. Its ends must exist, and its id be free among lines
        /// and elements.
        Result<void> operator()(const op::AddRelationship& o)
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
            return { };
        }

        /// Gives a line new ends, and lines new ids where they are derived from the ends. The
        /// renamed map is built aside, so ids can change all at once, even swap, and a clash leaves
        /// the model as it was.
        Result<void> operator()(const op::ReconnectRelationship& o)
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
            return { };
        }

        /// Removes a line, the lines that end on it, and what hints and `style` blocks say about
        /// them. An element attached to one of them stays, and is attached to nothing.
        Result<void> operator()(const op::RemoveRelationship& o)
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
            std::vector<const Element*> detached = attached_to(rel, none);
            // Routes and connectors for the relationships go with them.
            std::vector<View> stripped_views;
            for (const auto& view : m_.views) {
                if (auto stripped = strip_references(view, none, rel)) {
                    stripped_views.push_back(std::move(*stripped));
                }
            }
            std::vector<std::size_t> gone_rules = rules_naming(none, rel);
            detach(detached);
            m_.relationships.erase_if(
                [&](const std::string& id, const Relationship&) { return has(rel, id); });
            erase_rules(gone_rules);
            for (auto& v : stripped_views) {
                std::string id = v.id; // before the move: argument order is unspecified
                m_.views.set(std::move(id), std::move(v));
            }
            return { };
        }

        /// Changes the text on a line.
        Result<void> operator()(const op::SetRelationshipLabel& o)
        {
            const Relationship* existing = m_.relationships.find(o.id);
            if (!existing) {
                return fail("Relationship ", quoted(o.id), " not found");
            }
            Relationship updated = *existing;
            updated.label = o.label;
            m_.relationships.set(o.id, std::move(updated));
            return { };
        }

        /// Replaces what a line says about itself. Its ends stay: moving them is
        /// ReconnectRelationship's job.
        Result<void> operator()(const op::UpdateRelationship& o)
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
            m_.relationships.set(r.id, r);
            return { };
        }

        /// Gives lines new ids, all at once, so that two can swap theirs. What refers to them
        /// follows.
        Result<void> operator()(const op::RenameRelationships& o)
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
            for (std::size_t i = 0; i < m_.styles.size(); ++i) {
                const StyleRule& rule = m_.styles[i];
                if (rule.names_by_id() && !rule.imported_from) {
                    if (auto it = renamed.find(*rule.kind); it != renamed.end()
                        && !m_.elements.contains(*rule.kind) && !m_.kind_in_use(*rule.kind)) {
                        m_.styles.edit()[i].kind = it->second;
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
            const OrderedMap<View> views = m_.views; // set() ends the iterators of its own map
            for (const auto& view : views) {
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
            return { };
        }

        /// Adds a group. Its parent, if it names one, must exist.
        Result<void> operator()(const op::AddGroup& o)
        {
            const auto& g = o.group;
            if (m_.groups.contains(g.id)) {
                return fail("Group ", quoted(g.id), " already exists");
            }
            if (g.parent && !m_.groups.contains(*g.parent)) {
                return fail("Parent group ", quoted(*g.parent), " not found");
            }
            m_.groups.set(g.id, g);
            return { };
        }

        /// Removes a group, which must be empty.
        Result<void> operator()(const op::RemoveGroup& o)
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
            m_.groups.erase(o.id);
            return { };
        }

        /// Puts elements and groups that are in one group, or in none, in a new group there.
        Result<void> operator()(const op::GroupElements& o)
        {
            Model before = m_; // cheap: collections share their values
            return or_back(std::move(before), group_elements(o));
        }

        /// Dissolves groups: every element and group in one goes to the group round it that stays.
        Result<void> operator()(const op::Ungroup& o)
        {
            if (o.ids.empty()) {
                return fail("There is no group to dissolve");
            }
            if (const auto id = repeated(o.ids)) {
                return fail("Group ", quoted(*id), " is dissolved twice");
            }
            for (const GroupId& id : o.ids) {
                if (!m_.groups.contains(id)) {
                    return fail("Group ", quoted(id), " not found");
                }
            }
            const IdSet gone(o.ids.begin(), o.ids.end());
            // The group that stays round what is in `in`, which may stay itself.
            auto stays = [&](const std::optional<GroupId>& in) {
                const GroupId* id = in ? &*in : nullptr;
                std::size_t steps = 0; // groups read from JSON may be parents in a cycle
                while (id && has(gone, *id) && steps++ <= m_.groups.size()) {
                    const std::optional<GroupId>& round = m_.groups.find(*id)->parent;
                    id = round ? &*round : nullptr;
                }
                return id && !has(gone, *id) ? id : nullptr;
            };
            OrderedMap<Group> left;
            for (const Group& g : m_.groups) {
                if (has(gone, g.id)) {
                    continue;
                }
                const GroupId* round = stays(g.parent);
                if (!g.parent || (round && *round == *g.parent)) {
                    left.set(g.id, m_.groups.get(g.id));
                    continue;
                }
                Group inner = g;
                inner.parent = round ? std::optional(*round) : std::nullopt;
                left.set(g.id, std::move(inner));
            }
            auto groups = renamed_groups(left, o.groups);
            if (!groups) {
                return groups.error();
            }
            if (auto why = rename_lines(o.relationships)) {
                return *why;
            }
            regroup([&](const Element& e) {
                const GroupId* round = stays(e.group);
                return round ? &renamed(o.groups, *round) : nullptr;
            });
            m_.groups = std::move(*groups);
            return { };
        }

        /// Changes a group's name, and the ids that say it.
        Result<void> operator()(const op::RenameGroup& o)
        {
            if (!m_.groups.contains(o.id)) {
                return fail("Group ", quoted(o.id), " not found");
            }
            const GroupId& id = renamed(o.groups, o.id);
            auto groups = renamed_groups(m_.groups, o.groups);
            if (!groups) {
                return groups.error();
            }
            Group updated = *groups->find(id);
            updated.name = o.name;
            groups->set(id, std::move(updated));
            m_.groups = std::move(*groups);
            regroup(
                [&](const Element& e) { return e.group ? &renamed(o.groups, *e.group) : nullptr; });
            return { };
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

        /// Adds a view at the end. What it is of must exist.
        Result<void> operator()(const op::AddView& o)
        {
            const auto& v = o.view;
            if (m_.views.contains(v.id)) {
                return fail("View ", quoted(v.id), " already exists");
            }
            if (auto bad = bad_view_target(v)) {
                return *bad;
            }
            m_.views.set(v.id, v);
            return { };
        }

        /// Removes a view.
        Result<void> operator()(const op::RemoveView& o)
        {
            const View* existing = find_view(m_, o.id);
            if (!existing) {
                return fail("View ", quoted(o.id), " not found");
            }
            m_.views.erase(o.id);
            return { };
        }

        /// Gives a view a new id; it keeps its place among the views.
        Result<void> operator()(const op::RenameView& o)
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
            return { };
        }

        /// Moves a view past another in the order of the views.
        Result<void> operator()(const op::MoveView& o)
        {
            for (const ViewId* id : { &o.id, &o.past }) {
                if (!m_.views.contains(*id)) {
                    return fail("View ", quoted(*id), " not found");
                }
            }
            if (o.id == o.past) {
                return fail("View ", quoted(o.id), " cannot move past itself");
            }
            OrderedMap<View> views;
            bool first = false; // whether it came before `past`
            for (const View& v : m_.views) {
                if (v.id == o.id) {
                    first = !views.contains(o.past);
                    continue;
                }
                if (v.id == o.past && !first) {
                    views.set(o.id, m_.views.get(o.id));
                }
                views.set(v.id, m_.views.get(v.id));
                if (v.id == o.past && first) {
                    views.set(o.id, m_.views.get(o.id));
                }
            }
            m_.views = std::move(views);
            return { };
        }

        /// Replaces everything a view says.
        Result<void> operator()(const op::ReplaceView& o)
        {
            const View* existing = find_view(m_, o.view.id);
            if (!existing) {
                return fail("View ", quoted(o.view.id), " not found");
            }
            if (auto bad = bad_view_target(o.view)) {
                return *bad;
            }
            m_.views.set(o.view.id, o.view);
            return { };
        }

        /// Changes a view's `layout`.
        Result<void> operator()(const op::SetLayout& o)
        {
            const View* view = find_view(m_, o.view);
            if (!view) {
                return fail("View ", quoted(o.view), " not found");
            }
            View updated = *view;
            updated.layout = o.layout;
            m_.views.set(o.view, std::move(updated));
            return { };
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

        /// What is wrong with a hint: a selector that would mean something else once it is written.
        /// In a hint a kind takes a tag.
        [[nodiscard]] std::optional<Error> hint_problem(
            std::string_view view, const LayoutHint& hint) const
        {
            if (!has_selectors(hint)) {
                return std::nullopt;
            }
            const auto* align = std::get_if<AlignHint>(&hint);
            for (const Selector& s :
                align ? align->elements : std::get<PinEndHint>(hint).elements) {
                const auto by = parse_kind_selector(s);
                if (by && !(by->tag && reads_back(*by))) {
                    return fail("View ", quoted(view), " cannot place ", quoted(s),
                        by->tag ? ": that is not a kind's name" : ": a kind takes a tag here");
                }
            }
            return std::nullopt;
        }

        /// Changes what a view includes and excludes. Each selector must mean the same when it is
        /// read back from the text.
        Result<void> operator()(const op::SetSelectors& o)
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
            View updated = *view;
            updated.include = o.include;
            updated.exclude = o.exclude;
            m_.views.set(o.view, std::move(updated));
            return { };
        }

        /// Changes what a view is of, and with it the defaults that differ between a scenario's
        /// view and others.
        Result<void> operator()(const op::SetViewOf& o)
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
            m_.views.set(o.view, std::move(updated));
            return { };
        }

        /// Turns the numbers of a scenario's messages on or off.
        Result<void> operator()(const op::SetAutonumber& o)
        {
            const View* view = find_view(m_, o.view);
            if (!view) {
                return fail("View ", quoted(o.view), " not found");
            }
            if (o.autonumber && !view->scenario) {
                return fail("View ", quoted(o.view),
                    " has no messages to number: it is not a scenario's view");
            }
            View updated = *view;
            updated.autonumber = o.autonumber ? std::optional(true) : std::nullopt;
            m_.views.set(o.view, std::move(updated));
            return { };
        }

        /// Adds a hint to a view, at an index or last.
        Result<void> operator()(const op::AddHint& o)
        {
            const View* view = find_view(m_, o.view);
            if (!view) {
                return fail("View ", quoted(o.view), " not found");
            }
            std::size_t index = o.index.value_or(view->hints.size());
            if (index > view->hints.size()) {
                return fail("Hint index ", std::to_string(index), " out of range");
            }
            if (auto problem = hint_problem(o.view, o.hint)) {
                return std::move(*problem);
            }
            View updated = *view;
            updated.hints.insert(
                updated.hints.begin() + static_cast<std::ptrdiff_t>(index), o.hint);
            m_.views.set(o.view, std::move(updated));
            return { };
        }

        /// Removes the hint at an index.
        Result<void> operator()(const op::RemoveHint& o)
        {
            const View* view = find_view(m_, o.view);
            if (!view) {
                return fail("View ", quoted(o.view), " not found");
            }
            if (o.index >= view->hints.size()) {
                return fail("Hint index ", std::to_string(o.index), " out of range");
            }
            View updated = *view;
            updated.hints.erase(updated.hints.begin() + static_cast<std::ptrdiff_t>(o.index));
            m_.views.set(o.view, std::move(updated));
            return { };
        }

        /// Replaces the hint at an index.
        Result<void> operator()(const op::ReplaceHint& o)
        {
            if (auto problem = replace_hints({ &o })) {
                return std::move(*problem);
            }
            return { };
        }

        /// Adds a note, text, box, legend or arrow to a view, at an index or last.
        Result<void> operator()(const op::AddDecoration& o)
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
            return { };
        }

        /// Removes a decoration, unless an arrow ends at it.
        Result<void> operator()(const op::RemoveDecoration& o)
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
            updated.decorations.erase(
                updated.decorations.begin() + static_cast<std::ptrdiff_t>(o.index));
            m_.views.set(o.view, std::move(updated));
            return { };
        }

        /// Replaces a decoration. Arrows that end at it follow its new name.
        Result<void> operator()(const op::ReplaceDecoration& o)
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
            const Decoration& was = updated.decorations[o.index];
            if (was.kind != DecorationKind::Arrow && was.name && o.decoration.name
                && was.name != o.decoration.name) {
                // The arrows that end at it go by its new name. Without one none does (above).
                const DecorationEnd end { *was.name, true };
                for (Decoration& d : updated.decorations) {
                    for (auto* at : { &d.from, &d.to }) {
                        if (*at == end) {
                            (*at)->id = *o.decoration.name;
                        }
                    }
                }
            }
            updated.decorations[o.index] = o.decoration;
            m_.views.set(o.view, std::move(updated));
            return { };
        }

        /// Adds an `import`. Its alias must be free, and no keyword of selectors.
        Result<void> operator()(const op::UseLibrary& o)
        {
            if (auto err = library_alias_problem(o.use.alias, o.use.name)) {
                return *err;
            }
            auto uses = m_.libraries.value_or(std::vector<LibraryUse> { });
            // An imported file's import of the same library gives way to the document's own.
            std::erase_if(uses, [&](const LibraryUse& u) { return u.alias == o.use.alias; });
            std::size_t at = std::min(o.index.value_or(uses.size()), uses.size());
            uses.insert(uses.begin() + static_cast<std::ptrdiff_t>(at), o.use);
            m_.libraries = std::move(uses);
            return { };
        }

        /// Removes the `import` with an alias.
        Result<void> operator()(const op::UnuseLibrary& o)
        {
            auto uses = m_.libraries.value_or(std::vector<LibraryUse> { });
            auto it = std::find_if(
                uses.begin(), uses.end(), [&](const LibraryUse& u) { return u.alias == o.alias; });
            if (it == uses.end()) {
                return fail("Library alias ", quoted(o.alias), " not found");
            }
            uses.erase(it);
            if (uses.empty()) {
                m_.libraries.reset();
            } else {
                m_.libraries = std::move(uses);
            }
            return { };
        }

        /// Gives a library another alias, wherever the document names something of it.
        Result<void> operator()(const op::RenameLibrary& o)
        {
            LibraryUse* use = own_library(o.alias);
            if (!use) {
                return fail("Library alias ", quoted(o.alias), " not found");
            }
            if (o.to == o.alias) {
                return { };
            }
            if (auto err = library_alias_problem(o.to, use->name)) {
                return *err;
            }
            // An imported file's import of the same library gives way, as for UseLibrary.
            std::erase_if(*m_.libraries, [&](const LibraryUse& u) { return u.alias == o.to; });
            own_library(o.alias)->alias = o.to;
            replace_library_names(o.alias, o.to);
            return { };
        }

        /// Sets which versions of a library will do.
        Result<void> operator()(const op::SetLibraryRange& o)
        {
            LibraryUse* use = own_library(o.alias);
            if (!use) {
                return fail("Library alias ", quoted(o.alias), " not found");
            }
            if (o.range.empty()) {
                return fail("The range of a library is empty: any version is \"*\"");
            }
            use->range = o.range;
            return { };
        }

        /// Adds an `import` of a file, last.
        Result<void> operator()(const op::AddImport& o)
        {
            if (o.path.empty()) {
                return fail("An import names a file");
            }
            if (std::ranges::find(m_.imports, o.path) != m_.imports.end()) {
                return fail(quoted(o.path), " is already imported");
            }
            m_.imports.push_back(o.path);
            return { };
        }

        /// Removes the first `import` of a file.
        Result<void> operator()(const op::RemoveImport& o)
        {
            const auto at = std::ranges::find(m_.imports, o.path);
            if (at == m_.imports.end()) {
                return fail(quoted(o.path), " is not imported");
            }
            m_.imports.erase(at);
            return { };
        }

        /// Adds a `style` block, at an index or last.
        Result<void> operator()(const op::AddStyleRule& o)
        {
            if (auto err = check(o.rule)) {
                return *err;
            }
            std::size_t at = std::min(o.index.value_or(m_.styles.size()), m_.styles.size());
            std::vector<StyleRule>& styles = m_.styles.edit();
            styles.insert(styles.begin() + static_cast<std::ptrdiff_t>(at), o.rule);
            return { };
        }

        /// Removes the `style` block at an index.
        Result<void> operator()(const op::RemoveStyleRule& o)
        {
            if (o.index >= m_.styles.size()) {
                return fail("Style block ", std::to_string(o.index), " not found");
            }
            std::vector<StyleRule>& styles = m_.styles.edit();
            styles.erase(styles.begin() + static_cast<std::ptrdiff_t>(o.index));
            return { };
        }

        /// Replaces the `style` block at an index.
        Result<void> operator()(const op::UpdateStyleRule& o)
        {
            if (o.index >= m_.styles.size()) {
                return fail("Style block ", std::to_string(o.index), " not found");
            }
            if (auto err = check(o.rule)) {
                return *err;
            }
            m_.styles.edit()[o.index] = o.rule;
            return { };
        }

        /// Sets or clears the theme of a view, or of the document.
        Result<void> operator()(const op::SetTheme& o)
        {
            if (o.theme && !is_qualified_name(*o.theme)) {
                return fail("Theme ", quoted(*o.theme), " is not a name");
            }
            if (o.view) {
                const View* view = m_.views.find(*o.view);
                if (!view) {
                    return fail("View ", quoted(*o.view), " not found");
                }
                View updated = *view;
                updated.theme = o.theme;
                m_.views.set(*o.view, std::move(updated));
                return { };
            }
            m_.theme = o.theme;
            return { };
        }

        /// Sets the model's title and description.
        Result<void> operator()(const op::DescribeModel& o)
        {
            m_.title = o.title;
            m_.description = o.description;
            return { };
        }

        /// Sets or clears a view's `notation`.
        Result<void> operator()(const op::SetNotation& o)
        {
            if (o.notation && !is_library_ref(*o.notation)) {
                return fail(
                    "Notation ", quoted(*o.notation), " is not a library's notation (alias:name)");
            }
            const View* view = m_.views.find(o.view);
            if (!view) {
                return fail("View ", quoted(o.view), " not found");
            }
            View updated = *view;
            updated.notation = o.notation;
            m_.views.set(o.view, std::move(updated));
            return { };
        }

        /// Declares a theme, at an index or last.
        Result<void> operator()(const op::AddTheme& o)
        {
            if (auto err = check(o.theme)) {
                return *err;
            }
            if (find_theme(o.theme.name)) {
                return fail("Theme ", quoted(o.theme.name), " is already declared");
            }
            std::size_t at = std::min(o.index.value_or(m_.themes.size()), m_.themes.size());
            std::vector<ThemeDef>& themes = m_.themes.edit();
            themes.insert(themes.begin() + static_cast<std::ptrdiff_t>(at), o.theme);
            return { };
        }

        /// Removes a declared theme.
        Result<void> operator()(const op::RemoveTheme& o)
        {
            auto it = find_theme(o.name);
            if (!it) {
                return fail("Theme ", quoted(o.name), " not found");
            }
            const auto index = static_cast<std::ptrdiff_t>(it - &m_.themes.front());
            std::optional<std::string> base = it->base;
            if (base == o.name || base == "default") {
                base.reset();
            }
            std::vector<ThemeDef>& themes = m_.themes.edit();
            themes.erase(themes.begin() + index);
            replace_theme(o.name, base);
            return { };
        }

        /// Renames a declared theme where it is declared and where it is named.
        Result<void> operator()(const op::RenameTheme& o)
        {
            const ThemeDef* it = find_theme(o.name);
            if (!it) {
                return fail("Theme ", quoted(o.name), " not found");
            }
            if (o.to == o.name) {
                return { };
            }
            if (!is_name(o.to)) {
                return fail("Theme name ", quoted(o.to), " is not a name");
            }
            if (find_theme(o.to)) {
                return fail("Theme ", quoted(o.to), " is already declared");
            }
            const auto index = static_cast<std::size_t>(it - &m_.themes.front());
            m_.themes.edit()[index].name = o.to;
            replace_theme(o.name, o.to);
            return { };
        }

        /// Replaces a declared theme.
        Result<void> operator()(const op::UpdateTheme& o)
        {
            const ThemeDef* it = find_theme(o.theme.name);
            if (!it) {
                return fail("Theme ", quoted(o.theme.name), " not found");
            }
            if (auto err = check(o.theme)) {
                return *err;
            }
            const auto index = static_cast<std::size_t>(it - &m_.themes.front());
            m_.themes.edit()[index] = o.theme;
            return { };
        }

        /// Declares a kind, at an index or last.
        Result<void> operator()(const op::AddKind& o)
        {
            if (auto err = kind_name_problem(o.kind.name)) {
                return *err;
            }
            if (auto err = check(o.kind)) {
                return *err;
            }
            if (auto err = base_problem(o.kind)) {
                return *err;
            }
            std::vector<KindDef> now = m_.kinds.get();
            now.push_back(o.kind);
            if (auto err = new_kind_problem(now, o.kind, nullptr)) {
                return *err;
            }
            const std::size_t at = std::min(o.index.value_or(m_.kinds.size()), m_.kinds.size());
            std::vector<KindDef>& kinds = m_.kinds.edit();
            kinds.insert(kinds.begin() + static_cast<std::ptrdiff_t>(at), o.kind);
            return { };
        }

        /// Removes a declared kind.
        Result<void> operator()(const op::RemoveKind& o)
        {
            const KindDef* it = find_kind(m_.kinds, o.name);
            if (!it) {
                return fail("Kind ", quoted(o.name), " not found");
            }
            for (const View& v : m_.views) {
                if (picks_by_kind(v, o.name)) {
                    return fail("View ", quoted(v.id), " picks elements by the kind ",
                        quoted(o.name), ": change that first");
                }
            }
            const auto index = static_cast<std::ptrdiff_t>(it - &m_.kinds.front());
            std::optional<std::string> base = it->base;
            if (base == o.name) {
                base.reset();
            }
            if (!base || base == kNoteBase) {
                for (const Element& e : m_.elements) {
                    if (e.kind != o.name) {
                        continue;
                    }
                    if (base) {
                        return fail("Element ", quoted(e.id), " is a ", quoted(o.name),
                            ", which is built on note, and no element is just a note: give it "
                            "another kind first");
                    } else {
                        return fail("Element ", quoted(e.id), " is a ", quoted(o.name),
                            ", which is built on no kind it could be instead: give one of the two "
                            "another kind first");
                    }
                }
            }
            std::vector<KindDef> now = m_.kinds.get();
            now.erase(now.begin() + index);
            for (KindDef& k : now) {
                if (k.base == o.name && !k.imported_from) { // as replace_kind does
                    k.base = base == k.name ? std::nullopt : base;
                }
            }
            if (auto err = lost_compartment(now, o.name, base.value_or(std::string()))) {
                return *err;
            }
            std::vector<KindDef>& kinds = m_.kinds.edit();
            kinds.erase(kinds.begin() + index);
            const auto names_it
                = [&](const StyleRule& r) { return r.kind == o.name && !r.imported_from; };
            if (std::ranges::any_of(m_.styles, names_it)) {
                std::erase_if(m_.styles.edit(), names_it);
            }
            for (std::size_t i = 0; i < m_.themes.size(); ++i) {
                if (!m_.themes[i].imported_from
                    && std::ranges::any_of(m_.themes[i].rules, names_it)) {
                    std::erase_if(m_.themes.edit()[i].rules, names_it);
                }
            }
            replace_kind(o.name, base);
            return { };
        }

        /// Renames a declared kind where it is declared and where it is named.
        Result<void> operator()(const op::RenameKind& o)
        {
            const KindDef* it = find_kind(m_.kinds, o.name);
            if (!it) {
                return fail("Kind ", quoted(o.name), " not found");
            }
            if (o.to == o.name) {
                return { };
            }
            if (auto err = kind_name_problem(o.to)) {
                return *err;
            }
            if (const auto where = undeclared_kind_named(o.to)) {
                return fail(*where, " names a kind ", quoted(o.to),
                    " already, which is not declared: give this one another name");
            }
            const auto index = static_cast<std::size_t>(it - &m_.kinds.front());
            m_.kinds.edit()[index].name = o.to;
            const auto names_it
                = [&](const StyleRule& r) { return r.kind == o.name && !r.imported_from; };
            const auto rename = [&](std::vector<StyleRule>& rules) {
                for (StyleRule& r : rules) {
                    if (names_it(r)) {
                        r.kind = o.to;
                    }
                }
            };
            if (std::ranges::any_of(m_.styles, names_it)) {
                rename(m_.styles.edit());
            }
            for (std::size_t i = 0; i < m_.themes.size(); ++i) {
                if (!m_.themes[i].imported_from
                    && std::ranges::any_of(m_.themes[i].rules, names_it)) {
                    rename(m_.themes.edit()[i].rules);
                }
            }
            std::vector<View> changed;
            for (const View& v : m_.views) {
                if (picks_by_kind(v, o.name)) {
                    changed.push_back(v);
                    for_each_selector(changed.back(), [&](Selector& s) {
                        if (auto by = parse_kind_selector(s); by && by->kind == o.name) {
                            by->kind = o.to;
                            s = by->text();
                        }
                    });
                }
            }
            for (View& v : changed) {
                const ViewId id = v.id;
                m_.views.set(id, std::move(v));
            }
            replace_kind(o.name, o.to);
            return { };
        }

        /// Replaces a declared kind.
        Result<void> operator()(const op::UpdateKind& o)
        {
            const KindDef* it = find_kind(m_.kinds, o.kind.name);
            if (!it) {
                return fail("Kind ", quoted(o.kind.name), " not found");
            }
            if (auto err = check(o.kind)) {
                return *err;
            }
            // One that nothing declares, or that is an error already, can stay.
            const KindDef& was = *it;
            const bool rebuilt = o.kind.base != was.base;
            const bool regrouped = !std::ranges::equal(o.kind.compartments, was.compartments, { },
                &CompartmentDef::name, &CompartmentDef::name);
            const auto index = static_cast<std::size_t>(it - &m_.kinds.front());
            if (rebuilt) {
                if (auto err = base_problem(o.kind)) {
                    return *err;
                }
            }
            if (rebuilt || regrouped || o.kind.shape != was.shape) {
                std::vector<KindDef> now = m_.kinds.get();
                now[index] = o.kind;
                if (auto err = new_kind_problem(now, o.kind, &was)) {
                    return *err;
                }
                if (auto err = lost_compartment(now, o.kind.name, o.kind.name)) {
                    return *err;
                }
            }
            m_.kinds.edit()[index] = o.kind;
            return { };
        }

        /// Adds a scenario. Its id must be free, and its steps must name elements that exist.
        Result<void> operator()(const op::AddScenario& o)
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
            return { };
        }

        /// Removes a scenario and the views that draw it.
        Result<void> operator()(const op::RemoveScenario& o)
        {
            const Scenario* existing = m_.scenarios.find(o.id);
            if (!existing) {
                return fail("Scenario ", quoted(o.id), " not found");
            }
            m_.views.erase_if([&](const std::string&, const View& v) {
                return v.scenario && *v.scenario == o.id;
            });
            m_.scenarios.erase(o.id);
            return { };
        }

        /// Replaces a scenario's name and steps.
        Result<void> operator()(const op::ReplaceScenario& o)
        {
            const Scenario* existing = m_.scenarios.find(o.scenario.id);
            if (!existing) {
                return fail("Scenario ", quoted(o.scenario.id), " not found");
            }
            if (auto why = steps_problem(o.scenario)) {
                return fail(*why);
            }
            m_.scenarios.set(o.scenario.id, o.scenario);
            return { };
        }

        /// Applies the operations in order, or none of them.
        Result<void> operator()(const op::Batch& o)
        {
            // All or nothing: a failing step restores the snapshot taken before the first one.
            Model before = m_; // cheap: collections share their values
            std::vector<const op::ReplaceHint*> run;
            for (std::size_t i = 0; i < o.operations.size();) {
                // A gesture may rewrite every hint of a view: a run of them is one new view.
                run.clear();
                for (; i < o.operations.size(); ++i) {
                    const auto* hint = std::get_if<op::ReplaceHint>(&o.operations[i]);
                    if (!hint || (!run.empty() && hint->view != run.front()->view)) {
                        break;
                    }
                    run.push_back(hint);
                }
                if (!run.empty()) {
                    if (auto problem = replace_hints(run)) {
                        m_ = std::move(before);
                        return std::move(*problem);
                    }
                    continue;
                }
                auto result
                    = std::visit(*this, static_cast<const Operation::variant&>(o.operations[i++]));
                if (!result) {
                    m_ = std::move(before);
                    return result.error();
                }
            }
            return { };
        }

    private:
        /// Applies `hints`, one or more rewrites in one view, in order, copying the view once.
        /// Changes nothing when it returns an error.
        std::optional<Error> replace_hints(const std::vector<const op::ReplaceHint*>& hints)
        {
            const std::string& id = hints.front()->view;
            const View* view = find_view(m_, id);
            if (!view) {
                return fail("View ", quoted(id), " not found");
            }
            View updated = *view;
            for (const op::ReplaceHint* o : hints) {
                if (o->index >= updated.hints.size()) {
                    return fail("Hint index ", std::to_string(o->index), " out of range");
                }
                if (auto problem = hint_problem(id, o->hint)) {
                    return problem;
                }
                updated.hints[o->index] = o->hint;
            }
            m_.views.set(id, std::move(updated));
            return std::nullopt;
        }

        /// The document's own `import` of the library with an alias, or nullptr.
        LibraryUse* own_library(std::string_view alias)
        {
            if (!m_.libraries) {
                return nullptr;
            }
            const auto it = std::ranges::find(*m_.libraries, alias, &LibraryUse::alias);
            return it == m_.libraries->end() || it->imported_from ? nullptr : &*it;
        }

        /// Why the library `library` cannot take `alias`: it is no name, or something else's.
        [[nodiscard]] std::optional<Error> library_alias_problem(
            std::string_view alias, std::string_view library) const
        {
            if (!is_name(alias)) {
                return Error { "Library alias " + quoted(alias) + " is not a name" };
            }
            if (auto taken = library_alias_taken(m_, alias, library)) {
                return Error { std::move(*taken) };
            }
            return std::nullopt;
        }

        /// Puts the alias `to` for `alias` in each name of a library that the document writes
        /// itself: kinds, shapes, themes and notations.
        void replace_library_names(std::string_view alias, std::string_view to)
        {
            const auto names_it = [&](std::string_view name) {
                return name.size() > alias.size() && name[alias.size()] == ':'
                    && name.starts_with(alias);
            };
            const auto rename = [&](std::string& name) {
                if (!names_it(name)) {
                    return false;
                }
                name.replace(0, alias.size(), to);
                return true;
            };
            const auto rename_opt = [&](auto& name) {
                if (!name || !names_it(*name)) {
                    return false;
                }
                std::string now = *name;
                rename(now);
                name = std::move(now);
                return true;
            };
            const auto rename_look = [&](Style& style) {
                const std::string* shape = style.find("shape");
                if (!shape || !names_it(*shape)) {
                    return false;
                }
                std::string now = *shape;
                rename(now);
                style.set("shape", std::move(now));
                return true;
            };
            const auto rename_rule = [&](StyleRule& rule) {
                const bool kind = rename_opt(rule.kind);
                return rename_look(rule.style) || kind;
            };
            // Each item is copied, and written back only when a name in it changed.
            const auto each_own = [&](auto& items, const auto& change) {
                for (std::size_t i = 0; i < items.size(); ++i) {
                    if (items[i].imported_from) {
                        continue;
                    }
                    auto now = items[i];
                    if (change(now)) {
                        items.edit()[i] = std::move(now);
                    }
                }
            };
            each_own(m_.styles, rename_rule);
            each_own(m_.kinds, [&](KindDef& kind) {
                const bool base = rename_opt(kind.base);
                const bool shape = rename_opt(kind.shape);
                return rename_look(kind.style) || base || shape;
            });
            each_own(m_.themes, [&](ThemeDef& theme) {
                bool changed = rename_opt(theme.base);
                for (StyleRule& rule : theme.rules) {
                    changed = rename_rule(rule) || changed;
                }
                return changed;
            });
            rename_opt(m_.theme);

            const auto shaped = [&](const std::optional<Style>& style) {
                const std::string* shape = style ? style->find("shape") : nullptr;
                return shape && names_it(*shape);
            };
            // An item is copied only when it can have a name to change.
            const auto each_named = [&](auto& items, const auto& has_one, const auto& change) {
                for (const std::string& id : items.keys()) {
                    const auto& item = *std::as_const(items).find(id);
                    if (!has_one(item)) {
                        continue;
                    }
                    auto now = item;
                    if (change(now)) {
                        items.set(id, std::move(now));
                    }
                }
            };
            const auto has_name = [&](const Element& e) {
                return !e.imported_from
                    && (names_it(e.kind) || (e.shape && names_it(*e.shape)) || shaped(e.style));
            };
            each_named(m_.elements, has_name, [&](Element& e) {
                const bool kind = rename(e.kind);
                const bool shape = rename_opt(e.shape);
                return (e.style && rename_look(*e.style)) || kind || shape;
            });
            const auto line_has_name = [&](const Relationship& r) {
                return !r.imported_from && ((r.kind && names_it(*r.kind)) || shaped(r.style));
            };
            each_named(m_.relationships, line_has_name, [&](Relationship& r) {
                const bool kind = rename_opt(r.kind);
                return (r.style && rename_look(*r.style)) || kind;
            });
            const auto any_view = [](const View&) { return true; };
            each_named(m_.views, any_view, [&](View& v) {
                const bool theme = rename_opt(v.theme);
                bool changed = rename_opt(v.notation) || theme;
                for_each_selector(v, [&](Selector& s) {
                    if (auto by = parse_kind_selector(s); by && rename_opt(by->kind)) {
                        s = by->text();
                        changed = true;
                    }
                });
                return changed;
            });
        }

        /// The declared theme of that name, or nullptr.
        const ThemeDef* find_theme(std::string_view name) const
        {
            const auto it = std::ranges::find(m_.themes, name, &ThemeDef::name);
            return it == m_.themes.end() ? nullptr : &*it;
        }

        /// Puts `to` where the document, its views and its own themes name the theme `name`; none
        /// is the default theme.
        void replace_theme(const std::string& name, const std::optional<std::string>& to)
        {
            for (std::size_t i = 0; i < m_.themes.size(); ++i) {
                if (const ThemeDef& t = m_.themes[i]; t.base == name && !t.imported_from) {
                    m_.themes.edit()[i].base = to == t.name ? std::nullopt : to;
                }
            }
            if (m_.theme == name) {
                m_.theme = to;
            }
            // A view without a theme takes the document's, so the default one is named there.
            std::optional<std::string> in_view = to;
            if (!in_view && m_.theme.value_or("default") != "default") {
                in_view = "default";
            }
            std::vector<View> changed;
            for (const View& v : m_.views) {
                if (v.theme == name) {
                    changed.push_back(v);
                    changed.back().theme = in_view;
                }
            }
            for (View& v : changed) {
                const ViewId id = v.id;
                m_.views.set(id, std::move(v));
            }
        }

        /// Calls `f` with each selector of a view: what it includes and excludes, and what its
        /// hints place.
        template <class V, class F> static void for_each_selector(V& view, const F& f)
        {
            const auto each = [&](auto& list) {
                for (auto& s : list) {
                    f(s);
                }
            };
            each(view.include);
            each(view.exclude);
            for (auto& hint : view.hints) {
                if (auto* align = std::get_if<AlignHint>(&hint)) {
                    each(align->elements);
                } else if (auto* pin = std::get_if<PinEndHint>(&hint)) {
                    each(pin->elements);
                }
            }
        }

        /// Whether a selector of the view names the kind `name`.
        static bool picks_by_kind(const View& view, std::string_view name)
        {
            bool found = false;
            for_each_selector(view, [&](const Selector& s) {
                const auto by = parse_kind_selector(s);
                found = found || (by && by->kind == name);
            });
            return found;
        }

        /// Puts `to` where the document's own elements, lines and kinds name the kind `name`. A
        /// line or a kind takes none for no `to`, and a line for `relationship` too; an element
        /// needs one.
        void replace_kind(const std::string& name, const std::optional<std::string>& to)
        {
            for (std::size_t i = 0; i < m_.kinds.size(); ++i) {
                if (const KindDef& k = m_.kinds[i]; k.base == name && !k.imported_from) {
                    m_.kinds.edit()[i].base = to == k.name ? std::nullopt : to;
                }
            }
            std::vector<Element> elements;
            for (const Element& e : m_.elements) {
                if (e.kind == name && !e.imported_from && to) {
                    elements.push_back(e);
                    elements.back().kind = *to;
                }
            }
            for (Element& e : elements) {
                const ElementId id = e.id;
                m_.elements.set(id, std::move(e));
            }
            std::vector<Relationship> lines;
            for (const Relationship& r : m_.relationships) {
                if (r.kind == name && !r.imported_from) {
                    lines.push_back(r);
                    lines.back().kind = to == kRelationshipBase ? std::nullopt : to;
                }
            }
            for (Relationship& r : lines) {
                const RelationshipId id = r.id;
                m_.relationships.set(id, std::move(r));
            }
        }

        /// The id of an element or a line written with the kind `name`, or nullptr.
        [[nodiscard]] const std::string* user_of_kind(std::string_view name) const
        {
            for (const Element& e : m_.elements) {
                if (e.kind == name) {
                    return &e.id;
                }
            }
            for (const Relationship& r : m_.relationships) {
                if (r.kind == name) {
                    return &r.id;
                }
            }
            return nullptr;
        }

        /// What names a kind `name` that nothing declares, so that it would become of a kind that
        /// takes the name: an element, a line, a kind, a style block or a view.
        [[nodiscard]] std::optional<std::string> undeclared_kind_named(std::string_view name) const
        {
            if (const std::string* user = user_of_kind(name)) {
                return quoted(*user);
            }
            if (const auto k = std::ranges::find_if(
                    m_.kinds, [&](const KindDef& def) { return def.base == name; });
                k != m_.kinds.end()) {
                return "The kind " + quoted(k->name);
            }
            const auto names_it = [&](const StyleRule& r) { return r.kind == name; };
            if (std::ranges::any_of(m_.styles, names_it)) {
                return "A style block";
            }
            for (const ThemeDef& t : m_.themes) {
                if (std::ranges::any_of(t.rules, names_it)) {
                    return "The theme " + quoted(t.name);
                }
            }
            for (const View& v : m_.views) {
                bool bare = false; // as an element that is not there
                for_each_selector(v, [&](const Selector& s) { bare = bare || s == name; });
                if (bare || picks_by_kind(v, name)) {
                    return "The view " + quoted(v.id);
                }
            }
            return std::nullopt;
        }

        /// The names of the declared kinds that come from the kind `name`, itself included.
        [[nodiscard]] std::unordered_set<std::string_view> kinds_from(std::string_view name) const
        {
            std::unordered_multimap<std::string_view, std::string_view> on;
            for (const KindDef& k : m_.kinds) {
                if (k.base) {
                    on.emplace(*k.base, k.name);
                }
            }
            std::unordered_set<std::string_view> out { name };
            std::vector<std::string_view> next { name };
            while (!next.empty()) {
                const auto [first, last] = on.equal_range(next.back());
                next.pop_back();
                for (auto it = first; it != last; ++it) {
                    if (out.insert(it->second).second) {
                        next.push_back(it->second);
                    }
                }
            }
            return out;
        }

        /// Whether `kind` comes from a library's kind, which the model knows nothing of.
        static bool from_a_library(const std::vector<KindDef>& kinds, std::string_view kind)
        {
            const std::vector<std::string> lineage = kind_lineage(kinds, kind);
            return !lineage.empty() && lineage.back().find(':') != std::string::npos;
        }

        /// Why `kind` cannot be declared as it is among `now`, the kinds with it, or in place of
        /// `was`: it comes from itself, or does not fit what has it or a kind built on it.
        [[nodiscard]] std::optional<Error> new_kind_problem(
            const std::vector<KindDef>& now, const KindDef& kind, const KindDef* was) const
        {
            const bool rebuilt = !was || kind.base != was->base;
            const KindIndex index = index_kinds(now);
            if (rebuilt) {
                std::optional<std::string> base = kind.base;
                for (std::size_t n = 0; n < now.size() && base; ++n) {
                    if (*base == kind.name) {
                        return Error { "Kind " + quoted(kind.name) + " cannot be built on "
                            + quoted(*kind.base) + ", which is built on it" };
                    }
                    const auto found = index.find(*base);
                    base = found == index.end() ? std::nullopt : found->second->base;
                }
            }
            if (auto why = line_kind_problem(m_, m_.kinds, now)) {
                return Error { std::move(*why) };
            }
            return rebuilt ? misplaced(now, kinds_from(kind.name)) : std::nullopt;
        }

        /// That an element of one of the kinds `users` cannot be where it is, or hold what it does,
        /// with the kinds `now`: a port at the top level, or others inside one that can't contain
        /// them.
        [[nodiscard]] std::optional<Error> misplaced(const std::vector<KindDef>& now,
            const std::unordered_set<std::string_view>& users) const
        {
            std::unordered_set<std::string_view> closed, ports;
            for (const std::string_view kind : users) {
                if (!is_port_kind(m_.kinds, kind) && is_port_kind(now, kind)) {
                    ports.insert(kind);
                }
                if (can_contain(m_.kinds, kind) && !can_contain(now, kind)) {
                    closed.insert(kind);
                }
            }
            if (closed.empty()) {
                return std::nullopt;
            }
            const auto closes = [&](const ElementId& id) -> const Element* {
                const Element* owner = m_.elements.find(id);
                return owner && closed.contains(owner->kind) ? owner : nullptr;
            };
            for (const Element& e : m_.elements) {
                if (!e.parent && ports.contains(e.kind)) {
                    return Error { quoted(e.id) + " is of the kind " + quoted(e.kind)
                        + ", and a port sits on an element's edge, so it needs a parent" };
                }
                const Element* owner
                    = e.parent && !maybe_port(m_, e.kind) ? closes(*e.parent) : nullptr;
                for (auto id = e.member_of.begin(); !owner && id != e.member_of.end(); ++id) {
                    owner = closes(*id);
                }
                if (owner) {
                    return Error { cannot_contain(*owner, e.id) };
                }
            }
            return std::nullopt;
        }

        /// That an element has lines in a compartment that its kind, `name` or one built on it,
        /// would lose with the kinds `now`, where `becomes` stands for `name`. Nothing when a
        /// library's kind may have the compartment.
        [[nodiscard]] std::optional<Error> lost_compartment(
            const std::vector<KindDef>& now, std::string_view name, std::string_view becomes) const
        {
            if (from_a_library(now, becomes)) {
                return std::nullopt;
            }
            std::vector<CompartmentDef> lost = declared_compartment_defs(m_.kinds, name);
            const std::vector<CompartmentDef> kept = declared_compartment_defs(now, becomes);
            const auto has = [](const std::vector<CompartmentDef>& defs, const std::string& c) {
                return std::ranges::find(defs, c, &CompartmentDef::name) != defs.end();
            };
            std::erase_if(lost, [&](const CompartmentDef& c) { return has(kept, c.name); });
            if (lost.empty()) {
                return std::nullopt;
            }
            const auto users = kinds_from(name);
            for (const Element& e : m_.elements) {
                if (!users.contains(e.kind)) {
                    continue;
                }
                for (const CompartmentDef& c : lost) {
                    if (e.compartment_lines(c.name)
                        && (e.kind == name
                            || !has(declared_compartment_defs(now, e.kind), c.name))) {
                        return Error { "Element " + quoted(e.id) + " has lines in the compartment "
                            + quoted(c.name) + " of " + quoted(name) + ": remove them first" };
                    }
                }
            }
            return std::nullopt;
        }

        /// Why a kind cannot be declared as `name`: it is not a word, a kind has it, or an element,
        /// a line or a scenario does, at any level
        /// (docs/decisions/a-kinds-name-is-not-an-id.md).
        [[nodiscard]] std::optional<Error> kind_name_problem(std::string_view name) const
        {
            if (!is_name(name)) {
                return Error { "Kind name " + quoted(name) + " is not a name" };
            }
            if (find_kind(m_.kinds, name)) {
                return Error { "Kind " + quoted(name) + " is already declared" };
            }
            if (name == kTagKeyword || name == "scenario") {
                return Error { quoted(name)
                    + " is a word of the language: give the kind another "
                      "name" };
            }
            if (is_builtin_kind_name(name)) {
                return Error { quoted(name) + " is a built-in kind: give yours another name" };
            }
            if (const auto item = item_named(m_, name)) {
                return Error { quoted(*item->id) + " is " + std::string(item->what)
                    + ": give the kind another name" };
            }
            return std::nullopt;
        }

        /// Why a kind cannot be built on the kind it names: it is itself, no name, or none that the
        /// model knows. A library's is taken as it is, since the model does not have the libraries.
        [[nodiscard]] std::optional<Error> base_problem(const KindDef& kind) const
        {
            if (!kind.base) {
                return std::nullopt;
            }
            const std::string& base = *kind.base;
            if (!is_qualified_name(base)) {
                return Error { quoted(base) + " is not a kind's name" };
            }
            if (base == kind.name) {
                return Error { "Kind " + quoted(base) + " cannot be built on itself" };
            }
            const bool known = base.find(':') != std::string::npos || is_builtin_kind_name(base)
                || find_kind(m_.kinds, base);
            if (!known) {
                return Error { "There is no kind " + quoted(base) + " to build " + quoted(kind.name)
                    + " on" };
            }
            return std::nullopt;
        }

        /// What is wrong with a kind but for its name and base: its shape, its keys or its
        /// compartments.
        static std::optional<Error> check(const KindDef& kind)
        {
            const std::string what = "kind " + quoted(kind.name);
            if (kind.imported_from) {
                return Error { "An edit cannot say that " + what + " is imported" };
            }
            if (kind.shape && !is_qualified_name(*kind.shape)) {
                return Error { "Shape " + quoted(*kind.shape) + " of " + what + " is not a name" };
            }
            for (std::size_t i = 0; i < kind.compartments.size(); ++i) {
                const std::string& name = kind.compartments[i].name;
                if (!is_compartment_name(name) || is_element_style_key(name)) {
                    return Error { quoted(name) + " cannot name a compartment of " + what
                        + ": it is not a free word" };
                }
                for (std::size_t j = 0; j < i; ++j) {
                    if (kind.compartments[j].name == name) {
                        return Error { "Compartment " + quoted(name) + " of " + what
                            + " is declared twice" };
                    }
                }
            }
            return check_keys(kind.style, what);
        }

        /// What is wrong with a `style` block.
        static std::optional<Error> check(const StyleRule& rule) { return rule.problem(); }

        /// What is wrong with a theme: its name, what it extends, its keys, or a rule that sets a
        /// shape, which is the document's to say.
        static std::optional<Error> check(const ThemeDef& theme)
        {
            std::string what = "theme " + quoted(theme.name);
            if (!is_name(theme.name)) {
                return Error { "Theme name " + quoted(theme.name) + " is not a name" };
            }
            if (theme.imported_from) {
                return Error { "An edit cannot say that " + what + " is imported" };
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
        /// Erases the rules at `indices` (ascending) in one pass.
        void erase_rules(const std::vector<std::size_t>& indices)
        {
            if (indices.empty()) {
                return;
            }
            std::size_t out = indices.front(), next = 0;
            std::vector<StyleRule>& styles = m_.styles.edit();
            for (std::size_t i = indices.front(); i < styles.size(); ++i) {
                if (next < indices.size() && indices[next] == i) {
                    ++next;
                    continue;
                }
                if (out != i) {
                    styles[out] = std::move(styles[i]);
                }
                ++out;
            }
            styles.erase(styles.begin() + static_cast<std::ptrdiff_t>(out), styles.end());
        }

        Model& m_;
    };

} // namespace

Result<void> apply_in_place(Model& model, const Operation& operation)
{
    Applier applier(model);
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

namespace {

    /// Whether the kind `kind` is one for lines (true) or for elements (false); nothing for one
    /// that nothing declares, and for a library's that `library` does not know.
    std::optional<bool> is_for_lines(
        const KindIndex& kinds, std::string_view kind, const LibraryLineKinds& library)
    {
        for (std::size_t n = 0; n <= kinds.size(); ++n) {
            const auto def = kinds.find(kind);
            if (def == kinds.end()) {
                if (kind == kRelationshipBase || kind == kAsyncKind) {
                    return true;
                }
                if (is_builtin_kind_name(kind)) {
                    return false;
                }
                return library && kind.find(':') != std::string_view::npos
                    ? library(std::string(kind))
                    : std::nullopt;
            }
            if (!def->second->base) {
                return false;
            }
            kind = *def->second->base;
        }
        return std::nullopt; // a cycle
    }

} // namespace

std::optional<std::string> line_kind_problem(const Model& model, const std::vector<KindDef>& was,
    const std::vector<KindDef>& now, const LibraryLineKinds& library)
{
    const KindIndex before = index_kinds(was);
    const KindIndex after = index_kinds(now);
    // Worked out once per kind: a document has many elements of a few kinds.
    std::unordered_map<std::string_view, std::pair<std::optional<bool>, std::optional<bool>>> known;
    const auto lines = [&](std::string_view kind) {
        const auto [it, added] = known.try_emplace(kind);
        if (added) {
            it->second
                = { is_for_lines(before, kind, library), is_for_lines(after, kind, library) };
        }
        return it->second;
    };
    const auto becomes = [&](std::string_view kind, bool for_lines) {
        const auto [old, next] = lines(kind);
        return next == for_lines && old != next;
    };
    const auto misfit = [](const std::string& id, const std::string& kind, std::string_view what) {
        return quoted(id) + " is of the kind " + quoted(kind) + ", which would be one for "
            + std::string(what);
    };
    for (const Element& e : model.elements) {
        if (becomes(e.kind, true)) {
            return misfit(e.id, e.kind, "relationships");
        }
    }
    for (const Relationship& r : model.relationships) {
        if (r.kind && becomes(*r.kind, false)) {
            return misfit(r.id, *r.kind, "elements");
        }
    }
    for (const KindDef& k : now) {
        if (k.imported_from || (!k.shape && k.compartments.empty())
            || lines(k.name).second != true) {
            continue;
        }
        const auto old = before.find(k.name);
        // What the text says of a kind for lines already can stay.
        const bool kept = old != before.end() && lines(k.name).first == true;
        const auto refuse = [&](std::string_view what) {
            return "The kind " + quoted(k.name) + " has " + std::string(what)
                + ", and a kind for relationships has none";
        };
        if (k.shape && !(kept && old->second->shape == k.shape)) {
            return refuse("a shape");
        }
        if (!k.compartments.empty()
            && !(kept && old->second->compartments.size() >= k.compartments.size())) {
            return refuse("compartments");
        }
    }
    return std::nullopt;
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

Result<Model> apply_operation(const Model& model, const Operation& operation)
{
    Model changed = model; // cheap: collections share their values
    if (auto applied = apply_in_place(changed, operation); !applied) {
        return applied.error();
    }
    return changed;
}

} // namespace dd

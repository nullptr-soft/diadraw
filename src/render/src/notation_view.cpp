// What a view's notation changes about which elements and lines it draws (draw_in_notation): a
// line drawn as a node between its ends (Chen's diamond), an element drawn outside its parent and
// joined to it (Chen's attribute ovals), a source drawn inside its target (Barker's subtypes), a
// kind left out, an element and the lines to it drawn as rows in the elements they come from (a
// component's interfaces), the rows of a table's key area first, and a fact a line gives its target
// (an identifying line's weak entity). In every view, a name written in a component's lists goes
// when a line the view draws says the same.

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "diadraw/render/svg.hpp"

namespace dd {

namespace {

    /// The prefix of the names this pass gives what it adds: no id or kind a document writes starts
    /// with it.
    constexpr std::string_view kDrawn = "~";

    using Ids = std::set<std::string, std::less<>>;

    /// The lines something else in the view is drawn on or for (an element or a line's end `on`
    /// one), and the items a style block names. (A style block's kinds are in it too, which no id
    /// is.)
    Ids held_by_id(const ResolvedView& view)
    {
        Ids held;
        for (const Element& e : view.elements) {
            if (e.on_relationship) {
                held.insert(*e.on_relationship);
            }
        }
        auto hold_ends = [&](const Relationship& r) {
            for (const Endpoint* end : { &r.source, &r.target }) {
                if (end->relationship) {
                    held.insert(*end->relationship);
                }
            }
        };
        for (const Relationship& r : view.relationships) {
            hold_ends(r);
        }
        for (const ResolvedConnector& c : view.connectors) {
            hold_ends(c.relationship);
        }
        for (const StyleRule& rule : view.styles) {
            if (rule.target == StyleTarget::Elements && rule.kind) {
                held.insert(*rule.kind);
            }
        }
        return held;
    }

    /// Whether a line shows something of its own, which would be lost if it were not drawn.
    bool shows_own(const Relationship& r, const Ids& held)
    {
        return (r.label && !r.label->empty()) || !r.classifiers.empty() || !r.tags.empty()
            || r.style || !r.source_end.empty() || !r.target_end.empty() || held.count(r.id) > 0;
    }

    /// The boxes an element is drawn in (its parent, its group and what it is `in`) that no row
    /// with its name is in yet: once every one holds such a row, the element can go.
    class BoxesWithoutRow {
    public:
        using Groups = std::map<std::string_view, const Group*>;
        template <class FindElement>
        BoxesWithoutRow(const Element& e, const Groups& groups, const FindElement& find_element)
        {
            if (e.parent && find_element(*e.parent)) {
                elements_.insert(*e.parent);
            }
            for (const std::string& in : e.member_of) {
                if (find_element(in)) {
                    elements_.insert(in);
                }
            }
            if (e.group && groups.contains(*e.group)) {
                group_ = e.group;
            }
        }
        [[nodiscard]] bool empty() const { return elements_.empty() && !group_; }
        /// A row is in `source`, and so in all that is drawn round it. Each box is looked at once,
        /// however many rows are in it, which also ends a cycle in a model read from JSON.
        template <class FindElement>
        void row_in(const Element& source, const Groups& groups, const FindElement& find_element)
        {
            std::vector<const Element*> todo { &source };
            while (!todo.empty() && !empty()) {
                const Element* at = todo.back();
                todo.pop_back();
                if (!at || !seen_.insert(at->id).second) {
                    continue;
                }
                elements_.erase(at->id);
                for (const std::string& in : at->member_of) {
                    todo.push_back(find_element(in));
                }
                if (at->parent) {
                    todo.push_back(find_element(*at->parent));
                }
                for (auto g = at->group ? groups.find(*at->group) : groups.end();
                    group_ && g != groups.end() && seen_groups_.insert(g->first).second;
                    g = g->second->parent ? groups.find(*g->second->parent) : groups.end()) {
                    if (g->first == *group_) {
                        group_.reset();
                    }
                }
            }
        }

    private:
        Ids elements_; ///< those that are elements
        std::optional<GroupId> group_;
        std::unordered_set<std::string_view> seen_, seen_groups_;
    };

    /// Each relationship kind's drawing, looked up once.
    class LineNotations {
    public:
        LineNotations(const SharedVector<KindDef>& kinds, const LineNotationResolver& library)
            : kinds_(kinds)
            , library_(library)
        {
        }
        /// The drawing of a line's kind, or nullptr. Stays where it is.
        const LineNotation* operator()(const Relationship& r)
        {
            if (!r.kind || !library_) {
                return nullptr;
            }
            auto it = lines_.find(*r.kind);
            if (it == lines_.end()) {
                it = lines_.emplace(*r.kind, kind_line_notation(kinds_, *r.kind, library_)).first;
            }
            return it->second ? &*it->second : nullptr;
        }

    private:
        const SharedVector<KindDef>& kinds_; ///< the view's, which redraw adds to
        const LineNotationResolver& library_;
        std::map<std::string, std::optional<LineNotation>, std::less<>> lines_;
    };

    /// An element of a kind drawn as rows (`listed`) and the lines to it: a row with its name in
    /// each element a line comes from, in the compartment the line's kind says (`row`), after the
    /// rows written there and in the lines' order, a name once. The element stays drawn, with all
    /// its lines, when the rows would not say all of it: it has compartments, classifiers, tags,
    /// a look of its own or children, something is on it or names it, or it is in a box that no row
    /// is in (BoxesWithoutRow); a line to it is not such a row, shows something of its own or
    /// stands for others' (implied); or a source does not draw the compartment (one its library
    /// kind has), or is of a kind the notation leaves out (`hidden`). What a ball does not draw
    /// either (its description, facts and properties) keeps nothing. `find_element` finds the
    /// view's elements as they are now. Whether it took any out, so that they must be found again.
    template <class KindOf, class FindElement>
    bool list_rows(ResolvedView& view, const LibraryArt& art, const Ids& hidden,
        const KindOf& kind_of, LineNotations& line_of, const FindElement& find_element)
    {
        struct Listing {
            bool all = true; ///< the rows say all of it
            std::vector<const Element*> sources; ///< of the lines to it
        };
        std::map<std::string, Listing, std::less<>> listed;
        if (!view.sequence) { // a scenario's lifelines are drawn as they are
            for (const Element& e : view.elements) {
                if (const KindArt* k = kind_of(e); k && k->listed) {
                    listed.emplace(e.id, Listing { });
                }
            }
        }
        if (listed.empty()) {
            return false;
        }
        const Ids held = held_by_id(view);
        auto keep = [&](std::string_view id) {
            if (const auto it = listed.find(id); it != listed.end()) {
                it->second.all = false;
            }
        };
        Ids holds;
        for (const Element& e : view.elements) {
            if (e.name.empty() || !e.compartments.empty() || !e.classifiers.empty()
                || !e.tags.empty() || e.style || e.shape || e.on || e.on_relationship
                || held.contains(e.id)) {
                keep(e.id);
            }
            if (e.parent) {
                keep(*e.parent);
                if (!view.is_port(e.id)) {
                    holds.insert(*e.parent);
                }
            }
            if (e.on) {
                keep(*e.on);
            }
            for (const std::string& group : e.member_of) {
                keep(group);
            }
        }
        for (const ResolvedConnector& c : view.connectors) {
            keep(c.relationship.source.element);
            keep(c.relationship.target.element);
        }
        for (const Decoration& d : view.view.decorations) {
            if (d.reference) {
                keep(*d.reference);
            }
            for (const ElementId& id : d.around) {
                keep(id);
            }
            for (const auto* end : { &d.from, &d.to }) {
                if (*end && !(*end)->decoration) {
                    keep((*end)->id);
                }
            }
        }
        // Whether an element draws a compartment's rows, worked out once each.
        std::map<std::pair<std::string_view, std::string_view>, bool> draws;
        auto draws_rows = [&](const Element& e, std::string_view compartment) {
            const auto [it, added] = draws.try_emplace({ e.id, compartment }, false);
            if (!added) {
                return it->second;
            }
            const KindArt* k = kind_of(e);
            if (!k || hidden.contains(e.id)
                || std::ranges::find(k->compartments, compartment, &KindCompartment::name)
                    == k->compartments.end()) {
                return false;
            }
            // In a table it is a row, one line of it.
            const Element* parent = e.parent ? find_element(*e.parent) : nullptr;
            it->second = shows_compartment_lines(e, holds.contains(e.id), view.kinds, art.kinds)
                && (!parent
                    || outline_of(*parent, library_kind(*parent, art.kinds), art.kinds) != "table");
            return it->second;
        };
        for (const Relationship& r : view.relationships) {
            keep(r.source.element);
            const auto target
                = r.target.relationship ? listed.end() : listed.find(r.target.element);
            if (target == listed.end() || !target->second.all) {
                continue;
            }
            Listing& listing = target->second;
            const LineNotation* drawn = line_of(r);
            const Element* source
                = r.source.relationship ? nullptr : find_element(r.source.element);
            listing.all = source && drawn && drawn->row && !r.implied && !r.bidirectional
                && r.member_of.empty() && !shows_own(r, held) && draws_rows(*source, *drawn->row);
            if (listing.all) {
                listing.sources.push_back(source);
            }
        }
        BoxesWithoutRow::Groups groups;
        for (const Group& g : view.groups) {
            groups.emplace(g.id, &g);
        }
        std::erase_if(listed, [&](const auto& entry) {
            const Listing& l = entry.second;
            if (!l.all || l.sources.empty()) {
                return true;
            }
            BoxesWithoutRow boxes(*find_element(entry.first), groups, find_element);
            for (const Element* source : l.sources) {
                boxes.row_in(*source, groups, find_element);
            }
            return !boxes.empty();
        });
        if (listed.empty()) {
            return false;
        }
        std::set<std::pair<std::string, std::string>> seeded; // the compartments in `rows`
        std::set<std::tuple<std::string, std::string, std::string>> rows;
        // The compartment and the name of each row the lines add, by the element it is in: each is
        // changed once, since a change copies it.
        std::map<std::string, std::vector<std::pair<std::string, std::string>>, std::less<>> added;
        view.relationships.erase_if([&](const Relationship& r) {
            if (r.target.relationship || !listed.contains(r.target.element)) {
                return false;
            }
            const std::string& compartment = *line_of(r)->row;
            const Element& source = *find_element(r.source.element);
            std::string name = row_text(find_element(r.target.element)->name);
            // The rows written in the compartment, the first time a line adds to it.
            if (seeded.emplace(source.id, compartment).second) {
                if (const auto* lines = source.compartment_lines(compartment)) {
                    for (const std::string& line : *lines) {
                        rows.emplace(source.id, compartment, row_text(line));
                    }
                }
            }
            if (rows.emplace(source.id, compartment, name).second) {
                added[source.id].emplace_back(compartment, std::move(name));
            }
            return true;
        });
        // A listed element keeps its name for the facts that name it.
        for (const auto& [id, _] : listed) {
            view.named_by_facts.emplace(id, find_element(id)->name);
            view.listed.insert(id);
        }
        for (std::size_t i = 0; i < view.elements.size(); ++i) {
            if (const auto lines = added.find(view.elements[i].id); lines != added.end()) {
                view.elements.update(i, [&](Element& e) {
                    for (auto& [compartment, name] : lines->second) {
                        e.add_compartment_line(compartment, std::move(name));
                    }
                });
            }
        }
        view.elements.erase_if([&](const Element& e) { return listed.contains(e.id); });
        std::erase_if(
            view.shared_ends, [&](const auto& entry) { return listed.contains(entry.first); });
        return true;
    }

    void redraw(ResolvedView& view, const LibraryArt& art);

} // namespace

bool drawn_only(std::string_view id) { return id.starts_with(kDrawn); }

bool notation_redraws(const LibraryArt& art, const std::optional<std::string>& notation)
{
    if (!notation || !art.notations) {
        return false;
    }
    auto drawn = art.notations(*notation);
    return drawn && drawn->redraws;
}

void draw_in_notation(ResolvedView& view, const LibraryArt& art)
{
    // Only a notation the libraries have, and one that draws in these ways, changes these.
    if (notation_redraws(art, view.view.notation)) {
        redraw(view, art);
    }
    draw_names_once(view, art.line_notations);
}

void draw_names_once(ResolvedView& view, const LineNotationResolver& line_notations)
{
    if (view.sequence || !line_notations) { // a scenario's lifelines are drawn as they are
        return;
    }
    struct Named {
        const Relationship* line;
        const std::string* compartment; ///< of its source, where its target's name may be written
    };
    std::vector<Named> named;
    LineNotations line_of(view.kinds, line_notations);
    auto add = [&](const Relationship& r) {
        if (const LineNotation* drawn = line_of(r);
            drawn && drawn->row && !r.source.relationship && !r.target.relationship) {
            named.push_back({ &r, &*drawn->row });
        }
    };
    for (const Relationship& r : view.relationships) {
        add(r);
    }
    for (const ResolvedConnector& c : view.connectors) {
        if (!c.off_page()) {
            add(c.relationship);
        }
    }
    if (named.empty()) {
        return;
    }
    std::unordered_map<std::string_view, std::size_t> at_index;
    at_index.reserve(view.elements.size());
    for (std::size_t i = 0; i < view.elements.size(); ++i) {
        at_index.emplace(view.elements[i].id, i);
    }
    auto find_element = [&](std::string_view id) -> const Element* {
        const auto it = at_index.find(id);
        return it == at_index.end() ? nullptr : &view.elements[it->second];
    };
    DrawnNames drawn;
    for (const Named& n : named) {
        const Element* source = find_element(n.line->source.element);
        // A port's line is the line of the element it is on.
        if (source && source->parent && view.is_port(source->id)) {
            source = find_element(*source->parent);
        }
        if (const Element* target = find_element(n.line->target.element); source && target) {
            drawn.add(*source, *n.compartment, *target);
        }
    }
    for (std::size_t i = 0; i < view.elements.size() && !drawn.empty(); ++i) {
        if (auto kept = drawn.without(view.elements[i])) {
            view.elements.update(i, [&](Element& e) { e.compartments = std::move(*kept); });
        }
    }
}

void DrawnNames::add(const Element& source, std::string_view compartment, const Element& target)
{
    if (target.name.empty() || !source.compartment_lines(compartment)) {
        return;
    }
    names_[source.id][std::string(compartment)].insert(row_text(target.name));
}

std::optional<std::vector<Compartment>> DrawnNames::without(const Element& e) const
{
    const auto names = names_.find(e.id);
    if (names == names_.end()) {
        return std::nullopt;
    }
    // Copied only when a name goes.
    std::optional<std::vector<Compartment>> kept;
    for (std::size_t i = 0; i < e.compartments.size(); ++i) {
        const auto drawn = names->second.find(e.compartments[i].name);
        if (drawn == names->second.end()) {
            continue;
        }
        auto is_drawn = [&](const std::string& line) {
            return line.find('\n') == std::string::npos ? drawn->second.contains(line)
                                                        : drawn->second.contains(row_text(line));
        };
        if (std::ranges::any_of(e.compartments[i].lines, is_drawn)) {
            if (!kept) {
                kept = e.compartments;
            }
            std::erase_if((*kept)[i].lines, is_drawn);
        }
    }
    if (kept) {
        std::erase_if(*kept, [](const Compartment& c) { return c.lines.empty(); });
    }
    return kept;
}

namespace {

    void redraw(ResolvedView& view, const LibraryArt& art)
    {
        // Each library kind's drawing, and each relationship kind's, looked up once.
        std::map<std::string, std::optional<KindArt>, std::less<>> kinds;
        auto kind_of = [&](const Element& e) -> const KindArt* {
            if (!art.kinds || e.kind.find(':') == std::string::npos) {
                return nullptr;
            }
            auto it = kinds.find(e.kind);
            if (it == kinds.end()) {
                it = kinds.emplace(e.kind, art.kinds(e.kind)).first;
            }
            return it->second ? &*it->second : nullptr;
        };
        LineNotations line_of(view.kinds, art.line_notations);
        // Where each element is, rebuilt whenever elements go or come.
        std::map<std::string, std::size_t, std::less<>> at_index;
        auto reindex = [&] {
            at_index.clear();
            for (std::size_t i = 0; i < view.elements.size(); ++i) {
                at_index.emplace(view.elements[i].id, i);
            }
        };
        reindex();
        auto find_element = [&](std::string_view id) -> const Element* {
            auto it = at_index.find(id);
            return it == at_index.end() ? nullptr : &view.elements[it->second];
        };

        // A fact a line gives its target: an identifying line's target is weak.
        for (const Relationship& r : view.relationships) {
            if (const LineNotation* drawn = line_of(r); drawn && !drawn->target_facts.empty()) {
                for (const auto& [fact, target_fact] : drawn->target_facts) {
                    if (fact_holds(r.facts, fact)) {
                        const auto target = r.target.relationship ? at_index.end()
                                                                  : at_index.find(r.target.element);
                        if (target != at_index.end()
                            && !find_fact(view.elements[target->second].facts, target_fact)) {
                            view.elements.update(target->second, [&](Element& e) {
                                e.facts.push_back(
                                    Fact { target_fact, { "true" }, FactValueKind::Word });
                            });
                        }
                    }
                }
            }
        }

        // What the view's kinds and lines draw: the passes below run only for those.
        std::set<std::string, std::less<>> hidden;
        bool any_attached = false;
        bool any_key_area = false;
        for (const Element& e : view.elements) {
            if (const KindArt* k = kind_of(e)) {
                if (k->hidden) {
                    hidden.insert(e.id);
                }
                any_attached = any_attached || k->attached;
                any_key_area = any_key_area || k->key_area.has_value();
            }
        }
        const bool any_nest = std::ranges::any_of(view.relationships, [&](const Relationship& r) {
            const LineNotation* drawn = line_of(r);
            return drawn && drawn->nest;
        });
        // A source drawn inside its target: the line is the nesting.
        // A target with children of its own keeps them as they are drawn (an entity's attribute
        // rows: a table holds rows alone), so its line is drawn instead. So is a line that shows
        // something of its own (a label, classifiers, tags, its own style, an end clause, a style
        // block naming it, a line or a note `on` it) or is in a set something else needs.
        if (any_nest) {
            std::set<std::string, std::less<>> has_children;
            const Ids held = held_by_id(view);
            // A hidden kind's element that something else needs is drawn (below), and then so are
            // the lines in it, so that it is not drawn empty: a category set a note is on.
            std::set<std::string, std::less<>> needed;
            for (const Element& e : view.elements) {
                if (e.parent) {
                    has_children.insert(*e.parent);
                }
                if (e.on && hidden.count(*e.on)) {
                    needed.insert(*e.on);
                }
                for (const std::string& g : e.member_of) {
                    if (hidden.count(g)) {
                        needed.insert(g);
                    }
                }
            }
            for (const Relationship& r : view.relationships) {
                for (const std::string* end : { &r.source.element, &r.target.element }) {
                    if (hidden.count(*end)) {
                        needed.insert(*end);
                    }
                }
            }
            for (const ResolvedConnector& c : view.connectors) {
                for (const std::string* end :
                    { &c.relationship.source.element, &c.relationship.target.element }) {
                    if (hidden.count(*end)) {
                        needed.insert(*end);
                    }
                }
            }
            auto nests = [&](const Relationship& r) {
                const LineNotation* drawn = line_of(r);
                return drawn && drawn->nest && !r.source.relationship && !r.target.relationship;
            };
            auto in_needed = [&](const Relationship& r) {
                return std::ranges::any_of(
                    r.member_of, [&](const std::string& g) { return needed.count(g) > 0; });
            };
            // Which lines nest, worked out on the parents as written and on the subtype lines
            // alone, so the lines' order does not matter. A subtype with more than one line to a
            // supertype, or one in a cycle of subtype lines, has no one box to go in: its lines
            // stay drawn. A set one of whose lines stays drawn (it shows something, or cannot go
            // inside its target) keeps all its lines drawn, so none of its subtypes is shown out of
            // it: worked out again until no other set is reached.
            std::map<std::string, std::vector<std::string>, std::less<>> supertypes; // by subtype
            for (const Relationship& r : view.relationships) {
                if (nests(r)) {
                    supertypes[r.source.element].push_back(r.target.element);
                }
            }
            std::set<std::string, std::less<>> no_one_box;
            for (const auto& [sub, supers] : supertypes) {
                if (supers.size() > 1) {
                    no_one_box.insert(sub);
                    continue;
                }
                // Up every supertype line from here: back at sub is a cycle.
                std::set<std::string_view> seen;
                std::vector<std::string_view> todo(supers.begin(), supers.end());
                while (!todo.empty() && !no_one_box.count(sub)) {
                    const std::string_view at = todo.back();
                    todo.pop_back();
                    if (at == sub) {
                        no_one_box.insert(sub);
                    } else if (const auto up = supertypes.find(at);
                        up != supertypes.end() && seen.insert(at).second) {
                        todo.insert(todo.end(), up->second.begin(), up->second.end());
                    }
                }
            }
            std::map<std::string, std::optional<std::string>, std::less<>>
                written; // parents as written
            for (const Element& e : view.elements) {
                written.emplace(e.id, e.parent);
            }
            std::set<std::string, std::less<>> nested;
            for (bool grew = true; grew;) {
                grew = false;
                nested.clear();
                auto parent_of
                    = written; // as nested so far: a source nests once, never into a descendant
                auto inside_now = [&](const std::string& id, std::string_view ancestor) {
                    std::optional<std::string> at
                        = parent_of.count(id) ? parent_of[id] : std::nullopt;
                    for (std::size_t steps = view.elements.size(); at && steps > 0; --steps) {
                        if (*at == ancestor) {
                            return true;
                        }
                        at = parent_of.count(*at) ? parent_of[*at] : std::nullopt;
                    }
                    return false;
                };
                for (const Relationship& r : view.relationships) {
                    bool kept = !nests(r) || shows_own(r, held) || in_needed(r)
                        || no_one_box.count(r.source.element) > 0;
                    if (!kept) {
                        const std::string& source = r.source.element;
                        const std::string& target = r.target.element;
                        // Only where it can go: a source with no other parent than its target's.
                        // Nesting once and never into a descendant already follow from no_one_box;
                        // the parent_of checks are a backstop for a model read from JSON whose
                        // parents form a cycle.
                        kept = !written.count(source) || !written.count(target) || source == target
                            || written[source] != written[target]
                            || parent_of[source] != written[source] || has_children.count(target)
                            || inside_now(target, source);
                        if (!kept) {
                            parent_of[source] = target;
                            nested.insert(r.id);
                        }
                    }
                    if (kept) {
                        for (const std::string& g : r.member_of) {
                            if (hidden.count(g) && needed.insert(g).second) {
                                grew = true;
                            }
                        }
                    }
                }
            }
            view.relationships.erase_if([&](const Relationship& r) {
                if (!nested.count(r.id)) {
                    return false;
                }
                view.elements.update(at_index.at(r.source.element),
                    [&](Element& e) { e.parent = r.target.element; });
                return true;
            });
        }

        if (list_rows(view, art, hidden, kind_of, line_of, find_element)) {
            reindex();
        }

        // Kinds the notation leaves out: their children go to their parent. One that something
        // drawn still needs (a line or connector ends on it or is in it, an element is in it or on
        // it: a category set whose subtypes were not nested) is drawn, so nothing the view shows is
        // lost.
        auto unhide = [&](const Relationship& r) {
            hidden.erase(r.source.element);
            hidden.erase(r.target.element);
            for (const std::string& g : r.member_of) {
                hidden.erase(g);
            }
        };
        for (const Relationship& r : view.relationships) {
            unhide(r);
        }
        for (const ResolvedConnector& c : view.connectors) {
            unhide(c.relationship);
        }
        for (const Element& e : view.elements) {
            for (const std::string& g : e.member_of) {
                hidden.erase(g);
            }
            if (e.on) {
                hidden.erase(*e.on);
            }
        }
        if (!hidden.empty()) {
            std::map<std::string, std::optional<std::string>, std::less<>> parent_of;
            for (const Element& e : view.elements) {
                parent_of.emplace(e.id, e.parent);
            }
            auto is_hidden = [&](const std::string& id) { return hidden.count(id) > 0; };
            for (std::size_t i = 0; i < view.elements.size(); ++i) {
                const Element& as_is = view.elements[i];
                if (!(as_is.parent && is_hidden(*as_is.parent))
                    && std::ranges::none_of(as_is.member_of, is_hidden)) {
                    continue;
                }
                view.elements.update(i, [&](Element& e) {
                    // Up past every hidden parent (a model read from JSON may have a cycle: at most
                    // as many steps as there are elements).
                    for (std::size_t steps = view.elements.size();
                        e.parent && is_hidden(*e.parent) && steps > 0; --steps) {
                        auto up = parent_of.find(*e.parent);
                        e.parent = up == parent_of.end() ? std::nullopt : up->second;
                    }
                    std::erase_if(e.member_of, is_hidden);
                });
            }
            // A hidden element keeps its name for the facts that name it (a choreography's bands).
            for (const Element& e : view.elements) {
                if (hidden.count(e.id)) {
                    view.named_by_facts.emplace(e.id, e.name);
                }
            }
            view.elements.erase_if([&](const Element& e) { return is_hidden(e.id); });
            reindex();
            std::erase_if(
                view.shared_ends, [&](const auto& entry) { return hidden.count(entry.first) > 0; });
        }

        // An element drawn outside its parent, joined to it: it goes where the nearest of its
        // ancestors drawn inside the parent sits, and a line goes from its parent to it.
        if (any_attached) {
            std::map<std::string, bool, std::less<>> attached;
            std::map<std::string, std::optional<std::string>, std::less<>> parent_of;
            for (const Element& e : view.elements) {
                const KindArt* k = kind_of(e);
                attached.emplace(e.id, k && k->attached);
                parent_of.emplace(e.id, e.parent);
            }
            std::vector<Relationship> joins;
            for (std::size_t i = 0; i < view.elements.size(); ++i) {
                const Element& e = view.elements[i];
                if (!attached[e.id] || !e.parent || !parent_of.count(*e.parent)) {
                    continue;
                }
                const std::string owner = *e.parent;
                // Up to the first ancestor that is not drawn outside its own parent; e goes beside
                // it.
                std::optional<std::string> at = owner;
                for (std::size_t steps = view.elements.size(); at && attached[*at] && steps > 0;
                    --steps) {
                    at = parent_of[*at];
                }
                Relationship join;
                join.id = std::string(kDrawn) + e.id;
                join.source = Endpoint { owner };
                join.target = Endpoint { e.id };
                join.kind = std::string(kDrawn) + "join";
                joins.push_back(std::move(join));
                view.elements.update(
                    i, [&](Element& moved) { moved.parent = at ? parent_of[*at] : std::nullopt; });
            }
            if (!joins.empty()) {
                KindDef join;
                join.name = std::string(kDrawn) + "join";
                join.base = "relationship";
                join.style.set("endArrow", "none");
                view.kinds.push_back(std::move(join));
                view.relationships.append(std::move(joins));
            }
        }

        // A line drawn as a node between its ends: the node, of the library kind the drawing names,
        // carries the label and the line's facts, and a line to each end keeps that end (its
        // multiplicity and role) and the line's kind and facts.
        {
            std::vector<Relationship> halves;
            std::vector<Element> nodes;
            std::map<std::string, std::string, std::less<>> drawn_as; // a line → its node
            std::vector<StyleRule> label_rules; // each node's label look
            // The keys of a line's label's look, which its node draws.
            constexpr std::array kLabelKeys { "fontColor", "fontSize", "fontStyle", "bold",
                "italic", "lineFontStyles", "fontRuns" };
            view.relationships.erase_if([&](const Relationship& r) {
                const LineNotation* drawn = line_of(r);
                if (!drawn || !drawn->node || r.source.relationship || r.target.relationship) {
                    return false;
                }
                const Element* source = find_element(r.source.element);
                const Element* target = find_element(r.target.element);
                if (!source || !target) {
                    return false;
                }
                Element node;
                node.id = std::string(kDrawn) + r.id;
                node.name = r.label.value_or("");
                node.kind = *drawn->node;
                // Beside its ends: in the parent they share.
                if (source->parent == target->parent) {
                    node.parent = source->parent;
                }
                node.facts = r.facts;
                node.classifiers = r.classifiers;
                Relationship to_source = r;
                to_source.id = std::string(kDrawn) + r.id + ":source";
                to_source.target = Endpoint { node.id };
                to_source.target_end = { };
                to_source.label.reset();
                to_source.classifiers.clear();
                Relationship to_target = r;
                to_target.id = std::string(kDrawn) + r.id + ":target";
                to_target.source = Endpoint { node.id };
                to_target.source_end = { };
                to_target.label.reset();
                to_target.classifiers.clear();
                // The node carries the label, so it draws the label's look the line has: its
                // kind's, the style rules' in their usual order, then its own.
                const std::vector<std::string> lineage
                    = r.kind ? kind_lineage(view.kinds, *r.kind) : std::vector<std::string> { };
                Style look = rule_style(view.styles, r,
                    relationship_kind_style(view.kinds, r.kind, art.relationships), lineage);
                if (r.style) {
                    for (const auto& [k, v] : *r.style) {
                        look.set(k, v);
                    }
                }
                // As a rule naming the node, not its own style, which would take draw.io's
                // defaults.
                StyleRule label;
                label.kind = node.id;
                for (const char* key : kLabelKeys) {
                    if (const std::string* v = look.find(key)) {
                        label.style.set(key, *v);
                    }
                }
                if (!label.style.empty()) {
                    label_rules.push_back(std::move(label));
                }
                drawn_as.emplace(r.id, node.id);
                nodes.push_back(std::move(node));
                halves.push_back(std::move(to_source));
                halves.push_back(std::move(to_target));
                return true;
            });
            if (!nodes.empty()) {
                // What ended on such a line ends on its node, and what was attached to it (a note
                // `on` it) is attached to the half towards its source.
                auto moves = [&](const Endpoint& end) {
                    return end.relationship && drawn_as.contains(*end.relationship);
                };
                auto redirect = [&](Relationship& r) {
                    for (Endpoint* end : { &r.source, &r.target }) {
                        if (moves(*end)) {
                            *end = Endpoint { drawn_as.find(*end->relationship)->second };
                        }
                    }
                };
                for (std::size_t i = 0; i < view.relationships.size(); ++i) {
                    if (moves(view.relationships[i].source)
                        || moves(view.relationships[i].target)) {
                        view.relationships.update(i, redirect);
                    }
                }
                for (ResolvedConnector& c : view.connectors) {
                    redirect(c.relationship);
                }
                // A style block naming the line draws both halves.
                std::vector<StyleRule> rules = std::move(label_rules);
                for (const StyleRule& rule : view.styles) {
                    if (rule.target == StyleTarget::Elements && rule.kind
                        && drawn_as.count(*rule.kind)) {
                        for (const char* half : { ":source", ":target" }) {
                            StyleRule copy = rule;
                            copy.kind = std::string(kDrawn) + *rule.kind + half;
                            rules.push_back(std::move(copy));
                        }
                    }
                }
                if (!rules.empty()) {
                    std::vector<StyleRule>& styles = view.styles.edit();
                    styles.insert(styles.end(), std::make_move_iterator(rules.begin()),
                        std::make_move_iterator(rules.end()));
                }
                for (std::size_t i = 0; i < view.elements.size(); ++i) {
                    const std::optional<RelationshipId>& on = view.elements[i].on_relationship;
                    if (on && drawn_as.count(*on)) {
                        view.elements.update(i, [](Element& e) {
                            e.on_relationship
                                = std::string(kDrawn) + *e.on_relationship + ":source";
                        });
                    }
                }
                view.elements.append(std::move(nodes));
                view.relationships.append(std::move(halves));
                reindex();
            }
        }

        // A table's key area: the rows stating its fact come first, in their order, then the
        // others.
        if (any_key_area) {
            std::map<std::string, std::vector<std::size_t>, std::less<>> rows_of;
            for (std::size_t i = 0; i < view.elements.size(); ++i) {
                if (view.elements[i].parent) {
                    rows_of[*view.elements[i].parent].push_back(i);
                }
            }
            // Each table's fact first, before any row moves (a table may be another's row).
            std::vector<std::pair<const std::vector<std::size_t>*, std::string>> areas;
            for (const auto& [table_id, slots] : rows_of) {
                if (const Element* table = find_element(table_id)) {
                    if (const KindArt* k = kind_of(*table); k && k->key_area) {
                        areas.emplace_back(&slots, *k->key_area);
                    }
                }
            }
            for (const auto& [slots, fact] : areas) {
                std::vector<SharedItems<Element>::Ptr> rows;
                rows.reserve(slots->size());
                for (std::size_t i : *slots) {
                    rows.push_back(view.elements.shared(i));
                }
                std::stable_partition(
                    rows.begin(), rows.end(), [&](const SharedItems<Element>::Ptr& row) {
                        return fact_holds(row->facts, fact);
                    });
                for (std::size_t n = 0; n < slots->size(); ++n) {
                    view.elements.set((*slots)[n], std::move(rows[n]));
                }
            }
        }
    }

} // namespace

} // namespace dd

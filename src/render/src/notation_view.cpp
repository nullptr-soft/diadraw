// What a view's notation changes about which elements and lines it draws (draw_in_notation): a
// line drawn as a node between its ends (Chen's diamond), an element drawn outside its parent and
// joined to it (Chen's attribute ovals), a source drawn inside its target (Barker's subtypes), a
// kind left out, the rows of a table's key area first, and a fact a line gives its target (an
// identifying line's weak entity).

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
#include <utility>
#include <vector>

#include "diadraw/render/svg.hpp"

namespace dd {

namespace {

    /// The prefix of the names this pass gives what it adds: no id or kind a document writes starts
    /// with it.
    constexpr std::string_view kDrawn = "~";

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
    // Only a notation the libraries have, and one that draws in these ways, changes anything.
    if (!notation_redraws(art, view.view.notation)) {
        return;
    }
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
    std::map<std::string, std::optional<LineNotation>, std::less<>> lines;
    auto line_of = [&](const Relationship& r) -> const LineNotation* {
        if (!r.kind || !art.line_notations) {
            return nullptr;
        }
        auto it = lines.find(*r.kind);
        if (it == lines.end()) {
            it = lines.emplace(*r.kind, kind_line_notation(view.kinds, *r.kind, art.line_notations))
                     .first;
        }
        return it->second ? &*it->second : nullptr;
    };
    // Where each element is, rebuilt whenever elements go or come.
    std::map<std::string, std::size_t, std::less<>> at_index;
    auto reindex = [&] {
        at_index.clear();
        for (std::size_t i = 0; i < view.elements.size(); ++i) {
            at_index.emplace(view.elements[i].id, i);
        }
    };
    reindex();
    auto find_element = [&](std::string_view id) -> Element* {
        auto it = at_index.find(id);
        return it == at_index.end() ? nullptr : &view.elements[it->second];
    };

    // A fact a line gives its target: an identifying line's target is weak.
    for (const Relationship& r : view.relationships) {
        if (const LineNotation* drawn = line_of(r); drawn && !drawn->target_facts.empty()) {
            for (const auto& [fact, target_fact] : drawn->target_facts) {
                if (fact_holds(r.facts, fact)) {
                    if (Element* target
                        = r.target.relationship ? nullptr : find_element(r.target.element);
                        target && !find_fact(target->facts, target_fact)) {
                        target->facts.push_back(
                            Fact { target_fact, { "true" }, FactValueKind::Word });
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
    // A target with children of its own keeps them as they are drawn (an entity's attribute rows:
    // a table holds rows alone), so its line is drawn instead. So is a line that shows something
    // of its own (a label, classifiers, tags, its own style, an end clause, a style block naming
    // it, a line or a note `on` it) or is in a set something else needs.
    if (any_nest) {
        std::set<std::string, std::less<>> has_children;
        std::set<std::string, std::less<>> held;
        // A hidden kind's element that something else needs is drawn (below), and then so are the
        // lines in it, so that it is not drawn empty: a category set a note is on.
        std::set<std::string, std::less<>> needed;
        for (const Element& e : view.elements) {
            if (e.parent) {
                has_children.insert(*e.parent);
            }
            if (e.on_relationship) {
                held.insert(*e.on_relationship);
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
        auto nests = [&](const Relationship& r) {
            const LineNotation* drawn = line_of(r);
            return drawn && drawn->nest && !r.source.relationship && !r.target.relationship;
        };
        auto shows_own = [&](const Relationship& r) {
            return (r.label && !r.label->empty()) || !r.classifiers.empty() || !r.tags.empty()
                || r.style || !r.source_end.empty() || !r.target_end.empty()
                || held.count(r.id) > 0;
        };
        auto in_needed = [&](const Relationship& r) {
            return std::ranges::any_of(
                r.member_of, [&](const std::string& g) { return needed.count(g) > 0; });
        };
        // Which lines nest, worked out on the parents as written and on the subtype lines alone, so
        // the lines' order does not matter. A subtype with more than one line to a supertype, or
        // one in a cycle of subtype lines, has no one box to go in: its lines stay drawn. A set one
        // of whose lines stays drawn (it shows something, or cannot go inside its target) keeps all
        // its lines drawn, so none of its subtypes is shown out of it: worked out again until no
        // other set is reached.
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
                std::optional<std::string> at = parent_of.count(id) ? parent_of[id] : std::nullopt;
                for (std::size_t steps = view.elements.size(); at && steps > 0; --steps) {
                    if (*at == ancestor) {
                        return true;
                    }
                    at = parent_of.count(*at) ? parent_of[*at] : std::nullopt;
                }
                return false;
            };
            for (const Relationship& r : view.relationships) {
                bool kept = !nests(r) || shows_own(r) || in_needed(r)
                    || no_one_box.count(r.source.element) > 0;
                if (!kept) {
                    const std::string& source = r.source.element;
                    const std::string& target = r.target.element;
                    // Only where it can go: a source with no other parent than its target's.
                    // Nesting once and never into a descendant already follow from no_one_box; the
                    // parent_of checks are a backstop for a model read from JSON whose parents form
                    // a cycle.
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
        std::erase_if(view.relationships, [&](const Relationship& r) {
            if (!nested.count(r.id)) {
                return false;
            }
            find_element(r.source.element)->parent = r.target.element;
            return true;
        });
    }

    // Kinds the notation leaves out: their children go to their parent. One that something drawn
    // still needs (a line or connector ends on it or is in it, an element is in it or on it: a
    // category set whose subtypes were not nested) is drawn, so nothing the view shows is lost.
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
        for (Element& e : view.elements) {
            // Up past every hidden parent (a model read from JSON may have a cycle: at most as many
            // steps as there are elements).
            for (std::size_t steps = view.elements.size();
                e.parent && hidden.count(*e.parent) && steps > 0; --steps) {
                auto up = parent_of.find(*e.parent);
                e.parent = up == parent_of.end() ? std::nullopt : up->second;
            }
            std::erase_if(e.member_of, [&](const std::string& g) { return hidden.count(g) > 0; });
        }
        // A hidden element keeps its name for the facts that name it (a choreography's bands).
        for (const Element& e : view.elements) {
            if (hidden.count(e.id)) {
                view.named_by_facts.emplace(e.id, e.name);
            }
        }
        std::erase_if(view.elements, [&](const Element& e) { return hidden.count(e.id) > 0; });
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
        for (Element& e : view.elements) {
            if (!attached[e.id] || !e.parent || !parent_of.count(*e.parent)) {
                continue;
            }
            const std::string owner = *e.parent;
            // Up to the first ancestor that is not drawn outside its own parent; e goes beside it.
            std::optional<std::string> at = owner;
            for (std::size_t steps = view.elements.size(); at && attached[*at] && steps > 0;
                --steps) {
                at = parent_of[*at];
            }
            e.parent = at ? parent_of[*at] : std::nullopt;
            Relationship join;
            join.id = std::string(kDrawn) + e.id;
            join.source = Endpoint { owner };
            join.target = Endpoint { e.id };
            join.kind = std::string(kDrawn) + "join";
            joins.push_back(std::move(join));
        }
        if (!joins.empty()) {
            KindDef join;
            join.name = std::string(kDrawn) + "join";
            join.base = "relationship";
            join.style.set("endArrow", "none");
            view.kinds.push_back(std::move(join));
            view.relationships.insert(view.relationships.end(),
                std::make_move_iterator(joins.begin()), std::make_move_iterator(joins.end()));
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
        constexpr std::array kLabelKeys { "fontColor", "fontSize", "fontStyle", "bold", "italic",
            "lineFontStyles", "fontRuns" };
        std::erase_if(view.relationships, [&](const Relationship& r) {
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
            // The node carries the label, so it draws the label's look the line has: its kind's,
            // the style rules' in their usual order, then its own.
            const std::vector<std::string> lineage
                = r.kind ? kind_lineage(view.kinds, *r.kind) : std::vector<std::string> { };
            Style look = rule_style(view.styles, r,
                relationship_kind_style(view.kinds, r.kind, art.relationships), lineage);
            if (r.style) {
                for (const auto& [k, v] : *r.style) {
                    look.set(k, v);
                }
            }
            // As a rule naming the node, not its own style, which would take draw.io's defaults.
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
            // What ended on such a line ends on its node, and what was attached to it (a note `on`
            // it) is attached to the half towards its source.
            auto redirect = [&](Endpoint& end) {
                if (!end.relationship) {
                    return;
                }
                if (auto it = drawn_as.find(*end.relationship); it != drawn_as.end()) {
                    end = Endpoint { it->second };
                }
            };
            for (Relationship& r : view.relationships) {
                redirect(r.source);
                redirect(r.target);
            }
            for (ResolvedConnector& c : view.connectors) {
                redirect(c.relationship.source);
                redirect(c.relationship.target);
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
            view.styles.insert(view.styles.end(), std::make_move_iterator(rules.begin()),
                std::make_move_iterator(rules.end()));
            for (Element& e : view.elements) {
                if (e.on_relationship && drawn_as.count(*e.on_relationship)) {
                    e.on_relationship = std::string(kDrawn) + *e.on_relationship + ":source";
                }
            }
            view.elements.insert(view.elements.end(), std::make_move_iterator(nodes.begin()),
                std::make_move_iterator(nodes.end()));
            view.relationships.insert(view.relationships.end(),
                std::make_move_iterator(halves.begin()), std::make_move_iterator(halves.end()));
            reindex();
        }
    }

    // A table's key area: the rows stating its fact come first, in their order, then the others.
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
            std::vector<Element> rows;
            rows.reserve(slots->size());
            for (std::size_t i : *slots) {
                rows.push_back(std::move(view.elements[i]));
            }
            std::stable_partition(rows.begin(), rows.end(),
                [&](const Element& row) { return fact_holds(row.facts, fact); });
            for (std::size_t n = 0; n < slots->size(); ++n) {
                view.elements[(*slots)[n]] = std::move(rows[n]);
            }
        }
    }
}

} // namespace dd

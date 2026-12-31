// The lowering of a text (lowering.hpp), phase by phase. Views: `view` blocks, their members,
// hints, decorations and routes, and the checks across views.

#include "lowering.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/dsl/names.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/views_dynamic.hpp"

namespace dd::dsl::lowering {

namespace {

    constexpr const char* kNoSize = "A size must be wider and taller than 0";

} // namespace

/// A view: what it is of, its selectors, layout, hints and decorations. It is checked against the
/// whole model, so views come last.
void Lowering::view_block(const Node& node)
{
    const Node* name_node = node.child(NodeType::Name);
    const Node* body = node.child(NodeType::ViewBody);
    if (!name_node || !body) {
        return;
    }
    std::string id(text(*name_node));
    std::optional<ElementId> scope_id;
    const Scenario* scenario = nullptr;
    if (const Node* scope_node = node.child(NodeType::QualifiedName)) {
        // `view … of login`: a scenario's view, else a view of an element's children.
        if (!model().scenarios.empty()) {
            if (auto path = qualified(scope_node); path && !library_spelled(*scope_node)) {
                // `of .shop.buy` is read from the top level, as `of` always is.
                if (is_root_anchored(*path)) {
                    path->erase(path->begin());
                }
                scenario = model().scenarios.find(join(*path, "."));
            }
        }
        if (scenario) {
            // Its path names the elements it is declared in, so renaming one rewrites it.
            referenced(*scope_node, Endpoint { scenario->id });
        } else {
            scope_id = resolve_element(*scope_node, { });
            if (!scope_id) {
                return;
            }
        }
    }
    std::vector<std::string> scope;
    if (scope_id) {
        scope = split_dots(*scope_id);
    }

    View view;
    view.id = id;
    view.scope = scope_id;
    if (scenario) {
        view.scenario = scenario->id;
    }
    view.layout.algorithm = view.default_algorithm();
    view.include.clear();
    ViewSource src;
    bool saw_include = false;
    // Whether the `layout`, `theme` and `notation` that count are ones lowering knows: a later
    // unknown one does not replace a known one.
    bool layout_known = false;
    bool theme_known = false;
    bool notation_known = false;
    const Node* theme_clause = nullptr; // the view's `theme` and `notation` that count
    const Node* notation_clause = nullptr;
    HintsSaid said_once; // see check_repeated_hint
    const Node* autonumber = nullptr;
    std::vector<std::pair<std::size_t, const Node*>> arrows; // each by its index in decorations
    std::vector<const Node*> written_arrows; // those and the ones already left out

    for (const auto& item : body->children) {
        switch (item.type) {
        case NodeType::Include:
        case NodeType::Exclude: {
            bool include = item.type == NodeType::Include;
            if (include) {
                saw_include = true;
            }
            auto& into = include ? view.include : view.exclude;
            const Node* stray = stray_statement_in(item);
            for (const auto& s : item.children) {
                if (s.type == NodeType::Keyword) {
                    continue;
                }
                // `include api layout layered`: a second statement on the list's line, whose words
                // the list takes as names. One error says so, for the rest of the line.
                if (&s == stray) {
                    report(Severity::Error, { s.from, item.to },
                        "Unknown element \"" + std::string(text(s))
                            + "\"; a line holds one statement: start " + std::string(text(s))
                            + " on a line of its own");
                    break;
                }
                std::optional<std::string> selector;
                if (s.type == NodeType::Wildcard) {
                    selector = "*";
                    if (text(s) == kNeighboursSelector) {
                        if (include) {
                            selector = std::string(kNeighboursSelector);
                        } else {
                            report(Severity::Warning, span(s),
                                "`exclude **` is `exclude *`: the neighbours are only brought in "
                                "by `include **`");
                        }
                    }
                } else if (s.type == NodeType::QualifiedName) {
                    selector = element_or_kind(s, scope);
                } else if (s.type == NodeType::ViewSelector) {
                    selector = kind_selector(s, scope, include ? "include" : "exclude");
                }
                if (!selector) {
                    continue;
                }
                into.push_back(*selector);
                src.selectors.push_back({ include, *selector, span(s), span(item) });
            }
            break;
        }
        case NodeType::LayoutStmt: {
            if (item.child(NodeType::QualifiedName)) {
                if (auto h = container_layout(item, scope)) {
                    check_repeated_hint(*h, item, said_once);
                    view.hints.push_back(std::move(*h));
                    src.hints.push_back(span(item));
                }
                break;
            }
            // Written twice, the last `layout` wins, unless its algorithm is unknown and the one
            // above is known: the last valid one wins, as for every clause that holds one value.
            // `layout direction right` names no algorithm: the view's default.
            LayoutOptions layout;
            layout.algorithm = view.default_algorithm();
            bool known = true;
            if (const Node* algorithm = item.child(NodeType::Algorithm)) {
                const std::string word(text(*algorithm));
                known = is_layout_algorithm(word);
                const bool cut_short = word == "direction" || word == "spacing";
                if (cut_short) {
                    // `layout direction` or `layout spacing` cut short: the parser reads the word
                    // as an algorithm until its value is there (syntax.cpp). It sets nothing.
                    report(Severity::Error, span(*algorithm),
                        word == "direction"
                            ? "Say which way after `direction`: right, left, down or up"
                            : "Say how much room after `spacing`, as `spacing 60`");
                } else {
                    layout.algorithm = word;
                }
                if (!known && !cut_short) {
                    std::string names;
                    for (std::string_view a : kLayoutAlgorithms) {
                        names += (names.empty() ? "" : ", ") + std::string(a);
                    }
                    // Any other name runs the layered engine (resolve_view), in a scenario's view
                    // too, so the message names it.
                    report(Severity::Warning, span(*algorithm),
                        "Unknown layout \"" + word + "\"; "
                            + (direction_named(word)
                                    ? std::string(
                                          "a direction follows the word direction, as `layout ")
                                        + (view.scenario ? "layered " : "") + "direction " + word
                                        + "`; "
                                    : std::string())
                            + "using "
                            + (layout_known ? "the `layout` above" : std::string("layered"))
                            + " (known: " + names + ")");
                }
            }
            if (src.layout) {
                report(Severity::Warning, span(item),
                    known || !layout_known
                        ? "The view's layout is already set; the last `layout` wins"
                        : "The view's layout is already set above; remove one");
            }
            const Node* direction = nullptr;
            const Node* spacing = nullptr;
            for (const auto& opt : item.children) {
                const Node** said = opt.type == NodeType::DirectionOption ? &direction
                    : opt.type == NodeType::SpacingOption                 ? &spacing
                                                                          : nullptr;
                if (!said) {
                    continue;
                }
                if (*said) {
                    report(Severity::Warning, span(opt),
                        "`" + std::string(text(*opt.first_child()))
                            + "` is already set here; the last one wins");
                }
                *said = &opt;
            }
            if (direction) {
                if (const Node* dir = direction->child(NodeType::Direction)) {
                    const auto d = direction_named(text(*dir));
                    if (!d) {
                        // Read only in a `layout` without an algorithm (syntax.cpp).
                        report(Severity::Error, span(*dir),
                            "Unknown direction \"" + std::string(text(*dir))
                                + "\"; write right, left, down or up");
                    }
                    layout.direction = d.value_or(Direction::Down);
                }
            }
            if (spacing) {
                if (const Node* n = spacing->child(NodeType::Number)) {
                    layout.spacing = to_number(text(*n));
                }
            }
            // The sequence engine reads neither: the messages run down, a step apart.
            if (layout.algorithm == "sequence") {
                const std::string boxes = view.scenario
                    ? "; `layout layered` draws the scenario on the boxes"
                    : std::string();
                // `direction down` is the sequence's own way: a written default says nothing.
                if (direction && layout.direction != Direction::Down) {
                    report(Severity::Warning, span(*direction),
                        "A sequence has no direction: its messages always run down" + boxes);
                }
                if (spacing) {
                    report(Severity::Warning, span(*spacing),
                        "A sequence takes no `spacing`: its lifelines and messages are spaced "
                        "by their labels"
                            + boxes);
                }
            }
            if (known || !layout_known) {
                if (src.layout) {
                    src.spare_layouts.push_back(*src.layout);
                }
                view.layout = std::move(layout);
                src.layout = span(item);
                layout_known = known;
            } else {
                src.spare_layouts.push_back(span(item));
            }
            break;
        }
        case NodeType::ThemeDecl: {
            bool known = false;
            if (auto name = theme_name(item, known)) {
                const bool wins = known || !theme_known;
                if (src.theme) {
                    report(Severity::Warning, span(item),
                        wins ? "The view's theme is already set; the last `theme` wins"
                             : "The view's theme is already set above; remove one");
                }
                if (wins && theme_clause) {
                    report_not_in_library(*theme_clause, "theme", "themes"); // replaced
                }
                if (!wins) {
                    report_not_in_library(item, "theme", "themes");
                    break;
                }
                theme_clause = &item;
                view.theme = std::move(name);
                src.theme = span(item);
                theme_known = known;
            }
            break;
        }
        case NodeType::NotationDecl: {
            bool known = false;
            if (auto name = notation_name(item, known)) {
                const bool wins = known || !notation_known;
                if (src.notation) {
                    report(Severity::Warning, span(item),
                        wins ? "The view's notation is already set; the last `notation` wins"
                             : "The view's notation is already set above; remove one");
                }
                if (wins && notation_clause) {
                    report_not_in_library(*notation_clause, "notation", "notations"); // replaced
                }
                if (!wins) {
                    report_not_in_library(item, "notation", "notations");
                    break;
                }
                notation_clause = &item;
                view.notation = std::move(name);
                src.notation = span(item);
                notation_known = known;
            }
            break;
        }
        case NodeType::Autonumber:
            if (autonumber) {
                report(
                    Severity::Warning, span(item), "`autonumber` is already set here; remove one");
            }
            autonumber = &item;
            src.autonumber.push_back(span(item));
            break;
        case NodeType::ViewNote:
        case NodeType::ViewText:
        case NodeType::ViewBox:
        case NodeType::ViewLegend: {
            if (auto d = decoration(item, scope)) {
                if (d->name) {
                    if (decoration_named(view, *d->name)) {
                        report(Severity::Error, span(*item.child(NodeType::Name)),
                            "Duplicate decoration \"" + *d->name + "\" in view \"" + id + "\"");
                        break;
                    }
                }
                view.decorations.push_back(std::move(*d));
                src.decorations.push_back(span(item));
                src.decoration_parts.push_back(decoration_source(item));
            }
            break;
        }
        case NodeType::ViewArrow: {
            // Its ends may name decorations written below it, so they are read once the view's
            // decorations all are (below).
            written_arrows.push_back(&item);
            Decoration d = view_arrow(item);
            if (d.name && decoration_named(view, *d.name)) {
                report(Severity::Error, span(*item.child(NodeType::Name)),
                    "Duplicate decoration \"" + *d.name + "\" in view \"" + id + "\"");
                break;
            }
            if (d.name) {
                named_after_element(item, d, scope);
            }
            arrows.emplace_back(view.decorations.size(), &item);
            view.decorations.push_back(std::move(d));
            src.decorations.push_back(span(item));
            src.decoration_parts.push_back(decoration_source(item));
            break;
        }
        case NodeType::Connector: {
            const Node* label = item.child(NodeType::String);
            if (!label) {
                break;
            }
            std::string text_label = unquote(text(*label));
            std::optional<RouteSource> line_ref;
            auto rel = route_target(item, scope, line_ref, "connector " + quote(text_label));
            if (!rel) {
                break;
            }
            if (text_label.empty()) {
                report(Severity::Warning, span(*label),
                    "A line's connectors are matched by their label; write one, such as \"A\"");
            }
            for (const auto& h : view.hints) {
                if (const auto* other = std::get_if<ConnectorHint>(&h);
                    other && other->relationship == *rel) {
                    report(Severity::Warning, span(item),
                        "This line already has a connector in the view; the last one wins");
                    break;
                }
            }
            if (line_ref) {
                src.routes.emplace(view.hints.size(), *line_ref);
            }
            connector_labels_[view.hints.size()] = span(*label);
            view.hints.emplace_back(ConnectorHint { *rel, std::move(text_label) });
            src.hints.push_back(span(item));
            break;
        }
        case NodeType::Pin:
        case NodeType::Align:
        case NodeType::Order:
        case NodeType::Route:
        case NodeType::Resize:
        case NodeType::Rotate: {
            std::optional<RouteSource> route_ref;
            if (auto h = hint(item, scope, route_ref)) {
                check_repeated_hint(*h, item, said_once);
                if (route_ref) {
                    src.routes.emplace(view.hints.size(), *route_ref);
                }
                view.hints.push_back(std::move(*h));
                src.hints.push_back(span(item));
            }
            break;
        }
        default:
            break;
        }
    }
    // An arrow that cannot be drawn is left out, in one pass over the lists.
    if (!written_arrows.empty()) {
        // The view's decorations by name, the first of each, for the ends to name (an arrow is
        // never an end; arrow_end says so when one is named). The names point into the view's
        // list, which does not change while the ends are read.
        decoration_names_.clear();
        for (std::size_t i = 0; i < view.decorations.size(); ++i) {
            const auto& d = view.decorations[i];
            if (d.name && d.kind != DecorationKind::Arrow) {
                decoration_names_.try_emplace(*d.name, i);
            }
        }
        std::vector<bool> keep(view.decorations.size(), true);
        bool gone = false;
        for (const auto& [index, item] : arrows) {
            if (!arrow_ends(*item, view.decorations[index], view, scope)) {
                keep[index] = false;
                gone = true;
            }
        }
        // The arrows the view has, in the order they are written: the others have an error.
        std::size_t next = 0;
        for (const Node* item : written_arrows) {
            const bool read = next < arrows.size() && arrows[next].second == item;
            const bool drawn = read && keep[arrows[next].first];
            next += read ? 1 : 0;
            if (const Node* name = drawn ? nullptr : item->child(NodeType::Name)) {
                src.names_in_errors.emplace_back(text(*name));
            }
            for (const Node& end : item->children) {
                if (end.type != NodeType::QualifiedName) {
                    continue;
                }
                if (decoration_names_.contains(text(end))) {
                    src.decoration_ends.push_back(span(end));
                } else if (!drawn) {
                    // The last part of a dotted one: `.note1` is an error that says `note1`.
                    const std::string_view written = text(end);
                    src.names_in_errors.emplace_back(written.substr(written.rfind('.') + 1));
                }
            }
        }
        decoration_names_.clear();
        if (gone) {
            auto kept = [&](auto& list) {
                std::size_t i = 0;
                std::erase_if(list, [&](const auto&) { return !keep[i++]; });
            };
            kept(view.decorations);
            kept(src.decorations);
            kept(src.decoration_parts);
        }
    }
    check_arrows_said(view, src);
    // A view without `include` draws everything in scope, a scenario's every participant.
    if (!saw_include && !scenario) {
        view.include = { "*" };
    }
    if (autonumber) {
        if (scenario) {
            view.autonumber = true;
        } else {
            report(Severity::Warning, span(*autonumber),
                "`autonumber` numbers the messages of a scenario's view only");
        }
    }
    std::optional<Span> on_boxes; // where the view names the scenario it draws on the boxes
    if (scenario) {
        // A scenario's view with no algorithm is a sequence diagram (View::default_algorithm);
        // with a box layout it draws the messages as numbered lines between the participants'
        // boxes, always numbered.
        const Node* of = node.child(NodeType::QualifiedName);
        if (view.layout.algorithm == "sequence") {
            check_sequence_lists(view, *scenario, src, *of);
        } else {
            if (autonumber) {
                report(Severity::Warning, span(*autonumber),
                    "`autonumber` numbers a sequence's messages; a box layout always numbers them");
            }
            on_boxes = span(*of);
        }
    }
    if (scope_id) {
        check_scope_has_children(view, *node.child(NodeType::QualifiedName));
    }
    check_idle_selectors(view, src);
    check_covered_includes(view, src);
    if (!on_boxes) {
        check_routes_of_connectors(view, src);
    }
    if (apply(op::AddView { std::move(view) }, span(*name_node))) {
        src.decl = span(node);
        src.name = span(*name_node);
        src.body = span(*body);
        if (on_boxes) {
            check_scenario_on_boxes(id, src, *on_boxes);
        } else {
            check_connectors_drawn(id, src);
        }
        check_arrows_drawn(id, src);
        check_container_layouts(id, src);
        check_hint_selectors(id, src);
        result_.source_map.views[id] = std::move(src);
    }
    connector_labels_.clear();
    view_members_.reset();
}

/// What the view being lowered draws, worked out once.
const ViewMembers& Lowering::view_members(const View& view)
{
    if (!view_members_) {
        view_members_ = ViewResolver(model(), view, builtin_kind_bases()).members();
    }
    return *view_members_;
}

void Lowering::check_repeated_hint(const LayoutHint& hint, const Node& item, HintsSaid& said)
{
    // `pin a first` then `pin a last`: one end of the flow for each element, the later one.
    if (const auto* end = std::get_if<PinEndHint>(&hint)) {
        const bool first = end->end == FlowEnd::First;
        const std::string_view word = first ? "first" : "last";
        for (std::size_t k = 0; k < end->elements.size(); ++k) {
            const std::string& id = end->elements[k];
            if (parse_kind_selector(id)) {
                continue; // what it picks is known once the model is read (check_hint_selectors)
            }
            const auto before = end->elements.begin() + static_cast<std::ptrdiff_t>(k);
            if (std::find(end->elements.begin(), before, id) != before) {
                report(Severity::Warning, span(item), "\"" + id + "\" is named twice; remove one");
                continue;
            }
            // `said` keeps the end the latest line pinned each element to.
            const bool was_first = said.erase({ kSaidPinnedFirst, id }) > 0;
            const bool was_last = said.erase({ kSaidPinnedLast, id }) > 0;
            if (was_first || was_last) {
                report(Severity::Warning, span(item),
                    "The view already pins \"" + id + "\" " + (was_first ? "first" : "last")
                        + "; this `" + std::string(word) + "` wins");
            }
            said.emplace(first ? kSaidPinnedFirst : kSaidPinnedLast, id);
        }
        return;
    }
    if (const auto* route = std::get_if<RouteHint>(&hint)) {
        if (!said.emplace(hint.index(), route->relationship).second) {
            report(Severity::Warning, span(item),
                "This line already has a route in the view; the last one wins");
        }
        return;
    }
    const std::string* target = std::visit(
        [](const auto& h) -> const std::string* {
            using H = std::decay_t<decltype(h)>;
            if constexpr (std::is_same_v<H, PinAtHint> || std::is_same_v<H, SizeHint>
                || std::is_same_v<H, RotateHint> || std::is_same_v<H, DirectionHint>) {
                return &h.element;
            } else {
                return nullptr;
            }
        },
        hint);
    if (!target) {
        return;
    }
    const bool pin = std::holds_alternative<PinAtHint>(hint);
    const bool repeated = !said.emplace(hint.index(), *target).second;
    // Sized by the other spelling too. Which one is drawn depends on the layout, not on the order:
    // a fixed layout draws the pin's size, the others the `size`.
    const bool by_pin = pin && std::get<PinAtHint>(hint).width.has_value();
    const bool by_size = std::holds_alternative<SizeHint>(hint);
    bool both = false; // the first of its spelling to size an element the other spelling sizes
    if (by_pin || by_size) {
        both = said.emplace(by_pin ? kSaidSizedByPin : kSaidSizedBySize, *target).second
            && said.contains({ by_pin ? kSaidSizedBySize : kSaidSizedByPin, *target });
    }
    // One message a clause, the more telling one.
    if (both) {
        report(Severity::Warning, span(item),
            "The view already sizes \"" + *target + "\" with `"
                + (by_pin ? "size" : "pin … at … size")
                + "`: a fixed layout draws the `pin … at … size`, the others the `size`; keep one");
    } else if (repeated) {
        report(Severity::Warning, span(item),
            "The view already has a `" + std::string(text(*item.first_child()))
                + (pin ? " … at" : "") + "` for \"" + *target + "\"; the last one wins");
    }
}

void Lowering::check_scenario_on_boxes(
    const std::string& view_id, const ViewSource& src, const Span& at)
{
    const View* view = model().views.find(view_id);
    const Scenario* scenario
        = view && view->scenario ? model().scenarios.find(*view->scenario) : nullptr;
    if (!scenario) {
        return;
    }
    for (std::size_t i = 0; i < view->hints.size() && i < src.hints.size(); ++i) {
        const bool connector = std::holds_alternative<ConnectorHint>(view->hints[i]);
        if (connector || std::holds_alternative<RouteHint>(view->hints[i])) {
            report(Severity::Warning, src.hints[i],
                std::string("A scenario drawn on the boxes draws its messages, not lines, so this ")
                    + (connector ? "connector" : "route") + " draws nothing");
        }
    }
    const ScenarioLines drawn = scenario_message_lines(
        model(), ViewResolver(model(), *view, builtin_kind_bases()).members(), *scenario);
    for (const auto& u : drawn.undrawn) {
        report(Severity::Warning, at,
            "Message " + u.number
                + (u.message->label ? " " + quote(*u.message->label) : std::string()) + " (from "
                + u.message->from + " to " + u.message->to
                + ") has no line: the view draws neither \"" + u.end + "\" nor anything round it");
    }
}

void Lowering::check_routes_of_connectors(const View& view, const ViewSource& src)
{
    std::vector<const RelationshipId*> cut;
    for (const auto& h : view.hints) {
        if (const auto* c = std::get_if<ConnectorHint>(&h)) {
            // A line that ends on a line is drawn whole (check_connectors_drawn), so its route
            // counts.
            const Relationship* line = model().relationships.find(c->relationship);
            if (!line || line->source.relationship || line->target.relationship) {
                continue;
            }
            cut.push_back(&c->relationship);
        }
    }
    if (cut.empty()) {
        return;
    }
    for (std::size_t i = 0; i < view.hints.size() && i < src.hints.size(); ++i) {
        if (const auto* r = std::get_if<RouteHint>(&view.hints[i]); r
            && std::any_of(cut.begin(), cut.end(),
                [&](const RelationshipId* c) { return *c == r->relationship; })) {
            report(Severity::Warning, src.hints[i],
                "The view draws this line as connectors, so its route is not used");
        }
    }
}

void Lowering::check_arrows_said(const View& view, const ViewSource& src)
{
    const auto& ds = view.decorations;
    if (std::none_of(ds.begin(), ds.end(),
            [](const Decoration& d) { return d.kind == DecorationKind::Arrow; })) {
        return;
    }
    // The decorations by name (the first of each), and the arrows' ends said so far.
    std::unordered_map<std::string_view, const Decoration*> named;
    for (const auto& d : ds) {
        if (d.name) {
            named.try_emplace(*d.name, &d);
        }
    }
    auto named_as = [&](const std::string& name) {
        auto it = named.find(name);
        return it != named.end() ? it->second : nullptr;
    };
    std::set<std::pair<std::pair<std::string_view, bool>, std::pair<std::string_view, bool>>> said;
    auto key = [](const DecorationEnd& e) {
        return std::pair<std::string_view, bool>(e.id, e.decoration);
    };
    for (std::size_t i = 0; i < ds.size() && i < src.decorations.size(); ++i) {
        const Decoration& d = ds[i];
        if (d.kind != DecorationKind::Arrow || !d.from || !d.to) {
            continue;
        }
        const bool again = !said.emplace(key(*d.from), key(*d.to)).second;
        if (again) {
            report(Severity::Warning, src.decorations[i],
                "The same arrow is written above, so this one draws over it");
            continue;
        }
        if (said.contains({ key(*d.to), key(*d.from) })) {
            report(Severity::Warning, src.decorations[i],
                "The arrow the other way is written above, so this one draws over it: for a head "
                "at each end, give that one { startArrow classic }");
            continue;
        }
        // A note placed beside an element draws its dashed line to it already.
        using Ends = std::pair<const DecorationEnd*, const DecorationEnd*>;
        for (const auto& [note, element] :
            { Ends { &*d.from, &*d.to }, Ends { &*d.to, &*d.from } }) {
            if (!note->decoration || element->decoration) {
                continue;
            }
            const Decoration* it = named_as(note->id);
            if (it && it->kind == DecorationKind::Note && it->placement
                && it->reference == element->id && !it->at) {
                report(Severity::Warning, src.decorations[i],
                    "Note \"" + note->id + "\" is placed beside \"" + element->id
                        + "\", which draws its line to it already: delete this arrow, or the "
                          "note's place to keep the arrow alone");
                break;
            }
        }
        // A box drawn around the other end, or around an element that holds it, leaves the arrow
        // no room: their middles meet or nearly do.
        for (const auto& [box, inner] : { Ends { &*d.from, &*d.to }, Ends { &*d.to, &*d.from } }) {
            if (!box->decoration || inner->decoration) {
                continue;
            }
            const Decoration* it = named_as(box->id);
            if (!it || it->around.empty()) {
                continue;
            }
            if (std::any_of(it->around.begin(), it->around.end(), [&](const ElementId& e) {
                    return inner->id == e || inner->id.starts_with(e + ".");
                })) {
                report(Severity::Warning, src.decorations[i],
                    "Box \"" + box->id + "\" is drawn around \"" + inner->id
                        + "\", so an arrow between them has no room to be drawn");
                break;
            }
        }
    }
}

void Lowering::check_arrows_drawn(const std::string& view_id, const ViewSource& src)
{
    const View* view = model().views.find(view_id);
    if (!view
        || std::none_of(view->decorations.begin(), view->decorations.end(), [](const auto& d) {
               return d.kind == DecorationKind::Arrow && d.from && d.to
                   && (!d.from->decoration || !d.to->decoration);
           })) {
        return;
    }
    const ViewMembers& members = view_members(*view);
    for (std::size_t i = 0; i < view->decorations.size() && i < src.decorations.size(); ++i) {
        const Decoration& d = view->decorations[i];
        if (d.kind != DecorationKind::Arrow || !d.from || !d.to) {
            continue;
        }
        for (const auto* end : { &*d.from, &*d.to }) {
            if (!end->decoration && !members.shown.contains(end->id)) {
                report(Severity::Warning, src.decorations[i],
                    "The view does not draw \"" + end->id + "\", so this arrow draws nothing");
                break;
            }
        }
    }
}

void Lowering::check_connectors_drawn(const std::string& view_id, const ViewSource& src)
{
    const View* view = model().views.find(view_id);
    if (!view) {
        return;
    }
    std::vector<std::size_t> cuts;
    for (std::size_t i = 0; i < view->hints.size() && i < src.hints.size(); ++i) {
        if (std::holds_alternative<ConnectorHint>(view->hints[i])) {
            cuts.push_back(i);
        }
    }
    if (cuts.empty()) {
        return;
    }
    if (view->layout.algorithm == "sequence") {
        for (std::size_t i : cuts) {
            report(Severity::Warning, src.hints[i],
                "A sequence view draws steps, not lines, so this connector draws nothing");
        }
        return;
    }
    // Which elements the view draws decides most cases, as resolve_view does: an end is drawn at
    // its nearest drawn ancestor, and not at all where that is only an outline (`include **`).
    const ViewMembers& members = view_members(*view);
    auto visible_ancestor = [&](const ElementId& id) { return dd::drawn_at(model(), members, id); };
    // The connector that wins for each line (the last one), and where it is drawn.
    struct Cut {
        std::size_t hint;
        const ConnectorHint* connector;
        /// Where the line carries on: the element its target is drawn at, else (off-page) its own.
        ElementId to;
    };
    std::vector<Cut> drawn;
    std::optional<ResolvedView> resolved; // only for a line between lifted ends: see below
    for (std::size_t k = 0; k < cuts.size(); ++k) {
        const std::size_t i = cuts[k];
        const auto& cut = std::get<ConnectorHint>(view->hints[i]);
        if (std::any_of(cuts.begin() + static_cast<std::ptrdiff_t>(k) + 1, cuts.end(),
                [&](std::size_t later) {
                    return std::get<ConnectorHint>(view->hints[later]).relationship
                        == cut.relationship;
                })) {
            continue; // reported as a second connector for the line already
        }
        const Relationship* rel = model().relationships.find(cut.relationship);
        if (!rel) {
            continue;
        }
        if (rel->source.relationship || rel->target.relationship) {
            report(Severity::Warning, src.hints[i],
                "This line ends on another line, so it has no end of its own for a connector; the "
                "view "
                "draws it whole");
            continue;
        }
        auto source = visible_ancestor(rel->source.element);
        auto target = visible_ancestor(rel->target.element);
        const bool none = !source && !target;
        bool nothing_between = source && target && *source == *target;
        // A line between lifted ends is drawn only if no other line took that pair of ends first,
        // and not between an element and its ancestor: resolve_view decides, and only then is it
        // worth working out the whole view.
        if (source && target && !nothing_between
            && (*source != rel->source.element || *target != rel->target.element)) {
            if (!resolved) {
                if (auto r = resolve_view(model(), view_id, builtin_kind_bases())) {
                    resolved = std::move(*r);
                }
            }
            nothing_between = resolved
                && std::none_of(resolved->connectors.begin(), resolved->connectors.end(),
                    [&](const ResolvedConnector& c) { return c.relationship.id == rel->id; });
        }
        if (none) {
            report(Severity::Warning, src.hints[i],
                "View \"" + view_id
                    + "\" draws neither end of this line, so this connector draws nothing");
        } else if (nothing_between) {
            report(Severity::Warning, src.hints[i],
                "View \"" + view_id
                    + "\" draws no line of its own between this line's ends, so this "
                      "connector draws nothing");
        } else {
            drawn.push_back(
                { i, &cut, target ? std::move(*target) : ElementId(rel->target.element) });
        }
    }
    // One label stands for one place to carry on at: the lines that share it end at one element,
    // as the view draws it, or, for an off-page connector, the element its line goes to.
    for (std::size_t k = 0; k < drawn.size(); ++k) {
        const Cut& c = drawn[k];
        if (c.connector->label.empty()) {
            continue;
        }
        for (std::size_t e = 0; e < k; ++e) {
            const Cut& before = drawn[e];
            if (before.connector->label != c.connector->label || before.to == c.to) {
                continue;
            }
            auto at = connector_labels_.find(c.hint);
            report(Severity::Warning,
                at != connector_labels_.end() ? at->second : src.hints[c.hint],
                "Connector " + quote(c.connector->label) + " already carries a line on to "
                    + before.to + "; give this line, to " + c.to + ", another label");
            break;
        }
    }
}

std::optional<std::string> Lowering::element_or_kind(
    const Node& node, const std::vector<std::string>& scope)
{
    auto path = qualified(&node);
    if (!path || path->empty()) {
        return std::nullopt;
    }
    if (auto found = library_spelled(node) ? std::nullopt : resolve(*path, scope); found) {
        referenced(node, *found);
        return found->element;
    }
    std::string kind = written(node);
    if (known_kind(kind)) {
        return KindSelector { kind, std::nullopt }.text();
    }
    if (library_spelled(node)) {
        // An element's id written with a colon.
        if (resolve(*path, scope)) {
            return resolve_element(node, scope); // reports it
        }
        // A library's kind, as in a style block: its library is not used.
        report(Severity::Warning, span(node), unimported_alias(kind.substr(0, kind.find(':'))));
        return KindSelector { kind, std::nullopt }.text();
    }
    return resolve_element(node, scope); // reports it
}

bool Lowering::known_kind(const std::string& kind)
{
    const auto colon = kind.find(':');
    if (colon != std::string::npos
            ? used_alias(std::string_view(kind).substr(0, colon))
            : is_builtin_kind(kind) || find_kind(result_.model.kinds, kind)) {
        return true;
    }
    return index().kinds.contains(kind);
}

std::optional<std::string> Lowering::kind_selector(
    const Node& node, const std::vector<std::string>& scope, std::string_view word)
{
    KindSelector selector;
    if (const Node* tag = node.child(NodeType::Tag)) {
        if (const Node* value = tag->child(NodeType::String)) {
            selector.tag = unquote(text(*value));
        }
    }
    const Node* kind_node = node.child(NodeType::QualifiedName);
    if (auto path = qualified(kind_node); path && !path->empty()) {
        selector.kind = written(*kind_node);
        if (!known_kind(*selector.kind)) {
            std::string message;
            if (auto found = resolve(*path, scope); found) {
                const std::string tag = "tag " + quote(selector.tag.value_or(""));
                const bool lists = word == "include" || word == "exclude";
                message = "\"" + *selector.kind
                    + "\" is an element; before `tag` a selector takes a kind, such as container; "
                    + (lists ? "a tag of its own after a name goes on a line of its own: `"
                                + std::string(word) + " " + tag + "`"
                             : "write `" + tag + "` before the names");
            } else if (auto near = closest(*selector.kind, builtin_kinds())) {
                message = "No element has the kind \"" + *selector.kind
                    + "\", so this selects nothing; did you mean " + *near + "?";
            } else {
                message
                    = "No element has the kind \"" + *selector.kind + "\", so this selects nothing";
            }
            report(Severity::Warning, span(*kind_node), message);
        }
    }
    if (!selector.kind && !selector.tag) {
        return std::nullopt;
    }
    return selector.text();
}

const KindBaseResolver& Lowering::builtin_kind_bases()
{
    if (!kind_bases_) {
        kind_bases_ = library::builtin_kind_bases(result_.model.libraries);
    }
    return *kind_bases_;
}

bool Lowering::selects(
    const std::vector<Selector>& selectors, const Element& e, const KindBaseResolver& bases) const
{
    std::optional<std::vector<std::string>> lineage;
    for (const auto& s : selectors) {
        if (s == e.id) {
            return true;
        }
        auto by = parse_kind_selector(s);
        if (!by) {
            continue;
        }
        if (by->kind && !lineage) {
            lineage = kind_lineage(result_.model.kinds, e.kind, bases);
        }
        if (by->matches(e,
                lineage ? std::span<const std::string>(*lineage)
                        : std::span<const std::string>())) {
            return true;
        }
    }
    return false;
}

void Lowering::check_sequence_lists(
    const View& view, const Scenario& scenario, const ViewSource& src, const Node& at)
{
    if (view.include.empty() && view.exclude.empty()) {
        return;
    }
    const std::vector<ElementId> participants = sequence_participants(scenario.steps);
    const ViewMembers members = ViewResolver(result_.model, view, builtin_kind_bases()).members();
    // What `exclude` leaves of every participant, which a view without `include` shows: one it
    // takes is not drawn whatever `include` says.
    std::optional<ViewMembers> left;
    if (!view.exclude.empty() && !view.include.empty()) {
        View everyone = view;
        everyone.include.clear();
        left = ViewResolver(result_.model, everyone, builtin_kind_bases()).members();
    }
    // At the first `include`, which a fix changes or removes.
    const auto first = std::ranges::find_if(src.selectors, &SelectorSource::include);
    const Span include_at = first != src.selectors.end() ? first->statement : span(at);
    for (const auto& id : participants) {
        if (!result_.model.elements.contains(id) || members.shown.contains(id)) {
            continue;
        }
        const bool excluded
            = !view.exclude.empty() && (view.include.empty() || !left->shown.contains(id));
        if (excluded) {
            report(Severity::Warning, span(at),
                "\"" + id + "\" is excluded from view \"" + view.id
                    + "\", so its steps are not drawn");
        } else {
            report(Severity::Warning, include_at,
                "\"" + id + "\" takes part in scenario \"" + scenario.id + "\", but view \""
                    + view.id
                    + "\" does not include it, so its steps are not drawn; add it to `include`, or "
                      "leave `include` "
                    + "out to draw every participant");
        }
    }
    check_include_order(view, scenario, members, include_at);
}

void Lowering::check_include_order(
    const View& view, const Scenario& scenario, const ViewMembers& members, const Span& at)
{
    if (std::ranges::any_of(
            view.hints, [](const LayoutHint& h) { return std::holds_alternative<OrderHint>(h); })) {
        return;
    }
    std::vector<std::string_view> drawn; // in the model's order, as the view's elements are
    for (const auto& e : result_.model.elements) {
        if (members.shown.contains(e.id)) {
            drawn.push_back(e.id);
        }
    }
    const std::vector<ElementId> now = unhinted_lifelines(scenario.steps, drawn);
    // What `include`'s order made of them: the names it lists first, then the rest as now.
    std::vector<std::string_view> listed;
    for (const auto& s : view.include) {
        if (members.shown.contains(s) && std::ranges::find(listed, s) == listed.end()) {
            listed.push_back(s);
        }
    }
    if (listed.empty()) {
        return;
    }
    std::vector<std::string_view> was = listed;
    for (const auto& id : now) {
        if (std::ranges::find(listed, id) == listed.end()) {
            was.push_back(id);
        }
    }
    if (std::ranges::equal(was, now)) {
        return;
    }
    // The shortest `order` that keeps it: the names, then the first lifeline after them, before
    // which they are pulled forward.
    std::string order = "order";
    for (std::string_view id : listed) {
        (order += ' ') += id;
    }
    if (was.size() > listed.size()) {
        (order += ' ') += was[listed.size()];
    }
    // Only names can be listed again in another order; a selector's elements cannot.
    const bool names_only = std::ranges::all_of(view.include, [&](const Selector& s) {
        return !is_wildcard_selector(s) && result_.model.elements.contains(s);
    });
    report(Severity::Warning, at,
        "`include` picks the lifelines but does not order them, so they are drawn in another order "
        "than it lists; "
        "to keep its order, write `"
            + order + "`" + (names_only ? ", or list them in the order they are drawn" : ""));
}

void Lowering::check_closed_definitions()
{
    if (!builtin_kind_bases().closed) {
        return;
    }
    const Model& model = result_.model;
    std::unordered_set<std::string_view> parents, viewed;
    for (const auto& e : model.elements) {
        if (e.parent) {
            parents.insert(*e.parent);
        }
    }
    // A view draws inside its scope, and inside each element holding one it names.
    auto mark_holders = [&](std::string_view id) {
        const Element* at = model.elements.find(id);
        for (std::size_t step = 0; at && at->parent && step <= model.elements.size(); ++step) {
            viewed.insert(*at->parent);
            at = model.elements.find(*at->parent);
        }
    };
    for (const auto& v : model.views) {
        if (v.scope) {
            viewed.insert(*v.scope);
        }
        for (const auto& selector : v.include) {
            mark_holders(selector);
        }
    }
    // Every scenario is drawn, by a view of its own or the one added for it.
    for (const auto& scenario : model.scenarios) {
        for (const auto& id : sequence_participants(scenario.steps)) {
            mark_holders(id);
        }
    }
    // The views the warnings suggest, which must not take a name another has or was suggested.
    // Gathered at the first warning, as most documents get none.
    std::optional<std::set<std::string, std::less<>>> taken;
    // A document with no view is drawn by a view of everything, which a declared view replaces.
    constexpr std::string_view kMainView = "main";
    const KindTable kinds(model.kinds, builtin_kind_bases());
    for (const auto& e : model.elements) {
        if (!parents.contains(e.id) || viewed.contains(e.id) || !kinds.is_closed(e.kind)) {
            continue;
        }
        const auto src = result_.source_map.elements.find(e.id);
        if (src == result_.source_map.elements.end()) {
            continue;
        }
        // A free view name: the element's own last name, else that with a number, as the views
        // added for scenarios are named.
        if (!taken) {
            taken.emplace();
            for (const auto& v : model.views) {
                taken->insert(v.id);
            }
            if (model.views.empty()) {
                taken->emplace(kMainView);
            }
        }
        std::string name(last_name(e.id));
        for (int n = 2; taken->contains(name); ++n) {
            name = std::string(last_name(e.id)) + "_" + std::to_string(n);
        }
        taken->insert(name);
        std::string message = "\"" + e.id
            + "\" is drawn closed, and no view draws what is inside it; add `view " + name + " of "
            + e.id + "` to draw it";
        if (model.views.empty()) {
            message += ", and `view " + std::string(kMainView)
                + " { include * }` to keep drawing the rest";
        }
        report(Severity::Warning, src->second.name, message);
    }
}

void Lowering::check_lines_into_loops()
{
    if (!result_.model.libraries) {
        return;
    }
    const KindTable kinds(result_.model.kinds, builtin_kind_bases());
    std::unordered_map<std::string_view, bool> loops; // each kind's answer, asked once
    auto is_loop = [&](const Element& e) {
        const auto [it, first] = loops.try_emplace(e.kind, false);
        if (first) {
            it->second = std::ranges::any_of(kinds.lineage(e.kind),
                [this](const std::string& k) { return library_kind_outline(k) == "looplimit"; });
        }
        return it->second;
    };
    for (const auto& r : result_.model.relationships) {
        const Element* source = result_.model.elements.find(r.source.element);
        const Element* target = result_.model.elements.find(r.target.element);
        // The kind is asked first, kept for each kind, so the walks run only at a loop.
        const bool from_loop = source && is_loop(*source), to_loop = target && is_loop(*target);
        if (!from_loop && !to_loop) {
            continue;
        }
        const bool down = from_loop && result_.model.is_inside(r.target.element, r.source.element);
        const bool up
            = !down && to_loop && result_.model.is_inside(r.source.element, r.target.element);
        if (!down && !up) {
            continue;
        }
        const Element* loop = down ? source : target;
        const auto src = result_.source_map.relationships.find(r.id);
        if (src == result_.source_map.relationships.end()) {
            continue;
        }
        report(Severity::Warning, src->second.decl,
            down ? "\"" + loop->id
                    + "\" is a loop: the flow from its begin limit into its body is drawn already; "
                      "leave this "
                      "line out"
                 : "\"" + loop->id
                    + "\" is a loop: the flow from its body to its end limit is drawn already; "
                      "leave this line "
                      "out, or draw the line from this step back to the loop's first step instead");
    }
}

void Lowering::check_idle_selectors(const View& view, const ViewSource& src)
{
    auto by_kind
        = [](const SelectorSource& s) { return parse_kind_selector(s.selector).has_value(); };
    if (std::none_of(src.selectors.begin(), src.selectors.end(), by_kind)) {
        return;
    }
    const auto& uses = result_.model.libraries;
    const ViewResolver resolver(result_.model, view, builtin_kind_bases());
    if (!ports_) {
        ports_ = resolver.ports_by_owner();
    }
    const auto idle = resolver.idle_selectors(&scope_children(view.scope), &*ports_);
    if (idle.empty()) {
        return;
    }
    // Whether a warning about the selector's kind says something new.
    auto worth_checking = [&](const KindSelector& by) {
        if (!by.kind) {
            return true;
        }
        if (!known_kind(*by.kind)) {
            return false; // reported where it was read
        }
        const auto colon = by.kind->find(':');
        if (colon == std::string::npos) {
            return true;
        }
        if (!uses) {
            return false;
        }
        const std::string_view alias = std::string_view(*by.kind).substr(0, colon);
        auto use = std::find_if(
            uses->begin(), uses->end(), [&](const LibraryUse& u) { return u.alias == alias; });
        return use != uses->end() && library::builtin_bundle(use->name);
    };
    // `idle` holds each idle occurrence, in the order of the view's lists, as `src.selectors` does.
    std::vector<const ViewMembers::Idle*> includes, excludes;
    for (const auto& i : idle) {
        (i.include ? includes : excludes).push_back(&i);
    }
    std::size_t next_include = 0, next_exclude = 0;
    for (const auto& sel : src.selectors) {
        auto& n = sel.include ? next_include : next_exclude;
        const auto& side = sel.include ? includes : excludes;
        if (n == side.size() || side[n]->selector != sel.selector) {
            continue;
        }
        ++n;
        auto by = parse_kind_selector(sel.selector);
        if (!by) {
            continue;
        }
        // A kind a built-in library renamed: the selector names the kind alone, without its facts.
        if (by->kind && uses) {
            const auto dot = by->kind->find(':');
            const std::string_view alias
                = std::string_view(*by->kind).substr(0, dot == std::string::npos ? 0 : dot);
            auto use = std::find_if(
                uses->begin(), uses->end(), [&](const LibraryUse& u) { return u.alias == alias; });
            const Json* bundle = use != uses->end() ? library::builtin_bundle(use->name) : nullptr;
            if (auto now = bundle ? library::renamed_kind_only(*bundle,
                                        std::string_view(*by->kind).substr(dot + 1), alias,
                                        "a view selector", true)
                                  : std::nullopt) {
                report(
                    Severity::Error, sel.span, "\"" + *by->kind + "\" was renamed: write " + *now);
                continue;
            }
        }
        if (!worth_checking(*by)) {
            continue;
        }
        std::string where = " in view \"" + view.id + "\"";
        std::string message = by->kind && by->tag
            ? "No " + *by->kind + where + " has the tag \"" + *by->tag + "\""
            : by->kind ? "No element" + where + " is a " + *by->kind
                       : "No element" + where + " has the tag \"" + *by->tag + "\"";
        report(Severity::Warning, sel.span,
            message + (sel.include ? ", so this adds nothing" : ", so this removes nothing"));
    }
}

void Lowering::check_covered_includes(const View& view, const ViewSource& src)
{
    if (view.exclude.empty()) {
        return;
    }
    const auto covered = ViewResolver(result_.model, view, builtin_kind_bases())
                             .covered_includes(&scope_children(view.scope));
    if (covered.empty()) {
        return;
    }
    // A sequence's participants are reported with their steps (check_sequence_lists).
    std::set<ElementId, std::less<>> participants;
    if (const Scenario* scenario = view.scenario && view.layout.algorithm == "sequence"
            ? result_.model.scenarios.find(*view.scenario)
            : nullptr) {
        const auto ids = sequence_participants(scenario->steps);
        participants.insert(ids.begin(), ids.end());
    }
    for (const auto& sel : src.selectors) {
        const auto it = sel.include ? covered.find(sel.selector) : covered.end();
        if (it == covered.end() || participants.contains(sel.selector)) {
            continue;
        }
        const std::string& round = it->second->id;
        const auto by = result_.model.elements.contains(sel.selector)
            ? std::nullopt
            : parse_kind_selector(sel.selector);
        if (!by) {
            report(Severity::Warning, sel.span,
                "\"" + sel.selector + "\" is inside \"" + round
                    + "\", which this view excludes, so it is not drawn");
            continue;
        }
        report(Severity::Warning, sel.span,
            "Every " + by->kind.value_or("element") + " in view \"" + view.id + "\""
                + (by->tag ? " with the tag \"" + *by->tag + "\"" : "")
                + " is excluded, or inside an element that is, such as \"" + round
                + "\", so this adds nothing");
    }
}

const std::vector<const Element*>& Lowering::scope_children(const std::optional<ElementId>& scope)
{
    if (!children_) {
        children_.emplace();
        for (const auto& e : result_.model.elements) {
            // As ViewResolver::members has them: a scope's ports are on its edge, not among its
            // children.
            if (e.parent && !is_port(e.kind)) {
                (*children_)[*e.parent].push_back(&e);
            }
        }
        const View everything;
        all_elements_
            = ViewResolver(result_.model, everything, builtin_kind_bases()).selector_candidates();
    }
    if (!scope) {
        return all_elements_;
    }
    static const std::vector<const Element*> kNone;
    auto it = children_->find(*scope);
    return it == children_->end() ? kNone : it->second;
}

void Lowering::check_scope_has_children(const View& view, const Node& scope_node)
{
    for (const auto& s : view.include) {
        if (s == kNeighboursSelector || (s != "*" && !parse_kind_selector(s))) {
            return;
        }
    }
    if (index().parents.contains(*view.scope)) {
        return;
    }
    report(Severity::Warning, span(scope_node),
        "\"" + *view.scope + "\" has nothing inside it, so view \"" + view.id
            + "\" of it shows nothing");
}

/// The two numbers of a coordinate; one that is not there is nothing.
std::pair<std::optional<double>, std::optional<double>> Lowering::coord(const Node* node) const
{
    if (!node) {
        return { };
    }
    auto numbers = node->all(NodeType::Number);
    std::optional<double> a, b;
    if (numbers.size() > 0) {
        a = to_number(text(*numbers[0]));
    }
    if (numbers.size() > 1) {
        b = to_number(text(*numbers[1]));
    }
    return { a, b };
}

void Lowering::named_after_element(
    const Node& item, const Decoration& d, const std::vector<std::string>& scope)
{
    auto found = resolve({ *d.name }, scope);
    if (!found) {
        return;
    }
    const std::string what(decoration_word(d.kind));
    std::string message = "\"" + *d.name + "\" names this " + what + " and is also an element's id";
    const bool anchored = item.child(NodeType::Placement) || item.child(NodeType::Around)
        || item.child(NodeType::Coord);
    if (!anchored && d.kind == DecorationKind::Legend) {
        message += ": to place the legend by the element, write legend below " + *d.name;
    } else if (!anchored && d.kind != DecorationKind::Box && d.kind != DecorationKind::Arrow) {
        message += ": to attach the " + what + " to the element, write " + what + " "
            + quote(*d.text) + " below " + *d.name;
    } else {
        message += ": give the " + what + " another name";
    }
    report(Severity::Warning, span(*item.child(NodeType::Name)), message);
}

/// A note, text, box or legend as the model has it, or nothing once it has reported what is wrong.
std::optional<Decoration> Lowering::decoration(
    const Node& item, const std::vector<std::string>& scope)
{
    Decoration d;
    d.kind = item.type == NodeType::ViewNote ? DecorationKind::Note
        : item.type == NodeType::ViewText    ? DecorationKind::Text
        : item.type == NodeType::ViewLegend  ? DecorationKind::Legend
                                             : DecorationKind::Box;
    if (const Node* n = item.child(NodeType::Name)) {
        d.name = std::string(text(*n));
    }
    if (const Node* l = item.child(NodeType::Label)) {
        if (d.kind == DecorationKind::Legend) {
            report(Severity::Error, span(*l), "A legend has no text: it lists what the view draws");
        } else {
            d.text = unquote(text(*l));
        }
    }
    if ((d.kind == DecorationKind::Note || d.kind == DecorationKind::Text) && !d.text) {
        return std::nullopt;
    }
    if (d.name) {
        named_after_element(item, d, scope);
    }
    if (const Node* placement = item.child(NodeType::Placement)) {
        const Node* ref = item.child(NodeType::QualifiedName);
        if (!ref) {
            return std::nullopt;
        }
        auto id = resolve_element(*ref, scope);
        if (!id) {
            return std::nullopt;
        }
        auto word = text(*placement->first_child());
        d.placement = word == "below" ? Placement::Below
            : word == "above"         ? Placement::Above
            : word == "left"          ? Placement::LeftOf
                                      : Placement::RightOf;
        d.reference = *id;
    }
    if (const Node* around = item.child(NodeType::Around)) {
        for (const Node* q : around->all(NodeType::QualifiedName)) {
            auto id = resolve_element(*q, scope);
            if (!id) {
                return std::nullopt;
            }
            d.around.push_back(*id);
        }
        if (d.around.empty()) {
            return std::nullopt;
        }
    }
    if (const Node* at = item.child(NodeType::Coord)) {
        auto [x, y] = coord(at);
        if (!x || !y) {
            return std::nullopt;
        }
        d.at = Point { *x, *y };
    }
    if (const Node* size = item.child(NodeType::Size)) {
        auto [w, h] = coord(size->child(NodeType::Coord));
        if (!d.around.empty()) {
            report(Severity::Error, span(*size),
                "A box around elements is as large as they need: delete its size");
        } else if (w && h && (*w <= 0 || *h <= 0)) {
            report(Severity::Error, span(*size), kNoSize);
        } else if (w && h) {
            d.width = w;
            d.height = h;
        }
    }
    if (d.kind == DecorationKind::Box && d.around.empty() && !(d.at && d.width)) {
        return std::nullopt;
    }
    decoration_look(item, d);
    return d;
}

DecorationSource Lowering::decoration_source(const Node& item)
{
    DecorationSource out;
    const auto place = [&](const Node& part) {
        out.place = Span { out.place ? out.place->from : part.from, part.to };
    };
    for (const Node& part : item.children) {
        switch (part.type) {
        case NodeType::Keyword:
            if (&part == &item.children.front()) {
                out.word = span(part);
            } else {
                place(part); // the `at` before a point
            }
            break;
        case NodeType::Name:
            out.name = span(part);
            break;
        case NodeType::Label:
            out.text = span(part);
            break;
        case NodeType::Around:
            for (const Node& named : part.children) {
                if (named.type == NodeType::QualifiedName) {
                    out.names.push_back(span(named));
                }
            }
            place(part);
            break;
        case NodeType::QualifiedName:
            out.names.push_back(span(part));
            place(part);
            break;
        case NodeType::Placement:
        case NodeType::Coord:
            place(part);
            break;
        case NodeType::Size:
            out.size = span(part);
            break;
        case NodeType::StyleBody:
            out.look = LookSource { span(part), entries(part) };
            break;
        default:
            break;
        }
    }
    return out;
}

void Lowering::decoration_look(const Node& item, Decoration& d)
{
    const Node* body = item.child(NodeType::StyleBody);
    const auto& keys = d.kind == DecorationKind::Legend ? legend_style_keys()
        : d.kind == DecorationKind::Arrow               ? arrow_style_keys()
                                                        : decoration_style_keys();
    if (const Node* st = item.child(NodeType::StyleProp)) {
        if (body) {
            report(Severity::Error, span(*st),
                "A decoration's look is its block: delete the style string");
        } else if (const Node* value = st->child(NodeType::String)) {
            look_string_on_decoration(*st, *value, keys, d.kind == DecorationKind::Legend);
        }
    }
    if (body) {
        Style look;
        BlockKeys said_keys;
        std::vector<std::string> from_font_style; // the keys the fontStyle that counts set
        Style own; // the keys written on their own lines, as they said them
        for (const Node* decl : body->all(NodeType::StyleDecl)) {
            const Node* key = decl->child(NodeType::Name);
            auto value = decl_value(*decl);
            if (!key || !value) {
                continue;
            }
            std::string k(text(*key));
            // Unlike a style block's, a decoration's keys are only those it draws (an importer
            // writes no others): one it does not draw is a mistake, and is left out.
            if (std::find(keys.begin(), keys.end(), k) == keys.end()) {
                const std::string what
                    = (d.kind == DecorationKind::Legend         ? "A legend"
                              : d.kind == DecorationKind::Arrow ? "An arrow"
                                                                : "A note, text or box")
                    + std::string(" does not draw \"") + k + "\"";
                if (ascii_iequals(k, "text")) {
                    report(Severity::Warning, span(*key), what + ": the key is fontColor");
                } else if (ascii_iequals(k, "weight") && d.kind != DecorationKind::Legend) {
                    report(Severity::Warning, span(*key), what + ": the key is bold");
                } else if (auto synonym = style_key_synonym(k); synonym
                    && !(d.kind == DecorationKind::Legend
                        && (ascii_iequals(k, "weight") || ascii_iequals(k, "fontWeight")))) {
                    // A legend draws no bold, so a weight's synonyms say nothing it takes.
                    report(Severity::Warning, span(*key),
                        what + ": the key is " + std::string(*synonym));
                } else {
                    auto near = closest(k, keys);
                    report(Severity::Warning, span(*key),
                        what
                            + (near ? "; did you mean " + *near + "?"
                                    : "; its look takes " + join(keys, ", ")));
                }
                continue;
            }
            if (!key_wins(said_keys, k, check_block_entry(k, *value, span(*key), *decl), *decl)) {
                continue;
            }
            // A fontStyle written again replaces what the one before set, bold and italic too: back
            // to what their own lines said, if any.
            if (k == "fontStyle") {
                for (const auto& set : from_font_style) {
                    if (const std::string* said = own.find(set)) {
                        look.set(set, *said);
                    } else {
                        look.erase(set);
                    }
                }
                from_font_style.clear();
            }
            // A legend reads a fontStyle for its italic alone, and keeps no fontStyle.
            if (k == "fontStyle" && d.kind == DecorationKind::Legend) {
                Style split;
                if (!split_font_style(*value, split)) {
                    continue; // check_block_entry has said why
                }
                const bool italic = split.find("italic") != nullptr;
                const bool more = split.find("bold")
                    || (split.find("fontStyle") && *split.find("fontStyle") != "0");
                if (italic) {
                    look.set("italic", "1");
                    from_font_style.emplace_back("italic");
                }
                report(Severity::Warning, span(*key),
                    italic ? std::string(more ? "A legend draws only the italic of a fontStyle: "
                                                "write italic true"
                                              : "On a decoration, italic is a key of its own: "
                                                "write italic true")
                           : "A legend draws only the italic of a fontStyle: delete it");
                continue;
            }
            // Bold and italic are keys of their own on a decoration: fontStyle keeps only the rest.
            if (k == "fontStyle") {
                Style split;
                if (split_font_style(*value, split)
                    && (split.find("bold") || split.find("italic"))) {
                    report(Severity::Warning, span(*key),
                        "On a decoration, bold and italic are keys of their own: write "
                            + print_style_entries(split));
                    for (const auto& [sk, sv] : split) {
                        if (sk != "fontStyle" || sv != "0") {
                            look.set(sk, sv);
                            from_font_style.push_back(sk);
                        }
                    }
                    continue;
                }
            }
            std::erase(from_font_style, k); // set by this line now, not by a fontStyle
            if (k == "fontStyle") {
                from_font_style.emplace_back("fontStyle");
            } else {
                own.set(k, *value);
            }
            look.set(std::move(k), std::move(*value));
        }
        if (!look.empty()) {
            d.style = std::move(look);
        }
    }
}

Decoration Lowering::view_arrow(const Node& item)
{
    Decoration d { .kind = DecorationKind::Arrow };
    if (const Node* n = item.child(NodeType::Name)) {
        d.name = std::string(text(*n));
    }
    decoration_look(item, d);
    return d;
}

std::optional<DecorationEnd> Lowering::arrow_end(
    const Node& end, const View& view, const std::vector<std::string>& scope)
{
    auto path = qualified(&end);
    if (!path || path->empty()) {
        return std::nullopt;
    }
    // A decoration's name first: one that is an element's id too was warned about where the
    // decoration is written. An arrow is never an end, so its name does not hide an element.
    if (path->size() == 1 && decoration_names_.contains(path->front())) {
        return DecorationEnd { path->front(), true };
    }
    auto found = resolve(*path, scope);
    // Only on the way to an error: whether the name is an arrow's.
    const bool arrow = !found && path->size() == 1
        && std::any_of(view.decorations.begin(), view.decorations.end(), [&](const auto& d) {
               return d.kind == DecorationKind::Arrow && d.name == path->front();
           });
    if (!found && arrow) {
        report(Severity::Error, span(end),
            "\"" + path->front()
                + "\" is an arrow: an arrow ends at a note, text, box, legend or element");
        return std::nullopt;
    }
    if (!found && model().relationships.contains(written(end))) {
        report(Severity::Error, span(end),
            "\"" + written(end)
                + "\" is a line: an arrow ends at a note, text, box, legend or element");
        return std::nullopt;
    }
    if (!found && path->size() == 2 && path->front().empty()
        && decoration_names_.contains(path->back())) {
        report(Severity::Error, span(end),
            "\"" + written(end)
                + "\" names no element; write the decoration's name without the dot: `"
                + path->back() + "`");
        return std::nullopt;
    }
    if (!found) {
        report(Severity::Error, span(end),
            "\"" + written(end)
                + "\" names no note, text, box or legend of this view, and no element: an arrow "
                  "ends at one of those, and a decoration needs a name to be an end");
        return std::nullopt;
    }
    auto id = resolve_element(end, scope);
    if (!id) {
        return std::nullopt;
    }
    return DecorationEnd { *id, false };
}

bool Lowering::arrow_ends(
    const Node& item, Decoration& d, const View& view, const std::vector<std::string>& scope)
{
    const Node* arrow = item.child(NodeType::Arrow);
    auto ends = item.all(NodeType::QualifiedName);
    if (!arrow || ends.size() < 2) {
        return false;
    }
    // `->` alone: its look sets its heads, so `<->` would be a second way to write
    // `{ startArrow classic }`; the kind in `-[kind]->` names a relationship's kind, and `->>` an
    // asynchronous one, neither of which an arrow has.
    const auto word = text(*arrow);
    if (word == "<->") {
        report(Severity::Error, span(*arrow),
            "An arrow is written ->: for a head at its start too, write { startArrow classic }");
        return false;
    }
    if (word != "->") {
        report(Severity::Error, span(*arrow),
            "An arrow is written ->: its look sets its heads and dashes, as in { endArrow open }");
        return false;
    }
    auto from = arrow_end(*ends[0], view, scope);
    auto to = arrow_end(*ends[1], view, scope);
    if (!from || !to) {
        return false;
    }
    if (!from->decoration && !to->decoration) {
        report(Severity::Error, span(item),
            "An arrow ends at a note, text, box or legend: between two elements, write the "
            "relationship in the model, as "
                + from->id + " -> " + to->id);
        return false;
    }
    if (*from == *to) {
        report(Severity::Error, span(item), "An arrow joins two different things");
        return false;
    }
    d.from = std::move(from);
    d.to = std::move(to);
    return true;
}

std::string Lowering::participants_text(const Node& item) const
{
    std::vector<std::string> names;
    for (const Node* n : item.all(NodeType::QualifiedName)) {
        names.emplace_back(text(*n));
    }
    return join(names, " ");
}

const std::unordered_map<std::string, std::vector<RelationshipId>>& Lowering::lines_by_ends()
{
    if (!lines_by_ends_) {
        auto& lines = lines_by_ends_.emplace();
        for (const auto& r : model().relationships) {
            lines[route_ends_key(r.source, r.target)].push_back(r.id);
            if (r.bidirectional && !(r.source == r.target)) {
                lines[route_ends_key(r.target, r.source)].push_back(r.id);
            }
        }
    }
    return *lines_by_ends_;
}

const std::string& Lowering::suggested_name(const Relationship& line)
{
    if (auto it = suggested_.find(line.id); it != suggested_.end()) {
        return it->second;
    }
    if (!namer_) {
        namer_.emplace(model());
    }
    return suggested_.emplace(line.id, namer_->routed(line)).first->second;
}

std::size_t Lowering::lines_between(const Relationship& line)
{
    auto found = lines_by_ends().find(route_ends_key(line.source, line.target));
    return found == lines_by_ends().end() ? 0 : found->second.size();
}

std::optional<RelationshipId> Lowering::route_target(const Node& item,
    const std::vector<std::string>& scope, std::optional<RouteSource>& ref,
    const std::string& statement)
{
    const bool route = item.type == NodeType::Route;
    if (const Node* id_node = route ? item.child(NodeType::String) : nullptr) {
        // The id in quotes was the spelling before routes took names and ends.
        std::string rel = unquote(text(*id_node));
        const Relationship* line = model().relationships.find(rel);
        if (line && !is_identifier(rel) && lines_between(*line) > 1) {
            report(Severity::Error, span(*id_node),
                "A route names its line, not its id: name the line (name = "
                    + print_endpoint(line->source) + " -> " + print_endpoint(line->target)
                    + ") and write route name");
        } else if (line) {
            report(Severity::Error, span(*id_node),
                "A route names its line, not its id: write route "
                    + Printer(model()).route_reference(rel));
        } else {
            report(Severity::Error, span(*id_node),
                "A route names its line by its name or its ends: write route a -> b, or route "
                "name");
        }
        return std::nullopt;
    }
    auto names = item.all(NodeType::QualifiedName);
    if (names.empty()) {
        return std::nullopt;
    }
    if (!item.child(NodeType::Arrow)) {
        ref = RouteSource { span(*names[0]), std::nullopt, std::nullopt, 1, false };
        std::string rel(text(*names[0]));
        if (!model().relationships.contains(rel)) {
            report(Severity::Error, span(*names[0]),
                "No relationship is named \"" + rel + "\"; name one (" + rel
                    + " = a -> b) or write " + statement + " a -> b");
            return std::nullopt;
        }
        return rel;
    }
    if (names.size() < 2) {
        return std::nullopt;
    }
    const Node* arrow_node = item.child(NodeType::Arrow);
    if (std::string_view a = text(*arrow_node->first_child()); a == "-->") {
        report(Severity::Warning, span(*arrow_node),
            std::string(route ? "A route" : "A connector")
                + " finds its line by its name or its ends: write " + statement + " a -> b");
    } else if (a != "->" && a != "<->") {
        report(Severity::Warning, span(*arrow_node),
            std::string(route ? "A route" : "A connector")
                + " finds its line by its name or its ends, not its kind: write " + statement
                + " a -> b");
    }
    const Node* index_node = item.child(NodeType::RouteIndex);
    ref = RouteSource { Span { names[0]->from, index_node ? index_node->to : names[1]->to },
        Span { names[0]->from, names[1]->to }, std::nullopt, 1, false };
    if (index_node) {
        ref->number = span(*index_node);
    }
    std::vector<Endpoint> ends;
    for (const Node* end : { names[0], names[1] }) {
        if (library_spelled(*end) || dotted_library_names_.contains(end->from)) {
            // The old spelling (`uml.class`) is reported once, as such.
            if (!dotted_library_names_.contains(end->from)) {
                report(Severity::Error, span(*end), not_an_element(*end));
            }
            return std::nullopt;
        }
        auto path = *qualified(end);
        auto found = resolve(path, scope);
        if (!found && path.size() == 1 && model().relationships.contains(path[0])) {
            // A line on a line, by the name of the line it ends on.
            Endpoint line;
            line.relationship = path[0];
            found = std::move(line);
        }
        if (!found) {
            report(Severity::Error, span(*end), unknown_element(written(*end), scope));
            return std::nullopt;
        }
        referenced(*end, *found);
        ends.push_back(*found);
    }
    const std::string a = join(*qualified(names[0]), "."), b = join(*qualified(names[1]), ".");
    int wanted = 1;
    if (index_node) {
        const Node* number = index_node->child(NodeType::Number);
        double n = number ? to_number(text(*number)) : 0;
        // Range-check before converting: an out-of-range double to int is UB.
        if (!(n >= 1 && n <= static_cast<double>(std::numeric_limits<int>::max()))
            || n != std::floor(n)) {
            report(Severity::Error, span(*index_node),
                "A line is named, not numbered: name it (name = " + a + " -> " + b + ") and write "
                    + statement + " name");
            return std::nullopt;
        }
        wanted = static_cast<int>(n);
        ref->written_number = wanted;
    }
    const auto& index = lines_by_ends();
    auto lines = index.find(route_ends_key(ends[0], ends[1]));
    const int count = lines == index.end() ? 0 : static_cast<int>(lines->second.size());
    if (count == 1 && wanted == 1) {
        const RelationshipId& id = lines->second.front();
        if (index_node) {
            report(Severity::Error, span(*index_node),
                "A line is named, not numbered; one line goes from " + a + " to " + b + ": write "
                    + statement + " " + a + " -> " + b);
        } else {
            const Relationship* line = model().relationships.find(id);
            ref->reversed = line && !(line->source == ends[0] && line->target == ends[1]);
            return id;
        }
    } else if (count > 1 && index_node && wanted <= count) {
        // A number would pick one, until a line before it goes: the line takes a name instead. The
        // number says which line was meant, so the message says what to write.
        const Relationship* line
            = model().relationships.find(lines->second[static_cast<std::size_t>(wanted - 1)]);
        if (line && is_identifier(line->id)) {
            report(Severity::Error, ref->ref,
                "Lines are named, not numbered: write " + statement + " " + line->id);
        } else if (line) {
            // The line's own head, as declared, so that what the message shows is that line.
            const std::string& name = suggested_name(*line);
            report(Severity::Error, ref->ref,
                "Lines are named, not numbered: name this one (" + name + " = "
                    + print_endpoint(line->source) + " " + print_arrow(*line) + " "
                    + print_endpoint(line->target) + ") and write " + statement + " " + name);
        }
    } else if (count > 1) {
        // A number would pick one, until a line before it goes: the line takes a name instead.
        report(Severity::Error, ref->ref,
            std::to_string(count) + " lines go from " + a + " to " + b
                + ": name the one meant (name = " + a + " -> " + b + ") and write " + statement
                + " name");
    } else if (count > 0) {
        report(Severity::Error, ref->ref,
            "One line goes from " + a + " to " + b + ", so there is no #" + std::to_string(wanted)
                + ": write " + statement + " " + a + " -> " + b);
    } else {
        // A one-way line the other way round, for the message.
        const bool reverse = index.contains(route_ends_key(ends[1], ends[0]));
        report(Severity::Error, ref->ref,
            "No relationship goes from " + a + " to " + b
                + (reverse ? "; there is one from " + b + " to " + a : ""));
    }
    // What the ends meant when lines were counted, for the patcher to name.
    if (count > 1 && wanted <= count) {
        result_.source_map.unnamed_line_refs.push_back(
            { ref->ref, lines->second[static_cast<std::size_t>(wanted - 1)], scope });
    }
    return std::nullopt;
}

std::optional<LayoutHint> Lowering::container_layout(
    const Node& item, const std::vector<std::string>& scope)
{
    const Node* ref = item.child(NodeType::QualifiedName);
    auto id = ref ? resolve_element(*ref, scope) : std::nullopt;
    const Node* direction = nullptr;
    for (const auto& opt : item.children) {
        if (opt.type == NodeType::SpacingOption) {
            report(Severity::Warning, span(opt),
                "A container's `layout` sets only its direction; spacing is the view's, on its own "
                "`layout` line");
        } else if (opt.type == NodeType::DirectionOption) {
            // A `direction` cut short at the end of the line does not replace one with a value.
            if (direction && direction->child(NodeType::Direction)
                && !opt.child(NodeType::Direction)) {
                report(Severity::Warning, span(opt),
                    "`direction` has no value here; the one before it stays");
                continue;
            }
            if (direction) {
                report(Severity::Warning, span(opt),
                    "`direction` is already set here; the last one wins");
            }
            direction = &opt;
        }
    }
    if (!direction) {
        report(Severity::Error, span(item),
            "Say which way the container's children flow, as `layout of "
                + std::string(ref ? text(*ref) : std::string_view("api")) + " direction right`");
        return std::nullopt;
    }
    const Node* dir = direction->child(NodeType::Direction);
    if (!dir) {
        report(Severity::Error, span(*direction),
            "Say which way after `direction`: right, left, down or up");
        return std::nullopt;
    }
    const auto d = direction_named(text(*dir));
    if (!d) {
        report(Severity::Error, span(*dir),
            "Unknown direction \"" + std::string(text(*dir)) + "\"; write right, left, down or up");
        return std::nullopt;
    }
    if (!id) {
        return std::nullopt;
    }
    return DirectionHint { *id, *d };
}

void Lowering::check_container_layouts(const std::string& view_id, const ViewSource& src)
{
    const View* view = model().views.find(view_id);
    if (!view) {
        return;
    }
    std::vector<std::size_t> flows;
    const std::string& algorithm = view->layout.algorithm;
    const bool layered = runs_layered(algorithm);
    for (std::size_t i = 0; i < view->hints.size() && i < src.hints.size(); ++i) {
        if (std::holds_alternative<DirectionHint>(view->hints[i])) {
            flows.push_back(i);
        }
        // `pin … first` and `last` place by layers, which only the layered layout has.
        if (const auto* end = std::get_if<PinEndHint>(&view->hints[i]); end && !layered) {
            report(Severity::Warning, src.hints[i],
                "Only the layered layout has layers; this view's `" + algorithm
                    + "` does not put elements " + (end->end == FlowEnd::First ? "first" : "last"));
        }
    }
    if (flows.empty()) {
        return;
    }
    if (!layered) {
        const bool directed
            = algorithm != "fixed" && algorithm != "sequence" && !is_flowless_layout(algorithm);
        for (std::size_t i : flows) {
            report(Severity::Warning, src.hints[i],
                "Only the layered layout flows a container its own way; this view's `" + algorithm
                    + "` "
                    + (directed ? "flows every container the view's way" : "has no direction"));
        }
        return;
    }
    // What the view draws decides the rest, as resolve_view does.
    auto resolved = resolve_view(model(), view_id, builtin_kind_bases());
    if (!resolved) {
        return;
    }
    std::unordered_set<std::string_view> drawn, holders;
    for (const auto& e : resolved->elements) {
        drawn.insert(e.id);
        if (e.parent && !resolved->ports.contains(e.id)) {
            holders.insert(*e.parent);
        }
    }
    for (std::size_t i : flows) {
        const auto& h = std::get<DirectionHint>(view->hints[i]);
        const std::string word(direction_name(h.direction));
        if (view->scope && *view->scope == h.element && !drawn.contains(h.element)) {
            report(Severity::Warning, src.hints[i],
                "The view draws \"" + h.element + "\"'s children, not \"" + h.element
                    + "\": its direction is the view's, "
                    + (src.layout ? "`direction " + word + "` in the view's `layout`"
                                  : "`layout direction " + word + "`"));
        } else if (!drawn.contains(h.element)) {
            report(Severity::Warning, src.hints[i],
                "View \"" + view_id + "\" does not draw \"" + h.element
                    + "\", so its direction moves nothing");
        } else if (!holders.contains(h.element)) {
            report(Severity::Warning, src.hints[i],
                "View \"" + view_id + "\" draws no child of \"" + h.element
                    + "\", so its direction moves nothing");
        }
    }
}

void Lowering::check_hint_selectors(const std::string& view_id, const ViewSource& src)
{
    const View* found = model().views.find(view_id);
    if (!found || std::ranges::none_of(found->hints, has_selectors)) {
        return;
    }
    const View& view = *found;
    const KindTable kinds(model().kinds, builtin_kind_bases());
    const HintNames names(model(), kinds, view_members(view), view.hints);
    // Where each element was last pinned at an end, and whether a selector picked it there.
    struct Pinned {
        FlowEnd end;
        bool picked;
    };
    std::unordered_map<ElementId, Pinned> pinned;
    for (std::size_t i = 0; i < view.hints.size() && i < src.hints.size(); ++i) {
        const LayoutHint& hint = view.hints[i];
        const auto* align = std::get_if<AlignHint>(&hint);
        const auto* end = std::get_if<PinEndHint>(&hint);
        if (!align && !end) {
            continue;
        }
        const std::vector<Selector>& list = align ? align->elements : end->elements;
        const LayoutHint* named = names.named(i);
        if (!named) {
            report(Severity::Warning, src.hints[i],
                "The tags in this view's `align` and `pin` lines pick more than "
                    + std::to_string(HintNames::kLimit)
                    + " elements in all, each counted once for each line, or take too long to "
                      "look for; this line places nothing");
            continue;
        }
        bool idle = false;
        std::unordered_set<std::string_view> written; // the names, and each selector once
        const std::unordered_set<std::string_view> entries(list.begin(), list.end());
        for (const Selector& s : list) {
            const bool fresh = written.insert(s).second;
            const auto by = parse_kind_selector(s);
            if (!by) {
                continue;
            }
            if (!fresh) {
                report(Severity::Warning, src.hints[i],
                    "`" + print_selector(s) + "` is written twice; remove one");
                continue;
            }
            if (by->kind && by->tag) {
                const Selector any_kind = KindSelector { std::nullopt, by->tag }.text();
                if (entries.contains(any_kind)) {
                    report(Severity::Warning, src.hints[i],
                        "`" + print_selector(any_kind) + "` picks all that `" + print_selector(s)
                            + "` does; remove one");
                    continue;
                }
            }
            if (const auto* picks = names.picked(s); picks && !picks->empty()) {
                continue;
            }
            idle = true;
            if (!by->kind || known_kind(*by->kind)) { // else reported where it was read
                report(Severity::Warning, src.hints[i],
                    "View \"" + view.id + "\" draws no " + by->kind.value_or("element")
                        + (by->tag ? " with the tag \"" + *by->tag + "\"" : "")
                        + ", so this places nothing by it");
            }
        }
        if (align) {
            const auto& left = std::get<AlignHint>(*named).elements;
            if (idle || !has_selectors(hint)) {
                continue;
            }
            if (left.size() < 2) {
                report(Severity::Warning, src.hints[i],
                    left.empty() ? std::string("This leaves nothing to line up")
                                 : "This picks only \"" + left.front()
                            + "\" to line up; an `align` takes two elements or more");
                continue;
            }
            // A selector whose every pick is inside or around the rest of the line does nothing.
            const std::unordered_set<std::string_view> lined(left.begin(), left.end());
            for (const Selector& s : list) {
                const auto* picks = names.picked(s);
                if (written.erase(s) > 0 && picks && !picks->empty()
                    && std::ranges::none_of(
                        *picks, [&](const Element* e) { return lined.contains(e->id); })) {
                    report(Severity::Warning, src.hints[i],
                        "`" + print_selector(s)
                            + "` adds nothing to this line: what it picks is inside or around "
                              "the line's other elements");
                }
            }
            continue;
        }
        std::optional<std::pair<ElementId, FlowEnd>> again;
        std::size_t others = 0;
        for (const ElementId& id : std::get<PinEndHint>(*named).elements) {
            const bool picked = !written.contains(id);
            const auto [at, fresh] = pinned.try_emplace(id, Pinned { end->end, picked });
            if (fresh) {
                continue;
            }
            // Two lines that both name it are reported as they are read (check_repeated_hint).
            if (picked || at->second.picked) {
                if (again) {
                    ++others;
                } else {
                    again.emplace(id, at->second.end);
                }
            }
            at->second = { end->end, picked };
        }
        if (again) {
            report(Severity::Warning, src.hints[i],
                "The view already pins \"" + again->first + "\""
                    + (others > 0 ? " and " + std::to_string(others) + " more" : "") + " "
                    + (others > 0 ? "first or last"
                                  : (again->second == FlowEnd::First ? "first" : "last"))
                    + "; this `" + (end->end == FlowEnd::First ? "first" : "last") + "` wins");
        }
    }
}

/// The layout hint a `pin`, `align`, `order`, `route`, `size` or `rotate` stands for, or nothing
/// when it cannot be made. For a route, `route_ref` gets where its line is named.
std::optional<LayoutHint> Lowering::hint(
    const Node& item, const std::vector<std::string>& scope, std::optional<RouteSource>& route_ref)
{
    if (item.type == NodeType::Route) {
        auto rel = route_target(item, scope, route_ref);
        if (!rel) {
            return std::nullopt;
        }
        auto point = [&](const Node* n) -> std::optional<Point> {
            auto [px, py] = coord(n);
            if (!px || !py) {
                return std::nullopt;
            }
            return Point { *px, *py };
        };
        RouteHint h { *rel, { }, std::nullopt, std::nullopt };
        for (const Node* c : item.all(NodeType::Coord)) {
            if (auto p = point(c)) {
                h.points.push_back(*p);
            }
        }
        const Node* exit = item.child(NodeType::Exit);
        const Node* entry = item.child(NodeType::Entry);
        h.exit = point(exit ? exit->child(NodeType::Coord) : nullptr);
        h.entry = point(entry ? entry->child(NodeType::Coord) : nullptr);
        return h;
    }
    std::vector<Selector> ids;
    const bool picks = item.type == NodeType::Align || item.child(NodeType::FlowEnd);
    for (const Node& entry : item.children) {
        std::optional<Selector> id;
        if (entry.type == NodeType::QualifiedName) {
            // A kind picks elements in `include`; here it takes a tag to.
            const std::string word = written(entry);
            const auto path = qualified(&entry);
            if (picks && path && !resolve(*path, scope) && known_kind(word)) {
                report(Severity::Error, span(entry),
                    "\"" + word + "\" is a kind, not an element; here a kind takes a tag: `" + word
                        + " tag \"…\"`");
                return std::nullopt;
            }
            id = resolve_element(entry, scope);
        } else if (entry.type == NodeType::ViewSelector) {
            id = kind_selector(entry, scope, item.type == NodeType::Pin ? "pin" : "align");
        } else {
            continue;
        }
        if (!id) {
            return std::nullopt;
        }
        ids.push_back(std::move(*id));
    }
    if (item.type == NodeType::Pin) {
        if (const Node* end = item.child(NodeType::FlowEnd)) {
            if (ids.empty()) {
                return std::nullopt;
            }
            return PinEndHint { std::move(ids),
                text(*end->first_child()) == "first" ? FlowEnd::First : FlowEnd::Last };
        }
        if (const Node* placement = item.child(NodeType::Placement)) {
            auto word = text(*placement->first_child());
            if (ids.size() < 2) {
                return std::nullopt;
            }
            Placement p = word == "below" ? Placement::Below
                : word == "above"         ? Placement::Above
                : word == "left"          ? Placement::LeftOf
                                          : Placement::RightOf;
            return PinHint { ids[0], p, ids[1] };
        }
        auto [x, y] = coord(item.child(NodeType::Coord));
        if (ids.empty() || !x || !y) {
            return std::nullopt;
        }
        PinAtHint h { ids[0], *x, *y, std::nullopt, std::nullopt };
        const Node* size = item.child(NodeType::Size);
        auto [w, hgt] = coord(size ? size->child(NodeType::Coord) : nullptr);
        if (w && hgt) {
            h.width = w;
            h.height = hgt;
        }
        return h;
    }
    if (item.type == NodeType::Resize) {
        auto [w, h] = coord(item.child(NodeType::Coord));
        if (ids.empty() || !w || !h) {
            return std::nullopt;
        }
        if (*w <= 0 || *h <= 0) {
            report(Severity::Error, span(*item.child(NodeType::Coord)), kNoSize);
            return std::nullopt;
        }
        return SizeHint { ids[0], *w, *h };
    }
    if (item.type == NodeType::Rotate) {
        const Node* degrees = item.child(NodeType::Number);
        if (ids.empty() || !degrees) {
            return std::nullopt;
        }
        return RotateHint { ids[0], to_number(text(*degrees)) };
    }
    if (item.type == NodeType::Align) {
        const Node* axis = item.child(NodeType::Axis);
        // No axis: across the flow of the level the elements sit in, one layer in a layered view.
        if (!axis) {
            return AlignHint { ids, Axis::Across };
        }
        return AlignHint { ids, text(*axis) == "vertically" ? Axis::Vertical : Axis::Horizontal };
    }
    return OrderHint { ids };
}

} // namespace dd::dsl::lowering

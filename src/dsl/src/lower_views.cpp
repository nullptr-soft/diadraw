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

    for (const auto& item : body->children) {
        switch (item.type) {
        case NodeType::Include:
        case NodeType::Exclude: {
            bool include = item.type == NodeType::Include;
            if (include) {
                saw_include = true;
            }
            auto& into = include ? view.include : view.exclude;
            for (const auto& s : item.children) {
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
                    selector = kind_selector(s, scope);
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
            LayoutOptions layout;
            bool known = true;
            if (const Node* algorithm = item.child(NodeType::Algorithm)) {
                layout.algorithm = std::string(text(*algorithm));
                known = is_layout_algorithm(layout.algorithm);
                if (!known) {
                    std::string names;
                    for (std::string_view a : kLayoutAlgorithms) {
                        names += (names.empty() ? "" : ", ") + std::string(a);
                    }
                    report(Severity::Warning, span(*algorithm),
                        "Unknown layout \"" + layout.algorithm + "\"; using "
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
                    layout.direction = direction_named(text(*dir)).value_or(Direction::Down);
                }
            }
            if (spacing) {
                if (const Node* n = spacing->child(NodeType::Number)) {
                    layout.spacing = to_number(text(*n));
                }
            }
            if (known || !layout_known) {
                view.layout = std::move(layout);
                src.layout = span(item);
                layout_known = known;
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
            break;
        case NodeType::ViewNote:
        case NodeType::ViewText:
        case NodeType::ViewBox:
        case NodeType::ViewLegend: {
            if (auto d = decoration(item, scope)) {
                if (d->name) {
                    bool taken = false;
                    for (const auto& other : view.decorations) {
                        taken = taken || other.name == d->name;
                    }
                    if (taken) {
                        report(Severity::Error, span(*item.child(NodeType::Name)),
                            "Duplicate decoration \"" + *d->name + "\" in view \"" + id + "\"");
                        break;
                    }
                }
                view.decorations.push_back(std::move(*d));
                src.decorations.push_back(span(item));
                if (const Node* look = item.child(NodeType::StyleBody)) {
                    src.decoration_looks.push_back(span(*look));
                }
            }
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
        // A scenario's view with no `layout` is a sequence diagram; with a box layout it draws the
        // messages as numbered lines between the participants' boxes, always numbered.
        const Node* of = node.child(NodeType::QualifiedName);
        if (!src.layout) {
            view.layout.algorithm = "sequence";
        }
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
        check_container_layouts(id, src);
        result_.source_map.views[id] = std::move(src);
    }
    connector_labels_.clear();
}

void Lowering::check_repeated_hint(const LayoutHint& hint, const Node& item, HintsSaid& said)
{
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
    // Sized by the other spelling too: a key no hint's index can be. Which one is drawn depends on
    // the layout, not on the order: a fixed layout draws the pin's size, the others the `size`.
    constexpr std::size_t kSizedBySize = std::variant_size_v<LayoutHint>;
    constexpr std::size_t kSizedByPin = kSizedBySize + 1;
    const bool by_pin = pin && std::get<PinAtHint>(hint).width.has_value();
    const bool by_size = std::holds_alternative<SizeHint>(hint);
    bool both = false; // the first of its spelling to size an element the other spelling sizes
    if (by_pin || by_size) {
        both = said.emplace(by_pin ? kSizedByPin : kSizedBySize, *target).second
            && said.contains({ by_pin ? kSizedBySize : kSizedByPin, *target });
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
    if (!kind_bases_) {
        kind_bases_ = library::builtin_kind_bases(result_.model.libraries);
    }
    const ScenarioLines drawn = scenario_message_lines(
        model(), ViewResolver(model(), *view, *kind_bases_).members(), *scenario);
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
    if (!kind_bases_) {
        kind_bases_ = library::builtin_kind_bases(result_.model.libraries);
    }
    // Which elements the view draws decides most cases, as resolve_view does: an end is drawn at
    // its nearest drawn ancestor, and not at all where that is only an outline (`include **`).
    const ViewMembers members = ViewResolver(model(), *view, *kind_bases_).members();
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
                if (auto r = resolve_view(model(), view_id, *kind_bases_)) {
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
            drawn.push_back({ i, &cut, target ? std::move(*target) : rel->target.element });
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
        report(Severity::Warning, span(node),
            "No library is used as \"" + kind.substr(0, kind.find(':')) + "\"; add `use` for it");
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
    const Node& node, const std::vector<std::string>& scope)
{
    KindSelector selector;
    const Node* kind_node = node.child(NodeType::QualifiedName);
    if (auto path = qualified(kind_node); path && !path->empty()) {
        selector.kind = written(*kind_node);
        if (!known_kind(*selector.kind)) {
            std::string message;
            if (auto found = resolve(*path, scope); found) {
                message = "\"" + *selector.kind
                    + "\" is an element; before `tag` a selector takes a kind, such as container";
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
    if (const Node* tag = node.child(NodeType::Tag)) {
        if (const Node* value = tag->child(NodeType::String)) {
            selector.tag = unquote(text(*value));
        }
    }
    if (!selector.kind && !selector.tag) {
        return std::nullopt;
    }
    return selector.text();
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
    if (!kind_bases_) {
        kind_bases_ = library::builtin_kind_bases(result_.model.libraries);
    }
    const ViewMembers members = ViewResolver(result_.model, view, *kind_bases_).members();
    // What `include` picks before `exclude` takes any: with no `exclude`, what the view draws.
    std::optional<ViewMembers> picked;
    if (!view.exclude.empty() && !view.include.empty()) {
        View unexcluded = view;
        unexcluded.exclude.clear();
        picked = ViewResolver(result_.model, unexcluded, *kind_bases_).members();
    }
    // At the first `include`, which a fix changes or removes.
    const auto first = std::ranges::find_if(src.selectors, &SelectorSource::include);
    const Span include_at = first != src.selectors.end() ? first->statement : span(at);
    for (const auto& id : participants) {
        if (!result_.model.elements.contains(id) || members.shown.contains(id)) {
            continue;
        }
        const bool excluded
            = !view.exclude.empty() && (view.include.empty() || picked->shown.contains(id));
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
    if (!kind_bases_) {
        kind_bases_ = library::builtin_kind_bases(result_.model.libraries);
    }
    if (!kind_bases_->closed) {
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
    KindCheck closed(model, *kind_bases_,
        [this](const std::string& kind) { return kind_bases_->is_closed(kind); });
    for (const auto& e : model.elements) {
        if (!parents.contains(e.id) || viewed.contains(e.id) || !closed(e)) {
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
    if (!kind_bases_) {
        kind_bases_ = library::builtin_kind_bases(result_.model.libraries);
    }
    KindCheck is_loop(result_.model, *kind_bases_,
        [this](const std::string& kind) { return library_kind_outline(kind) == "looplimit"; });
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
    if (!kind_bases_) {
        kind_bases_ = library::builtin_kind_bases(uses);
    }
    const auto idle = ViewResolver(result_.model, view, *kind_bases_)
                          .idle_selectors(&scope_children(view.scope));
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
        if (!kind_bases_) {
            kind_bases_ = library::builtin_kind_bases(result_.model.libraries);
        }
        const View everything;
        all_elements_ = ViewResolver(result_.model, everything, *kind_bases_).selector_candidates();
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
    } else if (!anchored && d.kind != DecorationKind::Box) {
        message += ": to attach the " + what + " to the element, write " + what + " "
            + quote(*d.text) + " below " + *d.name;
    } else {
        message += ": give the " + what + " another name";
    }
    report(Severity::Warning, span(*item.child(NodeType::Name)), message);
}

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
        const Node* size = item.child(NodeType::Size);
        auto [w, h] = coord(size ? size->child(NodeType::Coord) : nullptr);
        if (w && h) {
            d.width = w;
            d.height = h;
        }
    }
    if (d.kind == DecorationKind::Box && d.around.empty() && !(d.at && d.width)) {
        return std::nullopt;
    }
    const Node* body = item.child(NodeType::StyleBody);
    const auto& keys
        = d.kind == DecorationKind::Legend ? legend_style_keys() : decoration_style_keys();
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
            // Unlike a style block's, a decoration's keys come from no import: one it does not draw
            // is a mistake, and is left out.
            if (std::find(keys.begin(), keys.end(), k) == keys.end()) {
                const std::string what
                    = (d.kind == DecorationKind::Legend ? "A legend" : "A note, text or box")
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
    return d;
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
            report(Severity::Error, span(*end), unknown_element(written(*end)));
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
    for (std::size_t i = 0; i < view->hints.size() && i < src.hints.size(); ++i) {
        if (std::holds_alternative<DirectionHint>(view->hints[i])) {
            flows.push_back(i);
        }
    }
    if (flows.empty()) {
        return;
    }
    const std::string& algorithm = view->layout.algorithm;
    if (is_layout_algorithm(algorithm) && algorithm != "layered") {
        const bool directed = algorithm != "fixed" && algorithm != "sequence"
            && algorithm != "radial" && algorithm != "force";
        for (std::size_t i : flows) {
            report(Severity::Warning, src.hints[i],
                "Only the layered layout flows a container its own way; this view's `" + algorithm
                    + "` "
                    + (directed ? "flows every container the view's way" : "has no direction"));
        }
        return;
    }
    // What the view draws decides the rest, as resolve_view does.
    if (!kind_bases_) {
        kind_bases_ = library::builtin_kind_bases(result_.model.libraries);
    }
    auto resolved = resolve_view(model(), view_id, *kind_bases_);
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
                                  : "`layout layered direction " + word + "`"));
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
    std::vector<ElementId> ids;
    for (const Node* ref : item.all(NodeType::QualifiedName)) {
        auto id = resolve_element(*ref, scope);
        if (!id) {
            return std::nullopt;
        }
        ids.push_back(*id);
    }
    if (item.type == NodeType::Pin) {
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
            report(Severity::Error, span(*item.child(NodeType::Coord)),
                "A size must be wider and taller than 0");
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
        return AlignHint { ids,
            axis && text(*axis) == "vertically" ? Axis::Vertical : Axis::Horizontal };
    }
    return OrderHint { ids };
}

} // namespace dd::dsl::lowering

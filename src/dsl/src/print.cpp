// Port of packages/dsl/src/print.ts.

#include "diadraw/dsl/print.hpp"

#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <unordered_map>

#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/names.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/library/builtin.hpp"

namespace dd::dsl {

namespace {

    constexpr std::string_view kIndent = "  ";

    std::string indent(int depth)
    {
        std::string out;
        for (int i = 0; i < depth; ++i) {
            out += kIndent;
        }
        return out;
    }

    /// The part of an item's style it writes inline: for one imported from draw.io, what the blocks
    /// ImportedLooks folds under it (tag, kind-and-tag and naming blocks) do not already say, with
    /// the libraries' kinds as a view resolves them. `looks` is the model's, made here when the
    /// caller has none.
    template <class T>
    std::optional<Style> own_style(const T& item, const Model* model, ImportedLooks* looks)
    {
        if (!item.style || !model || !keeps_inline_look(item.properties)) {
            return item.style;
        }
        std::optional<ImportedLooks> made;
        if (!looks) {
            looks = &made.emplace(
                model->styles, model->kinds, library::builtin_kind_bases(model->libraries));
        }
        const std::optional<Style> shared = looks->look(item, std::nullopt);
        if (!shared) {
            return item.style;
        }
        Style own;
        for (const auto& [k, v] : *item.style) {
            if (const std::string* said = shared->find(k); !said || *said != v) {
                own.set(k, v);
            }
        }
        if (own.empty()) {
            return std::nullopt; // the blocks say it all, and make the item styled
        }
        return own;
    }

    /// ` style "…"` and one ` prop "key" "value"` per property.
    template <class T>
    std::string print_extras(const T& item, const Model* model, ImportedLooks* looks)
    {
        std::string out;
        // An empty style still marks the item as styled (drawn as its own shape), so it is printed,
        // unless the blocks of an imported item give it all.
        if (const auto style = own_style(item, model, looks)) {
            out += " style " + quote(print_style_text(*style));
        }
        for (const auto& [k, v] : item.properties) {
            out += " prop " + quote(k) + " " + quote(v);
        }
        return out;
    }

    std::string num(double d) { return format_number(d); }

} // namespace

bool is_identifier(std::string_view s) { return is_name(s); }

std::string local_name(const Element& element)
{
    if (element.parent && element.id.size() > element.parent->size() + 1
        && element.id.compare(0, element.parent->size(), *element.parent) == 0
        && element.id[element.parent->size()] == '.') {
        return element.id.substr(element.parent->size() + 1);
    }
    auto dot = element.id.rfind('.');
    return dot == std::string::npos ? element.id : element.id.substr(dot + 1);
}

std::string print_use(const LibraryUse& use)
{
    std::string alias = use.alias == default_library_alias(use.name) ? "" : " as " + use.alias;
    return "use " + quote(library_spec(use)) + alias;
}

std::string print_endpoint(const Endpoint& e)
{
    return e.relationship ? *e.relationship : e.element; // a line on a line names the line
}

namespace {

    std::string element_head(
        const Element& element, std::string_view indent, const Model* model, ImportedLooks* looks);
    std::string relationship_line(
        const Relationship& r, std::string_view indent, const Model* model, ImportedLooks* looks);

} // namespace

std::string print_element_head(const Element& element, std::string_view indent, const Model* model)
{
    return element_head(element, indent, model, nullptr);
}

std::string print_relationship(const Relationship& r, std::string_view indent, const Model* model)
{
    return relationship_line(r, indent, model, nullptr);
}

namespace {

    std::string element_head(
        const Element& element, std::string_view indent, const Model* model, ImportedLooks* looks)
    {
        std::string local = local_name(element);
        std::string line = local + " = " + element.kind;
        if (element.name != local) {
            line += " " + quote(element.name);
        }
        for (const auto& c : element.classifiers) {
            line += " classifier " + quote(c);
        }
        if (element.shape) {
            line += " shape " + *element.shape;
        }
        if (element.on) {
            line += " on "
                + (model ? name_in_scope(*model, scope_prefixes(element.parent.value_or("")),
                               *element.on, NameUse::Reference)
                         : *element.on);
        }
        if (element.on_relationship) {
            line += " on " + *element.on_relationship;
        }
        // Before `in`, whose list of groups goes on to the line's next words.
        for (const auto& fact : element.facts) {
            line += print_fact(fact, model, element.parent.value_or(""));
        }
        if (auto in = print_in(element.member_of, model,
                element.parent ? std::string_view(*element.parent) : std::string_view())) {
            line += " " + *in;
        }
        for (const auto& tag : element.tags) {
            line += " tag " + quote(tag);
        }
        if (element.description) {
            line += " description " + quote_lines(*element.description, indent);
        }
        line += print_extras(element, model, looks);
        // A compartment's lines go one to a line under the head, as its box shows them.
        for (const auto& c : element.compartments) {
            for (const auto& text : c.lines) {
                line += '\n';
                line += indent;
                line += kIndent;
                line += c.name;
                line += ' ';
                line += quote(text);
            }
        }
        return line;
    }

} // namespace

std::string print_fact(const Fact& fact, const Model* model, std::string_view scope)
{
    std::string out;
    for (const auto& value : fact.values) {
        out += ' ';
        out += fact.name;
        out += ' ';
        // Bare only what reads back as the one value; anything else as a text, which the check
        // reports.
        if (fact.value_kind == FactValueKind::Element && model) {
            std::string bare
                = name_in_scope(*model, scope_prefixes(scope), value, NameUse::Reference);
            out += is_word_name(bare) ? bare : quote(value);
        } else if (fact.value_kind != FactValueKind::Text && is_word_name(value)) {
            out += value;
        } else {
            out += quote(value);
        }
    }
    return out;
}

std::optional<std::string> print_in(
    const std::vector<ElementId>& groups, const Model* model, std::string_view scope)
{
    if (groups.empty()) {
        return std::nullopt;
    }
    std::vector<std::pair<std::string, const ElementId*>> names; // as written, and the group's id
    names.reserve(groups.size());
    std::vector<std::string_view> prefixes;
    if (model) {
        prefixes = scope_prefixes(scope);
    }
    for (const auto& g : groups) {
        names.emplace_back(model ? name_in_scope(*model, prefixes, g, NameUse::Reference) : g, &g);
    }
    // After the first group a clause's word would end the list, so a group whose full id is such a
    // word goes first (put_clause_word_first) and any other written like one by a longer path.
    if (auto word = std::find_if(
            names.begin(), names.end(), [](const auto& n) { return ends_a_group_list(*n.second); });
        word != names.end()) {
        std::rotate(names.begin(), word, word + 1);
    }
    std::string out = "in";
    for (std::size_t i = 0; i < names.size(); ++i) {
        out += ' ';
        if (i == 0 || !ends_a_group_list(names[i].first)) {
            out += names[i].first;
        } else if (model) {
            out += name_in_scope(*model, prefixes, *names[i].second, NameUse::LaterGroup);
        } else {
            out += *names[i].second;
        }
    }
    return out;
}

std::optional<std::string> print_end(std::string_view keyword, const RelationshipEnd& end)
{
    if (end.empty()) {
        return std::nullopt;
    }
    std::string out(keyword);
    if (end.role) {
        out += " " + quote(*end.role);
    }
    if (end.multiplicity) {
        out += " multiplicity " + quote(*end.multiplicity);
    }
    if (end.navigable) {
        out += *end.navigable ? " navigable" : " not navigable";
    }
    if (end.aggregation == Aggregation::Composite) {
        out += " composite";
    }
    if (end.aggregation == Aggregation::Shared) {
        out += " shared";
    }
    if (end.owned) {
        out += " owned";
    }
    for (const auto& q : end.qualifiers) {
        out += " qualifier " + quote(q);
    }
    return out;
}

std::string print_arrow(const Relationship& r)
{
    if (!r.kind) {
        return r.bidirectional ? "<->" : "->";
    }
    if (*r.kind == kAsyncKind && !r.bidirectional) {
        return "->>";
    }
    return (r.bidirectional ? "<-[" : "-[") + *r.kind + "]->";
}

namespace {

    std::string relationship_line(
        const Relationship& r, std::string_view indent, const Model* model, ImportedLooks* looks)
    {
        std::string line
            = print_endpoint(r.source) + " " + print_arrow(r) + " " + print_endpoint(r.target);
        // A derived id (`a->b`, `a->b#2`) is never a name, so a name is always an explicit id.
        // Other ids that are not names cannot be written and come back derived.
        if (is_identifier(r.id)) {
            line = r.id + " = " + line;
        }
        if (r.label) {
            line += " " + quote(*r.label);
        }
        for (const auto& c : r.classifiers) {
            line += " classifier " + quote(c);
        }
        for (const auto& fact : r.facts) {
            line += print_fact(fact);
        }
        for (const auto& tag : r.tags) {
            line += " tag " + quote(tag);
        }
        if (auto in = print_in(r.member_of)) {
            line += " " + *in;
        }
        line += print_extras(r, model, looks);
        // Each end goes on a line of its own under the head, as the two ends of the line are drawn.
        for (const auto& end :
            { print_end("source", r.source_end), print_end("target", r.target_end) }) {
            if (!end) {
                continue;
            }
            line += '\n';
            line += indent;
            line += kIndent;
            line += *end;
        }
        return line;
    }

} // namespace

std::string route_ends(const Model& model, const Relationship& r)
{
    // As RouteNumbers counts, for one line: up to it, with nothing to allocate.
    int n = 0;
    for (const auto& other : model.relationships) {
        if ((other.source == r.source && other.target == r.target)
            || (other.bidirectional && other.source == r.target && other.target == r.source)) {
            ++n;
        }
        if (other.id == r.id) {
            break;
        }
    }
    std::string out = print_endpoint(r.source) + " -> " + print_endpoint(r.target);
    if (n > 1) {
        out += " #" + std::to_string(n);
    }
    return out;
}

std::string route_ends(const Relationship& r, const RouteNumbers& numbers)
{
    std::string out = print_endpoint(r.source) + " -> " + print_endpoint(r.target);
    if (int n = numbers.of(r.id); n > 1) {
        out += " #" + std::to_string(n);
    }
    return out;
}

std::string route_reference(const Model& model, const RelationshipId& id)
{
    if (is_identifier(id)) {
        return id;
    }
    const Relationship* r = model.relationships.find(id);
    return r ? route_ends(model, *r) : quote(id);
}

std::string route_ends_key(const Endpoint& from, const Endpoint& to)
{
    // A line's name is not an element's id: it takes a mark of its own, as `\1`.
    std::string key;
    auto put = [&key](const Endpoint& e) {
        if (e.relationship) {
            (key += '\1') += *e.relationship;
        } else {
            key += e.element;
        }
    };
    put(from);
    key += '\0';
    put(to);
    return key;
}

std::size_t lines_between(const Model& model, const Relationship& line)
{
    std::size_t n = 0;
    for (const auto& r : model.relationships) {
        if ((r.source == line.source && r.target == line.target)
            || (r.bidirectional && r.source == line.target && r.target == line.source)) {
            ++n;
        }
    }
    return n;
}

op::RenameRelationships name_routed_lines(const Model& model)
{
    // The unnamed lines a view's hint names, first: most models have none, and need no count.
    std::set<std::string, std::less<>> hinted;
    for (const auto& view : model.views) {
        for (const auto& hint : view.hints) {
            if (const RelationshipId* line = hint_line(hint); line && !is_identifier(*line)) {
                hinted.insert(*line);
            }
        }
    }
    if (hinted.empty()) {
        return { };
    }
    // How many lines a route by its ends finds, by its ends, as RouteNumbers counts them.
    std::unordered_map<std::string, int> count;
    for (const auto& r : model.relationships) {
        ++count[route_ends_key(r.source, r.target)];
        if (r.bidirectional && !(r.source == r.target)) {
            ++count[route_ends_key(r.target, r.source)];
        }
    }
    std::set<std::string, std::less<>> routed;
    for (const auto& id : hinted) {
        if (const Relationship* r = model.relationships.find(id);
            r && count[route_ends_key(r->source, r->target)] > 1) {
            routed.insert(id);
        }
    }
    if (routed.empty()) {
        return { };
    }

    // Nor a name given here already.
    NameSet taken = taken_line_names(model);
    std::map<std::string, std::string, std::less<>> names;
    for (const auto& r : model.relationships) {
        if (!routed.contains(r.id)) {
            continue;
        }
        // From the label, else the ends; an accented label folds its accents (`Prüfen` is
        // `Prufen`).
        std::string name = routed_line_name(model, r, taken);
        taken.insert(name);
        names.emplace(r.id, std::move(name));
    }
    return rederive_relationship_ids(model, names);
}

namespace {
    /// Whether a view has a route a print writes by its ends, so that RouteNumbers is worth
    /// building.
    bool routes_by_ends(const View& view)
    {
        return std::any_of(view.hints.begin(), view.hints.end(), [](const LayoutHint& h) {
            const RelationshipId* line = hint_line(h);
            return line && !is_identifier(*line);
        });
    }
} // namespace

RouteNumbers::RouteNumbers(const Model& model)
{
    for (const auto& r : model.relationships) {
        add(r);
    }
}

void RouteNumbers::add(const Relationship& line)
{
    Numbers n;
    n.forward = ++count_[route_ends_key(line.source, line.target)];
    n.back = line.bidirectional && !(line.source == line.target)
        ? ++count_[route_ends_key(line.target, line.source)]
        : n.forward;
    number_.insert_or_assign(line.id, n);
}

int RouteNumbers::of(std::string_view id) const
{
    auto it = number_.find(id);
    return it == number_.end() ? 1 : it->second.forward;
}

int RouteNumbers::back(std::string_view id) const
{
    auto it = number_.find(id);
    return it == number_.end() ? 1 : it->second.back;
}

std::string route_reference(
    const Model& model, const RelationshipId& id, const RouteNumbers& numbers)
{
    if (is_identifier(id)) {
        return id;
    }
    const Relationship* r = model.relationships.find(id);
    return r ? route_ends(*r, numbers) : quote(id);
}

namespace {
    /// A layout hint; a route by its ends counted with `numbers`, or alone without them.
    std::string hint_text(const LayoutHint& hint, const Model& model, const RouteNumbers* numbers)
    {
        if (const auto* h = std::get_if<PinHint>(&hint)) {
            std::string_view placement = h->placement == Placement::Below ? "below"
                : h->placement == Placement::Above                        ? "above"
                : h->placement == Placement::LeftOf                       ? "left of"
                                                                          : "right of";
            return "pin " + h->element + " " + std::string(placement) + " " + h->reference;
        }
        if (const auto* h = std::get_if<PinAtHint>(&hint)) {
            std::string out = "pin " + h->element + " at " + num(h->x) + ", " + num(h->y);
            if (h->width && h->height) {
                out += " size " + num(*h->width) + ", " + num(*h->height);
            }
            return out;
        }
        if (const auto* h = std::get_if<RouteHint>(&hint)) {
            std::string line = "route "
                + (numbers ? route_reference(model, h->relationship, *numbers)
                           : route_reference(model, h->relationship));
            if (!h->points.empty()) {
                std::vector<std::string> pts;
                for (const auto& p : h->points) {
                    pts.push_back(num(p.x) + ", " + num(p.y));
                }
                line += " via " + join(pts, " ");
            }
            if (h->exit) {
                line += " from " + num(h->exit->x) + ", " + num(h->exit->y);
            }
            if (h->entry) {
                line += " to " + num(h->entry->x) + ", " + num(h->entry->y);
            }
            return line;
        }
        if (const auto* h = std::get_if<AlignHint>(&hint)) {
            return "align " + join(h->elements, " ") + " "
                + (h->axis == Axis::Vertical ? "vertically" : "horizontally");
        }
        if (const auto* h = std::get_if<SizeHint>(&hint)) {
            return "size " + h->element + " " + num(h->width) + ", " + num(h->height);
        }
        if (const auto* h = std::get_if<RotateHint>(&hint)) {
            return "rotate " + h->element + " " + num(h->degrees);
        }
        if (const auto* h = std::get_if<DirectionHint>(&hint)) {
            return "layout of " + h->element + " direction "
                + std::string(direction_name(h->direction));
        }
        if (const auto* h = std::get_if<ConnectorHint>(&hint)) {
            return "connector " + quote(h->label) + " "
                + (numbers ? route_reference(model, h->relationship, *numbers)
                           : route_reference(model, h->relationship));
        }
        return "order " + join(std::get<OrderHint>(hint).elements, " ");
    }
} // namespace

std::string print_hint(const LayoutHint& hint, const Model& model)
{
    return hint_text(hint, model, nullptr);
}

std::string print_hint(const LayoutHint& hint, const Model& model, const RouteNumbers& numbers)
{
    return hint_text(hint, model, &numbers);
}

std::string print_decoration(const Decoration& d)
{
    std::string out(decoration_word(d.kind));
    if (d.name) {
        out += " " + *d.name;
    }
    if (d.text && d.kind != DecorationKind::Legend) {
        out += " " + quote(*d.text); // a legend has none
    }
    if (d.placement && d.reference) {
        std::string_view placement = *d.placement == Placement::Below ? "below"
            : *d.placement == Placement::Above                        ? "above"
            : *d.placement == Placement::LeftOf                       ? "left of"
                                                                      : "right of";
        out += " " + std::string(placement) + " " + *d.reference;
    } else if (!d.around.empty()) {
        out += " around " + join(d.around, " ");
    } else if (d.at) {
        out += " at " + num(d.at->x) + ", " + num(d.at->y);
        if (d.width && d.height) {
            out += " size " + num(*d.width) + ", " + num(*d.height);
        }
    }
    if (d.style && !d.style->empty()) {
        // On the decoration's line while that stays short; otherwise one key to a line, as a style
        // rule's block is written. A decoration is printed inside a view, one indent deep.
        constexpr std::size_t kLineWidth = 100;
        const std::string line = " { " + print_style_entries(*d.style) + " }";
        if (kIndent.size() + out.size() + line.size() <= kLineWidth) {
            return out + line;
        }
        out += " {";
        for (const auto& [k, v] : *d.style) {
            out += "\n" + indent(2) + print_style_entry(k, v);
        }
        out += "\n" + std::string(kIndent) + "}";
    }
    return out;
}

std::string step_name(const Model& model, std::string_view scope, const ElementId& id)
{
    return name_in_scope(model, scope_prefixes(scope), id, NameUse::Step);
}

void print_sequence(const std::vector<SequenceItem>& items, int depth,
    std::vector<std::string>& out, const std::function<std::string(const std::string&)>& name_of)
{
    std::string pad = indent(depth);
    auto name = [&](const std::string& id) { return name_of ? name_of(id) : id; };
    auto names = [&](const std::vector<std::string>& ids) {
        std::vector<std::string> out_names;
        out_names.reserve(ids.size());
        for (const auto& id : ids) {
            out_names.push_back(name(id));
        }
        return join(out_names, " ");
    };
    auto label
        = [](const std::optional<std::string>& l) { return l ? " " + quote(*l) : std::string(); };
    for (const auto& item : items) {
        if (const auto* m = std::get_if<SequenceMessage>(&item)) {
            std::string_view arrow = m->style == MessageStyle::Async ? "->>"
                : m->style == MessageStyle::Reply                    ? "-->"
                                                                     : "->";
            auto end = [&](MessageEnd kind, const ElementId& id, bool source) -> std::string {
                switch (kind) {
                case MessageEnd::Lost:
                    return "lost";
                case MessageEnd::Found:
                    return "found";
                case MessageEnd::Gate:
                    return source ? "[" : "]";
                case MessageEnd::Lifeline:
                    break;
                }
                return name(id);
            };
            out.push_back(pad + (m->name ? *m->name + " = " : std::string())
                + end(m->from_end, m->from, true) + " " + std::string(arrow)
                + (m->create ? " new " : " ") + end(m->to_end, m->to, false) + label(m->label));
        } else if (const auto* gone = std::get_if<SequenceDestroy>(&item)) {
            out.push_back(pad + "destroy " + name(gone->element));
        } else if (const auto* co = std::get_if<SequenceCoregion>(&item)) {
            out.push_back(pad + "coregion over " + name(co->element) + " {");
            print_sequence(co->items, depth + 1, out, name_of);
            out.push_back(pad + "}");
        } else if (const auto* cont = std::get_if<SequenceContinuation>(&item)) {
            out.push_back(
                pad + "continuation " + quote(cont->label) + " over " + names(cont->over));
        } else if (const auto* inv = std::get_if<SequenceInvariant>(&item)) {
            out.push_back(pad + "invariant " + quote(inv->text) + " over " + name(inv->element));
        } else if (const auto* t = std::get_if<SequenceTime>(&item)) {
            out.push_back(pad + "time " + quote(t->text) + " at " + t->message);
        } else if (const auto* du = std::get_if<SequenceDuration>(&item)) {
            out.push_back(
                pad + "duration " + quote(du->text) + " from " + du->from + " to " + du->to);
        } else if (const auto* o = std::get_if<SequenceOrder>(&item)) {
            out.push_back(pad + o->before + " before " + o->after);
        } else if (const auto* a = std::get_if<SequenceActivation>(&item)) {
            out.push_back(pad + (a->activate ? "activate " : "deactivate ") + name(a->element));
        } else if (const auto* n = std::get_if<SequenceNote>(&item)) {
            if (n->position == NotePosition::Over) {
                out.push_back(pad + "note " + quote(n->text) + " over " + names(n->over));
            } else {
                out.push_back(pad + "note " + quote(n->text)
                    + (n->position == NotePosition::Left ? " left" : " right") + " of "
                    + (n->over.empty() ? std::string() : name(n->over[0])));
            }
        } else if (const auto* d = std::get_if<SequenceDivider>(&item)) {
            out.push_back(pad + "divider" + label(d->label));
        } else if (const auto* dl = std::get_if<SequenceDelay>(&item)) {
            out.push_back(pad + "delay" + label(dl->label));
        } else if (const auto* r = std::get_if<SequenceRef>(&item)) {
            out.push_back(pad + "ref " + quote(r->label) + " over " + names(r->over));
        } else if (const auto* f = std::get_if<SequenceFrame>(&item)) {
            for (std::size_t i = 0; i < f->sections.size(); ++i) {
                std::string head
                    = i == 0 ? pad + std::string(frame_kind_name(f->frame)) : pad + "} else";
                out.push_back(head + label(f->sections[i].label) + " {");
                print_sequence(f->sections[i].items, depth + 1, out, name_of);
            }
            if (f->sections.empty()) {
                out.push_back(pad + std::string(frame_kind_name(f->frame)) + " {");
            }
            out.push_back(pad + "}");
        }
    }
}

std::string print_scenario(const Scenario& scenario, int depth, const Model* model)
{
    std::string pad = indent(depth);
    auto dot = scenario.id.rfind('.');
    std::string local = dot == std::string::npos ? scenario.id : scenario.id.substr(dot + 1);
    std::string head
        = pad + local + " = scenario" + (scenario.name != local ? " " + quote(scenario.name) : "");
    if (scenario.steps.empty()) {
        return head;
    }
    std::vector<std::string> lines { head + " {" };
    // Declared in an element, its steps name elements as seen from inside it.
    std::string_view scope = dot == std::string::npos
        ? std::string_view()
        : std::string_view(scenario.id).substr(0, dot);
    std::vector<std::string_view> prefixes; // outlives print_sequence below
    std::function<std::string(const std::string&)> name;
    if (model && !scope.empty() && model->elements.contains(scope)) {
        prefixes = scope_prefixes(scope);
        // Two references fit std::function's own buffer: no allocation.
        name = [&m = *model, &prefixes](
                   const std::string& id) { return name_in_scope(m, prefixes, id, NameUse::Step); };
    }
    print_sequence(scenario.steps, depth + 1, lines, name);
    lines.push_back(pad + "}");
    return join(lines, "\n");
}

std::string print_layout(const View& view)
{
    std::string line = "layout " + view.layout.algorithm + " direction "
        + std::string(direction_name(view.layout.direction));
    if (view.layout.spacing) {
        line += " spacing " + num(*view.layout.spacing);
    }
    return line;
}

/// A selector as `include` writes it: `*`, an element, `kind`, `kind tag "t"` or `tag "t"`.
std::string print_selector(const Selector& selector)
{
    auto by = parse_kind_selector(selector);
    if (!by) {
        return selector;
    }
    std::string out = by->kind.value_or("");
    if (by->tag) {
        out += (out.empty() ? "tag " : " tag ") + quote(*by->tag);
    }
    return out;
}

namespace {

    std::string print_selectors(const std::vector<Selector>& selectors)
    {
        std::string out;
        for (const auto& s : selectors) {
            out += (out.empty() ? "" : " ") + print_selector(s);
        }
        return out;
    }

} // namespace

std::string print_view(const View& view, const Model& model)
{
    return print_view(view, model, routes_by_ends(view) ? RouteNumbers(model) : RouteNumbers());
}

std::string print_view(const View& view, const Model& model, const RouteNumbers& numbers)
{
    std::vector<std::string> lines;
    const std::optional<ElementId>& of = view.scenario ? view.scenario : view.scope;
    lines.push_back("view " + view.id + (of ? " of " + *of : "") + " {");
    std::string include = print_selectors(view.include);
    // A scenario's view shows the participants without one; another view needs it to show anything.
    if (!include.empty() || !view.scenario) {
        lines.push_back(std::string(kIndent) + "include " + (include.empty() ? "*" : include));
    }
    if (!view.exclude.empty()) {
        lines.push_back(std::string(kIndent) + "exclude " + print_selectors(view.exclude));
    }
    // A scenario's view without `layout` is a sequence, so its layout is always written.
    bool is_default = !view.scenario && view.layout.algorithm == "layered"
        && view.layout.direction == Direction::Down && !view.layout.spacing;
    if (!is_default) {
        lines.push_back(std::string(kIndent) + print_layout(view));
    }
    if (view.theme) {
        lines.push_back(std::string(kIndent) + "theme " + *view.theme);
    }
    if (view.notation) {
        lines.push_back(std::string(kIndent) + "notation " + *view.notation);
    }
    for (const auto& hint : view.hints) {
        lines.push_back(std::string(kIndent) + print_hint(hint, model, numbers));
    }
    for (const auto& d : view.decorations) {
        lines.push_back(std::string(kIndent) + print_decoration(d));
    }
    if (view.autonumber.value_or(false)) {
        lines.push_back(std::string(kIndent) + "autonumber");
    }
    lines.push_back("}");
    return join(lines, "\n");
}

std::string print_style_selector(const StyleRule& rule)
{
    std::string out;
    if (rule.target == StyleTarget::Relationships) {
        out = rule.kind ? "relationship " + *rule.kind : "relationship";
    } else if (rule.kind) {
        out = *rule.kind;
    } else if (!rule.tag) {
        out = "*";
    }
    if (rule.tag) {
        out += (out.empty() ? "" : " ") + std::string("tag ") + quote(*rule.tag);
    }
    return out;
}

std::string print_style_rule(const StyleRule& rule)
{
    std::string head = "style " + print_style_selector(rule);
    if (rule.style.empty()) {
        return head + " {}";
    }
    std::string out = head + " {";
    for (const auto& [k, v] : rule.style) {
        out += "\n" + std::string(kIndent) + print_style_entry(k, v);
    }
    return out + "\n}";
}

std::string print_theme_def(const ThemeDef& theme)
{
    std::string out = "theme " + theme.name + (theme.base ? " extends " + *theme.base : "") + " {";
    if (theme.values.empty() && theme.rules.empty()) {
        return out + "}";
    }
    for (const auto& [k, v] : theme.values) {
        out += "\n" + std::string(kIndent) + print_style_entry(k, v);
    }
    for (const auto& rule : theme.rules) {
        // The rule as the document writes it, a level in.
        out += "\n" + std::string(kIndent);
        for (char c : print_style_rule(rule)) {
            out += c;
            if (c == '\n') {
                out += kIndent;
            }
        }
    }
    return out + "\n}";
}

std::string print_kind_def(const KindDef& kind)
{
    std::string out = "kind " + kind.name + (kind.base ? " = " + *kind.base : "") + " {";
    if (!kind.shape && kind.style.empty() && kind.compartments.empty()) {
        return out + "}";
    }
    if (kind.shape) {
        out += "\n" + std::string(kIndent) + "shape " + *kind.shape;
    }
    for (const auto& c : kind.compartments) {
        out += "\n" + std::string(kIndent) + "compartment " + c;
    }
    for (const auto& [k, v] : kind.style) {
        out += "\n" + std::string(kIndent) + print_style_entry(k, v);
    }
    return out + "\n}";
}

std::string print(const Model& model, const PrintOptions& options)
{
    // A route or a connector names a line that shares its ends with another by the line's name.
    if (auto names = name_routed_lines(model); !names.renames.empty()) {
        Model named = model;
        if (apply_in_place(named, names, Inverse::Discarded)) {
            return print(named, options);
        }
        // Ids that cannot move (a line something names by an id no text derives) keep theirs; the
        // names alone are given.
        std::erase_if(names.renames,
            [](const op::RenameRelationships::Rename& r) { return !is_identifier(r.to); });
        named = model;
        if (apply_in_place(named, names, Inverse::Discarded)) {
            return print(named, options);
        }
    }
    // Children by parent id ("" for top level), in model order.
    std::map<std::string, std::vector<const Element*>, std::less<>> children;
    for (const auto& e : model.elements) {
        std::string parent = e.parent && model.elements.contains(*e.parent) ? *e.parent : "";
        children[parent].push_back(&e);
    }
    auto kids_of = [&](const std::string& id) -> const std::vector<const Element*>& {
        static const std::vector<const Element*> kNone;
        auto it = children.find(id);
        return it == children.end() ? kNone : it->second;
    };

    // What each imported item's blocks say, merged once per look.
    ImportedLooks looks(model.styles, model.kinds, library::builtin_kind_bases(model.libraries));
    std::vector<std::string> out;
    if (model.libraries) {
        for (const auto& use : *model.libraries) {
            out.push_back(print_use(use));
        }
        if (!model.libraries->empty()) {
            out.emplace_back();
        }
    }
    for (const auto& theme : model.themes) {
        out.push_back(print_theme_def(theme));
        out.emplace_back();
    }
    if (model.theme) {
        out.push_back("theme " + *model.theme);
        out.emplace_back();
    }
    for (const auto& kind : model.kinds) {
        out.push_back(print_kind_def(kind));
        out.emplace_back();
    }
    auto emit_styles = [&] {
        for (const auto& rule : model.styles) {
            out.push_back(print_style_rule(rule));
            out.emplace_back();
        }
    };
    if (!options.styles_last) {
        emit_styles();
    }

    std::function<void(const Element&, int)> emit_element;
    std::function<void(const std::vector<const Element*>&, int)> emit_context;
    // Scenarios by the element they are declared in ("" for the model block).
    std::map<std::string, std::vector<const Scenario*>, std::less<>> scenarios;
    for (const auto& s : model.scenarios) {
        auto dot = s.id.rfind('.');
        std::string parent = dot == std::string::npos ? "" : s.id.substr(0, dot);
        scenarios[model.elements.contains(parent) ? parent : ""].push_back(&s);
    }
    auto emit_scenarios = [&](const std::string& parent, int depth) {
        auto it = scenarios.find(parent);
        if (it == scenarios.end()) {
            return;
        }
        for (const Scenario* s : it->second) {
            out.push_back(print_scenario(*s, depth, &model));
        }
    };

    emit_element = [&](const Element& e, int depth) {
        std::string pad = indent(depth);
        const auto& kids = kids_of(e.id);
        if (kids.empty() && !scenarios.count(e.id)) {
            out.push_back(pad + element_head(e, pad, &model, &looks));
            return;
        }
        out.push_back(pad + element_head(e, pad, &model, &looks) + " {");
        emit_context(kids, depth + 1);
        emit_scenarios(e.id, depth + 1);
        out.push_back(pad + "}");
    };

    // Within one parent, ungrouped elements come first, then each group block in turn.
    emit_context = [&](const std::vector<const Element*>& items, int depth) {
        std::map<std::string, std::vector<const Element*>, std::less<>> by_group;
        std::vector<const Element*> ungrouped;
        std::set<std::string, std::less<>> used;
        for (const Element* e : items) {
            if (e->group) {
                by_group[*e->group].push_back(e);
                used.insert(*e->group);
            } else {
                ungrouped.push_back(e);
            }
        }
        for (const Element* e : ungrouped) {
            emit_element(*e, depth);
        }
        // Include ancestors of used groups so nesting prints correctly.
        for (const auto& g : std::set<std::string, std::less<>>(used)) {
            const Group* group = model.groups.find(g);
            for (auto p = group ? group->parent : std::nullopt; p;) {
                used.insert(*p);
                const Group* parent = model.groups.find(*p);
                p = parent ? parent->parent : std::nullopt;
            }
        }
        std::function<void(const Group&, int)> emit_group = [&](const Group& group, int d) {
            std::string pad = indent(d);
            out.push_back(pad + "group " + quote(group.name) + " {");
            auto it = by_group.find(group.id);
            if (it != by_group.end()) {
                for (const Element* e : it->second) {
                    emit_element(*e, d + 1);
                }
            }
            for (const auto& sub : model.groups) {
                if (sub.parent && *sub.parent == group.id && used.count(sub.id)) {
                    emit_group(sub, d + 1);
                }
            }
            out.push_back(pad + "}");
        };
        for (const auto& group : model.groups) {
            if (!group.parent && used.count(group.id)) {
                emit_group(group, depth);
            }
        }
    };

    out.emplace_back("model {");
    emit_context(kids_of(""), 1);
    if (!model.relationships.empty() && !model.elements.empty()) {
        out.emplace_back();
    }
    for (const auto& r : model.relationships) {
        out.push_back(std::string(kIndent) + relationship_line(r, kIndent, &model, &looks));
    }
    if (scenarios.count("") && (!model.elements.empty() || !model.relationships.empty())) {
        out.emplace_back();
    }
    emit_scenarios("", 1);
    out.emplace_back("}");

    // Worked out once for every view's routes by their ends.
    const bool by_ends = std::any_of(model.views.begin(), model.views.end(), routes_by_ends);
    const RouteNumbers numbers = by_ends ? RouteNumbers(model) : RouteNumbers();
    for (const auto& view : model.views) {
        out.emplace_back();
        out.push_back(print_view(view, model, numbers));
    }
    if (options.styles_last && !model.styles.empty()) {
        out.emplace_back();
        emit_styles();
        out.pop_back(); // the blank line after the last block
    }
    return join(out, "\n") + "\n";
}

} // namespace dd::dsl

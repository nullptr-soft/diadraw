// Port of packages/dsl/src/print.ts.

#include "diadraw/dsl/print.hpp"

#include <algorithm>
#include <functional>
#include <map>
#include <set>

#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/names.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/model/views.hpp"

namespace dd::dsl {

namespace {

    constexpr std::string_view kIndent = "  ";

    /// The indentation of a line `depth` blocks in.
    std::string indent(int depth)
    {
        std::string out;
        for (int i = 0; i < depth; ++i) {
            out += kIndent;
        }
        return out;
    }

    /// A number as the language writes it, never with an exponent.
    std::string num(double d) { return plain_number(d); }

    /// ` style "…"` and one ` prop "key" "value"` per property.
    template <class T> std::string extras(const T& item)
    {
        std::string out;
        // Only a model made without a text has a style here, which the text's check then reports.
        if (item.style) {
            out += " style " + quote(print_style_text(*item.style));
        }
        for (const auto& [k, v] : item.properties) {
            out += " prop " + quote(k) + " " + quote(v);
        }
        return out;
    }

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

namespace {

    /// The head of the `model` block: `model`, then the model's title and description when it
    /// has them (`model "Shop" description "…"`).
    std::string print_model_head(const Model& model)
    {
        std::string head = "model";
        if (model.title) {
            head += " " + quote(*model.title);
        }
        if (model.description) {
            head += " description " + quote_lines(*model.description, { });
        }
        return head;
    }

} // namespace

std::string print_use(const LibraryUse& use)
{
    std::string alias = use.alias == default_library_alias(use.name) ? "" : " as " + use.alias;
    return "import " + quote(use.spec()) + alias;
}

std::string print_endpoint(const Endpoint& e)
{
    return e.relationship ? *e.relationship : e.element; // a line on a line names the line
}

std::string Printer::element_head(const Element& element, std::string_view indent)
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
            + (model_ ? model_->name_in_scope(scope_prefixes(element.parent.value_or("")),
                            *element.on, NameUse::Reference)
                      : *element.on);
    }
    if (element.on_relationship) {
        line += " on " + *element.on_relationship;
    }
    // Before `in`, whose list of groups goes on to the line's next words.
    for (const auto& fact : element.facts) {
        line += this->fact(fact, element.parent.value_or(""));
    }
    if (auto in = this->in(element.member_of,
            element.parent ? std::string_view(*element.parent) : std::string_view())) {
        line += " " + *in;
    }
    for (const auto& tag : element.tags) {
        line += " tag " + quote(tag);
    }
    if (element.description) {
        line += " description " + quote_lines(*element.description, indent);
    }
    line += extras(element);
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

namespace {

    /// The clauses of a fact, one for each value, each with a space before it.
    std::string fact_text(const Model* model, const Fact& fact, std::string_view scope)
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
                    = model->name_in_scope(scope_prefixes(scope), value, NameUse::Reference);
                // `.db` (root_anchored) reads back as the element too.
                const auto anchored = root_anchored(bare);
                out += is_word_name(anchored.value_or(bare)) ? bare : quote(value);
            } else if (fact.value_kind != FactValueKind::Text && is_word_name(value)) {
                out += value;
            } else {
                out += quote(value);
            }
        }
        return out;
    }

    /// The `in` clause that lists `groups`, as short as `scope` allows, or nothing without any.
    std::optional<std::string> in_text(
        const Model* model, const std::vector<ElementId>& groups, std::string_view scope)
    {
        if (groups.empty()) {
            return std::nullopt;
        }
        std::vector<std::pair<std::string, const ElementId*>>
            names; // as written, and the group's id
        names.reserve(groups.size());
        std::vector<std::string_view> prefixes;
        if (model) {
            prefixes = scope_prefixes(scope);
        }
        for (const auto& g : groups) {
            names.emplace_back(
                model ? model->name_in_scope(prefixes, g, NameUse::Reference) : g, &g);
        }
        std::string out = "in";
        // After the first group a clause's word would end the list, so a group written like one
        // is written by a longer path there, or from the top level (`.source`).
        for (std::size_t i = 0; i < names.size(); ++i) {
            out += ' ';
            if (i == 0 || !ends_a_group_list(names[i].first)) {
                out += names[i].first;
            } else if (model) {
                out += model->name_in_scope(prefixes, *names[i].second, NameUse::LaterGroup);
            } else {
                out += anchored_at_root(*names[i].second); // a whole id that is a clause's word
            }
        }
        return out;
    }

} // namespace

std::string Printer::fact(const Fact& fact, std::string_view scope) const
{
    return fact_text(model_, fact, scope);
}

std::optional<std::string> Printer::in(
    const std::vector<ElementId>& groups, std::string_view scope) const
{
    return in_text(model_, groups, scope);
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

std::string Printer::relationship(const Relationship& r, std::string_view indent)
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
    // A line's facts and groups name elements by their whole ids.
    for (const auto& fact : r.facts) {
        line += fact_text(nullptr, fact, { });
    }
    for (const auto& tag : r.tags) {
        line += " tag " + quote(tag);
    }
    if (auto in = in_text(nullptr, r.member_of, { })) {
        line += " " + *in;
    }
    line += extras(r);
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

std::string Printer::route_ends(const Relationship& r, std::string_view scope) const
{
    int n = 1;
    if (numbers_) {
        n = numbers_->of(r.id);
    } else if (model_) {
        // As RouteNumbers counts, for one line: up to it, with nothing to allocate.
        n = 0;
        for (const auto& other : model_->relationships) {
            if ((other.source == r.source && other.target == r.target)
                || (other.bidirectional && other.source == r.target && other.target == r.source)) {
                ++n;
            }
            if (other.id == r.id) {
                break;
            }
        }
    }
    auto end = [&](const Endpoint& e) {
        return e.relationship ? print_endpoint(e) : view_name(scope, e.element);
    };
    std::string out = end(r.source) + " -> " + end(r.target);
    if (n > 1) {
        out += " #" + std::to_string(n);
    }
    return out;
}

std::string Printer::route_reference(const RelationshipId& id, std::string_view scope) const
{
    if (is_identifier(id)) {
        return id;
    }
    const Relationship* r = model_ ? model_->relationships.find(id) : nullptr;
    return r ? route_ends(*r, scope) : quote(id);
}

void Printer::count_lines()
{
    if (model_ && !numbers_) {
        numbers_.emplace(*model_);
    }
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

std::string Printer::view_name(std::string_view scope, const ElementId& id) const
{
    if (!model_ || scope.empty() || !model_->elements.contains(id)) {
        return id;
    }
    const auto prefixes = scope_prefixes(scope);
    return model_->resolve_in_scope(prefixes, id) == id ? id : anchored_at_root(id);
}

std::string Printer::hint(const LayoutHint& hint, std::string_view scope) const
{
    auto name = [&](const ElementId& id) { return view_name(scope, id); };
    auto names = [&](const std::vector<ElementId>& ids) {
        std::string out;
        for (const auto& id : ids) {
            out += (out.empty() ? "" : " ")
                + (parse_kind_selector(id) ? print_selector(id) : name(id));
        }
        return out;
    };
    if (const auto* h = std::get_if<PinHint>(&hint)) {
        std::string_view placement = h->placement == Placement::Below ? "below"
            : h->placement == Placement::Above                        ? "above"
            : h->placement == Placement::LeftOf                       ? "left of"
                                                                      : "right of";
        return "pin " + name(h->element) + " " + std::string(placement) + " " + name(h->reference);
    }
    if (const auto* h = std::get_if<PinAtHint>(&hint)) {
        std::string out = "pin " + name(h->element) + " at " + num(h->x) + ", " + num(h->y);
        if (h->width && h->height) {
            out += " size " + num(*h->width) + ", " + num(*h->height);
        }
        return out;
    }
    if (const auto* h = std::get_if<RouteHint>(&hint)) {
        std::string line = "route " + route_reference(h->relationship, scope);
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
        if (h->axis == Axis::Across) {
            return "align " + names(h->elements);
        }
        return "align " + names(h->elements) + " "
            + (h->axis == Axis::Vertical ? "vertically" : "horizontally");
    }
    if (const auto* h = std::get_if<PinEndHint>(&hint)) {
        return "pin " + names(h->elements) + (h->end == FlowEnd::First ? " first" : " last");
    }
    if (const auto* h = std::get_if<SizeHint>(&hint)) {
        return "size " + name(h->element) + " " + num(h->width) + ", " + num(h->height);
    }
    if (const auto* h = std::get_if<RotateHint>(&hint)) {
        return "rotate " + name(h->element) + " " + num(h->degrees);
    }
    if (const auto* h = std::get_if<DirectionHint>(&hint)) {
        return "layout of " + name(h->element) + " direction "
            + std::string(direction_name(h->direction));
    }
    if (const auto* h = std::get_if<ConnectorHint>(&hint)) {
        return "connector " + quote(h->label) + " " + route_reference(h->relationship, scope);
    }
    return "order " + names(std::get<OrderHint>(hint).elements);
}

std::string print_decoration_place(
    const Decoration& d, const std::function<std::string(const std::string&)>& name_of)
{
    auto name = [&](const std::string& id) { return name_of ? name_of(id) : id; };
    if (d.placement && d.reference) {
        std::string_view placement = *d.placement == Placement::Below ? "below"
            : *d.placement == Placement::Above                        ? "above"
            : *d.placement == Placement::LeftOf                       ? "left of"
                                                                      : "right of";
        return std::string(placement) + " " + name(*d.reference);
    }
    if (!d.around.empty()) {
        std::string out = "around";
        for (const auto& id : d.around) {
            out += " " + name(id);
        }
        return out;
    }
    if (d.at) {
        return "at " + num(d.at->x) + ", " + num(d.at->y);
    }
    return { };
}

std::string print_decoration_size(const Decoration& d)
{
    return d.width && d.height ? "size " + num(*d.width) + ", " + num(*d.height) : std::string();
}

std::string print_decoration_end(const DecorationEnd& end,
    const std::function<std::string(const std::string&)>& name_of,
    const std::vector<Decoration>* decorations)
{
    if (end.decoration) {
        return end.id;
    }
    // An element is written as the view names it (Printer::view_name), and from the top level when
    // that name is a decoration's of the view, which a bare name reads as first.
    std::string written = name_of ? name_of(end.id) : end.id;
    if (decorations
        && std::any_of(decorations->begin(), decorations->end(), [&](const Decoration& o) {
               return o.kind != DecorationKind::Arrow && o.name == written;
           })) {
        return anchored_at_root(end.id);
    }
    return written;
}

std::string print_decoration_look(const Style& look, std::size_t column, std::string_view indent)
{
    std::string line = "{ " + print_style_entries(look) + " }";
    if (column + line.size() <= kLookLineWidth) {
        return line;
    }
    std::string out = "{";
    for (const auto& [k, v] : look) {
        out += "\n" + std::string(indent) + std::string(kIndent) + print_style_entry(k, v);
    }
    return out + "\n" + std::string(indent) + "}";
}

std::string print_decoration(const Decoration& d,
    const std::function<std::string(const std::string&)>& name,
    const std::vector<Decoration>* decorations)
{
    std::string out;
    if (d.kind == DecorationKind::Arrow && d.from && d.to) {
        // Written as a relationship is in the model: `[name =] memo -> api`.
        out = (d.name ? *d.name + " = " : std::string())
            + print_decoration_end(*d.from, name, decorations) + " -> "
            + print_decoration_end(*d.to, name, decorations);
    } else {
        out = decoration_word(d.kind);
        if (d.name) {
            out += " " + *d.name;
        }
    }
    if (d.text && d.kind != DecorationKind::Legend) {
        out += " " + quote(*d.text); // a legend has none
    }
    if (d.kind != DecorationKind::Arrow) { // its ends are written above
        for (const std::string& part :
            { print_decoration_place(d, name), print_decoration_size(d) }) {
            if (!part.empty()) {
                out += ' ';
                out += part;
            }
        }
    }
    if (d.style && !d.style->empty()) {
        // A decoration is printed inside a view, one indent deep.
        out += ' ';
        out += print_decoration_look(*d.style, kIndent.size() + out.size(), kIndent);
    }
    return out;
}

std::string Printer::step_name(std::string_view scope, const ElementId& id) const
{
    return model_ ? model_->name_in_scope(scope_prefixes(scope), id, NameUse::Step) : id;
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

std::string Printer::scenario(const Scenario& scenario, int depth) const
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
    if (model_ && !scope.empty() && model_->elements.contains(scope)) {
        prefixes = scope_prefixes(scope);
        // Two references fit std::function's own buffer: no allocation.
        name = [&m = *model_, &prefixes](
                   const std::string& id) { return m.name_in_scope(prefixes, id, NameUse::Step); };
    }
    print_sequence(scenario.steps, depth + 1, lines, name);
    lines.push_back(pad + "}");
    return join(lines, "\n");
}

std::string print_layout(const View& view)
{
    const LayoutOptions& layout = view.layout;
    std::string rest;
    if (layout.algorithm != view.default_algorithm()) {
        rest += " " + layout.algorithm;
    }
    if (layout.direction != Direction::Down) {
        rest += " direction " + std::string(direction_name(layout.direction));
    }
    if (layout.spacing) {
        rest += " spacing " + num(*layout.spacing);
    }
    return rest.empty() ? std::string() : "layout" + rest;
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

bool reads_as_its_tag(const Selector& before, const Selector& selector)
{
    const auto by = parse_kind_selector(selector);
    if (!by || by->kind || is_wildcard_selector(before)) {
        return false;
    }
    const auto word = parse_kind_selector(before);
    return !word || !word->tag;
}

std::vector<std::string> Printer::selector_lists(
    const std::vector<Selector>& selectors, std::string_view scope, const Selector* after) const
{
    std::vector<std::string> out(1);
    const Selector* before = after;
    for (const auto& s : selectors) {
        if (before && reads_as_its_tag(*before, s)) {
            out.emplace_back();
        }
        // An element is named for the view; a kind or a tag is no element's name.
        out.back() += (out.back().empty() ? "" : " ")
            + (parse_kind_selector(s) ? print_selector(s) : view_name(scope, s));
        before = &s;
    }
    return out;
}

std::string Printer::view(const View& view)
{
    if (routes_by_ends(view)) {
        count_lines();
    }
    std::vector<std::string> lines;
    const std::optional<ElementId>& of = view.scenario ? view.scenario : view.scope;
    lines.push_back("view " + view.id + (of ? " of " + *of : "") + " {");
    const std::string_view scope = view.names_from();
    auto name = [&](const std::string& id) { return view_name(scope, id); };
    auto write_lists = [&](const char* keyword, const std::vector<Selector>& selectors) {
        for (const auto& list : selector_lists(selectors, scope)) {
            lines.push_back(std::string(kIndent) + keyword + " " + list);
        }
    };
    if (!view.include.empty()) {
        write_lists("include", view.include);
    } else if (!view.scenario) {
        // A scenario's view shows the participants without one; another view needs it to show
        // anything.
        lines.push_back(std::string(kIndent) + "include *");
    }
    if (!view.exclude.empty()) {
        write_lists("exclude", view.exclude);
    }
    if (std::string layout = print_layout(view); !layout.empty()) {
        lines.push_back(std::string(kIndent) + layout);
    }
    if (view.theme) {
        lines.push_back(std::string(kIndent) + "theme " + *view.theme);
    }
    if (view.notation) {
        lines.push_back(std::string(kIndent) + "notation " + *view.notation);
    }
    for (const auto& hint : view.hints) {
        lines.push_back(std::string(kIndent) + this->hint(hint, scope));
    }
    for (const auto& d : view.decorations) {
        lines.push_back(std::string(kIndent) + print_decoration(d, name, &view.decorations));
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

std::string print_compartment_def(const CompartmentDef& compartment)
{
    std::string out = "compartment " + compartment.name;
    if (compartment.title) {
        out += " " + quote(*compartment.title);
    }
    if (compartment.keep_empty || compartment.corner) {
        out += " {";
        if (compartment.keep_empty) {
            out += *compartment.keep_empty ? " keepEmpty true" : " keepEmpty false";
        }
        out += compartment.corner ? " placement corner }" : " }";
    }
    return out;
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
        out += "\n" + std::string(kIndent) + print_compartment_def(c);
    }
    for (const auto& [k, v] : kind.style) {
        out += "\n" + std::string(kIndent) + print_style_entry(k, v);
    }
    return out + "\n}";
}

std::string print(const Model& model, const PrintOptions& options)
{
    // A route or a connector names a line that shares its ends with another by the line's name.
    if (auto names = LineNamer(model).name_routed_lines(); !names.renames.empty()) {
        Model named = model;
        if (apply_in_place(named, names)) {
            return print(named, options);
        }
        // Ids that cannot move (a line something names by an id no text derives) keep theirs; the
        // names alone are given.
        std::erase_if(names.renames,
            [](const op::RenameRelationships::Rename& r) { return !is_identifier(r.to); });
        named = model;
        if (apply_in_place(named, names)) {
            return print(named, options);
        }
    }
    return Printer(model).document(options);
}

std::string Printer::document(const PrintOptions& options)
{
    const Model& model = *model_;
    // The top-level elements, and the children by parent id, in model order.
    std::vector<const Element*> top;
    std::map<std::string, std::vector<const Element*>, std::less<>> children;
    // What an import brought is written in its own file, not here.
    for (const auto& e : model.elements) {
        if (e.imported_from) {
            continue;
        }
        if (e.parent && model.elements.contains(*e.parent)) {
            children[*e.parent].push_back(&e);
        } else {
            top.push_back(&e);
        }
    }
    auto kids_of = [&](const std::string& id) -> const std::vector<const Element*>& {
        static const std::vector<const Element*> kNone;
        auto it = children.find(id);
        return it == children.end() ? kNone : it->second;
    };

    std::vector<std::string> out;
    if (model.libraries) {
        std::size_t written = 0;
        for (const auto& use : *model.libraries) {
            if (!use.imported_from) {
                out.push_back(print_use(use));
                ++written;
            }
        }
        if (written) {
            out.emplace_back();
        }
    }
    for (const auto& file : model.imports) {
        out.push_back("import " + quote(file));
    }
    if (!model.imports.empty()) {
        out.emplace_back();
    }
    for (const auto& theme : model.themes) {
        if (theme.imported_from) {
            continue;
        }
        out.push_back(print_theme_def(theme));
        out.emplace_back();
    }
    if (model.theme) {
        out.push_back("theme " + *model.theme);
        out.emplace_back();
    }
    for (const auto& kind : model.kinds) {
        if (kind.imported_from) {
            continue;
        }
        out.push_back(print_kind_def(kind));
        out.emplace_back();
    }
    auto emit_styles = [&] {
        for (const auto& rule : model.styles) {
            if (rule.imported_from) {
                continue;
            }
            out.push_back(print_style_rule(rule));
            out.emplace_back();
        }
    };
    if (!options.styles_last) {
        emit_styles();
    }

    std::function<void(const Element&, int)> emit_element;
    std::function<void(const std::vector<const Element*>&, int)> emit_context;
    // Scenarios by the element they are declared in, and those of the model block.
    std::map<std::string, std::vector<const Scenario*>, std::less<>> scenarios;
    std::vector<const Scenario*> top_scenarios;
    for (const auto& s : model.scenarios) {
        if (s.imported_from) {
            continue;
        }
        auto dot = s.id.rfind('.');
        const std::string parent = dot == std::string::npos ? "" : s.id.substr(0, dot);
        const bool within = dot != std::string::npos && model.elements.contains(parent);
        (within ? scenarios[parent] : top_scenarios).push_back(&s);
    }

    emit_element = [&](const Element& e, int depth) {
        std::string pad = indent(depth);
        const auto& kids = kids_of(e.id);
        const auto own_scenarios = scenarios.find(e.id);
        if (kids.empty() && own_scenarios == scenarios.end()) {
            out.push_back(pad + element_head(e, pad));
            return;
        }
        out.push_back(pad + element_head(e, pad) + " {");
        emit_context(kids, depth + 1);
        if (own_scenarios != scenarios.end()) {
            for (const Scenario* s : own_scenarios->second) {
                out.push_back(scenario(*s, depth + 1));
            }
        }
        out.push_back(pad + "}");
    };

    // Within one parent, ungrouped elements come first, then each group block in turn.
    emit_context = [&](const std::vector<const Element*>& items, int depth) {
        std::map<std::string, std::vector<const Element*>, std::less<>> by_group;
        std::vector<const Element*> ungrouped;
        std::set<std::string, std::less<>> used;
        for (const Element* e : items) {
            // A model read from JSON may name a group that is not there.
            if (e->group && model.groups.contains(*e->group)) {
                by_group[*e->group].push_back(e);
                used.insert(*e->group);
            } else {
                ungrouped.push_back(e);
            }
        }
        for (const Element* e : ungrouped) {
            emit_element(*e, depth);
        }
        const auto parent_of = [&](const Group& group) {
            return group.parent ? model.groups.find(*group.parent) : nullptr;
        };
        // Include ancestors of used groups so nesting prints correctly. One used already has its
        // own listed, or is one of a circle read from JSON.
        for (const auto& g : std::set<std::string, std::less<>>(used)) {
            const Group* p = parent_of(*model.groups.find(g));
            while (p && used.insert(p->id).second) {
                p = parent_of(*p);
            }
        }
        std::set<std::string_view> printed;
        std::function<void(const Group&, int)> emit_group = [&](const Group& group, int d) {
            if (!printed.insert(group.id).second) {
                return;
            }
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
            if (!parent_of(group) && used.count(group.id)) {
                emit_group(group, depth);
            }
        }
        // Left are groups in a circle, and those in them: the first in the model starts a block.
        if (printed.size() < used.size()) {
            for (const auto& group : model.groups) {
                if (used.count(group.id)) {
                    emit_group(group, depth);
                }
            }
        }
    };

    out.push_back(print_model_head(model) + " {");
    emit_context(top, 1);
    auto own = [](const auto& items) {
        return std::any_of(
            items.begin(), items.end(), [](const auto& item) { return !item.imported_from; });
    };
    if (own(model.relationships) && !top.empty()) {
        out.emplace_back();
    }
    for (const auto& r : model.relationships) {
        if (!r.imported_from) {
            out.push_back(std::string(kIndent) + relationship(r, kIndent));
        }
    }
    if (!top_scenarios.empty() && (!top.empty() || own(model.relationships))) {
        out.emplace_back();
    }
    for (const Scenario* s : top_scenarios) {
        out.push_back(scenario(*s, 1));
    }
    out.emplace_back("}");

    // The lines are counted once, for the first view with a route by its ends.
    for (const auto& view : model.views) {
        out.emplace_back();
        out.push_back(this->view(view));
    }
    if (options.styles_last && own(model.styles)) {
        out.emplace_back();
        emit_styles();
        out.pop_back(); // the blank line after the last block
    }
    return join(out, "\n") + "\n";
}

} // namespace dd::dsl

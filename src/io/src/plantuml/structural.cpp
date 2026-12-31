// Port of packages/import/src/plantuml/structural.ts: class, object, component, deployment, use
// case and state diagrams.

#include <algorithm>
#include <cctype>
#include <iterator>
#include <map>
#include <set>
#include <tuple>
#include <variant>

#include "../aws_import.hpp"
#include "../gcp_import.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/library/builtin.hpp"
#include "plantuml.hpp"

namespace dd::io::plantuml {

using js::Regex;

namespace {

    /// The uml library's relationship kind a line's ends and dash draw, when they draw one exactly
    /// (`<|--` inherits, `..|>` realizes, `..>` depends): its name. An association (`*--`, `o--`,
    /// `-->`) is read by association() instead.
    std::optional<std::string_view> uml_kind(const Style& style)
    {
        auto get = [&](std::string_view key) -> std::string_view {
            const std::string* v = style.find(key);
            return v ? std::string_view(*v) : std::string_view { };
        };
        bool dashed = get("dashed") == "1";
        std::string_view end = get("endArrow"), start = get("startArrow");
        std::string_view end_fill = get("endFill");
        if (start.empty() && end == "block" && end_fill == "0") {
            return dashed ? "realizes" : "inherits";
        }
        if (start.empty() && end == "open" && end_fill.empty() && dashed) {
            return "depends";
        }
        return std::nullopt;
    }

    /// The word of a label that is only a keyword in guillemets, `<<include>>` or `«include»` (one
    /// pair of angle brackets may have been taken off already); nullopt for any other label.
    std::optional<std::string> guillemet_word(std::string_view label)
    {
        const std::string t = trim(label);
        std::string_view v = t;
        // «word», or <<word>> (or <word> when one pair is gone), the same on both sides.
        if (v.starts_with("\xC2\xAB") && v.ends_with("\xC2\xBB")) {
            v = v.substr(2, v.size() - 4);
        } else {
            const std::size_t open = v.starts_with("<<") ? 2 : v.starts_with("<") ? 1 : 0;
            if (open == 0 || v.size() < 2 * open
                || v.substr(v.size() - open) != std::string_view(">>").substr(0, open)) {
                return std::nullopt;
            }
            v = v.substr(open, v.size() - 2 * open);
        }
        std::string word = trim(v); // `<< include >>`
        if (word.empty()) {
            return std::nullopt;
        }
        for (char c : word) {
            if (!std::isalpha(static_cast<unsigned char>(c))) {
                return std::nullopt;
            }
        }
        return word;
    }

    /// The uml relationship kind a line keyword names, also in the plural PlantUML diagrams often
    /// write (`<<includes>>`, `<<EXTENDS>>`).
    std::optional<std::string_view> line_keyword_kind(std::string_view word)
    {
        if (auto own = library::uml_keyword_kind(word, true)) {
            return own;
        }
        const std::string lower = js::to_lower(word);
        if (lower.ends_with("ies")) {
            return library::uml_keyword_kind(lower.substr(0, lower.size() - 3) + "y", true);
        }
        if (lower.ends_with('s')) {
            return library::uml_keyword_kind(
                std::string_view(lower).substr(0, lower.size() - 1), true);
        }
        return std::nullopt;
    }

    /// A class diagram's association, as the draw.io importer reads one: a solid line whose heads
    /// say only what its ends do (`*` composite, `o` shared, `x` not navigable, `>` navigable, or
    /// nothing), with a diamond, a cross or a multiplicity that says it is one, or between
    /// classifiers. Its ends' facts, source then target, or nullopt for any other line.
    std::optional<std::pair<RelationshipEnd, RelationshipEnd>> association(
        const Arrow& arrow, bool cue)
    {
        if (arrow.dashed) {
            return std::nullopt;
        }
        std::pair<RelationshipEnd, RelationshipEnd> out;
        for (const auto& [head, end] :
            { std::pair { &arrow.left, &out.first }, std::pair { &arrow.right, &out.second } }) {
            const std::string& h = *head;
            if (h.empty()) {
                continue;
            }
            if (h == ">" || h == "<") {
                end->navigable = true;
            } else if (h == "*" || h == "o") {
                end->aggregation = h == "*" ? Aggregation::Composite : Aggregation::Shared;
                cue = true;
            } else if (h == "x") {
                end->navigable = false;
                cue = true;
            } else {
                return std::nullopt;
            }
        }
        if (!cue) {
            return std::nullopt;
        }
        return out;
    }

    /// Whether an element added earlier is drawn as a class box (a class, an object, a data type,
    /// an enumeration, a signal or a stereotype), which a plain line between two of makes an
    /// association, as it did when they were all classes; the kind a later keyword gives cannot
    /// change that. The same list as uml_class_box in render/src/svg.cpp; keep the two in step.
    bool class_like(const ModelBuilder& b, std::string_view source_id)
    {
        auto id = b.id(source_id);
        const Element* e = id ? b.model().elements.find(*id) : nullptr;
        if (!e) {
            return false;
        }
        std::string_view k = e->kind;
        if (auto dot = k.rfind(':'); dot != std::string_view::npos) {
            k.remove_prefix(dot + 1);
        }
        return k == "class" || k == "object" || k == "datatype" || k == "enumeration"
            || k == "signal" || k == "stereotype";
    }

    /// Gives a relationship the uml kind its style draws, in place of the style, with the library's
    /// `import`.
    void set_uml_kind(ModelBuilder& b, RelationshipInit& init)
    {
        if (!init.style) {
            return;
        }
        auto kind = uml_kind(*init.style);
        if (!kind) {
            return;
        }
        init.kind = b.use_library("uml", "*", "uml") + ':' + std::string(*kind);
        init.style.reset();
    }

    /// The uml library's element kind a kind and outline the importer reads stand for: a class, an
    /// actor's stick figure, a use case's ellipse, a state's rounded box, a choice's diamond.
    /// Nullopt for the others.
    std::optional<std::string_view> uml_element(
        std::string_view kind, const std::optional<std::string>& shape)
    {
        std::string_view s = shape ? std::string_view(*shape) : std::string_view { };
        if (kind == "class" || kind == "object" || kind == "fork" || kind == "join"
            || library::is_uml_keyword_kind(kind)) {
            return kind;
        }
        if (kind == "person" && s == "actor") {
            return "actor";
        }
        if (kind == "process" && s == "ellipse") {
            return "usecase";
        }
        if (kind == "process" && s == "rounded") {
            return "state";
        }
        if (kind == "decision" && s == "rhombus") {
            return "decision";
        }
        if (kind == "component" && s == "interface") {
            return "interface";
        }
        if (kind == "start" && s == "circle") {
            return "initial";
        }
        if (kind == "end" && s == "circle") {
            return "final";
        }
        return std::nullopt;
    }

    struct ClassKeyword {
        const char* name;
        const char* kind;
        const char* stereotype; // nullptr: none
    };
    /// The words that declare a class or something like it, with what each becomes.
    const std::vector<ClassKeyword>& class_keywords()
    {
        static const std::vector<ClassKeyword> kKeywords { { "class", "class", nullptr },
            { "abstract class", "class", "abstract" }, { "abstract", "class", "abstract" },
            { "interface", "class", "interface" }, { "enum", "enumeration", nullptr },
            { "annotation", "class", "annotation" }, { "entity", "class", "entity" },
            { "struct", "class", "struct" }, { "protocol", "class", "protocol" },
            { "exception", "class", "exception" }, { "metaclass", "class", "metaclass" },
            { "stereotype", "stereotype", nullptr }, { "record", "class", "record" },
            { "dataclass", "class", "dataclass" }, { "object", "object", nullptr },
            { "map", "object", "map" }, { "json", "object", "json" } };
        return kKeywords;
    }
    /// The entry of such a word, or nullptr.
    const ClassKeyword* class_keyword(std::string_view k)
    {
        for (const auto& c : class_keywords()) {
            if (k == c.name) {
                return &c;
            }
        }
        return nullptr;
    }

    struct StateShape {
        const char* shape;
        const char* kind;
    };
    /// The shape and kind of a state with this stereotype, or nullptr.
    const StateShape* state_shape(std::string_view s)
    {
        static const std::map<std::string, StateShape, std::less<>> kShapes {
            { "fork", { "bar", "fork" } }, { "join", { "bar", "join" } },
            { "choice", { "rhombus", "decision" } }, { "end", { "circle", "end" } },
            { "history", { "circle", "process" } }, { "history*", { "circle", "process" } },
            { "entrypoint", { "circle", "process" } }, { "exitpoint", { "circle", "process" } },
            { "inputpin", { "rect", "process" } }, { "outputpin", { "rect", "process" } },
            { "expansioninput", { "rect", "process" } },
            { "expansionoutput", { "rect", "process" } }, { "sdlreceive", { "step", "process" } }
        };
        auto it = kShapes.find(s);
        return it == kShapes.end() ? nullptr : &it->second;
    }

    const std::string kName
        = R"re("[^"]*"|\[[^\]]*\]|\(\)\s*"[^"]*"|\(\)\s*[\w.]+|\([^)]*\)|:[^:]+:|[\p{L}\p{N}_.$:@-]+(?:<[^>]*>)?)re";
    const std::string kEndpoint
        = R"re(\[\*\]|\[H\*?\]|"[^"]*"|\[[^\]]+\]|\(\)\s*"[^"]*"|\(\)\s*[\w.]+|\([^)*]+\)|:[^:]+:|[\p{L}\p{N}_.$@-]+(?:::[\p{L}\p{N}_.-]+)?(?:<[^>]*>)?)re";

    /// A declaration of an element: a keyword, a name and what may follow.
    const Regex& decl_regex()
    {
        static const Regex kDecl = [] {
            std::vector<std::string> keys;
            for (const auto& c : class_keywords()) {
                keys.emplace_back(c.name);
            }
            keys.emplace_back("state");
            for (const auto& [k, _] : element_keywords()) {
                keys.push_back(k);
            }
            std::stable_sort(keys.begin(), keys.end(),
                [](const auto& a, const auto& b) { return b.size() < a.size(); });
            std::string alternatives;
            for (std::size_t i = 0; i < keys.size(); ++i) {
                std::string k = keys[i];
                if (auto sp = k.find(' '); sp != std::string::npos) {
                    k.replace(sp, 1, "\\s+");
                }
                alternatives += (i ? "|" : "") + k;
            }
            return Regex("^(" + alternatives + ")\\s+(" + kName + ")(?:\\s+as\\s+(" + kName
                    + R"re())?((?:\s*<<[^>]*>>)*)((?:\s*(?:extends|implements)\s+[\p{L}\p{N}_.,\s<>]+?)*)(?:\s*(?:#|\$)[\w#;.:-]+)*(?:\s*\[\[[^\]]*\]\])?\s*(\{\s*\}?|:\s*(.*))?\s*$)re",
                "iu");
        }();
        return kDecl;
    }

    /// A class's lollipop: `I ()-- C`, `I ))-- C`, `C --() I` or `C --(( I`, and a label after `:`.
    /// Groups: 1 and 6 the ends, 2 the mark before the line or 5 the mark after it, 7 the label.
    const Regex& lollipop_regex()
    {
        static const Regex kLollipop("^(" + kEndpoint
                + R"re()\s*(?:(\(\)|\)\))([-=.]+)|([-=.]+)(\(\)|\(\())\s*()re" + kEndpoint
                + R"re()\s*(?::\s*(.*))?$)re",
            "u");
        return kLollipop;
    }

    /// A line between two elements. Groups: 1 and 5 the ends, 2 and 4 the texts at them, 3 the
    /// arrow, 6 the label.
    const Regex& relation_regex()
    {
        static const Regex kRelation("^(" + kEndpoint
                + R"re()\s*(?:"([^"]*)"\s*)?(\S*?[-.=~]\S*?)\s*(?:"([^"]*)"\s*)?()re" + kEndpoint
                + R"re()\s*(?::\s*(.*))?$)re",
            "u");
        return kRelation;
    }

    struct ReadName {
        std::string name;
        std::optional<std::string> kind;
        std::optional<std::string> shape;
    };

    /// Reads a name form: `"x"`, `[x]`, `(x)`, `() x`, `:x:` or a plain word.
    ReadName read_name(std::string_view raw)
    {
        std::string t = trim(raw);
        auto inner = [&] { return std::string_view(t).substr(1, t.size() - 2); };
        if (!t.empty() && t.front() == '[' && t.back() == ']') {
            return { plain_label(inner()), "component", std::nullopt };
        }
        if (t.rfind("()", 0) == 0) {
            return { plain_label(unquote(std::string_view(t).substr(2))), "component",
                "interface" };
        }
        if (!t.empty() && t.front() == '(' && t.back() == ')') {
            return { plain_label(inner()), "process", "ellipse" };
        }
        if (t.size() > 2 && t.front() == ':' && t.back() == ':') {
            return { plain_label(inner()), "person", "actor" };
        }
        return { plain_label(unquote(t)), std::nullopt, std::nullopt };
    }

    struct ElementFrame {
        std::string key;
        std::string name;
    };
    struct GroupFrame {
        GroupId id;
    };
    struct SkipFrame { };
    using Frame = std::variant<ElementFrame, GroupFrame, SkipFrame>;

    /// Adds a classifier at the end unless the element has it already.
    void append_classifier(Element& e, const std::string& classifier)
    {
        if (std::find(e.classifiers.begin(), e.classifiers.end(), classifier)
            == e.classifiers.end()) {
            e.classifiers.push_back(classifier);
        }
    }

    struct Declaration {
        std::string kind;
        std::optional<std::string> label;
        std::optional<std::string> shape;
        std::optional<std::string> description;
        std::vector<std::string> stereotypes = { }; // one classifier each, in the order written
        bool state = false; // a state or a pseudostate
        bool pseudostate = false; // its stereotype gives it its kind and shape
    };

} // namespace

void Parser::parse_structural()
{
    std::map<std::string, std::string, std::less<>> names; // PlantUML name or alias → builder key
    // Interfaces drawn as balls: named `() x`, or a class's lollipop.
    std::set<std::string, std::less<>> balls;
    // The states and pseudostates: an arrow between two of them is a transition.
    std::set<std::string, std::less<>> states;
    // The elements that hold others, which a pseudostate cannot.
    std::set<std::string, std::less<>> holders;
    // Makes the element `key` an interface drawn as a ball when it is a class declared
    // `interface` (`interface Pay`), as PlantUML's lollipop and component diagram draw it.
    auto as_ball = [&](const std::string& key) {
        if (balls.contains(key)) {
            return true;
        }
        const auto id = b.id(key);
        const Element* named = id ? b.model().elements.find(*id) : nullptr;
        if (!named || !named->kind.ends_with(":class")
            || std::ranges::find(named->classifiers, "interface") == named->classifiers.end()) {
            return false;
        }
        const std::string uml
            = b.use_library("uml", "*", "uml"); // in use already: the class is one of its kinds
        if (named->kind != uml + ":class") {
            return false;
        }
        const std::string kind = uml + ":interface";
        b.patch(key, [&](Element& e) {
            e.kind = kind;
            std::erase(e.classifiers, "interface");
        });
        balls.insert(key);
        return true;
    };
    std::vector<Frame> stack;
    struct Members {
        std::vector<std::string> attributes, methods;
        int line = 0; // the first member's
    };
    std::vector<std::pair<std::string, Members>> members;
    // Free notes by their PlantUML name (`note "…" as N`): their index in `decorations`.
    std::map<std::string, std::size_t, std::less<>> floating_notes;

    auto name_of = [&](std::string_view n) -> const std::string* {
        auto it = names.find(n);
        return it == names.end() ? nullptr : &it->second;
    };
    auto scope_key = [&]() -> std::optional<std::string> {
        for (auto it = stack.rbegin(); it != stack.rend(); ++it) {
            if (const auto* f = std::get_if<ElementFrame>(&*it)) {
                return f->key;
            }
        }
        return std::nullopt;
    };
    auto scope_name = [&]() -> std::string {
        for (auto it = stack.rbegin(); it != stack.rend(); ++it) {
            if (const auto* f = std::get_if<ElementFrame>(&*it)) {
                return f->name;
            }
        }
        return "";
    };
    auto group = [&]() -> std::optional<GroupId> {
        for (auto it = stack.rbegin(); it != stack.rend(); ++it) {
            if (const auto* f = std::get_if<GroupFrame>(&*it)) {
                return f->id;
            }
            if (std::holds_alternative<ElementFrame>(*it)) {
                return std::nullopt;
            }
        }
        return std::nullopt;
    };
    auto description_of = [&](const std::string& key) -> std::optional<std::string> {
        auto id = b.id(key);
        const Element* el = id ? b.model().elements.find(*id) : nullptr;
        if (!el) {
            return std::nullopt;
        }
        return el->description;
    };
    auto append_description = [&](const std::string& key, const std::string& more) {
        std::vector<std::string> parts;
        if (auto d = description_of(key); d && !d->empty()) {
            parts.push_back(*d);
        }
        if (!more.empty()) {
            parts.push_back(more);
        }
        std::string joined = join(parts, "\n");
        b.patch(key, [&](Element& e) { e.description = joined; });
    };

    auto declare = [&](const std::string& name, const Declaration& init) -> std::string {
        if (const std::string* known = name_of(name); known && !known->empty()) {
            std::string k = *known;
            // A later declaration says what an implicitly created element really is: `enum Colour`
            // after `Order --> Colour` makes it a uml:enumeration.
            if (init.kind != "class") {
                if (library::is_uml_keyword_kind(init.kind)) {
                    const std::string uml_kind = b.use_library("uml", "*", "uml") + ':' + init.kind;
                    b.patch(k, [&](Element& e) {
                        e.kind = uml_kind;
                        e.shape.reset();
                    });
                    states.erase(k);
                } else if (init.pseudostate) {
                    // `state c <<choice>>` after `Idle --> c`.
                    ElementInit as;
                    as.kind = init.kind;
                    as.shape = init.shape;
                    if (auto uml = uml_element(as.kind, as.shape)) {
                        make_uml_element(b, as, *uml);
                    }
                    b.patch(k, [&](Element& e) {
                        e.kind = as.kind;
                        e.shape = as.shape;
                    });
                    states.insert(k);
                }
            }
            if (!init.stereotypes.empty()) {
                b.patch(k, [&](Element& e) {
                    for (const auto& s :
                        init.stereotypes) { // a ball's «interface» is its kind's already
                        if (!(s == "interface" && balls.contains(k))) {
                            append_classifier(e, s);
                        }
                    }
                });
            }
            if (init.label && !init.label->empty() && *init.label != name) {
                std::string label = *init.label;
                b.patch(k, [&](Element& e) { e.name = label; });
            }
            if (init.description && !init.description->empty()) {
                append_description(k, *init.description);
            }
            return k;
        }
        std::string key = this->key(scope_name() + "/" + name);
        auto parent = scope_key();
        auto g = group();
        // `Shape<T>` is referred to as `Shape` elsewhere.
        static const Regex kGeneric("<.*>$");
        static const Regex kGenericTail("<.*$");
        static const Regex kQualifier("^.*[.:]");
        std::string base = kGeneric.replace(name, "", false);
        if (base != name && !names.count(base)) {
            names[base] = key;
        }
        ElementInit e;
        e.kind = init.kind;
        e.name = init.label ? *init.label : name;
        e.local = kQualifier.replace(kGenericTail.replace(name, "", false), "", false);
        if (init.shape && !init.shape->empty()) {
            e.shape = init.shape;
        }
        if (auto uml = uml_element(e.kind, e.shape)) {
            make_uml_element(b, e, *uml); // UML's kinds
        }
        if (init.description && !init.description->empty()) {
            e.description = init.description;
        }
        e.parent = parent;
        e.group = g;
        for (const auto& s : init.stereotypes) { // `class A <<x>> <<x>>` gives one
            if (std::find(e.classifiers.begin(), e.classifiers.end(), s) == e.classifiers.end()) {
                e.classifiers.push_back(s);
            }
        }
        b.add_element(key, std::move(e));
        names[name] = key;
        include.push_back(key);
        if (init.state) {
            states.insert(key);
        }
        if (parent) {
            holders.insert(*parent);
        }
        if (init.kind == "component" && init.shape == "interface") {
            balls.insert(key);
        }
        // Outside a class diagram `interface Pay` is drawn as `() Pay` is: a ball.
        if (type != "class" && type != "object") {
            as_ball(key);
        }
        return key;
    };
    auto declare_state = [&](const std::string& id, const std::string& kind,
                             const std::string& label, const std::string& shape) {
        Declaration d { kind, label, shape, std::nullopt };
        d.state = true;
        return declare(id, d);
    };

    /// The element an endpoint names, declaring it with a sensible kind when it is new.
    auto endpoint = [&](std::string_view raw, bool source) -> std::string {
        std::string t = trim(raw);
        if (t == "[*]") {
            std::string id = scope_name() + "#" + (source ? "start" : "end");
            if (const std::string* k = name_of(id)) {
                return *k;
            }
            return declare_state(id, source ? "start" : "end", "", "circle");
        }
        static const Regex kHistory("^\\[H\\*?\\]$");
        if (kHistory.test(t)) {
            std::string id = scope_name() + "#" + t;
            if (const std::string* k = name_of(id)) {
                return *k;
            }
            return declare_state(id, "process", t.substr(1, t.size() - 2), "circle");
        }
        static const Regex kPort("^([\\w.]+)::([\\w.-]+)$");
        auto port = kPort.exec(t);
        ReadName r = read_name(port ? port->view(1) : std::string_view(t));
        if (const std::string* k = name_of(r.name)) {
            return *k;
        }
        static const Regex kGeneric("<.*>$");
        std::string generic = kGeneric.replace(r.name, "", false);
        if (const std::string* k = name_of(generic)) {
            return *k;
        }
        std::string kind = r.kind ? *r.kind
            : type == "class"     ? "class"
            : type == "object"    ? "object"
            : type == "state"     ? "process"
            : type == "usecase"   ? "process"
                                  : "component";
        Declaration d { kind, std::nullopt, r.shape, std::nullopt };
        if (type == "state" && !r.kind) {
            d.shape = "rounded";
            d.state = true;
        }
        if (type == "usecase" && !r.kind) {
            d.shape = "ellipse";
        }
        return declare(r.name, d);
    };

    auto add_member = [&](const std::string& key, std::string_view raw, int line) {
        static const Regex kModifiers("\\{(static|abstract|classifier|field|method)\\}\\s*", "g");
        static const Regex kSeparator("^(--|\\.\\.|==|__)");
        std::string text = trim(kModifiers.replace(raw, "", true));
        if (text.empty() || kSeparator.test(text)) {
            return;
        }
        Members* m = nullptr;
        for (auto& [k, v] : members) {
            if (k == key) {
                m = &v;
            }
        }
        if (!m) {
            m = &members.emplace_back(key, Members { { }, { }, line }).second;
        }
        (text.find('(') != std::string::npos ? m->methods : m->attributes).push_back(text);
    };

    static const Regex kEnd(
        "^end\\s*(package|namespace|frame|folder|node|rectangle|cloud|component)?$", "i");
    static const Regex kRegion("^(--+|\\|\\|+)$");
    static const Regex kPackage(
        R"re(^(package|namespace|together)\b\s*(.*?)\s*(<<[^>]*>>)?\s*(#[\w#]+)?\s*\{$)re", "i");
    static const Regex kAsAlias("\\s+as\\s+\\w+$");
    static const Regex kNote(
        R"re(^note\s+(left|right|top|bottom|over)?\s*(?:of\s+)?([^:]*?)\s*(?::\s*(.*))?$)re", "i");
    static const Regex kNoteStart("^note\\b", "i");
    static const Regex kEndNote("^end\\s*note$", "i");
    static const Regex kFloatingQuoted(R"re(^"(.*)"\s+as\s+(\w+)$)re");
    static const Regex kFloatingAs("^as\\s+(\\w+)$");
    static const Regex kOnLink("^on\\s+link", "i");
    static const Regex kMember(R"re(^([\w.$"]+[\w"]?)\s*:\s*(.*)$)re");
    static const Regex kPortDecl("^(port|portin|portout)\\s+([\\p{L}\\p{N}_.]+)", "iu");
    static const Regex kOrder("\\s+order\\s+-?\\d+$", "i");
    static const Regex kMulti("^(\\w+)\\s+([\\p{L}\\p{N}_.]+)\\s*\\[\\s*$", "u");
    static const Regex kWhitespace("\\s+", "g");
    static const Regex kStereotypes("<<([^>]*)>>", "g");
    static const Regex kQuotedStart(R"re(^["[(:])re");
    static const Regex kInherit(
        R"re((extends|implements)\s+([\p{L}\p{N}_.,\s<>]+?)(?=\s+(?:extends|implements)\b|$))re",
        "gu");
    static const Regex kGenericTail("<.*$");
    static const Regex kArrowOnly(R"re(=>)re");
    static const Regex kLeftOpen("^<\\|?$");
    static const Regex kLabelArrows(R"re(^\s*<\s*|\s*>\s*$)re", "g");
    static const Regex kShorthand(
        R"re(^(\[[^\]]+\]|\([^)*]+\)|:[^:]+:|\(\)\s*(?:"[^"]*"|[\w.]+))(?:\s+as\s+([\w.]+))?(?:\s*<<[^>]*>>)?(?:\s*#\w+)?\s*$)re");
    static const Regex kIconAlias(R"re(^\$?(\w+)\s*\(([^)]*)\)\s+as\s+([\w.]+))re");
    static const Regex kIconMacro(
        R"re(^(\$?[A-Za-z_]\w*)\s*\(\s*([\w.]+)\s*(?:,\s*([\s\S]*))?\)\s*(\{)?\s*$)re");
    static const Regex kIconArgs(R"re("[^"]*"|[^,]+)re", "g");

    for (std::size_t i = 0; i < lines.size(); ++i) {
        std::size_t used = common(i);
        if (used > 0) {
            i += used - 1;
            continue;
        }
        const int line = lines[i].line;
        std::string t = trim(lines[i].text);

        if (t == "}" || kEnd.test(t)) {
            if (stack.empty()) {
                drop(line, "unmatched }");
            } else {
                stack.pop_back();
            }
            continue;
        }
        // Concurrent regions inside a composite state.
        if (type == "state" && kRegion.test(t)) {
            continue;
        }

        // Packages and namespaces are groups; `together { … }` too.
        if (auto m = kPackage.exec(t)) {
            std::string name = plain_label(unquote(kAsAlias.replace(m->view(2), "", false)));
            if (name.empty()) {
                name = js::to_lower(m->view(1));
            }
            if (js::to_lower(m->view(1)) == "together") {
                stack.emplace_back(SkipFrame { });
                continue;
            }
            stack.emplace_back(GroupFrame { b.add_group(name, group()) });
            continue;
        }

        // Notes become the view's notes: beside what they are about, or free. A free one that a
        // link joins to an element is attached to it (see the relationships below).
        if (auto m = kNote.exec(t); m && kNoteStart.test(t)) {
            std::optional<std::string> body = m->get(3);
            std::string target = trim(m->view(2));
            // `note "text" as N` carries its text on the line: it has no body to read.
            if (!body && !kFloatingQuoted.test(target)) {
                std::vector<std::string> rest;
                while (++i < lines.size() && !kEndNote.test(trim(lines[i].text))) {
                    rest.push_back(trim(lines[i].text));
                }
                body = join(rest, "\n");
            }
            auto floating = kFloatingQuoted.exec(target);
            if (!floating) {
                floating = kFloatingAs.exec(target);
            }
            if (kOnLink.test(target)) {
                drop(line, "note on link");
                continue;
            }
            Decoration note { DecorationKind::Note };
            note.text = plain_label(
                floating && floating->has(2) ? floating->view(1) : std::string_view(*body));
            if (floating) {
                floating_notes[floating->has(2) ? floating->str(2) : floating->str(1)]
                    = decorations.size();
            } else if (const std::string* about
                = target.empty() ? nullptr : name_of(read_name(target).name)) {
                note.reference = *about;
                note.placement = note_placement(m->view(1));
            }
            decorations.push_back(std::move(note));
            continue;
        }

        // `Name : text` adds a member (class) or a description line (state).
        if (auto m = kMember.exec(t);
            m && !relation_regex().test(t) && names.count(unquote(m->view(1)))) {
            std::string key = names[unquote(m->view(1))];
            if (type == "class" || type == "object") {
                add_member(key, m->view(2), line);
            } else {
                append_description(key, plain_label(m->view(2)));
            }
            continue;
        }

        // Ports sit on the component they are declared in; links to them end at the port.
        if (auto m = kPortDecl.exec(t)) {
            auto owner = scope_key();
            if (owner) {
                names[m->str(2)] = b.add_port(*owner, m->str(2));
                holders.insert(*owner);
            } else {
                drop(line, "port outside a component");
            }
            continue;
        }
        // Declarations.
        t = kOrder.replace(t, "", false);
        // `component api [` … `]`: a multi-line label.
        if (auto multi = kMulti.exec(t)) {
            std::vector<std::string> body;
            while (++i < lines.size() && trim(lines[i].text) != "]") {
                body.push_back(trim(lines[i].text));
            }
            std::string joined = join(body, "\\n");
            std::replace(joined.begin(), joined.end(), '"', '\'');
            t = multi->str(1) + " \"" + joined + "\" as " + multi->str(2);
        }
        if (auto m = decl_regex().exec(t)) {
            std::string keyword = kWhitespace.replace(js::to_lower(m->view(1)), " ", true);
            ReadName a = read_name(m->view(2));
            std::optional<ReadName> b2;
            if (m->has(3)) {
                b2 = read_name(m->view(3));
            }
            // `Name as alias`, `"Long name" as alias`, or `alias as "Long name"`.
            bool quoted_second = m->has(3) && kQuotedStart.test(trim(m->view(3)))
                && !kQuotedStart.test(trim(m->view(2)));
            std::string alias = b2 ? (quoted_second ? a.name : b2->name) : a.name;
            std::string label = b2 ? (quoted_second ? b2->name : a.name) : a.name;
            std::vector<std::string> stereotypes;
            for (const auto& s : kStereotypes.match_all(m->view(4))) {
                if (auto one = trim(s.view(1)); !one.empty()) {
                    stereotypes.push_back(std::move(one));
                }
            }
            std::string inherits = m->str(5);
            std::optional<std::string> body;
            if (m->has(6)) {
                body = trim(m->view(6));
            }
            std::optional<std::string> description;
            if (m->has(7) && !m->view(7).empty()) {
                description = plain_label(m->view(7));
            }
            std::string kind;
            std::optional<std::string> shape;
            const StateShape* special = nullptr; // a pseudostate's, by its stereotype
            if (keyword == "state") {
                // A state that holds others already stays one, with the stereotype as its
                // classifier.
                const std::string* known = name_of(alias);
                if (!known || !holders.contains(*known)) {
                    for (const auto& s : stereotypes) {
                        if ((special = state_shape(js::to_lower(s)))) {
                            break;
                        }
                    }
                }
                kind = special ? special->kind : "process";
                shape = special ? special->shape : "rounded";
                // A choice, fork, join or end is a uml kind, which says its stereotype.
                if (special && uml_element(kind, shape)) {
                    std::erase_if(stereotypes, [&](const std::string& st) {
                        return state_shape(js::to_lower(st)) == special;
                    });
                }
            } else if (const ClassKeyword* ck = class_keyword(keyword)) {
                kind = ck->kind;
                if (ck->stereotype) {
                    stereotypes.insert(stereotypes.begin(), ck->stereotype);
                }
                // `class Colour <<enumeration>>` is a uml:enumeration, which draws the keyword
                // itself: a stereotype that names a kind makes a class that kind, and one that
                // repeats the kind's own keyword (`enum Colour <<enumeration>>`) is left out.
                // Others stay classifiers. The keyword's kind wins: `abstract class X <<dataType>>`
                // is a uml:datatype classifier "abstract", so the import has nothing the lowering
                // warns about.
                if (kind == "class") {
                    for (const auto& st : stereotypes) {
                        if (auto own = library::uml_keyword_kind(st, false)) {
                            kind = std::string(*own);
                            break;
                        }
                    }
                }
                std::erase_if(stereotypes, [&](const std::string& st) {
                    return library::uml_keyword_kind(st, false) == kind;
                });
            } else if ((keyword == "port" || keyword == "portin" || keyword == "portout")
                && scope_key()) {
                kind = std::string(kPortKind); // on the component it is declared in
            } else {
                const KeywordSpec* spec = element_keyword(keyword);
                kind = spec ? spec->kind : "component";
                if (spec) {
                    shape = spec->shape;
                }
                if (keyword == "usecase") {
                    shape = "ellipse";
                }
            }
            Declaration d { kind, label, shape, description, std::move(stereotypes) };
            d.state = keyword == "state";
            d.pseudostate = special != nullptr;
            std::string key = declare(alias, d);
            // `class A extends B implements C, D`: generalisation and realisation.
            for (const auto& g : kInherit.match_all(inherits)) {
                for (const auto& raw_parent : split(g.view(2), ',')) {
                    std::string parent = kGenericTail.replace(trim(raw_parent), "", false);
                    if (parent.empty()) {
                        continue;
                    }
                    std::string to = endpoint(parent, false);
                    bool implements = g.view(1) == "implements";
                    RelationshipInit init;
                    init.kind = b.use_library("uml", "*", "uml")
                        + (implements ? ":realizes" : ":inherits");
                    b.add_relationship(key, to, std::move(init));
                }
            }
            if (body && !body->empty() && body->front() == '{' && body->back() != '}') {
                const ClassKeyword* ck = class_keyword(keyword);
                bool object_like = keyword == "object" || keyword == "map" || keyword == "json";
                if (ck && !object_like) {
                    // A class body: members until the closing brace.
                    while (++i < lines.size() && trim(lines[i].text) != "}") {
                        add_member(key, lines[i].text, lines[i].line);
                    }
                } else if (object_like) {
                    while (++i < lines.size() && trim(lines[i].text) != "}") {
                        add_member(
                            key, kArrowOnly.replace(lines[i].text, "=", false), lines[i].line);
                    }
                } else {
                    stack.emplace_back(ElementFrame { key, alias });
                }
            }
            continue;
        }

        // A class's lollipop: `I ()-- C` or `C --() I` is an interface C provides, `I ))-- C` or
        // `C --(( I` one it requires (a half circle). PlantUML draws each as a symbol of its own;
        // here one name is one interface: a class declared «interface» (`interface Pay`) is that
        // interface. Only a line holding `()`, `))` or `((` is tried, which spares the others the
        // regex.
        const bool may_be_lollipop = t.find("()") != std::string::npos
            || t.find("))") != std::string::npos || t.find("((") != std::string::npos;
        if (auto m = may_be_lollipop ? lollipop_regex().exec(t) : std::nullopt) {
            const bool before = m->has(2); // the lollipop before the line
            const std::string_view mark = before ? m->view(2) : m->view(5);
            const std::string_view ball = before ? m->view(1) : m->view(6);
            const std::string_view owner = before ? m->view(6) : m->view(1);
            ReadName r = read_name(ball);
            const std::string* known = name_of(r.name);
            if (known && !as_ball(*known)) {
                drop(line, "lollipop",
                    "it names " + r.name
                        + ", which is declared as something other than an interface");
                continue;
            }
            const std::string from = endpoint(owner, true);
            std::string to = known
                ? *known
                : declare(r.name, { "component", std::nullopt, "interface", std::nullopt });
            RelationshipInit init;
            init.kind = b.use_library("uml", "*", "uml")
                + (mark[0] == mark[1] ? ":requires" : ":provides");
            if (m->has(7) && !m->view(7).empty()) {
                init.label = plain_label(m->view(7));
            }
            b.add_relationship(from, to, std::move(init), line);
            continue;
        }

        // Relationships.
        if (auto m = relation_regex().exec(t)) {
            std::string arrow_text = m->str(3);
            auto am = arrow_regex().exec(arrow_text);
            if (am && am->view(0) == arrow_text) {
                Arrow arrow = parse_arrow(*am);
                // A link to a free note attaches the note to the element at its other end; a
                // view's note is not an element, so the link itself is not one of the model's.
                auto note_at = [&](std::string_view raw) {
                    auto it = floating_notes.find(trim(raw));
                    return it == floating_notes.end() ? std::optional<std::size_t> { }
                                                      : std::optional<std::size_t>(it->second);
                };
                const auto from_note = note_at(m->view(1));
                const auto to_note = note_at(m->view(5));
                if (from_note || to_note) {
                    Decoration& note = decorations[from_note ? *from_note : *to_note];
                    if (from_note && to_note) {
                        drop(line, "link between notes");
                        continue;
                    }
                    std::string other = endpoint(from_note ? m->view(5) : m->view(1), !from_note);
                    if (note.reference && *note.reference != other) {
                        drop(line, "note linked to more than one element");
                    } else {
                        note.reference = std::move(other);
                        note.placement = Placement::RightOf;
                        if (m->has(6) && !trim(m->view(6)).empty()) {
                            drop(line, "label of a link to a note");
                        }
                    }
                    continue;
                }
                std::string from = endpoint(m->view(1), true);
                std::string to = endpoint(m->view(5), false);
                std::optional<std::string> source_mult = m->get(2), target_mult = m->get(4);
                // `a <-- b` points from b to a: keep relationships in the arrow's direction.
                if (!arrow.left.empty() && arrow.right.empty() && kLeftOpen.test(arrow.left)) {
                    std::swap(from, to);
                    std::swap(source_mult, target_mult);
                    arrow.right = arrow.left == "<|" ? "|>" : ">";
                    arrow.left.clear();
                }
                std::optional<std::string> label;
                if (m->has(6) && !m->view(6).empty()) {
                    label = plain_label(kLabelArrows.replace(m->view(6), "", true));
                }
                if (label && label->empty()) {
                    label.reset();
                }
                auto left = head_style(arrow.left);
                auto right = head_style(arrow.right);
                Style style { { "endArrow", right ? right->arrow : "none" } };
                if (right && right->fill) {
                    style.set("endFill", *right->fill);
                }
                if (left) {
                    style.set("startArrow", left->arrow);
                    if (left->fill) {
                        style.set("startFill", *left->fill);
                    }
                }
                if (arrow.dashed) {
                    style.set("dashed", "1");
                }
                if (arrow.hidden) {
                    if (auto hint = direction_hint(
                            *b.id(from), *b.id(to), arrow.direction.value_or("down"))) {
                        hints.push_back(*hint);
                    }
                    continue;
                }
                RelationshipInit init;
                if (label) {
                    init.label = label;
                }
                const bool cue
                    = source_mult || target_mult || (class_like(b, from) && class_like(b, to));
                // An open arrow from a state to a state is a transition; a dashed one only looks
                // so.
                const bool is_transition = !source_mult && !target_mult && arrow.left.empty()
                    && arrow.right == ">" && states.contains(from) && states.contains(to);
                if (is_transition) {
                    init.kind = b.use_library("uml", "*", "uml") + ":transition";
                    if (arrow.dashed) {
                        init.style = Style { { "dashed", "1" } };
                    }
                } else if (auto ends = association(arrow, cue)) {
                    init.kind = b.use_library("uml", "*", "uml") + ":associates";
                    std::tie(init.source_end, init.target_end) = std::move(*ends);
                } else {
                    init.style = std::move(style);
                    set_uml_kind(b, init);
                    // `a ..> b : <<include>>` is a uml:includes, which writes the keyword itself.
                    if (init.label && init.kind && init.kind->ends_with(":depends")) {
                        if (auto keyword = guillemet_word(*init.label)) {
                            // PlantUML diagrams often write the plural: <<includes>>, <<extends>>.
                            if (auto own = line_keyword_kind(*keyword)) {
                                init.kind
                                    = b.use_library("uml", "*", "uml") + ':' + std::string(*own);
                                init.label.reset();
                            }
                        }
                    }
                }
                init.source_end.multiplicity = source_mult;
                init.target_end.multiplicity = target_mult;
                // A line between an element and an interface drawn as a ball: plain, the element
                // provides it; to a socket (`-(`) or dashed and open towards it (`..>`, a use), the
                // element requires it. Either way it runs from the element.
                bool at_ball = false;
                if (balls.contains(from) != balls.contains(to) && !source_mult && !target_mult) {
                    const bool at_target = balls.contains(to);
                    const std::string& near = at_target ? arrow.right : arrow.left;
                    const std::string& far = at_target ? arrow.left : arrow.right;
                    const bool plain = near.empty() && far.empty() && !arrow.dashed;
                    const bool socket = (near == "(" || near == ")") && far.empty();
                    const bool use = at_target && near == ">" && far.empty() && arrow.dashed;
                    if (plain || socket || use) {
                        at_ball = true;
                        init.kind = b.use_library("uml", "*", "uml")
                            + (plain ? ":provides" : ":requires");
                        init.style.reset();
                        if (use && init.label && guillemet_word(*init.label) == "use") {
                            init.label.reset();
                        }
                        if (!at_target) {
                            std::swap(from, to);
                            if (arrow.direction) {
                                const std::string& d = *arrow.direction;
                                arrow.direction = d == "up" ? "down"
                                    : d == "down"           ? "up"
                                    : d == "left"           ? "right"
                                                            : "left";
                            }
                        }
                        // An element that provides or requires an interface is a UML one:
                        // PlantUML's
                        // `[Shop]` is a uml:component then, as a line from the canvas needs it to
                        // be.
                        const std::string uml_component
                            = b.use_library("uml", "*", "uml") + ":component";
                        b.patch(from, [&](Element& e) {
                            if (e.kind == "component") {
                                e.kind = uml_component;
                            }
                        });
                    }
                }
                // A socket (`(`, `)`) means something only at an interface drawn as a ball.
                if (!at_ball
                    && (arrow.left == "(" || arrow.left == ")" || arrow.right == "("
                        || arrow.right == ")")) {
                    drop(line, "socket",
                        "a socket is read only at an interface drawn as a ball, alone on a line "
                        "with no multiplicities");
                    continue;
                }
                b.add_relationship(from, to, std::move(init), line);
                if (auto hint = direction_hint(*b.id(from), *b.id(to), arrow.direction)) {
                    hints.push_back(*hint);
                }
                continue;
            }
        }

        // Shorthand element forms on their own line: `[Comp]`, `(Use case)`, `:Actor:`, `() Iface`,
        // with `as`.
        if (auto m = kShorthand.exec(t)) {
            ReadName r = read_name(m->view(1));
            declare(m->has(2) ? m->str(2) : r.name,
                { r.kind ? *r.kind : "component", r.name, r.shape, std::nullopt });
            continue;
        }

        // `$AWSIcon(Lambda, "Handler", "AWS Lambda") as fn` (macro with an alias after it).
        if (auto m = kIconAlias.exec(t)) {
            std::vector<std::string> parts;
            for (const auto& x : split(m->view(2), ',')) {
                parts.push_back(plain_label(unquote(trim(x))));
            }
            auto part = [&](std::size_t k) { return k < parts.size() ? parts[k] : std::string(); };
            std::string label = !part(1).empty() ? part(1) : !part(0).empty() ? part(0) : m->str(3);
            std::string key = declare(m->str(3),
                { "component", label, icon_shape(!part(0).empty() ? part(0) : m->str(1)),
                    std::nullopt });
            b.set_property(key, "icon", parts.empty() ? m->str(1) : parts[0]);
            if (!part(2).empty()) {
                std::string tech = part(2);
                b.patch(key, [&](Element& e) { append_classifier(e, tech); });
            }
            // A gcp or aws macro is its own name (`$Cloud_SQL(db, …) as orders`, whose first
            // argument is an alias); a wrapper names the icon first (`$AWSIcon(Lambda, …)`).
            auto icon_kind = [&](std::string_view icon) {
                return gcp_kind(*this, key, icon) || aws_kind(*this, key, icon, line);
            };
            if (!icon_kind(m->str(1)) && !part(0).empty()) {
                icon_kind(part(0));
            }
            continue;
        }
        // An icon-library macro (AWS, Azure, …): `Lambda(fn, "Handler", "Node")`.
        if (auto m = kIconMacro.exec(t); m && !libraries.empty()) {
            std::string icon = m->str(1);
            std::vector<std::string> args;
            for (const auto& x : kIconArgs.match_all(m->view(3))) {
                args.push_back(plain_label(unquote(trim(x.view(0)))));
            }
            std::string key = declare(m->str(2),
                { "component", !args.empty() && !args[0].empty() ? args[0] : m->str(2),
                    icon_shape(icon), std::nullopt });
            b.set_property(key, "icon", icon);
            std::vector<std::string> libs;
            for (const auto& l : libraries) {
                if (l != "C4" && l != kGcpLibrary && l != kAwsLibrary) {
                    libs.push_back(l); // their macros are kinds
                }
            }
            if (!libs.empty()) {
                b.set_property(key, "iconLibrary", join(libs, ","));
            }
            // The older aws set takes PlantUML's element type there (`LAMBDAFUNCTION(fn, "Handler",
            // node)`).
            if (args.size() > 1 && !args[1].empty() && !aws_type_argument(*this, icon)) {
                std::string tech = args[1];
                b.patch(key, [&](Element& e) { append_classifier(e, tech); });
            }
            if (!gcp_kind(*this, key, icon)) {
                aws_kind(*this, key, icon, line, args.empty() || args[0].empty());
            }
            if (m->has(4)) {
                stack.emplace_back(ElementFrame { key, m->str(2) });
            }
            continue;
        }

        drop(line, unsupported_construct(t), t);
    }

    for (auto& [key, mem] : members) { // their last use: the members move into the elements
        if (mem.attributes.empty() && mem.methods.empty()) {
            continue;
        }
        // In the compartments its kind has (an object's slots, an enumeration's literals), as the
        // uml library's manifest declares them. A kind without any (a «device») keeps none. The
        // importer writes the library under the alias `uml`.
        std::optional<std::string> without; // the kind, when it has no compartment for them
        b.patch(key, [&](Element& e) {
            const std::string_view kind
                = e.kind.starts_with("uml:") ? std::string_view(e.kind).substr(4) : "class";
            const auto where = library::builtin_member_compartments("uml", kind);
            if (!where) {
                without = std::string(kind);
                return;
            }
            if (where->attributes == where->operations) {
                mem.attributes.insert(mem.attributes.end(),
                    std::make_move_iterator(mem.methods.begin()),
                    std::make_move_iterator(mem.methods.end()));
            }
            e.set_compartment_lines(where->attributes, std::move(mem.attributes));
            if (where->attributes != where->operations) {
                e.set_compartment_lines(where->operations, std::move(mem.methods));
            }
        });
        if (without) {
            drop(mem.line, "members", "a uml:" + *without + " has no compartment for them");
        }
    }
}

} // namespace dd::io::plantuml

#include "drawio_er.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <set>
#include <type_traits>

#include "diadraw/base/text.hpp"

namespace dd::io::drawio_er {

namespace {

    /// Whether a style's key has this value.
    bool is(const Values& style, std::string_view key, std::string_view value)
    {
        const std::string* v = value_of(style, key);
        return v && *v == value;
    }

    /// Whether the name is in the list.
    bool has_name(const std::vector<std::string>& names, std::string_view name)
    {
        return std::find(names.begin(), names.end(), name) != names.end();
    }

    using drawio::font_bits;

    /// A style's value read as JavaScript's `Number` reads it: 0 when it is missing or empty, NaN
    /// when it is not a number, and an infinity for `Infinity`.
    double number(const Values& style, std::string_view key)
    {
        const std::string* v = value_of(style, key);
        return v ? js_to_number(*v) : 0;
    }

    /// The lines of the texts, or none for nullptr.
    std::vector<std::string> lines_of(const std::vector<std::string>* texts)
    {
        return texts ? drawio_er::lines_of(*texts) : std::vector<std::string> { };
    }

    /// Adds a fact, unless there is one of that name.
    void add_fact(Facts& facts, std::string name, std::string value = "true",
        FactValueKind kind = FactValueKind::Word)
    {
        if (find_fact(facts, name)) {
            return;
        }
        facts.push_back({ std::move(name), { std::move(value) }, kind });
    }

    /// Adds the fact an underline says (fontStyle `bits`): underlined a key, with a dotted
    /// underline (16) too a partial key.
    void add_underline_facts(Facts& facts, int bits)
    {
        if ((bits & 4) && (bits & 16)) {
            add_fact(facts, "partial");
        } else if (bits & 4) {
            add_fact(facts, "key");
        }
    }

    /// Adds the facts a text cell's look says, as an ellipse's does: its underline (a key or
    /// partial key) and its dashes (derived).
    void add_text_cell_facts(Facts& facts, const Values& style)
    {
        add_underline_facts(facts, font_bits(style));
        if (is(style, "dashed", "1")) {
            add_fact(facts, "derived");
        }
    }

    /// A shape of this kind, with nothing else known of it.
    Shape shape(std::string kind)
    {
        Shape s;
        s.kind = std::move(kind);
        return s;
    }

    /// draw.io's table (`shape=table`) with a header: the Entity Relation palette's tables. A table
    /// without one (startSize 0) is the general palette's, which draws any grid.
    bool is_table(const Vertex& v)
    {
        return is(*v.style, "shape", "table") && number(*v.style, "startSize") > 0;
    }

    /// A vertical stacked swimlane: draw.io's Entity and List, and UML's class box.
    bool is_stack(const std::vector<std::string>& names, const Values& style)
    {
        return has_name(names, "swimlane") && is(style, "childLayout", "stackLayout")
            && !is(style, "horizontal", "0");
    }

    /// The Entity Relation palette's stacked Entity: a rounded swimlane with a 50 pixel header.
    bool is_entity_stack(const std::vector<std::string>& names, const Values& style)
    {
        return is_stack(names, style) && number(style, "startSize") == 50
            && is(style, "rounded", "1");
    }

    /// A cell of text: the palette's `text` items, or a label with no outline and no shape.
    bool is_text(const Vertex& v)
    {
        if (value_of(*v.style, "shape")) {
            return false;
        }
        return has_name(*v.names, "text") || has_name(*v.names, "label")
            || is(*v.style, "strokeColor", "none");
    }

    /// Whether a vertex is drawn as an ellipse, single or double.
    bool is_ellipse(const std::vector<std::string>& names, const Values& style)
    {
        const std::string* shape = value_of(style, "shape");
        if (shape) {
            return *shape == "ellipse" || *shape == "doubleEllipse";
        }
        return has_name(names, "ellipse") || has_name(names, "doubleEllipse");
    }
    /// The same for a vertex.
    bool is_ellipse(const Vertex& v) { return is_ellipse(*v.names, *v.style); }

    /// Whether a vertex is drawn as a rhombus.
    bool is_rhombus(const std::vector<std::string>& names, const Values& style)
    {
        const std::string* shape = value_of(style, "shape");
        return shape ? *shape == "rhombus" : has_name(names, "rhombus");
    }

    /// A plain box: no named shape but a rectangle (draw.io's `ext`, for the double-bordered weak
    /// entity), and no perimeter that makes it round or a diamond.
    bool is_box(const Vertex& v)
    {
        const std::string* shape = value_of(*v.style, "shape");
        if (shape && *shape != "ext" && *shape != "rect" && *shape != "rectangle") {
            return false;
        }
        for (const auto& n : *v.names) {
            if (n != "rounded" && n != "label") {
                return false;
            }
        }
        const std::string* perimeter = value_of(*v.style, "perimeter");
        return !perimeter || (*perimeter != "ellipsePerimeter" && *perimeter != "rhombusPerimeter");
    }

    /// A line drawn without arrowheads, as Chen's lines are.
    bool is_plain(const Line& l)
    {
        const std::string* start = value_of(*l.style, "startArrow");
        return is(*l.style, "endArrow", "none") && (!start || *start == "none" || start->empty());
    }

    /// A line drawn without arrowheads, single or double (`shape=link`, which draws none whatever
    /// arrowheads its style names): EER's lines to a specialization circle, double for total
    /// participation.
    bool is_plain_or_double(const Line& l)
    {
        return is_plain(l) || drawio::is_double_line(*l.style);
    }

    /// Vertices by id (a later one with the same id wins, as in the importer) and their children.
    struct Tree {
        std::map<std::string_view, const Vertex*, std::less<>> by_id;
        std::map<std::string_view, std::vector<const Vertex*>, std::less<>> children;

        /// Notes the vertices and their children. `vertices` must outlive this.
        explicit Tree(const std::vector<Vertex>& vertices)
        {
            for (const auto& v : vertices) {
                by_id[v.id] = &v;
            }
            for (const auto& v : vertices) {
                if (v.parent && by_id.count(*v.parent) && *v.parent != v.id) {
                    children[*v.parent].push_back(&v);
                }
            }
        }
        /// The vertices whose parent is `id`, in the order of the page.
        [[nodiscard]] const std::vector<const Vertex*>& kids(std::string_view id) const
        {
            static const std::vector<const Vertex*> kNone;
            auto it = children.find(id);
            return it == children.end() ? kNone : it->second;
        }
        /// A table row's cells, left to right: its key column, its name, then any more.
        [[nodiscard]] std::vector<const Vertex*> cells(std::string_view row) const
        {
            std::vector<const Vertex*> out = kids(row);
            std::stable_sort(out.begin(), out.end(),
                [](const Vertex* a, const Vertex* b) { return a->x < b->x; });
            return out;
        }
    };

} // namespace

std::vector<std::string> lines_of(const std::vector<std::string>& texts)
{
    std::vector<std::string> out;
    for (const auto& t : texts) {
        for (std::size_t start = 0; start <= t.size();) {
            std::size_t end = t.find('\n', start);
            if (end == std::string::npos) {
                end = t.size();
            }
            if (auto line = js_trim(std::string_view(t).substr(start, end - start));
                !line.empty()) {
                out.emplace_back(line);
            }
            start = end + 1;
        }
    }
    return out;
}

std::optional<std::string> arrow_multiplicity(std::string_view arrow)
{
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 6> kArrows { {
        { "ERmandOne", "1" },
        { "ERone", "1" },
        { "ERzeroToOne", "0..1" },
        { "ERoneToMany", "1..*" },
        { "ERzeroToMany", "0..*" },
        { "ERmany", "*" },
    } };
    for (const auto& [name, multiplicity] : kArrows) {
        if (name == arrow) {
            return std::string(multiplicity);
        }
    }
    return std::nullopt;
}

namespace {

    /// A multiplicity's parts, as is_multiplicity reads them: its bounds and whether they were
    /// Chen's (min,max) pair.
    struct Bounds {
        std::string_view lower, upper;
        bool pair = false;
    };

    /// Reads a label that is only a multiplicity, such as `0..1`, `*` or `n`. With `chen`, it also
    /// takes `N` and `M` and Chen's `(min,max)` pair, such as `(1,N)`.
    std::optional<Bounds> bounds_of(std::string_view text, bool chen)
    {
        std::size_t i = 0;
        auto blanks = [&] {
            while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) {
                ++i;
            }
        };
        // `*`, `n` or digits; with `chen`, also `N` and `M`.
        auto bound = [&]() -> std::optional<std::string_view> {
            const std::size_t from = i;
            if (i < text.size()
                && (text[i] == '*' || text[i] == 'n'
                    || (chen && (text[i] == 'N' || text[i] == 'M')))) {
                ++i;
                if (i < text.size() && std::isalnum(static_cast<unsigned char>(text[i]))) {
                    return std::nullopt;
                }
                return text.substr(from, 1);
            }
            while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) {
                ++i;
            }
            if (i == from) {
                return std::nullopt;
            }
            return text.substr(from, i - from);
        };
        Bounds out;
        blanks();
        if (chen && i < text.size() && text[i] == '(') {
            ++i;
            blanks();
            auto lower = bound();
            blanks();
            if (!lower || i >= text.size() || text[i] != ',') {
                return std::nullopt;
            }
            ++i;
            blanks();
            auto upper = bound();
            blanks();
            if (!upper || i >= text.size() || text[i] != ')') {
                return std::nullopt;
            }
            ++i;
            blanks();
            if (i != text.size()) {
                return std::nullopt;
            }
            return Bounds { *lower, *upper, true };
        }
        auto lower = bound();
        if (!lower) {
            return std::nullopt;
        }
        out.lower = *lower;
        blanks();
        if (text.substr(i, 2) == "..") {
            i += 2;
            blanks();
            auto upper = bound();
            if (!upper) {
                return std::nullopt;
            }
            out.upper = *upper;
            blanks();
        }
        if (i != text.size()) {
            return std::nullopt;
        }
        return out;
    }

    /// Whether the end of a multiplicity means any number.
    bool is_many(std::string_view bound)
    {
        return bound == "*" || bound == "n" || bound == "N" || bound == "M";
    }

} // namespace

bool is_multiplicity(std::string_view text, bool chen) { return bounds_of(text, chen).has_value(); }

std::string range_of(std::string_view text)
{
    auto b = bounds_of(text, true);
    // A single bound (`1`, Chen's ratio `N`) as written.
    if (!b || (!b->pair && b->upper.empty())) {
        return std::string(js_trim(text));
    }
    std::string upper = is_many(b->upper) ? "*" : std::string(b->upper);
    if (b->lower == upper) {
        return upper;
    }
    return std::string(b->lower) + ".." + upper;
}

std::optional<std::string> pair_of(std::string_view text)
{
    auto b = bounds_of(text, true);
    if (!b) {
        return std::nullopt;
    }
    const bool alone = !b->pair && b->upper.empty();
    if (alone && is_many(b->lower)) {
        return std::string("(0,N)"); // `*`, Chen's `N`
    }
    if (is_many(b->lower)) {
        return std::nullopt;
    }
    const std::string lo(b->lower);
    if (alone) {
        return "(" + lo + "," + lo + ")";
    }
    return "(" + lo + "," + (is_many(b->upper) ? std::string("N") : std::string(b->upper)) + ")";
}

int least_of(std::string_view text)
{
    auto b = bounds_of(text, true);
    if (!b || is_many(b->lower)) {
        return 0;
    }
    int n = 0;
    for (char c : b->lower) {
        n = std::min(n * 10 + (c - '0'), 1000000);
    }
    return n;
}

std::vector<std::string_view> key_marks(std::string_view marks)
{
    std::vector<std::string_view> out;
    for (std::size_t start = 0; start < marks.size();) {
        std::size_t end = marks.find_first_of(", ;/", start);
        if (end == std::string_view::npos) {
            end = marks.size();
        }
        if (const std::string_view token = js_trim(marks.substr(start, end - start));
            !token.empty()) {
            out.push_back(token);
        }
        start = end + 1;
    }
    return out;
}

namespace {
    /// Whether `mark` is `letters` (upper case, matched in either case) and then ASCII digits only:
    /// `fk1` and `FK` are numbered `FK` marks.
    bool numbered_mark(std::string_view mark, std::string_view letters)
    {
        return starts_with_ascii_icase(mark, letters)
            && std::all_of(mark.begin() + static_cast<std::ptrdiff_t>(letters.size()), mark.end(),
                [](char c) { return c >= '0' && c <= '9'; });
    }
} // namespace

bool is_foreign_mark(std::string_view mark) { return numbered_mark(mark, "FK"); }

Facts key_facts(std::string_view marks)
{
    Facts facts;
    std::string alternate;
    bool key = false, foreign = false;
    for (const std::string_view mark : key_marks(marks)) {
        if (ascii_iequals(mark, "PK")) {
            key = true;
        } else if (is_foreign_mark(mark)) {
            foreign = true;
        } else if (mark.size() > 2 && numbered_mark(mark, "AK")) {
            if (!alternate.empty()) {
                alternate += ", ";
            }
            alternate += "AK";
            alternate += mark.substr(2);
        }
    }
    if (key) {
        add_fact(facts, "key");
    }
    if (!alternate.empty()) {
        add_fact(facts, "alternate", alternate, FactValueKind::Text);
    }
    if (foreign) {
        add_fact(facts, "foreign");
    }
    return facts;
}

Facts ellipse_facts(const std::vector<std::string>& names, const Values& style)
{
    Facts facts;
    add_underline_facts(facts, font_bits(style));
    if (is(style, "shape", "doubleEllipse") || has_name(names, "doubleEllipse")) {
        add_fact(facts, "multivalued");
    }
    if (is(style, "dashed", "1")) {
        add_fact(facts, "derived");
    }
    return facts;
}

std::vector<std::string> attribute_lines(std::string_view text)
{
    std::vector<std::string> out;
    for (std::size_t start = 0; start <= text.size();) {
        std::size_t end = text.find('\n', start);
        if (end == std::string_view::npos) {
            end = text.size();
        }
        std::string_view line = js_trim(text.substr(start, end - start));
        if (!line.empty() && line.front() == '+') {
            line = js_trim(line.substr(1));
        }
        if (!line.empty()) {
            out.emplace_back(line);
        }
        start = end + 1;
    }
    return out;
}

bool is_er_vertex(const std::vector<std::string>& names, const Values& style)
{
    const std::string* shape = value_of(style, "shape");
    if (shape && (*shape == "associativeEntity" || shape->starts_with("mxgraph.er."))) {
        return true;
    }
    if (shape && *shape == "ext") {
        return is(style, "double", "1");
    }
    if (is_entity_stack(names, style)) {
        return true;
    }
    if (is_rhombus(names, style)) {
        return is(style, "double", "1");
    }
    return false;
}

namespace {

    /// An ellipse drawn as Chen's key or multivalued attribute: underlined, or double. Flowcharts
    /// draw double ellipses too, so one says an entity relation page only where it is an attribute
    /// (tied_as_attribute).
    bool is_marked_ellipse(const std::vector<std::string>& names, const Values& style)
    {
        return is_ellipse(names, style)
            && ((font_bits(style) & 4) != 0 || is(style, "shape", "doubleEllipse")
                || has_name(names, "doubleEllipse"));
    }

    /// EER's mark in a specialization circle: `d` disjoint, `o` overlapping, `u` a union (`U`,
    /// `∪`).
    std::optional<char> circle_mark(
        const std::vector<std::string>& names, const Values& style, std::string_view label)
    {
        if (!is_ellipse(names, style)) {
            return std::nullopt;
        }
        const std::string_view mark = js_trim(label);
        if (mark == "d" || mark == "o") {
            return mark.front();
        }
        if (mark == "U" || mark == "u" || mark == "∪") {
            return 'u';
        }
        return std::nullopt;
    }
    /// The same for a vertex.
    std::optional<char> circle_mark(const Vertex& v)
    {
        return circle_mark(*v.names, *v.style, v.label);
    }

    /// A specialization circle's lines: to its supertypes above it and its subtypes below it, each
    /// with the box at its other end.
    struct Specialization {
        char mark = 'd';
        std::vector<std::pair<std::size_t, const Vertex*>> above, below; // (line index, box)
    };

    /// One page's vertices and lines, read as an ER diagram: whether it is one, and what it says.
    /// Holds the two by reference, and the tree of the vertices, built once.
    struct PageReader {
        const std::vector<Vertex>& vertices;
        const std::vector<Line>& lines;
        const Tree tree;

        /// Reads a page of these vertices and lines, which must outlive this.
        PageReader(const std::vector<Vertex>& vertices_in, const std::vector<Line>& lines_in)
            : vertices(vertices_in)
            , lines(lines_in)
            , tree(vertices_in)
        {
        }
        /// A temporary vector, const or not, would dangle.
        template <class V, class L>
            requires(!std::is_lvalue_reference_v<V> || !std::is_lvalue_reference_v<L>)
        PageReader(V&&, L&&) = delete;

        /// Whether the page is an ER diagram (see drawio_er::is_er_page).
        [[nodiscard]] bool is_er_page(bool flowchart_symbols) const;
        /// What the page says, read as an ER diagram (see drawio_er::read_page).
        [[nodiscard]] Reading read() const;
        /// The specialization `circle` draws (is_er_page says what one is), given the indices of
        /// its lines.
        [[nodiscard]] std::optional<Specialization> specialization(
            const Vertex& circle, const std::vector<std::size_t>& at) const;
        /// The anchor of a box that may be Barker's supertype: an unlabelled box holding one
        /// labelled `mxgraph.er.anchor` (the supertype's name) with nothing inside it; or null.
        [[nodiscard]] const Vertex* anchor_of(const Vertex& box) const;
        /// Barker's supertypes with their subtypes inside them, as draw.io's ER palette draws them,
        /// by the box's id, with their anchors: a box with an anchor (anchor_of) and at least one
        /// subtype besides it, each a labelled box with nothing inside it or such a supertype in
        /// turn. Worked out inside out, without recursion.
        [[nodiscard]] std::map<std::string_view, const Vertex*, std::less<>>
        barker_supertypes() const;
    };

    std::optional<Specialization> PageReader::specialization(
        const Vertex& circle, const std::vector<std::size_t>& at) const
    {
        const auto mark = circle_mark(circle);
        if (!mark || !tree.kids(circle.id).empty()) {
            return std::nullopt;
        }
        Specialization s;
        s.mark = *mark;
        const double middle = circle.y + circle.height / 2;
        for (std::size_t i : at) {
            const Line& l = lines[i];
            if (l.source == l.target || !is_plain_or_double(l)) {
                return std::nullopt;
            }
            const auto other = tree.by_id.find(l.source == circle.id ? l.target : l.source);
            if (other == tree.by_id.end()) {
                return std::nullopt;
            }
            const Vertex& box = *other->second;
            // A plain box: no picture, nothing inside it.
            if (!is_box(box) || box.label.empty() || box.parent != circle.parent
                || value_of(*box.style, "image") || !tree.kids(box.id).empty()) {
                return std::nullopt;
            }
            const double box_middle = box.y + box.height / 2;
            if (box_middle < middle) {
                s.above.emplace_back(i, &box);
            } else if (box_middle > middle) {
                s.below.emplace_back(i, &box);
            } else {
                return std::nullopt;
            }
        }
        const bool ok = s.mark == 'u' ? s.above.size() >= 2 && s.below.size() == 1
                                      : s.above.size() == 1 && !s.below.empty();
        if (!ok) {
            return std::nullopt;
        }
        return s;
    }

    /// Each vertex's lines, by index.
    std::map<std::string_view, std::vector<std::size_t>, std::less<>> lines_by_end(
        const std::vector<Line>& lines)
    {
        std::map<std::string_view, std::vector<std::size_t>, std::less<>> out;
        for (std::size_t i = 0; i < lines.size(); ++i) {
            out[lines[i].source].push_back(i);
            if (lines[i].target != lines[i].source) {
                out[lines[i].target].push_back(i);
            }
        }
        return out;
    }

    const Vertex* PageReader::anchor_of(const Vertex& box) const
    {
        if (!is_box(box) || !box.label.empty()) {
            return nullptr;
        }
        const Vertex* anchor = nullptr;
        for (const Vertex* k : tree.kids(box.id)) {
            if (is(*k->style, "shape", "mxgraph.er.anchor")) {
                if (anchor || k->label.empty() || !tree.kids(k->id).empty()) {
                    return nullptr;
                }
                anchor = k;
            }
        }
        return anchor;
    }

    std::map<std::string_view, const Vertex*, std::less<>> PageReader::barker_supertypes() const
    {
        std::map<std::string_view, const Vertex*, std::less<>> out;
        std::map<std::string_view, bool, std::less<>> known;
        struct Entry {
            const Vertex* box;
            const Vertex* anchor; // anchor_of(box), never null
            bool pushed = false; // its kids are on the stack
        };
        for (const auto& root : vertices) {
            if (tree.by_id.at(root.id) != &root || known.count(root.id)) {
                continue;
            }
            const Vertex* root_anchor = anchor_of(root);
            if (!root_anchor) {
                continue;
            }
            std::vector<Entry> stack { { &root, root_anchor } };
            std::set<std::string_view, std::less<>> open;
            while (!stack.empty()) {
                const auto [v, anchor, pushed] = stack.back();
                if (known.count(v->id)) {
                    stack.pop_back();
                    continue;
                }
                if (!pushed) {
                    stack.back().pushed = true;
                    open.insert(v->id);
                    for (const Vertex* k : tree.kids(v->id)) {
                        if (k != anchor && !known.count(k->id) && !open.count(k->id)) {
                            if (const Vertex* a = anchor_of(*k)) {
                                stack.push_back({ k, a });
                            }
                        }
                    }
                    continue;
                }
                bool ok = true, subtypes = false;
                for (const Vertex* k : tree.kids(v->id)) {
                    if (k == anchor) {
                        continue;
                    }
                    auto nested = known.find(k->id); // one still open is a cycle
                    const bool leaf = is_box(*k) && !k->label.empty() && tree.kids(k->id).empty();
                    if (leaf || (nested != known.end() && nested->second)) {
                        subtypes = true;
                    } else {
                        ok = false;
                    }
                }
                known[v->id] = ok && subtypes;
                if (ok && subtypes) {
                    out.emplace(v->id, anchor);
                }
                open.erase(v->id);
                stack.pop_back();
            }
        }
        return out;
    }

    bool PageReader::is_er_page(bool flowchart_symbols) const
    {
        auto certain = [&](const Vertex& v) {
            return is_er_vertex(*v.names, *v.style)
                && !(flowchart_symbols && is_rhombus(*v.names, *v.style));
        };
        if (std::any_of(vertices.begin(), vertices.end(), certain)
            || std::any_of(
                lines.begin(), lines.end(), [](const Line& l) { return is_er_line(*l.style); })) {
            return true;
        }
        // A table of the palette: a row whose key column is marked.
        for (const auto& v : vertices) {
            if (!is_table(v)) {
                continue;
            }
            for (const Vertex* row : tree.kids(v.id)) {
                if (!is(*row->style, "shape", "tableRow")) {
                    continue;
                }
                const auto cells = tree.cells(row->id);
                if (cells.size() >= 2 && !key_facts(cells[0]->label).empty()) {
                    return true;
                }
            }
        }
        // EER's specialization circle, on a page with nothing of another library's (an org chart's
        // ellipse with a letter in it is no circle): no swimlane, no picture, and no stencil but
        // the general palette's plain shapes and the ER palette's.
        std::map<std::string_view, std::pair<const Vertex*, std::vector<std::size_t>>, std::less<>>
            circles;
        if (!flowchart_symbols) {
            for (const auto& v : vertices) {
                if (tree.by_id.at(v.id) == &v && circle_mark(v)) {
                    circles[v.id].first = &v;
                }
            }
        }
        // Not `process`, `parallelogram` or `hexagon`: beside a diamond they make a flowchart page
        // (drawio_flowchart::is_flowchart_page).
        static const std::set<std::string_view, std::less<>> kPlain { "ext", "rect", "rectangle",
            "ellipse", "note", "document", "cloud", "cylinder", "cylinder3", "triangle",
            "trapezoid", "card", "tape", "callout", "step", "cube", "link" };
        auto foreign = [](const Vertex& v) {
            for (const auto& n : *v.names) {
                if (n == "swimlane" || n == "image") {
                    return true;
                }
            }
            if (value_of(*v.style, "image")) {
                return true;
            }
            const std::string* shape = value_of(*v.style, "shape");
            return shape && !kPlain.count(*shape) && !shape->starts_with("mxgraph.er.");
        };
        if (!circles.empty() && std::none_of(vertices.begin(), vertices.end(), foreign)) {
            // The circles' lines only.
            for (std::size_t i = 0; i < lines.size(); ++i) {
                for (std::string_view end : { lines[i].source, lines[i].target }) {
                    if (auto it = circles.find(end); it != circles.end()) {
                        it->second.second.push_back(i);
                        if (lines[i].source == lines[i].target) {
                            break;
                        }
                    }
                }
            }
            for (const auto& [id, circle] : circles) {
                if (!circle.second.empty() && specialization(*circle.first, circle.second)) {
                    return true;
                }
            }
        }
        // Chen's marked attribute: an underlined or double ellipse whose lines are plain, one of
        // them to a labelled box or a diamond and the others to ellipses (its parts).
        std::map<std::string_view, std::vector<const Line*>, std::less<>> marked;
        for (const auto& v : vertices) {
            if (is_marked_ellipse(*v.names, *v.style)) {
                marked[v.id];
            }
        }
        if (marked.empty()) {
            return false;
        }
        for (const auto& l : lines) {
            for (std::string_view end : { l.source, l.target }) {
                if (auto it = marked.find(end); it != marked.end()) {
                    it->second.push_back(&l);
                }
            }
        }
        for (const auto& [id, at] : marked) {
            int owners = 0;
            bool plain = true;
            for (const Line* l : at) {
                plain = plain && is_plain(*l) && l->source != l->target;
                auto o = tree.by_id.find(l->source == id ? l->target : l->source);
                if (o == tree.by_id.end()) {
                    continue;
                }
                const Vertex& other = *o->second;
                if (is_ellipse(other)) {
                    continue;
                }
                if (is_rhombus(*other.names, *other.style)
                    || (is_box(other) && !other.label.empty())) {
                    ++owners;
                } else {
                    plain = false;
                }
            }
            if (plain && owners == 1) {
                return true;
            }
        }
        return false;
    }

} // namespace

bool is_subset_mark(std::string_view label)
{
    label = js_trim(label);
    return label == "⊂" || label == "⊃";
}

bool is_er_line(const Values& style)
{
    for (const char* key : { "startArrow", "endArrow" }) {
        if (const std::string* arrow = value_of(style, key); arrow && arrow_multiplicity(*arrow)) {
            return true;
        }
    }
    return false;
}

bool may_be_er(const std::vector<std::string>& names, const Values& style, std::string_view label)
{
    return is_er_vertex(names, style) || is(style, "shape", "table")
        || is_marked_ellipse(names, style) || circle_mark(names, style, label);
}

bool is_er_page(
    const std::vector<Vertex>& vertices, const std::vector<Line>& lines, bool flowchart_symbols)
{
    return PageReader(vertices, lines).is_er_page(flowchart_symbols);
}

Reading read_page(const std::vector<Vertex>& vertices, const std::vector<Line>& lines)
{
    return PageReader(vertices, lines).read();
}

std::optional<Reading> read_er_page(
    const std::vector<Vertex>& vertices, const std::vector<Line>& lines)
{
    const PageReader reader(vertices, lines);
    if (!reader.is_er_page(false)) {
        return std::nullopt;
    }
    return reader.read();
}

std::string_view Reading::end_of(std::string_view id) const
{
    // A row's cell goes to its row, and an empty row's to its table.
    for (int guard = 0; guard < 2; ++guard) {
        auto it = absorbed.find(id);
        if (it == absorbed.end()) {
            break;
        }
        id = it->second;
    }
    return id;
}

namespace {

    Reading PageReader::read() const
    {
        const auto& by_id = tree.by_id;
        // Each vertex's lines, by index.
        const auto lines_at = lines_by_end(lines);
        auto degree = [&](std::string_view id) {
            auto it = lines_at.find(id);
            return it == lines_at.end() ? std::size_t { 0 } : it->second.size();
        };
        auto all_text = [&](const Vertex& v) {
            const auto& kids = tree.kids(v.id);
            return !kids.empty() && std::all_of(kids.begin(), kids.end(), [&](const Vertex* k) {
                return is_text(*k) && tree.kids(k->id).empty();
            });
        };

        Reading r;
        auto taken = [&](std::string_view id) {
            return r.shapes.count(id) > 0 || r.absorbed.count(id) > 0;
        };

        // A vertex that can be an attribute where it sits: an ellipse or a leaf of text, with only
        // ellipses and leaves of text inside it (a composite's parts). Worked out once for each
        // vertex, children first, without recursion.
        std::map<std::string_view, bool, std::less<>> attributable;
        auto can_be_attribute = [&](const Vertex& root) {
            if (auto known = attributable.find(root.id); known != attributable.end()) {
                return known->second;
            }
            std::vector<std::pair<const Vertex*, bool>> stack { { &root,
                false } }; // vertex, children pushed
            std::set<std::string_view, std::less<>> open;
            while (!stack.empty()) {
                auto& [v, pushed] = stack.back();
                if (attributable.count(v->id)) {
                    stack.pop_back();
                    continue;
                }
                const auto& kids = tree.kids(v->id);
                if (!pushed) {
                    pushed = true;
                    open.insert(v->id);
                    const Vertex* at = v; // the reference dies with the pushes below
                    for (const Vertex* k : tree.kids(at->id)) {
                        if (!attributable.count(k->id) && !open.count(k->id)) {
                            stack.emplace_back(k, false);
                        }
                    }
                    continue;
                }
                const bool own = is_text(*v) ? kids.empty() : is_ellipse(*v);
                const bool ok = own && std::all_of(kids.begin(), kids.end(), [&](const Vertex* k) {
                    auto it = attributable.find(k->id);
                    return it != attributable.end() && it->second; // one still open is a cycle
                });
                attributable[v->id] = ok;
                open.erase(v->id);
                stack.pop_back();
            }
            return attributable[root.id];
        };
        // The attributes a vertex holds (an exported entity's rows, a composite's parts).
        auto nested = [&](const Vertex& owner) {
            std::vector<const Vertex*> stack { &owner };
            while (!stack.empty()) {
                const Vertex* at = stack.back();
                stack.pop_back();
                for (const Vertex* k : tree.kids(at->id)) {
                    if (taken(k->id) || !can_be_attribute(*k)) {
                        continue;
                    }
                    if (k->label.empty() && tree.kids(k->id).empty()) {
                        continue;
                    }
                    Shape s = shape("attribute");
                    if (is_ellipse(*k)) {
                        s.facts = ellipse_facts(*k->names, *k->style);
                    } else {
                        add_text_cell_facts(s.facts, *k->style);
                    }
                    r.shapes.emplace(std::string(k->id), std::move(s));
                    stack.push_back(k);
                }
            }
        };

        for (const auto& v : vertices) {
            if (by_id.at(v.id) != &v || taken(v.id)) {
                continue;
            }
            if (is_table(v)) {
                r.shapes.emplace(std::string(v.id), shape("entity"));
                for (const Vertex* row : tree.kids(v.id)) {
                    if (!is(*row->style, "shape", "tableRow")) {
                        continue;
                    }
                    const auto cells = tree.cells(row->id);
                    for (const Vertex* c : cells) {
                        r.absorbed.emplace(std::string(c->id), std::string(row->id));
                    }
                    const Vertex* name_cell = cells.size() >= 2 ? cells[1]
                        : cells.empty()                         ? nullptr
                                                                : cells[0];
                    std::string name(name_cell ? name_cell->label : row->label);
                    if (name.empty()) {
                        r.absorbed.emplace(std::string(row->id), std::string(v.id));
                        continue;
                    }
                    Shape s = shape("attribute");
                    s.row = true;
                    if (name != row->label) {
                        s.name = name;
                    }
                    if (cells.size() >= 2) {
                        s.key = std::string(cells[0]->label);
                        s.key_width = cells[0]->width;
                        s.name_width = cells[1]->width;
                        s.facts = key_facts(cells[0]->label);
                    }
                    if (name_cell) {
                        if (const std::string* f = value_of(*name_cell->style, "fontStyle")) {
                            s.font_style = *f;
                        }
                        // An underlined name is a key, with a dotted underline too a partial key:
                        // it says which of the two the key column's `PK` is.
                        Facts underlined;
                        add_underline_facts(underlined, font_bits(*name_cell->style));
                        if (!underlined.empty()) {
                            for (auto& f : s.facts) {
                                if (f.name != "key" && f.name != "partial") {
                                    underlined.push_back(std::move(f));
                                }
                            }
                            s.facts = std::move(underlined);
                        }
                    }
                    for (std::size_t i = 2; i < cells.size(); ++i) {
                        if (!cells[i]->label.empty()) {
                            s.classifiers.emplace_back(cells[i]->label);
                        }
                    }
                    r.shapes.emplace(std::string(row->id), std::move(s));
                }
                nested(v); // rows written back as cells of text
            } else if (is_stack(*v.names, *v.style) && all_text(v) && !v.label.empty()) {
                // The palette's Entity (one text cell of `+Attribute` lines) or its List (a cell
                // per line).
                r.shapes.emplace(std::string(v.id), shape("entity"));
                for (const Vertex* cell : tree.kids(v.id)) {
                    auto names = attribute_lines(cell->label);
                    if (names.size() == 1) {
                        Shape s = shape("attribute");
                        if (names.front() != cell->label) {
                            s.name = names.front();
                        }
                        add_text_cell_facts(s.facts, *cell->style);
                        r.shapes.emplace(std::string(cell->id), std::move(s));
                        continue;
                    }
                    r.absorbed.emplace(std::string(cell->id), std::string(v.id));
                    auto& texts = r.text_attributes[std::string(v.id)];
                    for (std::size_t i = 0; i < names.size(); ++i) {
                        texts.push_back(
                            { std::string(cell->id) + "#" + std::to_string(i + 1), names[i] });
                    }
                }
            } else if (is(*v.style, "shape", "associativeEntity")) {
                r.shapes.emplace(std::string(v.id), shape("associative"));
                nested(v);
            } else if (is_rhombus(*v.names, *v.style)) {
                // Kept as an element even when binary: the importer does not guess which diamonds
                // are only a line.
                Shape s = shape("relationship");
                if (is(*v.style, "double", "1")) {
                    add_fact(s.facts, "identifying");
                }
                r.shapes.emplace(std::string(v.id), std::move(s));
                nested(v);
            }
        }
        // Barker's supertypes, named by their anchors, and the subtypes inside them, each beside
        // its supertype in the model with a subtype line to it.
        std::vector<std::pair<std::string_view, const Vertex*>>
            barker; // the supertypes read, with their anchors
        for (const auto& [box, anchor] : barker_supertypes()) {
            if (!taken(box)) {
                barker.emplace_back(box, anchor);
            }
        }
        for (const auto& [box, anchor] : barker) {
            Shape s = shape("entity");
            s.name = std::string(js_trim(anchor->label));
            s.named_by_anchor = true;
            r.shapes.emplace(std::string(box), std::move(s));
            r.absorbed.emplace(std::string(anchor->id), std::string(box));
        }
        for (const auto& [box, anchor] : barker) {
            for (const Vertex* k : tree.kids(box)) {
                if (k == anchor) {
                    continue;
                }
                if (auto it = r.shapes.find(k->id); it != r.shapes.end()) {
                    it->second.supertype = std::string(box);
                } else if (!taken(k->id)) {
                    Shape s = shape("entity");
                    s.supertype = std::string(box);
                    r.shapes.emplace(std::string(k->id), std::move(s));
                }
            }
        }

        // Chen's boxes: a labelled box joined to something, or holding attributes, and nothing
        // else.
        for (const auto& v : vertices) {
            if (by_id.at(v.id) != &v || taken(v.id) || !is_box(v) || v.label.empty()) {
                continue;
            }
            if (v.parent && taken(*v.parent)) {
                continue;
            }
            const auto& kids = tree.kids(v.id);
            if (!std::all_of(kids.begin(), kids.end(),
                    [&](const Vertex* k) { return can_be_attribute(*k); })) {
                continue;
            }
            if (degree(v.id) == 0 && kids.empty()) {
                continue;
            }
            r.shapes.emplace(std::string(v.id), shape("entity"));
            nested(v);
        }

        // EER's specialization circles between entities: a category set of the subtype lines, its
        // stem the line to the supertype (to the subtype, for a union), double when it is complete.
        // The discriminator on the stem is the set's name, and a subset mark on a subtype's line
        // says only that it is one.
        bool categories = false;
        for (const auto& v : vertices) {
            if (by_id.at(v.id) != &v || taken(v.id) || !circle_mark(v)) {
                continue;
            }
            auto here = lines_at.find(v.id);
            if (here == lines_at.end()) {
                continue;
            }
            auto spec = specialization(v, here->second);
            auto entity = [&](const std::pair<std::size_t, const Vertex*>& end) {
                auto it = r.shapes.find(end.second->id);
                return it != r.shapes.end() && it->second.kind == "entity"
                    && !r.lines.count(end.first);
            };
            if (!spec || !std::all_of(spec->above.begin(), spec->above.end(), entity)
                || !std::all_of(spec->below.begin(), spec->below.end(), entity)) {
                continue;
            }
            const bool is_union = spec->mark == 'u';
            const auto& stem = is_union ? spec->below.front() : spec->above.front();
            const auto& members = is_union ? spec->above : spec->below;
            Shape set = shape("category");
            // A subset mark is no name (the importer counts it).
            if (const std::string_view name = js_trim(lines[stem.first].label);
                !name.empty() && !is_subset_mark(name)) {
                set.name = std::string(name);
            }
            if (spec->mark == 'o') {
                add_fact(set.facts, "overlap", "overlapping");
            }
            if (drawio::is_double_line(*lines[stem.first].style)) {
                add_fact(set.facts, "complete");
            }
            set.stem = std::string(stem.second->id);
            r.shapes.emplace(std::string(v.id), std::move(set));
            r.stems.emplace(stem.first, std::string(v.id));
            for (const auto& [index, box] : members) {
                LineReading line;
                line.kind = "subtype";
                // From the subtype to the supertype.
                line.source = std::string(is_union ? stem.second->id : box->id);
                line.target = std::string(is_union ? box->id : stem.second->id);
                line.in = std::string(v.id);
                // Its labels at its ends (the line's own among them, when it sits at one) are its
                // label's.
                for (const auto* side :
                    { lines[index].source_labels, lines[index].target_labels }) {
                    if (side) {
                        for (const auto& text : *side) {
                            const std::string_view t = js_trim(text);
                            if (t.empty()) {
                                continue;
                            }
                            if (is_subset_mark(t)) {
                                ++line.subset_marks;
                            } else {
                                line.rest.emplace_back(t);
                            }
                        }
                    }
                }
                r.lines.emplace(index, std::move(line));
            }
            categories = true;
        }

        // Chen's ellipses: a tree of ellipses joined by plain lines (an attribute and its parts,
        // and theirs) tied by one plain line to one owner, an entity or a relationship. Each is the
        // attribute of the one above it, and the lines are their ties. Worked out a tree at a time,
        // without recursion.
        auto is_owner = [&](std::string_view id) {
            auto it = r.shapes.find(id);
            return it != r.shapes.end() && it->second.kind != "attribute";
        };
        auto loose_ellipse = [&](std::string_view id) {
            auto it = by_id.find(id);
            return it != by_id.end() && !taken(id) && is_ellipse(*it->second)
                && !it->second->parent;
        };
        auto other = [&](const Line& l, std::string_view id) {
            return l.source == id ? l.target : l.source;
        };
        struct Tie {
            std::string_view owner;
            std::size_t line = 0;
        };
        std::vector<std::pair<const Vertex*, Tie>> tied; // in the order they are tied, owners first
        std::set<std::string_view, std::less<>> seen;
        for (const auto& v : vertices) {
            if (seen.count(v.id) || !loose_ellipse(v.id)) {
                continue;
            }
            // The ellipses joined to this one, and the lines that leave them.
            std::vector<std::string_view> group { v.id };
            seen.insert(v.id);
            std::size_t inner = 0; // lines between two of them, each counted from both ends
            std::vector<std::pair<std::string_view, std::size_t>>
                out; // (ellipse, line) to something else
            bool ok = true;
            for (std::size_t at = 0; at < group.size(); ++at) {
                auto lines_here = lines_at.find(group[at]);
                if (lines_here == lines_at.end()) {
                    continue;
                }
                for (std::size_t i : lines_here->second) {
                    const Line& l = lines[i];
                    const std::string_view o = other(l, group[at]);
                    if (o == group[at] || !is_plain(l)) {
                        ok = false; // a loop, or a line that is no tie
                    }
                    if (loose_ellipse(o)) {
                        ++inner;
                        if (seen.insert(o).second) {
                            group.push_back(o);
                        }
                    } else {
                        out.emplace_back(group[at], i);
                    }
                }
            }
            // A group (one line fewer than ellipses) with one line out, to its owner.
            if (!ok || inner != 2 * (group.size() - 1) || out.size() != 1
                || !is_owner(other(lines[out[0].second], out[0].first))) {
                continue;
            }
            // Down from the ellipse tied to the owner: each takes the one it was reached from as
            // owner.
            const auto [root, root_line] = out[0];
            std::vector<std::pair<std::string_view, Tie>> queue { { root,
                Tie { other(lines[root_line], root), root_line } } };
            std::set<std::string_view, std::less<>> placed { root };
            for (std::size_t at = 0; at < queue.size(); ++at) {
                const std::string_view here = queue[at].first;
                tied.emplace_back(by_id.at(here), queue[at].second);
                for (std::size_t i : lines_at.at(here)) {
                    const std::string_view o = other(lines[i], here);
                    if (loose_ellipse(o) && placed.insert(o).second) {
                        queue.emplace_back(o, Tie { here, i });
                    }
                }
            }
        }
        for (const auto& [v, t] : tied) {
            Shape s = shape("attribute");
            s.owner = std::string(t.owner);
            s.facts = ellipse_facts(*v->names, *v->style);
            r.ties.emplace(t.line, std::string(v->id));
            r.shapes.emplace(std::string(v->id), std::move(s));
        }
        // Ellipses inside a tied one (an exported composite) are its parts.
        for (const auto& [v, t] : tied) {
            nested(*v);
        }

        // The order to add the vertices in: after their owner, or the vertex they sit in.
        {
            auto& ranks = r.ranks;
            auto above = [&](std::string_view id) -> std::optional<std::string_view> {
                if (auto s = r.shapes.find(id); s != r.shapes.end()) {
                    if (s->second.owner) {
                        return std::string_view(*s->second.owner);
                    }
                    if (s->second.stem) {
                        return std::string_view(*s->second.stem);
                    }
                }
                auto v = by_id.find(id);
                if (v == by_id.end() || !v->second->parent || !by_id.count(*v->second->parent)) {
                    return std::nullopt;
                }
                return v->second->parent;
            };
            for (const auto& [id, _] : by_id) {
                std::vector<std::string_view> path;
                int base = 0;
                for (std::string_view at = id;;) {
                    if (auto known = ranks.find(at); known != ranks.end()) {
                        base = known->second + 1;
                        break;
                    }
                    path.push_back(at);
                    auto next = above(at);
                    if (!next || path.size() > vertices.size()) {
                        break;
                    }
                    at = *next;
                }
                for (auto p = path.rbegin(); p != path.rend(); ++p) {
                    ranks[std::string(*p)] = base++;
                }
            }
        }

        // The lines between them.
        auto kind_at = [&](std::string_view id) -> std::string_view {
            auto it = r.shapes.find(r.end_of(id));
            return it == r.shapes.end() ? std::string_view() : std::string_view(it->second.kind);
        };
        auto relation
            = [](std::string_view k) { return k == "relationship" || k == "associative"; };
        for (std::size_t index = 0; index < lines.size(); ++index) {
            const Line& l = lines[index];
            if (r.ties.count(index) || r.stems.count(index) || r.lines.count(index)) {
                continue;
            }
            const std::string_view ks = kind_at(l.source), kt = kind_at(l.target);
            const std::string* start = value_of(*l.style, "startArrow");
            const std::string* end = value_of(*l.style, "endArrow");
            std::optional<std::string> source_arrow
                = start ? arrow_multiplicity(*start) : std::nullopt;
            std::optional<std::string> target_arrow = end ? arrow_multiplicity(*end) : std::nullopt;
            LineReading reading;
            // Chen: an entity's part in a relationship (an associative entity takes part in one,
            // and entities take part in it).
            const bool forward
                = (ks == "entity" && relation(kt)) || (ks == "associative" && kt == "relationship");
            const bool backward
                = (kt == "entity" && relation(ks)) || (kt == "associative" && ks == "relationship");
            if (forward || backward) {
                reading.kind = "participates";
                reading.reverse = !forward;
                // An end's multiplicity is how many of its element take part for one of the other
                // end's. Chen's ratio (1, N, M) is the entity's end; a (min,max) pair says how many
                // of the relationship one entity takes part in, the relationship's end; a range
                // (`1..*`) is the end it is written at. A double line is total participation, the
                // relationship end's lower bound 1, unless a pair says it.
                RelationshipEnd entity, theirs; // the entity's end and the relationship's
                entity.multiplicity = reading.reverse ? target_arrow : source_arrow;
                theirs.multiplicity = reading.reverse ? source_arrow : target_arrow;
                auto read = [&](std::string text, bool at_relation) {
                    auto b = bounds_of(text, true);
                    if (!b) {
                        if (at_relation) {
                            ++reading.moved;
                        }
                        if (!entity.role) {
                            entity.role = std::move(text);
                        } else {
                            reading.rest.push_back(std::move(text));
                        }
                        return;
                    }
                    RelationshipEnd& at
                        = b->pair || (at_relation && !b->upper.empty()) ? theirs : entity;
                    std::string range = range_of(text);
                    if (!at.multiplicity) {
                        at.multiplicity = std::move(range);
                    } else if (range != *at.multiplicity) {
                        reading.rest.push_back(std::move(text));
                    }
                };
                for (auto& text : lines_of(reading.reverse ? l.target_labels : l.source_labels)) {
                    read(std::move(text), false);
                }
                for (auto& text : lines_of(reading.reverse ? l.source_labels : l.target_labels)) {
                    read(std::move(text), true);
                }
                if (drawio::is_double_line(*l.style) && !theirs.multiplicity) {
                    theirs.multiplicity = "1..*";
                }
                reading.source_end = std::move(entity);
                reading.target_end = std::move(theirs);
            } else if (((ks == "entity" || ks == "attribute")
                           && (kt == "entity" || kt == "attribute"))
                || source_arrow || target_arrow) {
                reading.kind = "relates";
                reading.source_end.multiplicity = source_arrow;
                reading.target_end.multiplicity = target_arrow;
                for (const auto& [texts, at] : { std::pair { l.source_labels, &reading.source_end },
                         std::pair { l.target_labels, &reading.target_end } }) {
                    for (auto& text : lines_of(texts)) {
                        if (is_multiplicity(text, true)) {
                            if (!at->multiplicity) {
                                at->multiplicity = range_of(text);
                            } else if (range_of(text) != *at->multiplicity) {
                                reading.rest.push_back(std::move(text));
                            }
                        } else if (!at->role) {
                            at->role = std::move(text);
                        } else {
                            reading.rest.push_back(std::move(text));
                        }
                    }
                }
                // er:relates is dashed unless identifying; draw.io's lines are solid unless dashed.
                reading.solid = !is(*l.style, "dashed", "1");
            } else {
                continue;
            }
            reading.row_end = ks == "attribute" || kt == "attribute";
            r.lines.emplace(index, std::move(reading));
        }

        // The notation the page is drawn in, where nothing on it is another's: Chen's diamonds,
        // tied ellipses or EER's circles without a table, a stacked Entity or List, a crow's foot
        // or a line straight between two entities (which Chen's notation would draw a diamond on);
        // Barker's nested subtypes without any of Chen's or a table.
        bool tables = !r.text_attributes.empty(), chen = categories || !r.ties.empty(),
             crows_feet = false, relates = false;
        for (const auto& [id, s] : r.shapes) {
            if (s.kind == "relationship" || s.kind == "associative") {
                chen = true;
            }
            if (s.row) {
                tables = true;
            }
        }
        for (const auto& v : vertices) {
            if (r.shapes.count(v.id) && (is_table(v) || is_stack(*v.names, *v.style))) {
                tables = true;
            }
        }
        for (const auto& [index, line] : r.lines) {
            if (line.kind == "relates") {
                relates = true;
            }
            if (is_er_line(*lines[index].style)) {
                crows_feet = true;
            }
        }
        if (chen && !tables && !crows_feet && !relates && barker.empty()) {
            r.notation = "chen";
        } else if (!barker.empty() && !chen && !tables) {
            r.notation = "barker";
        }
        return r;
    }

} // namespace

} // namespace dd::io::drawio_er

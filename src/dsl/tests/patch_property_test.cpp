// Random edits through update_source over the sample documents (the property test of the
// TypeScript implementation, ported): every operation sequence yields text that parses without
// errors back to the model the operation produces, local patches keep the comments they did not
// touch, and nearly every edit is a local patch rather than a reprint.

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <regex>
#include <sstream>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/model/json.hpp"

namespace patch_property_test {

using namespace dd;

namespace {

    std::vector<std::string> corpus()
    {
        std::vector<std::filesystem::path> files;
        for (const auto& entry : std::filesystem::directory_iterator(DIADRAW_CORPUS_DIR)) {
            if (entry.path().extension() == ".draw") {
                files.push_back(entry.path());
            }
        }
        std::sort(files.begin(), files.end());
        std::vector<std::string> out;
        for (const auto& f : files) {
            std::ifstream in(f, std::ios::binary);
            std::ostringstream text;
            text << in.rdbuf();
            out.push_back(text.str());
        }
        return out;
    }

    /// Uniform numbers in [0, 1) from a fixed seed, the same on every platform.
    class Picker {
    public:
        explicit Picker(std::uint32_t seed)
            : rng_(seed)
        {
        }
        double operator()() { return static_cast<double>(rng_()) / 4294967296.0; }
        template <typename T> const T* choose(const std::vector<T>& xs)
        {
            return xs.empty()
                ? nullptr
                : &xs[static_cast<std::size_t>((*this)() * static_cast<double>(xs.size()))];
        }

    private:
        std::mt19937 rng_;
    };

    template <typename V> std::vector<V> values(const OrderedMap<V>& map)
    {
        std::vector<V> out;
        for (const auto& key : map.keys()) {
            out.push_back(*map.find(key));
        }
        return out;
    }

    /// A random valid operation for a model, or nothing when the model has nothing to pick.
    std::optional<Operation> random_operation(const Model& model, Picker& pick, int n)
    {
        auto elements = values(model.elements);
        auto relationships = values(model.relationships);
        auto views = values(model.views);
        auto scenarios = values(model.scenarios);
        std::string tag = std::to_string(n);
        // A message between two elements, for a scenario's steps.
        auto message = [&]() -> std::optional<SequenceItem> {
            const Element* a = pick.choose(elements);
            const Element* b = pick.choose(elements);
            if (!a || !b) {
                return std::nullopt;
            }
            static const std::vector<MessageStyle> styles { MessageStyle::Sync, MessageStyle::Async,
                MessageStyle::Reply };
            return SequenceMessage { .from = a->id,
                .to = b->id,
                .label = pick() < 0.7 ? std::optional("step " + tag) : std::nullopt,
                .style = *pick.choose(styles) };
        };
        switch (static_cast<int>(pick() * 14)) {
        case 0: {
            const Element* parent = pick() < 0.5 ? pick.choose(elements) : nullptr;
            if (parent && parent->kind == "bpmn:lane") {
                parent = nullptr; // a lane owns lanes only
            }
            static const std::vector<std::string> kinds { "process", "container", "decision",
                "database" };
            std::string local = "fresh" + tag;
            return op::AddElement { make_element(parent ? parent->id + "." + local : local,
                *pick.choose(kinds), "Fresh " + tag,
                parent ? std::optional(parent->id) : std::nullopt) };
        }
        case 1: {
            const Element* e = pick.choose(elements);
            if (!e) {
                return std::nullopt;
            }
            return op::RemoveElement { e->id };
        }
        case 2: {
            const Element* e = pick.choose(elements);
            if (!e) {
                return std::nullopt;
            }
            return op::RenameElement { e->id, "Renamed \"" + tag + "\"" };
        }
        case 3: {
            const Element* a = pick.choose(elements);
            const Element* b = pick.choose(elements);
            if (!a || !b) {
                return std::nullopt;
            }
            Endpoint from { a->id }, to { b->id };
            int index = 1;
            while (model.relationships.contains(dsl::relationship_id(from, to, index))) {
                ++index;
            }
            return op::AddRelationship { make_relationship(dsl::relationship_id(from, to, index),
                from, to, pick() < 0.5 ? std::optional("link " + tag) : std::nullopt) };
        }
        case 4: {
            const Relationship* r = pick.choose(relationships);
            if (!r) {
                return std::nullopt;
            }
            return op::RemoveRelationship { r->id };
        }
        case 5: {
            const Relationship* r = pick.choose(relationships);
            if (!r) {
                return std::nullopt;
            }
            return op::SetRelationshipLabel { r->id,
                pick() < 0.3 ? std::nullopt : std::optional("label " + tag) };
        }
        case 6: {
            const View* v = pick.choose(views);
            const Element* a = pick.choose(elements);
            const Element* b = pick.choose(elements);
            if (!v || !a || !b) {
                return std::nullopt;
            }
            static const std::vector<Placement> placements { Placement::Below, Placement::Above,
                Placement::LeftOf, Placement::RightOf };
            op::AddHint hint { v->id, PinHint { a->id, *pick.choose(placements), b->id },
                std::nullopt };
            if (pick() < 0.5) {
                hint.index
                    = static_cast<std::size_t>(pick() * static_cast<double>(v->hints.size() + 1));
            }
            return hint;
        }
        case 7: {
            std::vector<View> hinted;
            for (const auto& v : views) {
                if (!v.hints.empty()) {
                    hinted.push_back(v);
                }
            }
            const View* v = pick.choose(hinted);
            if (!v) {
                return std::nullopt;
            }
            return op::RemoveHint { v->id,
                static_cast<std::size_t>(pick() * static_cast<double>(v->hints.size())) };
        }
        case 8: {
            // An inspector edit: a few of the element's own properties change at once.
            const Element* e = pick.choose(elements);
            if (!e) {
                return std::nullopt;
            }
            Element u = *e;
            static const std::vector<std::string> kinds { "process", "container", "database",
                "aws:lambda" };
            if (pick() < 0.3) {
                u.kind = *pick.choose(kinds);
            }
            if (pick() < 0.3) {
                u.name = "Named " + tag;
            }
            if (pick() < 0.4) {
                if (!u.classifiers.empty() && pick() < 0.4) {
                    u.classifiers.erase(u.classifiers.begin());
                }
                if (pick() < 0.6) {
                    u.classifiers.push_back("Tech \"" + tag + "\"");
                }
                if (!u.classifiers.empty() && pick() < 0.3) {
                    u.classifiers.back() = "Other " + tag;
                }
            }
            if (pick() < 0.3) {
                u.description = pick() < 0.3 ? std::nullopt : std::optional("About " + tag);
            }
            if (pick() < 0.4) {
                if (!u.tags.empty() && pick() < 0.5) {
                    u.tags.erase(u.tags.begin());
                }
                if (pick() < 0.6) {
                    u.tags.push_back("t" + tag);
                }
            }
            if (pick() < 0.4) {
                Properties props;
                for (const auto& [k, v] : u.properties) {
                    if (pick() < 0.6) {
                        props.set(k, pick() < 0.5 ? v : v + tag);
                    }
                }
                if (pick() < 0.6) {
                    props.set("key" + tag, "value " + tag);
                }
                u.properties = std::move(props);
            }
            return op::UpdateElement { std::move(u) };
        }
        case 9: {
            // An inspector edit of a relationship: its own properties, and sometimes its name.
            const Relationship* r = pick.choose(relationships);
            if (!r) {
                return std::nullopt;
            }
            Relationship u = *r;
            if (pick() < 0.3) {
                u.label = pick() < 0.3 ? std::nullopt : std::optional("Says \"" + tag + "\"");
            }
            if (pick() < 0.3) {
                if (!u.classifiers.empty() && pick() < 0.4) {
                    u.classifiers.clear();
                }
                if (pick() < 0.6) {
                    u.classifiers.push_back("Tech " + tag);
                }
            }
            if (pick() < 0.3) {
                double arrow = pick();
                u.kind = arrow < 0.3 ? std::optional<std::string>("async")
                    : arrow < 0.5    ? std::optional<std::string>("lib.flow")
                                     : std::nullopt;
                u.bidirectional = arrow > 0.7;
            }
            if (pick() < 0.3) {
                if (!u.tags.empty() && pick() < 0.5) {
                    u.tags.erase(u.tags.begin());
                }
                if (pick() < 0.6) {
                    u.tags.push_back("t" + tag);
                }
            }
            if (pick() < 0.3) {
                u.properties.set("key" + tag, "value " + tag);
            }
            std::optional<std::string> name
                = dsl::is_identifier(r->id) ? std::optional(r->id) : std::nullopt;
            if (pick() < 0.4) {
                std::string fresh = "line" + tag + "_" + std::to_string(model.relationships.size());
                name = pick() < 0.3 ? std::nullopt : std::optional(fresh);
            }
            auto op = editor::update_relationship_operation(model, u, name);
            if (!op || !*op) {
                return std::nullopt;
            }
            return std::move(**op);
        }
        case 10: {
            auto m = message();
            if (!m) {
                return std::nullopt;
            }
            std::string id = "story" + tag + "_" + std::to_string(model.scenarios.size());
            if (model.elements.contains(id) || model.scenarios.contains(id)) {
                return std::nullopt;
            }
            return op::AddScenario { { id, pick() < 0.5 ? id : "Story " + tag,
                { std::move(*m) } } };
        }
        case 11: {
            const Scenario* s = pick.choose(scenarios);
            if (!s) {
                return std::nullopt;
            }
            return op::RemoveScenario { s->id };
        }
        case 12: {
            const Scenario* s = pick.choose(scenarios);
            if (!s) {
                return std::nullopt;
            }
            Scenario u = *s;
            if (pick() < 0.3) {
                u.name = "Told \"" + tag + "\"";
            }
            if (!u.steps.empty() && pick() < 0.4) {
                u.steps.erase(u.steps.begin());
            }
            if (auto m = message(); m && pick() < 0.7) {
                u.steps.push_back(std::move(*m));
            }
            return op::ReplaceScenario { std::move(u) };
        }
        default: {
            const View* v = pick.choose(views);
            if (!v) {
                return std::nullopt;
            }
            static const std::vector<Direction> directions { Direction::Right, Direction::Down,
                Direction::Left, Direction::Up };
            LayoutOptions layout;
            layout.direction = *pick.choose(directions);
            return op::SetLayout { v->id, layout };
        }
        }
    }

    std::size_t count_comments(const std::string& text)
    {
        static const std::regex kComment(R"(//[^\n]*|/\*[\s\S]*?\*/)");
        return static_cast<std::size_t>(std::distance(
            std::sregex_iterator(text.begin(), text.end(), kComment), std::sregex_iterator()));
    }

} // namespace

TEST(UpdateSourceProperty, RandomEditsParseBackToTheExpectedModel)
{
    const auto files = corpus();
    ASSERT_FALSE(files.empty());
    Picker pick(42);
    int total = 0, minimal = 0, relationship_edits = 0, scenario_edits = 0;
    for (int run = 0; run < 300; ++run) {
        std::string source = *pick.choose(files);
        for (int step = 0; step < 5; ++step) {
            auto parsed = dsl::parse(source);
            auto op = random_operation(parsed.model, pick, step);
            if (!op) {
                continue;
            }
            auto result = dsl::update_source(source, *op, &parsed);
            if (!result) {
                continue; // a refused operation, e.g. a relationship to itself
            }
            for (const auto& d : result->result.diagnostics) {
                ASSERT_NE(d.severity, dsl::Severity::Error)
                    << "run " << run << " step " << step << ": " << d.message;
            }
            ASSERT_EQ(dsl::print(result->result.model), dsl::print(result->model))
                << "run " << run << " step " << step;
            ++total;
            const auto& variant = static_cast<const Operation::variant&>(*op);
            const auto* batch = std::get_if<op::Batch>(&variant);
            const auto& first
                = static_cast<const Operation::variant&>(batch ? batch->operations.front() : *op);
            if (std::holds_alternative<op::AddScenario>(first)
                || std::holds_alternative<op::RemoveScenario>(first)
                || std::holds_alternative<op::ReplaceScenario>(first)) {
                ++scenario_edits;
            }
            // Inspector edits of relationships (alone, or a rename then an update) always patch in
            // place.
            if (std::holds_alternative<op::UpdateRelationship>(first)
                || std::holds_alternative<op::RenameRelationships>(first)) {
                ++relationship_edits;
                EXPECT_TRUE(result->minimal)
                    << "run " << run << " step " << step << ": " << to_json(*op).dump();
            }
            if (result->minimal) {
                ++minimal;
                // A local patch never loses a comment outside the statements it touched.
                std::size_t removed = 0;
                for (const auto& e : result->edits) {
                    removed += count_comments(source.substr(e.from, e.to - e.from));
                }
                EXPECT_GE(count_comments(result->source) + removed, count_comments(source))
                    << "run " << run;
            }
            source = result->source;
        }
    }
    EXPECT_GT(total, 1000);
    EXPECT_GT(relationship_edits, 50);
    EXPECT_GT(scenario_edits, 50);
    EXPECT_GT(static_cast<double>(minimal) / total, 0.9);
}

TEST(UpdateSourceProperty, RandomViewListsPatchInPlace)
{
    const auto files = corpus();
    ASSERT_FALSE(files.empty());
    Picker pick(7);
    int total = 0;
    for (int run = 0; run < 150; ++run) {
        std::string source = *pick.choose(files);
        for (int step = 0; step < 4; ++step) {
            const auto parsed = dsl::parse(source);
            std::vector<const View*> views;
            for (const auto& v : parsed.model.views) {
                views.push_back(&v);
            }
            std::vector<const Element*> elements;
            for (const auto& e : parsed.model.elements) {
                elements.push_back(&e);
            }
            const View* v = views.empty() ? nullptr : *pick.choose(views);
            if (!v || elements.empty()) {
                break;
            }
            // Names come and go in both lists, and a tag now and then.
            op::SetSelectors lists { v->id, v->include, v->exclude };
            for (auto* list : { &lists.include, &lists.exclude }) {
                if (!list->empty() && pick() < 0.4) {
                    list->erase(list->begin()
                        + static_cast<std::ptrdiff_t>(pick() * static_cast<double>(list->size())));
                }
                if (pick() < 0.5) {
                    list->insert(
                        pick() < 0.5 ? list->begin() : list->end(), (*pick.choose(elements))->id);
                }
                if (pick() < 0.2) {
                    list->push_back("tag:t" + std::to_string(step));
                }
            }
            const auto result = dsl::update_source(source, lists, &parsed);
            ASSERT_TRUE(result) << result.error().message;
            const std::string at = "run " + std::to_string(run) + ": " + to_json(lists).dump();
            EXPECT_TRUE(result->minimal) << at;
            const View& after = *result->result.model.views.find(v->id);
            if (!lists.include.empty()) {
                EXPECT_EQ(after.include, lists.include) << at;
            }
            EXPECT_EQ(after.exclude, lists.exclude) << at;
            EXPECT_EQ(dsl::apply_edits(source, result->edits), result->source) << at;
            // Taking the lists back changes nothing else.
            const auto undone = dsl::update_source(
                result->source, op::SetSelectors { v->id, v->include, v->exclude });
            ASSERT_TRUE(undone) << at;
            EXPECT_EQ(dsl::print(undone->result.model), dsl::print(parsed.model)) << at;
            ++total;
            source = result->source;
        }
    }
    EXPECT_GT(total, 300);
}

TEST(UpdateSourceProperty, RandomViewSubjectsPatchInPlace)
{
    const auto files = corpus();
    ASSERT_FALSE(files.empty());
    // Few files have scenarios, so they are picked from more often.
    std::vector<std::string> with_scenarios;
    std::ranges::copy_if(files, std::back_inserter(with_scenarios),
        [](const std::string& text) { return !dsl::parse(text).model.scenarios.empty(); });
    ASSERT_FALSE(with_scenarios.empty());
    Picker pick(11);
    int total = 0;
    int scenarios = 0;
    for (int run = 0; run < 120; ++run) {
        std::string source = *pick.choose(pick() < 0.3 ? with_scenarios : files);
        for (int step = 0; step < 4; ++step) {
            const auto parsed = dsl::parse(source);
            std::vector<const View*> views;
            for (const auto& v : parsed.model.views) {
                views.push_back(&v);
            }
            std::vector<const Element*> elements;
            for (const auto& e : parsed.model.elements) {
                elements.push_back(&e);
            }
            std::vector<const Scenario*> steps;
            for (const auto& s : parsed.model.scenarios) {
                steps.push_back(&s);
            }
            const View* v = views.empty() ? nullptr : *pick.choose(views);
            if (!v || elements.empty()) {
                break;
            }
            op::SetViewOf of { v->id, std::nullopt, std::nullopt };
            if (!steps.empty() && pick() < 0.4) {
                of.scenario = (*pick.choose(steps))->id;
                ++scenarios;
            } else if (pick() < 0.8) {
                of.scope = (*pick.choose(elements))->id;
            }
            const auto result = dsl::update_source(source, of, &parsed);
            ASSERT_TRUE(result) << result.error().message;
            const std::string at = "run " + std::to_string(run) + ": " + to_json(of).dump();
            EXPECT_TRUE(result->minimal) << at << "\n" << source;
            const View& after = *result->result.model.views.find(v->id);
            EXPECT_EQ(after.scope, of.scope) << at;
            EXPECT_EQ(after.scenario, of.scenario) << at;
            EXPECT_EQ(after.hints, v->hints) << at;
            EXPECT_EQ(after.decorations, v->decorations) << at;
            EXPECT_EQ(after.exclude, v->exclude) << at;
            EXPECT_EQ(dsl::apply_edits(source, result->edits), result->source) << at;
            ++total;
            source = result->source;
        }
    }
    EXPECT_GT(total, 250);
    EXPECT_GT(scenarios, 30);
}

} // namespace patch_property_test

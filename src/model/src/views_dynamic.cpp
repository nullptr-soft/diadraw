#include "diadraw/model/views_dynamic.hpp"

#include <optional>
#include <string>
#include <utility>
#include <variant>

namespace dd {

namespace {

    /// Adds a line for each message of a scenario the view draws, numbered as an outline is.
    class Numberer {
    public:
        Numberer(const Model& model, const ViewMembers& members, const Scenario& scenario,
            ScenarioLines& out)
            : model_(model)
            , members_(members)
            , scenario_(scenario)
            , out_(out)
        {
        }

        /// Numbers the messages of `items` on from `n`, under `prefix` (`""`, or `"2."` inside the
        /// second step's frame).
        void walk(const std::vector<SequenceItem>& items, const std::string& prefix, int& n)
        {
            for (const auto& item : items) {
                if (const auto* m = std::get_if<SequenceMessage>(&item)) {
                    add(*m, prefix + std::to_string(++n));
                } else if (const auto* f = std::get_if<SequenceFrame>(&item)) {
                    // A frame's sections share its numbers: `alt`'s second branch goes on from the
                    // first.
                    const std::string under = prefix + std::to_string(++n) + '.';
                    int inner = 0;
                    for (const auto& section : f->sections) {
                        walk(section.items, under, inner);
                    }
                } else if (const auto* c = std::get_if<SequenceCoregion>(&item)) {
                    const std::string under = prefix + std::to_string(++n) + '.';
                    int inner = 0;
                    walk(c->items, under, inner);
                }
            }
        }

    private:
        /// Adds one message as a numbered line between the drawn elements at its ends, or notes
        /// that one of them is not drawn. A lost, found or gate message, and one within a single
        /// box, adds nothing.
        void add(const SequenceMessage& m, std::string number)
        {
            // A lost, found or gate message has no box at one end.
            if (m.from_end != MessageEnd::Lifeline || m.to_end != MessageEnd::Lifeline) {
                return;
            }
            std::optional<ElementId> source = drawn_at(model_, members_, m.from);
            std::optional<ElementId> target = drawn_at(model_, members_, m.to);
            if (!source || !target) {
                out_.undrawn.push_back({ std::move(number), &m, !source ? m.from : m.to });
                return;
            }
            // A line between a box and itself, or one inside it, says nothing at this level, as a
            // written one.
            if (*source == *target || model_.is_inside(*target, *source)
                || model_.is_inside(*source, *target)) {
                return;
            }
            Relationship line;
            line.id = scenario_.id + '#' + number;
            line.source = Endpoint { std::move(*source) };
            line.target = Endpoint { std::move(*target) };
            // `1.` at the top, `2.1` inside a frame: the outline's numbering.
            std::string label = std::move(number);
            if (label.find('.') == std::string::npos) {
                label += '.';
            }
            if (m.label && !m.label->empty()) {
                label += ' ';
                label += *m.label;
            }
            line.label = std::move(label);
            // An async message is an async line, dashed by its kind; a call and a reply are plain
            // lines.
            if (m.style == MessageStyle::Async) {
                line.kind = std::string(kAsyncKind);
            }
            line.implied = true;
            out_.lines.push_back(std::move(line));
        }

        const Model& model_;
        const ViewMembers& members_;
        const Scenario& scenario_;
        ScenarioLines& out_;
    };

} // namespace

bool draws_scenario_on_boxes(const Model& model, const View& view)
{
    return view.scenario && view.layout.algorithm != "sequence"
        && model.scenarios.contains(*view.scenario);
}

ScenarioLines scenario_message_lines(
    const Model& model, const ViewMembers& members, const Scenario& scenario)
{
    ScenarioLines out;
    int n = 0;
    Numberer(model, members, scenario, out).walk(scenario.steps, "", n);
    return out;
}

} // namespace dd

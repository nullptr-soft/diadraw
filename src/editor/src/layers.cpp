// The layer commands: the selected elements, or every one with a tag, in the first, the last or one
// layer of a layered view, or placed by the layout alone (ViewEdit::layer).

#include "diadraw/editor/editor.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/overloaded.hpp"
#include "diadraw/model/views.hpp"

#include "editor_detail.hpp"

namespace dd::editor {

namespace {

    using Names = std::unordered_set<std::string_view>;

    /// How many of the tags that the selected elements share are offered.
    constexpr std::size_t kTagsOffered = 8;

    /// The selector a hint writes as `tag "…"`.
    Selector tag_selector(const std::string& tag)
    {
        return KindSelector { std::nullopt, tag }.text();
    }

    /// The names and selectors an `align` or a `pin … first` or `last` lists; null for another
    /// hint.
    const std::vector<Selector>* listed(const LayoutHint& hint)
    {
        if (const auto* align = std::get_if<AlignHint>(&hint)) {
            return &align->elements;
        }
        const auto* pinned = std::get_if<PinEndHint>(&hint);
        return pinned ? &pinned->elements : nullptr;
    }

    /// Whether `list` names one of `names`.
    bool names_any(const std::vector<Selector>& list, const Names& names)
    {
        return std::ranges::any_of(list, [&](const Selector& s) { return names.contains(s); });
    }

    /// Whether `hint` is one that a layer command writes: a pin at its end, or an `align` with no
    /// axis.
    bool is_about(const LayoutHint& hint, LayerCommand command)
    {
        if (command == LayerCommand::Same) {
            const auto* align = std::get_if<AlignHint>(&hint);
            return align && align->axis == Axis::Across;
        }
        const auto* pinned = std::get_if<PinEndHint>(&hint);
        return pinned
            && pinned->end == (command == LayerCommand::Last ? FlowEnd::Last : FlowEnd::First);
    }

    /// Whether `hint` says where one of `names` is.
    bool places_any(const LayoutHint& hint, const Names& names)
    {
        if (const auto* list = listed(hint)) {
            return names_any(*list, names);
        }
        return std::visit(overloaded {
                              [&](const PinAtHint& h) { return names.contains(h.element); },
                              [&](const PinHint& h) { return names.contains(h.element); },
                              [&](const OrderHint& h) { return names_any(h.elements, names); },
                              [](const auto&) { return false; },
                          },
            hint);
    }

    /// `hint` without what it says of where `gone` are; nothing when that leaves it nothing to say.
    std::optional<LayoutHint> released(const LayoutHint& hint, const Names& gone)
    {
        auto others = [&](const std::vector<Selector>& list) {
            std::vector<Selector> left;
            std::ranges::copy_if(list, std::back_inserter(left),
                [&](const Selector& s) { return !gone.contains(s); });
            return left;
        };
        auto unless_gone = [&](const ElementId& id) {
            return gone.contains(id) ? std::nullopt : std::optional(hint);
        };
        return std::visit(overloaded {
                              [&](const PinAtHint& h) { return unless_gone(h.element); },
                              [&](const PinHint& h) { return unless_gone(h.element); },
                              [&](const AlignHint& h) -> std::optional<LayoutHint> {
                                  auto left = others(h.elements);
                                  if (!can_line_up(left)) {
                                      return std::nullopt;
                                  }
                                  return AlignHint { std::move(left), h.axis };
                              },
                              [&](const OrderHint& h) -> std::optional<LayoutHint> {
                                  auto left = others(h.elements);
                                  if (!can_line_up(left)) {
                                      return std::nullopt;
                                  }
                                  return OrderHint { std::move(left) };
                              },
                              [&](const PinEndHint& h) -> std::optional<LayoutHint> {
                                  auto left = others(h.elements);
                                  if (left.empty()) {
                                      return std::nullopt;
                                  }
                                  return PinEndHint { std::move(left), h.end };
                              },
                              [&](const auto&) { return std::optional(hint); },
                          },
            hint);
    }

    /// The elements that a command is for, in model order.
    using Targets = std::vector<const Element*>;

    /// Their names, which refer to the model.
    Names names_of(const Targets& targets)
    {
        Names out;
        for (const Element* e : targets) {
            out.insert(e->id);
        }
        return out;
    }

    /// What the view says already of what a command does.
    struct Said {
        std::vector<std::size_t> lines; ///< that say it, of all the elements or of some, in order
        Names of; ///< the elements that a line pins at the command's end
        bool all = false; ///< of all of them, or of the selector
    };

    /// What the layer commands do to one view, whose members and hints are worked out once.
    class Layers {
    public:
        /// The model and the view must outlive it.
        Layers(const Model& model, const View& view, const KindBaseResolver& library)
            : model_(model)
            , view_(view)
            , picks_(model, view, library)
        {
        }

        /// Why a view laid out this way has no such command; nothing when it has.
        [[nodiscard]] std::optional<Error> refusal(LayerCommand command) const
        {
            const std::string& algorithm = view_.layout.algorithm;
            if (algorithm == "sequence") {
                return fail("A sequence diagram has no layers");
            }
            if (command == LayerCommand::Release) {
                return algorithm == "fixed"
                    ? std::optional(fail("In a fixed layout each shape stays where it is put"))
                    : std::nullopt;
            }
            return runs_layered(algorithm)
                ? std::nullopt
                : std::optional(
                      fail("Only the layered layout has layers, and this view's is ", algorithm));
        }

        /// Those of `ids` that the layout places.
        [[nodiscard]] Targets selected(const std::vector<ElementId>& ids) const
        {
            const Names chosen(ids.begin(), ids.end());
            Targets out;
            for (const Element& e : model_.elements) {
                if (chosen.contains(e.id) && placed(e)) {
                    out.push_back(&e);
                }
            }
            return out;
        }

        /// For each of `tags`, the elements with it that the layout places.
        [[nodiscard]] std::vector<Targets> tagged(const std::vector<std::string>& tags) const
        {
            std::vector<Targets> out(tags.size());
            std::unordered_map<std::string_view, std::size_t> index;
            for (std::size_t i = 0; i < tags.size(); ++i) {
                index.emplace(tags[i], i);
            }
            for (const Element& e : model_.elements) {
                if (index.empty() || e.tags.empty() || !placed(e)) {
                    continue;
                }
                std::size_t hits = 0;
                for (const std::string& tag : e.tags) {
                    if (hits == index.size()) {
                        break;
                    }
                    const auto found = index.find(tag);
                    if (found == index.end()) {
                        continue;
                    }
                    Targets& with = out[found->second];
                    if (with.empty() || with.back() != &e) { // once, also with it written twice
                        with.push_back(&e);
                        ++hits;
                    }
                }
            }
            return out;
        }

        /// Why the command cannot be given for these elements; nothing when it can.
        [[nodiscard]] std::optional<Error> problem(LayerCommand command, const Targets& targets,
            const std::optional<std::string>& tag) const
        {
            if (auto error = refusal(command)) {
                return error;
            }
            if (targets.empty()) {
                return fail("Select a shape that the layout places");
            }
            if (command != LayerCommand::Same) {
                return std::nullopt;
            }
            if (targets.size() < 2) {
                return tag ? fail("Only one shape has the tag \"", *tag, "\"")
                           : fail("Select two or more shapes to put them in one layer");
            }
            const std::string_view level = container(*targets.front());
            if (std::ranges::any_of(
                    targets, [&](const Element* e) { return container(*e) != level; })) {
                return fail("Shapes in different containers have no layer in common");
            }
            return std::nullopt;
        }

        /// What the view says of First, Last or Same for the elements named `chosen`. With
        /// `selector`, only a line that has it says so.
        [[nodiscard]] Said said(LayerCommand command, const Names& chosen,
            const std::optional<Selector>& selector) const
        {
            Said out;
            for (std::size_t i = 0; i < view_.hints.size(); ++i) {
                if (!is_about(view_.hints[i], command)) {
                    continue;
                }
                if (selector) {
                    const std::vector<Selector>& written = *listed(view_.hints[i]);
                    if (std::ranges::find(written, *selector) != written.end()) {
                        out.lines.push_back(i);
                        out.all = true;
                    }
                    continue;
                }
                // The line's names are walked, not the selection: there can be thousands of each.
                const std::vector<Selector>& list = *listed(by_name(i));
                if (command == LayerCommand::Same && list.size() < chosen.size()) {
                    continue;
                }
                Names there;
                Names& found = command == LayerCommand::Same ? there : out.of;
                bool any = false;
                for (const Selector& s : list) {
                    if (const auto it = chosen.find(s); it != chosen.end()) {
                        found.insert(*it);
                        any = true;
                    }
                }
                if (command == LayerCommand::Same) {
                    any = there.size() == chosen.size();
                    out.all = out.all || any;
                }
                if (any) {
                    out.lines.push_back(i);
                }
            }
            if (!selector && command != LayerCommand::Same) {
                out.all = out.of.size() == chosen.size();
            }
            return out;
        }

        /// Whether a hint places one of `chosen`, so that Release has something to take back.
        [[nodiscard]] bool places(const Names& chosen) const
        {
            for (std::size_t i = 0; i < view_.hints.size(); ++i) {
                if (places_any(by_name(i), chosen)) {
                    return true;
                }
            }
            return false;
        }

        /// What the command writes, when it can be given (problem); with `selector`, about
        /// everything that it picks.
        [[nodiscard]] std::optional<LayerChange> change(LayerCommand command,
            const Targets& targets, const std::optional<Selector>& selector) const
        {
            const std::vector<LayoutHint>& hints = view_.hints;
            const Names chosen = names_of(targets);
            const bool at_end = command == LayerCommand::First || command == LayerCommand::Last;
            const FlowEnd end = command == LayerCommand::Last ? FlowEnd::Last : FlowEnd::First;
            const Said known
                = command == LayerCommand::Release ? Said { } : said(command, chosen, selector);

            // Whether the elements are pinned at both ends, which are not one layer.
            std::optional<FlowEnd> pinned_at;
            bool both_ends = false;
            for (std::size_t i = 0; i < hints.size(); ++i) {
                const auto* pinned = std::get_if<PinEndHint>(&by_name(i));
                if (pinned && names_any(pinned->elements, chosen)) {
                    both_ends = both_ends || (pinned_at && *pinned_at != pinned->end);
                    pinned_at = pinned->end;
                }
            }

            // The line without the elements, by names where a selector picks one of them.
            auto without = [&](std::size_t i) -> std::optional<LayoutHint> {
                const LayoutHint& hint = by_name(i);
                return places_any(hint, chosen) ? released(hint, chosen) : hints[i];
            };
            // What an older line becomes. What else stands in the way depends on the lines between
            // the elements, and goes as the change is made (Session::settle_hints).
            auto changed = [&](std::size_t i) -> std::optional<LayoutHint> {
                if (command == LayerCommand::Release) {
                    return without(i);
                }
                if (known.all) {
                    // Chosen again, it is switched off.
                    if (!std::ranges::binary_search(known.lines, i)) {
                        return hints[i];
                    }
                    return selector ? released(hints[i], Names { *selector }) : without(i);
                }
                if (std::holds_alternative<PinAtHint>(hints[i])) {
                    return without(i);
                }
                if (const auto* pinned = std::get_if<PinEndHint>(&hints[i])) {
                    return (at_end ? pinned->end != end : both_ends) ? without(i) : hints[i];
                }
                // One line for all of them says what one for some of them did.
                if (command == LayerCommand::Same && is_about(hints[i], command)
                    && std::ranges::all_of(
                        *listed(hints[i]), [&](const Selector& s) { return chosen.contains(s); })) {
                    return std::nullopt;
                }
                return hints[i];
            };

            // The rewrites, then the removals from the last, so that each index names its hint.
            std::vector<Operation> steps, removals;
            for (std::size_t i = hints.size(); i-- > 0;) {
                std::optional<LayoutHint> now = changed(i);
                if (!now) {
                    removals.emplace_back(op::RemoveHint { view_.id, i });
                } else if (*now != hints[i]) {
                    steps.emplace_back(op::ReplaceHint { view_.id, i, std::move(*now) });
                }
            }
            std::ranges::move(removals, std::back_inserter(steps));
            LayerChange change;
            if (command != LayerCommand::Release && !known.all) {
                std::vector<Selector> list;
                if (selector) {
                    list.push_back(*selector);
                } else {
                    for (const Element* e : targets) {
                        if (!known.of.contains(e->id)) {
                            list.push_back(e->id);
                        }
                    }
                }
                if (at_end) {
                    change.hint = PinEndHint { std::move(list), end };
                } else {
                    change.hint = AlignHint { std::move(list), Axis::Across };
                }
                steps.emplace_back(op::AddHint { view_.id, *change.hint, std::nullopt });
            }
            if (steps.empty()) {
                return std::nullopt;
            }
            change.operation = op::Batch { std::move(steps) };
            return change;
        }

    private:
        /// Whether the layout places `e`: the view draws it, whole and not on another's edge.
        [[nodiscard]] bool placed(const Element& e) const
        {
            const ViewMembers& members = picks_.members;
            return members.shown.contains(e.id) && !members.outlines.contains(e.id)
                && !members.ports.contains(e.id);
        }

        /// The nearest element round `e` that the view draws, which has layers of its own; empty
        /// for none.
        [[nodiscard]] std::string_view container(const Element& e) const
        {
            const Element* at = &e;
            // Parents read from JSON may form a cycle.
            for (std::size_t n = 0; at && at->parent && n < model_.elements.size(); ++n) {
                if (picks_.members.shown.contains(*at->parent)) {
                    return *at->parent;
                }
                at = model_.elements.find(*at->parent);
            }
            return { };
        }

        /// The hint at `index` by the names of what it picks. One past the limit, which places
        /// nothing, as it is written.
        [[nodiscard]] const LayoutHint& by_name(std::size_t index) const
        {
            const LayoutHint* named = picks_.names.named(index);
            return named ? *named : view_.hints[index];
        }

        const Model& model_;
        const View& view_;
        detail::Picks picks_;
    };

    /// The tags that all of `elements` have, in the first one's order: at most kTagsOffered. Not
    /// the empty one, which a menu could not name.
    std::vector<std::string> shared_tags(const Targets& elements)
    {
        std::vector<std::string> out;
        if (elements.empty()) {
            return out;
        }
        std::unordered_map<std::string_view, std::size_t> had; // by how many elements so far
        for (const std::string& tag : elements.front()->tags) {
            had.try_emplace(tag, 0);
        }
        for (std::size_t n = 0; n < elements.size(); ++n) {
            for (const std::string& tag : elements[n]->tags) {
                // Counted once for each element, also with the tag written twice.
                if (const auto it = had.find(tag); it != had.end() && it->second == n) {
                    ++it->second;
                }
            }
        }
        for (const std::string& tag : elements.front()->tags) {
            std::size_t& count = had.at(tag);
            if (out.size() < kTagsOffered && count == elements.size() && !tag.empty()) {
                out.push_back(tag);
                count = 0; // written twice, it is offered once
            }
        }
        return out;
    }

} // namespace

Result<std::optional<LayerChange>> ViewEdit::layer(LayerCommand command,
    const std::vector<ElementId>& ids, const std::optional<std::string>& tag) const
{
    if (!view_) {
        return missing();
    }
    const bool by_tag = tag && command != LayerCommand::Release;
    const Layers layers(model_, *view_, library_);
    std::vector<Targets> with_tag = by_tag ? layers.tagged({ *tag }) : std::vector<Targets> { };
    const Targets targets = by_tag ? std::move(with_tag.front()) : layers.selected(ids);
    if (auto error = layers.problem(command, targets, tag)) {
        return *error;
    }
    return layers.change(
        command, targets, by_tag ? std::optional(tag_selector(*tag)) : std::nullopt);
}

std::vector<LayerChoice> ViewEdit::layer_choices(const std::vector<ElementId>& ids) const
{
    std::vector<LayerChoice> out;
    if (!view_ || ids.empty()) {
        return out;
    }
    const Layers layers(model_, *view_, library_);
    const Targets selected = layers.selected(ids);
    const Names chosen = names_of(selected);
    auto offer
        = [&](LayerCommand command, const Targets& targets, const std::optional<std::string>& tag) {
              LayerChoice choice { command, tag, false, { } };
              if (const auto error = layers.problem(command, targets, tag)) {
                  choice.problem = error->message;
              } else if (command == LayerCommand::Release) {
                  choice.problem = layers.places(chosen) ? "" : "The layout places it already";
              } else {
                  const auto selector = tag ? std::optional(tag_selector(*tag)) : std::nullopt;
                  choice.on = layers.said(command, chosen, selector).all;
              }
              out.push_back(std::move(choice));
          };
    constexpr LayerCommand kLayers[]
        = { LayerCommand::First, LayerCommand::Last, LayerCommand::Same };
    for (const LayerCommand command : kLayers) {
        offer(command, selected, std::nullopt);
    }
    // For the selection only: the lines of a tag are switched off by the commands that wrote them.
    offer(LayerCommand::Release, selected, std::nullopt);
    if (!layers.refusal(LayerCommand::First)) {
        const std::vector<std::string> tags = shared_tags(selected);
        const std::vector<Targets> tagged = layers.tagged(tags);
        for (std::size_t i = 0; i < tags.size(); ++i) {
            for (const LayerCommand command : kLayers) {
                offer(command, tagged[i], tags[i]);
            }
        }
    }
    return out;
}

} // namespace dd::editor

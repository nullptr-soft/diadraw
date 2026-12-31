#include "diadraw/model/history.hpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <type_traits>

namespace dd {

std::vector<Operation> History::operations() const
{
    std::vector<Operation> out;
    out.reserve(done_);
    for (std::size_t i = 0; i < done_; ++i) {
        out.push_back(*steps_[i].operation);
    }
    return out;
}

Result<const Model*> History::apply(const Operation& operation)
{
    // The step is added first, after the undone ones: nothing can fail once the model has changed.
    steps_.push_back({ std::make_shared<const Operation>(operation),
        needs_model() ? std::make_shared<const Model>(model_) : nullptr });
    try {
        // Not on a copy: each step would copy the lists of the whole model.
        if (auto applied = apply_in_place(model_, operation); !applied) {
            steps_.pop_back();
            return applied.error();
        }
    } catch (...) {
        restore();
        if (!steps_.empty()) {
            steps_.pop_back();
        }
        throw;
    }
    // It takes the place of the undone ones.
    static_assert(std::is_nothrow_move_assignable_v<Step>);
    steps_.erase(steps_.begin() + static_cast<std::ptrdiff_t>(done_), steps_.end() - 1);
    ++done_;
    notify();
    return &model_;
}

/// Whether the next step keeps the model: when none of the kStepsPerModel - 1 before it does, as
/// for the first step, which has none before it.
bool History::needs_model() const
{
    const auto next = steps_.begin() + static_cast<std::ptrdiff_t>(done_);
    return std::none_of(next - static_cast<std::ptrdiff_t>(std::min(done_, kStepsPerModel - 1)),
        next, [](const Step& step) { return step.before; });
}

/// The model as it is after the first `count` steps, of which there must be more: the last model
/// kept up to there, and the steps from it on applied again.
Model History::model_after(std::size_t count) const
{
    assert(count < steps_.size());
    std::size_t from = count;
    while (!steps_[from].before) {
        assert(from > 0); // the first step has one
        --from;
    }
    Model model = *steps_[from].before;
    for (; from < count; ++from) {
        [[maybe_unused]] const auto applied = apply_in_place(model, *steps_[from].operation);
        assert(applied); // it was not refused the first time, on the same model
    }
    return model;
}

/// Puts the model back after an operation that threw, and may have done half of what it does. With
/// no memory for that either, the history starts again from the model as it is, so that no step
/// says something else than the model.
void History::restore() noexcept
{
    try {
        model_ = model_after(done_);
    } catch (...) {
        steps_.clear();
        done_ = 0;
    }
}

const Model& History::undo()
{
    if (done_ == 0) {
        return model_;
    }
    model_ = model_after(done_ - 1);
    --done_;
    notify();
    return model_;
}

const Model& History::redo()
{
    if (!can_redo()) {
        return model_;
    }
    try {
        [[maybe_unused]] const auto applied = apply_in_place(model_, *steps_[done_].operation);
        assert(applied); // it was not refused the first time, on the same model
    } catch (...) {
        restore();
        throw;
    }
    ++done_;
    notify();
    return model_;
}

History::Subscription History::subscribe(Listener listener)
{
    auto id = next_id_++;
    listeners_.emplace(id, std::move(listener));
    return id;
}

void History::unsubscribe(Subscription id) { listeners_.erase(id); }

/// Tells every listener that the model changed.
void History::notify()
{
    // Copy, so a listener may unsubscribe itself.
    auto listeners = listeners_;
    for (const auto& [_, listener] : listeners) {
        listener(model_);
    }
}

} // namespace dd

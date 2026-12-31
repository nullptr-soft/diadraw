#pragma once

// A linear operation log with undo and redo.
//
// Undo needs the model before a step. Models share their elements, lines and views, but each has
// its own lists of them, so a model costs about 70 bytes for each element and line. The history
// therefore keeps a model once in kStepsPerModel steps, and undo applies the steps after it again.
// It has no limit: many steps in a large model still add up.
// Applying a new operation after an undo discards the redo stack.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "diadraw/model/operations.hpp"

namespace dd {

class History {
public:
    using Listener = std::function<void(const Model&)>;
    using Subscription = std::uint64_t;

    History() = default;
    /// A history that starts at `initial`, with nothing to undo.
    explicit History(Model initial)
        : model_(std::move(initial))
    {
    }

    /// The model as it is now.
    [[nodiscard]] const Model& model() const noexcept { return model_; }
    /// Whether undo() has something to undo.
    [[nodiscard]] bool can_undo() const noexcept { return done_ > 0; }
    /// Whether redo() has something to redo.
    [[nodiscard]] bool can_redo() const noexcept { return done_ < steps_.size(); }

    /// Operations applied so far, oldest first (excluding undone ones).
    [[nodiscard]] std::vector<Operation> operations() const;

    /// Applies an operation; on error nothing changes, the redo stack included. Nor does it when
    /// applying it, here or in redo(), throws because there is no memory left. Only when there is
    /// none to put the model back either, the model may have half of the change, and there is
    /// nothing to undo or redo.
    Result<const Model*> apply(const Operation& operation);
    /// Undoes the last operation; a no-op with an empty stack.
    const Model& undo();
    /// Redoes the last undone operation; a no-op with an empty stack.
    const Model& redo();

    /// Calls `listener` with the model after every change, undo() and redo() included. Returns the
    /// id that unsubscribe() takes.
    Subscription subscribe(Listener listener);
    /// Stops calling that listener from the next change on. A listener may do this while it is
    /// called.
    void unsubscribe(Subscription id);

private:
    struct Step {
        /// Never null. Behind a pointer, so that moving a step cannot fail.
        std::shared_ptr<const Operation> operation;
        /// The model before the operation; null in most steps, and never in the first.
        std::shared_ptr<const Model> before;
    };

    /// How many steps share one kept model: undo applies fewer than this many operations.
    static constexpr std::size_t kStepsPerModel = 32;

    [[nodiscard]] bool needs_model() const;
    [[nodiscard]] Model model_after(std::size_t count) const;
    void restore() noexcept;
    void notify();

    Model model_;
    /// The done ones, then the undone ones, which redo() applies.
    std::vector<Step> steps_;
    std::size_t done_ = 0;
    std::map<Subscription, Listener> listeners_;
    Subscription next_id_ = 1;
};

} // namespace dd

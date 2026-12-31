#pragma once

// The lines of a text that have an error, for the source patcher (patch.cpp). Private to it.

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "diadraw/base/hidden.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/syntax.hpp"

namespace dd::dsl::patching {

/// An error, and the place it is about: where it starts, but for a statement cut short (`a ->`),
/// whose error starts where the text goes on, the statement's last character. Nothing once an edit
/// replaced that place.
struct ErrorAt {
    const Diagnostic* error;
    std::optional<std::size_t> at;
};

/// The lines with an error of a text, followed through the edits that write an operation to it. The
/// model does not say all that stands on them, so comparing models does not tell whether an edit
/// kept them: these lines do. The text and its parse outlive this.
class DD_HIDDEN ErrorLines {
public:
    ErrorLines(std::string_view text, const ParseResult& parsed);

    /// Whether the text had no error before the edits.
    [[nodiscard]] bool none() const { return lines_.empty() && at_end_.empty(); }

    /// What an edit rewrites: only the lines that it is about, where it can replace what is wrong,
    /// or also lines that name what it is about, as removing, moving and renaming an element do.
    /// Those keep what is wrong, and their start. No line is left without the start of the
    /// statement that it goes on with.
    enum class Rewrites { TheLinesItIsAbout, OtherLines };

    /// Finds the lines again in `after`, which `edits` (non-overlapping) make of `before`.
    void follow(std::string_view before, std::string_view after, std::span<const TextEdit> edits,
        Rewrites rewrites);

    /// What became of the errors. Each is the first of its sort in the text, or null.
    struct Outcome {
        /// An error of the edited text on a line that had none, one of the parse given to compare.
        const Diagnostic* added = nullptr;
        /// An error of the text on a line that the edit cannot write: it would take what is wrong
        /// off a line that it is not about, cut that in two, or make something else wrong there.
        const Diagnostic* in_the_way = nullptr;
        /// An error of the text that is no more, though what it was about stands there: the model
        /// has that now.
        const Diagnostic* mended = nullptr;
    };
    [[nodiscard]] Outcome compare(std::string_view text, const ParseResult& parsed);

private:
    struct Line {
        Span span; ///< the whole line, without its line break
        /// Where the statement starts that a line above has and this one goes on with.
        std::optional<std::size_t> head;
        std::vector<ErrorAt> errors;
        const Diagnostic* cut = nullptr; ///< an error that an edit cut in two
        const Diagnostic* replaced = nullptr; ///< one whose place an edit of OtherLines replaced
    };

    [[nodiscard]] std::optional<std::size_t> head_of(std::string_view text, Span line) const;
    /// Whether one of `found`, the errors on `line` now, is another than those it had: about a name
    /// that the edit took away, or at another place and about something else.
    [[nodiscard]] bool others(const Line& line, std::span<const ErrorAt> found);

    const ParseResult* parsed_;
    /// Every name in the text's model, as a line can write it (`shop.db`, `db`), once needed.
    std::optional<NameSet> names_;
    std::vector<Line> lines_; // in source order
    std::vector<const Diagnostic*> deleted_; // the errors of the lines that are gone
    /// The errors at the end of the text, where a `}` is missing: no line has them.
    std::vector<const Diagnostic*> at_end_;
};

/// The errors of `parsed`, the parse of `text`, in the order of their places.
[[nodiscard]] DD_HIDDEN std::vector<ErrorAt> errors_of(
    std::string_view text, const ParseResult& parsed);

/// The line of `text` that `error`, one of `parsed`'s, is about, counted from 1.
[[nodiscard]] DD_HIDDEN std::size_t line_of(
    std::string_view text, const ParseResult& parsed, const Diagnostic& error);

/// `edits` as apply_edits writes them: in source order, and of two at one place the last first.
[[nodiscard]] DD_HIDDEN std::vector<const TextEdit*> as_written(std::span<const TextEdit> edits);

} // namespace dd::dsl::patching

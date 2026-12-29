#include "diadraw/editor/steps.hpp"

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>
#include <variant>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/layout/types.hpp"
#include "diadraw/model/views.hpp"

namespace dd::editor {

namespace {

    constexpr std::string_view kDefaultIndent = "  ";

    /// What a typed row (or a printed line) opens. Its first word is a frame's operator, `coregion`
    /// or `else` only where the parser reads it so: not when an arrow, `=` or `.` follows it, which
    /// makes it an element's or a message's name (`seq -> web "go"`, `alt = a -> b "x"`).
    StepRow::Kind kind_of_text(std::string_view text)
    {
        std::size_t end = 0;
        while (end < text.size() && !is_ascii_space(text[end]) && text[end] != '"'
            && text[end] != '.' && text[end] != '=' && text[end] != '-' && text[end] != '<'
            && text[end] != '{') {
            ++end;
        }
        std::string_view word = text.substr(0, end);
        std::string_view rest = trim(text.substr(end));
        if (!rest.empty()
            && (rest[0] == '-' || rest[0] == '<' || rest[0] == '=' || rest[0] == '.')) {
            return StepRow::Kind::Step;
        }
        if (word == "else") {
            return StepRow::Kind::Section;
        }
        if (word == "coregion") {
            return StepRow::Kind::Coregion;
        }
        if (is_frame_kind_name(word)) {
            return StepRow::Kind::Frame;
        }
        return StepRow::Kind::Step;
    }

    bool opens(std::string_view line) { return line.ends_with('{'); }
    bool closes(std::string_view line) { return line.starts_with('}'); }

    /// A printed line of steps, trimmed, as a row; nothing for a closing `}`.
    std::optional<StepRow> row_of_line(std::string_view line)
    {
        if (line == "}") {
            return std::nullopt;
        }
        StepRow row;
        if (line.starts_with("} ")) {
            row.kind = StepRow::Kind::Section;
            line.remove_prefix(2);
        } else if (opens(line)) {
            row.kind = kind_of_text(line) == StepRow::Kind::Coregion ? StepRow::Kind::Coregion
                                                                     : StepRow::Kind::Frame;
        }
        if (opens(line)) {
            line = trim(line.substr(0, line.size() - 1));
        }
        row.text = std::string(line);
        return row;
    }

    /// The scenario as printed, trimmed lines: its head (`login = scenario "Log in" {`), one line
    /// per step, frame section and closing brace, then its own closing brace.
    std::vector<std::string> scenario_lines(const Model& model, const Scenario& scenario)
    {
        std::vector<std::string> lines;
        for (const auto& line : split_lines(dsl::Printer(model).scenario(scenario, 0))) {
            lines.emplace_back(trim(line));
        }
        if (scenario.steps.empty()) { // printed without braces
            lines.front() += " {";
            lines.emplace_back("}");
        }
        return lines;
    }

    /// The lines of the rows, by row: indexes into the scenario's lines.
    std::vector<std::size_t> row_lines(const std::vector<std::string>& lines)
    {
        std::vector<std::size_t> out;
        for (std::size_t i = 1; i + 1 < lines.size(); ++i) {
            if (lines[i] != "}") {
                out.push_back(i);
            }
        }
        return out;
    }

    /// How deep each line is: 0 for the head and the scenario's closing brace, 1 for its steps, …
    std::vector<int> levels(const std::vector<std::string>& lines)
    {
        std::vector<int> out(lines.size(), 0);
        int level = 1;
        for (std::size_t i = 1; i < lines.size(); ++i) {
            if (closes(lines[i])) {
                --level;
            }
            out[i] = level;
            if (opens(lines[i])) {
                ++level;
            }
        }
        return out;
    }

    /// The last line of the block that starts at line `at`: a frame or coregion to its closing
    /// brace, a section to the line before the next section or its frame's closing brace, a step
    /// itself.
    std::size_t block_end(const std::vector<std::string>& lines, std::size_t at)
    {
        const std::string& head = lines[at];
        bool section = closes(head);
        if (!opens(head)) {
            return at;
        }
        int depth = 1;
        for (std::size_t i = at + 1; i < lines.size(); ++i) {
            if (closes(lines[i])) {
                --depth;
            }
            // At depth 0, `} else … {` is the frame's next section: a section ends before it, a
            // frame goes on past it.
            if (depth == 0 && (section || !opens(lines[i]))) {
                return section ? i - 1 : i;
            }
            if (opens(lines[i])) {
                ++depth;
            }
        }
        return lines.size() - 1;
    }

    std::vector<StepRow> rows_of(const std::vector<std::string>& lines)
    {
        std::vector<StepRow> rows;
        auto level = levels(lines);
        for (std::size_t i = 1; i + 1 < lines.size(); ++i) {
            auto row = row_of_line(lines[i]);
            if (!row) {
                continue;
            }
            row->depth = level[i] - 1;
            if (row->kind != StepRow::Kind::Section) {
                row->can_move_up = i > 1;
                row->can_move_down = block_end(lines, i) + 2 < lines.size();
            }
            rows.push_back(std::move(*row));
        }
        return rows;
    }

    /// Why `text` cannot be a row: not one line, braces or a comment outside its quotes, or empty.
    std::optional<std::string> text_problem(std::string_view text)
    {
        if (text.empty()) {
            return "Type a step, such as user -> web \"Log in\"";
        }
        bool quoted = false;
        for (std::size_t i = 0; i < text.size(); ++i) {
            char c = text[i];
            if (c == '\n' || c == '\r') {
                return "A step is one line; add each step as a row of its own";
            }
            if (quoted) {
                if (c == '\\' && i + 1 < text.size() && text[i + 1] != '\n'
                    && text[i + 1] != '\r') {
                    ++i;
                } else if (c == '"') {
                    quoted = false;
                }
                continue;
            }
            if (c == '"') {
                quoted = true;
            } else if (c == '{' || c == '}') {
                return "A row has no braces: add a frame's steps as rows below it";
            } else if (c == '/' && i + 1 < text.size()
                && (text[i + 1] == '/' || text[i + 1] == '*')) {
                return "A row has no comment: add comments in the text";
            }
        }
        if (quoted) {
            return "The text has a quote that is not closed";
        }
        return std::nullopt;
    }

    /// The lines a typed row writes, by what it opens.
    std::vector<std::string> lines_of_text(std::string_view text)
    {
        switch (kind_of_text(text)) {
        case StepRow::Kind::Section:
            return { "} " + std::string(text) + " {" };
        case StepRow::Kind::Frame:
        case StepRow::Kind::Coregion:
            return { std::string(text) + " {", "}" };
        case StepRow::Kind::Step:
            break;
        }
        return { std::string(text) };
    }

    /// Why `text` cannot replace a row of `kind`: a row keeps what it is.
    std::optional<std::string> kind_problem(StepRow::Kind kind, std::string_view text)
    {
        if (kind_of_text(text) == kind) {
            return std::nullopt;
        }
        switch (kind) {
        case StepRow::Kind::Frame:
            return "A frame's row starts with its operator, such as alt, opt, loop or par";
        case StepRow::Kind::Section:
            return "A section's row starts with else";
        case StepRow::Kind::Coregion:
            return "A coregion's row starts with coregion over";
        case StepRow::Kind::Step:
            break;
        }
        return "A step's row cannot open a frame, a section or a coregion: add one with Add";
    }

    /// Whether a line put at index `at` of `lines` would be in a frame's section (not at the top
    /// and not in a coregion).
    bool inside_frame(const std::vector<std::string>& lines, std::size_t at)
    {
        std::vector<bool> open; // the blocks open before `at`: true for a frame's section
        for (std::size_t i = 1; i < at && i < lines.size(); ++i) {
            if (closes(lines[i]) && !open.empty()) {
                open.pop_back();
            }
            if (opens(lines[i])) {
                auto row = row_of_line(lines[i]);
                open.push_back(row && row->kind != StepRow::Kind::Coregion);
            }
        }
        return !open.empty() && open.back();
    }

    std::string leading_space(std::string_view line)
    {
        std::size_t n = 0;
        while (n < line.size() && (line[n] == ' ' || line[n] == '\t')) {
            ++n;
        }
        return std::string(line.substr(0, n));
    }

    /// A line of the text split into its indentation, its code and what follows the code (blanks
    /// and a `//` comment). Nothing when the line cannot be edited on its own: a block comment or a
    /// block string starts on it.
    struct SplitLine {
        std::string indent;
        std::string code;
        std::string tail;
    };
    std::optional<SplitLine> split_source_line(std::string_view line)
    {
        std::string indent = leading_space(line);
        std::size_t end = line.size();
        bool quoted = false;
        for (std::size_t i = indent.size(); i < line.size(); ++i) {
            char c = line[i];
            if (quoted) {
                if (c == '\\') {
                    ++i;
                } else if (c == '"') {
                    quoted = false;
                }
                continue;
            }
            if (c == '"') {
                if (line.substr(i).starts_with(R"(""")")) {
                    return std::nullopt;
                }
                quoted = true;
            } else if (c == '/' && i + 1 < line.size() && line[i + 1] == '*') {
                return std::nullopt;
            } else if (c == '/' && i + 1 < line.size() && line[i + 1] == '/') {
                end = i;
                break;
            }
        }
        if (quoted) {
            return std::nullopt;
        }
        std::string_view code = trim_end(line.substr(indent.size(), end - indent.size()));
        return SplitLine { indent, std::string(code),
            std::string(line.substr(indent.size() + code.size())) };
    }

    /// A line of the scenario as the text writes it, standing for one printed line, with the
    /// comment lines above it, which go where it goes, and the blank lines below it.
    struct Slot {
        std::vector<std::string> comments;
        std::string line;
        std::vector<std::string> blanks;

        /// Sets a slot's indentation to `to`, and that of its comment lines indented as it is.
        void reindent(const std::string& to);
    };

    /// The scenario's declaration as the text writes it, one slot per printed line. It is there
    /// when the text puts each step, frame line and brace on a line of its own, as print does; then
    /// an edit changes only the lines it is about, and comments, blank lines and spelling elsewhere
    /// stay.
    struct SourceLines {
        std::size_t from = 0; ///< the start of the declaration's first line
        std::size_t to = 0; ///< the end of its last line (before the line break)
        std::string indent; ///< the declaration's
        std::string unit; ///< one level deeper, as its steps are indented
        std::string cr; ///< "\r" when the text's lines end in \r\n: new lines end so too
        std::vector<Slot> slots;

        /// The indentation of a row `level` frames deep: the scenario body's, then a unit per
        /// level.
        [[nodiscard]] std::string indent_for(int level) const;
    };

    std::optional<SourceLines> source_lines(std::string_view source, const dsl::ScenarioSource& at,
        const std::vector<std::string>& printed)
    {
        const std::size_t from = at.decl.from;
        const std::size_t to = std::max<std::size_t>(at.decl.to, from);
        if (to > source.size()) {
            return std::nullopt;
        }
        SourceLines out;
        std::size_t nl = from == 0 ? std::string_view::npos : source.rfind('\n', from - 1);
        out.from = nl == std::string_view::npos ? 0 : nl + 1;
        out.to = source.find('\n', to > from ? to - 1 : to);
        if (out.to == std::string_view::npos) {
            out.to = source.size();
        }
        // Only the declaration on its lines: nothing but spaces before it, and a comment at most
        // after it.
        if (!trim(source.substr(out.from, from - out.from)).empty()) {
            return std::nullopt;
        }
        auto after = split_source_line(source.substr(to, out.to - to));
        if (!after || !after->code.empty()) {
            return std::nullopt;
        }
        out.indent = leading_space(source.substr(out.from));
        out.unit = std::string(kDefaultIndent);
        if (out.to > out.from && source[out.to - 1] == '\r') {
            out.cr = "\r";
        }
        if (!at.body) {
            // `login = scenario "Log in"` on one line: the braces go after it.
            if (printed.size() != 2
                || source.substr(out.from, to - out.from).find('\n') != std::string_view::npos) {
                return std::nullopt;
            }
            std::string head(source.substr(out.from, to - out.from));
            out.slots.push_back(
                { { }, head + " {" + std::string(source.substr(to, out.to - to)), { } });
            out.slots.push_back({ { }, out.indent + "}" + out.cr, { } });
            return out;
        }
        std::vector<std::string> comments;
        for (auto& line : split_lines(source.substr(out.from, out.to - out.from))) {
            auto split = split_source_line(line);
            if (!split) {
                return std::nullopt;
            }
            if (!split->code.empty()) {
                out.slots.push_back({ std::move(comments), std::move(line), { } });
                comments.clear();
            } else if (out.slots.empty()) {
                return std::nullopt;
            } else if (!trim(line).empty()) {
                comments.push_back(std::move(line));
            } else if (comments.empty()) {
                out.slots.back().blanks.push_back(std::move(line));
            } else {
                comments.push_back(std::move(line)); // a blank line between comments
            }
        }
        if (!comments.empty() || out.slots.size() != printed.size()) {
            return std::nullopt;
        }
        for (std::size_t i = 0; i < printed.size(); ++i) {
            std::string code = split_source_line(out.slots[i].line)->code;
            if (opens(code) != opens(printed[i]) || closes(code) != closes(printed[i])) {
                return std::nullopt;
            }
        }
        if (out.slots.size() > 2) {
            std::string inner = leading_space(out.slots[1].line);
            if (inner.size() > out.indent.size() && inner.starts_with(out.indent)) {
                out.unit = inner.substr(out.indent.size());
            }
        }
        return out;
    }

    std::string SourceLines::indent_for(int level) const
    {
        std::string out = indent;
        for (int i = 0; i < level; ++i) {
            out += unit;
        }
        return out;
    }

    void Slot::reindent(const std::string& to)
    {
        std::string from = leading_space(line);
        line = to + line.substr(from.size());
        for (auto& comment : comments) {
            if (!trim(comment).empty() && leading_space(comment) == from) {
                comment = to + comment.substr(from.size());
            }
        }
    }

    std::string join_slots(const std::vector<Slot>& slots)
    {
        std::vector<std::string> lines;
        for (const auto& s : slots) {
            lines.insert(lines.end(), s.comments.begin(), s.comments.end());
            lines.push_back(s.line);
            lines.insert(lines.end(), s.blanks.begin(), s.blanks.end());
        }
        return join(lines, "\n");
    }

    /// `source` with [from, to) replaced by `text`, parsed: an error when what was written has one
    /// or scenario `id` is gone.
    struct ReadBack {
        std::string source;
        dsl::ParseResult parsed;
    };
    Result<ReadBack> read_back(std::string_view source, std::size_t from, std::size_t to,
        const std::string& text, std::string_view id, const dsl::ParseOptions& options)
    {
        ReadBack out;
        out.source.reserve(source.size() + text.size());
        out.source.append(source.substr(0, from)).append(text).append(source.substr(to));
        out.parsed = dsl::parse(out.source, options); // as the text was: its libraries and imports
        const std::size_t end = from + text.size();
        for (const auto& d : out.parsed.diagnostics) {
            if (d.severity == dsl::Severity::Error && d.span.from >= from && d.span.from <= end) {
                return fail(d.message);
            }
        }
        if (!out.parsed.model.scenarios.find(id)) {
            return fail("The scenario \"", id, "\" would not read back");
        }
        return out;
    }

    /// The row whose line is `line` in `lines`.
    std::optional<std::size_t> row_at_line(const std::vector<std::string>& lines, std::size_t line)
    {
        auto rows = row_lines(lines);
        auto it = std::find(rows.begin(), rows.end(), line);
        if (it == rows.end()) {
            return std::nullopt;
        }
        return static_cast<std::size_t>(it - rows.begin());
    }

    /// Moves items [from, to] so that they start at index `at` of what is left without them.
    template <class T>
    void move_block(std::vector<T>& items, std::size_t from, std::size_t to, std::size_t at)
    {
        auto first = items.begin() + static_cast<std::ptrdiff_t>(from);
        auto last = items.begin() + static_cast<std::ptrdiff_t>(to) + 1;
        std::vector<T> block(std::make_move_iterator(first), std::make_move_iterator(last));
        items.erase(first, last);
        items.insert(items.begin() + static_cast<std::ptrdiff_t>(at),
            std::make_move_iterator(block.begin()), std::make_move_iterator(block.end()));
    }

    /// The names of a scenario's messages, in order.
    void named_messages(const std::vector<SequenceItem>& items, std::vector<std::string>& out)
    {
        for (const auto& item : items) {
            if (const auto* m = std::get_if<SequenceMessage>(&item)) {
                if (m->name) {
                    out.push_back(*m->name);
                }
            } else if (const auto* f = std::get_if<SequenceFrame>(&item)) {
                for (const auto& s : f->sections) {
                    named_messages(s.items, out);
                }
            } else if (const auto* c = std::get_if<SequenceCoregion>(&item)) {
                named_messages(c->items, out);
            }
        }
    }

    std::string line_indent_at(std::string_view source, std::size_t at)
    {
        std::size_t nl = at == 0 ? std::string_view::npos : source.rfind('\n', at - 1);
        return leading_space(source.substr(nl == std::string_view::npos ? 0 : nl + 1));
    }

} // namespace

std::vector<StepRow> scenario_steps(const Model& model, std::string_view id)
{
    const Scenario* scenario = model.scenarios.find(id);
    if (!scenario || scenario->steps.empty()) {
        return { };
    }
    return rows_of(scenario_lines(model, *scenario));
}

namespace {

    /// What an edit did to the prepared lines.
    struct Edited {
        std::size_t selected = 0; ///< the line of the row to select afterwards
        std::size_t placed_from = 0; ///< the lines [placed_from, placed_to) take the indentation of
        std::size_t placed_to = 0; ///< their new depth
        /// For a removal: the row removed, so the row now in its place is selected.
        std::optional<std::size_t> removed;
    };

    /// A scenario about to be edited: its printed lines, and the text's own lines when they match.
    struct Prepared {
        const Scenario* scenario = nullptr;
        dsl::Span decl;
        std::vector<std::string> lines;
        std::optional<SourceLines> src;

        /// Adds `typed`'s lines before printed line `at`.
        [[nodiscard]] Result<Edited> insert_at(std::size_t at, const std::string& typed);
        /// Sets the text of the row on printed line `line`.
        [[nodiscard]] Result<std::optional<Edited>> replace_at(
            std::size_t line, const std::string& typed);
        /// Moves printed lines [line, end] so that they start at index `at` of what is left without
        /// them.
        [[nodiscard]] Edited move_lines(std::size_t line, std::size_t end, std::size_t at);
    };

    Result<Prepared> prepare(
        std::string_view source, const dsl::ParseResult& parsed, std::string_view id)
    {
        const Scenario* scenario = parsed.model.scenarios.find(id);
        auto declared = parsed.source_map.scenarios.find(id);
        if (scenario && scenario->imported_from) {
            return fail(
                dsl::open_imported_file("The scenario \"" + std::string(id) + "\" is declared",
                    parsed.options.file, *scenario->imported_from));
        }
        if (!scenario || declared == parsed.source_map.scenarios.end()) {
            return fail("There is no scenario \"", id, "\"");
        }
        const auto& decl = declared->second.decl;
        // A step the language refuses is not in the model, so its line has no row: an edit would
        // drop it.
        for (const auto& d : parsed.diagnostics) {
            if (d.severity == dsl::Severity::Error && d.span.from >= decl.from
                && d.span.from < decl.to) {
                return fail("Fix this scenario's text first: ", d.message);
            }
        }
        Prepared out;
        out.scenario = scenario;
        out.decl = decl;
        out.lines = scenario_lines(parsed.model, *scenario);
        // The text's own lines, edited in step with the printed ones when the text lays the
        // scenario out as print does; otherwise the declaration is printed afresh, and the update
        // says so.
        out.src = source_lines(source, declared->second, out.lines);
        return out;
    }

    /// Reads the edited lines back and makes the change: the text's own lines when they still read
    /// back as the printed ones do, else the declaration printed afresh.
    Result<std::optional<StepChange>> finish(std::string_view source,
        const dsl::ParseResult& parsed, std::string_view id, Prepared& p, const Edited& e)
    {
        // The printed lines read back: the scenario the edit makes, and the language's errors.
        auto printed
            = read_back(source, p.decl.from, p.decl.to, join(p.lines, "\n"), id, parsed.options);
        if (!printed) {
            return printed.error();
        }
        const Scenario& made = *printed->parsed.model.scenarios.find(id);
        if (made.steps == p.scenario->steps) {
            return std::optional<StepChange>();
        }

        std::optional<ReadBack> written;
        bool minimal = false;
        if (p.src) {
            auto level = levels(p.lines);
            for (std::size_t i = e.placed_from; i < e.placed_to; ++i) {
                p.src->slots[i].reindent(p.src->indent_for(level[i]));
            }
            auto edited = read_back(
                source, p.src->from, p.src->to, join_slots(p.src->slots), id, parsed.options);
            if (edited && edited->parsed.model.scenarios.find(id)->steps == made.steps) {
                written = std::move(*edited);
                minimal = true;
            }
        }
        if (!written) {
            // Printed afresh at the declaration's indentation, as the patcher prints a scenario.
            const std::string indent = line_indent_at(source, p.decl.from);
            auto fresh = split_lines(dsl::Printer(parsed.model).scenario(made, 0));
            for (std::size_t i = 1; i < fresh.size(); ++i) {
                if (!fresh[i].empty()) {
                    fresh[i] = indent + fresh[i];
                }
            }
            auto reprinted
                = read_back(source, p.decl.from, p.decl.to, join(fresh, "\n"), id, parsed.options);
            if (!reprinted) {
                return reprinted.error();
            }
            written = std::move(*reprinted);
        }

        StepChange change;
        change.update.edits = dsl::diff_edit(source, written->source);
        change.update.source = std::move(written->source);
        change.update.model = written->parsed.model;
        change.update.result = std::move(written->parsed);
        change.update.minimal = minimal;
        // The row to select, among the rows of what was made.
        std::vector<std::string> after = scenario_lines(parsed.model, made);
        if (e.removed) {
            std::size_t count = row_lines(after).size();
            if (count > 0) {
                change.row = std::min(*e.removed, count - 1);
            }
        } else if (after.size() == p.lines.size()) {
            change.row = row_at_line(after, e.selected);
        }
        return std::optional<StepChange>(std::move(change));
    }

    Result<Edited> Prepared::insert_at(std::size_t at, const std::string& typed)
    {
        if (auto problem = text_problem(typed)) {
            return fail(*problem);
        }
        if (kind_of_text(typed) == StepRow::Kind::Section && !inside_frame(lines, at)) {
            return fail(
                "An else section goes inside a frame: select the frame's row or a step in it");
        }
        auto added = lines_of_text(typed);
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(at), added.begin(), added.end());
        if (src) {
            std::vector<Slot> slots;
            for (const auto& a : added) {
                slots.push_back({ { }, a + src->cr, { } });
            }
            // Right below the line before: the blank lines under it go under the new lines.
            std::swap(slots.back().blanks, src->slots[at - 1].blanks);
            src->slots.insert(
                src->slots.begin() + static_cast<std::ptrdiff_t>(at), slots.begin(), slots.end());
        }
        return Edited { at, at, at + added.size(), std::nullopt };
    }

    Result<std::optional<Edited>> Prepared::replace_at(std::size_t line, const std::string& typed)
    {
        if (auto problem = text_problem(typed)) {
            return fail(*problem);
        }
        auto current = row_of_line(lines[line]);
        if (auto problem = kind_problem(current->kind, typed)) {
            return fail(*problem);
        }
        std::string replaced = lines_of_text(typed).front();
        if (replaced == lines[line]) {
            return std::optional<Edited>();
        }
        lines[line] = replaced;
        if (src) {
            auto split = split_source_line(src->slots[line].line);
            src->slots[line].line = split->indent + replaced + split->tail;
        }
        return std::optional<Edited>(Edited { line, 0, 0, std::nullopt });
    }

    Edited Prepared::move_lines(std::size_t line, std::size_t end, std::size_t at)
    {
        const std::size_t was = line;
        move_block(lines, line, end, at);
        if (src) {
            // The block takes the comments above it along; the blank lines below it stay.
            auto& kept = src->slots[end].blanks;
            auto& before = src->slots[line - 1].blanks;
            before.insert(before.end(), kept.begin(), kept.end());
            kept.clear();
            move_block(src->slots, line, end, at);
        }
        // The lines it passed change depth when it is a brace or a section, so all of them from
        // where it was to where it went take their new indentation.
        const std::size_t count = end - line + 1;
        return Edited { at, std::min(was, at), std::max(was + count, at + count), std::nullopt };
    }

    /// The scenario's lines as layout's SequenceGeometry::lines has them, from its printed lines.
    std::vector<StepLine> step_lines(const std::vector<std::string>& lines)
    {
        std::vector<StepLine> out;
        if (lines.size() < 2) {
            return out;
        }
        auto level = levels(lines);
        std::vector<std::size_t> open; // the heads of the blocks open, by index into `out`
        std::size_t rows = 0;
        for (std::size_t i = 1; i + 1 < lines.size(); ++i) {
            const std::size_t at = out.size();
            StepLine l;
            l.depth = level[i] - 1;
            l.end = at;
            if (lines[i] == "}") {
                l.kind = StepLine::Kind::Close;
                if (!open.empty()) {
                    l.row = out[open.back()].row;
                    out[open.back()].end = at;
                    open.pop_back();
                }
            } else if (closes(lines[i])) {
                l.kind = StepLine::Kind::Section;
                l.row = rows++;
            } else {
                l.kind = opens(lines[i]) ? StepLine::Kind::Open : StepLine::Kind::Step;
                l.row = rows++;
                if (opens(lines[i])) {
                    open.push_back(at);
                }
            }
            out.push_back(l);
        }
        return out;
    }

    /// The step on row `row` of `items` (rows counted as scenario_steps counts them), counting
    /// `row` down past the rows before it; null when it is a section's row or past the end.
    const SequenceItem* step_at_row(const std::vector<SequenceItem>& items, std::size_t& row)
    {
        for (const auto& item : items) {
            if (row == 0) {
                return &item;
            }
            --row;
            if (const auto* f = std::get_if<SequenceFrame>(&item)) {
                for (std::size_t i = 0; i < f->sections.size(); ++i) {
                    if (i > 0) {
                        if (row == 0) {
                            return nullptr;
                        }
                        --row;
                    }
                    if (const auto* found = step_at_row(f->sections[i].items, row)) {
                        return found;
                    }
                }
            } else if (const auto* c = std::get_if<SequenceCoregion>(&item)) {
                if (const auto* found = step_at_row(c->items, row)) {
                    return found;
                }
            }
        }
        return nullptr;
    }

    /// How a step of scenario `id` names element `element`, as print writes it.
    std::string step_name_in(const Model& model, std::string_view id, const ElementId& element)
    {
        const auto dot = id.rfind('.');
        if (dot == std::string_view::npos || !model.elements.contains(id.substr(0, dot))) {
            return element;
        }
        return dsl::Printer(model).step_name(id.substr(0, dot), element);
    }

} // namespace

Result<std::optional<StepChange>> edit_scenario_steps(std::string_view source,
    const dsl::ParseResult& parsed, std::string_view id, StepEdit edit,
    std::optional<std::size_t> row, std::string_view text)
{
    auto prepared = prepare(source, parsed, id);
    if (!prepared) {
        return prepared.error();
    }
    Prepared& p = *prepared;
    const std::vector<std::size_t> rows = row_lines(p.lines);
    if (row && *row >= rows.size()) {
        return fail("There is no step ", std::to_string(*row + 1));
    }
    if (!row && edit != StepEdit::Insert) {
        return fail("Select a step first");
    }
    const std::size_t line = row ? rows[*row] : 0;
    const std::string typed(trim(text));

    Edited e;
    switch (edit) {
    case StepEdit::Insert: {
        auto inserted = p.insert_at(row ? line + 1 : p.lines.size() - 1, typed);
        if (!inserted) {
            return inserted.error();
        }
        e = *inserted;
        break;
    }
    case StepEdit::Replace: {
        auto replaced = p.replace_at(line, typed);
        if (!replaced) {
            return replaced.error();
        }
        if (!*replaced) {
            return std::optional<StepChange>();
        }
        e = **replaced;
        break;
    }
    case StepEdit::Remove: {
        std::size_t end = block_end(p.lines, line);
        p.lines.erase(p.lines.begin() + static_cast<std::ptrdiff_t>(line),
            p.lines.begin() + static_cast<std::ptrdiff_t>(end) + 1);
        if (p.src) {
            // Comments stay: those inside the block go above the line after it.
            std::vector<std::string> kept;
            for (std::size_t i = line; i <= end; ++i) {
                auto& c = p.src->slots[i].comments;
                kept.insert(kept.end(), c.begin(), c.end());
            }
            // At the indentation of the line they are now above.
            const std::string to = leading_space(p.src->slots[end + 1].line);
            for (auto& c : kept) {
                if (!trim(c).empty()) {
                    c = to + std::string(trim(c)) + (c.ends_with('\r') ? "\r" : "");
                }
            }
            auto& next = p.src->slots[end + 1].comments;
            next.insert(next.begin(), kept.begin(), kept.end());
            p.src->slots.erase(p.src->slots.begin() + static_cast<std::ptrdiff_t>(line),
                p.src->slots.begin() + static_cast<std::ptrdiff_t>(end) + 1);
        }
        e = Edited { line, 0, 0, *row };
        break;
    }
    case StepEdit::MoveUp:
    case StepEdit::MoveDown: {
        if (closes(p.lines[line])) {
            return fail("A section moves with its frame");
        }
        std::size_t end = block_end(p.lines, line);
        std::size_t at = 0;
        if (edit == StepEdit::MoveUp) {
            if (line <= 1) {
                return std::optional<StepChange>();
            }
            at = line - 1;
        } else {
            if (end + 2 >= p.lines.size()) {
                return std::optional<StepChange>();
            }
            at = line + 1; // past the line below, which moves up by the block's length
        }
        e = p.move_lines(line, end, at);
        // Only the block changes depth: the line it passed keeps its own.
        e.placed_from = at;
        e.placed_to = at + (end - line + 1);
        break;
    }
    }
    return finish(source, parsed, id, p, e);
}

Result<std::optional<StepChange>> move_scenario_line(std::string_view source,
    const dsl::ParseResult& parsed, std::string_view id, std::size_t line, std::size_t gap)
{
    auto prepared = prepare(source, parsed, id);
    if (!prepared) {
        return prepared.error();
    }
    Prepared& p = *prepared;
    const std::vector<StepLine> lines = step_lines(p.lines);
    if (line >= lines.size()) {
        return fail("There is no such line in the scenario");
    }
    if (gap > lines.size()) {
        return fail("There is no such place in the scenario");
    }
    if (gap == line) {
        return std::optional<StepChange>();
    }
    const std::size_t end = lines[line].kind == StepLine::Kind::Open ? lines[line].end : line;
    if (gap == end + 1) {
        return std::optional<StepChange>();
    }
    if (!can_move_step_line(lines, line, gap)) {
        switch (lines[line].kind) {
        case StepLine::Kind::Section:
            return fail("A section's line moves only among its frame's steps");
        case StepLine::Kind::Close:
            return fail("A frame's end moves only past steps at its own depth");
        default:
            return fail("A frame cannot go inside itself");
        }
    }
    // Printed lines are one on from step lines (the scenario's head comes first).
    const std::size_t from = line + 1, to = end + 1;
    const std::size_t at = gap + 1 > to ? gap + 1 - (to - from + 1) : gap + 1;
    Edited e = p.move_lines(from, to, at);
    // A brace selects its block's head, which stays where it was.
    if (lines[line].kind == StepLine::Kind::Close) {
        for (std::size_t i = 0; i < line; ++i) {
            if (lines[i].kind == StepLine::Kind::Open && lines[i].end == line) {
                e.selected = i + 1;
            }
        }
    }
    return finish(source, parsed, id, p, e);
}

Result<std::optional<StepChange>> insert_scenario_step(std::string_view source,
    const dsl::ParseResult& parsed, std::string_view id, std::size_t gap, std::string_view text)
{
    auto prepared = prepare(source, parsed, id);
    if (!prepared) {
        return prepared.error();
    }
    Prepared& p = *prepared;
    if (gap + 2 > p.lines.size()) {
        return fail("There is no such place in the scenario");
    }
    auto inserted = p.insert_at(gap + 1, std::string(trim(text)));
    if (!inserted) {
        return inserted.error();
    }
    return finish(source, parsed, id, p, *inserted);
}

Result<std::optional<StepChange>> reconnect_scenario_message(std::string_view source,
    const dsl::ParseResult& parsed, std::string_view id, std::size_t row, bool source_end,
    const ElementId& element)
{
    auto prepared = prepare(source, parsed, id);
    if (!prepared) {
        return prepared.error();
    }
    Prepared& p = *prepared;
    std::size_t left = row;
    const auto* item = step_at_row(p.scenario->steps, left);
    const auto* message = item ? std::get_if<SequenceMessage>(item) : nullptr;
    if (!message) {
        return fail("Step ", std::to_string(row + 1), " is not a message");
    }
    if (!parsed.model.elements.contains(element)) {
        return fail("There is no element \"", element, "\"");
    }
    SequenceMessage changed = *message;
    if (source_end) {
        changed.from = element;
        changed.from_end = MessageEnd::Lifeline;
    } else {
        changed.to = element;
        changed.to_end = MessageEnd::Lifeline;
    }
    if (changed == *message) {
        return std::optional<StepChange>();
    }
    std::vector<std::string> out;
    dsl::print_sequence({ SequenceItem(changed) }, 0, out,
        [&](const std::string& e) { return step_name_in(parsed.model, id, e); });
    const std::vector<std::size_t> rows = row_lines(p.lines);
    if (row >= rows.size() || out.size() != 1) {
        return fail("Step ", std::to_string(row + 1), " is not a message");
    }
    auto replaced = p.replace_at(rows[row], std::string(trim(out.front())));
    if (!replaced) {
        return replaced.error();
    }
    if (!*replaced) {
        return std::optional<StepChange>();
    }
    return finish(source, parsed, id, p, **replaced);
}

Result<std::optional<StepChange>> edit_scenario_on_canvas(std::string_view source,
    const dsl::ParseResult& parsed, std::string_view id, const StepGesture& gesture)
{
    switch (gesture.kind) {
    case StepGesture::Kind::Move:
        return move_scenario_line(source, parsed, id, gesture.line, gesture.gap);
    case StepGesture::Kind::Add:
        if (!parsed.model.elements.contains(gesture.from)
            || !parsed.model.elements.contains(gesture.to)) {
            return fail("A message goes from one lifeline to another");
        }
        return insert_scenario_step(source, parsed, id, gesture.gap,
            message_step(parsed.model, id, gesture.from, gesture.to));
    case StepGesture::Kind::Reconnect:
        return reconnect_scenario_message(
            source, parsed, id, gesture.row, gesture.source_end, gesture.to);
    case StepGesture::Kind::Remove:
        return edit_scenario_steps(source, parsed, id, StepEdit::Remove, gesture.row);
    }
    return std::optional<StepChange>();
}

std::string message_step(
    const Model& model, std::string_view id, const ElementId& from, const ElementId& to)
{
    return step_name_in(model, id, from) + " -> " + step_name_in(model, id, to) + " \"message\"";
}

std::vector<std::string> scenario_message_names(const Scenario& scenario)
{
    std::vector<std::string> names;
    named_messages(scenario.steps, names);
    return names;
}

std::vector<StepTemplate> step_templates(const Model& model, std::string_view id)
{
    const Scenario* scenario = model.scenarios.find(id);
    if (!scenario) {
        return { };
    }
    const std::vector<ElementId> taking_part = sequence_participants(scenario->steps);
    const auto names = scenario_message_names(*scenario);
    std::string_view scope;
    if (auto dot = id.rfind('.'); dot != std::string_view::npos) {
        scope = id.substr(0, dot);
    }
    auto idle = [&](const ElementId& e) {
        return e != scope
            && std::find(taking_part.begin(), taking_part.end(), e) == taking_part.end();
    };
    // Elements the steps do not name yet stand in when they name fewer than two.
    std::vector<ElementId> ids = taking_part;
    for (const auto& e : model.elements) {
        if (ids.size() >= 2) {
            break;
        }
        if (idle(e.id)) {
            ids.push_back(e.id);
        }
    }
    auto name_of = [&](const ElementId& e) {
        return scope.empty() ? e : dsl::Printer(model).step_name(scope, e);
    };
    // An element on its own sends to itself; with none, only steps that name no participant.
    bool frames = std::any_of(scenario->steps.begin(), scenario->steps.end(),
        [](const SequenceItem& s) { return std::holds_alternative<SequenceFrame>(s); });
    auto add_blocks = [&](std::vector<StepTemplate>& out) {
        for (std::string_view op : kFrameKindNames) {
            std::string_view label = op == "loop"             ? "each item"
                : op == "alt" || op == "opt" || op == "break" ? "condition"
                                                              : "label";
            out.push_back({ std::string(op) + " frame",
                std::string(op) + " \"" + std::string(label) + "\"" });
        }
        // An else section goes inside a frame.
        if (frames) {
            out.push_back({ "else section", "else \"otherwise\"" });
        }
    };
    if (ids.empty()) {
        std::vector<StepTemplate> out { { "Divider", "divider \"section\"" },
            { "Delay", "delay \"later\"" } };
        add_blocks(out);
        return out;
    }
    auto name = [&](std::size_t i) { return name_of(ids[std::min(i, ids.size() - 1)]); };
    const std::string a = name(0);
    const std::string b = name(1);
    // A name no message and no element has yet.
    std::string fresh;
    for (int n = 1; fresh.empty(); ++n) {
        std::string candidate = "m" + std::to_string(n);
        bool taken = std::find(names.begin(), names.end(), candidate) != names.end();
        for (const auto& e : model.elements) {
            if (e.id == candidate || e.id.ends_with("." + candidate)) {
                taken = true;
            }
        }
        if (!taken) {
            fresh = std::move(candidate);
        }
    }
    std::vector<StepTemplate> out {
        { "Message", a + " -> " + b + " \"message\"" },
        { "Async message", a + " ->> " + b + " \"message\"" },
        { "Reply", b + " --> " + a + " \"reply\"" },
        { "Named message", fresh + " = " + a + " -> " + b + " \"message\"" },
    };
    // A participant is created once, before it takes part: Create names an element that does not.
    for (const auto& e : model.elements) {
        if (!idle(e.id) || std::find(ids.begin(), ids.end(), e.id) != ids.end()) {
            continue;
        }
        out.push_back({ "Create", a + " -> new " + name_of(e.id) + " \"create\"" });
        break;
    }
    const std::vector<StepTemplate> more {
        { "Destroy", "destroy " + b },
        { "Lost message", a + " -> lost \"message\"" },
        { "Found message", "found -> " + a + " \"message\"" },
        { "Gate in", "[ -> " + a + " \"call\"" },
        { "Gate out", a + " -> ] \"reply\"" },
        { "Activate", "activate " + b },
        { "Deactivate", "deactivate " + b },
        { "Note", "note \"note\" over " + a },
        { "Divider", "divider \"section\"" },
        { "Delay", "delay \"later\"" },
        { "Ref", "ref \"interaction\" over " + a + " " + b },
        { "Continuation", "continuation \"state\" over " + a + " " + b },
        { "State invariant", "invariant \"{condition}\" over " + b },
    };
    out.insert(out.end(), more.begin(), more.end());
    // Constraints and orderings name messages the scenario has.
    if (!names.empty()) {
        out.push_back({ "Time constraint", "time \"{t..t+3}\" at " + names.back() });
    }
    if (names.size() >= 2) {
        const std::string& first = names[names.size() - 2];
        out.push_back({ "Duration constraint",
            "duration \"{0..13}\" from " + first + " to " + names.back() });
        out.push_back({ "General ordering", first + " before " + names.back() });
    }
    out.push_back({ "Coregion", "coregion over " + b });
    add_blocks(out);
    return out;
}

} // namespace dd::editor

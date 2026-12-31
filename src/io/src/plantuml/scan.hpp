#pragma once

// Hand-written scanners for the PlantUML importer's hottest regular expressions. Each one gives
// exactly what its pattern gives with dd::js::Regex (quoted above it here, and for the detectors
// in scan.cpp's kPatterns); plantuml_scan_test.cpp checks that over every line of the PlantUML
// corpus. They exist because these patterns run on every line of every diagram and its includes,
// and a plain loop is several times cheaper there.

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dd::io::plantuml {

/// A function call's start: `name(`, or `$name (` and `%name(`.
struct CallStart {
    std::size_t index = 0; ///< where the name starts (at its `$` or `%`)
    std::size_t name_end = 0; ///< just past the name
    std::size_t end = 0; ///< just past the `(`
};

/// The first call that starts at or after `from`:
/// `/([$%][A-Za-z_]\w*|[A-Za-z_]\w*)\s*\(/g`, exec'd from `from`.
[[nodiscard]] std::optional<CallStart> find_call(std::string_view s, std::size_t from);

/// A whole line that is one call: its name and the text between the first `(` and the last `)`.
struct WholeCall {
    std::string_view name;
    std::string_view args;
};

/// `/^\s*([$]?\w+)\s*\(([\s\S]*)\)\s*$/`.
[[nodiscard]] std::optional<WholeCall> whole_call(std::string_view s);

/// The tokens of a preprocessor expression, as `match_all` with a pattern of these alternatives
/// gives them: a string in double quotes (with backslash escapes) or single ones, a number, a name
/// with an optional `$` or `%` before it and the `(` of a call after it, the same without one, a
/// two-character operator (`==`, `!=`, `<=`, `>=`, `&&`, `||`) and a one-character operator or
/// punctuation mark. Whatever no token covers is skipped.
// /"(?:[^"\\]|\\.)*"|'[^']*'|\d+(?:\.\d+)?|[$%]?[A-Za-z_][\w]*\s*\(|[$%]?[A-Za-z_][\w]*|==|!=|<=|>=|&&|\|\||[-+*\/<>!(),?:]/g
[[nodiscard]] std::vector<std::string> expression_tokens(std::string_view expr);

/// The diagram-type detectors detect_type() counts lines with: one pattern per kind of diagram,
/// each tested on a whole line. A line with a byte from 0x80 up, a CR or an LF goes to the
/// pattern itself; other lines are read by hand.
enum class Detector {
    C4Call,
    Activity,
    Legacy,
    SequenceOnly,
    State,
    Class,
    Object,
    Usecase,
    Deployment,
    Component,
    Sequence, // the last one: scan.cpp checks that it has a pattern for each
};

/// The pattern a detector stands for. For the tests, which compare detects() with it.
[[nodiscard]] std::string_view detector_pattern(Detector d);

/// Whether `line` matches the detector's pattern (dd::js::Regex::test).
[[nodiscard]] bool detects(Detector d, std::string_view line);

} // namespace dd::io::plantuml

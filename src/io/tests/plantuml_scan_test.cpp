// The PlantUML importer's hand-written scanners (src/io/src/plantuml/scan.hpp) against the regular
// expressions they replace, over every line of the PlantUML corpus and the vendored C4 library,
// and over cases picked for the edges: Unicode and malformed bytes, `$` and `%` names, digits.

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <functional>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../src/plantuml/scan.hpp"
#include "diadraw/base/js_regex.hpp"
#include "helpers.hpp"

namespace plantuml_scan_test {

using dd::io::plantuml::Detector;
using dd::io::plantuml::find_call;
using dd::io::plantuml::whole_call;

/// Every line of the PlantUML files in the corpus and in the vendored C4-PlantUML library, then
/// the edge cases.
const std::vector<std::string>& lines()
{
    static const std::vector<std::string> kLines = [] {
        std::vector<std::string> out;
        const std::filesystem::path corpus(DIADRAW_CORPUS_DIR);
        for (const auto& root : { corpus, corpus.parent_path() / "third_party" / "C4-PlantUML" }) {
            if (!std::filesystem::exists(root)) {
                continue;
            }
            for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
                const auto ext = entry.path().extension();
                if (!entry.is_regular_file()
                    || (ext != ".puml" && ext != ".plantuml" && ext != ".iuml")) {
                    continue;
                }
                std::ifstream in(entry.path(), std::ios::binary);
                for (std::string l; std::getline(in, l);) {
                    out.push_back(l);
                }
            }
        }
        for (const char* edge : {
                 "",
                 "(",
                 "f(",
                 "f (x)",
                 "f\t(x)",
                 "f\xC2\xA0(x)",
                 "f\xE3\x80\x80(x)",
                 "f\xC3\xA9(x)",
                 "$f(",
                 "%f (",
                 "$(",
                 "%1(",
                 "1a(",
                 "a1(",
                 "_(",
                 "a$b(",
                 "$$a(",
                 "a.b(c)",
                 "x f g h(",
                 "f\x80(",
                 "\xC3(",
                 "abc",
                 "  $proc(a, b)  ",
                 "\xC2\xA0proc(x)",
                 "proc(x)\xC2\xA0",
                 "proc(x)\xC3\xA9",
                 "proc(x) )",
                 "proc()",
                 "proc( ",
                 "$ proc()",
                 "$1()",
                 "proc(a)\n",
                 "proc\n(a)",
                 "proc (a) b",
                 "proc(a)) ",
                 "proc(\xFF)",
             }) {
            out.emplace_back(edge);
        }
        return out;
    }();
    return kLines;
}

TEST(PlantUmlScan, FindCallMatchesItsRegex)
{
    const dd::js::Regex re(R"re(([$%][A-Za-z_]\w*|[A-Za-z_]\w*)\s*\()re", "g");
    ASSERT_GT(lines().size(), 10'000u);
    std::size_t calls = 0;
    for (const auto& l : lines()) {
        for (std::size_t from = 0;;) {
            auto expected = re.exec(l, from);
            auto got = find_call(l, from);
            ASSERT_EQ(got.has_value(), expected.has_value()) << l << " from " << from;
            if (!got) {
                break;
            }
            ASSERT_EQ(got->index, expected->index()) << l;
            ASSERT_EQ(got->name_end, expected->index() + expected->view(1).size()) << l;
            ASSERT_EQ(got->end, expected->end()) << l;
            from = got->end;
            ++calls;
        }
    }
    EXPECT_GT(calls, 1'000u);
}

TEST(PlantUmlScan, WholeCallMatchesItsRegex)
{
    const dd::js::Regex re(R"re(^\s*([$]?\w+)\s*\(([\s\S]*)\)\s*$)re");
    std::size_t calls = 0;
    auto check = [&](const std::string& l) {
        auto expected = re.exec(l);
        auto got = whole_call(l);
        ASSERT_EQ(got.has_value(), expected.has_value()) << l;
        if (!got) {
            return;
        }
        EXPECT_EQ(got->name, expected->view(1)) << l;
        EXPECT_EQ(got->args, expected->view(2)) << l;
        ++calls;
    };
    for (const auto& l : lines()) {
        check(l);
        // The preprocessor also meets lines that substitution joined with newlines.
        check(l + "\n" + l);
    }
    EXPECT_GT(calls, 1'000u);
}

TEST(PlantUmlScan, ExpressionTokensMatchTheirRegex)
{
    const dd::js::Regex re(
        R"re("(?:[^"\\]|\\.)*"|'[^']*'|\d+(?:\.\d+)?|[$%]?[A-Za-z_][\w]*\s*\(|[$%]?[A-Za-z_][\w]*|==|!=|<=|>=|&&|\|\||[-+*/<>!(),?:])re",
        "g");
    std::vector<std::string> all = lines();
    std::mt19937 rng(7);
    static constexpr std::string_view kPieces[] = { "\"", "'", "\\", "\\\"", "1", "2.5", "3.", ".4",
        "$a", "%f", "$", "%", "x_1", " ", "(", ")", "==", "=", "!=", "!", "<=", "<", ">=", "&&",
        "&", "||", "|", "-", "+", "*", "/", ",", "?", ":", "\xC3\xA9" };
    // 10,000 lines cover every piece many times; more only slows the sanitizer build.
    for (int i = 0; i < 10'000; ++i) {
        std::string l;
        for (std::size_t k = 0, n = 1 + rng() % 10; k < n; ++k) {
            l += kPieces[rng() % std::size(kPieces)];
        }
        all.push_back(std::move(l));
    }
    for (const auto& l : all) {
        std::vector<std::string> expected;
        for (const auto& m : re.match_all(l)) {
            expected.push_back(m.str());
        }
        ASSERT_EQ(dd::io::plantuml::expression_tokens(l), expected) << l;
    }
}

/// Lines built at random from the pieces the detectors look for, so that each branch of each
/// hand-written reader meets near misses as well as matches. Seeded: the same lines every run.
std::vector<std::string> random_lines(std::size_t n)
{
    static constexpr std::string_view kPieces[] = { " ", "  ", "\t", "\v", "(", ")", "[", "]", "<<",
        ">>", "<", ">", "|", "||", ":", ";", "*", "-", "--", "->", "->>", ".", "..", "...", "=",
        "==", "\"", "_", "#", "/", "}", "{", "a", "x1", "B", "as", "order", "12", "over", "Person",
        "System", "Rel", "Rel_", "SystemDb", "System_Boundary", "start", "stop", "end", "end fork",
        "endif", "if", "then", "is", "while", "repeat", "fork", "split", "switch", "partition",
        "participant", "actor", "activate", "alt", "opt", "loop", "return", "ref", "note", "state",
        "[*]", "[H*]", "history", "history*", "choice", "abstract", "class", "enum", "object",
        "map", "usecase", "node", "cloud", "component", "port", "portin", "database", "queue",
        "label", "else", "par", "group", "top", "(*)", "<|--", "o--", "|{",
        // Every other keyword of every pattern (scan.cpp's kPatterns), so that one added to a
        // pattern and not to its reader, or the other way round, shows here.
        "Container", "Component", "BiRel", "Lay", "Boundary", "Container_Boundary",
        "Enterprise_Boundary", "Deployment_Node", "Node", "SystemQueue", "ContainerDb",
        "ContainerQueue", "ComponentDb", "ComponentQueue", "kill", "detach", "endwhile",
        "end split", "endswitch", "deactivate", "autonumber", "join", "entryPoint", "exitPoint",
        "inputPin", "outputPin", "expansionInput", "expansionOutput", "interface", "annotation",
        "entity", "struct", "protocol", "exception", "metaclass", "stereotype", "record",
        "dataclass", "circle", "diamond", "<|..", "..|>", "*--", "--*", "--o", "}|--", "--|>",
        "[H]", "(*top)", "artifact", "storage", "stack", "frame", "card", "folder", "package",
        "rectangle", "file", "agent", "collections", "hexagon", "portout", "person", "boundary",
        "control", "destroy", "create", "par2", "break", "critical", "|||", "()" };
    std::mt19937 rng(20261219);
    std::vector<std::string> out;
    out.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        std::string l;
        const auto parts = 1 + rng() % 8;
        for (std::size_t k = 0; k < parts; ++k) {
            l += kPieces[rng() % std::size(kPieces)];
        }
        out.push_back(std::move(l));
    }
    return out;
}

TEST(PlantUmlScan, DetectorsMatchTheirRegexes)
{
    std::vector<std::string> all = lines();
    // 20,000 lines put each rarer keyword in a matching position 8 to 29 times.
    for (auto& l : random_lines(20'000)) {
        all.push_back(std::move(l));
    }
    // Unicode spaces and a CR, which go to the patterns themselves.
    for (const char* edge : { "\xC2\xA0"
                              "participant A",
             "class\xC2\xA0"
             "A",
             "start\r", "end\xE3\x80\x80", ":a;\r" }) {
        all.emplace_back(edge);
    }
    for (int d = 0; d <= static_cast<int>(Detector::Sequence); ++d) {
        const auto detector = static_cast<Detector>(d);
        const dd::js::Regex re(dd::io::plantuml::detector_pattern(detector));
        std::size_t hits = 0;
        for (const auto& l : all) {
            const bool expected = re.test(l);
            ASSERT_EQ(dd::io::plantuml::detects(detector, l), expected)
                << "detector " << d << " on [" << l << "]";
            hits += expected ? 1 : 0;
        }
        EXPECT_GT(hits, 10u) << "detector " << d;
    }
}

/// Lines of one piece repeated `n` times, which once made a pattern try every split of them.
std::string repeated(std::string_view piece, int n)
{
    std::string s;
    for (int i = 0; i < n; ++i) {
        s += piece;
    }
    return s;
}

// The scanners read a long line in time linear in its length. The Usecase detector's pattern
// took seconds on a 20 KB line of `(`, and a hand-written reader with a nested search would too.
TEST(Cost, PlantUmlScannersReadLongLinesInLinearTime)
{
    const std::vector<std::pair<std::string, std::function<void(const std::string&)>>> scanners
        = [] {
              std::vector<std::pair<std::string, std::function<void(const std::string&)>>> out;
              for (int d = 0; d <= static_cast<int>(Detector::Sequence); ++d) {
                  out.emplace_back("detector " + std::to_string(d), [d](const std::string& l) {
                      (void)dd::io::plantuml::detects(static_cast<Detector>(d), l);
                  });
              }
              out.emplace_back("find_call", [](const std::string& l) {
                  for (std::size_t from = 0; auto c = find_call(l, from);) {
                      from = c->end;
                  }
              });
              out.emplace_back("whole_call", [](const std::string& l) { (void)whole_call(l); });
              out.emplace_back("expression_tokens",
                  [](const std::string& l) { (void)dd::io::plantuml::expression_tokens(l); });
              return out;
          }();
    for (std::string_view piece :
        { "(", "(x", ")", ")x", "<<", "-", "a ", "a(", "[", "==", "\"", "\\\"", ":", "|" }) {
        for (const auto& scanner : scanners) {
            const std::string& name = scanner.first;
            auto seconds = [&](int n) {
                const std::string line = repeated(piece, n);
                return dd::test::fastest_seconds([&] { scanner.second(line); }, 3);
            };
            const double small = seconds(2000), large = seconds(8000);
            EXPECT_LT(large, 9 * small + 0.005) << name << " on [" << piece << "]: " << small
                                                << " s for 2000, " << large << " s for 8000";
        }
    }
}

} // namespace plantuml_scan_test

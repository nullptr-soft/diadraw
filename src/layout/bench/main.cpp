// diadraw-bench: lays out the corpus with a layout engine and scores each layout. See
// docs/benchmarks.md for the metrics and how to read the results.

#include <charconv>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "bench.hpp"
#include "host/files.hpp"

namespace {

constexpr std::string_view kHelp = R"(Usage: diadraw-bench [options]

Lays out every `layered` view of the hand-written corpus (corpus/*.draw) and synthetic flowcharts
of 50, 100 and 200 nodes, and prints a Markdown table of crossings, bends, area, edge length,
label overlaps, unmet hints, stability after a small edit (drift, order flips), and the time of
a fresh layout and of the layout after that edit. Times only mean something in a release build.

Options:
  --large              Also every diagram under corpus/{bpmn,drawio,fixtures,plantuml,structurizr},
                       imported without its positions, whose view draws at least --min-lines lines
  --min-lines N        For --large (default 5)
  --engine NAME        The engine to run (default: the first of --engines)
  --engines            List the engines and exit
  --runs N             Timed samples per case after a warm-up; the median is reported (default 3,
                       0 for no times)
  --sizes A,B,...      Synthetic flow sizes (default 50,100,200; "" for none)
  --filter TEXT        Only the cases whose name contains TEXT
  --compare FILE[#KEY] Show deltas against a saved report; KEY picks one report of a file that
                       holds several (src/layout/bench/c4-vs-elk.json#elk). Times are compared
                       only with a report diadraw-bench saved from a like build
  --out FILE           Save the report as JSON
  --summary            Print the totals per set only
  --corpus DIR         The corpus folder (default: the repository's corpus/)
  --verbose            Name each case on stderr as it runs, and list skipped files
  -h, --help           Show this help
)";

std::optional<int> to_int(std::string_view s)
{
    int v = 0;
    const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc { } || end != s.data() + s.size()) {
        return std::nullopt;
    }
    return v;
}

} // namespace

// NOLINTNEXTLINE(bugprone-exception-escape): an exception should end the benchmark
int main(int argc, char** argv)
{
    std::string corpus = DIADRAW_CORPUS_DIR;
    std::string engine_name = dd::bench::engines().front().name;
    std::string out;
    std::string compare;
    std::string filter;
    std::vector<int> sizes { 50, 100, 200 };
    int runs = 3;
    int min_lines = 5;
    bool large = false;
    bool summary = false;
    bool verbose = false;
    for (int i = 1; i < argc; ++i) {
        const std::string_view a = argv[i];
        const auto value = [&]() -> std::optional<std::string> {
            if (i + 1 >= argc) {
                return std::nullopt;
            }
            return std::string(argv[++i]);
        };
        const auto need = [&](std::optional<std::string> v, std::string& into) {
            if (!v) {
                std::cerr << "diadraw-bench: " << a << " takes a value\n";
                return false;
            }
            into = std::move(*v);
            return true;
        };
        std::string text;
        if (a == "-h" || a == "--help") {
            std::cout << kHelp;
            return 0;
        } else if (a == "--engines") {
            for (const auto& e : dd::bench::engines()) {
                std::cout << e.name << "\t" << e.description << "\n";
            }
            return 0;
        } else if (a == "--large") {
            large = true;
        } else if (a == "--summary") {
            summary = true;
        } else if (a == "--verbose") {
            verbose = true;
        } else if (a == "--engine") {
            if (!need(value(), engine_name)) {
                return 2;
            }
        } else if (a == "--out") {
            if (!need(value(), out)) {
                return 2;
            }
        } else if (a == "--compare") {
            if (!need(value(), compare)) {
                return 2;
            }
        } else if (a == "--filter") {
            if (!need(value(), filter)) {
                return 2;
            }
        } else if (a == "--corpus") {
            if (!need(value(), corpus)) {
                return 2;
            }
        } else if (a == "--runs") {
            if (!need(value(), text)) {
                return 2;
            }
            const auto n = to_int(text);
            if (!n || *n < 0) {
                std::cerr << "diadraw-bench: --runs takes a whole number, 0 or more\n";
                return 2;
            }
            runs = *n;
        } else if (a == "--min-lines") {
            if (!need(value(), text)) {
                return 2;
            }
            const auto n = to_int(text);
            if (!n || *n < 0) {
                std::cerr << "diadraw-bench: --min-lines takes a whole number, 0 or more\n";
                return 2;
            }
            min_lines = *n;
        } else if (a == "--sizes") {
            if (!need(value(), text)) {
                return 2;
            }
            sizes.clear();
            std::string_view rest = text;
            while (!rest.empty()) {
                const auto comma = rest.find(',');
                const auto n = to_int(rest.substr(0, comma));
                if (!n || *n < 1) {
                    std::cerr << "diadraw-bench: --sizes takes whole numbers above 0, separated by "
                                 "commas\n";
                    return 2;
                }
                sizes.push_back(*n);
                rest = comma == std::string_view::npos ? std::string_view { }
                                                       : rest.substr(comma + 1);
            }
        } else {
            std::cerr << "diadraw-bench: unknown option " << a << "\n\n" << kHelp;
            return 2;
        }
    }

    const auto* engine = dd::bench::engine_named(engine_name);
    if (!engine) {
        std::cerr << "diadraw-bench: no engine \"" << engine_name << "\"; --engines lists them\n";
        return 2;
    }
    std::optional<dd::bench::Report> baseline;
    if (!compare.empty()) {
        // FILE#KEY, unless the whole of it names a file.
        std::string path = compare;
        std::optional<std::string> key;
        std::error_code ec;
        if (const auto hash = compare.rfind('#'); hash != std::string::npos
            && !std::filesystem::exists(dd::host::utf8_path(compare), ec)) {
            path = compare.substr(0, hash);
            key = compare.substr(hash + 1);
        }
        const auto text = dd::host::read_file(path);
        if (!text) {
            std::cerr << "diadraw-bench: cannot read " << path << "\n";
            return 2;
        }
        auto json = dd::Json::parse(*text);
        if (!json) {
            std::cerr << "diadraw-bench: " << path << ": " << json.error().message << "\n";
            return 2;
        }
        const dd::Json* saved = &*json;
        if (key) {
            saved = json->get(*key);
            if (!saved) {
                std::cerr << "diadraw-bench: " << path << " has no \"" << *key << "\"\n";
                return 2;
            }
        }
        auto report = dd::bench::report_from_json(*saved);
        if (!report) {
            std::cerr << "diadraw-bench: " << compare << ": " << report.error().message << "\n";
            return 2;
        }
        baseline = std::move(*report);
    }
    if (runs > 0 && !dd::bench::optimized_build()) {
        std::cerr
            << "diadraw-bench: warning: this is a " << dd::bench::build_description()
            << " build; its times say little about the layout's speed. Build the release preset.\n";
    }

    auto corpus_result = dd::bench::load_corpus(corpus, large, sizes, min_lines);
    if (!corpus_result) {
        std::cerr << "diadraw-bench: " << corpus_result.error().message << "\n";
        return 2;
    }
    auto& loaded = *corpus_result;
    if (!filter.empty()) {
        std::erase_if(loaded.cases,
            [&](const dd::bench::Case& c) { return c.name.find(filter) == std::string::npos; });
    }
    if (verbose) {
        for (const auto& s : loaded.skipped) {
            std::cerr << "skipped " << s.file << ": " << s.reason << "\n";
        }
    }
    const auto report = dd::bench::run(loaded.cases, *engine, runs, [&](const std::string& name) {
        if (verbose) {
            std::cerr << name << "\n";
        }
    });

    std::cout << "Engine `" << engine->name << "` (" << report.build << ")"
              << (baseline ? ", deltas against `" + baseline->engine + "`" : "") << ": "
              << report.cases.size() << " cases";
    if (!loaded.skipped.empty()) {
        std::cout << ", " << loaded.skipped.size() << " files skipped";
    }
    if (loaded.other_views > 0) {
        std::cout << ", " << loaded.other_views << " views not laid out `layered` left out";
    }
    if (loaded.duplicates > 0) {
        std::cout << ", " << loaded.duplicates << " duplicate files left out";
    }
    if (loaded.small_views > 0) {
        std::cout << ", " << loaded.small_views << " imported views of fewer than " << min_lines
                  << " lines left out";
    }
    std::cout << ".\n\n"
              << dd::bench::format_report(report, baseline ? &*baseline : nullptr, summary);
    if (!report.no_edit.empty()) {
        std::cout << "\n"
                  << report.no_edit.size()
                  << " cases have no drift: the stability edit could not be measured"
                  << (verbose ? "" : " (--verbose lists them)") << ".\n";
    }
    if (verbose) {
        for (const auto& n : report.no_edit) {
            std::cerr << "no edit " << n.file << ": " << n.reason << "\n";
        }
    }
    for (const auto& f : report.failed) {
        std::cerr << "failed " << f.file << ": " << f.reason << "\n";
    }
    if (!out.empty()) {
        if (!dd::host::write_file(out, dd::bench::to_json(report).dump_pretty(2) + "\n")) {
            std::cerr << "diadraw-bench: cannot write " << out << "\n";
            return 1;
        }
        std::cout << "\nSaved " << out << "\n";
    }
    return report.failed.empty() ? 0 : 1;
}

// Shape libraries: semver ranges, manifests, bundles and the library set.

#include <gtest/gtest.h>

#include <string>
#include <thread>
#include <tuple>
#include <vector>

#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"

namespace library_test {

using namespace dd;
using namespace dd::library;

TEST(Semver, RangesLikeNpm)
{
    EXPECT_TRUE(satisfies("1.4.2", "^1.2"));
    EXPECT_FALSE(satisfies("2.0.0", "^1.2"));
    EXPECT_TRUE(satisfies("0.2.5", "^0.2.1"));
    EXPECT_FALSE(satisfies("0.3.0", "^0.2.1"));
    EXPECT_TRUE(satisfies("1.2.9", "~1.2"));
    EXPECT_TRUE(satisfies("1.5.0", ">=1.2 <2 || 3.x"));
    EXPECT_TRUE(satisfies("3.1.0", ">=1.2 <2 || 3.x"));
    EXPECT_TRUE(satisfies("2.3.4", "1.2 - 2.3"));
    EXPECT_FALSE(satisfies("2.4.0", "1.2 - 2.3"));
    EXPECT_FALSE(satisfies("1.3.0-beta.1", "^1.2"));
    EXPECT_TRUE(satisfies("1.3.0-beta.2", "^1.3.0-beta.1"));
    EXPECT_TRUE(satisfies("7.0.0", "*"));
    EXPECT_FALSE(is_valid_range("^banana"));
    EXPECT_EQ(max_satisfying({ "1.0.0", "1.10.0", "1.9.3", "2.0.0" }, "^1"),
        std::optional<std::string>("1.10.0"));
    EXPECT_LT(
        compare_versions(*parse_version("1.0.0-alpha.2"), *parse_version("1.0.0-alpha.10")), 0);
    EXPECT_LT(compare_versions(*parse_version("1.0.0-rc.1"), *parse_version("1.0.0")), 0);
}

TEST(Manifest, ValidationAndLicences)
{
    auto m = Json::parse(R"({"name":"Bad Name","version":"1","license":"",
    "shapes":{"ok":{"base":"rect"},"9bad":{"svg":"x.svg"},"empty":{}},
    "composites":{"ok":{"width":10,"height":10,"parts":[{"shape":"missing","x":0,"y":0,"width":1,"height":1}]}},
    "dependencies":{"aws-icons":"^banana"}})");
    auto issues = validate_manifest(*m);
    std::vector<std::string> messages;
    for (const auto& i : issues) {
        messages.push_back((i.error ? "E " : "W ") + i.message);
    }
    EXPECT_EQ(messages.size(), 8u);
    EXPECT_EQ(check_license(*Json::parse(R"({"license":"MIT OR GPL-3.0"})")).status,
        LicenseStatus::Allowed);
    EXPECT_EQ(
        check_license(*Json::parse(R"({"license":"GPL-3.0"})")).status, LicenseStatus::Disallowed);
    EXPECT_EQ(
        check_license(*Json::parse(R"({"license":"Apache-2.0","licenseNotes":"No Atlassian"})"))
            .status,
        LicenseStatus::Restricted);
    EXPECT_EQ(
        check_license(*Json::parse(R"({"license":"UNLICENSED","source":{"kind":"original"}})"))
            .status,
        LicenseStatus::Allowed);
}

TEST(Bundle, SanitizesAndBuilds)
{
    auto art = sanitize_svg(
        R"svg(<?xml version="1.0"?><svg width="24px" height="24" onload="x()"><defs><linearGradient id="g"/></defs>)svg"
        R"svg(<script>alert(1)</script><rect fill="url(#g)" href="http://evil" onclick="y()"/><use href="#g"/></svg>)svg",
        "lib-a-");
    ASSERT_TRUE(art);
    EXPECT_EQ(art->view_box, "0 0 24 24");
    EXPECT_EQ(art->body,
        R"svg(<defs><linearGradient id="lib-a-g"/></defs><rect fill="url(#lib-a-g)"/><use href="#lib-a-g"/>)svg");
    auto manifest = Json::parse(R"({"name":"demo","version":"1.0.0","license":"MIT",
    "shapes":{"box":{"svg":"box.svg","label":"Box"}},
    "fragments":{"pair":{"params":[{"name":"a","default":"x"}],"text":"${a} = component \"Pair\"\n"}}})");
    auto built = build_bundle(*manifest, [](const std::string& path) -> std::optional<std::string> {
        if (path == "box.svg") {
            return std::string(R"(<svg viewBox="0 0 10 10"><rect/></svg>)");
        }
        return std::nullopt;
    });
    ASSERT_TRUE(built.bundle) << (built.issues.empty() ? "" : built.issues[0].message);
    std::string text = serialize_bundle(*built.bundle);
    EXPECT_EQ(text.substr(0, 51), "{\n \"format\": \"diadraw-library\",\n \"formatVersion\": 1");
    ASSERT_TRUE(parse_bundle(text));
}

// A version that fits is installed and cannot be read, as one built by an older DiaDraw with a
// fault that this one refuses. "No installed version matches" would name the version that does.
TEST(LibrarySet, AnInstalledLibraryThatIsNotReadSaysSo)
{
    LibrarySource unread;
    unread.versions
        = [](const std::string&) { return std::vector<std::string> { "1.0.0", "2.0.0" }; };
    unread.load = [](const std::string&, const std::string&) -> std::shared_ptr<const Json> {
        return nullptr;
    };
    auto r = resolve_uses({ { "team", "^1", "t" }, { "team", "^3", "u" } }, { unread });
    ASSERT_EQ(r.unresolved.size(), 2u);
    EXPECT_EQ(r.unresolved[0].message,
        "Version 1.0.0 of team is installed, but DiaDraw cannot read its file; add the library "
        "again from its folder or file with `diadraw lib add`");
    EXPECT_EQ(r.unresolved[1].message,
        "No installed version of team matches ^3 (have 1.0.0, 2.0.0); run `diadraw lib add`");
}

TEST(LibrarySet, ResolvesBuiltinsAndDrawsArt)
{
    auto r
        = resolve_uses({ { "bpmn", "^1", "bpmn" }, { "nope", "^1", "x" } }, { builtin_source() });
    ASSERT_EQ(r.unresolved.size(), 1u);
    EXPECT_EQ(
        r.unresolved[0].message, "Library nope is not installed; run `diadraw lib add nope@^1`");
    // A kind with a drawing draws it from its parts.
    auto kind = r.set.kind("bpmn:usertask");
    ASSERT_TRUE(kind && kind->drawing);
    EXPECT_FALSE(draw_kind(*kind->drawing, { }, Style { }).body->empty());
    EXPECT_FALSE(r.set.art("bpmn:not_a_shape"));
    auto palette = r.set.palette();
    EXPECT_GT(palette.size(), 38u);
    EXPECT_EQ(palette.front().ref.substr(0, 5), "bpmn:");
}

// The table of built-in libraries, which lists them without parsing any, says what each says.
TEST(Builtin, TheTableOfBuiltinLibrariesMatchesTheirJson)
{
    const auto table = builtin_libraries();
    ASSERT_EQ(table.size(), builtin_bundles().as_array().size());
    for (std::size_t i = 0; i < table.size(); ++i) {
        const Json& b = builtin_bundles().as_array()[i];
        EXPECT_EQ(table[i].name, b.get("name")->as_string());
        EXPECT_EQ(table[i].version, b.get("version")->as_string());
        const Json* d = b.get("description");
        EXPECT_EQ(table[i].description, d && d->is_string() ? d->as_string() : "") << table[i].name;
        // Parsed once: the bundle and the source's shared one are the same JSON.
        EXPECT_EQ(builtin_bundle(table[i].name), builtin_bundle_shared(table[i].name).get());
        // The PlantUML include patterns, in the order of the library's mappings.
        std::vector<std::pair<std::string, std::string>> want, have;
        if (const Json* mappings = b.get("mappings")) {
            for (const char* format : { "plantuml-include", "plantuml-local" }) {
                if (const Json* patterns = mappings->get(format);
                    patterns && patterns->is_object()) {
                    for (const auto& [pattern, _] : patterns->as_object()) {
                        want.emplace_back(format, pattern);
                    }
                }
            }
        }
        for (const BuiltinPattern& p : table[i].plantuml_patterns) {
            have.emplace_back(p.format, p.pattern);
        }
        EXPECT_EQ(have, want) << table[i].name;
    }
    EXPECT_EQ(builtin_bundle("no-such-library"), nullptr);
    EXPECT_TRUE(builtin_kind_ids("no-such-library").empty());
    // The source reads versions from the table and loads a library when asked.
    const LibrarySource source = builtin_source();
    EXPECT_EQ(
        source.versions("aws"), std::vector<std::string> { std::string(table.front().version) });
    EXPECT_EQ(source.load("aws", std::string(table.front().version)).get(), builtin_bundle("aws"));
    EXPECT_EQ(source.load("aws", "0.0.0"), nullptr);
}

// The kinds the table lists without parsing a library are the library's own: each kind's id,
// label and category, in the manifest's order.
TEST(Builtin, TheTableOfBuiltinKindsMatchesTheirJson)
{
    for (const BuiltinLibraryInfo& info : builtin_libraries()) {
        const Json* kinds = builtin_bundle(info.name)->get("kinds");
        std::vector<std::tuple<std::string, std::string, std::string>> want, have;
        if (kinds && kinds->is_object()) {
            for (const auto& [id, kind] : kinds->as_object()) {
                auto text = [&](const char* key) {
                    const Json* v = kind.is_object() ? kind.get(key) : nullptr;
                    return v && v->is_string() ? v->as_string() : std::string();
                };
                want.emplace_back(id, text("label"), text("category"));
            }
        }
        for (const BuiltinKindInfo& k : builtin_kind_infos(info.name)) {
            have.emplace_back(k.id, k.label, k.category);
        }
        EXPECT_EQ(have, want) << info.name;
    }
    EXPECT_TRUE(builtin_kind_infos("no-such-library").empty());
    EXPECT_GT(builtin_kind_infos("aws").size(), 700u);
}

// Listing a library's kinds parses nothing.
TEST(Builtin, ListingKindsParsesNoLibrary)
{
    // ctest runs each test in a process of its own; in one run of every test, an earlier one has
    // parsed the library already, and this one can tell nothing.
    if (builtin_library_parsed("aws")) {
        GTEST_SKIP() << "aws was parsed earlier in this process";
    }
    EXPECT_FALSE(builtin_kind_infos("aws").empty());
    EXPECT_FALSE(builtin_library_parsed("aws"));
}

// The libraries are parsed lazily, each once, from any thread: lookups that race see one JSON.
TEST(Builtin, LibrariesParseOnceFromManyThreads)
{
    std::vector<const Json*> seen(8);
    std::vector<std::size_t> kinds(8);
    // std::thread, not std::jthread: std::jthread is experimental in Apple's libc++.
    std::vector<std::thread> threads;
    for (std::size_t i = 0; i < seen.size(); ++i) {
        threads.emplace_back([&, i] {
            kinds[i] = builtin_kind_ids("gcp").size();
            seen[i] = builtin_bundle("gcp");
        });
    }
    for (std::thread& t : threads) {
        t.join();
    }
    for (std::size_t i = 0; i < seen.size(); ++i) {
        EXPECT_EQ(seen[i], seen[0]);
        EXPECT_EQ(kinds[i], kinds[0]);
    }
    EXPECT_NE(seen[0], nullptr);
    EXPECT_GT(kinds[0], 200u);
    EXPECT_TRUE(builtin_library_parsed("gcp"));
}

// A fragment inserted with its defaults must parse: a default that names a kind cannot be an
// element's id.
TEST(Fragments, EveryBuiltinFragmentParsesWithItsDefaults)
{
    int fragments = 0;
    for (const auto& bundle : builtin_bundles().as_array()) {
        const Json* name = bundle.get("name");
        ASSERT_TRUE(name && name->is_string());
        if (const Json* f = bundle.get("fragments"); f && f->is_object()) {
            fragments += static_cast<int>(f->as_object().size());
        }
        for (const auto& issue : validate_fragments(bundle, name->as_string())) {
            ADD_FAILURE() << name->as_string() << ": " << issue.message;
        }
    }
    EXPECT_GE(fragments, 4); // approval, timeout, context and containers at least
}

// The BPMN importer, exporter and lowering read the bpmn library's kinds by a table of their own;
// it says what the library's `mappings.bpmn` says, and names every kind the library has.
TEST(Builtin, TheBpmnKindTableMatchesTheLibrary)
{
    const Json* bundle = builtin_bundle("bpmn");
    ASSERT_TRUE(bundle);
    const Json* mappings = bundle->get("mappings");
    const Json* types = mappings ? mappings->get("bpmn") : nullptr;
    ASSERT_TRUE(types && types->is_object());
    for (const auto& [type, kind] : types->as_object()) {
        ASSERT_TRUE(kind.is_string()) << type;
        EXPECT_EQ(bpmn_kind_for_type(type), std::optional<std::string_view>(kind.as_string()))
            << type;
    }
    const auto& kinds = builtin_kind_ids("bpmn");
    for (const auto& [type, kind] : bpmn_kind_types()) {
        EXPECT_TRUE(kinds.contains(kind)) << type << " " << kind;
    }
    for (const auto& kind : kinds) {
        if (kind == "event" || kind == "gateway" || kind == "data") {
            continue; // abstract bases
        }
        EXPECT_TRUE(bpmn_type_for_kind(kind)) << kind;
    }
}

TEST(NewLibraryUse, WritesNoRangeAndAFreeAlias)
{
    Model model;
    EXPECT_EQ(new_library_use(model, "flowchart"), (LibraryUse { "flowchart", "*", "fc" }));
    EXPECT_EQ(new_library_use(model, "uml").alias, "uml");
    // One that an imported file imports keeps its alias in the document too.
    Model beside;
    beside.libraries = { { "uml", "*", "uml", "/p.draw" }, { "er", "*", "fc", "/p.draw" } };
    EXPECT_EQ(new_library_use(beside, "uml").alias, "uml");
    EXPECT_EQ(new_library_use(beside, "flowchart").alias, "fc2");
    EXPECT_EQ(
        new_library_use(model, "drawio-aws4").alias, "aws4"); // as the draw.io importer writes it
    EXPECT_EQ(new_library_use(model, "not-built-in"),
        (LibraryUse { "not-built-in", "*", "not_built_in" }));

    // Each of these names takes `fc`: a use, a declared kind, an element, a scenario and a named
    // line, the last three by their last name.
    const auto alias_beside = [](auto&& add) {
        Model m;
        add(m);
        return new_library_use(m, "flowchart").alias;
    };
    EXPECT_EQ(alias_beside(
                  [](Model& m) { m.libraries = std::vector { LibraryUse { "uml", "*", "fc" } }; }),
        "fc2");
    // Each built field by field: Clang's -Wextra warns about fields a designated initializer leaves
    // out.
    const auto kind = [](Model& m, const char* name) {
        KindDef k;
        k.name = name;
        m.kinds.push_back(std::move(k));
    };
    const auto element = [](Model& m, const char* id) {
        Element e;
        e.id = id;
        m.elements.set(e.id, e);
    };
    EXPECT_EQ(alias_beside([&](Model& m) { kind(m, "fc"); }), "fc2");
    EXPECT_EQ(alias_beside([&](Model& m) { element(m, "app.fc"); }), "fc2");
    EXPECT_EQ(alias_beside([](Model& m) {
        Scenario s;
        s.id = "app.fc";
        m.scenarios.set(s.id, s);
    }),
        "fc2");
    const auto line = [](Model& m, const char* id) {
        Relationship r;
        r.id = id;
        m.relationships.set(r.id, r);
    };
    EXPECT_EQ(alias_beside([&](Model& m) { line(m, "fc"); }), "fc2");
    EXPECT_EQ(alias_beside([&](Model& m) { line(m, "a->fc"); }), "fc");
    EXPECT_EQ(alias_beside([&](Model& m) {
        kind(m, "fc");
        element(m, "fc2");
    }),
        "fc3");
}

} // namespace library_test

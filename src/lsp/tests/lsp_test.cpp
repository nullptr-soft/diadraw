// The language server without a transport, and offline library resolution over a fake disk.

#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <memory>

#include "diadraw/diadraw.h"
#include "diadraw/editor/editor.hpp"
#include "diadraw/library/disk.hpp"
#include "diadraw/lsp/features.hpp"
#include "diadraw/lsp/server.hpp"
#include "helpers.hpp"

namespace lsp_test {

using namespace dd;

namespace {

    /// Files in memory, with '/' paths.
    class FakeFileSystem final : public library::FileSystem {
    public:
        std::map<std::string, std::string> files;
        std::map<std::string, std::string> vars;

        std::optional<std::string> read(const std::string& path) const override
        {
            auto it = files.find(path);
            return it == files.end() ? std::nullopt : std::optional<std::string>(it->second);
        }
        std::vector<std::string> list(const std::string& dir) const override
        {
            std::vector<std::string> out;
            std::string prefix = dir + "/";
            for (const auto& [path, _] : files) {
                if (path.rfind(prefix, 0) == 0) {
                    std::string name = path.substr(prefix.size());
                    name = name.substr(0, name.find('/'));
                    if (out.empty() || out.back() != name) {
                        out.push_back(name);
                    }
                }
            }
            return out;
        }
        std::string join(const std::string& dir, const std::string& name) const override
        {
            return dir + "/" + name;
        }
        std::string parent(const std::string& path) const override
        {
            auto slash = path.rfind('/');
            return slash == 0 || slash == std::string::npos ? "/" : path.substr(0, slash);
        }
        std::string env(const std::string& name) const override
        {
            auto it = vars.find(name);
            return it == vars.end() ? "" : it->second;
        }
    };

    std::string bundle(const std::string& name, const std::string& version)
    {
        return R"({"format":"diadraw-library","formatVersion":1,"name":")" + name
            + R"(","version":")" + version
            + R"(","license":"MIT","shapes":{"box":{"svg":"<rect width=\"10\" height=\"10\"/>","viewBox":"0 0 10 10"}},"relationships":{"flow":{"label":"Flow"}}})";
    }

    Json message(const std::string& text) { return *Json::parse(text); }

} // namespace

TEST(DiskLibraries, ResolvesThroughTheLockfileAndTheCache)
{
    auto fs = std::make_shared<FakeFileSystem>();
    fs->vars["HOME"] = "/home/me";
    fs->files["/home/me/.cache/diadraw/libraries/acme/1.0.0.json"] = bundle("acme", "1.0.0");
    fs->files["/home/me/.cache/diadraw/libraries/acme/1.2.0.json"] = bundle("acme", "1.2.0");
    fs->files["/work/diadraw-lock.json"]
        = R"({"lockfileVersion":1,"libraries":{"acme@^1":{"version":"1.0.0","resolved":"x"}}})";
    library::DiskLibraries disk(fs);

    EXPECT_EQ(disk.cache_dir(), "/home/me/.cache/diadraw/libraries");
    EXPECT_EQ(disk.find_lockfile("/work/docs/deep"), "/work/diadraw-lock.json");
    auto listed = disk.list_cache(disk.cache_dir());
    ASSERT_EQ(listed.size(), 1u);
    EXPECT_EQ(listed[0].second, (std::vector<std::string> { "1.2.0", "1.0.0" }));

    std::vector<LibraryUse> uses { { "acme", "^1", "acme" }, { "missing", "*", "missing" } };
    auto pinned = disk.resolve_for_file(uses, "/work/docs/a.draw");
    ASSERT_EQ(pinned.set.libraries().size(), 1u);
    EXPECT_EQ(pinned.set.libraries()[0].bundle->get("version")->as_string(), "1.0.0");
    ASSERT_EQ(pinned.unresolved.size(), 1u);
    auto newest = disk.resolve_for_file(uses, "/elsewhere/a.draw");
    EXPECT_EQ(newest.set.libraries()[0].bundle->get("version")->as_string(), "1.2.0");
}

TEST(LanguageServer, AnswersAndPublishesThroughItsCallback)
{
    std::vector<Json> sent;
    lsp::Server server([&](const Json& m) { sent.push_back(m); });

    server.handle(message(R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{}})"));
    ASSERT_EQ(sent.size(), 1u);
    EXPECT_TRUE(sent[0].get("result")->get("capabilities")->get("hoverProvider")->as_bool());
    EXPECT_EQ(sent[0].get("result")->get("serverInfo")->get("version")->as_string(), dd_version());

    server.handle(message(
        R"({"jsonrpc":"2.0","method":"textDocument/didOpen","params":{"textDocument":{"uri":"untitled:a","version":1,"text":"import \"nope@^1\" as n\nmodel {\n  a = process \"Ä\"\n  b = process\n  a -> b\n}\n"}}})"));
    ASSERT_EQ(sent.size(), 2u);
    EXPECT_EQ(sent[1].get("method")->as_string(), "textDocument/publishDiagnostics");
    const auto& diagnostics = sent[1].get("params")->get("diagnostics")->as_array();
    ASSERT_EQ(diagnostics.size(), 1u); // the missing library
    EXPECT_EQ(diagnostics[0].get("severity")->as_number(), 2);

    server.handle(message(
        R"({"jsonrpc":"2.0","id":2,"method":"textDocument/definition","params":{"textDocument":{"uri":"untitled:a"},"position":{"line":4,"character":8}}})"));
    const Json* range = sent.back().get("result")->get("range");
    ASSERT_NE(range, nullptr);
    EXPECT_EQ(range->get("start")->get("line")->as_number(), 3);

    server.handle(message(R"({"jsonrpc":"2.0","id":3,"method":"nope"})"));
    EXPECT_EQ(sent.back().get("error")->get("code")->as_number(), -32601);

    EXPECT_FALSE(server.exit_code());
    server.handle(message(R"({"jsonrpc":"2.0","id":4,"method":"shutdown"})"));
    server.handle(message(R"({"jsonrpc":"2.0","method":"exit"})"));
    EXPECT_EQ(server.exit_code(), 0);
}

TEST(LanguageServer, ChecksNotationWhenTheClientAsks)
{
    std::vector<Json> sent;
    lsp::Server server([&](const Json& m) { sent.push_back(m); });
    auto count = [&] { return sent.back().get("params")->get("diagnostics")->as_array().size(); };
    server.handle(message(
        R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"initializationOptions":{"checkNotation":true}}})"));
    server.handle(message(
        R"({"jsonrpc":"2.0","method":"textDocument/didOpen","params":{"textDocument":{"uri":"untitled:n","version":1,"text":"import \"uml\"\nmodel {\n  a = container \"A\"\n  b = container \"B\"\n  c = uml:class \"C\"\n}\n"}}})"));
    ASSERT_EQ(count(), 1u);
    const auto& d = sent.back().get("params")->get("diagnostics")->as_array()[0];
    EXPECT_EQ(d.get("severity")->as_number(), 2);
    EXPECT_EQ(d.get("range")->get("start")->get("line")->as_number(), 4);
    // Turned off: every open document is published again, without it.
    const auto before = sent.size();
    server.handle(message(
        R"({"jsonrpc":"2.0","method":"workspace/didChangeConfiguration","params":{"settings":{"diadraw":{"checkNotation":false}}}})"));
    ASSERT_EQ(sent.size(), before + 1);
    EXPECT_EQ(count(), 0u);
    // The same setting again changes nothing.
    server.handle(message(
        R"({"jsonrpc":"2.0","method":"workspace/didChangeConfiguration","params":{"settings":{"diadraw":{"checkNotation":false}}}})"));
    EXPECT_EQ(sent.size(), before + 1);
}

TEST(LanguageServer, FormatsWithTheEditorsTabSize)
{
    std::vector<Json> sent;
    lsp::Server server([&](const Json& m) { sent.push_back(m); });
    server.handle(message(R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{}})"));
    EXPECT_TRUE(sent.back()
            .get("result")
            ->get("capabilities")
            ->get("documentFormattingProvider")
            ->as_bool());
    server.handle(message(
        R"({"jsonrpc":"2.0","method":"textDocument/didOpen","params":{"textDocument":{"uri":"untitled:f","version":1,"text":"model {\n// \"Ä\"\na = process\n}\n"}}})"));
    server.handle(message(
        R"({"jsonrpc":"2.0","id":2,"method":"textDocument/formatting","params":{"textDocument":{"uri":"untitled:f"},"options":{"tabSize":4,"insertSpaces":true}}})"));
    const auto& edits = sent.back().get("result")->as_array();
    ASSERT_EQ(edits.size(), 1u);
    EXPECT_EQ(edits[0].get("newText")->as_string(), "model {\n    // \"Ä\"\n    a = process\n}\n");
    EXPECT_EQ(edits[0].get("range")->get("end")->get("line")->as_number(), 4);

    // Formatted already: no edits. A size out of range is clamped.
    server.handle(message(
        R"({"jsonrpc":"2.0","method":"textDocument/didChange","params":{"textDocument":{"uri":"untitled:f","version":2},"contentChanges":[{"text":"model {\n        a = process\n}\n"}]}})"));
    server.handle(message(
        R"({"jsonrpc":"2.0","id":3,"method":"textDocument/formatting","params":{"textDocument":{"uri":"untitled:f"},"options":{"tabSize":1e300}}})"));
    EXPECT_TRUE(sent.back().get("result")->as_array().empty());
}

TEST(LanguageServer, FoldsBlocks)
{
    std::vector<Json> sent;
    lsp::Server server([&](const Json& m) { sent.push_back(m); });
    server.handle(message(R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{}})"));
    EXPECT_TRUE(sent[0].get("result")->get("capabilities")->get("foldingRangeProvider")->as_bool());
    server.handle(message(
        R"({"jsonrpc":"2.0","method":"textDocument/didOpen","params":{"textDocument":{"uri":"untitled:a","version":1,"text":"model {\n  s = system {\n    a = process\n  }\n}\nview v {\n  include *\n}\n"}}})"));
    server.handle(message(
        R"({"jsonrpc":"2.0","id":2,"method":"textDocument/foldingRange","params":{"textDocument":{"uri":"untitled:a"}}})"));
    EXPECT_EQ(sent.back().get("result")->dump(),
        R"([{"startLine":0,"endLine":3},{"startLine":1,"endLine":2},{"startLine":5,"endLine":6}])");
}

TEST(LanguageServer, ReadsLibrariesNextToTheDocument)
{
    auto fs = std::make_shared<FakeFileSystem>();
    fs->vars["DIADRAW_CACHE"] = "/cache";
    fs->files["/cache/acme/1.0.0.json"] = bundle("acme", "1.0.0");
    std::vector<Json> sent;
    lsp::Server server([&](const Json& m) { sent.push_back(m); },
        lsp::disk_resolver(std::make_shared<library::DiskLibraries>(fs)));
    server.handle(message(
        R"({"jsonrpc":"2.0","method":"textDocument/didOpen","params":{"textDocument":{"uri":"file:///w/a%20b.draw","version":1,"text":"import \"acme@^1\" as acme\nstyle a { shape acme:box }\nstyle b { shape acme:nope }\nmodel {\n  a = component\n  b = component\n}\n"}}})"));
    const auto& diagnostics = sent.back().get("params")->get("diagnostics")->as_array();
    ASSERT_EQ(diagnostics.size(), 1u);
    EXPECT_NE(diagnostics[0].get("message")->as_string().find("acme:nope"), std::string::npos);
    // At the block's `shape` entry.
    const Json* start = diagnostics[0].get("range")->get("start");
    EXPECT_EQ(start->get("line")->as_number(), 2);
    EXPECT_EQ(start->get("character")->as_number(), 10);
    EXPECT_EQ(lsp::path_of_uri("file:///w/a%20b.draw"), "/w/a b.draw");

    // In a kind declaration: at the base, and at the name inside a quoted shape.
    server.handle(message(
        R"({"jsonrpc":"2.0","method":"textDocument/didOpen","params":{"textDocument":{"uri":"file:///w/k.draw","version":1,"text":"import \"acme@^1\" as acme\nkind k = acme:nokind { shape \"acme:noshape\" }\n"}}})"));
    const auto& in_kind = sent.back().get("params")->get("diagnostics")->as_array();
    ASSERT_EQ(in_kind.size(), 2u);
    auto at = [](const Json& d) {
        const Json* from = d.get("range")->get("start");
        return std::to_string(static_cast<int>(from->get("line")->as_number())) + ":"
            + std::to_string(static_cast<int>(from->get("character")->as_number())) + " "
            + d.get("message")->as_string();
    };
    EXPECT_EQ(at(in_kind[0]), "1:9 No kind \"acme:nokind\" in its library");
    EXPECT_EQ(at(in_kind[1]), "1:30 No shape \"acme:noshape\" in its library");

    // A library's line or shape written as an element's kind says what to write instead.
    server.handle(message(
        R"({"jsonrpc":"2.0","method":"textDocument/didOpen","params":{"textDocument":{"uri":"file:///w/l.draw","version":1,"text":"import \"acme@^1\" as acme\nmodel {\n  a = acme:flow\n  b = acme:box\n}\n"}}})"));
    const auto& on_element = sent.back().get("params")->get("diagnostics")->as_array();
    ASSERT_EQ(on_element.size(), 2u);
    EXPECT_EQ(at(on_element[0]),
        "2:6 \"acme:flow\" is a relationship kind: write it in an arrow, as a -[acme:flow]-> b");
    EXPECT_EQ(at(on_element[1]),
        "3:6 \"acme:box\" is a shape, not a kind: write the kind it draws, and `style b { shape "
        "acme:box }`");

    // A built-in library's kind: once, as the text reports it.
    server.handle(message(
        R"({"jsonrpc":"2.0","method":"textDocument/didOpen","params":{"textDocument":{"uri":"file:///w/e.draw","version":1,"text":"import \"er\" as er\nmodel {\n  a = er:attribute2\n}\n"}}})"));
    const auto& builtin_kind = sent.back().get("params")->get("diagnostics")->as_array();
    ASSERT_EQ(builtin_kind.size(), 1u);
    EXPECT_EQ(at(builtin_kind[0]),
        "2:6 No kind \"er:attribute2\" in its library; did you mean er:attribute?");

    // A relationship's kind: at its arrow.
    server.handle(message(
        R"({"jsonrpc":"2.0","method":"textDocument/didOpen","params":{"textDocument":{"uri":"file:///w/r.draw","version":1,"text":"import \"acme@^1\" as acme\nmodel {\n  a = component\n  b = component\n  a -[acme:nope]-> b\n}\n"}}})"));
    const auto& in_arrow = sent.back().get("params")->get("diagnostics")->as_array();
    ASSERT_EQ(in_arrow.size(), 1u);
    EXPECT_EQ(at(in_arrow[0]), "4:4 No relationship kind \"acme:nope\" in its library");

    // A style rule's kind: at the selector's kind; the bare spelling of a line's rule is an error.
    server.handle(message(
        R"({"jsonrpc":"2.0","method":"textDocument/didOpen","params":{"textDocument":{"uri":"file:///w/s.draw","version":1,"text":"import \"acme@^1\" as acme\nstyle acme:flow {\n  dashed true\n}\nstyle relationship acme:box { dashed true }\n"}}})"));
    const auto& in_rule = sent.back().get("params")->get("diagnostics")->as_array();
    ASSERT_EQ(in_rule.size(), 2u);
    EXPECT_EQ(at(in_rule[0]),
        "1:6 A rule for a relationship kind starts with `relationship`: write `style relationship "
        "acme:flow { … }`");
    EXPECT_EQ(in_rule[0].get("severity")->as_number(), 1);
    EXPECT_EQ(at(in_rule[1]), "4:19 \"acme:box\" is an element kind, not a relationship kind");
    EXPECT_EQ(in_rule[1].get("severity")->as_number(), 2);

    // A declared theme's rule: at its selector's kind.
    server.handle(message(
        R"({"jsonrpc":"2.0","method":"textDocument/didOpen","params":{"textDocument":{"uri":"file:///w/t.draw","version":1,"text":"import \"acme@^1\" as acme\ntheme t {\n  style acme:nope { fill \"#ffffff\" }\n}\n"}}})"));
    const auto& in_theme = sent.back().get("params")->get("diagnostics")->as_array();
    ASSERT_EQ(in_theme.size(), 1u);
    EXPECT_EQ(at(in_theme[0]), "2:8 No kind \"acme:nope\" in its library");
}

TEST(LanguageServer, RenamesAnElementAndEveryReference)
{
    std::vector<Json> sent;
    lsp::Server server([&](const Json& m) { sent.push_back(m); });
    server.handle(message(R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{}})"));
    EXPECT_TRUE(sent[0]
            .get("result")
            ->get("capabilities")
            ->get("renameProvider")
            ->get("prepareProvider")
            ->as_bool());
    // model {            line 0
    //   shop = system {  line 1
    //     web = container
    //     db = container
    //     web -> db      line 4
    //   }
    //   shop.web -> shop.db   line 6
    // }
    server.handle(message(
        R"({"jsonrpc":"2.0","method":"textDocument/didOpen","params":{"textDocument":{"uri":"untitled:r","version":1,"text":"model {\n  shop = system {\n    web = container\n    db = container\n    web -> db\n  }\n  shop.web -> shop.db\n}\n"}}})"));

    // On `web` in `shop.web`: the part under the cursor.
    server.handle(message(
        R"({"jsonrpc":"2.0","id":2,"method":"textDocument/prepareRename","params":{"textDocument":{"uri":"untitled:r"},"position":{"line":6,"character":8}}})"));
    const Json* prepared = sent.back().get("result");
    ASSERT_NE(prepared, nullptr);
    EXPECT_EQ(prepared->get("placeholder")->as_string(), "web");
    EXPECT_EQ(prepared->get("range")->get("start")->get("character")->as_number(), 7);

    server.handle(message(
        R"({"jsonrpc":"2.0","id":3,"method":"textDocument/rename","params":{"textDocument":{"uri":"untitled:r"},"position":{"line":6,"character":8},"newName":"store"}})"));
    const Json* changes = sent.back().get("result")->get("changes");
    ASSERT_NE(changes, nullptr);
    const auto& edits = changes->get("untitled:r")->as_array();
    ASSERT_EQ(edits.size(), 3u); // the declaration, `web -> db` and `shop.web -> …`
    for (const auto& e : edits) {
        EXPECT_EQ(e.get("newText")->as_string(), "store");
    }
    EXPECT_EQ(edits[0].get("range")->get("start")->get("line")->as_number(), 2);

    // A taken name is refused with a message.
    server.handle(message(
        R"({"jsonrpc":"2.0","id":4,"method":"textDocument/rename","params":{"textDocument":{"uri":"untitled:r"},"position":{"line":2,"character":5},"newName":"db"}})"));
    EXPECT_EQ(sent.back().get("error")->get("code")->as_number(), -32803);
    // Keywords are not names.
    server.handle(message(
        R"({"jsonrpc":"2.0","id":5,"method":"textDocument/prepareRename","params":{"textDocument":{"uri":"untitled:r"},"position":{"line":1,"character":11}}})"));
    EXPECT_NE(sent.back().get("error"), nullptr);
}

TEST(LanguageFeatures, RenameTargetsAreElementNamesAndPorts)
{
    const std::string text
        = "model {\n  a = process {\n    out = port\n  }\n  b = process\n  a.out -> b\n}\n";
    auto parsed = dsl::parse(text);
    const editor::IdRename ids(parsed);
    auto at
        = [&](std::string_view needle, std::size_t skip = 0) { return text.find(needle) + skip; };
    auto decl = ids.target(at("a = "));
    ASSERT_TRUE(decl.has_value());
    EXPECT_EQ(decl->element, "a");
    auto ref = ids.target(at("a.out", 1)); // the end of `a` touches it
    ASSERT_TRUE(ref.has_value());
    EXPECT_EQ(ref->element, "a");
    auto port = ids.target(at("a.out", 3)); // a port is a child like any other
    ASSERT_TRUE(port.has_value());
    EXPECT_EQ(port->element, "a.out");
    EXPECT_FALSE(ids.target(at("process")).has_value());
    auto target = ids.target(at("-> b", 3));
    ASSERT_TRUE(target.has_value());
    EXPECT_EQ(target->element, "b");
}

// `view … of shop.buy` names the element `shop` and then a scenario, which is not renamed.
TEST(LanguageFeatures, AScenarioInAViewsPathIsNotARenameTarget)
{
    const std::string text
        = "model {\n  shop = system {\n    buy = scenario\n  }\n}\nview b of shop.buy {\n}\n";
    auto parsed = dsl::parse(text);
    const editor::IdRename ids(parsed);
    auto at
        = [&](std::string_view needle, std::size_t skip = 0) { return text.find(needle) + skip; };
    auto shop = ids.target(at("of shop", 3));
    ASSERT_TRUE(shop.has_value());
    EXPECT_EQ(shop->element, "shop");
    EXPECT_FALSE(ids.target(at("shop.buy {", 6)).has_value());
}

TEST(LanguageFeatures, KnowScenarios)
{
    const std::string text = "model {\n  a = person\n  shop = system {\n    b = container\n    buy "
                             "= scenario \"Buy\" {\n      a -> b \"order\"\n"
                             "      \n    }\n  }\n}\nview v of shop.buy {\n}\nview w of \n";
    auto parsed = dsl::parse(text);
    auto at
        = [&](std::string_view needle, std::size_t skip = 0) { return text.find(needle) + skip; };
    auto has = [](const std::vector<lsp::Completion>& items, std::string_view label) {
        return std::any_of(
            items.begin(), items.end(), [&](const lsp::Completion& c) { return c.label == label; });
    };

    // The outline lists the scenario, and the view says what it draws.
    auto symbols = lsp::document_symbols(parsed);
    auto scenario = std::find_if(
        symbols.begin(), symbols.end(), [](const lsp::Symbol& s) { return s.kind == "scenario"; });
    ASSERT_NE(scenario, symbols.end());
    EXPECT_EQ(scenario->name, "scenario shop.buy");
    auto view = std::find_if(
        symbols.begin(), symbols.end(), [](const lsp::Symbol& s) { return s.name == "view v"; });
    ASSERT_NE(view, symbols.end());
    EXPECT_EQ(view->detail, "of shop.buy");

    // Go to definition and hover on the scenario's name in the view.
    auto def = lsp::definition(text, at("shop.buy {", 6), parsed);
    ASSERT_TRUE(def.has_value());
    EXPECT_EQ(text.substr(def->from, def->to - def->from), "buy");
    auto hover = lsp::hover(text, at("shop.buy {", 6), parsed);
    ASSERT_TRUE(hover.has_value());
    EXPECT_NE(hover->markdown.find("`scenario`"), std::string::npos) << hover->markdown;

    // An element nearer than a scenario of the same name is the element; in `view x of shop.buy`
    // the segment under the cursor is what is found.
    const std::string shadow = "model {\n  shop = system {\n    web = container\n    checkout = "
                               "container\n    web -> checkout\n  }\n"
                               "  checkout = scenario\n}\nview x of shop.buy {\n}\n";
    auto shadowed = dsl::parse(shadow);
    auto in_shop = shadow.find("-> checkout") + 4;
    auto el_hover = lsp::hover(shadow, in_shop, shadowed);
    ASSERT_TRUE(el_hover.has_value());
    EXPECT_EQ(el_hover->markdown.find("`scenario`"), std::string::npos) << el_hover->markdown;
    auto el_def = lsp::definition(shadow, in_shop, shadowed);
    ASSERT_TRUE(el_def.has_value());
    EXPECT_EQ(el_def->from, shadow.find("checkout = container"));
    auto seg_def = lsp::definition(text, at("of shop.buy", 4), parsed);
    ASSERT_TRUE(seg_def.has_value());
    EXPECT_EQ(seg_def->from, text.find("shop = system"));

    // Completions: steps inside the scenario, scenarios after `view … of`, no scenario as a kind's
    // base.
    auto steps = lsp::completions(text, at("\"order\"\n      ", 14), parsed, nullptr);
    EXPECT_TRUE(has(steps, "activate"));
    EXPECT_TRUE(has(steps, "b")); // as the scenario in shop names it
    auto of = lsp::completions(text, at("view w of ", 10), parsed, nullptr);
    EXPECT_TRUE(has(of, "shop.buy"));
    EXPECT_TRUE(has(of, "shop"));
    const std::string kind_text = "kind k = \nmodel {\n}\n";
    auto base = lsp::completions(kind_text, 9, dsl::parse(kind_text), nullptr);
    EXPECT_TRUE(has(base, "container"));
    EXPECT_FALSE(has(base, "scenario"));
}

TEST(Lsp, RouteCompletesElementsAndLineNames)
{
    const std::string text = "model {\n  a = process\n  b = process\n  pay = a -> b\n  a -> "
                             "b\n}\nview v {\n  route \n}\n";
    auto parsed = dsl::parse(text);
    auto items = lsp::completions(text, text.find("route ") + 6, parsed, nullptr);
    auto find = [&](std::string_view label) {
        return std::find_if(
            items.begin(), items.end(), [&](const lsp::Completion& c) { return c.label == label; });
    };
    EXPECT_NE(find("a"), items.end());
    auto pay = find("pay");
    ASSERT_NE(pay, items.end());
    EXPECT_EQ(pay->detail, "line a -> b");
    EXPECT_EQ(find("a->b"), items.end()); // an unnamed line is routed by its ends
}

TEST(Lsp, ConnectorCompletesItsKeywordAndThenItsLine)
{
    const std::string text = "model {\n  a = process\n  b = process\n  pay = a -> b\n}\nview v {\n "
                             " conn\n  connector \"A\" \n}\n";
    auto parsed = dsl::parse(text);
    auto has = [](const std::vector<lsp::Completion>& items, std::string_view label) {
        return std::any_of(
            items.begin(), items.end(), [&](const lsp::Completion& c) { return c.label == label; });
    };
    EXPECT_TRUE(has(lsp::completions(text, text.find("conn\n") + 4, parsed, nullptr), "connector"));
    auto line = lsp::completions(text, text.find("\"A\" ") + 4, parsed, nullptr);
    EXPECT_TRUE(has(line, "pay"));
    EXPECT_TRUE(has(line, "a"));
}

TEST(Lsp, IncludeCompletesTwoStarsAndExcludeDoesNot)
{
    const std::string text = "model {\n  shop = system {\n    web = container\n  }\n}\nview v of "
                             "shop {\n  include \n  exclude \n}\n";
    auto parsed = dsl::parse(text);
    auto has = [](const std::vector<lsp::Completion>& items, std::string_view label) {
        return std::any_of(
            items.begin(), items.end(), [&](const lsp::Completion& c) { return c.label == label; });
    };
    auto include = lsp::completions(text, text.find("include ") + 8, parsed, nullptr);
    EXPECT_TRUE(has(include, "**"));
    EXPECT_TRUE(has(include, "*"));
    auto exclude = lsp::completions(text, text.find("exclude ") + 8, parsed, nullptr);
    EXPECT_FALSE(has(exclude, "**"));
    EXPECT_TRUE(has(exclude, "*"));
}

TEST(Lsp, MemberClausesAndOnComplete)
{
    const std::string text
        = "import \"uml\"\nmodel {\n  ship = task\n  late = event \n  e2 = event on \n"
          "  c = uml:class \"C\" \n    attribute \"x\"\n    \n  s = uml:state \n}\n";
    auto parsed = dsl::parse(text);
    auto has = [](const std::vector<lsp::Completion>& items, std::string_view label) {
        return std::any_of(
            items.begin(), items.end(), [&](const lsp::Completion& c) { return c.label == label; });
    };
    auto clauses = lsp::completions(text, text.find("event \n") + 6, parsed, nullptr);
    EXPECT_TRUE(has(clauses, "on"));
    EXPECT_FALSE(has(clauses, "attribute")); // an unknown kind's compartments are not known
    // A kind's compartments, after its head and on a line under its lines.
    auto head = lsp::completions(text, text.find("\"C\" \n") + 4, parsed, nullptr);
    EXPECT_TRUE(has(head, "attribute"));
    EXPECT_TRUE(has(head, "method"));
    EXPECT_TRUE(has(head, "parameter"));
    auto under = lsp::completions(text, text.find("    \n  s =") + 4, parsed, nullptr);
    EXPECT_TRUE(has(under, "method"));
    auto state = lsp::completions(text, text.find("uml:state \n") + 10, parsed, nullptr);
    EXPECT_TRUE(has(state, "behavior"));
    EXPECT_FALSE(has(state, "attribute"));
    auto hosts = lsp::completions(text, text.find("on \n") + 3, parsed, nullptr);
    EXPECT_TRUE(has(hosts, "ship"));
    EXPECT_FALSE(has(hosts, "attribute"));
}

TEST(Lsp, AKindBodyCompletesCompartment)
{
    const std::string text = "kind k = process {\n  \n}\n";
    auto items = lsp::completions(text, text.find("  \n") + 2, dsl::parse(text), nullptr);
    EXPECT_TRUE(std::any_of(items.begin(), items.end(),
        [](const lsp::Completion& c) { return c.label == "compartment"; }));
}

TEST(Lsp, ACompartmentsBlockCompletesItsOptions)
{
    auto labels = [](const std::string& block) {
        const std::string text = "kind k = process {\n  compartment risk {" + block + "}\n}\n";
        std::vector<std::string> out;
        for (const auto& c : lsp::completions(
                 text, text.find(block + "}") + block.size(), dsl::parse(text), nullptr)) {
            out.push_back(c.label);
        }
        return out;
    };
    EXPECT_EQ(labels(" "), (std::vector<std::string> { "keepEmpty", "placement" }));
    EXPECT_EQ(labels(" keepEmpty "), (std::vector<std::string> { "true", "false" }));
    EXPECT_EQ(labels(" placement "), (std::vector<std::string> { "corner" }));
    EXPECT_EQ(labels(" keepEmpty true "), (std::vector<std::string> { "keepEmpty", "placement" }));
}

TEST(Lsp, OnCompletesOnlyOnAnElementOutsideAString)
{
    const std::string text
        = "model {\n  ship = task\n  e = event \"turn on \n  a -> ship on \n  a -> ship \n}\n";
    auto parsed = dsl::parse(text);
    auto has = [](const std::vector<lsp::Completion>& items, std::string_view label) {
        return std::any_of(
            items.begin(), items.end(), [&](const lsp::Completion& c) { return c.label == label; });
    };
    EXPECT_FALSE(has(lsp::completions(text, text.find("turn on ") + 8, parsed, nullptr), "ship"));
    EXPECT_FALSE(has(lsp::completions(text, text.find("ship on ") + 8, parsed, nullptr), "ship"));
    auto line = lsp::completions(text, text.find("a -> ship \n") + 10, parsed, nullptr);
    EXPECT_TRUE(has(line, "source"));
    EXPECT_TRUE(has(line, "target"));
    EXPECT_FALSE(has(line, "multiplicity"));
    EXPECT_FALSE(has(line, "attribute"));
    EXPECT_FALSE(has(line, "on"));
}

TEST(Lsp, AnEndCompletesItsFacts)
{
    const std::string text
        = "model {\n  a = class\n  b = class\n  a -> b\n    source \"owner\" multiplicity \"1\" \n"
          "    target \n}\n";
    auto parsed = dsl::parse(text);
    auto has = [](const std::vector<lsp::Completion>& items, std::string_view label) {
        return std::any_of(
            items.begin(), items.end(), [&](const lsp::Completion& c) { return c.label == label; });
    };
    auto source = lsp::completions(text, text.find("\"1\" \n") + 4, parsed, nullptr);
    EXPECT_TRUE(has(source, "composite"));
    EXPECT_TRUE(has(source, "not navigable"));
    EXPECT_TRUE(has(source, "target"));
    auto target = lsp::completions(text, text.find("target \n") + 7, parsed, nullptr);
    EXPECT_TRUE(has(target, "multiplicity"));
    EXPECT_TRUE(has(target, "qualifier"));
    EXPECT_FALSE(has(target, "attribute"));
    // After `not`, only what it negates.
    const std::string negated = "model {\n  a = class\n  b = class\n  a -> b source not \n}\n";
    auto after_not
        = lsp::completions(negated, negated.find("not ") + 4, dsl::parse(negated), nullptr);
    ASSERT_EQ(after_not.size(), 1u);
    EXPECT_EQ(after_not[0].label, "navigable");
}

TEST(Lsp, OnCompletesOnItsOwnLineAndAfterALabelWithAnArrow)
{
    const std::string text
        = "model {\n  ship = task\n  e = event \"a\"\n    on \n  f = event \"a -> b\" on \n"
          "  g = event \"a -> b\" \n  h = event \"say \\\"hi\\\"\" on \n}\n";
    auto parsed = dsl::parse(text);
    auto has = [](const std::vector<lsp::Completion>& items, std::string_view label) {
        return std::any_of(
            items.begin(), items.end(), [&](const lsp::Completion& c) { return c.label == label; });
    };
    EXPECT_TRUE(has(lsp::completions(text, text.find("    on \n") + 7, parsed, nullptr), "ship"));
    EXPECT_TRUE(has(lsp::completions(text, text.find("b\" on \n") + 6, parsed, nullptr), "ship"));
    EXPECT_TRUE(
        has(lsp::completions(text, text.find("g = event \"a -> b\" ") + 19, parsed, nullptr),
            "classifier"));
    EXPECT_TRUE(has(lsp::completions(text, text.find("\" on \n}") + 5, parsed, nullptr), "ship"));
}

TEST(Lsp, AFactIsOfferedBeforeInAndNotAfterIt)
{
    const std::string text = "import \"er\"\nmodel {\n  g = container\n  e = er:entity {\n    a = "
                             "er:attribute \"a\" \n"
                             "    b = er:attribute \"b\" in g \n  }\n}\n";
    auto parsed = dsl::parse(text);
    auto has = [](const std::vector<lsp::Completion>& items, std::string_view label) {
        return std::any_of(
            items.begin(), items.end(), [&](const lsp::Completion& c) { return c.label == label; });
    };
    const lsp::LibraryContext libraries { library::resolve_uses(parsed.model.libraries.value_or(
                                                                    std::vector<LibraryUse> { }),
                                              { library::builtin_source() })
                                              .set,
        { } };
    EXPECT_TRUE(has(lsp::completions(text, text.find("\"a\" \n") + 4, parsed, &libraries), "key"));
    EXPECT_FALSE(has(lsp::completions(text, text.find("in g \n") + 5, parsed, &libraries), "key"));
}

TEST(LanguageServer, ReadsTheFactsOfALibraryItWasGivenOnce)
{
    // A library the host loaded: its text facts are facts, and a fact problem is reported once,
    // by lowering, not again by the host's check.
    auto parsed = library::parse_bundle(
        R"({"format":"diadraw-library","formatVersion":1,"name":"flowy","version":"1.0.0","license":"MIT",
          "kinds":{"event":{"base":"ellipse","facts":{"note":{"type":"text"}},"compartments":["detail"]}}})");
    ASSERT_TRUE(parsed);
    std::vector<Json> sent;
    lsp::Server server([&](const Json& m) { sent.push_back(m); },
        lsp::memory_resolver(
            { library::memory_source({ std::make_shared<const Json>(std::move(*parsed)) }) }));
    auto messages = [&] {
        std::vector<std::string> out;
        for (const auto& d : sent.back().get("params")->get("diagnostics")->as_array()) {
            out.push_back(d.get("message")->as_string());
        }
        return out;
    };
    server.handle(message(
        R"({"jsonrpc":"2.0","method":"textDocument/didOpen","params":{"textDocument":{"uri":"untitled:f","version":1,"text":"import \"flowy@^1\"\nmodel {\n  e = flowy:event \"E\" note \"n\" detail \"d\"\n}\n"}}})"));
    EXPECT_EQ(messages(), std::vector<std::string> { });
    server.handle(message(
        R"({"jsonrpc":"2.0","method":"textDocument/didChange","params":{"textDocument":{"uri":"untitled:f","version":2},"contentChanges":[{"text":"import \"flowy@^1\"\nmodel {\n  e = flowy:event \"E\" notr \"n\"\n}\n"}]}})"));
    EXPECT_EQ(messages(),
        (std::vector<std::string> {
            "Kind flowy:event has no fact \"notr\"; did you mean note?; its facts "
            "are note; its compartments are detail" }));
    // Once per open and per change, with the library or after its library import is gone.
    EXPECT_EQ(server.parse_count(), 2U);
    server.handle(message(
        R"({"jsonrpc":"2.0","method":"textDocument/didChange","params":{"textDocument":{"uri":"untitled:f","version":3},"contentChanges":[{"text":"model {\n  e = person\n}\n"}]}})"));
    EXPECT_EQ(server.parse_count(), 3U);
    EXPECT_EQ(messages(), std::vector<std::string> { });
}

namespace {

    /// The server's answer to a completion request at a line and character of a document it opened.
    Json complete_at(lsp::Server& server, std::vector<Json>& sent, const std::string& text,
        int line, int character)
    {
        Json open(Json::Object {
            { "jsonrpc", Json("2.0") }, { "method", Json("textDocument/didOpen") } });
        open.set("params",
            Json(Json::Object { { "textDocument",
                Json(Json::Object { { "uri", Json("untitled:c") }, { "version", Json(1) },
                    { "text", Json(text) } }) } }));
        server.handle(open);
        server.handle(message(
            R"({"jsonrpc":"2.0","id":9,"method":"textDocument/completion","params":{"textDocument":{"uri":"untitled:c"},"position":{"line":)"
            + std::to_string(line) + R"(,"character":)" + std::to_string(character) + "}}}"));
        const Json* result = sent.back().get("result");
        EXPECT_NE(result, nullptr);
        return result ? *result : Json(Json::Array { });
    }

    std::string systems(int count)
    {
        std::string s = "model {\n";
        for (int i = 0; i < count; ++i) {
            s += "  s" + std::to_string(i)
                + " = system {\n    web = container\n    api = container\n    web -> api\n  }\n";
        }
        return s + "  s0.web -> \n}\n";
    }

} // namespace

TEST(LanguageServer, CompletesAnOldSpellingInTheEditor)
{
    std::vector<Json> sent;
    lsp::Server server([&](const Json& m) { sent.push_back(m); });
    const Json items
        = complete_at(server, sent, "import \"uml\"\nmodel {\n  a = uml.cla\n}\n", 2, 13);
    ASSERT_FALSE(items.as_array().empty());
    const Json& first = items.as_array()[0];
    EXPECT_EQ(first.get("label")->as_string(), "uml:class");
    // VS Code matches what is typed (`uml.cla`) against filterText, then writes the colon.
    EXPECT_EQ(first.get("filterText")->as_string(), "uml.class");
    EXPECT_EQ(first.get("textEdit")->get("newText")->as_string(), "uml:class");
    EXPECT_EQ(first.get("textEdit")->get("range")->get("start")->get("character")->as_number(), 6);
    EXPECT_EQ(first.get("textEdit")->get("range")->get("end")->get("character")->as_number(), 13);
}

TEST(LanguageServer, SendsASnippetIndentedForTheEditorToWriteAsItIs)
{
    std::vector<Json> sent;
    lsp::Server server([&](const Json& m) { sent.push_back(m); });
    const Json items = complete_at(server, sent, "import \"c4\"\nmodel {\n  c4:conta\n}\n", 2, 10);
    ASSERT_TRUE(items.is_array());
    const auto& all = items.as_array();
    const auto found = std::ranges::find_if(
        all, [](const Json& i) { return i.get("label")->as_string() == "c4:containers"; });
    ASSERT_NE(found, all.end());
    EXPECT_EQ(found->get("insertTextFormat")->as_number(), 2);
    EXPECT_EQ(found->get("insertTextMode")->as_number(), 1); // asIs: the lines are indented already
    EXPECT_NE(found->get("textEdit")->get("newText")->as_string().find("\n    web = "),
        std::string::npos);
}

// Every item replaces the same word: the server works out its range once, not once per item.
TEST(Cost, LanguageServerCompletionTakesTimeInTheDocumentsLength)
{
    auto seconds = [](int count) {
        std::vector<Json> sent;
        lsp::Server server([&](const Json& m) { sent.push_back(m); });
        const std::string text = systems(count);
        const int line = 5 * count + 1;
        return test::fastest_seconds([&] {
            const Json items = complete_at(server, sent, text, line, 12);
            EXPECT_GE(items.as_array().size(), static_cast<std::size_t>(2 * count));
        });
    };
    const double a = seconds(200), b = seconds(800);
    EXPECT_LT(b, 6 * a + 0.002) << a << " s for 200 systems, " << b << " s for 800";
}

TEST(LanguageServer, SendsTheRangeOnceToAClientThatTakesIt)
{
    std::vector<Json> sent;
    lsp::Server server([&](const Json& m) { sent.push_back(m); });
    server.handle(message(
        R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"capabilities":{"textDocument":{"completion":{"completionList":{"itemDefaults":["editRange"]}}}}}})"));
    const Json list
        = complete_at(server, sent, "import \"uml\"\nmodel {\n  a = uml.cla\n}\n", 2, 13);
    ASSERT_TRUE(list.is_object());
    ASSERT_NE(list.get("itemDefaults"), nullptr);
    const Json* range = list.get("itemDefaults")->get("editRange");
    ASSERT_NE(range, nullptr);
    EXPECT_EQ(range->get("start")->get("character")->as_number(), 6);
    const auto& items = list.get("items")->as_array();
    ASSERT_FALSE(items.empty());
    EXPECT_EQ(items[0].get("label")->as_string(), "uml:class");
    EXPECT_EQ(items[0].get("textEdit"), nullptr);
    EXPECT_EQ(items[0].get("textEditText"), nullptr); // the label is what it writes
    ASSERT_NE(items[0].get("filterText"), nullptr);
    EXPECT_EQ(items[0].get("filterText")->as_string(), "uml.class");
    // An item that writes more than its label says what.
    const Json strings = complete_at(server, sent,
        R"(import "u")"
        "\n",
        0, 9);
    const auto& libraries = strings.get("items")->as_array();
    ASSERT_FALSE(libraries.empty());
    ASSERT_NE(libraries[0].get("textEditText"), nullptr);
    EXPECT_EQ(libraries[0]
                  .get("textEditText")
                  ->as_string()
                  .rfind(libraries[0].get("label")->as_string() + "\"", 0),
        0u);
    EXPECT_EQ(libraries[0].get("textEdit"), nullptr);
}

} // namespace lsp_test

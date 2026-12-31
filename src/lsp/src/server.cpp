// The language server (see server.hpp), a port of packages/language-server/src/server.ts.

#include "diadraw/lsp/server.hpp"

#include <algorithm>
#include <set>

#include "diadraw/base/text.hpp"
#include "diadraw/diadraw.h"
#include "diadraw/dsl/format.hpp"
#include "diadraw/dsl/highlight.hpp"
#include "diadraw/dsl/notation_check.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/library/builtin.hpp"

namespace dd::lsp {

namespace {

    // ── Positions ───────────────────────────────────────────────────────────────────────────────

    /// Byte offset of an LSP position (line, UTF-16 character), clamped to the text.
    std::size_t offset_at(const std::string& text, const Json* position)
    {
        double line = position && position->get("line") ? position->get("line")->as_number() : 0;
        double character
            = position && position->get("character") ? position->get("character")->as_number() : 0;
        std::size_t start = 0;
        for (int l = 0; l < static_cast<int>(line); ++l) {
            auto nl = text.find('\n', start);
            if (nl == std::string::npos) {
                return text.size();
            }
            start = nl + 1;
        }
        auto end = text.find('\n', start);
        std::string_view row = std::string_view(text).substr(
            start, (end == std::string::npos ? text.size() : end) - start);
        if (!row.empty() && row.back() == '\r') {
            row.remove_suffix(1);
        }
        return start + byte_offset(row, static_cast<std::size_t>(std::max(0.0, character)));
    }

    /// A byte offset as the protocol's position: the line, and the UTF-16 units before it on the
    /// line, both from 0.
    Json position_at(const std::string& text, std::size_t offset)
    {
        offset = std::min(offset, text.size());
        std::size_t line = 0, start = 0;
        for (std::size_t i = 0; i < offset; ++i) {
            if (text[i] == '\n') {
                ++line;
                start = i + 1;
            }
        }
        return Json(Json::Object { { "line", Json(line) },
            { "character",
                Json(utf16_length(std::string_view(text).substr(start, offset - start))) } });
    }

    /// A span as the protocol's range.
    Json range_of(const std::string& text, const dsl::Span& span)
    {
        return Json(Json::Object {
            { "start", position_at(text, span.from) }, { "end", position_at(text, span.to) } });
    }

    /// The file a document URI names; nullopt for unsaved documents.
    std::optional<std::string> path_of_uri_impl(const std::string& uri)
    {
        if (uri.rfind("file://", 0) != 0) {
            return std::nullopt;
        }
        std::string path;
        for (std::size_t i = 7; i < uri.size(); ++i) {
            if (uri[i] == '%' && i + 2 < uri.size()) {
                path.push_back(static_cast<char>(std::stoi(uri.substr(i + 1, 2), nullptr, 16)));
                i += 2;
            } else {
                path.push_back(uri[i]);
            }
        }
        return path;
    }

    /// The protocol's number (`SymbolKind`) for a kind of symbol.
    int symbol_kind(const std::string& kind)
    {
        if (kind == "element") {
            return 5; // Class
        }
        if (kind == "view") {
            return 3; // Namespace
        }
        if (kind == "group") {
            return 4; // Package
        }
        if (kind == "scenario") {
            return 12; // Function: steps that happen in order
        }
        return 2; // Module
    }

    /// A symbol with its children as the protocol's `DocumentSymbol`.
    Json symbol_json(const std::string& text, const lsp::Symbol& s)
    {
        Json::Array children;
        for (const auto& c : s.children) {
            children.push_back(symbol_json(text, c));
        }
        return Json(Json::Object { { "name", Json(s.name) }, { "detail", Json(s.detail) },
            { "kind", Json(symbol_kind(s.kind)) }, { "range", range_of(text, s.range) },
            { "selectionRange", range_of(text, s.selection) },
            { "children", Json(std::move(children)) } });
    }

    /// The protocol's number (`CompletionItemKind`) for a kind of item.
    int completion_kind(const std::string& kind)
    {
        if (kind == "keyword") {
            return 14;
        }
        if (kind == "element" || kind == "line") {
            return 18; // Reference
        }
        if (kind == "kind") {
            return 7; // Class
        }
        if (kind == "value") {
            return 12;
        }
        if (kind == "property") {
            return 10;
        }
        return 15; // Snippet
    }

    /// The string, or "" for anything else.
    std::string text_of(const Json* v) { return v && v->is_string() ? v->as_string() : ""; }

} // namespace

std::optional<std::string> path_of_uri(const std::string& uri) { return path_of_uri_impl(uri); }

LibraryResolver memory_resolver(std::vector<library::LibrarySource> extra)
{
    return [extra = std::move(extra)](
               const std::vector<LibraryUse>& uses, const std::optional<std::string>&) {
        std::vector<library::LibrarySource> sources = extra;
        sources.push_back(library::builtin_source());
        return DocumentLibraries { library::resolve_uses(uses, sources),
            complete::builtin_available() };
    };
}

LibraryResolver disk_resolver(std::shared_ptr<const library::DiskLibraries> disk,
    std::vector<library::LibrarySource> extra, std::string fallback_dir)
{
    return
        [disk = std::move(disk), extra = std::move(extra), fallback_dir = std::move(fallback_dir)](
            const std::vector<LibraryUse>& uses, const std::optional<std::string>& path) {
            std::string file = path.value_or(disk->fs().join(fallback_dir, "untitled.draw"));
            DocumentLibraries out { disk->resolve_for_file(uses, file, extra),
                complete::builtin_available() };
            for (const auto& [name, versions] : disk->list_cache(disk->cache_dir())) {
                out.available.push_back({ name, versions[0], std::nullopt });
            }
            if (const Json* index = disk->drawio_index()) {
                if (const Json* sets = index->get("sets"); sets && sets->is_array()) {
                    for (const auto& s : sets->as_array()) {
                        out.available.push_back(
                            { s.get("name")->as_string(), s.get("version")->as_string(),
                                "draw.io " + (s.get("source") ? s.get("source")->as_string() : "")
                                    + " (restricted)" });
                    }
                }
            }
            return out;
        };
}

Server::Server(Send send, LibraryResolver libraries, dsl::ImportReader imports)
    : send_(std::move(send))
    , libraries_(std::move(libraries))
    , imports_(std::move(imports))
{
}

/// Sends the answer to the request `id`.
void Server::respond(const Json& id, Json result)
{
    send_(Json(Json::Object {
        { "jsonrpc", Json("2.0") }, { "id", id }, { "result", std::move(result) } }));
}

/// Sends an error as the answer to the request `id`; `code` is one of JSON-RPC's.
void Server::respond_error(const Json& id, int code, const std::string& message)
{
    send_(Json(Json::Object { { "jsonrpc", Json("2.0") }, { "id", id },
        { "error",
            Json(Json::Object { { "code", Json(code) }, { "message", Json(message) } }) } }));
}

/// Sends the client a message that it does not answer.
void Server::notify(const std::string& method, Json params)
{
    send_(Json(Json::Object {
        { "jsonrpc", Json("2.0") }, { "method", Json(method) }, { "params", std::move(params) } }));
}

/// Libraries resolve per set of library imports.
void Server::update_libraries(Document& doc, const std::string& uri)
{
    update_libraries(doc, uri, doc.parsed.model.libraries);
}

/// Gives the document the libraries it uses, resolved again only when its imports changed.
void Server::update_libraries(
    Document& doc, const std::string& uri, const std::optional<std::vector<LibraryUse>>& used)
{
    std::string key = library_uses_key(used);
    if (doc.libraries && key == doc.library_key) {
        return;
    }
    auto& found = doc.by_uses[key];
    if (!found) {
        auto resolved = libraries_(used.value_or(std::vector<LibraryUse> { }), path_of_uri(uri));
        Libraries made { LibraryContext {
                             std::move(resolved.resolution.set), std::move(resolved.available) },
            std::move(resolved.resolution.unresolved), std::nullopt };
        made.options
            = library::parse_options(std::make_shared<const library::LibrarySet>(made.context.set));
        found = std::make_shared<const Libraries>(std::move(made));
    }
    doc.libraries = found;
    doc.library_key = std::move(key);
}

void Server::parse(Document& doc, const std::string& uri)
{
    ++parses_;
    // The libraries are resolved (or reused, when the library imports are ones already seen) while
    // the text is parsed, once those lines are read: one parse per edit. An imported file asks for
    // its own lines before the text asks for all of them, so the text's are the last asked.
    bool asked = false;
    std::set<std::string, std::less<>> used;
    dsl::ParseOptions base; // its imports are read from its folder; an unsaved one's are errors
    base.file = path_of_uri(uri).value_or("");
    base.imports = imports_;
    doc.parsed = dsl::parse(
        doc.text,
        [&](const std::vector<LibraryUse>& uses) {
            asked = true;
            update_libraries(doc, uri, uses);
            used.insert(doc.library_key);
            return doc.libraries->options;
        },
        base);
    if (!asked) {
        update_libraries(doc, uri, std::nullopt);
    }
    used.insert(doc.library_key);
    std::erase_if(doc.by_uses, [&](const auto& entry) { return !used.contains(entry.first); });
}

/// Sends the client everything wrong in the document: the parser's diagnostics, and what checking
/// it against its libraries finds.
void Server::publish(const std::string& uri, Document& doc)
{
    update_libraries(doc, uri);
    const auto& result = doc.parsed;
    Json::Array diagnostics;
    auto diagnostic = [&](const dsl::Span& span, int severity, const std::string& message) {
        diagnostics.emplace_back(
            Json::Object { { "range", range_of(doc.text, span) }, { "severity", Json(severity) },
                { "message", Json(message) }, { "source", Json("diadraw") } });
    };
    for (const auto& d : result.diagnostics) {
        diagnostic(d.span, d.severity == dsl::Severity::Error ? 1 : 2, d.message);
    }
    if (check_notation_) {
        for (const auto& d : dsl::notation_warnings(result, doc.text)) {
            diagnostic(d.span, 2, d.message);
        }
    }
    for (const auto& u : result.model.libraries.value_or(std::vector<LibraryUse> { })) {
        auto span = result.source_map.libraries.find(u.alias);
        if (span == result.source_map.libraries.end()) {
            continue;
        }
        for (const auto& un : doc.libraries->unresolved) {
            if (un.message.find(u.name) != std::string::npos) {
                diagnostic(span->second, 2, un.message);
                break;
            }
        }
    }
    for (const auto& u :
        library::LibraryCheck(result.model, doc.libraries->context.set).unknown_references()) {
        if (dsl::reported_by_parse(result, u)) {
            continue; // a built-in library's kind, said above
        }
        // At the selector, the arrow, the kind or the `shape` written: as the host places its
        // errors.
        if (auto at = dsl::reference_span(result, u)) {
            diagnostic(*at, u.error ? 1 : 2, u.message());
        }
    }
    // Facts of the kinds of libraries on disk, when the text was not read with them (lowering
    // checks the built-in libraries' itself, and those it was given).
    const auto fact_problems = doc.libraries->options
        ? std::vector<library::FactProblem> { }
        : library::LibraryCheck(result.model, doc.libraries->context.set).fact_problems();
    const NameSet in_use = fact_problems.empty() ? NameSet { } : result.model.kinds_in_use();
    for (const auto& problem : fact_problems) {
        if (auto at = dsl::fact_clause_span(
                result, problem.owner, problem.relationship, problem.fact, problem.value)) {
            auto [severity, message]
                = dsl::fact_problem_message(doc.text, result, *at, problem, &in_use);
            diagnostic(*at, severity == dsl::Severity::Error ? 1 : 2, message);
        }
    }
    // Library themes the document picks or extends.
    auto check_theme
        = [&](const std::optional<std::string>& ref, const std::optional<dsl::Span>& at) {
              if (!ref || !at) {
                  return;
              }
              if (auto problem = doc.libraries->context.set.theme_problem(*ref)) {
                  diagnostic(*at, 2, *problem);
              }
          };
    check_theme(result.model.theme, result.source_map.theme);
    for (const auto& v : result.model.views) {
        auto src = result.source_map.views.find(v.id);
        if (src == result.source_map.views.end()) {
            continue;
        }
        check_theme(v.theme, src->second.theme);
        if (v.notation && src->second.notation) {
            if (auto problem = doc.libraries->context.set.notation_problem(*v.notation)) {
                diagnostic(*src->second.notation, 2, *problem);
            }
        }
    }
    for (std::size_t i = 0; i < result.model.themes.size() && i < result.source_map.themes.size();
        ++i) {
        if (!result.model.themes[i].imported_from) {
            check_theme(result.model.themes[i].base, result.source_map.themes[i].name);
        }
    }
    notify("textDocument/publishDiagnostics",
        Json(Json::Object { { "uri", Json(uri) }, { "version", Json(doc.version) },
            { "diagnostics", Json(std::move(diagnostics)) } }));
}

bool Server::read_check_notation(const Json* options)
{
    const Json* on = options && options->is_object() ? options->get("checkNotation") : nullptr;
    if (!on || !on->is_bool() || on->as_bool() == check_notation_) {
        return false;
    }
    check_notation_ = on->as_bool();
    return true;
}

void Server::handle(const Json& msg)
{
    const Json* message = &msg;
    const Json* id = message->get("id");
    std::string method = text_of(message->get("method"));
    const Json* params = message->get("params");
    auto doc_of = [&](const Json* p) -> std::pair<std::string, Document*> {
        const Json* td = p ? p->get("textDocument") : nullptr;
        std::string uri = text_of(td ? td->get("uri") : nullptr);
        auto it = documents_.find(uri);
        return { uri, it == documents_.end() ? nullptr : &it->second };
    };

    if (method == "initialize") {
        // textDocument.completion.completionList.itemDefaults, which lists `editRange` when the
        // client takes one range for every item.
        const Json* defaults = params;
        for (const char* key :
            { "capabilities", "textDocument", "completion", "completionList", "itemDefaults" }) {
            defaults = defaults && defaults->is_object() ? defaults->get(key) : nullptr;
        }
        read_check_notation(params ? params->get("initializationOptions") : nullptr);
        completion_edit_range_ = defaults && defaults->is_array()
            && std::ranges::any_of(defaults->as_array(),
                [](const Json& d) { return d.is_string() && d.as_string() == "editRange"; });
        respond(*id,
            Json(Json::Object {
                { "capabilities",
                    Json(Json::Object { { "textDocumentSync", Json(2) },
                        { "documentSymbolProvider", Json(true) },
                        { "foldingRangeProvider", Json(true) },
                        { "definitionProvider", Json(true) }, { "hoverProvider", Json(true) },
                        { "documentFormattingProvider", Json(true) },
                        { "renameProvider",
                            Json(Json::Object { { "prepareProvider", Json(true) } }) },
                        { "completionProvider",
                            Json(Json::Object { { "triggerCharacters",
                                Json(Json::Array { Json("."), Json(":"), Json(" "), Json("="),
                                    Json("["), Json("\"") }) } }) } }) },
                { "serverInfo",
                    Json(Json::Object { { "name", Json("diadraw-language-server") },
                        { "version", Json(dd_version()) } }) } }));
    } else if (method == "shutdown") {
        shutdown_ = true;
        respond(*id, Json());
    } else if (method == "exit") {
        exit_code_ = shutdown_ ? 0 : 1;
    } else if (method == "textDocument/didOpen") {
        const Json* td = params->get("textDocument");
        std::string uri = text_of(td->get("uri"));
        Document doc;
        doc.text = text_of(td->get("text"));
        doc.version = td->get("version") ? static_cast<int>(td->get("version")->as_number()) : 0;
        parse(doc, uri);
        publish(uri, documents_[uri] = std::move(doc));
    } else if (method == "textDocument/didChange") {
        auto [uri, doc] = doc_of(params);
        if (!doc) {
            return;
        }
        if (const Json* changes = params->get("contentChanges"); changes && changes->is_array()) {
            for (const auto& change : changes->as_array()) {
                std::string text = text_of(change.get("text"));
                if (const Json* range = change.get("range")) {
                    std::size_t from = offset_at(doc->text, range->get("start"));
                    std::size_t to = offset_at(doc->text, range->get("end"));
                    doc->text.replace(from, std::max(from, to) - from, text);
                } else {
                    doc->text = text;
                }
            }
        }
        if (const Json* v = params->get("textDocument")->get("version")) {
            doc->version = static_cast<int>(v->as_number());
        }
        parse(*doc, uri);
        publish(uri, *doc);
    } else if (method == "workspace/didChangeConfiguration") {
        // `{ settings: { diadraw: { checkNotation } } }`, as VS Code sends its `diadraw` section.
        const Json* settings = params ? params->get("settings") : nullptr;
        const Json* section
            = settings && settings->is_object() ? settings->get("diadraw") : nullptr;
        if (read_check_notation(section)) {
            for (auto& [uri, doc] : documents_) {
                publish(uri, doc);
            }
        }
    } else if (method == "textDocument/didClose") {
        auto [uri, doc] = doc_of(params);
        documents_.erase(uri);
        notify("textDocument/publishDiagnostics",
            Json(Json::Object { { "uri", Json(uri) }, { "diagnostics", Json::array() } }));
    } else if (method == "textDocument/documentSymbol") {
        auto [uri, doc] = doc_of(params);
        Json::Array out;
        if (doc) {
            for (const auto& s : lsp::document_symbols(doc->parsed)) {
                out.push_back(symbol_json(doc->text, s));
            }
        }
        respond(*id, Json(std::move(out)));
    } else if (method == "textDocument/foldingRange") {
        // The `{` … `}` blocks; the `}` line stays visible, as in the shells and the web app.
        auto [uri, doc] = doc_of(params);
        Json::Array out;
        if (doc) {
            for (const auto& f : dsl::fold_ranges(doc->text)) {
                out.push_back(
                    Json(Json::Object { { "startLine", Json(static_cast<double>(f.start_line)) },
                        { "endLine", Json(static_cast<double>(f.end_line)) } }));
            }
        }
        respond(*id, Json(std::move(out)));
    } else if (method == "textDocument/definition") {
        auto [uri, doc] = doc_of(params);
        std::optional<dsl::Span> span;
        if (doc) {
            span = lsp::definition(
                doc->text, offset_at(doc->text, params->get("position")), doc->parsed);
        }
        respond(*id,
            span ? Json(Json::Object {
                       { "uri", Json(uri) }, { "range", range_of(doc->text, *span) } })
                 : Json());
    } else if (method == "textDocument/hover") {
        auto [uri, doc] = doc_of(params);
        std::optional<lsp::Hover> h;
        if (doc) {
            h = lsp::hover(doc->text, offset_at(doc->text, params->get("position")), doc->parsed);
        }
        respond(*id,
            h ? Json(Json::Object { { "contents",
                                        Json(Json::Object { { "kind", Json("markdown") },
                                            { "value", Json(h->markdown) } }) },
                    { "range", range_of(doc->text, h->span) } })
              : Json());
    } else if (method == "textDocument/prepareRename") {
        auto [uri, doc] = doc_of(params);
        std::optional<editor::RenameTarget> target;
        if (doc) {
            target = editor::IdRename(doc->parsed)
                         .target(offset_at(doc->text, params->get("position")));
        }
        if (!target) {
            respond_error(*id, -32803, "Only an element's or a named line's name can be renamed");
            return;
        }
        respond(*id,
            Json(Json::Object { { "range", range_of(doc->text, target->span) },
                { "placeholder",
                    Json(doc->text.substr(
                        target->span.from, target->span.to - target->span.from)) } }));
    } else if (method == "textDocument/rename") {
        auto [uri, doc] = doc_of(params);
        std::optional<editor::RenameTarget> target;
        if (doc) {
            target = editor::IdRename(doc->parsed)
                         .target(offset_at(doc->text, params->get("position")));
        }
        if (!target) {
            respond_error(*id, -32803, "Only an element's or a named line's name can be renamed");
            return;
        }
        std::vector<dsl::TextEdit> changes;
        if (target->relationship) {
            auto renamed = editor::rename_line(
                doc->text, doc->parsed, *target->relationship, text_of(params->get("newName")));
            if (!renamed) {
                respond_error(*id, -32803, renamed.error().message);
                return;
            }
            if (*renamed) {
                changes = std::move((*renamed)->edits);
            }
        } else {
            auto renamed = editor::rename_element(
                doc->text, doc->parsed, target->element, text_of(params->get("newName")));
            if (!renamed) {
                respond_error(*id, -32803, renamed.error().message);
                return;
            }
            if (*renamed) {
                changes = std::move((*renamed)->update.edits);
            }
        }
        Json::Array edits;
        for (const auto& e : changes) {
            edits.emplace_back(Json::Object { { "range", range_of(doc->text, { e.from, e.to }) },
                { "newText", Json(e.insert) } });
        }
        respond(*id,
            Json(Json::Object {
                { "changes", Json(Json::Object { { uri, Json(std::move(edits)) } }) } }));
    } else if (method == "textDocument/formatting") {
        // Format Document with the editor's indentation (its tab size), as one edit over the whole
        // text; none when it is formatted already.
        auto [uri, doc] = doc_of(params);
        Json::Array edits;
        if (doc) {
            const Json* options = params->get("options");
            const Json* tab_size = options ? options->get("tabSize") : nullptr;
            int indent = dsl::kDefaultIndentSize;
            // Clamped as a double first: a huge or NaN size would not convert to int.
            if (double size = tab_size && tab_size->is_number() ? tab_size->as_number() : 0;
                size >= dsl::kMinIndentSize) {
                indent = static_cast<int>(std::min(size, static_cast<double>(dsl::kMaxIndentSize)));
            }
            std::string formatted = dsl::format_source(doc->text, dsl::FormatOptions { indent });
            if (formatted != doc->text) {
                edits.emplace_back(Json::Object {
                    { "range",
                        range_of(doc->text, { 0, static_cast<std::uint32_t>(doc->text.size()) }) },
                    { "newText", Json(std::move(formatted)) } });
            }
        }
        respond(*id, Json(std::move(edits)));
    } else if (method == "textDocument/completion") {
        auto [uri, doc] = doc_of(params);
        Json::Array items;
        Json range;
        if (doc) {
            update_libraries(*doc, uri);
            auto found = lsp::completions(doc->text, offset_at(doc->text, params->get("position")),
                doc->parsed, &doc->libraries->context);
            // Every item replaces the same word: its range is worked out once, since range_of reads
            // the text up to it.
            if (!found.empty()) {
                range = range_of(doc->text, found.front().replace);
            }
            items.reserve(found.size());
            for (auto& c : found) {
                Json item(Json::Object {
                    { "label", Json(c.label) }, { "kind", Json(completion_kind(c.kind)) } });
                if (c.detail) {
                    item.set("detail", Json(std::move(*c.detail)));
                }
                // The engine's order: VS Code keeps it for an empty word and breaks its own ties by
                // it once one is typed. sortText sorts as text, so it is padded.
                std::string sort = std::to_string(items.size());
                item.set("sortText",
                    Json(std::string(6 - std::min<std::size_t>(sort.size(), 6), '0') + sort));
                // VS Code filters on the text the item replaces, up to the cursor: an old spelling
                // typed
                // (`uml.cl`) matches the label in that spelling.
                if (c.filter_text) {
                    item.set("filterText", Json(std::move(*c.filter_text)));
                }
                if (completion_edit_range_) {
                    if (c.insert_text) {
                        item.set("textEditText", Json(std::move(*c.insert_text)));
                    }
                } else {
                    item.set("textEdit",
                        Json(Json::Object { { "range", range },
                            { "newText",
                                Json(c.insert_text ? std::move(*c.insert_text) : c.label) } }));
                }
                if (c.kind == "snippet") {
                    item.set("insertTextFormat", Json(2));
                    // Its lines come indented as the line it is written on: the editor adds
                    // nothing.
                    item.set("insertTextMode", Json(1));
                }
                items.push_back(std::move(item));
            }
        }
        if (completion_edit_range_ && !items.empty()) {
            Json list(Json::Object { { "isIncomplete", Json(false) },
                { "itemDefaults", Json(Json::Object { { "editRange", std::move(range) } }) } });
            list.set("items", Json(std::move(items)));
            respond(*id, std::move(list));
        } else {
            respond(*id, Json(std::move(items)));
        }
    } else if (id) {
        respond_error(*id, -32601, "Method not found: " + method);
    }
}

} // namespace dd::lsp

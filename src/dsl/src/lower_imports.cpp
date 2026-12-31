// The lowering of a text (lowering.hpp), phase by phase. Imports: `import "path"` reads another
// file, lowers it, and adds what it declares to this model; and the paths it is read by.

#include "lowering.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dd::dsl {

namespace lowering {

    /// `path` as this file writes it, for a message.
    std::string Lowering::shown(std::string_view path) const
    {
        return relative_import_path(options_.file, path);
    }

    /// Why `written` cannot name an imported file, or nothing when it can.
    std::optional<std::string> Lowering::import_problem(std::string_view written)
    {
        // Never empty: an empty string names no file (names_file), so it is a library's.
        const bool drive = written.size() >= 2 && written[1] == ':'
            && std::isalpha(static_cast<unsigned char>(written[0]));
        if (written.front() == '/' || written.front() == '\\' || drive
            || written.find("://") != std::string_view::npos) {
            return "An import names a file by its path from this one, such as \"people.draw\" "
                   "or \"../shared/people.draw\"";
        }
        if (written.find('\\') != std::string_view::npos) {
            std::string fixed(written);
            std::replace(fixed.begin(), fixed.end(), '\\', '/');
            return "Write / between the folders of an import, as in \"" + fixed
                + "\", so the file opens everywhere";
        }
        return std::nullopt;
    }

    /// Marks what a file declares itself with its path, once, so that merging shares its items.
    /// (An item is replaced by `set`, which may not happen while the map is walked: hence the
    /// keys.)
    void Lowering::mark_imported(Model& m, const std::string& path)
    {
        auto mark = [&](auto& items) {
            for (const auto& key : items.keys()) {
                if (const auto* item = items.find(key); item && !item->imported_from) {
                    auto marked = *item;
                    marked.imported_from = path;
                    items.set(key, std::move(marked));
                }
            }
        };
        mark(m.elements);
        mark(m.relationships);
        mark(m.scenarios);
    }

    /// The file at `path` as an earlier parse lowered it (ParseOptions::import_cache), or
    /// nullptr.
    std::shared_ptr<const ParseResult> Lowering::kept_import(const std::string& path) const
    {
        if (!options_.import_cache) {
            return nullptr;
        }
        auto it = options_.import_cache->parsed.find(path);
        return it == options_.import_cache->parsed.end() ? nullptr : it->second;
    }

    /// `import "people.draw"`: reads the file, lowers it, and adds what it declares to this
    /// model.
    void Lowering::import_decl(const Node& node)
    {
        const Node* spec = node.child(NodeType::String);
        if (!spec) {
            return;
        }
        const std::string written = unquote(text(*spec));
        result_.source_map.imports.push_back(span(node));
        model().imports.push_back(written);
        const Span at = span(*spec);
        if (const Node* alias = node.child(NodeType::Name)) {
            report(Severity::Error, span(*alias),
                "A file's names are used as they are written there: remove as "
                    + std::string(text(*alias)));
        }
        if (auto why = import_problem(written)) {
            report(Severity::Error, at, std::move(*why));
            return;
        }
        if (!options_.imports) {
            report(Severity::Error, at, "Imports cannot be read here");
            return;
        }
        if (options_.file.empty()) {
            report(Severity::Error, at,
                "Save this file first: an import is read from the folder the file is in");
            return;
        }
        if (!imports_) {
            imports_ = std::make_shared<ImportContext>();
            imports_->reading.push_back(import_path("", options_.file));
        }
        std::string path = import_path(options_.file, written);
        if (!imported_here_.insert(path).second) {
            report(Severity::Warning, at,
                "\"" + written + "\" is imported above already; remove this one");
            return;
        }
        if (auto cycle = std::ranges::find(imports_->reading, path);
            cycle != imports_->reading.end()) {
            std::string chain;
            for (auto it = cycle; it != imports_->reading.end(); ++it) {
                chain += shown(*it) + " → ";
            }
            report(Severity::Error, at,
                "This import comes back to the file that imports it: " + chain + shown(path));
            unread_ = true;
            return;
        }
        if (merged_.contains(path)) {
            return; // through another import already
        }
        std::shared_ptr<const ParseResult> parsed;
        if (auto found = imports_->read.find(path); found != imports_->read.end()) {
            parsed = found->second;
            if (imports_->incomplete.contains(path)) {
                unread_ = true;
            }
        } else if (auto kept = kept_import(path)) {
            parsed = std::move(kept);
            imports_->read.emplace(path, parsed);
        } else {
            std::optional<std::string> source = options_.imports(path);
            if (!source) {
                report(Severity::Error, at, "Cannot read \"" + written + "\" (" + path + ")");
                unread_ = true;
                return;
            }
            ParseOptions options = options_;
            options.file = path;
            options.keep_operations = false; // nothing reads an imported file's
            Lowering lowering(*source, options);
            lowering.options_for_ = options_for_;
            lowering.imports_ = imports_;
            imports_->reading.push_back(path);
            ParseResult result = lowering.run();
            // A cache holding what holds it would never be freed.
            result.options.import_cache.reset();
            mark_imported(result.model, path);
            parsed = std::make_shared<const ParseResult>(std::move(result));
            imports_->reading.pop_back();
            imports_->read.emplace(path, parsed);
            // One that could not read all of its own imports is read again, once they may be
            // there.
            if (lowering.unread_) {
                unread_ = true;
                imports_->incomplete.insert(path);
            } else if (options_.keep_imports) {
                options_.keep_imports->parsed.emplace(path, parsed);
            }
        }
        // Its errors here, by its name, line and column; its warnings show when it is opened.
        for (const auto& d : parsed->diagnostics) {
            if (d.severity == Severity::Error) {
                report(Severity::Error, at,
                    shown(path) + ":" + std::to_string(d.line) + ":" + std::to_string(d.column)
                        + ": " + d.message);
            }
        }
        merge_import(*parsed, path, at);
    }

    /// Adds what an imported file declares, and what its own imports brought, to this model:
    /// each item marked with the file it is written in. A file already merged through another
    /// import is left out, as is anything this model has under the same name (an error).
    void Lowering::merge_import(const ParseResult& parsed, const std::string& path, Span at)
    {
        const Model& from = parsed.model;
        auto file_of = [&](const std::optional<std::string>& imported_from) -> const std::string& {
            return imported_from ? *imported_from : path;
        };
        // The files this import brings that this model has not got yet.
        std::set<std::string, std::less<>> fresh;
        if (!merged_.contains(path)) {
            fresh.insert(path);
        }
        for (const auto& f : parsed.imported_files) {
            if (!merged_.contains(f)) {
                fresh.insert(f);
            }
        }
        auto brings = [&](const std::optional<std::string>& imported_from) {
            return fresh.contains(file_of(imported_from));
        };
        // Two imports' items of one name: of one sort, or of two that share the name space.
        auto clash_with = [&](std::string_view what, std::string_view name, const Taken& had,
                              const std::string& other) {
            if (had.what != what) {
                report(Severity::Error, at,
                    "\"" + std::string(name) + "\" is " + std::string(a_what(had.what)) + " in "
                        + shown(*had.file) + " and " + std::string(a_what(what)) + " in "
                        + shown(other) + "; give one of them another name");
                return;
            }
            report(Severity::Error, at,
                std::string(what) + " \"" + std::string(name) + "\" is declared in both "
                    + shown(*had.file) + " and " + shown(other)
                    + "; give one of them another name");
        };
        auto clash = [&](std::string_view what, std::string_view name, const std::string& one,
                         const std::string& other) {
            report(Severity::Error, at,
                std::string(what) + " \"" + std::string(name) + "\" is declared in both "
                    + shown(one) + " and " + shown(other) + "; give one of them another name");
        };

        if (from.libraries) {
            for (const auto& use : *from.libraries) {
                if (!brings(use.imported_from)) {
                    continue;
                }
                if (!model().libraries) {
                    model().libraries.emplace();
                }
                auto same = std::ranges::find(*model().libraries, use.alias, &LibraryUse::alias);
                if (same == model().libraries->end()) {
                    LibraryUse added = use;
                    added.imported_from = file_of(use.imported_from);
                    model().libraries->push_back(std::move(added));
                } else if (same->name == use.name && same->range != use.range) {
                    report(Severity::Warning, at,
                        shown(file_of(use.imported_from)) + " imports \"" + use.spec() + "\", and "
                            + (same->imported_from ? shown(*same->imported_from)
                                                   : std::string("this file"))
                            + " \"" + same->spec()
                            + "\", which is the one read; write one range in both");
                } else if (same->name != use.name) {
                    report(Severity::Error, at,
                        shown(file_of(use.imported_from)) + " uses \"" + use.alias
                            + "\" for the library \"" + use.name + "\", and "
                            + (same->imported_from ? shown(*same->imported_from)
                                                   : std::string("this file"))
                            + " for \"" + same->name + "\": give one of them another alias");
                }
            }
        }
        for (const auto& kind : from.kinds) {
            if (!brings(kind.imported_from)) {
                continue;
            }
            if (const KindDef* had = find_kind(model().kinds, kind.name)) {
                clash("Kind", kind.name, had->imported_from.value_or(options_.file),
                    file_of(kind.imported_from));
                continue;
            }
            KindDef added = kind;
            added.imported_from = file_of(kind.imported_from);
            model().kinds.push_back(std::move(added));
            result_.source_map.kinds.push_back(KindSource { });
        }
        for (const auto& theme : from.themes) {
            if (!brings(theme.imported_from)) {
                continue;
            }
            if (auto had = std::ranges::find(model().themes, theme.name, &ThemeDef::name);
                had != model().themes.end()) {
                clash("Theme", theme.name, had->imported_from.value_or(options_.file),
                    file_of(theme.imported_from));
                continue;
            }
            ThemeDef added = theme;
            added.imported_from = file_of(theme.imported_from);
            model().themes.push_back(std::move(added));
            result_.source_map.themes.push_back(ThemeSource { });
        }
        for (const auto& rule : from.styles) {
            if (!brings(rule.imported_from)) {
                continue;
            }
            StyleRule added = rule;
            added.imported_from = file_of(rule.imported_from);
            model().styles.push_back(std::move(added));
            result_.source_map.styles.push_back(StyleSource { });
        }
        // A group of the same label in two files is two boundaries, as two in one file are: the
        // one that comes second is `Backend#2`, and its elements go with it.
        std::map<std::string, std::string, std::less<>> group_ids;
        auto group_id = [&](const std::optional<GroupId>& id) -> std::optional<GroupId> {
            if (!id) {
                return id;
            }
            auto it = group_ids.find(*id);
            return it == group_ids.end() ? id : std::optional<GroupId>(it->second);
        };
        for (const auto& group : from.groups) {
            if (!brings(group.imported_from)) {
                continue;
            }
            Group added = group;
            added.imported_from = file_of(group.imported_from);
            added.parent = group_id(group.parent);
            // Numbered from its parent's id, or from its id without a number (a label that ends in
            // `#1` loses it too: the id stays unique, though it differs from group_decl's).
            std::string base = group.id;
            if (auto hash = base.rfind('#'); hash != std::string::npos && hash + 1 < base.size()
                && std::all_of(base.begin() + static_cast<std::ptrdiff_t>(hash) + 1, base.end(),
                    [](char c) { return c >= '0' && c <= '9'; })) {
                base.resize(hash);
            }
            if (added.parent != group.parent) {
                base = *added.parent + "/" + group.name;
            }
            added.id = added.parent != group.parent ? base : group.id;
            for (int n = 2; model().groups.contains(added.id); ++n) {
                added.id = base + "#" + std::to_string(n);
            }
            if (added.id != group.id) {
                group_ids.emplace(group.id, added.id);
            }
            std::string id = added.id; // before the move: the arguments are read in any order
            model().groups.set(std::move(id), std::move(added));
        }
        // Elements not merged: their children are not either.
        std::set<std::string, std::less<>> left_out;
        for (const auto& e : from.elements) {
            if (!brings(e.imported_from)) {
                continue;
            }
            if (e.parent && left_out.contains(*e.parent)) {
                left_out.insert(e.id);
                continue;
            }
            if (auto had = imported_name(e.id)) {
                clash_with("Element", e.id, *had, file_of(e.imported_from));
                left_out.insert(e.id);
                continue;
            }
            // Shared with the file's model, which mark_imported marked, unless its group got a
            // new id.
            if (auto group = group_id(e.group); group == e.group) {
                model().elements.set(e.id, from.elements.get(e.id));
            } else {
                Element added = e;
                added.group = std::move(group);
                std::string id = added.id; // before the move: the arguments are read in any order
                model().elements.set(std::move(id), std::move(added));
            }
        }
        for (const auto& r : from.relationships) {
            if (!brings(r.imported_from)) {
                continue;
            }
            if (left_out.contains(r.source.element) || left_out.contains(r.target.element)) {
                continue;
            }
            if (auto had = is_name(r.id) ? imported_name(r.id) : std::nullopt) {
                clash_with("Line", r.id, *had, file_of(r.imported_from));
                continue;
            }
            if (model().relationships.contains(r.id)) {
                // Two unnamed lines of one id: numbered, as two in one file are (`a->b#2`).
                Relationship added = r;
                const std::string base = r.id.substr(0, r.id.rfind('#'));
                for (int n = 2; model().relationships.contains(added.id); ++n) {
                    added.id = base + "#" + std::to_string(n);
                }
                std::string id = added.id; // before the move: the arguments are read in any order
                model().relationships.set(std::move(id), std::move(added));
                continue;
            }
            model().relationships.set(r.id, from.relationships.get(r.id));
        }
        for (const auto& sc : from.scenarios) {
            if (!brings(sc.imported_from)) {
                continue;
            }
            if (auto had = imported_name(sc.id)) {
                clash_with("Scenario", sc.id, *had, file_of(sc.imported_from));
                continue;
            }
            scenario_ids_.insert(sc.id);
            model().scenarios.set(sc.id, from.scenarios.get(sc.id));
        }
        for (const auto& f : fresh) {
            merged_.insert(f);
            import_at_.emplace(f, at);
            result_.imported_files.push_back(f);
        }
    }

    /// What an imported file declares under this id, or nothing.
    std::optional<Lowering::Taken> Lowering::imported_name(std::string_view id) const
    {
        if (merged_.empty()) {
            return std::nullopt;
        }
        if (const Element* e = result_.model.elements.find(id); e && e->imported_from) {
            return Taken { "Element", &*e->imported_from };
        }
        if (const Scenario* sc = result_.model.scenarios.find(id); sc && sc->imported_from) {
            return Taken { "Scenario", &*sc->imported_from };
        }
        if (const Relationship* r = result_.model.relationships.find(id);
            r && r->imported_from && is_name(id)) {
            return Taken { "Line", &*r->imported_from };
        }
        return std::nullopt;
    }

    /// The word with its article, for a message.
    std::string_view Lowering::a_what(std::string_view what)
    {
        return what == "Element" ? "an element" : what == "Scenario" ? "a scenario" : "a line";
    }

    /// The message for `what` declared here under a name an import brought already.
    std::string Lowering::declared_in_import(
        std::string_view what, std::string_view name, const Lowering::Taken& had) const
    {
        if (what == had.what) {
            return declared_in_import(what, name, *had.file);
        }
        return std::string(what) + " \"" + std::string(name) + "\" has the name of "
            + std::string(a_what(had.what)) + " in " + shown(*had.file)
            + "; give this one another name";
    }

    /// The message for a declaration of a name an import brought already.
    std::string Lowering::declared_in_import(
        std::string_view what, std::string_view name, const std::string& file) const
    {
        return std::string(what) + " \"" + std::string(name) + "\" is declared in " + shown(file)
            + " already; give this one another name";
    }

} // namespace lowering

namespace {

    /// A path split at slashes and backslashes: its root (`/`, `C:/` or empty for a relative path)
    /// and its parts, a single dot left out and a double one taken back where a part before it can
    /// be.
    struct SplitPath {
        std::string root;
        std::vector<std::string> parts;
    };

    /// Adds the parts of `text` to a path. Empty parts and single dots add nothing. Two dots take
    /// back the part before them; with none before, they are dropped after a root and kept in a
    /// relative path.
    void add_parts(SplitPath& path, std::string_view text)
    {
        std::size_t start = 0;
        while (start <= text.size()) {
            std::size_t end = text.find_first_of("/\\", start);
            if (end == std::string_view::npos) {
                end = text.size();
            }
            std::string_view part = text.substr(start, end - start);
            if (part == "..") {
                if (!path.parts.empty() && path.parts.back() != "..") {
                    path.parts.pop_back();
                } else if (path.root.empty()) {
                    path.parts.emplace_back(part); // above the root is the root
                }
            } else if (!part.empty() && part != ".") {
                path.parts.emplace_back(part);
            }
            start = end + 1;
        }
    }

    /// Whether `c` separates parts of a path, on any system.
    bool is_separator(char c) { return c == '/' || c == '\\'; }

    /// Splits a path into its root, such as `/`, `C:/` or a share, and its parts.
    SplitPath split_path(std::string_view text)
    {
        SplitPath out;
        // A drive written after a slash, as a file: URI's path has it on Windows: /C:/Users/…
        if (text.size() >= 3 && is_separator(text[0]) && text[2] == ':'
            && std::isalpha(static_cast<unsigned char>(text[1]))) {
            text.remove_prefix(1);
        }
        // A share: //server/share/… (or with backslashes), whose server and share are its root.
        if (text.size() >= 2 && is_separator(text[0]) && is_separator(text[1])) {
            SplitPath share;
            add_parts(share, text.substr(2));
            out.root = "//";
            for (std::size_t i = 0; i < share.parts.size() && i < 2; ++i) {
                out.root += share.parts[i] + "/";
            }
            if (share.parts.size() > 2) {
                out.parts.assign(share.parts.begin() + 2, share.parts.end());
            }
            return out;
        }
        if (text.size() >= 2 && text[1] == ':'
            && std::isalpha(static_cast<unsigned char>(text[0]))) {
            out.root = std::string(text.substr(0, 2)) + "/";
            text.remove_prefix(2);
        } else if (!text.empty() && (text.front() == '/' || text.front() == '\\')) {
            out.root = "/";
        }
        add_parts(out, text);
        return out;
    }

    /// The path with `/` between its parts.
    std::string join_path(const SplitPath& path)
    {
        std::string out = path.root;
        for (std::size_t i = 0; i < path.parts.size(); ++i) {
            out += (i ? "/" : "") + path.parts[i];
        }
        return out;
    }

} // namespace

bool names_file(std::string_view written)
{
    constexpr std::string_view kExtension = ".draw";
    return written.size() >= kExtension.size()
        && ascii_iequals(written.substr(written.size() - kExtension.size()), kExtension);
}

std::string import_path(std::string_view from, std::string_view written)
{
    if (from.empty()) {
        return join_path(split_path(written));
    }
    SplitPath path = split_path(from);
    if (!path.parts.empty()) {
        path.parts.pop_back(); // the file's folder
    }
    add_parts(path, written);
    return join_path(path);
}

std::string relative_import_path(std::string_view from, std::string_view path)
{
    SplitPath folder = split_path(from);
    if (!folder.parts.empty()) {
        folder.parts.pop_back();
    }
    const SplitPath to = split_path(path);
    if (folder.root != to.root) {
        return join_path(to);
    }
    std::size_t same = 0;
    while (same < folder.parts.size() && same < to.parts.size()
        && folder.parts[same] == to.parts[same]) {
        ++same;
    }
    std::string out;
    for (std::size_t i = same; i < folder.parts.size(); ++i) {
        out += "../";
    }
    for (std::size_t i = same; i < to.parts.size(); ++i) {
        out += to.parts[i] + (i + 1 < to.parts.size() ? "/" : "");
    }
    return out;
}

std::string open_imported_file(std::string_view item, std::string_view file, std::string_view path)
{
    return std::string(item) + " in " + relative_import_path(file, path)
        + ": open that file to change it";
}

} // namespace dd::dsl

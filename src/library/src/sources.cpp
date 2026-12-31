// Where libraries come from: bundles in memory, the built-in ones, a lockfile, and the names of
// built-in libraries and kinds that were retired or renamed.

#include "diadraw/library/library.hpp"

#include "diadraw/library/builtin.hpp"

#include <memory>
#include <optional>
#include <string_view>
#include <utility>

#include "library_json.hpp"

namespace dd::library {

LibrarySource memory_source(std::vector<std::shared_ptr<const Json>> bundles)
{
    auto shared = std::make_shared<std::vector<std::shared_ptr<const Json>>>(std::move(bundles));
    LibrarySource s;
    s.versions = [shared](const std::string& name) {
        std::vector<std::string> out;
        for (const auto& b : *shared) {
            if (const std::string* n = string_of(b->get("name")); n && *n == name) {
                out.push_back(js_string(b->get("version")));
            }
        }
        return out;
    };
    s.load = [shared](const std::string& name,
                 const std::string& version) -> std::shared_ptr<const Json> {
        for (const auto& b : *shared) {
            const std::string* n = string_of(b->get("name"));
            if (n && *n == name && js_string(b->get("version")) == version) {
                return b;
            }
        }
        return nullptr;
    };
    return s;
}

LibrarySource builtin_source()
{
    // Versions from the table of built-in libraries; a library is parsed only when it is loaded.
    LibrarySource s;
    s.versions = [](const std::string& name) {
        std::vector<std::string> out;
        for (const BuiltinLibraryInfo& b : builtin_libraries()) {
            if (b.name == name) {
                out.emplace_back(b.version);
            }
        }
        return out;
    };
    s.load
        = [](const std::string& name, const std::string& version) -> std::shared_ptr<const Json> {
        for (const BuiltinLibraryInfo& b : builtin_libraries()) {
            if (b.name == name && b.version == version) {
                return builtin_bundle_shared(name);
            }
        }
        return nullptr;
    };
    return s;
}

std::optional<Lockfile> parse_lockfile(std::string_view text)
{
    auto json = Json::parse(text);
    if (!json || !json->is_object()) {
        return std::nullopt;
    }
    const Json* version = json->get("lockfileVersion");
    const Json* libraries = json->get("libraries");
    if (!version || !version->is_number() || version->as_number() != 1 || !js_truthy(libraries)) {
        return std::nullopt;
    }
    Lockfile lock;
    for (const auto& [spec, entry] : members(libraries)) {
        LockedLibrary l;
        l.version = js_string(entry.get("version"));
        l.resolved = js_string(entry.get("resolved"));
        if (const std::string* integrity = string_of(entry.get("integrity"))) {
            l.integrity = *integrity;
        }
        lock.libraries[spec] = l;
    }
    return lock;
}

namespace {
    /// Why a built-in library DiaDraw no longer ships is missing, naming the one that replaced it.
    std::optional<std::string> retired_builtin(std::string_view name)
    {
        if (name == "plantuml-gcp") {
            return "Library plantuml-gcp was retired: Google Cloud's products are the kinds of the "
                   "built-in gcp library; "
                   "write `import \"gcp\"` (`gcp:cloudrun`, `gcp:cloudsql`, …)";
        }
        if (name == "plantuml-aws") {
            return "Library plantuml-aws was retired: AWS's services and resources are the kinds "
                   "of the built-in aws library; "
                   "write `import \"aws\"` (`aws:lambda`, `aws:s3`, …)";
        }
        return std::nullopt;
    }
} // namespace

Resolution resolve_uses(const std::vector<LibraryUse>& uses,
    const std::vector<LibrarySource>& sources, const Lockfile* lock)
{
    std::vector<ResolvedLibrary> resolved;
    std::vector<UnresolvedLibrary> unresolved;
    for (const auto& use : uses) {
        std::string spec = use.spec();
        std::shared_ptr<const Json> found;
        if (lock) {
            if (auto it = lock->libraries.find(spec); it != lock->libraries.end()
                && !it->second.version.empty() && satisfies(it->second.version, use.range)) {
                for (const auto& s : sources) {
                    if ((found = s.load(use.name, it->second.version))) {
                        break;
                    }
                }
            }
        }
        if (!found) {
            for (const auto& s : sources) {
                auto version = max_satisfying(s.versions(use.name), use.range);
                if (version && (found = s.load(use.name, *version))) {
                    break;
                }
            }
        }
        if (found) {
            resolved.push_back({ use, found });
            continue;
        }
        std::vector<std::string> known;
        for (const auto& s : sources) {
            for (auto& v : s.versions(use.name)) {
                known.push_back(std::move(v));
            }
        }
        if (auto retired = known.empty() ? retired_builtin(use.name) : std::nullopt) {
            unresolved.push_back({ use, std::move(*retired) });
            continue;
        }
        // A version that fits is installed, and no source could read it: an older DiaDraw built
        // it with a fault that this one refuses, or its file is damaged. `lib add` of the
        // library's folder or file says which fault.
        if (const auto fits = max_satisfying(known, use.range)) {
            unresolved.push_back({ use,
                "Version " + *fits + " of " + use.name
                    + " is installed, but DiaDraw cannot read its file; add the library again "
                      "from its folder or file with `diadraw lib add`" });
            continue;
        }
        std::string list;
        for (std::size_t i = 0; i < known.size(); ++i) {
            list += (i ? ", " : "") + known[i];
        }
        unresolved.push_back({ use,
            !known.empty() ? "No installed version of " + use.name + " matches " + use.range
                    + " (have " + list + "); run `diadraw lib add`"
                           : "Library " + use.name + " is not installed; run `diadraw lib add "
                    + spec + "`" });
    }
    return { LibrarySet(std::move(resolved)), std::move(unresolved) };
}

std::optional<BuiltinKindName> builtin_kind_name(std::string_view name, std::string_view id)
{
    const Json* bundle = builtin_bundle(name);
    const Json* kinds = bundle ? bundle->get("kinds") : nullptr;
    const Json* kind = kinds ? kinds->get(id) : nullptr;
    if (!kind || !kind->is_object()) {
        return std::nullopt;
    }
    // As LibrarySet::kind reads them (an empty label counts as none), so Add and a document's
    // resolved kinds agree.
    const Json* label = kind->get("label");
    const Json* hide = kind->get("hideName");
    // kindLabel is inherited from the library's own kind it is built on, as KindArt's is.
    const Json* kind_label = nullptr;
    const Json* k = kind;
    for (int depth = 0; k && k->is_object() && !kind_label && depth < 32; ++depth) { // a cycle ends
        kind_label = k->get("kindLabel");
        const Json* base = k->get("kind");
        k = base && base->is_string() ? kinds->get(base->as_string()) : nullptr;
    }
    return BuiltinKindName { label && label->is_string() && !label->as_string().empty()
            ? label->as_string()
            : title_case(id),
        hide && hide->is_bool() && hide->as_bool(),
        kind_label && kind_label->is_bool() && kind_label->as_bool() };
}

} // namespace dd::library

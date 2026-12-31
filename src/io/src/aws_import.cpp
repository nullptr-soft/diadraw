// AWS's services, resources and groups as the aws library's kinds in the PlantUML and Structurizr
// importers (see aws_import.hpp).

#include "aws_import.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "diadraw/base/string_pool.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/model/model.hpp"
#include "icon_kinds.hpp"
#include "plantuml/plantuml.hpp"
#include "structurizr_ir.hpp"

namespace dd::io {

namespace {

#include "aws_names.inc"

    static_assert(std::ranges::is_sorted(kAwsPlantUmlNames, { }, icon_kinds::name_of<AwsName>));
    static_assert(std::ranges::is_sorted(kAwsStructurizrNames, { }, icon_kinds::name_of<AwsName>));
    static_assert(
        std::ranges::is_sorted(kAwsPlantUmlAlternatives, { }, icon_kinds::name_of<AwsName>));
    static_assert(std::ranges::is_sorted(kAwsGroupLooks, { }, icon_kinds::name_of<AwsGroupLook>));

    /// Whether two names say the same, as a classifier that repeats a name would: without a leading
    /// "Amazon" or "AWS", in any case, letters and digits only ("AWS Lambda", "Lambda" and "lambda"
    /// are the same). A name without letters or digits says nothing.
    bool same_name(std::string_view a, std::string_view b)
    {
        auto trim = [](std::string_view& text) {
            for (std::string_view prefix : { "amazon ", "aws " }) {
                if (starts_with_ascii_icase(text, prefix)) {
                    text.remove_prefix(prefix.size());
                    return;
                }
            }
        };
        trim(a);
        trim(b);
        auto alnum = [](char c) {
            return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        };
        std::size_t i = 0;
        std::size_t j = 0;
        bool any = false;
        for (;;) {
            while (i < a.size() && !alnum(a[i])) {
                ++i;
            }
            while (j < b.size() && !alnum(b[j])) {
                ++j;
            }
            if (i == a.size() || j == b.size()) {
                return any && i == a.size() && j == b.size();
            }
            if (ascii_lower(a[i]) != ascii_lower(b[j])) {
                return false;
            }
            any = true;
            ++i;
            ++j;
        }
    }

    /// Whether the element needs the aws library: an aws kind, or a built-in kind drawn with an aws
    /// shape.
    bool uses_library(const AwsName& name)
    {
        return !(name.flags & kAwsBuiltin) || name.shape.size != 0;
    }

    /// Whether it is AWS's look of a person (`Users`): the built-in person with an aws shape.
    bool is_person_look(const AwsName& name)
    {
        return (name.flags & kAwsBuiltin) && name.kind.view() == "person";
    }

    /// Gives an element, or what an importer adds one with, what `name` says it is. `macro` is the
    /// name it was written with (a classifier that repeats it goes), `alias` the aws library's; a
    /// built-in kind keeps the element's own kind when `keep_kind` (a Structurizr element, whose c4
    /// kind says more than `person`).
    template <class OptionalString> // an element's shape (Rare) or a new one's (std::optional)
    void make_kind(const AwsName& name, std::string_view macro, std::string_view alias,
        bool keep_kind, std::string& kind, OptionalString& shape,
        std::vector<std::string>& classifiers, Facts& facts)
    {
        if (!(name.flags & kAwsBuiltin)) {
            kind.assign(alias);
            kind += ':';
            kind += name.kind.view();
        } else if (!keep_kind) {
            kind.assign(name.kind.view());
        }
        if (name.shape.size == 0) {
            shape.reset();
        } else {
            std::string s(alias);
            s += ':';
            s += name.shape.view();
            shape = std::move(s);
        }
        const std::string_view classifier = name.classifier.view();
        std::erase_if(classifiers, [&](const std::string& c) {
            return same_name(c, name.title.view()) || same_name(c, macro)
                || same_name(c, classifier);
        });
        if (!classifier.empty()) {
            classifiers.insert(classifiers.begin(), std::string(classifier));
        }
        // aws:service: its category picks the icon (`other` is its default).
        if (name.category.size != 0) {
            std::string category(name.category.view());
            if (Fact* fact = find_fact(facts, "category")) {
                fact->values = { std::move(category) };
            } else {
                facts.push_back(Fact { "category", { std::move(category) }, FactValueKind::Word });
            }
        }
    }

    /// An icon file of the older aws set, as an include names it.
    struct OlderSetFile {
        /// Its folder: `<aws/Messaging/AmazonSNS/topic/topic>` is `Messaging/AmazonSNS/topic`.
        std::string_view folder;
        /// Whether it is the large icon's file (`topic_LARGE`), which defines only the `_LARGE`
        /// macros.
        bool large = false;
    };

    /// The older aws set's icon file that an include names; an empty folder for any other include.
    OlderSetFile older_set_file(std::string_view include)
    {
        if (include.starts_with('<') && include.ends_with('>')) {
            include = include.substr(1, include.size() - 2);
        }
        static constexpr std::string_view kSet = "aws/";
        if (!include.starts_with(kSet)) {
            return { };
        }
        include.remove_prefix(kSet.size());
        static constexpr std::string_view kPuml = ".puml";
        if (include.ends_with(kPuml)) {
            include.remove_suffix(kPuml.size());
        }
        const std::size_t slash = include.rfind('/');
        if (slash == std::string_view::npos) {
            return { };
        }
        return { include.substr(0, slash), include.ends_with("_LARGE") };
    }

    /// What `name`, a macro two files of the older aws set define for different things, is at
    /// `line`: the meaning of the last of those files included before it, as PlantUML expands a
    /// macro with the definition in force there; the table's own when neither is. A file that
    /// another file includes counts at that outer include's line.
    const AwsName* shared_name(const plantuml::Parser& parser, const AwsName& name, int line)
    {
        const bool large = name.name.view().ends_with("_LARGE");
        std::string key;
        for (auto it = parser.library_includes.rbegin(); it != parser.library_includes.rend();
            ++it) {
            if (it->line > line) {
                continue;
            }
            const OlderSetFile file = older_set_file(it->text);
            if (file.folder.empty() || file.large != large) {
                continue;
            }
            key.assign(name.name.view());
            key += '@';
            key += file.folder;
            if (const AwsName* alternative
                = icon_kinds::find<AwsName>(kAwsPlantUmlAlternatives, key)) {
                return alternative;
            }
        }
        return &name;
    }

    /// The look AWS gives the generic group macro `name`, if it is one.
    const AwsGroupLook* group_look(std::string_view name)
    {
        return icon_kinds::find<AwsGroupLook>(kAwsGroupLooks, name);
    }

} // namespace

bool plantuml::aws_type_argument(const Parser& parser, std::string_view macro)
{
    if (!parser.has_library(kAwsLibrary)) {
        return false;
    }
    const AwsName* name = icon_kinds::find_macro<AwsName>(kAwsPlantUmlNames, macro);
    return name && (name->flags & kAwsCapitals);
}

bool plantuml::aws_kind(
    Parser& parser, const std::string& key, std::string_view macro, int line, bool unlabelled)
{
    if (!parser.has_library(kAwsLibrary)) {
        return false;
    }
    const AwsName* row = icon_kinds::find_macro<AwsName>(kAwsPlantUmlNames, macro);
    if (!row) {
        return false;
    }
    // An alternative's own name is `MACRO@folder`; the macro's stays the row's.
    const AwsName* name = row->flags & kAwsShared ? shared_name(parser, *row, line) : row;
    std::string alias(kAwsLibrary);
    if (uses_library(*name)) {
        const std::string library(kAwsLibrary);
        alias = parser.b.use_library(library, "*", library);
    }
    parser.b.patch(key, [&](Element& e) {
        make_kind(*name, row->name.view(), alias, false, e.kind, e.shape, e.classifiers, e.facts);
        e.properties.erase("icon");
        e.properties.erase("iconLibrary");
        // An AWS group written without a label (`AWSCloudGroup(cloud) {`) is titled as AWS titles
        // it. A service with children (a VPC) draws its own name under the element's, so it keeps
        // the alias.
        if (unlabelled && (name->flags & kAwsGroup)) {
            e.name = std::string(name->title.view());
        }
        // AWS's coloured generic groups (`GenericBlueGroup`) are the built-in group in their
        // colour.
        if (const AwsGroupLook* look = group_look(row->name.view())) {
            if (!e.style) {
                e.style.emplace();
            }
            e.style->set("stroke", std::string(look->stroke.view()));
            if (look->solid) {
                e.style->set("dashed", "0");
            }
        }
    });
    return true;
}

bool structurizr::AwsKinds::write(const IrElement& e, ElementInit& init)
{
    // add_element keeps the first element of a key it is given twice: this one is not added.
    if (b_.has(e.key)) {
        return false;
    }
    switch (e.type) {
    case ElementType::ContainerInstance:
    case ElementType::SoftwareSystemInstance:
        return false;
    default:
        break;
    }
    // An aws kind has no instance count.
    if (!init.tags || find_fact(init.facts, "instances")) {
        return false;
    }
    static constexpr std::string_view kPrefix = "Amazon Web Services - ";
    for (auto tag = init.tags->begin(); tag != init.tags->end(); ++tag) {
        if (!tag->starts_with(kPrefix)) {
            continue;
        }
        const AwsName* name = icon_kinds::find<AwsName>(
            kAwsStructurizrNames, std::string_view(*tag).substr(kPrefix.size()));
        if (!name) {
            continue;
        }
        // A person is only drawn with AWS's look of one (`Users`): it stays a person, another tag a
        // tag.
        if (e.type == ElementType::Person && !is_person_look(*name)) {
            continue;
        }
        // Under the library's own name until finish knows the alias.
        make_kind(*name, name->name.view(), kAwsLibrary, true, init.kind, init.shape,
            init.classifiers, init.facts);
        if (init.properties) {
            init.properties->erase("icon");
        }
        init.tags->erase(tag);
        if (uses_library(*name)) {
            keys_.push_back(e.key);
        }
        return true;
    }
    return false;
}

void structurizr::AwsKinds::finish()
{
    if (keys_.empty()) {
        return;
    }
    const std::string library(kAwsLibrary);
    const std::string alias = b_.use_library(library, "*", library);
    if (alias == kAwsLibrary) {
        return;
    }
    for (const auto& key : keys_) {
        b_.patch(key, [&](Element& e) {
            icon_kinds::realias(e.kind, kAwsLibrary, alias);
            if (e.shape) {
                icon_kinds::realias(*e.shape, kAwsLibrary, alias);
            }
        });
    }
}

} // namespace dd::io

// Google Cloud's products as the gcp library's kinds in the PlantUML and Structurizr importers
// (see gcp_import.hpp).

#include "gcp_import.hpp"

#include <algorithm>
#include <array>
#include <vector>

#include "diadraw/base/string_pool.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/model/model.hpp"
#include "icon_kinds.hpp"
#include "plantuml/plantuml.hpp"
#include "structurizr_ir.hpp"

namespace dd::io {

namespace {

#include "gcp_names.inc"

    static_assert(std::ranges::is_sorted(kGcpPlantUmlNames, { }, icon_kinds::name_of<GcpName>));
    static_assert(std::ranges::is_sorted(kGcpStructurizrNames, { }, icon_kinds::name_of<GcpName>));

    /// Whether a classifier only says the product's name: Google's ("Cloud Run", "Google Cloud
    /// Run") or the one the macro or tag gives it ("Cloud_SQL", "Cloud PubSub").
    bool names_product(std::string_view classifier, const GcpName& name)
    {
        auto same = [&](std::string_view product) {
            if (product.empty() || classifier.size() != product.size()) {
                return false;
            }
            for (std::size_t i = 0; i < product.size(); ++i) {
                const char a = classifier[i] == '_' ? ' ' : ascii_lower(classifier[i]);
                const char b = product[i] == '_' ? ' ' : ascii_lower(product[i]);
                if (a != b) {
                    return false;
                }
            }
            return true;
        };
        for (std::string_view prefix : { "Google Cloud ", "Google " }) {
            if (starts_with_ascii_icase(classifier, prefix)
                && ascii_iequals(classifier.substr(prefix.size()), name.label.view())) {
                return true;
            }
        }
        return same(name.label.view()) || same(name.name.view());
    }

    /// Makes an element, or what an importer adds one with, the kind `name` says it is.
    void make_kind(const GcpName& name, std::string_view alias, std::string& kind,
        std::vector<std::string>& classifiers, Facts& facts)
    {
        kind.assign(alias);
        kind += ':';
        kind += name.product.empty() ? std::string_view("product") : name.product.view();
        std::erase_if(classifiers, [&](const std::string& c) { return names_product(c, name); });
        if (!name.product.empty()) {
            return;
        }
        // gcp:product: its category picks the icon (`other` is its default), its classifier names
        // it.
        if (const std::string_view category = name.category.view(); category != "other") {
            if (Fact* fact = find_fact(facts, "category")) {
                fact->values = { std::string(category) };
            } else {
                facts.push_back(
                    Fact { "category", { std::string(category) }, FactValueKind::Word });
            }
        }
        if (!name.label.empty()) {
            classifiers.insert(classifiers.begin(), std::string(name.label.view()));
        }
    }

} // namespace

bool plantuml::gcp_kind(Parser& parser, const std::string& key, std::string_view macro)
{
    if (!parser.has_library(kGcpLibrary)) {
        return false;
    }
    const GcpName* name = icon_kinds::find_macro<GcpName>(kGcpPlantUmlNames, macro);
    if (!name) {
        return false;
    }
    const std::string library(kGcpLibrary);
    const std::string alias = parser.b.use_library(library, "^1", library);
    parser.b.patch(key, [&](Element& e) {
        make_kind(*name, alias, e.kind, e.classifiers, e.facts);
        e.shape.reset();
        e.properties.erase("icon");
        e.properties.erase("iconLibrary");
    });
    return true;
}

bool structurizr::GcpKinds::write(const IrElement& e, ElementInit& init)
{
    // add_element keeps the first element of a key it is given twice: this one is not added.
    if (b_.has(e.key)) {
        return false;
    }
    switch (e.type) {
    case ElementType::Person:
    case ElementType::ContainerInstance:
    case ElementType::SoftwareSystemInstance:
        return false;
    default:
        break;
    }
    // A gcp kind has no instance count.
    if (!init.tags || find_fact(init.facts, "instances")) {
        return false;
    }
    // The two themes, current and earlier, tag the same products.
    static constexpr std::array<std::string_view, 2> kPrefixes { "Google Cloud Platform - ",
        "Google Cloud - " };
    for (auto tag = init.tags->begin(); tag != init.tags->end(); ++tag) {
        const GcpName* name = nullptr;
        for (std::string_view prefix : kPrefixes) {
            if (tag->starts_with(prefix)) {
                name = icon_kinds::find<GcpName>(
                    kGcpStructurizrNames, std::string_view(*tag).substr(prefix.size()));
                break;
            }
        }
        if (!name) {
            continue;
        }
        // Under the library's own name until finish knows the alias.
        make_kind(*name, kGcpLibrary, init.kind, init.classifiers, init.facts);
        init.shape.reset();
        if (init.properties) {
            init.properties->erase("icon");
        }
        init.tags->erase(tag);
        keys_.push_back(e.key);
        return true;
    }
    return false;
}

void structurizr::GcpKinds::finish()
{
    if (keys_.empty()) {
        return;
    }
    const std::string library(kGcpLibrary);
    const std::string alias = b_.use_library(library, "^1", library);
    if (alias == kGcpLibrary) {
        return;
    }
    for (const auto& key : keys_) {
        b_.patch(key, [&](Element& e) { icon_kinds::realias(e.kind, kGcpLibrary, alias); });
    }
}

} // namespace dd::io

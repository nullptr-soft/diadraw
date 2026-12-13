// AWS's services, resources and groups as the aws library's kinds in the PlantUML and Structurizr
// importers (see aws_import.hpp).

#include "aws_import.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/model/model.hpp"
#include "plantuml/plantuml.hpp"
#include "structurizr_ir.hpp"

namespace dd::io {

namespace {

#include "aws_names.inc"

constexpr std::string_view name_of(const AwsName& n) { return n.name.view(); }

static_assert(std::ranges::is_sorted(kPlantUmlNames, {}, name_of));
static_assert(std::ranges::is_sorted(kStructurizrNames, {}, name_of));

const AwsName* find(std::span<const AwsName> names, std::string_view name) {
  const auto it = std::ranges::lower_bound(names, name, {}, name_of);
  return it != names.end() && name_of(*it) == name ? &*it : nullptr;
}

/// Whether two names say the same, as a classifier that repeats a name would: without a leading
/// "Amazon" or "AWS", in any case, letters and digits only ("AWS Lambda", "Lambda" and "lambda"
/// are the same). A name without letters or digits says nothing.
bool same_name(std::string_view a, std::string_view b) {
  auto trim = [](std::string_view& text) {
    for (std::string_view prefix : {"amazon ", "aws "})
      if (starts_with_ascii_icase(text, prefix)) {
        text.remove_prefix(prefix.size());
        return;
      }
  };
  trim(a);
  trim(b);
  auto alnum = [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
  std::size_t i = 0;
  std::size_t j = 0;
  bool any = false;
  for (;;) {
    while (i < a.size() && !alnum(a[i])) ++i;
    while (j < b.size() && !alnum(b[j])) ++j;
    if (i == a.size() || j == b.size()) return any && i == a.size() && j == b.size();
    if (ascii_lower(a[i]) != ascii_lower(b[j])) return false;
    any = true;
    ++i;
    ++j;
  }
}

/// Whether the element needs the aws library: an aws kind, or a built-in kind drawn with an aws
/// shape.
bool uses_library(const AwsName& name) { return !(name.flags & kAwsBuiltin) || name.shape.size != 0; }

/// Whether it is AWS's look of a person (`Users`): the built-in person with an aws shape.
bool is_person_look(const AwsName& name) { return (name.flags & kAwsBuiltin) && name.kind.view() == "person"; }

/// Gives an element, or what an importer adds one with, what `name` says it is. `alias` is the aws
/// library's; a built-in kind keeps the element's own kind when `keep_kind` (a Structurizr element,
/// whose c4 kind says more than `person`).
void make_kind(const AwsName& name, std::string_view alias, bool keep_kind, std::string& kind,
               std::optional<std::string>& shape, std::vector<std::string>& classifiers, Facts& facts) {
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
    return same_name(c, name.title.view()) || same_name(c, name.name.view()) || same_name(c, classifier);
  });
  if (!classifier.empty()) classifiers.insert(classifiers.begin(), std::string(classifier));
  // aws:service: its category picks the icon (`other` is its default).
  if (name.category.size != 0) {
    std::string category(name.category.view());
    if (Fact* fact = find_fact(facts, "category")) fact->values = {std::move(category)};
    else facts.push_back(Fact{"category", {std::move(category)}, FactValueKind::Word});
  }
}

/// `text` with the aws library's own name, `aws:x`, written with `alias` instead.
void realias(std::string& text, std::string_view alias) {
  if (!library_local(text, kAwsLibrary).empty()) text.replace(0, kAwsLibrary.size(), alias);
}

}  // namespace

bool plantuml::aws_kind(Ctx& ctx, const std::string& key, std::string_view macro, bool unlabelled) {
  if (!ctx.has_library(kAwsLibrary)) return false;
  if (macro.starts_with('$')) macro.remove_prefix(1);
  const AwsName* name = find(kPlantUmlNames, macro);
  // The sets' participant macros (`LambdaParticipant`) are their icons too.
  static constexpr std::string_view kParticipant = "Participant";
  if (!name && macro.ends_with(kParticipant))
    name = find(kPlantUmlNames, macro.substr(0, macro.size() - kParticipant.size()));
  if (!name) return false;
  std::string alias(kAwsLibrary);
  if (uses_library(*name)) {
    const std::string library(kAwsLibrary);
    alias = ctx.b.use_library(library, "^1", library);
  }
  ctx.b.patch(key, [&](Element& e) {
    make_kind(*name, alias, false, e.kind, e.shape, e.classifiers, e.facts);
    e.properties.erase("icon");
    e.properties.erase("iconLibrary");
    // An AWS group written without a label (`AWSCloudGroup(cloud) {`) is titled as AWS titles it.
    // A service with children (a VPC) draws its own name under the element's, so it keeps the alias.
    if (unlabelled && (name->flags & kAwsGroup)) e.name = std::string(name->title.view());
  });
  return true;
}

bool structurizr::AwsKinds::write(const IrElement& e, ElementInit& init) {
  // add_element keeps the first element of a key it is given twice: this one is not added.
  if (b_.has(e.key)) return false;
  switch (e.type) {
    case ElementType::ContainerInstance:
    case ElementType::SoftwareSystemInstance: return false;
    default: break;
  }
  // An aws kind has no instance count.
  if (!init.tags || find_fact(init.facts, "instances")) return false;
  static constexpr std::string_view kPrefix = "Amazon Web Services - ";
  for (auto tag = init.tags->begin(); tag != init.tags->end(); ++tag) {
    if (!tag->starts_with(kPrefix)) continue;
    const AwsName* name = find(kStructurizrNames, std::string_view(*tag).substr(kPrefix.size()));
    if (!name) continue;
    // A person is only drawn with AWS's look of one (`Users`): it stays a person, another tag a tag.
    if (e.type == ElementType::Person && !is_person_look(*name)) continue;
    // Under the library's own name until finish knows the alias.
    make_kind(*name, kAwsLibrary, true, init.kind, init.shape, init.classifiers, init.facts);
    if (init.properties) init.properties->erase("icon");
    init.tags->erase(tag);
    if (uses_library(*name)) keys_.push_back(e.key);
    return true;
  }
  return false;
}

void structurizr::AwsKinds::finish() {
  if (keys_.empty()) return;
  const std::string library(kAwsLibrary);
  const std::string alias = b_.use_library(library, "^1", library);
  if (alias == kAwsLibrary) return;
  for (const auto& key : keys_)
    b_.patch(key, [&](Element& e) {
      realias(e.kind, alias);
      if (e.shape) realias(*e.shape, alias);
    });
}

}  // namespace dd::io

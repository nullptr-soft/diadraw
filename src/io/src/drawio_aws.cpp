#include "drawio_aws.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <unordered_map>
#include <utility>

#include "aws_import.hpp" // kAwsLibrary
#include "diadraw/base/json.hpp"
#include "diadraw/base/ordered_map.hpp" // StringHash
#include "diadraw/base/text.hpp"
#include "diadraw/library/builtin.hpp"
#include "drawio_c4.hpp" // enclosing

namespace dd::io::drawio_aws {

namespace {

#include "drawio_aws_names.inc"

    using drawio::value_of;
    using drawio_cloud::html_text;
    using drawio_cloud::joined;
    using drawio_cloud::lines_of;
    using drawio_cloud::squeezed;

    /// The prefixes of draw.io's AWS shapes' names.
    constexpr std::string_view kAws4 = "mxgraph.aws4.";
    constexpr std::string_view kAws3 = "mxgraph.aws3.";

    /// One of AWS's categories: the aws:service `category` fact's value, the aws manifest's
    /// `category` label, draw.io's aws4 category icon (a resource icon's `resIcon`) and the colour
    /// draw.io's palette fills that category's icons with.
    struct Category {
        std::string_view id, label, icon, fill;
    };
    constexpr std::array<Category, 27> kCategories { {
        { "analytics", "Analytics", "analytics", "#8C4FFF" },
        { "applicationintegration", "Application Integration", "application_integration",
            "#E7157B" },
        { "artificialintelligence", "Artificial Intelligence", "machine_learning", "#01A88D" },
        { "blockchain", "Blockchain", "blockchain", "#ED7100" },
        { "businessapplications", "Business Applications", "business_application", "#DD344C" },
        { "cloudfinancialmanagement", "Cloud Financial Management", "cost_management", "#7AA116" },
        { "compute", "Compute", "compute", "#ED7100" },
        { "containers", "Containers", "containers", "#ED7100" },
        { "customerenablement", "Customer Enablement", "customer_enablement", "#C925D1" },
        { "customerexperience", "Customer Experience", "contact_center", "#DD344C" },
        { "databases", "Databases", "database", "#C925D1" },
        { "developertools", "Developer Tools", "developer_tools", "#C925D1" },
        { "endusercomputing", "End User Computing", "desktop_and_app_streaming", "#01A88D" },
        { "frontendwebmobile", "Front-End Web & Mobile", "mobile", "#DD344C" },
        { "games", "Games", "games", "#8C4FFF" },
        { "internetofthings", "Internet of Things", "internet_of_things", "#7AA116" },
        { "managementtools", "Management & Governance", "management_and_governance", "#E7157B" },
        { "mediaservices", "Media Services", "media_services", "#ED7100" },
        { "migrationmodernization", "Migration & Modernization", "migration_and_transfer",
            "#01A88D" },
        { "multicloudandhybrid", "Multicloud & Hybrid", "multicloud_and_hybrid", "#E7157B" },
        { "networkingcontentdelivery", "Networking & Content Delivery",
            "networking_and_content_delivery", "#8C4FFF" },
        { "quantumtechnologies", "Quantum Technologies", "quantum_technologies", "#ED7100" },
        { "satellite", "Satellite", "satellite", "#C925D1" },
        { "securityidentity", "Security, Identity & Compliance", "security_identity_and_compliance",
            "#DD344C" },
        { "serverless", "Serverless", "serverless", "#8C4FFF" },
        { "storage", "Storage", "storage", "#7AA116" },
        // AWS's general icons (users, the internet, a server): aws:service's `other`.
        { "other", "General", "general", "#232F3D" },
    } };

    /// The other category icons draw.io has: an older name of one, and its "All Products".
    constexpr std::array<std::pair<std::string_view, std::string_view>, 2> kOtherCategoryIcons { {
        { "all_products", "other" },
        { "customer_engagement", "customerexperience" },
    } };

    /// The category that an icon of draw.io's stands for, or nullptr.
    const Category* category_icon(std::string_view icon)
    {
        for (const Category& c : kCategories) {
            if (c.icon == icon) {
                return &c;
            }
        }
        for (const auto& [name, id] : kOtherCategoryIcons) {
            if (name == icon) {
                if (const auto it = std::ranges::find(kCategories, id, &Category::id);
                    it != kCategories.end()) {
                    return &*it;
                }
            }
        }
        return nullptr;
    }

    /// AWS's general category, aws:service's `other`: the icon of a kind of no category.
    static_assert(std::ranges::find(kCategories, std::string_view("other"), &Category::id)
        != kCategories.end());
    constexpr const Category& kGeneral
        = *std::ranges::find(kCategories, std::string_view("other"), &Category::id);

    /// A name of a sorted table, or null.
    template <std::size_t N>
    const AwsName* look_up(const AwsName (&table)[N], std::string_view name)
    {
        const auto it = std::ranges::lower_bound(table, name, { }, &AwsName::name);
        return it == std::end(table) || it->name != name ? nullptr : &*it;
    }
    /// The entry for an id in a table sorted by id, or nullptr.
    template <std::size_t N>
    const AwsWrite* write_of(const AwsWrite (&table)[N], std::string_view id)
    {
        const auto it = std::ranges::lower_bound(table, id, { }, &AwsWrite::id);
        return it == std::end(table) || it->id != id ? nullptr : &*it;
    }

    /// `text`'s words, squeezed (squeezed), without the empty ones.
    std::vector<std::string> words_of(std::string_view text)
    {
        std::vector<std::string> out(1);
        for (char c : text) {
            if (c == ' ' || c == '\n' || c == '\t' || c == '-' || c == '/' || c == ',') {
                if (!out.back().empty()) {
                    out.emplace_back();
                }
            } else if (c == '&') {
                if (!out.back().empty()) {
                    out.emplace_back();
                }
                out.back() = "and";
                out.emplace_back();
            } else if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
                out.back().push_back(ascii_lower(c));
            }
        }
        if (out.back().empty()) {
            out.pop_back();
        }
        return out;
    }

    /// The aws library's kinds and shapes, read from its built-in manifest once: each kind's and
    /// shape's label and category, and the kind each way of writing a service's or resource's name
    /// finds.
    struct Kinds {
        struct Kind {
            std::string label;
            const Category* category = nullptr;
            bool group = false; // one of AWS's groups (`region`), not a service or resource
            std::string key; // the label, squeezed
            std::vector<std::string> words; // the label's words (words_of)
            bool draws_label = false; // the manifest's kindLabel: the label is drawn under the name
        };
        template <typename V>
        using Map = std::unordered_map<std::string, V, StringHash, std::equal_to<>>;
        Map<Kind> by_kind;
        Map<Kind> by_shape;
        Map<std::string> by_name; // squeezed name → kind
    };

    /// The category with this label, or nullptr.
    const Category* category_labelled(std::string_view label)
    {
        const auto it = std::ranges::find(kCategories, label, &Category::label);
        return it == kCategories.end() ? nullptr : &*it;
    }

    /// The aws library's kinds and shapes, read once from its manifest, and by the names people
    /// write.
    const Kinds& kinds()
    {
        static const Kinds all = [] {
            Kinds out;
            const Json* bundle = library::builtin_bundle(kAwsLibrary);
            if (!bundle) {
                return out;
            }
            auto read = [](const Json* entries, Kinds::Map<Kinds::Kind>& into,
                            std::vector<std::string>* order) {
                if (!entries || !entries->is_object()) {
                    return;
                }
                for (const auto& [id, entry] : entries->as_object()) {
                    const Json* label = entry.is_object() ? entry.get("label") : nullptr;
                    const Json* category = entry.is_object() ? entry.get("category") : nullptr;
                    const Json* kind_label = entry.is_object() ? entry.get("kindLabel") : nullptr;
                    if (!label || !label->is_string()) {
                        continue;
                    }
                    const std::string_view cat = category && category->is_string()
                        ? std::string_view(category->as_string())
                        : "";
                    into.emplace(id,
                        Kinds::Kind { label->as_string(), category_labelled(cat), cat == "Groups",
                            squeezed(label->as_string()), words_of(label->as_string()),
                            kind_label && kind_label->is_bool() && kind_label->as_bool() });
                    if (order) {
                        order->push_back(id);
                    }
                }
            };
            std::vector<std::string> ids;
            read(bundle->get("kinds"), out.by_kind, &ids);
            read(bundle->get("shapes"), out.by_shape, nullptr);
            // A service's or resource's label first, then without "Amazon" or "AWS" ("Lambda"),
            // then its id ("s3", "sqs"), alone or after "Amazon" or "AWS" ("Amazon SQS"). In the
            // manifest's order, so a name two kinds could have finds the same one everywhere.
            // aws:service and the groups name no service.
            for (const std::string& id : ids) {
                const Kinds::Kind& k = out.by_kind.at(id);
                if (k.category && !k.group && id != "service") {
                    out.by_name.try_emplace(k.key, id);
                }
            }
            for (const std::string& id : ids) {
                const Kinds::Kind& k = out.by_kind.at(id);
                if (!k.category || k.group || id == "service") {
                    continue;
                }
                const std::string& key = k.key;
                for (std::string_view prefix : { "amazon", "aws" }) {
                    if (key.starts_with(prefix) && key.size() > prefix.size()) {
                        out.by_name.try_emplace(key.substr(prefix.size()), id);
                        break;
                    }
                }
                out.by_name.try_emplace(id, id);
                out.by_name.try_emplace("amazon" + id, id);
                out.by_name.try_emplace("aws" + id, id);
            }
            return out;
        }();
        return all;
    }

    /// The service or resource a name names, or null.
    const std::string* kind_named(std::string_view text)
    {
        const std::string key = squeezed(text);
        if (key.empty()) {
            return nullptr;
        }
        const auto& names = kinds().by_name;
        const auto it = names.find(key);
        return it == names.end() ? nullptr : &it->second;
    }

    /// A label's line that names a kind, and the classifier after it ("Amazon RDS: MySQL 8", as the
    /// export writes a classified item: the kind's whole label, so "RDS: the orders database" is no
    /// classifier). The split comes first: squeezing drops the colon, and "AWS Glue: Crawler" is
    /// Glue classified, not AWS Glue Crawler. No kind's label holds ": ".
    struct KindLine {
        const std::string* kind = nullptr;
        std::optional<std::string> classifier;
    };
    /// Reads a line of a label that says what the item is, such as `Amazon RDS: MySQL 8`: the kind
    /// it names and the classifier after it.
    KindLine kind_line_of(std::string_view line)
    {
        if (const std::size_t colon = line.find(": "); colon != std::string_view::npos) {
            const std::string_view rest = trim(line.substr(colon + 2));
            const std::string head = rest.empty() ? std::string() : squeezed(line.substr(0, colon));
            const Kinds& all = kinds();
            const auto named = head.empty() ? all.by_name.end() : all.by_name.find(head);
            if (named != all.by_name.end()) {
                const auto k = all.by_kind.find(named->second);
                if (k != all.by_kind.end() && k->second.key == head) {
                    return { &named->second, std::string(rest) };
                }
            }
        }
        return { kind_named(line), std::nullopt };
    }

    /// Whether `text` names this kind or shape (`own`, with id `id`): its label ("AWS Lambda
    /// Function"), without "Amazon" or "AWS" ("Lambda Function"), its last two words or more
    /// ("Lambda function"), or its id alone or after "Amazon" or "AWS" ("SQS", "Amazon SQS"). One
    /// word of a longer label ("Service", "Instance") is a name of its own.
    bool names_label(std::string_view text, const Kinds::Kind& own, std::string_view id)
    {
        const std::vector<std::string> said = words_of(text);
        if (said.empty()) {
            return false;
        }
        if (said.size() == 1 && said[0] == id) {
            return true;
        }
        if (said.size() == 2 && (said[0] == "amazon" || said[0] == "aws") && said[1] == id) {
            return true;
        }
        if (squeezed(text) == own.key) {
            return true;
        }
        const std::vector<std::string>& words = own.words;
        const std::size_t lead
            = !words.empty() && (words[0] == "amazon" || words[0] == "aws") ? 1 : 0;
        if (said.size() > words.size() - lead) {
            return false;
        }
        const bool whole = said.size() == words.size() - lead;
        if (!whole && said.size() < 2) {
            return false;
        }
        return std::equal(
            said.begin(), said.end(), words.end() - static_cast<std::ptrdiff_t>(said.size()));
    }

    /// Whether `text` is what the kind `m` is drawn as says under its name: the kind's label, when
    /// the kind draws it (kindLabel) with its own look. A label that names a shape ("Users"), a
    /// built-in kind ("Database") or a kind that draws no label is the item's name: nothing else
    /// would draw it.
    const Kinds::Kind* labelled_kind(const Meaning& m)
    {
        if (!m.library || m.shape) {
            return nullptr;
        }
        const Kinds& all = kinds();
        const auto k = all.by_kind.find(m.kind);
        return k != all.by_kind.end() && k->second.draws_label ? &k->second : nullptr;
    }

    /// Whether the kind `m` is drawn as draws its label under the name (kindLabel), with its own
    /// look.
    bool draws_label(const Meaning& m) { return labelled_kind(m) != nullptr; }

    /// Whether the text is the label that the kind draws itself, so that it need not be kept.
    bool names_own(std::string_view text, const Meaning& m)
    {
        const Kinds::Kind* k = labelled_kind(m);
        return k && names_label(text, *k, m.kind);
    }

    /// What a label says beside the kind it is drawn as: a label that is only what the kind draws
    /// under its name names nothing (names_own); one whose last line is that is the name (its first
    /// line) and the description (the lines between), and a last line of the kind and a classifier
    /// ("Amazon RDS: MySQL 8") is read so too; any other label stays the name.
    void read_name(Meaning& m, std::span<const std::string_view> lines)
    {
        // Only a kind that draws its label writes its classifiers after it: its line is the kind's.
        if (!lines.empty() && draws_label(m)) {
            if (KindLine last = kind_line_of(lines.back());
                last.classifier && *last.kind == m.kind) {
                m.classifier = std::move(last.classifier);
                // An unnamed item described writes the kind's label first, in the name's place.
                const bool named = lines.size() >= 2 && !names_own(lines.front(), m);
                m.name = named ? std::string(lines.front()) : std::string();
                if (lines.size() > 2) {
                    m.description = joined(lines.subspan(1, lines.size() - 2), "\n");
                }
                return;
            }
        }
        if (lines.empty() || names_own(joined(lines, " "), m)) {
            m.name = std::string();
            return;
        }
        if (lines.size() < 2 || !names_own(lines.back(), m)) {
            return;
        }
        m.name = names_own(lines.front(), m) ? std::string() : std::string(lines.front());
        if (lines.size() > 2) {
            m.description = joined(lines.subspan(1, lines.size() - 2), "\n");
        }
    }

    /// The meaning of an icon whose name the table gives.
    Meaning icon_meaning(const AwsName& entry, std::span<const std::string_view> lines)
    {
        Meaning m;
        m.kind = std::string(entry.kind);
        m.library = !entry.builtin;
        if (!entry.shape.empty()) {
            m.shape = std::string(entry.shape);
        }
        m.icon = true;
        read_name(m, lines);
        return m;
    }

    /// A category icon with this label: the kind its label (or its last line) names; else
    /// aws:service of the category, read as a card's label: its first line the name, its last (of
    /// two or more) the service (classifier), the lines between the description. aws:service draws
    /// no label of its own, so a label that is the category's ("Compute") stays the name.
    Meaning category_meaning(const Category& category, std::span<const std::string_view> lines)
    {
        Meaning m;
        m.icon = true;
        const std::string* named = lines.empty() ? nullptr : kind_named(joined(lines, " "));
        if (!named && !lines.empty()) {
            const KindLine last = kind_line_of(lines.back());
            if (last.classifier || lines.size() >= 2) {
                named = last.kind;
            }
        }
        if (named) {
            m.kind = *named;
            read_name(m, lines);
            return m;
        }
        m.kind = "service";
        m.category = std::string(category.id);
        if (lines.empty()) {
            m.name = std::string();
        } else if (lines.size() >= 2) {
            m.name = std::string(lines.front());
            m.classifier = std::string(lines.back());
            if (lines.size() > 2) {
                m.description = joined(lines.subspan(1, lines.size() - 2), "\n");
            }
        }
        return m;
    }

    /// draw.io's AWS group shapes (`mxgraph.aws4.group` and `groupCenter`), by their `grIcon`, and
    /// the kind each is. A VPC, an Elastic Beanstalk environment, a Step Functions workflow and an
    /// IoT Greengrass core are their services with children.
    struct GroupIcon {
        std::string_view icon, kind;
    };
    constexpr std::array<GroupIcon, 17> kGroupIcons { {
        { "group_account", "account" },
        { "group_auto_scaling_group", "autoscalinggroup" },
        { "group_availability_zone", "availabilityzone" },
        { "group_aws_cloud", "cloud" },
        { "group_aws_cloud_alt", "cloud" },
        { "group_aws_step_functions_workflow", "stepfunctions" },
        { "group_corporate_data_center", "corporatedatacenter" },
        { "group_ec2_instance_contents", "ec2instancecontents" },
        { "group_elastic_beanstalk", "elasticbeanstalk" },
        { "group_iot_greengrass", "iotgreengrass" },
        { "group_iot_greengrass_deployment", "iotgreengrassdeployment" },
        { "group_on_premise", "servercontents" },
        { "group_region", "region" },
        { "group_security_group", "privatesubnet" }, // or public, by its colour
        { "group_spot_fleet", "spotfleet" },
        { "group_vpc", "vpc" },
        { "group_vpc2", "vpc" },
    } };

    /// The kind an aws shape is another look of (`users`: `person`), or empty.
    std::string_view shape_kind(std::string_view shape)
    {
        for (const AwsName& n : kAws4Names) {
            if (n.shape == shape) {
                return n.kind;
            }
        }
        return { };
    }

    /// What the export writes for a group kind: draw.io's AWS group palette entry's style, after
    /// kGroupCommon.
    struct GroupStyle {
        std::string_view kind, style;
    };
    constexpr std::string_view kGroupCommon
        = "points=[[0,0],[0.25,0],[0.5,0],[0.75,0],[1,0],[1,0.25],[1,0.5],[1,0.75],[1,1],[0.75,1],["
          "0.5,1],[0.25,1],[0,1],[0,"
          "0.75],[0,0.5],[0,0.25]];outlineConnect=0;gradientColor=none;html=1;whiteSpace=wrap;"
          "fontSize=12;fontStyle=0;"
          "container=1;pointerEvents=0;collapsible=0;recursiveResize=0;shape=mxgraph.aws4.";
    constexpr std::array<GroupStyle, 17> kGroupStyles { {
        { "account",
            "group;grIcon=mxgraph.aws4.group_account;strokeColor=#CD2264;fillColor=none;"
            "verticalAlign=top;align=left;"
            "spacingLeft=30;fontColor=#CD2264;dashed=0;" },
        { "autoscalinggroup",
            "groupCenter;grIcon=mxgraph.aws4.group_auto_scaling_group;grStroke=1;strokeColor=#"
            "D86613;fillColor=none;"
            "verticalAlign=top;align=center;fontColor=#D86613;dashed=1;spacingTop=25;" },
        { "cloud",
            "group;grIcon=mxgraph.aws4.group_aws_cloud_alt;strokeColor=#232F3E;fillColor=none;"
            "verticalAlign=top;align=left;"
            "spacingLeft=30;fontColor=#232F3E;dashed=0;" },
        { "corporatedatacenter",
            "group;grIcon=mxgraph.aws4.group_corporate_data_center;strokeColor=#7D8998;fillColor="
            "none;verticalAlign=top;"
            "align=left;spacingLeft=30;fontColor=#5A6C86;dashed=0;" },
        { "ec2instancecontents",
            "group;grIcon=mxgraph.aws4.group_ec2_instance_contents;strokeColor=#D86613;fillColor="
            "none;verticalAlign=top;"
            "align=left;spacingLeft=30;fontColor=#D86613;dashed=0;" },
        { "elasticbeanstalk",
            "group;grIcon=mxgraph.aws4.group_elastic_beanstalk;strokeColor=#D86613;fillColor=none;"
            "verticalAlign=top;"
            "align=left;spacingLeft=30;fontColor=#D86613;dashed=0;" },
        { "iotgreengrass",
            "group;grIcon=mxgraph.aws4.group_iot_greengrass;strokeColor=#7AA116;fillColor=none;"
            "verticalAlign=top;align=left;"
            "spacingLeft=30;fontColor=#3F8624;dashed=0;" },
        { "iotgreengrassdeployment",
            "group;grIcon=mxgraph.aws4.group_iot_greengrass_deployment;strokeColor=#7AA116;"
            "fillColor=none;"
            "verticalAlign=top;align=left;spacingLeft=30;fontColor=#3F8624;dashed=0;" },
        { "privatesubnet",
            "group;grIcon=mxgraph.aws4.group_security_group;grStroke=0;strokeColor=#00A4A6;"
            "fillColor=#E6F6F7;"
            "verticalAlign=top;align=left;spacingLeft=30;fontColor=#147EBA;dashed=0;" },
        { "publicsubnet",
            "group;grIcon=mxgraph.aws4.group_security_group;grStroke=0;strokeColor=#7AA116;"
            "fillColor=#F2F6E8;"
            "verticalAlign=top;align=left;spacingLeft=30;fontColor=#248814;dashed=0;" },
        { "region",
            "group;grIcon=mxgraph.aws4.group_region;strokeColor=#00A4A6;fillColor=none;"
            "verticalAlign=top;align=left;"
            "spacingLeft=30;fontColor=#147EBA;dashed=1;" },
        { "servercontents",
            "group;grIcon=mxgraph.aws4.group_on_premise;strokeColor=#7D8998;fillColor=none;"
            "verticalAlign=top;align=left;"
            "spacingLeft=30;fontColor=#5A6C86;dashed=0;" },
        { "spotfleet",
            "group;grIcon=mxgraph.aws4.group_spot_fleet;strokeColor=#D86613;fillColor=none;"
            "verticalAlign=top;align=left;"
            "spacingLeft=30;fontColor=#D86613;dashed=0;" },
        { "stepfunctions",
            "group;grIcon=mxgraph.aws4.group_aws_step_functions_workflow;strokeColor=#CD2264;"
            "fillColor=none;"
            "verticalAlign=top;align=left;spacingLeft=30;fontColor=#CD2264;dashed=0;" },
        { "vpc",
            "group;grIcon=mxgraph.aws4.group_vpc2;strokeColor=#8C4FFF;fillColor=none;verticalAlign="
            "top;align=left;"
            "spacingLeft=30;fontColor=#AAB7B8;dashed=0;" },
        // Not a group shape: draw.io's palette draws these as plain boxes.
        { "availabilityzone",
            "fillColor=none;strokeColor=#147EBA;dashed=1;verticalAlign=top;fontStyle=0;fontColor=#"
            "147EBA;whiteSpace=wrap;"
            "html=1;" },
        { "securitygroup",
            "fillColor=none;strokeColor=#DD3522;verticalAlign=top;fontStyle=0;fontColor=#DD3522;"
            "whiteSpace=wrap;html=1;" },
    } };
    /// The AWS palette's generic group, dashed grey: the built-in group, or a service holding
    /// others.
    constexpr std::string_view kGenericGroup
        = "fillColor=none;strokeColor=#5A6C86;dashed=1;verticalAlign=top;fontStyle=0;fontColor=#"
          "5A6C86;whiteSpace=wrap;"
          "html=1;";

    /// The group kind a plain box on an AWS page is by its look: draw.io's AWS palette draws the
    /// Availability Zone dashed blue (the older one dashed teal), the security group red, and the
    /// generic group dashed grey, or filled light grey with no outline.
    struct BoxLook {
        std::string_view stroke, fill;
        bool dashed;
        std::string_view kind; // empty: the built-in group, only when it holds something
    };
    constexpr std::array<BoxLook, 8> kBoxLooks { {
        { "#147EBA", "none", true, "availabilityzone" },
        { "#00A4A6", "none", true, "availabilityzone" },
        { "#DD3522", "none", false, "securitygroup" },
        { "#DD344C", "none", false, "securitygroup" },
        { "#5A6C86", "none", true, "" },
        { "#7D8998", "none", true, "" },
        { "#879196", "none", true, "" },
        { "none", "#EFF0F3", false, "" },
    } };

    /// Whether a vertex is a plain box (no shape, or a rectangle), not text or another outline.
    bool plain_box(const Vertex& v)
    {
        const std::string* shape = value_of(*v.style, "shape");
        if (shape && *shape != "rect") {
            return false;
        }
        for (const std::string& n : *v.names) {
            if (n == "text" || n == "ellipse" || n == "swimlane" || n == "group" || n == "rhombus"
                || n == "triangle") {
                return false;
            }
        }
        return true;
    }

    /// The group a label's first words say: "Availability Zone" (or "AZ"), "Security group".
    std::optional<std::string_view> group_word(std::string_view line)
    {
        const std::vector<std::string> words = words_of(line);
        if (words.empty()) {
            return std::nullopt;
        }
        if (words[0] == "az"
            || (words.size() >= 2 && words[0] == "availability" && words[1] == "zone")) {
            return "availabilityzone";
        }
        if (words.size() >= 2 && words[0] == "security" && words[1] == "group") {
            return "securitygroup";
        }
        return std::nullopt;
    }

    /// Whether the vertex has a dashed outline.
    bool dashed(const Vertex& v)
    {
        const std::string* d = value_of(*v.style, "dashed");
        return d && *d == "1";
    }

    /// What a plain box on an AWS page is, and whether it is sure: by its look, or its label's
    /// first words, or a service or resource its label's last line names (a service holding others,
    /// as the export writes it); else a generic group, only when it holds something.
    std::optional<std::pair<Meaning, bool>> box_meaning(
        const Vertex& v, std::span<const std::string_view> lines)
    {
        if (!plain_box(v)) {
            return std::nullopt;
        }
        const std::string* stroke_value = value_of(*v.style, "strokeColor");
        const std::string* fill_value = value_of(*v.style, "fillColor");
        const std::string_view stroke
            = stroke_value ? std::string_view(*stroke_value) : std::string_view();
        const std::string_view fill
            = fill_value ? std::string_view(*fill_value) : std::string_view();
        Meaning m;
        m.group = true;
        const auto look = std::ranges::find_if(kBoxLooks, [&](const BoxLook& l) {
            return ascii_iequals(l.stroke, stroke) && ascii_iequals(l.fill, fill)
                && l.dashed == dashed(v);
        });
        const bool unfilled = ascii_iequals(fill, "none");
        bool sure = false;
        if (look != kBoxLooks.end() && !look->kind.empty()) {
            m.kind = std::string(look->kind);
            sure = true;
        } else if (const auto word = unfilled && !stroke.empty() && !ascii_iequals(stroke, "none")
                ? group_word(lines.empty() ? std::string_view() : lines[0])
                : std::nullopt) {
            m.kind = std::string(*word);
            sure = true;
        } else if (look != kBoxLooks.end()) {
            // A service holding others, as the export writes it: its name over its service, or the
            // service alone (unnamed), which is the service only round what it holds ("Backup"
            // alone is a box's name).
            if (!lines.empty()) {
                if (KindLine named = kind_line_of(lines.back()); named.kind) {
                    m.kind = *named.kind;
                    m.classifier = std::move(named.classifier);
                    m.name = joined(lines.first(lines.size() - 1), "\n");
                    return std::pair { std::move(m), lines.size() >= 2 };
                }
            }
            m.kind = "group";
            m.library = false;
        } else {
            return std::nullopt;
        }
        return std::pair { std::move(m), sure };
    }

    /// The meaning of an AWS group shape (`mxgraph.aws4.group`), by its icon and, for the subnet's
    /// icon, its colour.
    std::optional<Meaning> group_meaning(const Vertex& v)
    {
        const std::string* icon = value_of(*v.style, "grIcon");
        if (!icon) {
            return std::nullopt;
        }
        std::string_view name = *icon;
        if (name.starts_with(kAws4)) {
            name.remove_prefix(kAws4.size());
        }
        const auto it = std::ranges::find(kGroupIcons, name, &GroupIcon::icon);
        if (it == kGroupIcons.end()) {
            return std::nullopt;
        }
        Meaning m;
        m.group = true;
        m.kind = std::string(it->kind);
        if (m.kind == "privatesubnet") {
            const std::string* stroke = value_of(*v.style, "strokeColor");
            const std::string* fill = value_of(*v.style, "fillColor");
            if ((stroke && ascii_iequals(*stroke, "#7AA116"))
                || (fill && ascii_iequals(*fill, "#F2F6E8"))
                || (stroke && ascii_iequals(*stroke, "#248814"))) {
                m.kind = "publicsubnet";
            }
        }
        return m;
    }

} // namespace

Page read_page(std::span<const Vertex> vertices)
{
    Page page;
    auto shape_of = [](const Vertex& v) -> std::string_view {
        const std::string* shape = value_of(*v.style, "shape");
        return shape ? std::string_view(*shape) : std::string_view();
    };
    // A page draws AWS when it draws a shape of draw.io's AWS palettes; only then are its plain
    // boxes read as AWS's groups.
    page.aws = std::ranges::any_of(vertices, [&](const Vertex& v) {
        const std::string_view shape = shape_of(v);
        return shape.starts_with(kAws4) || shape.starts_with(kAws3);
    });
    // The library's tables are built only for a page that needs them.
    if (!page.aws || kinds().by_kind.empty()) {
        return page;
    }
    std::unordered_map<std::string_view, std::vector<std::size_t>> children;
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        children[vertices[i].parent].push_back(i);
    }
    struct Group {
        std::size_t at;
        Meaning meaning;
        bool sure;
    };
    std::vector<Group> groups;
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        const Vertex& v = vertices[i];
        const std::string_view shape = shape_of(v);
        const std::vector<std::string_view> lines = lines_of(v.label);
        std::optional<Meaning> meaning;
        if (shape == "mxgraph.aws4.resourceIcon" || shape == "mxgraph.aws4.productIcon") {
            const std::string* icon
                = value_of(*v.style, shape == "mxgraph.aws4.resourceIcon" ? "resIcon" : "prIcon");
            std::string_view name = icon ? std::string_view(*icon) : std::string_view();
            if (name.starts_with(kAws4)) {
                name.remove_prefix(kAws4.size());
            }
            if (const Category* category = category_icon(name)) {
                meaning = category_meaning(*category, lines);
            } else if (const AwsName* entry = look_up(kAws4Names, name)) {
                meaning = icon_meaning(*entry, lines);
            }
        } else if (shape == "mxgraph.aws4.group" || shape == "mxgraph.aws4.groupCenter") {
            if (auto m = group_meaning(v)) {
                groups.push_back({ i, std::move(*m), true });
            }
            continue;
        } else if (shape.starts_with(kAws4)) {
            if (const AwsName* entry = look_up(kAws4Names, shape.substr(kAws4.size()))) {
                meaning = icon_meaning(*entry, lines);
            }
        } else if (shape.starts_with(kAws3)) {
            if (const AwsName* entry = look_up(kAws3Names, shape.substr(kAws3.size()))) {
                meaning = icon_meaning(*entry, lines);
            }
        } else if (auto box = box_meaning(v, lines)) {
            groups.push_back({ i, std::move(box->first), box->second });
            continue;
        }
        if (meaning) {
            page.meanings.emplace(std::string(v.id), std::move(*meaning));
        }
    }
    if (groups.empty()) {
        return page;
    }
    // What each group holds besides its draw.io children: the boxes beside it (its draw.io
    // siblings) inside its outline.
    std::vector<bool> is_group(vertices.size(), false);
    for (const Group& g : groups) {
        is_group[g.at] = true;
    }
    std::vector<bool> holds(vertices.size(), false);
    for (const auto& [parent, members] : children) {
        std::vector<std::size_t> boxed;
        std::vector<drawio_c4::PageBox> boxes;
        bool any_group = false;
        for (std::size_t i : members) {
            if (!vertices[i].box) {
                continue;
            }
            boxed.push_back(i);
            boxes.push_back(
                { { vertices[i].x, vertices[i].y, vertices[i].width, vertices[i].height },
                    is_group[i] });
            any_group = any_group || is_group[i];
        }
        if (!any_group) {
            continue;
        }
        const std::vector<int> inside = drawio_c4::enclosing(boxes);
        for (std::size_t k = 0; k < boxed.size(); ++k) {
            if (inside[k] >= 0) {
                const std::size_t group = boxed[static_cast<std::size_t>(inside[k])];
                page.holder.emplace(
                    std::string(vertices[boxed[k]].id), std::string(vertices[group].id));
                holds[group] = true;
            }
        }
    }
    for (Group& g : groups) {
        const Vertex& v = vertices[g.at];
        const bool parent = children.contains(v.id);
        // A box that holds nothing is no group; it holds nothing in `holder` either.
        if (g.sure || holds[g.at] || parent) {
            page.meanings.emplace(std::string(v.id), std::move(g.meaning));
        }
    }
    return page;
}

void apply(ElementInit& init, const Meaning& meaning, std::string_view alias)
{
    init.kind = meaning.library ? std::string(alias) + ':' + meaning.kind : meaning.kind;
    if (meaning.name) {
        init.name = *meaning.name;
        const std::string first = init.name.substr(0, init.name.find('\n'));
        init.local = first.empty() ? meaning.shape.value_or(meaning.kind) : first;
        if (init.style) { // the label's lines and runs were draw.io's, not the name's
            init.style->erase("lineFontStyles");
            init.style->erase("fontRuns");
        }
        if (init.properties) {
            init.properties->erase("drawio.label");
        }
    }
    if (meaning.classifier) {
        init.classifiers.push_back(*meaning.classifier);
    }
    if (meaning.description) {
        init.description = *meaning.description;
    }
    if (meaning.category) {
        init.facts.push_back(Fact { "category", { *meaning.category }, FactValueKind::Word });
    }
    // An icon, or one of AWS's groups, is drawn as its kind draws it (AWS's icon, or AWS's outline
    // with its icon in the corner), which is draw.io's look; a generic group keeps its own.
    if (meaning.icon || (meaning.group && meaning.library)) {
        init.shape.reset();
        init.style.reset();
        if (init.properties) {
            init.properties->erase("drawio.style");
            init.properties->erase("drawio.label");
        }
    } else if (!init.shape || *init.shape == "rect" || *init.shape == "rounded") {
        init.shape.reset(); // a group's box is its kind's
    }
    if (meaning.shape) {
        init.shape = std::string(alias) + ':' + *meaning.shape;
    }
    if ((meaning.icon || (meaning.group && meaning.library)) && draws_label(meaning)) {
        drawio_cloud::keep_name_shown(init, meaning.kind);
    }
}

namespace {

    /// draw.io's AWS icon: a service's resource icon (a tile in its category's colour) or a plain
    /// resource shape, as draw.io's palette draws them.
    std::string icon_style(std::string_view name, bool service, std::string_view fill)
    {
        std::string style = "sketch=0;outlineConnect=0;fontColor=#232F3E;gradientColor=none;dashed="
                            "0;verticalLabelPosition=bottom;"
                            "verticalAlign=top;align=center;html=1;fontSize=12;fontStyle=0;aspect="
                            "fixed;fillColor=";
        style += fill;
        if (service) {
            style += ";strokeColor=#ffffff;shape=mxgraph.aws4.resourceIcon;resIcon=mxgraph.aws4.";
        } else {
            style += ";strokeColor=none;pointerEvents=1;shape=mxgraph.aws4.";
        }
        style += name;
        style += ";";
        return style;
    }

} // namespace

std::optional<Cell> vertex_cell(std::string_view kind, std::string_view shape,
    const std::string& name, std::span<const std::string> classifiers,
    const std::optional<std::string>& description, const Facts& facts, bool container)
{
    const Kinds& all = kinds();
    // A shape of the aws library (AWS's users, an alternate icon): its own draw.io shape, when it
    // is a look of the element's kind (or the element has no aws kind); else the kind's.
    if (!shape.empty() && !container && (kind.empty() || shape_kind(shape) == kind)) {
        if (const AwsWrite* write = write_of(kAwsShapeWrites, shape)) {
            const auto s = all.by_shape.find(shape);
            const Category* category = s == all.by_shape.end() ? nullptr : s->second.category;
            return Cell { icon_style(write->name, false, category ? category->fill : kGeneral.fill),
                html_text(name), true };
        }
    }
    if (kind.empty()) {
        return std::nullopt;
    }
    // A group kind, or a service AWS draws as a group, holding others or not.
    if (auto group = std::ranges::find(kGroupStyles, kind, &GroupStyle::kind);
        group != kGroupStyles.end()) {
        const auto k = all.by_kind.find(kind);
        if (container || (k != all.by_kind.end() && k->second.group)) {
            std::string style(
                group->style.starts_with("fillColor=") ? std::string_view() : kGroupCommon);
            style += group->style;
            if (group->style.starts_with("fillColor=") && container) {
                style += "container=1;";
            }
            return Cell { std::move(style), html_text(name), false };
        }
    }
    const Category* category = nullptr;
    std::string kind_line;
    std::string_view kind_label; // the kind's own label, without classifiers
    if (kind == "service") {
        const Fact* fact = nullptr;
        for (const Fact& f : facts) {
            if (f.name == "category") {
                fact = &f;
            }
        }
        if (fact && !fact->values.empty()) {
            if (auto c = std::ranges::find(
                    kCategories, std::string_view(fact->values.back()), &Category::id);
                c != kCategories.end()) {
                category = &*c;
            }
        }
        if (!category) {
            category = &kGeneral;
        }
        if (!classifiers.empty()) {
            kind_line = classifiers.front();
        }
    } else if (auto k = all.by_kind.find(kind); k != all.by_kind.end() && !k->second.group) {
        kind_label = k->second.label;
        kind_line = kind_label;
        // Its classifiers after the kind, as the kind's label draws them ("Amazon RDS: MySQL 8").
        for (std::size_t i = 0; i < classifiers.size(); ++i) {
            kind_line += (i == 0 ? ": " : ", ") + classifiers[i];
        }
        category = k->second.category ? k->second.category : &kGeneral;
    } else {
        return std::nullopt;
    }
    // The label: the name, the description, and the kind's label under them, so the import reads
    // the kind back; a description must name no kind, which the import would take for the kind.
    const AwsWrite* write = kind == "service" ? nullptr : write_of(kAwsKindWrites, kind);
    // aws:service's description reads back only between a name and its service.
    const bool readable = kind != "service" || (!name.empty() && !kind_line.empty());
    const bool described = description && !description->empty() && !container && readable
        && std::ranges::none_of(lines_of(*description),
            [](std::string_view line) { return kind_named(line) != nullptr; });
    std::vector<std::string_view> lines;
    if (!name.empty()) {
        lines.push_back(name);
    } else if (described) {
        lines.push_back(kind_label.empty() ? std::string_view(kind_line) : kind_label);
    }
    if (described) {
        lines.push_back(*description);
    }
    // Where the icon does not say the kind (a category icon, a group), or under a description, the
    // label's last line does; under its own icon a name alone is the label.
    if (!kind_line.empty() && (!write || container || described || !classifiers.empty())) {
        lines.push_back(kind_line);
    }
    const std::string label = html_text(joined(lines, "\n"));
    if (container) {
        return Cell { std::string(kGenericGroup) + "container=1;", label, false };
    }
    if (write) {
        return Cell { icon_style(write->name, write->service, category->fill), label, true };
    }
    // No draw.io shape of its own: its category's icon.
    return Cell { icon_style(category->icon, true, category->fill), label, true };
}

} // namespace dd::io::drawio_aws

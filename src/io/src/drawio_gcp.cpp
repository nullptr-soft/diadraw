#include "drawio_gcp.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <unordered_map>
#include <utility>

#include "diadraw/base/text.hpp"
#include "diadraw/library/builtin.hpp"
#include "drawio_c4.hpp" // enclosing
#include "gcp_import.hpp" // kGcpLibrary

namespace dd::io::drawio_gcp {

namespace {

    using drawio::value_of;
    using drawio_cloud::html_text;
    using drawio_cloud::joined;
    using drawio_cloud::lines_of;
    using drawio_cloud::squeezed;

    /// One of Google's 26 product categories: the gcp:product `category` fact's value, draw.io's
    /// gcp3 category icon, the gcp manifest's `category` and the label draw.io's palette gives it.
    struct Category {
        std::string_view id, gcp3, label, palette;
    };
    constexpr std::array<Category, 26> kCategories { {
        { "agents", "agents", "AI Applications & Agents", "AI Applications\n& Agents" },
        { "aiml", "aimachinelearning", "AI and Machine Learning", "AI & Machine\nLearning" },
        { "businessintelligence", "businessintelligence", "Business Intelligence",
            "Business\nIntelligence" },
        { "collaboration", "collaboration", "Collaboration", "Collaboration" },
        { "compute", "compute", "Compute", "Compute" },
        { "containers", "containers", "Containers", "Containers" },
        { "dataanalytics", "dataanalytics", "Data Analytics", "Data\nAnalytics" },
        { "databases", "databases", "Databases", "Databases" },
        { "developertools", "developer_tools", "Developer Tools", "Developer\nTools" },
        { "devops", "devops", "DevOps", "DevOps" },
        { "hybridmulticloud", "hybridmulticloud", "Hybrid and Multicloud", "Hybrid &\nMulticloud" },
        { "integrationservices", "integrationservices", "Integration Services",
            "Integration\nServices" },
        { "managementtools", "managementtools", "Management Tools", "Management\nTools" },
        { "mapsgeospatial", "mapsgeospatial", "Maps and Geospatial", "Maps &\nGeospatial" },
        { "marketplace", "marketplace", "Google Cloud Marketplace", "Google Cloud\nMarketplace" },
        { "mediaservices", "mediaservices", "Media Services", "Media\nServices" },
        { "migration", "migration", "Migration", "Migration" },
        { "mixedreality", "mixedreality", "Mixed Reality", "Mixed\nReality" },
        { "networking", "networking", "Networking", "Networking" },
        { "observability", "observability", "Observability", "Observability" },
        { "operations", "operations", "Operations", "Operations" },
        { "securityidentity", "securityidentity", "Security and Identity", "Security\nIdentity" },
        { "serverless", "serverlesscomputing", "Serverless Computing", "Serverless\nComputing" },
        { "storage", "storage", "Storage", "Storage" },
        { "web3", "web3", "Web3", "Web3" },
        { "webmobile", "webmobile", "Web and Mobile", "Web and\nMobile" },
    } };

    /// A draw.io shape name and the gcp kind it is.
    using Name = std::pair<std::string_view, std::string_view>;

    /// draw.io's gcp3 core product icons (`mxgraph.gcp3.cloudsql`), each its product. The export
    /// writes the first of a kind.
    constexpr std::array<Name, 19> kGcp3Products { {
        { "aihypercomputer", "aihypercomputer" },
        { "alloydb", "alloydb" },
        { "anthos", "anthos" },
        { "apigee", "apigee" },
        { "bigquery", "bigquery" },
        { "cloud_storage", "cloudstorage" },
        { "cloudrun", "cloudrun" },
        { "cloudspanner", "spanner" },
        { "cloudsql", "cloudsql" },
        { "computeengine", "computeengine" },
        { "distributedcloud", "distributedcloud" },
        { "gke", "gke" },
        { "hyperdisk", "hyperdisk" },
        { "looker", "looker" },
        { "mandiant", "mandiant" },
        { "secops", "secops" },
        { "securitycommandcenter", "securitycommandcenter" },
        { "threatintelligence", "threatintelligence" },
        { "vertexai", "vertexai" },
    } };

    /// draw.io's gcp2 product icons (`mxgraph.gcp2.cloud_sql`), sorted by name. Its other icons
    /// (devices, generic pictograms, service cards) name no product.
    constexpr std::array<Name, 84> kGcp2Products { {
        { "ai_hub", "aihub" },
        { "api_analytics", "apianalytics" },
        { "apigee_api_platform", "apigee" },
        { "app_engine", "appengine" },
        { "automl_natural_language", "automlnaturallanguage" },
        { "automl_tables", "automltables" },
        { "automl_translation", "automltranslation" },
        { "automl_video_intelligence", "automlvideointelligence" },
        { "automl_vision", "automlvision" },
        { "beyondcorp", "beyondcorp" },
        { "big_query", "bigquery" },
        { "bigquery", "bigquery" },
        { "cloud_apis", "cloudapis" },
        { "cloud_armor", "cloudarmor" },
        { "cloud_automl", "automl" },
        { "cloud_bigtable", "bigtable" },
        { "cloud_cdn", "cloudcdn" },
        { "cloud_code", "cloudcode" },
        { "cloud_composer", "cloudcomposer" },
        { "cloud_data_catalog", "datacatalog" },
        { "cloud_data_fusion", "clouddatafusion" },
        { "cloud_dataflow", "dataflow" },
        { "cloud_dataprep", "dataprep" },
        { "cloud_dataproc", "dataproc" },
        { "cloud_datastore", "datastore" },
        { "cloud_deployment_manager", "clouddeploymentmanager" },
        { "cloud_dns", "clouddns" },
        { "cloud_endpoints", "cloudendpoints" },
        { "cloud_filestore", "filestore" },
        { "cloud_firestore", "firestore" },
        { "cloud_firewall_rules", "cloudfirewallrules" },
        { "cloud_functions", "cloudfunctions" },
        { "cloud_iam", "iam" },
        { "cloud_load_balancing", "cloudloadbalancing" },
        { "cloud_memorystore", "memorystore" },
        { "cloud_monitoring", "cloudmonitoring" },
        { "cloud_nat", "cloudnat" },
        { "cloud_natural_language_api", "cloudnaturallanguageapi" },
        { "cloud_network", "cloudnetwork" },
        { "cloud_pubsub", "pubsub" },
        { "cloud_router", "cloudrouter" },
        { "cloud_routes", "routes" },
        { "cloud_run", "cloudrun" },
        { "cloud_scheduler", "cloudscheduler" },
        { "cloud_security_command_center", "securitycommandcenter" },
        { "cloud_security_scanner", "cloudsecurityscanner" },
        { "cloud_service_mesh", "servicemesh" },
        { "cloud_spanner", "spanner" },
        { "cloud_speech_api", "speechtotext" },
        { "cloud_sql", "cloudsql" },
        { "cloud_storage", "cloudstorage" },
        { "cloud_tasks", "cloudtasks" },
        { "cloud_text_to_speech", "texttospeech" },
        { "cloud_tools_for_powershell", "toolsforpowershell" },
        { "cloud_tpu", "cloudtpu" },
        { "cloud_translation_api", "cloudtranslationapi" },
        { "cloud_vision_api", "cloudvisionapi" },
        { "cloud_vpn", "cloudvpn" },
        { "compute_engine", "computeengine" },
        { "container_builder", "cloudbuild" },
        { "container_engine", "gke" },
        { "container_optimized_os", "containeroptimizedos" },
        { "container_registry", "containerregistry" },
        { "data_loss_prevention_api", "datalosspreventionapi" },
        { "data_studio", "lookerstudio" },
        { "dedicated_interconnect", "cloudinterconnect" },
        { "developer_portal", "developerportal" },
        { "dialogflow_enterprise_edition", "dialogflowes" },
        { "error_reporting", "errorreporting" },
        { "genomics", "genomics" },
        { "gpu", "cloudgpu" },
        { "identity_aware_proxy", "identityawareproxy" },
        { "key_management_service", "kms" },
        { "load_balancing", "cloudloadbalancing" },
        { "partner_interconnect", "partnerinterconnect" },
        { "persistent_disk", "persistentdisk" },
        { "premium_network_tier", "premiumnetworktier" },
        { "profiler", "profiler" },
        { "recommendations_ai", "recommendationsai" },
        { "security_key_enforcement", "securitykeyenforcement" },
        { "stackdriver", "observability" },
        { "trace", "trace" },
        { "transfer_appliance", "transferappliance" },
        { "virtual_private_cloud", "vpc" },
    } };

    /// draw.io's first Google Cloud set, by the last part of the shape's name (`cloud_sql` in its
    /// `mxgraph.gcp` section), sorted.
    constexpr std::array<Name, 38> kGcp1Products { {
        { "app_engine", "appengine" },
        { "beyondcorp", "beyondcorp" },
        { "bigquery", "bigquery" },
        { "cloud_apis", "cloudapis" },
        { "cloud_bigtable", "bigtable" },
        { "cloud_cdn", "cloudcdn" },
        { "cloud_dataflow", "dataflow" },
        { "cloud_dataprep", "dataprep" },
        { "cloud_dataproc", "dataproc" },
        { "cloud_datastore", "datastore" },
        { "cloud_dns", "clouddns" },
        { "cloud_endpoints", "cloudendpoints" },
        { "cloud_firewall_rules", "cloudfirewallrules" },
        { "cloud_functions", "cloudfunctions" },
        { "cloud_iam", "iam" },
        { "cloud_interconnect", "cloudinterconnect" },
        { "cloud_load_balancing", "cloudloadbalancing" },
        { "cloud_network", "cloudnetwork" },
        { "cloud_pubsub", "pubsub" },
        { "cloud_router", "cloudrouter" },
        { "cloud_routes", "routes" },
        { "cloud_spanner", "spanner" },
        { "cloud_sql", "cloudsql" },
        { "cloud_storage", "cloudstorage" },
        { "cloud_tools_for_powershell", "toolsforpowershell" },
        { "cloud_vpn", "cloudvpn" },
        { "compute_engine", "computeengine" },
        { "container_engine", "gke" },
        { "container_optimized_os", "containeroptimizedos" },
        { "container_registry", "containerregistry" },
        { "data_studio", "lookerstudio" },
        { "error_reporting", "errorreporting" },
        { "genomics", "genomics" },
        { "gpu", "cloudgpu" },
        { "persistent_disk", "persistentdisk" },
        { "security_key_enforcement", "securitykeyenforcement" },
        { "stackdriver", "observability" },
        { "trace", "trace" },
    } };

    /// The kind a sorted table gives a name, or none.
    template <std::size_t N>
    std::optional<std::string_view> look_up(const std::array<Name, N>& table, std::string_view name)
    {
        const auto it = std::ranges::lower_bound(table, name, { }, &Name::first);
        if (it == table.end() || it->first != name) {
            return std::nullopt;
        }
        return it->second;
    }

    /// The gcp library's products, read once from the table of its kinds (no parse of the library):
    /// each product kind's label and category, and the kind each way of writing a product's name
    /// finds.
    struct Products {
        struct Product {
            std::string label;
            std::string_view category; // a kCategories id
        };
        std::unordered_map<std::string, Product> by_kind;
        std::unordered_map<std::string, std::string> by_name; // squeezed name → kind
    };

    /// The products of the gcp library, read once.
    const Products& products()
    {
        static const Products all = [] {
            Products out;
            const auto kinds = library::builtin_kind_infos(kGcpLibrary);
            for (const library::BuiltinKindInfo& kind : kinds) {
                if (kind.label.empty()) {
                    continue;
                }
                const auto cat = std::ranges::find(kCategories, kind.category, &Category::label);
                if (cat == kCategories.end()) {
                    continue; // a boundary, gcp:product: no product
                }
                out.by_kind.emplace(
                    kind.id, Products::Product { std::string(kind.label), cat->id });
            }
            // A product's label first, then the ways people shorten or lengthen it: without
            // "Google" or "Google Cloud" ("Kubernetes Engine"), with "Cloud" before it ("Cloud
            // Dataflow", "Cloud Pub/Sub"), and its id ("GKE", "IAM"). A name two products could
            // have keeps the first. In the manifest's order, so a name two products could have
            // finds the same one everywhere.
            std::vector<std::string> ids;
            for (const library::BuiltinKindInfo& kind : kinds) {
                if (std::string id(kind.id); out.by_kind.contains(id)) {
                    ids.push_back(std::move(id));
                }
            }
            for (const std::string& id : ids) {
                out.by_name.try_emplace(squeezed(out.by_kind.at(id).label), id);
            }
            for (const std::string& id : ids) {
                const Products::Product& p = out.by_kind.at(id);
                std::string key = squeezed(p.label);
                for (std::string_view prefix : { "googlecloud", "google" }) {
                    if (key.starts_with(prefix)) {
                        key.erase(0, prefix.size());
                        break;
                    }
                }
                if (key.empty()) {
                    continue;
                }
                out.by_name.try_emplace(key, id);
                out.by_name.try_emplace("cloud" + key, id);
                out.by_name.try_emplace("google" + key, id);
                out.by_name.try_emplace("googlecloud" + key, id);
                out.by_name.try_emplace(id, id);
            }
            return out;
        }();
        return all;
    }

    /// The product a name names, or none.
    const std::string* product_named(std::string_view text)
    {
        const std::string key = squeezed(text);
        if (key.empty()) {
            return nullptr;
        }
        const auto& names = products().by_name;
        const auto it = names.find(key);
        return it == names.end() ? nullptr : &it->second;
    }

    /// The category a label names, by Google's or draw.io's palette's label ("Data\nAnalytics").
    const Category* category_named(std::string_view text)
    {
        const std::string key = squeezed(text);
        for (const Category& c : kCategories) {
            if (key == squeezed(c.label) || key == squeezed(c.palette)) {
                return &c;
            }
        }
        return nullptr;
    }

    /// A line without the brackets round it: draw.io's cards write "(Data Warehouse)" under a name.
    std::string_view unbracketed(std::string_view line)
    {
        if (line.size() >= 2 && line.front() == '(' && line.back() == ')') {
            return trim(line.substr(1, line.size() - 2));
        }
        return line;
    }

    /// Where in a label a product is named: the whole label (none), else the last line after the
    /// first that names one, alone or with the line before it ("Cloud Load" "Balancing").
    struct Named {
        std::string kind;
        std::optional<std::pair<std::size_t, std::size_t>>
            lines; // first and last; none for the whole label
    };

    /// What a label says beside a product: its first line the name, its lines other than the
    /// product's the description. A label that is only the product names nothing: the kind draws
    /// it.
    void read_name(Meaning& m, std::span<const std::string_view> lines, const Named& named)
    {
        if (!named.lines) {
            m.name = std::string();
            return;
        }
        // A first line that is the product itself names nothing either (the export writes an
        // unnamed product with a description so).
        const auto own = products().by_kind.find(m.kind);
        const bool is_product
            = own != products().by_kind.end() && squeezed(lines[0]) == squeezed(own->second.label);
        m.name = is_product ? std::string() : std::string(lines[0]);
        std::vector<std::string_view> rest;
        for (std::size_t i = 1; i < lines.size(); ++i) {
            if (i < named.lines->first || i > named.lines->second) {
                rest.push_back(unbracketed(lines[i]));
            }
        }
        if (!rest.empty()) {
            m.description = joined(rest, "\n");
        }
    }

    /// The product a label names (Named), or none. `want`, when given, is the only product that
    /// counts.
    std::optional<Named> find_product(
        std::span<const std::string_view> lines, const std::string* want = nullptr)
    {
        auto fits = [&](const std::string* found) { return found && (!want || *found == *want); };
        if (lines.empty()) {
            return std::nullopt;
        }
        if (const std::string* whole = product_named(joined(lines, " ")); fits(whole)) {
            return Named { *whole, std::nullopt };
        }
        for (std::size_t k = lines.size() - 1; k >= 1; --k) {
            if (const std::string* one = product_named(lines[k]); fits(one)) {
                return Named { *one, std::pair { k, k } };
            }
            if (k >= 2) {
                if (const std::string* two = product_named(joined(lines.subspan(k - 1, 2), " "));
                    fits(two)) {
                    return Named { *two, std::pair { k - 1, k } };
                }
            }
        }
        return std::nullopt;
    }

    /// A product of `kind`, read from a label (read_name) or not.
    Meaning product_meaning(std::string kind)
    {
        Meaning m;
        m.kind = std::move(kind);
        m.product = true;
        return m;
    }

    /// The product a product's icon with this label is: its own (`kind`), with what the label says
    /// beside it; the label stays the name when it does not name the product.
    Meaning icon_meaning(std::string_view kind, std::span<const std::string_view> lines)
    {
        Meaning m = product_meaning(std::string(kind));
        const std::string want(kind);
        if (auto named = find_product(lines, &want)) {
            read_name(m, lines, *named);
        }
        return m;
    }

    /// A category icon (gcp3's) with this label: the product its label names; else gcp:product of
    /// the category, unnamed when the label is the category's (draw.io's palette entry), else read
    /// as a card's label: its first line the name, its last (of two or more) the product
    /// (classifier), the lines between the description.
    Meaning category_meaning(const Category& category, std::span<const std::string_view> lines)
    {
        if (auto named = find_product(lines)) {
            Meaning m = product_meaning(named->kind);
            read_name(m, lines, *named);
            return m;
        }
        Meaning m = product_meaning("product");
        m.category = std::string(category.id);
        if (lines.empty() || category_named(joined(lines, " "))) {
            m.name = std::string();
        } else if (lines.size() >= 2) {
            // As a card: the first line the name, the last the product, those between the
            // description.
            m.name = std::string(lines.front());
            m.classifier = std::string(lines.back());
            if (lines.size() > 2) {
                std::vector<std::string_view> between;
                for (std::string_view line : lines.subspan(1, lines.size() - 2)) {
                    between.push_back(unbracketed(line));
                }
                m.description = joined(between, "\n");
            }
        }
        return m;
    }

    /// The product a draw.io Google Cloud icon's shape name is, or a category icon's category.
    struct Icon {
        std::optional<std::string_view> kind;
        const Category* category = nullptr;
    };
    /// The product or category of an icon, by the shape's name in any of draw.io's three sets of
    /// Google Cloud icons.
    std::optional<Icon> icon_of(std::string_view shape)
    {
        if (shape.starts_with("mxgraph.gcp3.")) {
            const std::string_view name = shape.substr(13);
            for (const Name& n : kGcp3Products) {
                if (n.first == name) {
                    return Icon { n.second };
                }
            }
            for (const Category& c : kCategories) {
                if (c.gcp3 == name) {
                    return Icon { std::nullopt, &c };
                }
            }
            return std::nullopt;
        }
        if (shape.starts_with("mxgraph.gcp2.")) {
            if (auto kind = look_up(kGcp2Products, shape.substr(13))) {
                return Icon { kind };
            }
            return std::nullopt;
        }
        if (shape.starts_with("mxgraph.gcp.")) {
            if (auto kind = look_up(kGcp1Products, shape.substr(shape.rfind('.') + 1))) {
                return Icon { kind };
            }
        }
        return std::nullopt;
    }

    /// draw.io's Google Cloud zone fills: the boundary kind each is, or a group with a tag.
    struct ZoneFill {
        std::string_view fill, kind;
        bool library = true;
        std::string_view tag;
    };
    constexpr std::array<ZoneFill, 13> kZoneFills { {
        { "#ECEFF1", "region", true, "" },
        { "#FFF3E0", "zone", true, "" },
        { "#EDE7F6", "subnet", true, "" },
        { "#F9FBE7", "instancegroup", true, "" },
        { "#E0F7FA", "instancegroup", true, "" }, // Replica Pool
        { "#E8F5E9", "pod", true, "" },
        { "#FCE4EC", "gke", true, "" }, // Kubernetes cluster
        { "#F6F6F6", "project", true, "" }, // or the cloud: its logo or label says so
        { "#E3F2FD", "group", false, "" }, // Logical Grouping of Services / Instances
        { "#EFEBE9", "group", false, "on-premises" },
        { "#E8EAF6", "group", false, "account" },
        { "#FBE9E7", "group", false, "firewall" },
        { "NONE", "group", false, "optional" }, // Optional Component: dashed blue, unfilled
    } };

    /// A zone's label's first words, as the kind they say ("Zone 1", "Region: us-east1").
    constexpr std::array<Name, 9> kZoneWords { {
        { "region", "region" },
        { "zone", "zone" },
        { "project", "project" },
        { "subnetwork", "subnet" },
        { "subnet", "subnet" },
        { "instancegroup", "instancegroup" },
        { "replicapool", "instancegroup" },
        { "pod", "pod" },
        { "kubernetescluster", "gke" },
    } };

    /// The kind a zone's label's first words say: its first word, or its first two run together
    /// (`Instance Group 2`), as a whole word, so "Podcast" is no pod.
    std::optional<std::string_view> zone_word(std::string_view line)
    {
        std::array<std::string, 2> words;
        std::size_t count = 0;
        for (char c : line) {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
                words[count].push_back(ascii_lower(c));
            } else if (!words[count].empty() && ++count == words.size()) {
                break;
            }
        }
        if (words[0].empty()) {
            return std::nullopt;
        }
        const std::string both = words[0] + words[1];
        for (const Name& w : kZoneWords) {
            if (w.first == words[0] || (!words[1].empty() && w.first == both)) {
                return w.second;
            }
        }
        return std::nullopt;
    }

    /// Whether a vertex is drawn as draw.io's Google Cloud zones are: a plain filled box with no
    /// outline (or the optional component's dashed blue one), no shadow.
    enum class Look { None, Zone, Optional };
    /// How the vertex looks as a zone: not like one, like a zone, or like an optional component.
    Look zone_look(const Vertex& v)
    {
        const std::string* shape = value_of(*v.style, "shape");
        if (shape && *shape != "rect") {
            return Look::None;
        }
        for (const std::string& n : *v.names) {
            if (n == "text" || n == "ellipse" || n == "swimlane" || n == "group") {
                return Look::None;
            }
        }
        const std::string* shadow = value_of(*v.style, "shadow");
        if (shadow && *shadow == "1") {
            return Look::None;
        }
        const std::string* stroke = value_of(*v.style, "strokeColor");
        const std::string* dashed = value_of(*v.style, "dashed");
        const bool optional
            = stroke && ascii_iequals(*stroke, "#4284F3") && dashed && *dashed == "1";
        if (optional) {
            return Look::Optional;
        }
        return stroke && *stroke == "none" ? Look::Zone : Look::None;
    }

} // namespace

Page read_page(std::span<const Vertex> vertices)
{
    Page page;
    auto shape_of = [](const Vertex& v) -> std::string_view {
        const std::string* shape = value_of(*v.style, "shape");
        return shape ? std::string_view(*shape) : std::string_view();
    };
    // A page draws Google Cloud when it draws a shape of draw.io's Google Cloud palettes (an icon,
    // a pictogram, the Google Cloud logo). Only then are its pictures, zones and path colours read:
    // a picture captioned "Trace" on another page is a picture.
    page.google = std::ranges::any_of(
        vertices, [&](const Vertex& v) { return shape_of(v).starts_with("mxgraph.gcp"); });
    // The library's tables are built only for a page that needs them.
    if (!page.google || products().by_kind.empty()) {
        return page;
    }
    // The vertices each draw.io cell holds, and where each vertex is.
    std::unordered_map<std::string_view, std::vector<std::size_t>> children;
    std::unordered_map<std::string_view, std::size_t> by_id;
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        children[vertices[i].parent].push_back(i);
        by_id.try_emplace(vertices[i].id, i);
    }
    // Icons first: an icon of draw.io's Google Cloud palettes on its own, or a card's (a box with
    // no label holding only an icon, or only a picture whose label names a product).
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        const Vertex& v = vertices[i];
        const std::string_view shape = shape_of(v);
        const std::optional<Icon> icon = icon_of(shape);
        if (!icon && shape != "image") {
            continue;
        }
        const std::vector<std::string_view> lines = lines_of(v.label);
        std::optional<Meaning> meaning;
        if (icon) {
            meaning = icon->kind ? icon_meaning(*icon->kind, lines)
                                 : category_meaning(*icon->category, lines);
        } else if (auto named = find_product(lines)) {
            meaning = product_meaning(named->kind);
            read_name(*meaning, lines, *named);
        }
        if (!meaning) {
            continue;
        }
        // On a card: the card is the product, and the icon is read into it.
        const auto siblings = children.find(v.parent);
        const Vertex* card = nullptr;
        if (const auto parent = by_id.find(v.parent);
            parent != by_id.end() && siblings != children.end() && siblings->second.size() == 1) {
            const Vertex& c = vertices[parent->second];
            const std::string_view outline = shape_of(c);
            const bool box
                = outline.empty() || outline == "rect" || outline == "mxgraph.gcp2.doubleRect";
            if (box && trim(c.label).empty()) {
                card = &c;
            }
        }
        if (card) {
            if (!meaning->name) {
                meaning->name = joined(lines, "\n"); // the icon's label is the card's
            }
            page.absorbed.emplace(std::string(v.id), std::string(card->id));
            page.meanings.insert_or_assign(std::string(card->id), std::move(*meaning));
        } else if (shape != "image") { // a picture on its own is a picture
            page.meanings.emplace(std::string(v.id), std::move(*meaning));
        }
    }
    // Zones: by their fill, else by their label's first words or a product their label's last
    // line names, else a group when they hold something.
    struct Zone {
        std::size_t at;
        Meaning meaning;
        bool sure; // by its fill or label; else only when it holds something
    };
    std::vector<Zone> zones;
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        const Vertex& v = vertices[i];
        if (page.meanings.contains(v.id) || page.absorbed.contains(v.id)) {
            continue;
        }
        const Look look = zone_look(v);
        const std::string* fill_value = value_of(*v.style, "fillColor");
        if (look == Look::None || !fill_value) {
            continue;
        }
        const std::string_view fill = *fill_value;
        // Only the optional component's dashed blue outline is unfilled; another unfilled box is
        // none.
        if (ascii_iequals(fill, "none") != (look == Look::Optional)) {
            continue;
        }
        const std::vector<std::string_view> lines = lines_of(v.label);
        Meaning m;
        m.zone = true;
        bool sure = false;
        if (auto by_fill = std::ranges::find_if(
                kZoneFills, [&](const ZoneFill& z) { return ascii_iequals(z.fill, fill); });
            by_fill != kZoneFills.end()) {
            m.kind = std::string(by_fill->kind);
            m.library = by_fill->library;
            if (!by_fill->tag.empty()) {
                m.tag = std::string(by_fill->tag);
            }
            sure = true;
        } else if (const auto word = zone_word(lines.empty() ? std::string_view() : lines[0])) {
            m.kind = std::string(*word);
            sure = true;
        } else if (lines.size() >= 2) {
            if (const std::string* product = product_named(lines.back())) {
                m.kind = *product;
                m.name = joined(std::span(lines).first(lines.size() - 1), "\n");
                sure = true;
            }
        }
        if (m.kind.empty()) {
            if (lines.empty()) {
                continue;
            }
            m.kind = "group";
            m.library = false;
        }
        zones.push_back({ i, std::move(m), sure });
    }
    // The Google Cloud logo on a zone of Google's grey says the zone is the cloud, not a project.
    for (Zone& z : zones) {
        const Vertex& v = vertices[z.at];
        const auto inside = children.find(v.id);
        bool logo = false;
        if (inside != children.end()) {
            for (std::size_t c : inside->second) {
                if (shape_of(vertices[c]) == "mxgraph.gcp2.google_cloud_platform") {
                    page.absorbed.emplace(std::string(vertices[c].id), std::string(v.id));
                    logo = true;
                }
            }
        }
        if (z.meaning.kind == "project" && (logo || squeezed(v.label).starts_with("googlecloud"))) {
            z.meaning.kind = "cloud";
        }
    }
    if (zones.empty()) {
        return page;
    }
    // What each zone holds: the boxes beside it (its draw.io siblings) inside its outline.
    std::vector<bool> is_zone(vertices.size(), false);
    for (const Zone& z : zones) {
        is_zone[z.at] = true;
    }
    std::vector<bool> holds(vertices.size(), false);
    for (const auto& [parent, members] : children) {
        std::vector<std::size_t> boxed;
        std::vector<drawio_c4::PageBox> boxes;
        bool any_zone = false;
        for (std::size_t i : members) {
            if (!vertices[i].box || page.absorbed.contains(vertices[i].id)) {
                continue;
            }
            boxed.push_back(i);
            boxes.push_back(
                { { vertices[i].x, vertices[i].y, vertices[i].width, vertices[i].height },
                    is_zone[i] });
            any_zone = any_zone || is_zone[i];
        }
        if (!any_zone) {
            continue;
        }
        const std::vector<int> inside = drawio_c4::enclosing(boxes);
        for (std::size_t k = 0; k < boxed.size(); ++k) {
            if (inside[k] >= 0) {
                const std::size_t zone = boxed[static_cast<std::size_t>(inside[k])];
                page.holder.emplace(
                    std::string(vertices[boxed[k]].id), std::string(vertices[zone].id));
                holds[zone] = true;
            }
        }
    }
    for (Zone& z : zones) {
        const Vertex& v = vertices[z.at];
        const auto inside = children.find(v.id);
        const bool parent = inside != children.end()
            && std::ranges::any_of(inside->second,
                [&](std::size_t c) { return !page.absorbed.contains(vertices[c].id); });
        // A box that holds nothing is no group (and holds nothing in `holder`).
        if (z.sure || holds[z.at] || parent) {
            page.meanings.emplace(std::string(v.id), std::move(z.meaning));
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
        init.local = first.empty() ? meaning.kind : first;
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
    if (meaning.tag) {
        if (!init.tags) {
            init.tags.emplace();
        }
        init.tags->push_back(*meaning.tag);
    }
    if (meaning.category) {
        init.facts.push_back(Fact { "category", { *meaning.category }, FactValueKind::Word });
    }
    if (meaning.product) {
        if (drawio_cloud::draws_kind_label(kGcpLibrary, meaning.kind)) {
            drawio_cloud::keep_name_shown(init, meaning.kind);
        }
        init.shape.reset();
        init.style.reset();
        if (init.properties) {
            init.properties->erase("drawio.style");
            init.properties->erase("drawio.label");
        }
    } else if (!init.shape || *init.shape == "rect" || *init.shape == "rounded") {
        init.shape.reset(); // a zone's box is its kind's
    }
}

std::vector<std::string> line_tags(const Values& style)
{
    std::vector<std::string> tags;
    const std::string* stroke = value_of(style, "strokeColor");
    const std::string_view colour = stroke ? std::string_view(*stroke) : std::string_view();
    const std::string* dashed = value_of(style, "dashed");
    const bool blue = ascii_iequals(colour, "#4284F3"), grey = ascii_iequals(colour, "#9E9E9E");
    if (grey) {
        tags.emplace_back("secondary");
    }
    if ((blue || grey) && dashed && *dashed == "1") {
        tags.emplace_back("optional");
    }
    if (ascii_iequals(colour, "#34A853")) {
        tags.emplace_back("success");
    }
    if (ascii_iequals(colour, "#EA4335")) {
        tags.emplace_back("failure");
    }
    return tags;
}

namespace {

    /// draw.io's Google Cloud zone, filled `fill`, as its palette draws one.
    std::string zone_style(std::string_view fill, bool container)
    {
        std::string style = "shape=rect;strokeColor=none;strokeWidth=2;shadow=0;gradientColor=none;"
                            "fontColor=#757575;align=left;html=1;"
                            "fontStyle=0;spacingTop=3;fillColor=";
        style += fill;
        style += ";verticalAlign=top;fontSize=10;spacingLeft=10;spacing=0;whiteSpace=wrap;";
        if (container) {
            style += "container=1;";
        }
        return style;
    }

} // namespace

std::optional<Cell> vertex_cell(std::string_view kind, const std::string& name,
    std::span<const std::string> classifiers, const std::optional<std::string>& description,
    const Facts& facts, bool container)
{
    // A boundary kind: Google's zone, the cloud with its logo.
    if (auto fill = std::ranges::find(kZoneFills, kind, &ZoneFill::kind);
        fill != kZoneFills.end() && fill->library) {
        if (kind != "gke") {
            return Cell { zone_style(fill->fill, container), html_text(name), { } };
        }
    }
    if (kind == "cloud") {
        return Cell { zone_style("#F6F6F6", container),
            html_text(name.empty() ? std::string("Google Cloud") : name),
            "shape=mxgraph.gcp2.google_cloud_platform;fillColor=#F6F6F6;strokeColor=none;shadow=0;"
            "gradientColor=none;" };
    }
    const auto& by_kind = products().by_kind;
    const Category* category = nullptr;
    std::string product_line;
    std::string_view icon;
    if (kind == "product") {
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
        if (!classifiers.empty()) {
            product_line = classifiers.front();
        }
    } else if (auto p = by_kind.find(std::string(kind)); p != by_kind.end()) {
        product_line = p->second.label;
        // by_kind holds only kinds of a known category (products()).
        const auto c = std::ranges::find(kCategories, p->second.category, &Category::id);
        category = c == kCategories.end() ? nullptr : &*c;
        for (const Name& n : kGcp3Products) {
            if (n.second == kind) {
                icon = n.first;
                break;
            }
        }
    } else {
        return std::nullopt;
    }
    // A product holding others (a VPC, a GKE cluster) is a zone, its label its name over the
    // product.
    std::vector<std::string_view> lines;
    // gcp:product's label is its name over its product: a description needs both to read back, and
    // must name no product, which the import would take for the product.
    auto names_product = [](std::string_view text) {
        return std::ranges::any_of(
            lines_of(text), [](std::string_view line) { return product_named(line) != nullptr; });
    };
    const bool described = description && !description->empty() && !container
        && (kind != "product"
            || (!name.empty() && !product_line.empty() && !names_product(*description)));
    // A description goes under a name: an unnamed product with one is named by its product.
    if (!name.empty()) {
        lines.push_back(name);
    } else if (described) {
        lines.push_back(product_line);
    }
    if (described) {
        lines.push_back(*description);
    }
    if (!product_line.empty() && (name != product_line || container || described)) {
        lines.push_back(product_line);
    }
    // A product named as its product reads back unnamed, as the kind draws its product anyway.
    const std::string label = html_text(joined(lines, "\n"));
    if (container) {
        return Cell { zone_style(kind == "gke" ? "#FCE4EC" : "#E3F2FD", true), label, { } };
    }
    if (icon.empty() && category) {
        icon = category->gcp3;
    }
    if (icon.empty()) { // gcp:product of no category: draw.io's blank card
        return Cell { "rounded=1;absoluteArcSize=1;arcSize=2;fillColor=#ffffff;strokeColor=#dddddd;"
                      "shadow=1;strokeWidth=1;"
                      "whiteSpace=wrap;html=1;",
            label, { } };
    }
    std::string style
        = "sketch=0;html=1;verticalAlign=top;labelPosition=center;verticalLabelPosition=bottom;"
          "align=center;fontSize=11;"
          "fontStyle=0;fontColor=#000000;aspect=fixed;pointerEvents=1;shape=mxgraph.gcp3.";
    style += icon;
    // Google's core icons are drawn in their own colours, its category icons in grey.
    style += std::ranges::any_of(kGcp3Products, [&](const Name& n) { return n.first == icon; })
        ? ";fillColor=#4285f4;"
        : ";fillColor=#9aa0a6;";
    return Cell { std::move(style), label, { } };
}

} // namespace dd::io::drawio_gcp

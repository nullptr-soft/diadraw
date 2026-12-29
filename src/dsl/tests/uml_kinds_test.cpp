// The uml library's kinds beyond classes and use cases draw in their notation: keywords over the
// name, marks on the outline, containers in their kind's drawing and keyword dependencies with
// their keyword on the line. The older spellings of the same things get a warning.

#include <gtest/gtest.h>

#include <limits>
#include <string>
#include <utility>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace uml_kinds_test {

using namespace dd;

namespace {

    constexpr auto npos = std::string::npos;

    std::string svg_of(const std::string& source)
    {
        return test::render_with_libraries(test::parsed_model(source), "default");
    }

    /// The SVG of a node or a line; a failure when it is not drawn.
    std::string item(const std::string& svg, const char* cls, const std::string& id)
    {
        std::string out = test::item_svg(svg, cls, id);
        EXPECT_FALSE(out.empty()) << "no " << cls << " " << id << "\n" << svg;
        return out;
    }
    std::string node(const std::string& svg, const std::string& id)
    {
        return item(svg, "dd-node", id);
    }
    /// A line by its id as the SVG escapes it (`a-&gt;b`).
    std::string line(const std::string& svg, const std::string& id)
    {
        return item(svg, "dd-edge", id);
    }

    /// The `x` or `y` of the text `name` in a node's SVG; NaN, with a failure, when it is not
    /// there.
    double text_coord(const std::string& n, const std::string& name, char axis)
    {
        const auto at = n.find(">" + name + "</text>");
        const std::string key = std::string(" ") + axis + "=\"";
        const auto attr = at == npos ? npos : n.rfind(key, at);
        if (attr == npos) {
            ADD_FAILURE() << "no " << axis << " for " << name << " in\n" << n;
            return std::numeric_limits<double>::quiet_NaN();
        }
        return std::stod(n.substr(attr + key.size()));
    }

    const std::string kOpen = "\xC2\xAB", kClose = "\xC2\xBB";

} // namespace

TEST(UmlKinds, EveryKindIsInTheLibrary)
{
    const auto& kinds = library::builtin_kind_ids("uml");
    EXPECT_EQ(kinds.size(), 55u);
    for (const char* k : { "datatype", "enumeration", "signal", "component", "package", "node",
             "artifact", "shallowhistory", "decision", "terminate", "action", "acceptevent",
             "inputpin", "partition" }) {
        EXPECT_TRUE(kinds.count(k)) << k;
    }
    const auto& lines = library::builtin_relationship_kind_ids("uml");
    EXPECT_EQ(lines.size(), 25u);
    for (const char* k : { "associates", "imports", "extends", "includes", "transition",
             "controlflow", "interrupts" }) {
        EXPECT_TRUE(lines.count(k)) << k;
    }
}

TEST(UmlKinds, ClassifierKindsAreClassBoxesHeadedByTheirKeyword)
{
    std::string svg = svg_of(R"(import "uml" as u
model {
  money = u:datatype "Money"
  colour = u:enumeration "Colour" classifier "flags"
  placed = u:signal "Placed"
}
)");
    EXPECT_TRUE(test::contains(node(svg, "money"), kOpen + "dataType" + kClose)) << svg;
    // The classifiers follow the keyword.
    EXPECT_TRUE(test::contains(node(svg, "colour"), kOpen + "enumeration, flags" + kClose)) << svg;
    // A class box has a compartment line even without members.
    EXPECT_TRUE(test::contains(node(svg, "placed"), "<path d=\"M")) << svg;
}

TEST(UmlKinds, EveryUmlKindWritesItsKeywordAndClassifiersOverTheName)
{
    std::string svg = svg_of(R"(import "uml" as uml
model {
  war = uml:artifact "shop.war"
  phone = uml:device "Phone" classifier "iOS"
  box = uml:action "Pack" classifier "manual"
}
)");
    const std::string war = node(svg, "war");
    const auto keyword = war.find(kOpen + "artifact" + kClose);
    ASSERT_NE(keyword, npos) << war;
    ASSERT_NE(war.find(">shop.war<"), npos) << war;
    EXPECT_LT(keyword, war.find(">shop.war<")) << war;
    // The keyword line lists the classifiers, so they are not drawn again in brackets.
    EXPECT_TRUE(test::contains(node(svg, "phone"), kOpen + "device, iOS" + kClose)) << svg;
    EXPECT_FALSE(test::contains(node(svg, "phone"), "[iOS]")) << svg;
    // A kind without a keyword draws its classifiers in angle quotes too, as UML does.
    const std::string box = node(svg, "box");
    ASSERT_NE(box.find(kOpen + "manual" + kClose), npos) << box;
    EXPECT_LT(box.find(kOpen + "manual" + kClose), box.find(">Pack<")) << box;
    EXPECT_FALSE(test::contains(box, "[manual]")) << box;
}

TEST(UmlKinds, AContainerDrawsItsClassifiersAsALeafDoes)
{
    std::string svg = svg_of(R"(import "uml" as uml
model {
  leaf = uml:package "Leaf" classifier "framework"
  shop = uml:package "Shop" classifier "framework" {
    q = uml:class "Quote"
  }
  srv = uml:device "Server" {
    jvm = uml:executionenvironment "JVM"
  }
}
)");
    EXPECT_TRUE(test::contains(node(svg, "leaf"), kOpen + "framework" + kClose)) << svg;
    const std::string shop = node(svg, "shop");
    EXPECT_TRUE(test::contains(shop, kOpen + "framework" + kClose)) << shop;
    // The keyword is a line of its own in the small font, over the name.
    EXPECT_TRUE(test::contains(shop, ">Shop</text>")) << shop;
    EXPECT_FALSE(test::contains(shop, "stroke-dasharray")) << shop; // a folder, not a boundary
    const std::string srv = node(svg, "srv");
    ASSERT_NE(srv.find(kOpen + "device" + kClose + "</text>"), npos) << srv;
    EXPECT_LT(srv.find(kOpen + "device" + kClose), srv.find(">Server</text>")) << srv;
}

/// The y of the `n`th rect in a node's SVG; NaN, with a failure, when it has fewer.
double rect_y(const std::string& svg, int n)
{
    std::size_t at = 0;
    for (int i = 0; i <= n && at != npos; ++i) {
        at = svg.find("<rect ", i == 0 ? 0 : at + 1);
    }
    const std::size_t y = at == npos ? npos : svg.find(" y=\"", at);
    if (y == npos) {
        ADD_FAILURE() << "no rect " << n << " in " << svg;
        return std::numeric_limits<double>::quiet_NaN();
    }
    return std::stod(svg.substr(y + 4));
}

/// How far below the body of the folder `pkg` its member `kid` stands in the view `view`.
double gap_under_tab(
    const std::string& source, const char* view, const std::string& pkg, const std::string& kid)
{
    const std::string svg = test::render_with_libraries(test::parsed_model(source), view);
    // The folder's body is its second rect, under the tab.
    return rect_y(node(svg, kid), 0) - rect_y(node(svg, pkg), 1);
}

TEST(UmlKinds, APackageKeepsItsPaddingBelowItsTab)
{
    // With a keyword line («profile») in the tab as without one, and with its name in a larger
    // font.
    const std::string model = R"(import "uml" as uml
model {
  shop = uml:package "Shop" {
    c = uml:class "Cart"
  }
  prof = uml:profile "Profiles" {
    s = uml:class "Stereo"
  }
  big = uml:package "Big" {
    b = uml:class "Bag"
  }
  g = uml:package "Group"
  x = uml:class "Member" in g
}
style big { fontSize 28 }
)";
    for (const auto& [pkg, kid] : { std::pair { "shop", "shop.c" }, { "prof", "prof.s" },
             { "big", "big.b" }, { "g", "x" } }) {
        EXPECT_NEAR(gap_under_tab(model + "view v {\n  include **\n}\n", "v", pkg, kid), 20, 0.01)
            << pkg;
    }
    // A fixed layout wraps the package round its pinned member the same way.
    EXPECT_NEAR(gap_under_tab(model
                        + "view v {\n  include **\n  layout fixed\n  pin shop.c at 100, 100 size "
                          "120, 60\n}\n",
                    "v", "shop", "shop.c"),
        20, 0.01);
}

TEST(UmlKinds, AContainersBodyTakesItsBodyFill)
{
    std::string svg = svg_of(R"(import "uml" as uml
model {
  plain = uml:package "Plain" {
    a = uml:class "A"
  }
  shop = uml:package "Shop" {
    q = uml:class "Quote"
  }
  srv = uml:node "Server" {
    jvm = uml:executionenvironment "JVM"
  }
  bare = uml:package "Bare" {
    b = uml:class "B"
  }
  st = uml:state "Busy" {
    inner = uml:state "Inner"
  }
}

style st {
  bodyFill "#00aaaa"
}

style shop {
  fill "#ff0000"
  bodyFill "#00ff00"
}

style srv {
  bodyFill "#0000ff"
}

style bare {
  bodyFill none
}
)");
    // Without one the body is unfilled, so what it holds shows; the tab takes the fill.
    const std::string plain = node(svg, "plain");
    EXPECT_TRUE(test::contains(plain, "fill=\"none\"")) << plain;
    // The tab keeps the fill and the body under it takes the bodyFill.
    const std::string shop = node(svg, "shop");
    ASSERT_NE(shop.find("fill=\"#ff0000\""), npos) << shop;
    ASSERT_NE(shop.find("fill=\"#00ff00\""), npos) << shop;
    EXPECT_LT(shop.find("fill=\"#ff0000\""), shop.find("fill=\"#00ff00\"")) << shop;
    EXPECT_FALSE(test::contains(shop, "fill=\"none\" stroke")) << shop;
    // A node's box is its body.
    EXPECT_TRUE(test::contains(node(svg, "srv"), "fill=\"#0000ff\"")) << svg;
    // So is a state's rounded box, the line under its name left unfilled.
    const std::string st = node(svg, "st");
    EXPECT_TRUE(test::contains(st, "fill=\"#00aaaa\"")) << st;
    const auto divider = st.find("<path d=\"M");
    ASSERT_NE(divider, npos) << st;
    EXPECT_FALSE(test::contains(st.substr(divider), "#00aaaa")) << st;
    // `none` leaves it unfilled, as without one.
    EXPECT_TRUE(test::contains(node(svg, "bare"), "fill=\"none\"")) << svg;
}

TEST(UmlKinds, PseudostatesAndActionsDrawTheirMarks)
{
    std::string svg = svg_of(R"(import "uml" as uml
model {
  h = uml:shallowhistory
  hh = uml:deephistory
  x = uml:terminate
  j = uml:junction
  send = uml:sendsignal "Notify"
  wait = uml:accepttime "1 hour"
}
)");
    EXPECT_TRUE(test::contains(node(svg, "h"), ">H</text>")) << svg;
    EXPECT_TRUE(test::contains(node(svg, "hh"), ">H*</text>")) << svg;
    const std::string x = node(svg, "x");
    EXPECT_TRUE(test::contains(x, "<path")) << x;
    EXPECT_FALSE(test::contains(x, "<circle")) << x; // a cross, not its base circle
    // A junction is solid in the text colour, as an initial node is.
    const std::string j = node(svg, "j");
    const auto fill = j.find("fill=\"");
    const auto stroke = j.find("stroke=\"");
    ASSERT_NE(fill, npos);
    ASSERT_NE(stroke, npos);
    EXPECT_EQ(j.substr(fill + 6, 7), j.substr(stroke + 8, 7)) << j;
    EXPECT_TRUE(test::contains(node(svg, "send"), "<polygon")) << svg;
    // An hourglass with its name underneath.
    EXPECT_TRUE(test::contains(node(svg, "wait"), "<polygon")) << svg;
    EXPECT_TRUE(test::contains(node(svg, "wait"), ">1 hour</text>")) << svg;
}

TEST(UmlKinds, MarksStayOutOfTinyBoxes)
{
    std::string tiny = test::render_with_libraries(test::parsed_model(R"(import "uml" as uml
model {
  c = uml:component "C"
  r = uml:callbehavior "R"
}
view tiny {
  include *
  layout fixed
  pin c at 0, 0 size 4, 4
  pin r at 20, 0 size 4, 4
}
)"),
        "tiny");
    // No icon or rake: only the outline and the name.
    for (const char* id : { "c", "r" }) {
        const std::string n = test::item_svg(tiny, "dd-node", id);
        ASSERT_FALSE(n.empty()) << tiny;
        EXPECT_EQ(n.find("<path"), npos) << n;
    }
}

TEST(UmlKinds, AShapeOfItsOwnDrawsWithoutTheKindsMarks)
{
    std::string svg = svg_of(R"(import "uml" as uml
model {
  send = uml:sendsignal "Notify"
}
style send { shape rect }
)");
    const std::string send = node(svg, "send");
    EXPECT_TRUE(test::contains(send, "<rect")) << send;
    EXPECT_FALSE(test::contains(send, "<polygon")) << send;
}

TEST(UmlKinds, AStyleBlockPlacesTheLabelAsAnInlineStyleDoes)
{
    Model model = test::parsed_model(R"(import "uml" as uml
model {
  mark = uml:accepttime "stop"
  late = uml:accepttime "over"
  box = process "Box"
}
style late { verticalLabelPosition top }
style box { verticalLabelPosition bottom }
view v {
  include *
  layout fixed
  pin mark at 0, 100
  pin late at 100, 100
  pin box at 200, 100 size 120, 40
}
)");
    std::string svg = test::render_with_libraries(model, "v");
    auto text_y = [&](const std::string& id, const std::string& name) {
        return text_coord(node(svg, id), name, 'y');
    };
    // The time event's kind puts its name under it, 32 high; a block puts another one over it, and
    // a box's under it.
    EXPECT_GT(text_y("mark", "stop"), 132);
    EXPECT_LT(text_y("late", "over"), 100);
    EXPECT_GT(text_y("box", "Box"), 140);
}

// A pin and an entry or exit point are ports: drawn on their owner's edge with their name outside
// it, and their owner stays the box it is.
TEST(UmlKinds, PinsAndEntryAndExitPointsArePorts)
{
    Model model = test::parsed_model(R"(import "uml" as uml
model {
  ship = uml:action "Ship" {
    order = uml:inputpin "order"
    parcel = uml:outputpin "parcel"
  }
  idle = uml:state "Idle" {
    wake = uml:entrypoint "wake"
    leave = uml:exitpoint "leave"
  }
}
style ship.order { side west }
style ship.parcel { side east }
style idle.wake { side west }
style idle.leave { side east }
view v {
  include *
  layout fixed
  pin ship at 100, 100 size 120, 60
  pin idle at 100, 300 size 120, 60
}
)");
    const std::string svg = test::render_with_libraries(model, "v");
    EXPECT_FALSE(test::contains(node(svg, "ship"), "stroke-dasharray")) << node(svg, "ship");
    auto text_x = [&](const std::string& id, const std::string& name) {
        return text_coord(node(svg, id), name, 'x');
    };
    EXPECT_LT(text_x("ship.order", "order"), 95);
    EXPECT_GT(text_x("ship.parcel", "parcel"), 225);
    EXPECT_LT(text_x("idle.wake", "wake"), 95);
    EXPECT_GT(text_x("idle.leave", "leave"), 225);
    // Each keeps its kind's drawing: 12 across the edge, a circle, an arrow or a cross.
    EXPECT_TRUE(test::contains(node(svg, "ship.order"), "x=\"94\"")) << node(svg, "ship.order");
    EXPECT_TRUE(test::contains(node(svg, "ship.parcel"), "<path")) << node(svg, "ship.parcel");
    EXPECT_TRUE(test::contains(node(svg, "idle.wake"), "<ellipse")
        || test::contains(node(svg, "idle.wake"), "<circle"))
        << node(svg, "idle.wake");
    EXPECT_TRUE(test::contains(node(svg, "idle.leave"), "<path")) << node(svg, "idle.leave");
}

TEST(UmlKinds, APinOrAPointOutsideAnElementOrHoldingOneIsAnError)
{
    const auto first = [](const std::string& body) {
        const auto parsed = dsl::parse("import \"uml\"\nmodel {\n" + body + "}\n");
        return parsed.diagnostics.empty() ? std::string() : parsed.diagnostics[0].message;
    };
    for (const std::string kind :
        { "uml:inputpin", "uml:outputpin", "uml:entrypoint", "uml:exitpoint" }) {
        EXPECT_EQ(first("p = " + kind + "\n"),
            "\"" + kind
                + "\" is a kind of port, which sits on an element's edge: declare it in that "
                  "element's body, as `api = component { p = "
                + kind + " }`");
        EXPECT_EQ(first("a = process { p = " + kind + " { q = process } }\n"),
            "A port holds nothing: declare what is in its braces beside it");
    }
}

TEST(UmlKinds, AKeyThatPlacesAShapesLabelWarnsOnAPort)
{
    const auto said = [](const std::string& blocks) {
        std::vector<std::string> out;
        for (const auto& d :
            dsl::parse("import \"uml\"\nkind mine = uml:inputpin { }\nmodel {\n"
                       "  a = uml:action { p = uml:inputpin\n q = port\n m = mine }\n}\n"
                + blocks)
                .diagnostics) {
            out.push_back(d.message);
        }
        return out;
    };
    const auto warns = [](const std::string& name, const std::string& key) {
        return std::vector<std::string> { "\"" + name + "\" is a port, so its name does not go by "
            + key + ": it is beside the port, or inside its owner with `labelAt inside`" };
    };
    EXPECT_EQ(said("style uml:inputpin { verticalLabelPosition top }\n"),
        warns("uml:inputpin", "verticalLabelPosition"));
    EXPECT_EQ(said("style a.p { labelPosition left }\n"), warns("a.p", "labelPosition"));
    EXPECT_EQ(said("style a.q { labelPosition left }\n"), warns("a.q", "labelPosition"));
    EXPECT_EQ(said("style mine { labelPosition left }\n"), warns("mine", "labelPosition"));
    // One drawn as another shape keeps a port's size and its name beside it; an action is no port.
    EXPECT_EQ(said("style a.q {\n shape ellipse\n verticalLabelPosition top\n}\n"),
        warns("a.q", "verticalLabelPosition"));
    EXPECT_EQ(said("style a { verticalLabelPosition top }\n").size(), 0U);
    for (const std::string key : { "align left", "verticalAlign top", "spacingLeft 20" }) {
        EXPECT_EQ(said("style a.p { " + key + " }\n"), warns("a.p", key.substr(0, key.find(' '))));
    }
    EXPECT_EQ(said("theme t { style uml:inputpin { labelPosition left } }\n"),
        warns("uml:inputpin", "labelPosition"));
    EXPECT_EQ(said("style port { labelPosition left }\n"),
        (std::vector<std::string> { "A port's name does not go by labelPosition: it is beside the "
                                    "port, or inside its owner with `labelAt inside`" }));
    // Nor does a kind's block place the label of a port it, or a block of its own, gives a shape.
    const std::vector<std::string> port_warning { "A port's name does not go by labelPosition: it "
                                                  "is beside the port, or inside its owner with "
                                                  "`labelAt inside`" };
    EXPECT_EQ(said("style port {\n shape ellipse\n labelPosition left\n}\n"), port_warning);
    EXPECT_EQ(
        said("style port { labelPosition left }\nstyle a.q { shape ellipse }\n"), port_warning);
}

TEST(UmlKinds, KeywordDependenciesWriteTheirKeywordThenTheirClassifiers)
{
    std::string svg = svg_of(R"(import "uml" as uml
model {
  a = uml:package "A"
  b = uml:package "B"
  c = uml:usecase "C"
  d = uml:usecase "D"
  a -[uml:imports]-> b
  a -[uml:merges]-> b classifier "deep"
  c -[uml:includes]-> d "always"
  c -[uml:associates]-> d
}
)");
    EXPECT_TRUE(test::contains(line(svg, "a-&gt;b"), kOpen + "import" + kClose)) << svg;
    EXPECT_TRUE(test::contains(line(svg, "a-&gt;b#2"), kOpen + "merge, deep" + kClose)) << svg;
    // Under the label.
    const std::string inc = line(svg, "c-&gt;d");
    ASSERT_NE(inc.find(">always<"), npos) << inc;
    ASSERT_NE(inc.find(kOpen + "include" + kClose), npos) << inc;
    EXPECT_LT(inc.find(">always<"), inc.find(kOpen + "include" + kClose)) << inc;
    EXPECT_FALSE(test::contains(line(svg, "c-&gt;d#2"), kOpen)) << svg;
}

TEST(UmlKinds, LayoutMakesRoomForAKeyword)
{
    Model model = test::parsed_model(R"(import "uml" as uml
model {
  c = uml:usecase "C"
  d = uml:usecase "D"
  c -[uml:includes]-> d "always"
}
)");
    Geometry g = test::layout_with_libraries(model, "default");
    const EdgeRoute* route = g.edges.find("c->d");
    ASSERT_TRUE(route);
    ASSERT_TRUE(route->label);
    EXPECT_GE(route->label->height, 30); // the label and the keyword under it
}

TEST(UmlKinds, LayoutMakesRoomForTheKeywordOfALineOnALine)
{
    Model model = test::parsed_model(R"(import "uml" as uml
model {
  c = uml:usecase "C"
  d = uml:usecase "D"
  e = uml:usecase "E"
  go = c -> d
  e -[uml:includes]-> go "always"
  e -[uml:extends]-> go
}
)");
    Geometry g = test::layout_with_libraries(model, "default");
    auto route_of = [&](std::string_view kind) -> const EdgeRoute* {
        for (const auto& r : model.relationships) {
            if (r.source.element == "e" && r.kind == kind) {
                return g.edges.find(r.id);
            }
        }
        return nullptr;
    };
    const EdgeRoute* labelled = route_of("uml:includes");
    const EdgeRoute* keyword_only = route_of("uml:extends");
    ASSERT_TRUE(labelled && keyword_only);
    ASSERT_TRUE(labelled->label);
    EXPECT_GE(labelled->label->height, 30); // the label and the keyword under it
    ASSERT_TRUE(keyword_only->label); // the keyword alone
}

TEST(UmlKinds, AnInterruptingEdgeHasALightningBolt)
{
    std::string svg = svg_of(R"(import "uml" as uml
model {
  a = uml:action "A"
  b = uml:flowfinal
  a -[uml:interrupts]-> b
  a -[uml:controlflow]-> b
}
)");
    auto paths = [](const std::string& s) {
        std::size_t n = 0;
        for (auto at = s.find("<path"); at != std::string::npos; at = s.find("<path", at + 1)) {
            ++n;
        }
        return n;
    };
    EXPECT_EQ(paths(line(svg, "a-&gt;b")), paths(line(svg, "a-&gt;b#2")) + 1) << svg;
}

TEST(UmlKinds, AClassifierThatAKindSaysIsTheOldSpelling)
{
    auto r = dsl::parse(R"(import "uml" as u
model {
  colour = u:class "Colour" classifier "enumeration"
  money = u:class "Money" classifier "entity"
  phone = u:node "Phone" classifier "Device"
  war = u:artifact "shop.war" classifier "artifact"
  a = u:usecase "A"
  b = u:usecase "B"
  a -[u:depends]-> b classifier "Include"
  a -[u:depends]-> b classifier "call"
  a -[u:extends]-> b classifier "extend"
}
)");
    const auto warnings = test::warnings(r);
    ASSERT_EQ(warnings.size(), 5u) << ::testing::PrintToString(warnings);
    EXPECT_TRUE(test::contains(warnings[0], "write u:enumeration")) << warnings[0];
    EXPECT_TRUE(test::contains(warnings[1], "write u:device")) << warnings[1];
    EXPECT_TRUE(test::contains(warnings[2], "draws already")) << warnings[2];
    EXPECT_TRUE(test::contains(warnings[3], "write -[u:includes]->")) << warnings[3];
    EXPECT_TRUE(test::contains(warnings[4], "draws already")) << warnings[4];
}

TEST(UmlKinds, AKindDeclaredOnAUmlKindIsCheckedAsItsRoot)
{
    auto r = dsl::parse(R"(import "uml" as uml
kind phone = uml:node { }
kind dev = uml:device { }
kind uses = uml:depends { }
kind mobile = phone { }
model {
  p = phone "Phone" classifier "device"
  d = dev "Desk" classifier "device"
  p -[uses]-> d classifier "include"
  m = mobile "Mobile" classifier "device"
}
)");
    const auto warnings = test::warnings(r);
    ASSERT_EQ(warnings.size(), 4u) << ::testing::PrintToString(warnings);
    EXPECT_TRUE(test::contains(warnings[0], "kind phone = uml:device")) << warnings[0];
    EXPECT_TRUE(test::contains(warnings[1], "the keyword dev draws already")) << warnings[1];
    EXPECT_TRUE(test::contains(warnings[2], "kind uses = uml:includes")) << warnings[2];
    // Along a chain, the kind that sits on the uml kind is the one to build on another.
    EXPECT_TRUE(test::contains(warnings[3], "kind phone = uml:device")) << warnings[3];
}

TEST(UmlKinds, AClassifierOnAKindOfAnUnusedLibraryIsLeftToTheUnknownKindWarning)
{
    auto r = dsl::parse(R"(model {
  colour = uml:class "Colour" classifier "enumeration"
}
)");
    for (const auto& w : test::warnings(r)) {
        EXPECT_FALSE(test::contains(w, "leave the classifier out")) << w;
    }
}

TEST(UmlKinds, AnEmptyPartitionHasItsNameInItsHeader)
{
    std::string svg = test::render_with_libraries(test::parsed_model(R"(import "uml" as uml
model {
  lane = uml:partition "Warehouse"
}
view v {
  include *
  layout fixed
  pin lane at 0, 0 size 200, 120
}
)"),
        "v");
    // The kind puts its name at the top, in the header, rather than across the header's line.
    EXPECT_LT(text_coord(node(svg, "lane"), "Warehouse", 'y'), 26) << svg;
}

TEST(UmlKinds, SignalActionsKeepTheirTextOffThePointAndTheNotch)
{
    std::string svg = test::render_with_libraries(test::parsed_model(R"(import "uml" as uml
model {
  send = uml:sendsignal "S"
  wait = uml:acceptevent "W"
}
view v {
  include *
  layout fixed
  pin send at 0, 0 size 100, 40
  pin wait at 200, 0 size 100, 40
}
)"),
        "v");
    auto text_x = [&](const std::string& id, const std::string& name) {
        return text_coord(node(svg, id), name, 'x');
    };
    EXPECT_LT(text_x("send", "S"), 50); // left of the middle, away from the point
    EXPECT_GT(text_x("wait", "W"), 250); // right of the middle, away from the notch
}

// ── Provided and required interfaces: a ball, a socket, a ball in a socket ──

constexpr const char* kAssembly = R"dd(import "uml" as uml

model {
  shop = component "Shop" {
    pay = port
  }
  billing = component "Billing" {
    api = port
  }
  ipayment = uml:interface "IPayment"
  billing.api -[uml:provides]-> ipayment
  shop.pay -[uml:requires]-> ipayment
}

view main {
  include *
  layout layered direction right
}
)dd";

TEST(UmlInterfaces, ABallInASocketWhenProvidedAndRequired)
{
    const std::string svg = test::render_with_libraries(test::parsed_model(kAssembly), "main");
    // The interface is the ball; the socket round it is the requiring line's, which is plain.
    const std::string ball = node(svg, "ipayment");
    EXPECT_NE(ball.find("<circle"), npos) << ball;
    EXPECT_EQ(ball.find("dd-socket"), npos) << ball;
    const std::string requires_line = line(svg, "shop.pay-&gt;ipayment");
    EXPECT_NE(requires_line.find("class=\"dd-socket\""), npos) << requires_line;
    EXPECT_EQ(requires_line.find("stroke-dasharray"), npos) << requires_line;
    EXPECT_EQ(requires_line.find("marker-end"), npos) << requires_line;
    const std::string provides_line = line(svg, "billing.api-&gt;ipayment");
    EXPECT_EQ(provides_line.find("dd-socket"), npos) << provides_line;
}

TEST(UmlInterfaces, TheBallInASocketComesBetweenItsTwoEnds)
{
    const Geometry g = test::layout_with_libraries(test::parsed_model(kAssembly), "main");
    const Box* billing = g.nodes.find("billing");
    const Box* shop = g.nodes.find("shop");
    const Box* ipayment = g.nodes.find("ipayment");
    ASSERT_TRUE(billing && shop && ipayment);
    EXPECT_LT(billing->x, ipayment->x);
    EXPECT_LT(ipayment->x, shop->x);
    // The requiring line still runs as written, from its port to the interface.
    const EdgeRoute* route = g.edges.find("shop.pay->ipayment");
    ASSERT_TRUE(route && route->points.size() >= 2);
    EXPECT_GT(route->points.front().x, route->points.back().x);
}

TEST(UmlInterfaces, ASocketAloneWhenOnlyRequired)
{
    const std::string svg = svg_of(R"dd(import "uml" as uml

model {
  shop = component "Shop"
  ipayment = uml:interface "IPayment"
  shop -[uml:requires]-> ipayment
}
)dd");
    const std::string socket = node(svg, "ipayment");
    EXPECT_NE(socket.find("class=\"dd-socket\""), npos) << socket;
    EXPECT_EQ(socket.find("<circle"), npos) << socket;
    EXPECT_EQ(line(svg, "shop-&gt;ipayment").find("stroke-dasharray"), npos) << svg;
}

TEST(UmlInterfaces, AnInterfaceDrawnAsABoxIsRealized)
{
    const std::string svg = svg_of(R"dd(import "uml" as uml

model {
  billing = component "Billing"
  ipayment = uml:interface "IPayment"
    method "pay(amount)"
  billing -[uml:provides]-> ipayment
}
)dd");
    const std::string provides_line = line(svg, "billing-&gt;ipayment");
    EXPECT_NE(provides_line.find("stroke-dasharray"), npos) << provides_line;
    EXPECT_NE(provides_line.find("marker-end"), npos) << provides_line;
    EXPECT_EQ(svg.find("dd-socket"), npos) << svg;
}

TEST(UmlInterfaces, ALineThatProvidesOrRequiresEndsAtAnInterface)
{
    const auto r = dsl::parse(R"dd(import "uml" as uml

kind api = uml:interface {}
kind offers = uml:provides {}

model {
  billing = component "Billing"
  ledger = uml:class "Ledger"
  ipayment = api "IPayment"
  link = billing -[uml:depends]-> ledger
  billing -[offers]-> ledger
  billing -[uml:requires]-> ipayment
  ledger -[uml:requires]-> link
}
)dd");
    EXPECT_TRUE(test::errors(r).empty()) << testing::PrintToString(test::errors(r));
    const auto warnings = test::warnings(r);
    ASSERT_EQ(warnings.size(), 2u) << testing::PrintToString(warnings);
    // In the kind the line was written with.
    EXPECT_NE(warnings[0].find("A -[offers]-> line ends at the interface it provides, drawn as a "
                               "ball there, but ledger "
                               "is not one: end it at a uml:interface"),
        npos)
        << warnings[0];
    EXPECT_NE(warnings[1].find("socket there, but the line link is not one"), npos) << warnings[1];
}

TEST(UmlInterfaces, RequirersFromOneSideShareASocket)
{
    // Two requirers under the ball share one socket; one above it has its own.
    const std::string svg = test::render_with_libraries(test::parsed_model(R"dd(import "uml" as uml

model {
  billing = component "Billing"
  shop = component "Shop"
  admin = component "Admin"
  ipayment = uml:interface "IPayment"
  billing -[uml:provides]-> ipayment
  shop -[uml:requires]-> ipayment
  admin -[uml:requires]-> ipayment
}

view main {
  include *
  layout layered direction down
}
)dd"),
        "main");
    std::size_t sockets = 0;
    for (auto at = svg.find("class=\"dd-socket\""); at != npos;
        at = svg.find("class=\"dd-socket\"", at + 1)) {
        ++sockets;
    }
    EXPECT_EQ(sockets, 1u) << svg;
    // The name moves out of the lines' way under the ball: above it, where Billing's line is, so
    // beside it.
    const std::string ball = node(svg, "ipayment");
    EXPECT_NE(ball.find("text-anchor=\"start\""), npos) << ball;
}

TEST(UmlInterfaces, ARequiringLineEndsOnTheSocket)
{
    const auto model = test::parsed_model(kAssembly);
    const Geometry g = test::layout_with_libraries(model, "main");
    const Box* ipayment = g.nodes.find("ipayment");
    ASSERT_NE(ipayment, nullptr);
    const std::string svg = test::render_with_libraries(model, "main");
    const std::string requires_line = line(svg, "shop.pay-&gt;ipayment");
    // The path ends 5 out from the ball, on the socket: its last x is right of the ball's edge.
    const auto d = requires_line.find(" d=\"");
    ASSERT_NE(d, npos) << requires_line;
    const std::string path = requires_line.substr(d + 4, requires_line.find('"', d + 4) - d - 4);
    const auto last = path.find_last_of("LM ");
    const double end_x = std::stod(path.substr(last + 1));
    EXPECT_NEAR(end_x, ipayment->x + ipayment->width + 5, 0.5) << path;
}

TEST(UmlInterfaces, ALineToABoxIsLaidOutAsWritten)
{
    // Only a line to a ball or a socket is laid out from the interface: a box is ranked as the line
    // runs.
    const Geometry g = test::layout_with_libraries(test::parsed_model(R"dd(import "uml" as uml

model {
  shop = component "Shop"
  billing = component "Billing"
  ipayment = uml:interface "IPayment"
    method "pay(amount)"
  billing -[uml:provides]-> ipayment
  shop -[uml:requires]-> ipayment
}

view main {
  include *
  layout layered direction right
}
)dd"),
        "main");
    const Box* shop = g.nodes.find("shop");
    const Box* ipayment = g.nodes.find("ipayment");
    ASSERT_TRUE(shop && ipayment);
    EXPECT_LT(shop->x, ipayment->x);
}

TEST(UmlInterfaces, ADeclaredKindsKeysGoOverTheInterfacesLook)
{
    const std::string svg = svg_of(R"dd(import "uml" as uml

kind uses = uml:requires { dashed true }

model {
  shop = component "Shop"
  billing = component "Billing"
  ipayment = uml:interface "IPayment"
  billing -[uml:provides]-> ipayment
  shop -[uses]-> ipayment
}
)dd");
    EXPECT_NE(line(svg, "shop-&gt;ipayment").find("stroke-dasharray"), npos) << svg;
}

} // namespace uml_kinds_test

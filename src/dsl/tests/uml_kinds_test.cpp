// The uml library's kinds beyond classes and use cases draw in their notation: keywords over the
// name, marks on the outline, containers in their kind's drawing and keyword dependencies with
// their keyword on the line. The older spellings of the same things get a warning.

#include <gtest/gtest.h>

#include <limits>
#include <string>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace uml_kinds_test {

using namespace dd;

namespace {

constexpr auto npos = std::string::npos;

std::string svg_of(const std::string& source) {
  return test::render_with_libraries(test::parsed_model(source), "default");
}

/// The SVG of a node or a line; a failure when it is not drawn.
std::string item(const std::string& svg, const char* cls, const std::string& id) {
  std::string out = test::item_svg(svg, cls, id);
  EXPECT_FALSE(out.empty()) << "no " << cls << " " << id << "\n" << svg;
  return out;
}
std::string node(const std::string& svg, const std::string& id) { return item(svg, "dd-node", id); }
/// A line by its id as the SVG escapes it (`a-&gt;b`).
std::string line(const std::string& svg, const std::string& id) { return item(svg, "dd-edge", id); }

/// The `x` or `y` of the text `name` in a node's SVG; NaN, with a failure, when it is not there.
double text_coord(const std::string& n, const std::string& name, char axis) {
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

}  // namespace

TEST(UmlKinds, EveryKindIsInTheLibrary) {
  const auto& kinds = library::builtin_kind_ids("uml");
  EXPECT_EQ(kinds.size(), 55u);
  for (const char* k : {"datatype", "enumeration", "signal", "component", "package", "node", "artifact",
                        "shallowhistory", "decision", "terminate", "action", "acceptevent", "inputpin", "partition"})
    EXPECT_TRUE(kinds.count(k)) << k;
  const auto& lines = library::builtin_relationship_kind_ids("uml");
  EXPECT_EQ(lines.size(), 25u);
  for (const char* k : {"associates", "imports", "extends", "includes", "transition", "controlflow", "interrupts"})
    EXPECT_TRUE(lines.count(k)) << k;
}

TEST(UmlKinds, ClassifierKindsAreClassBoxesHeadedByTheirKeyword) {
  std::string svg = svg_of(R"(use "uml@^1" as u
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

TEST(UmlKinds, EveryUmlKindWritesItsKeywordAndClassifiersOverTheName) {
  std::string svg = svg_of(R"(use "uml@^1" as uml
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

TEST(UmlKinds, AContainerDrawsItsClassifiersAsALeafDoes) {
  std::string svg = svg_of(R"(use "uml@^1" as uml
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
  EXPECT_FALSE(test::contains(shop, "stroke-dasharray")) << shop;  // a folder, not a boundary
  const std::string srv = node(svg, "srv");
  ASSERT_NE(srv.find(kOpen + "device" + kClose + "</text>"), npos) << srv;
  EXPECT_LT(srv.find(kOpen + "device" + kClose), srv.find(">Server</text>")) << srv;
}

TEST(UmlKinds, AContainersBodyTakesItsBodyFill) {
  std::string svg = svg_of(R"(use "uml@^1" as uml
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

TEST(UmlKinds, PseudostatesAndActionsDrawTheirMarks) {
  std::string svg = svg_of(R"(use "uml@^1" as uml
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
  EXPECT_FALSE(test::contains(x, "<circle")) << x;  // a cross, not its base circle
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

TEST(UmlKinds, MarksStayOutOfTinyBoxes) {
  std::string tiny = test::render_with_libraries(test::parsed_model(R"(use "uml@^1" as uml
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
  for (const char* id : {"c", "r"}) {
    const std::string n = test::item_svg(tiny, "dd-node", id);
    ASSERT_FALSE(n.empty()) << tiny;
    EXPECT_EQ(n.find("<path"), npos) << n;
  }
}

TEST(UmlKinds, AShapeOfItsOwnDrawsWithoutTheKindsMarks) {
  std::string svg = svg_of(R"(use "uml@^1" as uml
model {
  send = uml:sendsignal "Notify"
}
style send { shape rect }
)");
  const std::string send = node(svg, "send");
  EXPECT_TRUE(test::contains(send, "<rect")) << send;
  EXPECT_FALSE(test::contains(send, "<polygon")) << send;
}

TEST(UmlKinds, AStyleBlockPlacesTheLabelAsAnInlineStyleDoes) {
  Model model = test::parsed_model(R"(use "uml@^1" as uml
model {
  pin = uml:inputpin "items"
  over = uml:inputpin "over"
  box = process "Box"
}
style over { verticalLabelPosition top }
style box { verticalLabelPosition bottom }
view v {
  include *
  layout fixed
  pin pin at 0, 100
  pin over at 100, 100
  pin box at 200, 100 size 120, 40
}
)");
  std::string svg = test::render_with_libraries(model, "v");
  auto text_y = [&](const std::string& id, const std::string& name) { return text_coord(node(svg, id), name, 'y'); };
  // The pin's kind puts its name under it; a block puts another one over it, and a box's under it.
  EXPECT_GT(text_y("pin", "items"), 112);
  EXPECT_LT(text_y("over", "over"), 100);
  EXPECT_GT(text_y("box", "Box"), 140);
}

TEST(UmlKinds, KeywordDependenciesWriteTheirKeywordThenTheirClassifiers) {
  std::string svg = svg_of(R"(use "uml@^1" as uml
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

TEST(UmlKinds, LayoutMakesRoomForAKeyword) {
  Model model = test::parsed_model(R"(use "uml@^1" as uml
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
  EXPECT_GE(route->label->height, 30);  // the label and the keyword under it
}

TEST(UmlKinds, LayoutMakesRoomForTheKeywordOfALineOnALine) {
  Model model = test::parsed_model(R"(use "uml@^1" as uml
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
    for (const auto& r : model.relationships)
      if (r.source.element == "e" && r.kind == kind) return g.edges.find(r.id);
    return nullptr;
  };
  const EdgeRoute* labelled = route_of("uml:includes");
  const EdgeRoute* keyword_only = route_of("uml:extends");
  ASSERT_TRUE(labelled && keyword_only);
  ASSERT_TRUE(labelled->label);
  EXPECT_GE(labelled->label->height, 30);  // the label and the keyword under it
  ASSERT_TRUE(keyword_only->label);        // the keyword alone
}

TEST(UmlKinds, AnInterruptingEdgeHasALightningBolt) {
  std::string svg = svg_of(R"(use "uml@^1" as uml
model {
  a = uml:action "A"
  b = uml:flowfinal
  a -[uml:interrupts]-> b
  a -[uml:controlflow]-> b
}
)");
  auto paths = [](const std::string& s) {
    std::size_t n = 0;
    for (auto at = s.find("<path"); at != std::string::npos; at = s.find("<path", at + 1)) ++n;
    return n;
  };
  EXPECT_EQ(paths(line(svg, "a-&gt;b")), paths(line(svg, "a-&gt;b#2")) + 1) << svg;
}

TEST(UmlKinds, AClassifierThatAKindSaysIsTheOldSpelling) {
  auto r = dsl::parse(R"(use "uml@^1" as u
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

TEST(UmlKinds, AKindDeclaredOnAUmlKindIsCheckedAsItsRoot) {
  auto r = dsl::parse(R"(use "uml@^1" as uml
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

TEST(UmlKinds, AClassifierOnAKindOfAnUnusedLibraryIsLeftToTheUnknownKindWarning) {
  auto r = dsl::parse(R"(model {
  colour = uml:class "Colour" classifier "enumeration"
}
)");
  for (const auto& w : test::warnings(r)) EXPECT_FALSE(test::contains(w, "leave the classifier out")) << w;
}

TEST(UmlKinds, AnEmptyPartitionHasItsNameInItsHeader) {
  std::string svg = test::render_with_libraries(test::parsed_model(R"(use "uml@^1" as uml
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

TEST(UmlKinds, SignalActionsKeepTheirTextOffThePointAndTheNotch) {
  std::string svg = test::render_with_libraries(test::parsed_model(R"(use "uml@^1" as uml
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
  auto text_x = [&](const std::string& id, const std::string& name) { return text_coord(node(svg, id), name, 'x'); };
  EXPECT_LT(text_x("send", "S"), 50);   // left of the middle, away from the point
  EXPECT_GT(text_x("wait", "W"), 250);  // right of the middle, away from the notch
}

}  // namespace uml_kinds_test

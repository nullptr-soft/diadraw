// Lines rerouted inside a container after its pins are applied keep off its border as they keep
// off boxes (kRouteMargin, 16): the container grows round them where it may, and they keep off
// the sides it may not grow from.

#include <algorithm>
#include <array>
#include <gtest/gtest.h>
#include <string>
#include <string_view>
#include <utility>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/layout/layout.hpp"
#include "helpers.hpp"

namespace container_lines_test {

using namespace dd;

namespace {

    constexpr double kMargin = 16;

    Geometry lay_out(const std::string& source)
    {
        auto parsed = dd::test::parse_clean(source);
        return dd::test::layout_with_libraries(parsed.model, "default");
    }

    /// The route of the one line from `source` to `target` (ids as the view names them).
    const EdgeRoute& route(const Geometry& g, std::string_view source, std::string_view target)
    {
        for (const auto& id : g.edges.keys()) {
            const std::string_view s = id;
            const auto arrow = s.find("->");
            if (arrow != std::string_view::npos && s.substr(0, arrow) == source
                && s.substr(arrow + 2) == target) {
                return *g.edges.find(id);
            }
        }
        ADD_FAILURE() << "no line " << source << " -> " << target;
        static const EdgeRoute none;
        return none;
    }

    /// How close the route comes to each side of `b`, from inside: left, top, right, bottom.
    std::array<double, 4> clearance(const EdgeRoute& r, const Box& b)
    {
        std::array<double, 4> c { 1e300, 1e300, 1e300, 1e300 };
        for (const auto& p : r.points) {
            c[0] = std::min(c[0], p.x - b.x);
            c[1] = std::min(c[1], p.y - b.y);
            c[2] = std::min(c[2], b.x + b.width - p.x);
            c[3] = std::min(c[3], b.y + b.height - p.y);
        }
        return c;
    }

    const std::string kModel = R"(import "uml"

model {
  package1 = uml:package "New package" {
    component1 = uml:component "New component"
    container1 = container "New container"
    process1 = process "New process"
  }

  package1.component1 -> package1.container1
  package1.container1 -> package1.process1
  package1.component1 -> package1.process1
}
)";

} // namespace

TEST(ContainerLines, PinnedPackageGrowsRightRoundALineDownItsSide)
{
    const Geometry g = lay_out(kModel + R"(
view default {
  include *
  pin package1 at 67, 2
  pin package1.container1 at 26, 115
}
)");
    const Box& package = *g.nodes.find("package1");
    // The pinned position holds.
    EXPECT_DOUBLE_EQ(package.x, 67);
    EXPECT_DOUBLE_EQ(package.y, 2);
    const EdgeRoute& r = route(g, "package1.component1", "package1.process1");
    ASSERT_GE(r.points.size(), 3U);
    for (double c : clearance(r, package)) {
        EXPECT_GE(c, kMargin - 1e-9);
    }
    // It grew by just what the line needs: the line is as far off the border as off the
    // component it passes.
    const Box& component = *g.nodes.find("package1.component1");
    const double line_x
        = std::max_element(r.points.begin(), r.points.end(), [](const Point& a, const Point& b) {
              return a.x < b.x;
          })->x;
    EXPECT_DOUBLE_EQ(package.x + package.width - line_x, line_x - (component.x + component.width));
}

TEST(ContainerLines, LinesKeepOffTheHeldSidesOfAPinnedPackage)
{
    // Two lines down the right side, where the package can grow; round its top and down its
    // left, where it cannot, they would keep 4 px off the border.
    const Geometry g = lay_out(R"(import "uml"

model {
  package1 = uml:package "New package" {
    component1 = uml:component "New component"
    container1 = container "New container"
    process1 = process "New process"
    process2 = process "Other process"
  }

  package1.component1 -> package1.container1
  package1.container1 -> package1.process1
  package1.component1 -> package1.process1
  package1.component1 -> package1.process2
  package1.process1 -> package1.process2
}

view default {
  include *
  pin package1 at 67, 2
  pin package1.container1 at 26, 115
}
)");
    const Box& package = *g.nodes.find("package1");
    EXPECT_DOUBLE_EQ(package.x, 67);
    EXPECT_DOUBLE_EQ(package.y, 2);
    for (const auto& [from, to] : { std::pair { "package1.component1", "package1.process1" },
             std::pair { "package1.component1", "package1.process2" } }) {
        const auto c = clearance(route(g, from, to), package);
        EXPECT_GE(c[0], kMargin - 1e-9) << from << " -> " << to;
        EXPECT_GE(c[1], kMargin - 1e-9) << from << " -> " << to;
        // Lines that share a run are spread apart after the container grew round it, by a few
        // pixels each way.
        EXPECT_GE(c[2], kMargin / 2) << from << " -> " << to;
        EXPECT_GE(c[3], kMargin - 1e-9) << from << " -> " << to;
    }
}

TEST(ContainerLines, AGrowingPackageStopsShortOfANodeOutsideIt)
{
    // The line goes round `other`, outside the package: the package does not grow over it.
    const Geometry g = lay_out(R"(import "uml"

model {
  package1 = uml:package "New package" {
    component1 = uml:component "New component"
    container1 = container "New container"
    process1 = process "New process"
  }
  other = uml:component "Other"

  package1.component1 -> package1.container1
  package1.container1 -> package1.process1
  package1.component1 -> package1.process1
}

view default {
  include *
  pin package1 at 67, 2
  pin package1.container1 at 26, 115
  pin other at 248, 100
}
)");
    const Box& package = *g.nodes.find("package1");
    const Box& other = *g.nodes.find("other");
    EXPECT_FALSE(package.overlaps(other));
    EXPECT_LE(package.x + package.width, other.x);
}

TEST(ContainerLines, AContainerInAPinnedOneKeepsItsLeftAndTop)
{
    // The package's lines keep off its left and top as the pinned outer package's do, so it
    // stays inside the outer one's padding; where the room is short of two margins, the line
    // shares it with the process it passes.
    const Geometry g = lay_out(R"(import "uml"

model {
  outer = uml:package "Outer" {
    package1 = uml:package "New package" {
      component1 = uml:component "New component"
      container1 = container "New container"
      process1 = process "New process"
    }
  }

  outer.package1.component1 -> outer.package1.container1
  outer.package1.container1 -> outer.package1.process1
  outer.package1.component1 -> outer.package1.process1
}

view default {
  include *
  pin outer at 47, -42
  pin outer.package1.container1 at 40, 60
  pin outer.package1.process1 at 20, 143
}
)");
    const Box& outer = *g.nodes.find("outer");
    const Box& package = *g.nodes.find("outer.package1");
    EXPECT_GE(package.x - outer.x, 20 - 1e-9);
    const auto c
        = clearance(route(g, "outer.package1.component1", "outer.package1.process1"), package);
    EXPECT_GE(c[0], kMargin / 2);
}

TEST(ContainerLines, APackageGrowsRoundTheLabelOfALineInsideIt)
{
    const Geometry g = lay_out(R"(import "uml"

model {
  package1 = uml:package "New package" {
    component1 = uml:component "New component"
    container1 = container "New container"
    process1 = process "New process"
  }

  package1.component1 -> package1.container1
  package1.container1 -> package1.process1
  package1.component1 -> package1.process1 "a fairly long label text"
}

view default {
  include *
  pin package1 at 67, 2
  pin package1.container1 at 26, 115
}
)");
    const Box& package = *g.nodes.find("package1");
    const EdgeRoute& r = route(g, "package1.component1", "package1.process1");
    ASSERT_TRUE(r.label);
    EXPECT_TRUE(r.label->within(package));
}

TEST(ContainerLines, ALineKeepsInsideAContainerWhosePinIsMet)
{
    // Only `p2.d`'s pin is missed, yet `outer.p1` holds its left and top, and its line from a to c
    // keeps inside it rather than going a long way round outside both packages.
    const Geometry g = lay_out(R"(import "uml"

model {
  outer = uml:package "Outer" {
    p1 = uml:package "P one" {
      a = uml:component "Comp A"
      b = container "Cont B"
      c = process "Proc C"
    }
    x = uml:component "X"
  }
  p2 = uml:package "P two" {
    d = uml:component "D"
    e = process "E"
  }
  y = uml:component "Y"
  z = process "Z"

  outer.p1.a -> outer.p1.b
  outer.p1.b -> outer.p1.c
  outer.p1.a -> outer.p1.c "label on a to c"
  outer.p1.c -> outer.x
  p2.d -> p2.e
  p2.e -> y
  y -> z
  outer.x -> p2.d
}

view default {
  include *
  pin p2.d at 40, 100
  pin outer.p1 at 20, 44.25
  pin outer at -9.0, 12.0
}
)");
    const Box& p1 = *g.nodes.find("outer.p1");
    EXPECT_DOUBLE_EQ(p1.x, 11);
    EXPECT_DOUBLE_EQ(p1.y, 56.25);
    const EdgeRoute& r = route(g, "outer.p1.a", "outer.p1.c");
    for (const auto& p : r.points) {
        EXPECT_TRUE(p1.contains(p)) << p.x << "," << p.y;
    }
    // Further off its left than the 4 px the line kept before.
    EXPECT_GE(clearance(r, p1)[0], kMargin / 2);
}

TEST(ContainerLines, AGrownChildKeepsItsParentsPaddingNextToANodeOutside)
{
    // `y` stops the outer package growing right, so the inner one stops short too, by the outer
    // one's padding.
    const Geometry g = lay_out(R"(import "uml"

model {
  outer = uml:package "Outer" {
    package1 = uml:package "New package" {
      component1 = uml:component "New component"
      container1 = container "New container"
      process1 = process "New process"
    }
  }
  y = uml:component "Y"

  outer.package1.component1 -> outer.package1.container1
  outer.package1.container1 -> outer.package1.process1
  outer.package1.component1 -> outer.package1.process1
}

view default {
  include *
  pin outer at 47, 18
  pin outer.package1 at 20, 42
  pin outer.package1.container1 at 26, 115
  pin y at 270, 150
}
)");
    const Box& outer = *g.nodes.find("outer");
    const Box& inner = *g.nodes.find("outer.package1");
    const Box& y = *g.nodes.find("y");
    EXPECT_FALSE(outer.overlaps(y));
    EXPECT_GE(outer.x + outer.width - (inner.x + inner.width), 20 - 1e-9);
}

TEST(ContainerLines, AnAlignedContainerHoldsItsGrownChildren)
{
    // `outer` is in an align, so it keeps its size; the package in it grows only as far as
    // `outer` can hold it.
    const Geometry g = lay_out(R"(import "uml"

model {
  outer = uml:package "Outer" {
    p1 = uml:package "P one" {
      a = uml:component "Comp A"
      b = container "Cont B"
      c = process "Proc C"
    }
    x = uml:component "X"
  }
  p2 = uml:package "P two" {
    d = uml:component "D"
    e = process "E"
  }
  y = uml:component "Y"
  z = process "Z"

  outer.p1.a -> outer.p1.b
  outer.p1.b -> outer.p1.c
  outer.p1.a -> outer.p1.c "label on a to c"
  outer.p1.c -> outer.x
  p2.d -> p2.e
  p2.e -> y
  y -> z
  outer.x -> p2.d
}

view default {
  include *
  pin outer.p1.c at 60, 200
  pin p2.d at 20, 42
  align p2 outer vertically
}
)");
    const Box& outer = *g.nodes.find("outer");
    const Box& p1 = *g.nodes.find("outer.p1");
    EXPECT_GE(p1.x - outer.x, 20 - 1e-9);
    EXPECT_GE(outer.x + outer.width - (p1.x + p1.width), 20 - 1e-9);
    EXPECT_GE(outer.y + outer.height - (p1.y + p1.height), 20 - 1e-9);
    EXPECT_GE(p1.y - outer.y, 20 - 1e-9);
}

TEST(ContainerLines, AChildStaysInsideAParentThatStopsAtANodeOutside)
{
    // `z` stops `outer` growing right, though it is not beside `outer.p1`: the package inside
    // stops with it, still in `outer` and clear of its padding.
    const Geometry g = lay_out(R"(import "uml"

model {
  outer = uml:package "Outer" {
    p1 = uml:package "P one" {
      a = uml:component "Comp A"
      b = container "Cont B"
      c = process "Proc C"
    }
    x = uml:component "X"
  }
  p2 = uml:package "P two" {
    d = uml:component "D"
    e = process "E"
  }
  y = uml:component "Y"
  z = process "Z"

  outer.p1.a -> outer.p1.b
  outer.p1.b -> outer.p1.c
  outer.p1.a -> outer.p1.c "label on a to c"
  outer.p1.c -> outer.x
  p2.d -> p2.e
  p2.e -> y
  y -> z
  outer.x -> p2.d
}

view default {
  include *
  pin outer at 84, 39
  pin outer.p1 at 20, 269
  pin outer.x at 78, 42
  pin z at 400, 82
  pin p2 at 169, 394
  pin y at 41, 106
}

)");
    const Box& outer = *g.nodes.find("outer");
    const Box& p1 = *g.nodes.find("outer.p1");
    EXPECT_FALSE(outer.overlaps(*g.nodes.find("z")));
    EXPECT_GE(p1.x - outer.x, 20 - 1e-9);
    EXPECT_GE(outer.x + outer.width - (p1.x + p1.width), 20 - 1e-9);
    EXPECT_GE(outer.y + outer.height - (p1.y + p1.height), 20 - 1e-9);
}

TEST(ContainerLines, AnUnpinnedContainerIsLeftAsTheLayoutDrewIt)
{
    // No pin is missed, so the pass returns before rerouting anything: a guard on that.
    const Geometry g = lay_out(kModel + R"(
view default {
  include *
}
)");
    const Box& package = *g.nodes.find("package1");
    const Box& component = *g.nodes.find("package1.component1");
    EXPECT_DOUBLE_EQ(component.x - package.x, 20);
}

} // namespace container_lines_test

// The editor controls for ports: Add Port puts a port on an element (the style editor's Side
// pop-up is tested with the other keys, in field_editors_test.cpp).

#include <gtest/gtest.h>

#include <optional>
#include <string>

#include "diadraw/canvas/canvas.hpp"
#include "diadraw/dsl/patch.hpp"
#include "host/document.hpp"

namespace port_controls_test {

using namespace dd;
using namespace dd::host;

namespace {

    /// `source` with `change` applied, as a shell applies it.
    std::string applied(const std::string& source, const Result<std::optional<Change>>& change)
    {
        EXPECT_TRUE(change) << (change ? "" : change.error().message);
        if (!change || !*change) {
            return source;
        }
        return dsl::apply_edits(source, (*change)->edits);
    }

} // namespace

TEST(PortControls, AddPortPutsAPortInTheElementsBody)
{
    const std::string source
        = "model {\n  api = component \"API\"\n  web = container \"Web\"\n  web -> api\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string created;
    std::string text = applied(source, doc.add_port("api", &created));
    EXPECT_EQ(created, "api.port1");
    EXPECT_NE(text.find("  api = component \"API\" {\n    port1 = port"), std::string::npos)
        << text;
    const Element* port = doc.session().model().elements.find("api.port1");
    ASSERT_NE(port, nullptr);
    EXPECT_EQ(port->kind, "port");
    EXPECT_TRUE(doc.session().parsed().diagnostics.empty()) << text;
    // A second one next to it.
    text = applied(text, doc.add_port("api", &created));
    EXPECT_EQ(created, "api.port2");
}

TEST(PortControls, AddPortRefusesAPortAndAnElementThatIsNotThere)
{
    const std::string source
        = "model {\n  api = component \"API\" {\n    http = port \"HTTP\"\n  }\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string created;
    auto on_port = doc.add_port("api.http", &created);
    ASSERT_FALSE(on_port);
    EXPECT_NE(on_port.error().message.find("A port holds nothing"), std::string::npos);
    EXPECT_TRUE(created.empty());
    EXPECT_FALSE(doc.add_port("nope", &created));
    EXPECT_EQ(doc.text(), source);
}

TEST(PortControls, AKindBuiltOnPortIsAPortToo)
{
    const std::string source
        = "kind socket = port {}\n\nmodel {\n  api = component \"API\" {\n    s = socket\n  }\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    auto refused = doc.add_port("api.s");
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.error().message.find("A port holds nothing"), std::string::npos);
    EXPECT_TRUE(doc.fields("api.s")->port);
}

// Dragging a line's end onto a port on the canvas attaches it to the port; dropping it back on
// the port's owner keeps the port.
TEST(PortControls, DroppingALinesEndOnAPortAttachesItThere)
{
    const std::string source = "model {\n  web = container \"Web\"\n  api = component \"API\" {\n  "
                               "  http = port \"HTTP\"\n  }\n"
                               "  web -> api\n}\n";
    Document doc(source, "test.draw");
    auto refreshed = doc.refresh();
    ASSERT_TRUE(refreshed.render);
    canvas::Canvas canvas;
    canvas.show(*refreshed.render);
    std::string text = source;
    canvas.callbacks.reconnected
        = [&](const std::string& id, editor::End end, const std::string& element) {
              text = applied(text, doc.reconnect(id, end, element));
          };
    auto drag_target_to = [&](const std::string& relationship, const std::string& element) {
        canvas.set_selection({ { }, { relationship } });
        auto end = canvas.end_point(editor::End::Target);
        auto to = canvas.center_of(element);
        ASSERT_TRUE(end && to) << relationship << " " << element;
        canvas.press(end->x, end->y, 1, { });
        canvas.drag(to->x, to->y, { });
        canvas.release(to->x, to->y, { });
    };
    drag_target_to("web->api", "api.http");
    EXPECT_NE(text.find("  web -> api.http\n"), std::string::npos) << text;
    auto again = doc.refresh();
    ASSERT_TRUE(again.render);
    canvas.show(*again.render);
    const std::string on_port = text;
    drag_target_to("web->api.http", "api");
    EXPECT_EQ(text, on_port);
}

} // namespace port_controls_test

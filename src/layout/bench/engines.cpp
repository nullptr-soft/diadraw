// The engines `diadraw-bench --engine` can run. Add a variant (another router, another layering)
// as one more entry: the benchmark scores whatever Geometry it returns.

#include "bench.hpp"
#include "diadraw/layout/layout.hpp"

namespace dd::bench {

const std::vector<Engine>& engines()
{
    static const std::vector<Engine> all {
        { "layered",
            "the layout the apps draw: the layered engine with its constraint pass, then the "
            "view's notes; after the "
            "edit it starts from the previous layout",
            [](const ResolvedView& view, const Measure& measure, const Geometry* previous) {
                Geometry g = layout_nodes(view, measure, previous);
                place_decorations(g, view, measure);
                return g;
            } },
        { "layered-fresh",
            "the same, laying out the edited view afresh instead of from the previous layout: what "
            "stability "
            "buys",
            [](const ResolvedView& view, const Measure& measure, const Geometry*) {
                Geometry g = layout_nodes(view, measure, nullptr);
                place_decorations(g, view, measure);
                return g;
            } },
        { "layered-ortho",
            "the layered engine's placement with every line routed by the orthogonal router round "
            "the nodes, one "
            "at a time (LayeredRouting::AroundNodes), in place of the channels between the layers",
            [](const ResolvedView& view, const Measure& measure, const Geometry* previous) {
                Geometry g = layout_nodes(view, measure, previous, LayeredRouting::AroundNodes);
                place_decorations(g, view, measure);
                return g;
            } },
    };
    return all;
}

} // namespace dd::bench

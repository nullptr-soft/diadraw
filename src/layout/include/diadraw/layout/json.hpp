#pragma once

// Layout geometry as JSON, in the shapes of the TypeScript `Geometry` types: what the WASM module
// and the C ABI hand their callers.

#include "diadraw/base/json.hpp"
#include "diadraw/layout/types.hpp"

namespace dd {

/// `{ x, y, width, height }`.
Json to_json(const Box& box);
/// `{ points: [{ x, y }], label?: box }`.
Json to_json(const EdgeRoute& route);
/// `{ width, height, nodes: { id: box }, edges: { id: route }, rotations: { id: degrees },
/// ignoredHints: [hint] }`. Sequence and decoration geometry are left out.
Json to_json(const Geometry& geometry);

/// The parts of a sequence view a draw.io export writes: `{ lifelines: { id: { x, top, bottom } },
/// activations: [{ element, box }], messages: [{ from, to, style, points, text?, fromEnd, toEnd,
/// create }], destroys: [{ x, y }], frames: [{ frame, box, label?, separators: [{ y, label? }] }],
/// notes: [{ box, text }], refs: [{ box, label }] }`.
Json to_json(const SequenceGeometry& sequence);
/// The geometry `to_json(const SequenceGeometry&)` wrote; what is missing or of another type reads
/// as empty or zero.
SequenceGeometry sequence_from_json(const Json& json);

}  // namespace dd

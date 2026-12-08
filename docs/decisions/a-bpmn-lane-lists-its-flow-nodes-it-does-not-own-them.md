# A BPMN lane lists its flow nodes; it does not own them

In BPMN a flow node belongs to its process, which a pool shows, and a lane only lists it
(`flowNodeRef`); a group shows a category value that flow elements name (`categoryValueRef`).
DiaDraw nested a flow node in its lane, so moving it to another lane changed its id and every
reference to it. A flow node is now declared in its pool and says `in <lane>`, and a group's
members say `in <group>` (the "Semantic BPMN model for DiaDraw" decisions, approved 2026-12-02).

- **One construct** (principle 2): nesting in a lane is not kept beside `in`. A flow node
  declared inside a `bpmn.lane` is an error that shows the `in` to write (principle 4). Nested
  lanes stay children of their lane, because a lane does own its child lane set.
- **Said by the library, not the core** (principle 8): a manifest kind's `owns` lists the kinds
  of its library its elements may have inside them, and the bpmn lane has `"owns": ["lane"]`.
  The language checks it for built-in libraries, as it checks their kinds' outlines; that limit
  is listed under principle 8.
- **Import and export**: a lane's members are its `flowNodeRef`s (a parent lane lists its child
  lanes' nodes too) and a group's are the flow elements and sequence flows whose `categoryValueRef`
  names its value. A boundary event is in a lane only when the file lists it.
- **Orientation is the layout's**: a lane an automatic layout places is a band across the flow,
  so the BPMN export's `isHorizontal` and the draw.io export's `horizontal` follow the layout
  (`Geometry::lanes`, carried on each export page) rather than the kind's style.
- **What BPMN cannot say is a warning**: an element `in` a lane of another process than the one it
  is declared directly in (another pool, the pool around its sub-process, or a top-level lane), in
  two lanes of one lane set, or in a lane and the lane holding it. The export lists a node once per
  lane.
- **Not done**: an automatic layout does not lay out nested lanes yet (the outer lane is not a
  band of its child lanes); imported files keep their own positions, so this only affects views
  laid out automatically.

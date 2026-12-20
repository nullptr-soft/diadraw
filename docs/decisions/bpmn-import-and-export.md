# BPMN import and export

- **BPMN elements become model elements of the `bpmn` library's kinds, one per BPMN element**
  (`bpmn.usertask`, `bpmn.boundary`, `bpmn.exclusive`, `bpmn.dataobject`, `bpmn.pool`…), and
  what BPMN states as markers and attributes become the kinds' facts: an event's `trigger` (from
  its event definitions; `multiple` or `parallelmultiple` for several) and `interrupting`, an
  activity's `loop` and `compensation`, a call activity's `calls` (the global task it calls), an
  event-based gateway's `instantiate` and `parallel`, data's `collection` and `state`, a pool's
  `multiple`, a choreography's `party`, `initiator` and `loop`. Only a fact that differs
  from its default is written. A fact says what the element is or does, so it survives a change
  of drawing (principle 1); the markers combine (`bpmn.usertask "Pay" loop parallel compensation
true` has no shape-kind of its own), and the editor checks and completes them (principle 4). A
  DI `isMarkerVisible="false"` is presentation, so it is the exclusive gateway's style
  `gatewayMarker false`, not a fact. The importer adds `use "bpmn@^1"`.
- **Containment is nesting**: pools contain their process's lanes and flow nodes, lanes their
  child lanes, sub-processes their contents; a flow node is `in` the innermost lane whose
  `flowNodeRef` lists it (see "A BPMN lane lists its flow nodes"). Boundary events are siblings of their activity, `on`
  it (once the `bpmn.attachedToRef` property), positioned by DI, rather than children (which would make every activity
  with a boundary event a container).
- **Each BPMN diagram plane is a fixed view**: shapes become `pin … at … size`, waypoints become
  `route` hints with exit/entry points relative to the shapes. A collapsed sub-process is a leaf
  (the shape with the + marker) in its parent's diagram and its contents are its own view, as
  bpmn-js does with drill-down planes. Label bounds are not kept: library drawings put labels
  under the shape. Without DI (or with `geometry: 'drop'`) one view is laid out left to right.
- **Round trip through properties.** What DiaDraw has no field or fact for is kept as `bpmn.*`
  properties: the BPMN id; which of its types an element was, only where the kind stands for
  several (`bpmn.element "implicitThrowEvent"` on a `bpmn.throw`); the other standard attributes;
  what a trigger names (`bpmn.timer`, `bpmn.messageRef`, a conditional event's `bpmn.condition`,
  `bpmn.link`); the triggers a `multiple` event combines (`bpmn.triggers`) and its definitions'
  ids (`bpmn.definitionIds`); a multi-instance pool's bounds other than 2..2
  (`bpmn.multiplicity "0..10"`); scripts; vendor attributes (`bpmn.attr.camunda:assignee`) with
  their namespaces (`bpmn.xmlns.camunda`); and extension elements as raw XML. The exporter
  writes all of it back. It reads the type from the kind and the markers from the facts, never
  from a property, so a diagram drawn in DiaDraw needs no `bpmn.*` property and an attribute is
  written once. `bpmn.triggers` and `bpmn.definitionIds` are stop-gaps until a trigger's details
  are facts (the design's later step); without `bpmn.triggers` a `multiple` event is written
  with a message and a signal definition.
- **The keys kinds and facts replaced are errors that show what to write** (principle 9): every
  standard attribute the old importer kept as a property and a kind or fact now says
  (`bpmn.type`, `bpmn.loop`, `bpmn.loopType`, `bpmn.eventDefinitions`, `bpmn.parallelMultiple`,
  `bpmn.isInterrupting`, `bpmn.cancelActivity`, `bpmn.isForCompensation`,
  `bpmn.triggeredByEvent`, `bpmn.instantiate`, `bpmn.eventGatewayType`, `bpmn.isCollection`,
  `bpmn.initiatingParticipantRef`, `bpmn.default`, and on a line `bpmn.isDefault`,
  `bpmn.condition`, `bpmn.associationDirection`), as `bpmn.attachedTo` became an error that
  shows `on`. Lowering names these keys, as it does the retired `uml.*` ones. The list of them,
  and the tables of types, kinds, loop types and event definitions that lowering shares with the
  importer and exporter, live with the built-in libraries (`library/builtin.hpp`), so the importer
  never writes a key lowering rejects: a standard attribute no fact holds on its type (an
  adHocSubProcess's `triggeredByEvent`) is kept as written, as `bpmn.attr.<name>`, like a
  vendor's, and goes back out the same.
- **One rule says which attribute a fact owns** (principle 2): `library::bpmn_fact_attribute`
  takes the BPMN type and the attribute (`isInterrupting` is a start's `interrupting`,
  `cancelActivity` a boundary's), and the importer, the exporter and lowering all use it. So a
  kept `bpmn.attr.<name>` that a fact of the item's bpmn kind says is an error with the fact to
  write, never a second spelling the export reads or drops; on a kind from no library, which has
  no facts, it goes back out as kept. A second rule, `library::bpmn_export_writes`, says which
  attributes the export writes itself on a BPMN type: from a property (an `id`; a pool's
  `processRef`, a call activity's `calledElement`, a data object reference's `dataObjectRef`, a
  message flow's `messageRef`) or from the item (a name, `attachedToRef`, a line's ends, a group's
  `categoryValueRef`). The exporter follows it, writing such a property back out as the
  attribute on the other types (a send task's `messageRef`, once dropped), the importer keeps no
  attribute the export writes from the item, and lowering makes a kept `bpmn.attr.<name>` of one
  an error that shows the property, the name or the label to write (and `bpmn.<name>` of one
  written from the item). A third, `library::bpmn_written_back`, says which attributes of the
  BPMN schema the export writes back out from the import's `bpmn.<name>`: those have that one
  spelling, so their `bpmn.attr.<name>` is an error too, while a vendor's attribute, a retired
  key's, and one the export reads for something else (an event's `messageRef`, `isExecutable`)
  stay kept. A kind from no library gets the type the export gives it
  (`library::bpmn_type_for_generic_kind`: a `group` is a group) for these rules, but no fact
  rule, as it has no facts. The export writes no attribute twice. Data associations write their
  kept attributes like every other line. A `bpmn.element` the kind cannot be, or on a kind from
  no library, warns, since the export writes the kind's own type.
- **What the facts cannot hold is reported**: a choreography participant or initiator the
  diagram does not draw (an element fact names a drawn element).
- **Flows** map to relationships: a sequence flow is a plain `->` with its `condition` and
  `default` facts; message flows are `bpmn.messageflow` (with the drawn `message` it carries),
  associations `bpmn.association` (with `towards` for `associationDirection`), data associations
  `bpmn.dataassociation` (input or output by which end is data) and conversation links
  `bpmn.conversationlink`. The library's notation draws them from the kind and facts. A plain
  `->` across pools is written as a message flow, and between data and an activity as a data
  association, which take no `condition` or `default`. The renderer gained `dashPattern` and a `dash` marker
  for this, horizontal swimlanes (`horizontal=0`: header down the left with the name turned) for
  pools and lanes, and library shapes whose label sits inside (task boxes).
- **An association to a flow is a line on that line** (`note -[bpmn:association]-> pay`): the flow
  it names is named (`pay = … -> …`), so the association can end on it, and the view draws it to
  the middle of the flow. The export writes the flow's id as the association's end, and its edge to
  the middle of the flow's. No new syntax (principle 2): a line on a line is the model's own. Only
  an association may end on a line in BPMN, so another bpmn line that does warns (principle 4).
- **A process property that a data association reads or writes is a data object of its
  process** (`bpmn:dataobject` with `bpmn.element "property"`, in its pool or sub-process), and the
  association a `bpmn:dataassociation` line to it, as to any data: what the process holds is a fact
  of the model, not of a diagram (principle 1). BPMN does not draw properties, so a view from a
  diagram leaves it out, and the export writes it back as the process's `<property>` (with its
  `state`) and no shape or edge, even when a DiaDraw view draws it. BPMN's property has no
  `isCollection`, so its `collection` fact is not written. A property nothing reads or
  writes is not imported. One of an activity or event of its own is its inside, which the import
  does not draw: a data association to one is reported, as before. A `bpmn:property` kind of its
  own would let a selector name it; until one is asked for, it is a data object, as a data store
  is the one kind for two types.
- **Choreography participant bands are the activity's drawing, not pools.** A band's shape names
  the participant, so it would otherwise pin a pool over the activity. Choreography activities
  import as their kinds, with `party` and `initiator`, and the bands are drawn from those facts:
  the first party at the top, the second at the bottom. So the bands order `party` (the top band's
  participant first, the bottom band's second, the middle ones' after, top to bottom), and an
  initiating band names the `initiator` when the activity does not. The export writes a band shape
  for each party in that order. The order of `party` was already how the library draws the bands,
  so the import adds no fact. It does make a fact's order carry where a diagram draws the bands,
  which principle 1 would put in a view: the owner decides whether band order is notation (kept
  here) or belongs in a view. When two diagrams draw one activity's bands differently, the first
  diagram's order is kept. A participant drawn only in
  bands is in no view, and its band still shows its name. A band's `isMessageVisible` is not kept.
- **DMN and CMMN** have importers of their own (see [DMN and CMMN import](dmn-and-cmmn-import.md)).

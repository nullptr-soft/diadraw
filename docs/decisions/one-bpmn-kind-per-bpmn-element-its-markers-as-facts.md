# One BPMN kind per BPMN element, its markers as facts

The bpmn library had 145 shape-kinds, one per drawing: `bpmn.intermediate_catch_event_timer`,
`bpmn.user_task_mi_parallel`, `bpmn.exclusive_gateway_plain`. It has 38 kinds now, one per BPMN
element (`bpmn.usertask`, `bpmn.boundary`, `bpmn.exclusive`, …), and what BPMN draws as a marker
is a fact the element states: `late = bpmn.boundary "2 days" on ship trigger timer interrupting
false`, `review = bpmn.usertask "Review" loop parallel`, `ok -> pay "yes" condition "approved"`.

- **Why** (principles 1, 2 and 3): a name that spells out every combination of what an element
  is grows with each one, and says nothing a tool can read: an importer had to pick the drawing
  by a table, the export had to read the type back out of the name, and the inspector could not
  offer "loop: parallel" as a choice. One kind per element is what BPMN itself has, and its
  facts are values the editor completes and checks.
- **Built on abstract bases**: events, gateways and data are built on `bpmn.event`,
  `bpmn.gateway` and `bpmn.data`, and the typed tasks on `bpmn.task`, so `style bpmn.event { … }`
  and `include bpmn.gateway` keep reaching them all. An abstract kind (`"abstract": true`) is
  only built on: an element of it is an error that lists the kinds to write.
- **The notation is drawn from the facts**: a kind's `drawing` puts its look together from the
  library's `parts` (an event's ring by its kind and `interrupting`, its marker by `trigger`, a
  task's icon by its kind, the loop and compensation markers in a row along the bottom), so the
  library ships 65 parts instead of 145 drawings, and a library on disk can do the same. What no
  part can draw (a choreography's participant bands, a multi-instance pool's bars, a sequence
  flow's default slash and conditional diamond) the renderer draws from the facts.
- **The old names are errors** that show what to write (`"bpmn.user_task" was renamed: write
bpmn.usertask`), from the manifest's `renamed`, rather than aliases that keep working: two
  spellings of one thing is what principle 2 rules out. `-[bpmn.message]->` is
  `-[bpmn.messageflow]->` now, since `bpmn.message` is the envelope a message flow carries.
- **A catch event on an activity is a boundary event**: `bpmn.boundary` says `"on": true` in the
  manifest, so one without `on` gets a warning, and a `bpmn.catch` (or any other event) with `on`
  gets a warning that says to write `bpmn.boundary`, rather than the export guessing.
- **An exclusive gateway's X is a look**: BPMN's `isMarkerVisible` is diagram interchange, not
  semantics, so it is the style key `gatewayMarker false`, not a fact.
- **An association's direction is a fact, `towards`** (`none`, `target` or `both`), not
  `direction`, which is already a style key, and not `<-[bpmn.association]->`: the manifest's
  `twoWay` names `towards both` as the one way to write it, so `<-` on that kind warns and points
  there, and a line to both ends is still drawn as one.
- **A call activity's `calls` names what it calls**: `process` or one of the task kinds
  (`task`, `usertask`, …), so its icon is the called task's and the export writes the callee's
  type.
- **An old name where no facts can be written shows the kind alone**: a style rule, a kind
  declaration and a view selector take no facts, so `style bpmn.start_event_timer` is an error
  that says to write `bpmn.start` and what its elements are written as now
  (`bpmn.start trigger timer`); a kind declaration's `shape` says to give the kind as its base,
  and a style block's `shape` says to write its elements as the kind.

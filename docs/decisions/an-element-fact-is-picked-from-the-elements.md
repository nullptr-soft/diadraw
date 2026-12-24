# An element fact is picked from the elements

A fact that names one element (a c4 instance's `of`, a BPMN choreography task's `initiator`) was
written by hand in the inspector's Facts field, by the element's full id. Every app now shows a
pop-up for each such fact of an element's kind under that field, so the element is picked by its
name rather than typed by its id (principles 6 and 7: the editor offers what the document can
say, in one gesture).

- **The pop-up writes the Facts field**, as a person could: picking `API (bank.api)` sets the
  fact's line to `of bank.api`, in place, or adds it; picking none removes it (`with_fact` in
  `src/host/src/field_editors.cpp`, `withFact` in the web's `element-fields.ts`). The field stays
  the one place facts are edited, so nothing new reaches the language or the model, and a value
  typed by hand shows in the pop-up. The text writes the picked element by the shortest name that
  reaches it, as it writes an element fact it already had: every app's update marks the value as
  an element (`library::LibraryCheck::mark_element_facts`, which the native apps'
  `Document::update_fields` and the web's `Session.markElementFacts` apply).
- **What it offers comes from the kind's manifest**: a pop-up for each fact its `facts` declare
  with `"type": "element"` (`library::LibraryCheck::element_fact_choices`), listing every other
  element by its name and full id, in the model's order. A c4 instance's `of` lists only what the c4 library does
  not warn about, the systems, containers, databases and queues and kinds built on them, by the
  same check as its warning (`c4_offers_deployed_only`, within the C4 notation exception of
  principle 8). Completion after `of` (or another such fact's name) in the text offers the same
  elements. A value the list does not offer, such as an instance of a person, is listed last, so
  the pop-up shows what is written, which the Facts field's warning explains.
- **Not yet:** a fact of several elements (`party`) and a line's element fact get no pop-up; they
  are written in the field. A key on a manifest's fact saying which kinds it may name would let
  BPMN's `initiator` narrow its list too, and end the c4 check by name.
- **On every app**: GTK, macOS and WinUI build the pop-ups from `ElementFields::fact_pickers`; the
  web from `Session.elementFactPickers`. Gesture scripts set one with `set fact.<name> <value>`,
  through the pop-up as a click does (`c4-instance-of.script`).

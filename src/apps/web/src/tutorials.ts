/**
 * Tutorials: a few steps in a practice diagram of its own, each done when the document shows its
 * result, however the person got there (docs/design/onboarding.md). A tutorial is data: the words
 * of each step, the fact that ends it, what Show me does and what the step points at. This file
 * is the engine they run on; the tour (tour.ts) is the first tutorial.
 */

import type {
  Box,
  Decoration,
  Direction,
  Endpoint,
  LayoutHint,
  Model,
  Operation,
  Relationship,
  RenderedView,
  Scenario,
  SequenceItem,
  SourceMap,
  StepGesture,
  StepSpans,
  Style,
  StyleRule,
  View,
} from '@diadraw/wasm';
import type { CanvasRing } from './canvas';
import type { Range } from './source-marks';
import { printSelector, withOwnLook } from './style-fields';
import { layoutChoice, layoutOperation } from './view-layout';

/** The document as a step sees it. */
export interface Snapshot {
  readonly model: Model;
  /** The view shown, if the document has one. */
  readonly view: string | undefined;
  readonly source: string;
  /** Where the text declares each thing. */
  readonly map: SourceMap | undefined;
  /** The text has an error: the model is the last one read, so a step waits. */
  readonly errors: boolean;
  /**
   * Where the text has a warning, as the core reported it for this text. A `style` block with
   * one inside its braces is not done being written: a colour half typed (`fill t`) reads, with
   * a warning. The block is found by `map`, so a snapshot without a map, or without this, has
   * none to speak of.
   */
  readonly warnings?: readonly Range[];
  /**
   * Whether `view` would be drawn otherwise than it is after `operations`, done to a copy of
   * this document: the document stays as it is. A check asks it whether a `style` block, a tag
   * or a theme shows on the canvas, since only the core knows what it draws: it keeps a key it
   * does not read (`colr teal`) without a word, and draws by keys of draw.io that no list here
   * has. It answers for the snapshot's own moment, whenever it is asked. Undefined when the
   * view cannot be laid out or an operation cannot be done; a snapshot without it cannot say,
   * and a check that needs to know then waits.
   */
  readonly redraws?: (view: string, operations: readonly Operation[]) => boolean | undefined;
  /**
   * Whether `view` draws `element` in this document, as the core resolves and lays out the
   * view: the engine does not read `*`, `**` or a kind's name itself. It answers for the
   * snapshot's own moment, whenever it is asked. Undefined when the view cannot be laid out;
   * a snapshot without it cannot say, and a check that needs to know then waits.
   */
  readonly draws?: (view: string, element: string) => boolean | undefined;
}

/**
 * A view a step names: the one with this id, or a view of this element (`view … of shop`),
 * whatever the person called it.
 */
export type ViewRef = string | { readonly of: string };

/** A line a step names: the one from the first of these two elements to the second. */
export type Ends = readonly [from: string, to: string];

/**
 * What a step may change of a line: its label, the arrow it is written with (`->>`, `<->`), or
 * the look of its own, which is the `style` block that names it.
 */
export type LineAspect = 'label' | 'arrow' | 'look';

/** A message of a scenario a step names: the first with these two ends. */
export interface MessageRef {
  readonly scenario: string;
  readonly ends: Ends;
}

/**
 * What a step may change in a scenario: a `message` it did not have, another `order` of those it
 * had, or a `frame` (`opt`, `alt`, `loop`) round steps of it.
 */
export type ScenarioAspect = 'message' | 'order' | 'frame';

/** The fact that ends a step. */
export type Check =
  /** An element has a label that is not what it was: `element`, or any element. */
  | { readonly kind: 'label-changed'; readonly element?: string }
  /**
   * A relationship that was not there: one with an end in each of `between`'s two elements (in
   * them or in what they hold, either way round), or any.
   */
  | { readonly kind: 'relationship-added'; readonly between?: readonly [string, string] }
  /**
   * The view shown has a layout hint (a pin, an alignment, an order) that it did not have. With
   * `kinds`, only a hint of one of those kinds counts: `pinAt` is a `pin … at`, which names a
   * point, and `pin`, `pinEnd`, `align` and `order` name the box's neighbours.
   */
  | { readonly kind: 'hint-added'; readonly kinds?: readonly LayoutHint['kind'][] }
  /**
   * The view shown flows another way than it did: its `layout` names another direction, and is
   * one that reads it. A radial, force or fixed view draws the same picture whatever it names.
   */
  | { readonly kind: 'direction-changed' }
  /** The view shown is `view`. */
  | { readonly kind: 'view-shown'; readonly view: string }
  /** The view shown is one the document did not have: any, or a view of the element `of`. */
  | { readonly kind: 'view-added'; readonly of?: string }
  /** `view` picks its elements otherwise than it did: its `include` or `exclude` list differs. */
  | { readonly kind: 'selection-changed'; readonly view: ViewRef }
  /**
   * `view` named `element` in its `include` list and no longer does, or names it in its `exclude`
   * list and did not, and the view no longer draws it (`Snapshot.draws`). The model still has the
   * element.
   */
  | { readonly kind: 'left-out'; readonly view: ViewRef; readonly element: string }
  /**
   * A line says `what` otherwise than it did: any line that still joins the two elements it
   * joined (`linePairs`). A label deleted does not count, as for an element's.
   */
  | { readonly kind: 'line-changed'; readonly what: LineAspect }
  /** A line has one of its ends on another element than it had, and the other where it was. */
  | { readonly kind: 'end-moved' }
  /**
   * The document's `style` blocks give a kind that some element has a look they did not give it:
   * a block of that kind alone (`style database { … }`) is new, or says otherwise than it did.
   * With `of`, only that kind. A block for a tag is not one, nor is the block that names one
   * element. The look has to show: the view shown is drawn otherwise by it (`Snapshot.redraws`),
   * which a key that is none (`colr teal`) does not do, and the text has no warning in the
   * kind's blocks, as it has while a colour is half typed (`fill t`).
   */
  | { readonly kind: 'kind-styled'; readonly of?: string }
  /**
   * An element that was there has a tag it lacked, and one that gives it a look: the view shown
   * is drawn otherwise by the tag (`Snapshot.redraws`), whether a `style` block of the document
   * styles it or the theme does (`tag "blue"`, which a swatch of the properties panel writes).
   * Not a tag that the view shown picks elements by (`exclude tag "old"`, `pin tag "edge"
   * first`), nor any tag in a view with a notation, which may draw an element another way for
   * having a tag at all: the view is drawn otherwise by those too, and a drawing does not say
   * whether a box was restyled, moved, hidden or drawn as another thing.
   */
  | { readonly kind: 'tag-given' }
  /**
   * A `theme` statement names another theme for the view shown than one did, the view's own
   * statement or else the document's, and the view is drawn otherwise by it
   * (`Snapshot.redraws`). A view left with no statement is not a theme picked, so it does not
   * count. Nor does a name that no theme has, or a theme the document declares with nothing in
   * it: both are drawn as the theme before.
   */
  | { readonly kind: 'theme-changed' }
  /**
   * `scenario` tells its steps otherwise than it did, in the text or on its sequence diagram:
   *
   * - `message`: it has a message more, in a frame or not. One that got another label, or was
   *   put on other lifelines with the label it had, is the message it was.
   * - `order`: two messages it still has, word for word, happen the other way round.
   * - `frame`: it has a frame more that holds a step. One just opened (`opt "late" { }`, which
   *   the text pane closes as it is typed) is not done being written.
   */
  | { readonly kind: 'scenario-changed'; readonly scenario: string; readonly what: ScenarioAspect };

/** What Show me does: the step, done for the person as their own gesture would do it. */
export type Demo =
  /** Gives `element` the label `name`, as renaming it does. */
  | { readonly kind: 'rename'; readonly element: string; readonly name: string }
  /** Draws a line from `from` to `to`. */
  | { readonly kind: 'connect'; readonly from: string; readonly to: string }
  /** In `view`, drags `element` to just below `below`. */
  | {
      readonly kind: 'move';
      readonly element: string;
      readonly below: string;
      readonly view: string;
    }
  /**
   * In `view`, drags `element` as a drag with the Alt key does, which places a box by its
   * neighbours: to just below `below` and in line with it, or past `past`, as far beyond that
   * box as it is before it now. The core chooses the line such a drop writes, so Show me drops
   * only where that is a line the step's check counts (`TutorialRun.demo`).
   */
  | ({ readonly kind: 'place'; readonly element: string; readonly view: string } & (
      | { readonly below: string; readonly past?: never }
      | { readonly past: string; readonly below?: never }
    ))
  /** Makes `view` flow in `direction`, as the Direction of the properties panel does. */
  | { readonly kind: 'turn'; readonly view: string; readonly direction: Direction }
  /** Chooses `view` in the view picker. */
  | { readonly kind: 'show-view'; readonly view: string }
  /**
   * Adds the view `view` as the tutorial's `adds` declares it, and shows it. When the document
   * has a view of the same element already, under any name, that one is shown.
   */
  | { readonly kind: 'add-view'; readonly view: string }
  /**
   * Gives `view` this `include` list, and this `exclude` list when the demo names one (the
   * person's stays otherwise), and shows it. Of several views of an element, the first that
   * does not pick this already.
   */
  | {
      readonly kind: 'select';
      readonly view: ViewRef;
      readonly include: readonly string[];
      readonly exclude?: readonly string[];
    }
  /** Shows `view` and takes `element` out of it, as Remove from this view does. */
  | { readonly kind: 'leave-out'; readonly view: ViewRef; readonly element: string }
  /** Gives `line` the label `label`, as editing its label on the canvas does. */
  | { readonly kind: 'label-line'; readonly line: Ends; readonly label: string }
  /** Writes `line` with the arrow of the kind `as`: `async` is `->>`. */
  | { readonly kind: 'arrow'; readonly line: Ends; readonly as: string }
  /**
   * Gives `line` the keys of `style` as a look of its own, beside those it has, as the
   * Connection style of the properties panel does.
   */
  | { readonly kind: 'style-line'; readonly line: Ends; readonly style: Style }
  /** Moves `end` of `line` onto the element `onto`, as dragging the circle at that end does. */
  | {
      readonly kind: 'reconnect';
      readonly line: Ends;
      readonly end: 'source' | 'target';
      readonly onto: string;
    }
  /**
   * Gives the kind `of` the keys of `style` in a `style` block of that kind: beside the keys its
   * block has, or in a new block after the others.
   */
  | { readonly kind: 'style-kind'; readonly of: string; readonly style: Style }
  /** Gives `element` the tag `tag`, as the Tags of the properties panel do. */
  | { readonly kind: 'tag'; readonly element: string; readonly tag: string }
  /**
   * Has the view shown drawn with `theme`, as the Theme of the properties panel does: the
   * document's theme, or the view's own where it has one.
   */
  | { readonly kind: 'theme'; readonly theme: string }
  /**
   * Shows `view`, which draws `scenario`, and adds steps after its last one, as Add of the Steps
   * panel does: a line of the language each, without braces, and after a frame's (`opt "late"`)
   * the steps it holds.
   */
  | {
      readonly kind: 'add-steps';
      readonly view: string;
      readonly scenario: string;
      readonly steps: readonly string[];
    }
  /** In `view`, drags `message` to just below the message `below` of the same scenario. */
  | {
      readonly kind: 'move-message';
      readonly view: string;
      readonly message: MessageRef;
      readonly below: Ends;
    };

/** A demo worked out for the document as it is: what the app then does. */
export type DemoAction =
  /**
   * One of the core's operations, which writes the text. The view shown then draws those of
   * `show` it would leave out. With `view`, the app then shows that view.
   */
  | {
      readonly kind: 'apply';
      readonly operation: Operation;
      readonly show?: readonly string[];
      readonly view?: string;
    }
  | { readonly kind: 'connect'; readonly from: string; readonly to: string }
  /** Shows `view` and removes `element` from it; the model keeps the element. */
  | { readonly kind: 'leave-out'; readonly view: string; readonly element: string }
  /**
   * Shows `view` and drops `element` at `box`: `freeform` where a plain drag would leave it (a
   * `pin … at`), otherwise placed by its neighbours, as a drag with the Alt key places it.
   */
  | {
      readonly kind: 'drop';
      readonly view: string;
      readonly element: string;
      readonly box: Box;
      readonly freeform: boolean;
    }
  | { readonly kind: 'show-view'; readonly view: string }
  /**
   * Gives the line `id` the look `style` of its own, as the properties panel does: a line
   * without a name is named first, since the `style` block is written under that name.
   */
  | { readonly kind: 'style-line'; readonly id: string; readonly style: Style }
  /** Moves `end` of the line `id` onto the element `onto`. */
  | {
      readonly kind: 'reconnect';
      readonly id: string;
      readonly end: 'source' | 'target';
      readonly onto: string;
    }
  /**
   * Shows `view` and adds `steps` at the end of `scenario`, each below the one before: a step
   * after a frame's line goes into that frame.
   */
  | {
      readonly kind: 'add-steps';
      readonly view: string;
      readonly scenario: string;
      readonly steps: readonly string[];
    }
  /** Shows `view` and does to `scenario` what a gesture on its sequence diagram does. */
  | {
      readonly kind: 'step-gesture';
      readonly view: string;
      readonly scenario: string;
      readonly gesture: StepGesture;
    };

/**
 * When a ring shows, for a step done in one view: only while the view shown is `inView` (a box to
 * act on there), or only while it is not `outsideView` (the view picker, until that view is
 * chosen). Always, with neither.
 */
interface RingWhen {
  readonly inView?: string;
  readonly outsideView?: string;
}

/** What a ring goes round. */
type RingTarget =
  /** `element`'s label in the text. */
  | { readonly kind: 'label'; readonly element: string }
  /** `element`'s box on the canvas. */
  | { readonly kind: 'box'; readonly element: string }
  /** The handle a line is dragged from, once `element` is selected; its box until then. */
  | { readonly kind: 'handle'; readonly element: string }
  /** A control, by its automation id (tools/automation/ids.json). */
  | { readonly kind: 'control'; readonly id: string }
  /** The `include` and `exclude` lines of `view` in the text. */
  | { readonly kind: 'selectors'; readonly view: ViewRef }
  /** The `layout` line of `view` in the text. */
  | { readonly kind: 'layout'; readonly view: string }
  /**
   * In the text, the head of the `style` block for exactly this kind and this tag (`style tag
   * "external"`): the first, of several.
   */
  | { readonly kind: 'style'; readonly of?: string; readonly tag?: string }
  /**
   * `line`: where the text declares it, or on the canvas its label (the line itself when it
   * has none), and with `end` the circle at that end once the line alone is selected.
   */
  | {
      readonly kind: 'line';
      readonly line: Ends;
      readonly on: 'text' | 'canvas';
      readonly end?: 'source' | 'target';
    }
  /** `element`'s lifeline on a sequence diagram: the dashed line down from its box. */
  | { readonly kind: 'lifeline'; readonly element: string }
  /** `message` on the sequence diagram of its scenario. */
  | { readonly kind: 'message'; readonly message: MessageRef }
  /** The last step of `scenario` in the text: what one adds goes under it. */
  | { readonly kind: 'last-step'; readonly scenario: string };

/** What a step points at while it waits. */
export type Ring = RingTarget & RingWhen;

/**
 * One step. In its words, `**…**` is strong and `` `…` `` is code; `{alt}` is the key that
 * places a dragged box by its neighbours (Alt, or Option on a Mac), and in the `done` words
 * `{written}` is the text the step wrote.
 */
export interface TutorialStep {
  readonly title: string;
  /** What to do. */
  readonly task: string;
  /** A smaller line under the task: another way to do it. */
  readonly note?: string;
  /** Whether the task is done in the text or on the canvas. */
  readonly by: 'text' | 'canvas';
  /** What the bar says once the step is done the way the task says. */
  readonly done: string;
  /**
   * What it says when the step was done the other way: typed where the task draws, or drawn
   * where it types.
   */
  readonly doneOther?: string;
  /** What it says when Show me did the step, where `done` would say the person did. */
  readonly doneShown?: string;
  /**
   * What it says when the result was there as the step started (done during an earlier step, or
   * before a reload), where `done` would say how it was made: nobody knows that any more.
   */
  readonly doneAhead?: string;
  /** A smaller line under the done words. */
  readonly doneNote?: string;
  /** The elements, lines, views, scenarios and messages the step cannot be done without. */
  readonly needs?: {
    readonly elements?: readonly string[];
    readonly lines?: readonly Ends[];
    readonly views?: readonly ViewRef[];
    readonly scenarios?: readonly string[];
    readonly messages?: readonly MessageRef[];
  };
  readonly check: Check;
  readonly demo: Demo;
  readonly rings: readonly Ring[];
}

/**
 * What a newcomer has open as the tour is offered: the app's own Welcome diagram (`welcome`), a
 * diagram that came by a share link (`link`), or a diagram of their own (`file`): a file the
 * desktop app was opened with, or whatever they opened while the offer waited.
 */
export type Arrival = 'welcome' | 'link' | 'file';

/**
 * How a tutorial is offered to a newcomer. At the Welcome diagram the offer is a heading and a
 * sentence. Beside a diagram the person arrived with, it is one line that leaves that diagram the
 * room.
 */
export interface TutorialOffer {
  /** `New to DiaDraw?`: the heading, and how the one line begins. */
  readonly title: string;
  /** What follows it, by what the newcomer has open. The words for `file` hold beside any diagram. */
  readonly text: Readonly<Record<Arrival, string>>;
  /** The button that starts the tutorial from the Welcome diagram. */
  readonly start: string;
  /** That button beside a diagram of the person's own. */
  readonly take: string;
}

/** What the bar says after the last step, and the ways on it gives. */
export interface TutorialFinish {
  readonly title: string;
  readonly text: string;
  /** The page of the guide that goes deeper: its title, and its name on the website. */
  readonly deeper?: { readonly label: string; readonly page: string };
  /**
   * The finish of the tutorial a newcomer takes first: its ways on start a diagram of their own
   * (an example, an import), and the next tutorial is a link beside them.
   */
  readonly starts?: boolean;
}

/** A tutorial: its practice diagram and its steps. */
export interface Tutorial {
  /** `tour`: its name in links and automation. */
  readonly id: string;
  /** `Take the tour`: what Help's list of tutorials calls it. */
  readonly title: string;
  /** One line on what it teaches, for that list. */
  readonly about: string;
  /** The practice diagram's title while the tutorial runs. */
  readonly name: string;
  /** The practice diagram's text. */
  readonly document: string;
  /**
   * What its steps add to the practice diagram and later steps need, as text that follows
   * `document`: a view the first step makes. Show me adds it from here, Put it back brings it
   * back from here, and a step entered with its result there already is measured against it.
   */
  readonly adds?: string;
  readonly steps: readonly TutorialStep[];
  readonly finish: TutorialFinish;
  /** How it is offered on a first visit; a tutorial without it is never offered. */
  readonly offer?: TutorialOffer;
}

/** The practice diagram with what the steps add to it: all that any step of `tutorial` needs. */
export const grownText = (tutorial: Tutorial): string => tutorial.document + (tutorial.adds ?? '');

/** Whether `id` is `root` or an element it holds (`shop.web` in `shop`). */
const within = (id: string, root: string): boolean => id === root || id.startsWith(`${root}.`);

/**
 * What `record` holds under `key`. The keys of a model are ids from the document, where
 * `constructor` is a name like any other: a plain lookup would find what every object has.
 */
const own = <T>(record: Readonly<Record<string, T>>, key: string): T | undefined =>
  Object.hasOwn(record, key) ? record[key] : undefined;

/** The views of `model` that `ref` names: the one with that id, or each view of that element. */
function viewsOf(ref: ViewRef, model: Model): View[] {
  if (typeof ref === 'string') {
    const view = own(model.views, ref);
    return view ? [view] : [];
  }
  return Object.values(model.views).filter((view) => view.scope === ref.of);
}

/** What a view picks: its `include` and `exclude` lists. */
type Selection = Pick<View, 'include' | 'exclude'>;

/** A list of selectors whatever its order: `include a b` picks what `include b a` picks. */
const unordered = (list: readonly string[]): string => JSON.stringify([...list].sort());

/** Whether two views pick the same: the same lists, in any order. */
const sameSelection = (a: Selection, b: Selection): boolean =>
  unordered(a.include) === unordered(b.include) && unordered(a.exclude) === unordered(b.exclude);

/**
 * The views `ref` names in `now`, each with the view of `before` it is set against, in the
 * document's order. That is the view of the same name. For a view of an element, one view under
 * a name `before` lacks is set against the one view `before` has and `now` lacks: the same view
 * renamed, or the tutorial's own where the person named theirs. With more than one of either,
 * which became which cannot be told: a view added beside the others is new, and set against none.
 */
function counterparts(
  ref: ViewRef,
  before: Model,
  now: Model,
): readonly (readonly [is: View, was: View])[] {
  const views = viewsOf(ref, now);
  const fresh = views.filter((view) => !own(before.views, view.id));
  const gone =
    typeof ref === 'string' ? [] : viewsOf(ref, before).filter((old) => !own(now.views, old.id));
  const renamed = fresh.length === 1 && gone.length === 1 ? gone[0] : undefined;
  return views.flatMap((view) => {
    const was = own(before.views, view.id) ?? (view === fresh[0] ? renamed : undefined);
    return was ? [[view, was] as const] : [];
  });
}

/**
 * A view `ref` names in `now` that differs from the view it is set against in `before`
 * (`counterparts`), with what that one picked. `differs` says whether a pair counts.
 */
function reselected(
  ref: ViewRef,
  before: Model,
  now: Model,
  differs: (was: Selection, is: View) => boolean,
): { readonly view: View; readonly was: Selection } | undefined {
  for (const [view, was] of counterparts(ref, before, now)) {
    if (differs(was, view)) {
      return { view, was: { include: was.include, exclude: was.exclude } };
    }
  }
  return undefined;
}

/**
 * The id of a relationship `now` has and `before` had none like: with the same ends, or between
 * the same two elements.
 */
function addedRelationship(
  between: readonly [string, string] | undefined,
  before: Model,
  now: Model,
): string | undefined {
  const joins = (model: Model, a: string, b: string): boolean =>
    Object.values(model.relationships).some(
      (r) => within(r.source.element, a) && within(r.target.element, b),
    );
  return Object.values(now.relationships).find((r) => {
    const from = r.source.element;
    const to = r.target.element;
    if (!between) {
      return !Object.values(before.relationships).some(
        (b) => b.source.element === from && b.target.element === to,
      );
    }
    const [a, b] = between;
    const there = (within(from, a) && within(to, b)) || (within(from, b) && within(to, a));
    return there && !joins(before, a, b) && !joins(before, b, a);
  })?.id;
}

/** Where an end of a line is: on an element or a port, or on the line it ends on. */
const endAt = (end: Endpoint): string =>
  end.relationship === undefined ? end.element : `->${end.relationship}`;

/** The two ends of a line as one key: two lines join the same when these are equal. */
const endsOf = (line: Relationship): string =>
  JSON.stringify([endAt(line.source), endAt(line.target)]);

/** The line of `model` from the first element of `ends` to the second: of several, the first. */
const lineBetween = (model: Model, [from, to]: Ends): Relationship | undefined =>
  Object.values(model.relationships).find(
    (line) => endAt(line.source) === from && endAt(line.target) === to,
  );

/** The things of one document set against those of an earlier one (`setAgainst`). */
interface Changes<T> {
  /** Each thing that is one of the earlier ones, with that one. */
  readonly pairs: readonly (readonly [is: T, was: T])[];
  /** The things set against none: new, or moved to where they are. */
  readonly fresh: readonly T[];
  /** The earlier things none is set against: deleted, or moved away. */
  readonly gone: readonly T[];
}

/**
 * `now` set against `before`, each thing against at most one earlier one: one that is the same by
 * the first of `keys`, and for those then left, one that is the same by the next. Of several
 * alike the first is taken, in the order of `before`.
 */
function setAgainst<T extends object>(
  before: readonly T[],
  now: readonly T[],
  keys: readonly ((thing: T) => string)[],
): Changes<T> {
  // The earlier things in their order, by what a key says of them. Each list is read once from
  // its start, so a document of many things alike costs no more than its length.
  type Queue = { readonly things: T[]; next: number };

  const pairs: (readonly [T, T])[] = [];
  const taken = new Set<T>();
  let left = now;
  for (const key of keys) {
    const queues = new Map<string, Queue>();
    for (const thing of before) {
      const queue = queues.get(key(thing));
      if (queue) {
        queue.things.push(thing);
      } else {
        queues.set(key(thing), { things: [thing], next: 0 });
      }
    }
    /** The first thing of `queue` that none is set against yet, which then is. */
    const take = (queue: Queue | undefined): T | undefined => {
      while (queue && queue.next < queue.things.length) {
        const thing = queue.things[queue.next++]!;
        if (!taken.has(thing)) {
          taken.add(thing);
          return thing;
        }
      }
      return undefined;
    };
    left = left.filter((thing) => {
      const was = take(queues.get(key(thing)));
      if (was) {
        pairs.push([thing, was]);
      }
      return !was;
    });
  }
  return { pairs, fresh: left, gone: before.filter((thing) => !taken.has(thing)) };
}

/**
 * The lines of `now` set against those of `before`. A line is set against one that joined the
 * same two ends: where several did, one with its label and its arrow, and failing that the first
 * that is left: of two lines between the same elements, the one that changed is then set against
 * the one it was. An empty label and none are the same label, as they are for a step's check. Its
 * id does not say which line it was: the text derives the id of a line without a name from its
 * ends and its place among the lines between them, and a line given a name, as styling it gives
 * it one, has another id than it had.
 */
const lineChanges = (before: Model, now: Model): Changes<Relationship> =>
  setAgainst(Object.values(before.relationships), Object.values(now.relationships), [
    (line) => JSON.stringify([endsOf(line), line.label ?? '', line.kind ?? '', line.bidirectional]),
    endsOf,
  ]);

/** The keys of a look as one text, in any order: two looks are the same when these are equal. */
const lookText = (keys: readonly (readonly [key: string, value: string])[]): string =>
  JSON.stringify([...keys].sort(([a], [b]) => (a < b ? -1 : a > b ? 1 : 0)));

/** The text of a look without a key. */
const NO_LOOK = lookText([]);

/**
 * What `line` says of `what` in `model`, as one text: two lines say the same when their texts
 * are equal. A line's look is the keys of the `style` block that names it, in any order.
 */
function said(what: LineAspect, model: Model, line: Relationship): string {
  switch (what) {
    case 'label':
      return line.label ?? '';
    case 'arrow':
      return JSON.stringify([line.kind ?? '', line.bidirectional]);
    case 'look':
      return lookText(Object.entries(withOwnLook(model, line).style ?? {}));
  }
}

/**
 * Whether a line that says `says` of `what` says otherwise than `was`, as a step counts it. A
 * label deleted is not a label given, so it does not count.
 */
const saysOtherwise = (what: LineAspect, says: string, was: string): boolean =>
  says !== was && !(what === 'label' && says === '');

/**
 * A line of `now` that says `what` otherwise than the line of `before` it is set against, with
 * what that one said.
 */
function changedLine(
  what: LineAspect,
  before: Model,
  now: Model,
): { readonly id: string; readonly was: string } | undefined {
  for (const [is, was] of lineChanges(before, now).pairs) {
    const old = said(what, before, was);
    if (saysOtherwise(what, said(what, now, is), old)) {
      return { id: is.id, was: old };
    }
  }
  return undefined;
}

/**
 * The id of a line of `now` whose end was moved: it joins what no line of `before` joined, and
 * a line of `before` that is gone had one of its ends where this one has it, and the other end
 * elsewhere. A line turned round has both ends elsewhere, and is not one.
 *
 * Nor is a line whose element was given another id, which rewrites every line that names it:
 * that end left something that is gone for something that was not there. An end that moved
 * left something the document still has, or went onto something it had before.
 */
function movedLine(before: Model, now: Model): string | undefined {
  const { fresh, gone } = lineChanges(before, now);
  const has = (model: Model, end: Endpoint): boolean =>
    end.relationship === undefined
      ? own(model.elements, end.element) !== undefined
      : own(model.relationships, end.relationship) !== undefined;
  return fresh.find((line) =>
    gone.some((old) => {
      const source = endAt(old.source) === endAt(line.source);
      const target = endAt(old.target) === endAt(line.target);
      return (
        source !== target &&
        (has(now, source ? old.target : old.source) ||
          has(before, source ? line.target : line.source))
      );
    }),
  )?.id;
}

/**
 * Whether `rule` is a `style` block of the document's own for the elements of exactly this kind
 * and this tag: `style database { … }` for a kind alone, `style tag "external" { … }` for a tag
 * alone. A block that an import brought is written in another file.
 */
const ownBlock = (rule: StyleRule, of: string | undefined, tag?: string): boolean =>
  rule.target === 'elements' &&
  rule.kind === of &&
  rule.tag === tag &&
  rule.importedFrom === undefined;

/**
 * The document's own `style` blocks of the kind `of` (`ownBlock`): their places among the model's
 * rules, in order, and the keys they give the kind together. Of several blocks a later one's
 * keys win, as they do on the canvas, and a new key goes into the last.
 */
function kindBlocks(
  model: Model,
  of: string,
): { readonly rules: readonly number[]; readonly keys: ReadonlyMap<string, string> } {
  const rules: number[] = [];
  const keys = new Map<string, string>();
  (model.styles ?? []).forEach((rule, index) => {
    if (ownBlock(rule, of)) {
      rules.push(index);
      for (const [key, value] of Object.entries(rule.style)) {
        keys.set(key, value);
      }
    }
  });
  return { rules, keys };
}

/**
 * Whether the text has a warning inside the braces of the `style` block that is rule `index`:
 * the person is not done writing it. The text pane closes a brace as it is typed, so each letter
 * of a colour leaves a block that reads (`fill t`).
 */
function doubted(now: Snapshot, index: number): boolean {
  const at = now.map?.styles?.[index];
  return (
    at !== undefined && (now.warnings ?? []).some((w) => w.from < at.body.to && w.to > at.body.from)
  );
}

/**
 * What the document's own `style` blocks of a kind are at one moment: what they say together, as
 * one text (`lookText`), and the blocks. They say nothing while the text has a warning in one of
 * them (`doubted`).
 */
interface KindLook {
  readonly said: string;
  readonly rules: readonly StyleRule[];
}

/** The own blocks of the kind `of` in the document at `at` (`kindBlocks`). */
function kindLook(at: Snapshot, of: string): KindLook {
  const { rules, keys } = kindBlocks(at.model, of);
  return {
    said: rules.some((index) => doubted(at, index)) ? NO_LOOK : lookText([...keys]),
    rules: rules.map((index) => at.model.styles?.[index]).filter((rule) => rule !== undefined),
  };
}

/**
 * Whether the own blocks of the kind `of` say otherwise than `was` and something, and it shows:
 * the view shown would be drawn otherwise with the blocks that `was` has in their place. A look
 * taken away is not a look given, so a kind left without a key is not restyled.
 */
function restyled(now: Snapshot, of: string, was: KindLook): boolean {
  const is = kindLook(now, of).said;
  if (is === was.said || is === NO_LOOK || now.view === undefined) {
    return false;
  }
  const back: Operation[] = [
    // From the last, so that the places of the others hold.
    ...[...kindBlocks(now.model, of).rules]
      .reverse()
      .map((index): Operation => ({ type: 'removeStyleRule', index })),
    ...was.rules.map((rule): Operation => ({ type: 'addStyleRule', rule })),
  ];
  return now.redraws?.(now.view, back) === true;
}

/**
 * A kind that the document's `style` blocks restyled (`restyled`), with what its blocks were:
 * `of`, or the first such kind in the order of the blocks. Some element is of that kind: a block
 * that names one element is the look of that element.
 */
function styledKind(
  of: string | undefined,
  before: Snapshot,
  now: Snapshot,
): { readonly of: string; readonly was: KindLook } | undefined {
  const used = new Set(Object.values(now.model.elements).map((element) => element.kind));
  const kinds =
    of !== undefined ? [of] : (now.model.styles ?? []).flatMap((rule) => rule.kind ?? []);
  for (const kind of new Set(kinds)) {
    const was = kindLook(before, kind);
    if (used.has(kind) && restyled(now, kind, was)) {
      return { of: kind, was };
    }
  }
  return undefined;
}

/**
 * The tag that a selector of a view picks elements by: `old` of `tag:old` and of
 * `kind:db tag:old`. A kind may have a colon in its name and end in `tag` (`kind:lib:hashtag:x`
 * is a kind alone), so the tag begins the selector or follows the blank after the kind.
 */
function tagPicked(selector: string): string | undefined {
  return /^(?:kind:\S* )?tag:(.*)$/s.exec(selector)?.[1];
}

/**
 * Whether a statement of `view` picks elements by `tag`: what it draws (`include tag "old"`,
 * `exclude`) or where (`align`, `pin`). Then the view is drawn otherwise without the tag on an
 * element whether or not the tag has a look.
 */
function picksBy(view: View, tag: string): boolean {
  const names = (selectors: readonly string[]) => selectors.some((it) => tagPicked(it) === tag);
  return (
    names(view.include) ||
    names(view.exclude) ||
    view.hints.some(
      (hint) => (hint.kind === 'align' || hint.kind === 'pinEnd') && names(hint.elements),
    )
  );
}

/**
 * An element of `now` that `before` had, with a tag it lacked there that gives it a look: the
 * view shown would be drawn otherwise without the tag, and by its look. So not a tag that the
 * view picks elements by (`picksBy`), and none in a view with a notation: a notation that lists
 * a kind in the boxes of others (`uml:interfacelists`) draws an element of that kind as a box
 * of its own once it has any tag. Not while the text has a warning in a block for that tag
 * (`doubted`).
 */
function givenTag(
  before: Snapshot,
  now: Snapshot,
): { readonly element: string; readonly tag: string } | undefined {
  const { view, redraws } = now;
  if (view === undefined || !redraws) {
    return undefined;
  }
  const rules = now.model.styles ?? [];
  const shown = own(now.model.views, view);
  for (const element of Object.values(now.model.elements)) {
    const was = own(before.model.elements, element.id);
    const tag =
      was &&
      element.tags.find(
        (it) =>
          !was.tags.includes(it) &&
          !(shown && (shown.notation !== undefined || picksBy(shown, it))) &&
          !rules.some((rule, index) => rule.tag === it && doubted(now, index)) &&
          redraws(view, [
            {
              type: 'updateElement',
              element: { ...element, tags: element.tags.filter((other) => other !== it) },
            },
          ]) === true,
      );
    if (tag !== undefined) {
      return { element: element.id, tag };
    }
  }
  return undefined;
}

/** A message of a scenario, and a frame. */
type Message = SequenceItem & { readonly kind: 'message' };
type Frame = SequenceItem & { readonly kind: 'frame' };

/** A step of a scenario with its place. */
interface PlacedStep {
  readonly step: SequenceItem;
  /**
   * The scenario's own step it is, or is in (its index among them): a frame's steps are in the
   * frame.
   */
  readonly top: number;
  /** Its row, as the core counts the rows of the Steps panel and of a sequence diagram. */
  readonly row: number;
  /** Where the text has it. Unknown when the model was not read from this text. */
  readonly spans: StepSpans | undefined;
}

/** The steps in each section of a frame, and in a coregion, which is one: none in other steps. */
const sectionsOf = (step: SequenceItem): readonly (readonly SequenceItem[])[] =>
  step.kind === 'frame'
    ? step.sections.map(({ items }) => items)
    : step.kind === 'coregion'
      ? [step.items]
      : [];

const scenarioOf = (model: Model, id: string): Scenario | undefined =>
  model.scenarios?.find((scenario) => scenario.id === id);

/**
 * Every step of `scenario`, those in frames too, in the order they are read. The source map
 * lists the steps as the model does when both come from one reading of the text; where it lists
 * another number of them, the model was not read from this text, and the place is left out.
 */
function stepsOf(model: Model, map: SourceMap | undefined, scenario: string): PlacedStep[] {
  const out: PlacedStep[] = [];
  let row = 0;
  const walk = (
    steps: readonly SequenceItem[],
    spans: readonly StepSpans[] | undefined,
    within?: number,
  ): void => {
    const paired = spans?.length === steps.length ? spans : undefined;
    steps.forEach((step, i) => {
      const top = within ?? i;
      out.push({ step, top, row: row++, spans: paired?.[i] });
      sectionsOf(step).forEach((items, section) => {
        // `else` has a row of its own; the first section is on the frame's.
        row += section === 0 ? 0 : 1;
        walk(items, paired?.[i]?.sections?.[section] ?? [], top);
      });
    });
  };
  walk(
    scenarioOf(model, scenario)?.steps ?? [],
    map?.scenarios && own(map.scenarios, scenario)?.steps,
  );
  return out;
}

/** Whether a step is a message. */
const isMessage = (step: SequenceItem): step is Message => step.kind === 'message';

/** Whether a step is a frame with a step in it: one just opened has none yet. */
const isFilledFrame = (step: SequenceItem): step is Frame =>
  step.kind === 'frame' && step.sections.some(({ items }) => items.length > 0);

/** The lifelines of a message's two ends as one key: none for an end that is on no lifeline. */
const messageEnds = (step: SequenceItem): string =>
  isMessage(step) ? JSON.stringify([step.from, step.to]) : '';

/** Whether `step` is a message from the lifeline of the first of `ends` to that of the second. */
const joinsEnds = (step: SequenceItem, [from, to]: Ends): step is Message =>
  isMessage(step) && step.from === from && step.to === to;

/** What a message says, as one text: its label, where no label and an empty one are the same. */
const messageLabel = (step: SequenceItem): string => (isMessage(step) ? (step.label ?? '') : '');

/** A message word for word: its ends, its label and its arrow. Its name says nothing drawn. */
const messageText = (step: SequenceItem): string =>
  JSON.stringify([messageEnds(step), messageLabel(step), isMessage(step) && step.style]);

/** A frame's head: what it is and what its sections are called. */
const frameHead = (step: SequenceItem): string =>
  step.kind === 'frame'
    ? JSON.stringify([step.frame, step.sections.map(({ label }) => label ?? '')])
    : '';

/** `what` in the steps of a scenario, which were `was`: the steps that make it otherwise. */
function changedSteps(
  what: ScenarioAspect,
  was: readonly PlacedStep[],
  is: readonly PlacedStep[],
): readonly PlacedStep[] {
  const by = (key: (step: SequenceItem) => string) => (placed: PlacedStep) => key(placed.step);
  const only = (kind: (step: SequenceItem) => boolean, steps: readonly PlacedStep[]) =>
    steps.filter(({ step }) => kind(step));
  switch (what) {
    case 'message':
      // Said again word for word, then said otherwise on the same lifelines, then said the same
      // on others: each is a message there was. What is left is new.
      return setAgainst(only(isMessage, was), only(isMessage, is), [
        by(messageText),
        by(messageEnds),
        by(messageLabel),
      ]).fresh;
    case 'order': {
      // Word for word only: a message said otherwise may be another one, written in its place.
      const { pairs } = setAgainst(only(isMessage, was), only(isMessage, is), [by(messageText)]);
      // In the order they are in now, those that come after one they came before.
      let last = -1;
      return [...pairs]
        .sort(([a], [b]) => a.row - b.row)
        .flatMap(([placed, old]) => {
          const moved = old.row < last;
          last = Math.max(last, old.row);
          return moved ? [placed] : [];
        });
    }
    case 'frame':
      // A frame there was may have another label, another operator or other steps now: only one
      // that none is left for is new.
      return setAgainst(only(isFilledFrame, was), only(isFilledFrame, is), [
        by((step) => JSON.stringify(step)),
        by(frameHead),
        by(() => ''),
      ]).fresh;
  }
}

/**
 * The step of `scenario` that has `what` otherwise in `now` than in the steps `was`: `like`, a
 * step as one text, where that is still one of them, and otherwise the first.
 */
function changedStep(
  what: ScenarioAspect,
  was: readonly PlacedStep[],
  now: Snapshot,
  scenario: string,
  like?: string,
): PlacedStep | undefined {
  const changed = changedSteps(what, was, stepsOf(now.model, now.map, scenario));
  return changed.find(({ step }) => JSON.stringify(step) === like) ?? changed[0];
}

/** The theme every view is drawn with until a `theme` statement names another. */
const DEFAULT_THEME = 'default';

/**
 * The theme a `theme` statement names for `view`: the view's own, else the document's; none
 * where neither has one.
 */
const themeNamed = (model: Model, view: string | undefined): string | undefined =>
  (view === undefined ? undefined : own(model.views, view)?.theme) ?? model.theme;

/**
 * Whether a `theme` statement names another theme for `view` than `was`, the theme one named
 * before, and it shows: the view would be drawn otherwise with `was`, or with the default theme
 * where no statement named any. A name that no theme has is drawn as the default theme, with a
 * warning in the text, and so is a theme declared with nothing in it, without one.
 */
function rethemed(now: Snapshot, view: string | undefined, was: string | undefined): boolean {
  const is = themeNamed(now.model, view);
  if (is === undefined || is === was || view === undefined) {
    return false;
  }
  // By the statement that has the say now: the view's own, where it has one.
  const mine = own(now.model.views, view)?.theme !== undefined;
  return (
    now.redraws?.(view, [
      { type: 'setTheme', ...(mine && { view }), theme: was ?? DEFAULT_THEME },
    ]) === true
  );
}

/** What sort of line a layout hint is: `pinAt` a `pin … at`, `order` an `order`. */
type HintKind = LayoutHint['kind'];

/** A hint of a view as the text writes it, with where it is. */
interface WrittenHint {
  readonly text: string;
  readonly range: Range;
  /**
   * Its kind, as the core read it. Unknown when the model's hints are not those of this text
   * one for one: the engine does not read the language itself.
   */
  readonly kind: HintKind | undefined;
}

/**
 * The hints of `view` in `snapshot`, in the text's order. A view's hints in the model and their
 * places in the source map are in the same order when both come from one reading of the text
 * (ignored-hints.ts); a model with another number of them was not read from this text alone.
 */
function hints(snapshot: Snapshot, view: string): WrittenHint[] {
  const ranges = (snapshot.map && own(snapshot.map.views, view)?.hints) ?? [];
  const read = own(snapshot.model.views, view)?.hints ?? [];
  return ranges.map((range, i) => ({
    text: snapshot.source.slice(range.from, range.to).trim(),
    range,
    kind: read.length === ranges.length ? read[i]?.kind : undefined,
  }));
}

/** Whether a hint of `kind` is one `kinds` counts: any, when `kinds` names none. */
const kindCounts = (kinds: readonly HintKind[] | undefined, kind: HintKind | undefined): boolean =>
  kinds === undefined || (kind !== undefined && kinds.includes(kind));

/**
 * A hint the view `now` shows has and `before` did not have in that view, as the text writes it;
 * with `kinds`, one of those kinds.
 */
function addedHint(
  before: Snapshot,
  now: Snapshot,
  kinds?: readonly HintKind[],
): string | undefined {
  if (now.view === undefined) {
    return undefined;
  }
  // Each hint `before` had accounts for one like it now.
  const had = hints(before, now.view).map((h) => h.text);
  for (const hint of hints(now, now.view)) {
    const at = had.indexOf(hint.text);
    if (at >= 0) {
      had.splice(at, 1);
    } else if (kindCounts(kinds, hint.kind)) {
      return hint.text;
    }
  }
  return undefined;
}

/** Whether the layout of `view` reads its direction: a layered, tree or grid one does. */
const readsDirection = (view: View): boolean => layoutChoice(view.layout.algorithm).direction;

/**
 * The way the view `now` shows flowed in `before`, when it flows another way now. A view
 * `before` lacks has no way it flowed, and a view whose layout reads no direction flows no way,
 * then or now: the direction it names changes nothing of its picture. So a radial view that
 * named `right` and is layered and flowing down now has not turned.
 *
 * A step that began in such a view (picked up after a reload) is still done by a real turn: its
 * run sets the view against the practice diagram too (`TutorialRun`), which says it was there
 * before the step.
 */
function turned(before: Snapshot, now: Snapshot): Direction | undefined {
  const is = now.view === undefined ? undefined : own(now.model.views, now.view);
  const was = is && own(before.model.views, is.id);
  return is &&
    was &&
    readsDirection(is) &&
    readsDirection(was) &&
    was.layout.direction !== is.layout.direction
    ? was.layout.direction
    : undefined;
}

/**
 * The element whose label `check` finds changed. It has a label of its own: one whose label was
 * deleted is called by its id, which is a name it was not given.
 */
function relabelled(
  element: string | undefined,
  before: Snapshot,
  now: Snapshot,
): string | undefined {
  const ids = element === undefined ? Object.keys(now.model.elements) : [element];
  return ids.find((id) => {
    const was = own(before.model.elements, id);
    const is = own(now.model.elements, id);
    const label = now.map && own(now.map.elements, id)?.label;
    return was !== undefined && is !== undefined && label !== undefined && was.name !== is.name;
  });
}

/** Whether `check`'s fact holds in `now`, the step having started at `before`. */
export function holds(check: Check, before: Snapshot, now: Snapshot): boolean {
  return shows(check, now) || found(check, before, now) !== undefined;
}

/** Whether `now` shows the view a `view-shown` check names: the one fact that writes no text. */
const shows = (check: Check, now: Snapshot): boolean =>
  check.kind === 'view-shown' && now.view === check.view;

/**
 * What made a check hold, by what the document calls it: the text moves on, and it is found again
 * by this.
 */
type Found =
  /** The label of `element`, which was called `was`. */
  | { readonly kind: 'label'; readonly element: string; readonly was: string }
  | { readonly kind: 'relationship'; readonly id: string }
  /** What the line `id` says of `what`, which was `was` (`said`). */
  | {
      readonly kind: 'line';
      readonly id: string;
      readonly what: LineAspect;
      readonly was: string;
    }
  /** A hint of `view`, as the text writes it. */
  | { readonly kind: 'hint'; readonly view: string; readonly text: string }
  /** The way `view` flows, which was `was`. */
  | { readonly kind: 'flow'; readonly view: string; readonly was: Direction }
  /** The view `id`, which the document did not have. */
  | { readonly kind: 'view'; readonly id: string }
  /** What `view` picks, which was `was`; with `out`, the element that the change took out. */
  | {
      readonly kind: 'selection';
      readonly view: string;
      readonly was: Selection;
      readonly out?: string;
    }
  /** The look the `style` blocks give the kind `of`, whose blocks were `was` (`kindLook`). */
  | { readonly kind: 'style'; readonly of: string; readonly was: KindLook }
  /** The tag `tag` of `element`. */
  | { readonly kind: 'tag'; readonly element: string; readonly tag: string }
  /**
   * The theme `view` is drawn with, which was `was`: the document's, where no view was shown.
   */
  | { readonly kind: 'theme'; readonly view: string | undefined; readonly was: string | undefined }
  /** What of `scenario` is otherwise than in its steps `was`, by the step `like` (its text). */
  | {
      readonly kind: 'step';
      readonly scenario: string;
      readonly what: ScenarioAspect;
      readonly was: readonly PlacedStep[];
      readonly like: string;
    };

/**
 * What made `check` hold in `now`: the new label, line, hint or view, what a view picks, or the
 * way it flows. Nothing for a view shown.
 */
function found(check: Check, before: Snapshot, now: Snapshot): Found | undefined {
  switch (check.kind) {
    case 'label-changed': {
      const element = relabelled(check.element, before, now);
      const was = element === undefined ? undefined : own(before.model.elements, element)?.name;
      return element === undefined || was === undefined
        ? undefined
        : { kind: 'label', element, was };
    }
    case 'relationship-added': {
      const id = addedRelationship(check.between, before.model, now.model);
      return id === undefined ? undefined : { kind: 'relationship', id };
    }
    case 'hint-added': {
      const text = addedHint(before, now, check.kinds);
      return text === undefined || now.view === undefined
        ? undefined
        : { kind: 'hint', view: now.view, text };
    }
    case 'direction-changed': {
      const was = turned(before, now);
      return was === undefined || now.view === undefined
        ? undefined
        : { kind: 'flow', view: now.view, was };
    }
    case 'view-shown':
      return undefined;
    case 'view-added': {
      const view = now.view === undefined ? undefined : own(now.model.views, now.view);
      const added =
        view !== undefined &&
        !own(before.model.views, view.id) &&
        (check.of === undefined || view.scope === check.of);
      return added ? { kind: 'view', id: view.id } : undefined;
    }
    case 'selection-changed': {
      const changed = reselected(
        check.view,
        before.model,
        now.model,
        (was, is) => !sameSelection(was, is),
      );
      return changed && { kind: 'selection', view: changed.view.id, was: changed.was };
    }
    case 'left-out': {
      const { element } = check;
      const left =
        own(now.model.elements, element) &&
        reselected(
          check.view,
          before.model,
          now.model,
          (was, is) =>
            // The lists say who took it out. Whether it is out is the core's to say: `include *`
            // in place of a list that named the element still draws it.
            ((was.include.includes(element) && !is.include.includes(element)) ||
              (is.exclude.includes(element) && !was.exclude.includes(element))) &&
            now.draws?.(is.id, element) === false,
        );
      return left
        ? { kind: 'selection', view: left.view.id, was: left.was, out: element }
        : undefined;
    }
    case 'line-changed': {
      const line = changedLine(check.what, before.model, now.model);
      return line && { kind: 'line', what: check.what, ...line };
    }
    case 'end-moved': {
      const id = movedLine(before.model, now.model);
      return id === undefined ? undefined : { kind: 'relationship', id };
    }
    case 'kind-styled': {
      const kind = styledKind(check.of, before, now);
      return kind && { kind: 'style', ...kind };
    }
    case 'tag-given': {
      const given = givenTag(before, now);
      return given && { kind: 'tag', ...given };
    }
    case 'theme-changed': {
      const was = themeNamed(before.model, now.view);
      return rethemed(now, now.view, was) ? { kind: 'theme', view: now.view, was } : undefined;
    }
    case 'scenario-changed': {
      const { scenario, what } = check;
      // A scenario that was not there has nothing it says otherwise.
      if (!scenarioOf(before.model, scenario)) {
        return undefined;
      }
      const was = stepsOf(before.model, undefined, scenario);
      const changed = changedStep(what, was, now, scenario);
      return changed && { kind: 'step', scenario, what, was, like: JSON.stringify(changed.step) };
    }
  }
}

/**
 * Where the text has the head of the `style` block that is rule `index` of the model: `style
 * database`, before the braces. The map lists the blocks in the order of the rules. While the
 * text has an error, though, the model is the last one read and the map is the text's own, so
 * the block at a rule's place may be another: the head is given only where the text there says
 * the rule's selector. That leaves out a block that an import brought, which this text does not
 * have.
 */
function blockHead(now: Snapshot, index: number): Range | undefined {
  const rule = now.model.styles?.[index];
  const at = now.map?.styles?.[index];
  if (!rule || !at) {
    return undefined;
  }
  const selector = now.source.slice(at.selector.from, at.selector.to).trim().replace(/\s+/g, ' ');
  return selector === printSelector(rule) ? { from: at.decl.from, to: at.selector.to } : undefined;
}

/** `range` of `source` without the blanks at its end. */
function trimmedEnd(range: Range, source: string): Range {
  let to = range.to;
  while (to > range.from && /\s/.test(source[to - 1]!)) {
    to--;
  }
  return { from: range.from, to };
}

/**
 * Where `now`'s text has `what`; nowhere once it is gone, or a label, what a view picks or the
 * way it flows is again what it was. For a `pin` that is gone, another `pin` of the same box
 * stands in: a box dragged again has its pin written again.
 */
function rangeOf(what: Found, now: Snapshot): Range | undefined {
  switch (what.kind) {
    case 'label': {
      const still = own(now.model.elements, what.element)?.name !== what.was;
      return still && now.map ? own(now.map.elements, what.element)?.label : undefined;
    }
    case 'relationship':
      return now.map && own(now.map.relationships, what.id)?.decl;
    case 'line': {
      // The line as the text declares it, while it still says otherwise than it did, as the
      // step counts it: a label given and then deleted is no longer one the step wrote.
      const line = own(now.model.relationships, what.id);
      const still =
        line !== undefined && saysOtherwise(what.what, said(what.what, now.model, line), what.was);
      return still && now.map ? own(now.map.relationships, what.id)?.decl : undefined;
    }
    case 'hint': {
      const all = hints(now, what.view);
      const same = all.find((hint) => hint.text === what.text);
      // `pin payments …`: the second word is the box. Other hints name several, in any order.
      const [kind, box] = what.text.split(/\s+/);
      const again = (text: string): boolean => kind === 'pin' && text.startsWith(`pin ${box} `);
      return (same ?? all.find((hint) => again(hint.text)))?.range;
    }
    case 'flow': {
      // The view's `layout` line. A view that flows the default way may have none.
      const view = own(now.model.views, what.view);
      const still =
        view !== undefined && readsDirection(view) && view.layout.direction !== what.was;
      return still && now.map ? own(now.map.views, what.view)?.layout : undefined;
    }
    case 'view': {
      // `view inside of shop`, before the braces: what is in them is the view's, as it grows.
      const at = now.map && own(now.map.views, what.id);
      return at && trimmedEnd({ from: at.decl.from, to: at.body.from }, now.source);
    }
    case 'selection': {
      const view = own(now.model.views, what.view);
      const at = now.map && own(now.map.views, what.view);
      if (!view || !at || sameSelection(view, what.was)) {
        return undefined;
      }
      // The line that takes the element out (`exclude payments`), before any other; then the
      // line that says something new; when the view only lost a name, the line it was taken
      // from, as it reads now.
      const had = (s: (typeof at.selectors)[number]): boolean =>
        what.was[s.list].includes(s.selector);
      const added = at.selectors.filter((s) => !had(s));
      const takes = added.find((s) => s.list === 'exclude' && s.selector === what.out);
      return (takes ?? added[0] ?? at.selectors[0])?.statement;
    }
    case 'style': {
      // The head of the kind's block, while the kind still looks otherwise than it did: of
      // several blocks the last, whose keys win and where a new block goes.
      return restyled(now, what.of, what.was)
        ? blockHead(now, kindBlocks(now.model, what.of).rules.at(-1) ?? -1)
        : undefined;
    }
    case 'tag': {
      // The element as the text declares it, before what it holds, while it has the tag.
      const has = own(now.model.elements, what.element)?.tags.includes(what.tag);
      const at = now.map && own(now.map.elements, what.element);
      return has && at
        ? trimmedEnd({ from: at.decl.from, to: at.body?.from ?? at.decl.to }, now.source)
        : undefined;
    }
    case 'theme': {
      // The statement that names the theme: the view's own, else the document's.
      if (!now.map || !rethemed(now, what.view, what.was)) {
        return undefined;
      }
      const view = what.view === undefined ? undefined : own(now.model.views, what.view);
      return view?.theme !== undefined ? own(now.map.views, view.id)?.theme : now.map.theme;
    }
    case 'step': {
      // The message, or the head of the frame: what is in its braces has places of its own.
      const at = changedStep(what.what, what.was, now, what.scenario, what.like)?.spans;
      return what.what === 'frame' ? at?.head : at?.decl;
    }
  }
}

/**
 * Where `now`'s text has what made `check` hold: the new label, line, hint or view, the line of
 * what a view picks, its `layout` line, the head of a `style` block, the element a tag was given
 * to, the `theme` statement, or a message or the head of a frame. Nothing for a view shown.
 */
export function written(check: Check, before: Snapshot, now: Snapshot): Range | undefined {
  const what = found(check, before, now);
  return what && rangeOf(what, now);
}

/** How far below a box Show me drops the box it moves. */
const DROP_GAP = 60;

/**
 * What Show me does for `demo` in the document as it is, or undefined when what it acts on is
 * gone. `drawn` gives a view as it is laid out. `start` is the document as the step began:
 * Show me changes a view only where the step's check can count the change. `grown` is the
 * practice diagram with what the tutorial's steps add to it (`Tutorial.adds`).
 */
export function demoAction(
  demo: Demo,
  now: Snapshot,
  drawn: (view: string) => RenderedView | undefined,
  start: Model,
  grown?: Model,
): DemoAction | undefined {
  switch (demo.kind) {
    case 'rename':
      // The core writes the label, as it does for a box renamed on the canvas.
      return own(now.model.elements, demo.element)
        ? {
            kind: 'apply',
            operation: { type: 'renameElement', id: demo.element, name: demo.name },
          }
        : undefined;
    case 'connect':
      return own(now.model.elements, demo.from) && own(now.model.elements, demo.to)
        ? { kind: 'connect', from: demo.from, to: demo.to }
        : undefined;
    case 'move': {
      const nodes = drawn(demo.view)?.nodes;
      const box = nodes?.[demo.element];
      const above = nodes?.[demo.below];
      return box && above
        ? {
            kind: 'drop',
            view: demo.view,
            element: demo.element,
            box: { ...box, x: above.x, y: above.y + above.height + DROP_GAP },
            freeform: true,
          }
        : undefined;
    }
    case 'place': {
      const nodes = drawn(demo.view)?.nodes;
      const box = nodes && own(nodes, demo.element);
      const other = nodes && own(nodes, demo.below ?? demo.past);
      if (!box || !other) {
        return undefined;
      }
      const to =
        demo.below !== undefined
          ? // Under its middle: a box dropped in line with another is lined up with it.
            { x: other.x + (other.width - box.width) / 2, y: other.y + other.height + DROP_GAP }
          : // Its mirror image in the middle of the other box: past it, and still in its layer.
            {
              x: 2 * other.x + other.width - box.x - box.width,
              y: 2 * other.y + other.height - box.y - box.height,
            };
      return {
        kind: 'drop',
        view: demo.view,
        element: demo.element,
        box: { ...box, ...to },
        freeform: false,
      };
    }
    case 'turn': {
      const view = own(now.model.views, demo.view);
      // Only a layout that reads a direction is turned: a radial one would keep its picture.
      // The operation is the one the Direction field makes; none where the view flows so already.
      const operation =
        view && readsDirection(view)
          ? layoutOperation(now.model, view.id, 'direction', demo.direction)
          : undefined;
      return operation && view ? { kind: 'apply', operation, view: view.id } : undefined;
    }
    case 'show-view':
      return own(now.model.views, demo.view) ? { kind: 'show-view', view: demo.view } : undefined;
    case 'add-view': {
      const view = grown && own(grown.views, demo.view);
      if (!view) {
        return undefined;
      }
      // A view of that element under another name is the person's own: Show me shows it.
      const theirs =
        view.scope === undefined
          ? own(now.model.views, view.id)
          : viewsOf({ of: view.scope }, now.model)[0];
      if (theirs) {
        return { kind: 'show-view', view: theirs.id };
      }
      // The name is taken by a view of something else, or what it is a view of is gone.
      const scoped = view.scope === undefined || own(now.model.elements, view.scope);
      if (own(now.model.views, view.id) || !scoped) {
        return undefined;
      }
      // It shows the diagram as it is: what the person deleted is not named.
      const element = (id: string): boolean => own(now.model.elements, id) !== undefined;
      const line = (id: string): boolean => own(now.model.relationships, id) !== undefined;
      return {
        kind: 'apply',
        operation: { type: 'addView', view: fitted(view, grown, element, line) },
        view: view.id,
      };
    }
    case 'select': {
      // The first view that does not pick this already. What the demo does not name stays as the
      // person has it: an `exclude` of theirs is not the step's to drop.
      const picks = (view: View): Selection => ({
        include: demo.include,
        exclude: demo.exclude ?? view.exclude,
      });
      // Of the views the step began with: one added since is set against none (`counterparts`),
      // so changing it would rewrite the person's view and leave the step waiting.
      const view = counterparts(demo.view, start, now.model)
        .map(([counted]) => counted)
        .find((it) => !sameSelection(it, picks(it)));
      return view
        ? {
            kind: 'apply',
            operation: { type: 'setSelectors', view: view.id, ...picks(view) },
            view: view.id,
          }
        : undefined;
    }
    case 'leave-out': {
      const view = viewsOf(demo.view, now.model)[0];
      return view && own(now.model.elements, demo.element)
        ? { kind: 'leave-out', view: view.id, element: demo.element }
        : undefined;
    }
    case 'label-line': {
      // The core writes the label, as it does for one typed on the canvas.
      const line = lineBetween(now.model, demo.line);
      return line && line.label !== demo.label
        ? {
            kind: 'apply',
            operation: { type: 'setRelationshipLabel', id: line.id, label: demo.label },
          }
        : undefined;
    }
    case 'arrow': {
      // The line keeps its way: one that points both ways still does.
      const line = lineBetween(now.model, demo.line);
      return line && line.kind !== demo.as
        ? {
            kind: 'apply',
            operation: { type: 'updateRelationship', relationship: { ...line, kind: demo.as } },
          }
        : undefined;
    }
    case 'style-line': {
      const line = lineBetween(now.model, demo.line);
      if (!line) {
        return undefined;
      }
      // Beside the look it has: the keys the demo does not name stay.
      const has = withOwnLook(now.model, line).style ?? {};
      const there = Object.entries(demo.style).every(([key, value]) => has[key] === value);
      return there
        ? undefined
        : { kind: 'style-line', id: line.id, style: { ...has, ...demo.style } };
    }
    case 'reconnect': {
      const line = lineBetween(now.model, demo.line);
      const other = line && (demo.end === 'source' ? line.target : line.source);
      // A line cannot loop back to the element its other end is on.
      return line && other && own(now.model.elements, demo.onto) && endAt(other) !== demo.onto
        ? { kind: 'reconnect', id: line.id, end: demo.end, onto: demo.onto }
        : undefined;
    }
    case 'style-kind': {
      // A block for a kind no element has would show nothing.
      if (!Object.values(now.model.elements).some((element) => element.kind === demo.of)) {
        return undefined;
      }
      // Beside the keys of the kind's block: of several the last, whose keys win.
      const { rules: blocks, keys: has } = kindBlocks(now.model, demo.of);
      const index = blocks.at(-1) ?? -1;
      if (Object.entries(demo.style).every(([key, value]) => has.get(key) === value)) {
        return undefined;
      }
      const rule = now.model.styles?.[index];
      return {
        kind: 'apply',
        operation: rule
          ? {
              type: 'updateStyleRule',
              index,
              rule: { ...rule, style: { ...rule.style, ...demo.style } },
            }
          : {
              type: 'addStyleRule',
              rule: { target: 'elements', kind: demo.of, style: demo.style },
            },
      };
    }
    case 'tag': {
      // The core writes the tag after those the element has, as it does for the Tags field.
      const element = own(now.model.elements, demo.element);
      return element && !element.tags.includes(demo.tag)
        ? {
            kind: 'apply',
            operation: {
              type: 'updateElement',
              element: { ...element, tags: [...element.tags, demo.tag] },
            },
          }
        : undefined;
    }
    case 'theme': {
      if ((themeNamed(now.model, now.view) ?? DEFAULT_THEME) === demo.theme) {
        return undefined;
      }
      // The view's own statement where it has one: the document's would not change this view.
      const view = now.view === undefined ? undefined : own(now.model.views, now.view);
      return {
        kind: 'apply',
        operation: {
          type: 'setTheme',
          ...(view?.theme !== undefined && { view: view.id }),
          theme: demo.theme,
        },
      };
    }
    case 'add-steps': {
      const { view, scenario, steps } = demo;
      return own(now.model.views, view) && scenarioOf(now.model, scenario)
        ? { kind: 'add-steps', view, scenario, steps }
        : undefined;
    }
    case 'move-message': {
      const { view, message } = demo;
      const lines = drawn(view)?.sequence?.lines;
      const all = stepsOf(now.model, now.map, message.scenario);
      // A message has its row to itself: only a frame's braces share one.
      const lineOf = (ends: Ends): number => {
        const row = all.find(({ step }) => joinsEnds(step, ends))?.row;
        return lines?.findIndex((line) => line.row === row) ?? -1;
      };
      const line = lineOf(message.ends);
      const below = lineOf(demo.below);
      // Below it already: there is nothing to show.
      return line >= 0 && below > line
        ? {
            kind: 'step-gesture',
            view,
            scenario: message.scenario,
            // The gap after a line is the one before the next.
            gesture: { kind: 'move', line, gap: below + 1 },
          }
        : undefined;
    }
  }
}

/** The elements, and the selectors by kind and tag, and the lines a layout hint names. */
function hintNames(hint: LayoutHint): {
  readonly elements: readonly string[];
  readonly relationships: readonly string[];
} {
  switch (hint.kind) {
    case 'pin':
      return { elements: [hint.element, hint.reference], relationships: [] };
    case 'pinAt':
    case 'size':
    case 'rotate':
    case 'direction':
      return { elements: [hint.element], relationships: [] };
    case 'align':
    case 'order':
    case 'pinEnd':
      return { elements: hint.elements, relationships: [] };
    case 'route':
    case 'connector':
      return { elements: [], relationships: [hint.relationship] };
  }
}

/** The elements a note, a box or an arrow of a view names. */
const decorationNames = (decoration: Decoration): string[] => [
  ...(decoration.reference === undefined ? [] : [decoration.reference]),
  ...(decoration.around ?? []),
  ...[decoration.from, decoration.to].flatMap((end) => (end && !end.decoration ? [end.id] : [])),
];

/**
 * `view` as the practice diagram `origin` had it, without what names an element or a line that
 * is not there now: a view put back shows the diagram as it is, so what the person deleted stays
 * deleted, and the core is not asked to write a name it would refuse.
 */
function fitted(
  view: View,
  origin: Model,
  element: (id: string) => boolean,
  relationship: (id: string) => boolean,
): View {
  // A selector that is the id of one of the practice diagram's elements names that element; any
  // other (`*`, `kind:person`) selects among what is there.
  const selects = (selector: string): boolean =>
    !own(origin.elements, selector) || element(selector);
  const hints = view.hints.filter((hint) => {
    const names = hintNames(hint);
    return names.elements.every(selects) && names.relationships.every(relationship);
  });
  let decorations = (view.decorations ?? []).filter((d) => decorationNames(d).every(element));
  // An arrow goes with the note it pointed at, until none is left pointing at nothing.
  for (let before = -1; before !== decorations.length; ) {
    before = decorations.length;
    const names = new Set(decorations.flatMap((d) => d.name ?? []));
    decorations = decorations.filter((d) =>
      [d.from, d.to].every((end) => !end?.decoration || names.has(end.id)),
    );
  }
  const { decorations: _, ...rest } = view;
  return {
    ...rest,
    include: view.include.filter(selects),
    exclude: view.exclude.filter(selects),
    hints,
    ...(decorations.length ? { decorations } : {}),
  };
}

/** The elements a message or a frame's steps name; other steps come in no practice diagram. */
const participants = (step: SequenceItem): string[] =>
  isMessage(step)
    ? [...(step.fromEnd ? [] : [step.from]), ...(step.toEnd ? [] : [step.to])]
    : sectionsOf(step).flatMap((items) => items.flatMap(participants));

/**
 * `steps` with the messages of `origin` that `asked` picks and no message of theirs is: each
 * after the step that the one before it in `origin` is now, or is in, and first where none before
 * it is there. The messages of a practice diagram are its scenario's own steps, in no frame.
 */
function withMessages(
  steps: readonly SequenceItem[],
  origin: readonly SequenceItem[],
  asked: (step: SequenceItem) => boolean,
): readonly SequenceItem[] {
  const out = [...steps];
  const has = (step: SequenceItem, ends: string): boolean =>
    (isMessage(step) && messageEnds(step) === ends) ||
    sectionsOf(step).some((items) => items.some((item) => has(item, ends)));
  let after = -1;
  for (const step of origin.filter(isMessage)) {
    const at = out.findIndex((it) => has(it, messageEnds(step)));
    if (at >= 0) {
      after = at;
    } else if (asked(step)) {
      out.splice(++after, 0, step);
    }
  }
  return out;
}

/** What Put it back asks of the host: one operation, and the elements the view shown then draws. */
export type PutBack = DemoAction & { readonly kind: 'apply' };

/**
 * What brings back the elements, lines, views and scenarios of `needs` that `now` lacks, as
 * `origin` has them: each element with what holds it and what it held, the lines between what is
 * then there, each line the step names, and each view with the element it is a view of, showing
 * what is then there. Nothing when nothing of it is missing. `origin` is the practice diagram with
 * what the tutorial's steps add to it, so a view an earlier step makes is brought in for a person
 * who skipped that step. The core writes the text, as one change, and what else the person made of
 * the diagram stays: what they added, renamed, and deleted beside what the step needs.
 *
 * A scenario comes back whole, with the steps whose participants are then there. One that is
 * there gets back the messages the step names and those of the elements that come back, each
 * after the message it came after. The core then writes that scenario's block anew, without the
 * comments in it.
 *
 * A line comes back under the id `origin` has for it. A line the practice diagram names, moved
 * by the person, still has that name, and the core then refuses the batch, so the practice
 * diagram opens afresh. No practice diagram names a line a step needs, and a test holds them to
 * that.
 */
export function putBack(
  needs: TutorialStep['needs'],
  origin: Model,
  now: Model,
): PutBack | undefined {
  const views = (needs?.views ?? []).flatMap((ref) => {
    const view = viewsOf(ref, now).length ? undefined : viewsOf(ref, origin)[0];
    return view ? [view] : [];
  });
  const wanted = [...(needs?.elements ?? []), ...views.flatMap((view) => view.scope ?? [])];
  const stories = new Set([
    ...(needs?.scenarios ?? []),
    ...(needs?.messages ?? []).map(({ scenario }) => scenario),
    ...views.flatMap((view) => view.scenario ?? []),
  ]);
  const gone = [...new Set(wanted)].filter(
    (id) => !own(now.elements, id) && own(origin.elements, id),
  );
  const depth = (id: string): number => id.split('.').length;
  const elements = Object.values(origin.elements)
    .filter(
      (e) => !own(now.elements, e.id) && gone.some((id) => within(e.id, id) || within(id, e.id)),
    )
    .sort((a, b) => depth(a.id) - depth(b.id));
  const back = new Set(elements.map((e) => e.id));
  const there = (id: string): boolean => back.has(id) || own(now.elements, id) !== undefined;
  // The lines of what comes back, and each line the step needs between what is then there.
  const joins = (r: Relationship): boolean => there(r.source.element) && there(r.target.element);
  const named = (needs?.lines ?? []).flatMap((ends) => {
    const line = lineBetween(now, ends) ? undefined : lineBetween(origin, ends);
    return line && joins(line) ? [line] : [];
  });
  const relationships = [
    ...new Set([
      ...Object.values(origin.relationships).filter(
        (r) => (back.has(r.source.element) || back.has(r.target.element)) && joins(r),
      ),
      ...named,
    ]),
  ];
  const lines = new Set(relationships.map((r) => r.id));
  const line = (id: string): boolean => lines.has(id) || own(now.relationships, id) !== undefined;
  const scenarios = [...stories].flatMap((id): Operation[] => {
    const had = scenarioOf(origin, id);
    const has = scenarioOf(now, id);
    if (!had) {
      return [];
    }
    if (!has) {
      const steps = had.steps.filter((step) => participants(step).every(there));
      return [{ type: 'addScenario', scenario: { ...had, steps } }];
    }
    const asked = (step: SequenceItem): boolean =>
      isMessage(step) &&
      participants(step).every(there) &&
      (participants(step).some((element) => back.has(element)) ||
        (needs?.messages ?? []).some(
          ({ scenario, ends }) => scenario === id && joinsEnds(step, ends),
        ));
    const steps = withMessages(has.steps, had.steps, asked);
    return steps.length > has.steps.length
      ? [{ type: 'replaceScenario', scenario: { ...has, steps } }]
      : [];
  });
  const operations: Operation[] = [
    ...elements.map((element) => ({ type: 'addElement' as const, element })),
    ...relationships.map((relationship) => ({ type: 'addRelationship' as const, relationship })),
    ...scenarios,
    ...views.map((view) => ({ type: 'addView' as const, view: fitted(view, origin, there, line) })),
  ];
  return operations.length
    ? { kind: 'apply', operation: { type: 'batch', operations }, show: gone }
    : undefined;
}

/**
 * How a step got done: in the text, on the canvas, by Show me, or before the tutorial reached
 * it.
 */
export type How = 'typed' | 'drawn' | 'shown' | 'ahead';

/** A step that is done. */
export interface Done {
  readonly how: How;
  /** The text the step wrote (`shop -> payments`); empty when it wrote none. */
  readonly written: string;
}

/** A tutorial being taken: the step the person is on, and whether it is done. */
export class TutorialRun {
  readonly tutorial: Tutorial;
  /** The practice diagram as the tutorial opened it. */
  readonly #origin: Snapshot;
  /** The practice diagram with what the steps add to it; the same where they add nothing. */
  readonly #grown: Snapshot;
  #index = 0;
  /** The document the step is measured from: the last one that could be read as it started. */
  #start: Snapshot;
  /**
   * The last document without an error that this run was shown. A text with an error has only
   * part of a model, so a step entered in one starts from this. None yet for a tutorial picked
   * up (after a reload) in a text with an error.
   */
  #read: Snapshot | undefined;
  /** Entered before any text could be read: the first one that can be starts the step. */
  #pending = false;
  #done: Done | undefined;
  /** What made the step done. */
  #found: Found | undefined;

  /**
   * `origin` is the practice diagram as the tutorial opens it. A tutorial picked up again (after
   * a reload) starts at step `at.index`, in the document as it is, `at.now`. `grown` is the
   * practice diagram with what the steps add to it (`grownText`), for a tutorial whose steps add
   * what later steps need.
   */
  constructor(
    tutorial: Tutorial,
    origin: Snapshot,
    at?: { index: number; now: Snapshot },
    grown?: Snapshot,
  ) {
    this.tutorial = tutorial;
    this.#origin = origin;
    this.#grown = grown ?? origin;
    this.#start = origin;
    // A step number read from storage may be anything.
    const index = at && Number.isInteger(at.index) ? at.index : 0;
    this.#index = Math.max(0, Math.min(index, tutorial.steps.length));
    this.#enter(at?.now ?? origin);
  }

  /**
   * The document as the app has it now, whatever became of the step: it is the one a step entered
   * later, in a text with an error, starts from. Whether that made the step done: a step waiting
   * for a text that can be read starts here, with its result there already.
   */
  seen(now: Snapshot): boolean {
    if (now.errors) {
      return false;
    }
    this.#read = now;
    if (!this.#pending) {
      return false;
    }
    this.#begin(now);
    return this.#done !== undefined;
  }

  /** The step the person is on, from 0; the number of steps once the last one is left. */
  get index(): number {
    return this.#index;
  }

  /** The step the person is on; none once the tutorial is finished. */
  get step(): TutorialStep | undefined {
    return this.tutorial.steps[this.#index];
  }

  /** Whether every step is behind the person. */
  get finished(): boolean {
    return this.#index >= this.tutorial.steps.length;
  }

  /** How the step got done, once it is. A done step stays done, whatever is undone after. */
  get done(): Done | undefined {
    return this.#done;
  }

  /**
   * The names of what the step needs and `now` lacks: elements by their labels, lines by the
   * elements they join, views by their ids (a view of an element by what the tutorial calls it),
   * scenarios by their names and messages as lines are.
   * None while the text has an error: its model is only what could be read of it, so what it
   * lacks says nothing.
   */
  missing(now: Snapshot): string[] {
    const needs = this.step?.needs;
    if (now.errors) {
      return [];
    }
    const called = (id: string): string => own(now.model.elements, id)?.name || id;
    const lost = (needs?.scenarios ?? []).filter((id) => !scenarioOf(now.model, id));
    return [
      ...(needs?.elements ?? [])
        .filter((id) => !own(now.model.elements, id))
        .map((id) => own(this.#origin.model.elements, id)?.name ?? id),
      ...(needs?.lines ?? [])
        // A line between elements that are missing is not named: it comes back with them.
        .filter(
          (ends) =>
            ends.every((id) => own(now.model.elements, id)) && !lineBetween(now.model, ends),
        )
        .map(([from, to]) => `the line from ${called(from)} to ${called(to)}`),
      ...(needs?.views ?? [])
        // The view of a scenario that is missing is not named either: it comes back with it.
        .filter((ref) => {
          const drawn = viewsOf(ref, this.#grown.model)[0]?.scenario;
          return !(viewsOf(ref, now.model).length || (drawn !== undefined && lost.includes(drawn)));
        })
        .map((ref) =>
          typeof ref === 'string' ? ref : (viewsOf(ref, this.#grown.model)[0]?.id ?? ref.of),
        ),
      ...lost.map((id) => `the scenario ${scenarioOf(this.#grown.model, id)?.name ?? id}`),
      ...(needs?.messages ?? [])
        // As a line: one between elements that are missing, or in a scenario that is, comes back
        // with them.
        .filter(
          ({ scenario, ends }) =>
            ends.every((id) => own(now.model.elements, id)) &&
            scenarioOf(now.model, scenario) &&
            !stepsOf(now.model, now.map, scenario).some(({ step }) => joinsEnds(step, ends)),
        )
        // By its ends, as a line: what it says may be there still, on a message with another end.
        .map(({ ends }) => `the message from ${ends.map(called).join(' to ')}`),
    ];
  }

  /**
   * The document changed, or another view shows. Whether that made the step done; `how` is how
   * the change was made. A text with an error is not read.
   */
  observe(now: Snapshot, how: 'typed' | 'drawn' | 'shown'): boolean {
    const step = this.step;
    if (!step || this.#done || now.errors) {
      return false;
    }
    if (this.#pending) {
      // The first text that can be read since the tutorial was picked up: the step starts
      // here. A result it has already was reached before, however this change was made.
      this.#begin(now);
      return this.#done !== undefined;
    }
    // What was made before the step and only shows now (a view added earlier and now chosen)
    // was there as the step started.
    return this.#finish(step, this.#start, now, how) || this.#ahead(step, now);
  }

  /** Where `now`'s text has what made the step done, when it is done and the text still has it. */
  where(now: Snapshot): Range | undefined {
    return this.#done && this.#found ? rangeOf(this.#found, now) : undefined;
  }

  /** Next, or Skip step: on to the next step, which starts from the document as it is. */
  advance(now: Snapshot): void {
    if (!this.finished) {
      this.#index++;
      this.#enter(now);
    }
  }

  /**
   * Put it back: what brings back what the step needs and `now` lacks, as the practice diagram
   * had it, or as an earlier step would have made it. Nothing when nothing is missing.
   */
  putBack(now: Snapshot): PutBack | undefined {
    const step = this.step;
    return step && !now.errors ? putBack(step.needs, this.#grown.model, now.model) : undefined;
  }

  /**
   * What Show me does for the step in the document at `now`; `drawn` as `demoAction` takes it.
   * `placed` says what a box dropped in a view, to be placed by its neighbours, would write: the
   * core chooses that line by where the box lands, so Show me drops one only for a line the
   * step counts, and never changes the text to leave the step waiting.
   */
  demo(
    now: Snapshot,
    drawn: (view: string) => RenderedView | undefined,
    placed: (view: string, element: string, box: Box) => LayoutHint | undefined,
  ): DemoAction | undefined {
    const step = this.step;
    const action = step && demoAction(step.demo, now, drawn, this.#start.model, this.#grown.model);
    if (!step || action?.kind !== 'drop' || action.freeform) {
      return action;
    }
    const hint = placed(action.view, action.element, action.box);
    const counts =
      hint !== undefined &&
      step.check.kind === 'hint-added' &&
      kindCounts(step.check.kinds, hint.kind);
    return counts ? action : undefined;
  }

  /** The rings of the step in the document at `now`; none once the tutorial is finished. */
  rings(now: Snapshot): Rings {
    const step = this.step;
    return step ? ringsOf(step, now, this.#start.model) : NO_RINGS;
  }

  /** The step starts again from `now` (after what it needs was put back). */
  restart(now: Snapshot): void {
    this.#enter(now);
  }

  /**
   * Starts the current step from `now`, or, when that has errors, from the last text that could be
   * read. With none yet, the step waits for one.
   */
  #enter(now: Snapshot): void {
    this.#done = undefined;
    this.#found = undefined;
    if (!now.errors) {
      this.#read = now;
    }
    // In a text with an error the step starts from the last text that could be read: what that
    // one has was done before the step, and what comes after it is done for the step.
    const from = this.#read;
    this.#pending = from === undefined;
    if (from) {
      this.#begin(from);
    }
  }

  /** The step starts from `from`, a text that could be read. */
  #begin(from: Snapshot): void {
    this.#pending = false;
    this.#start = from;
    const step = this.step;
    if (step) {
      this.#ahead(step, from);
    }
  }

  /**
   * Done ahead of the tutorial: the result is there already, set against the practice diagram as
   * it opened, or as the steps before would have left it. Whether it is.
   */
  #ahead(step: TutorialStep, now: Snapshot): boolean {
    return (
      this.#finish(step, this.#origin, now, 'ahead') ||
      (this.#grown !== this.#origin && this.#finish(step, this.#grown, now, 'ahead'))
    );
  }

  /** The step is done when its fact holds in `now`, set against `before`. Whether it is. */
  #finish(step: TutorialStep, before: Snapshot, now: Snapshot, how: How): boolean {
    const what = found(step.check, before, now);
    if (!what && !shows(step.check, now)) {
      return false;
    }
    this.#found = what;
    const range = this.#found && rangeOf(this.#found, now);
    this.#done = { how, written: range ? now.source.slice(range.from, range.to).trim() : '' };
    return true;
  }
}

/** What the bar shows. */
export type TutorialBar =
  | {
      readonly kind: 'step';
      /** The tutorial's title. */
      readonly tutorial: string;
      /** The step, from 1, and how many there are. */
      readonly number: number;
      readonly count: number;
      readonly title: string;
      readonly text: readonly Words[];
      readonly note: readonly Words[];
      /** Waiting to be done, done, or waiting for what it needs to be put back. */
      readonly state: 'waiting' | 'done' | 'missing';
      /** The last step: its Next finishes the tutorial. */
      readonly last: boolean;
    }
  | {
      readonly kind: 'finish';
      readonly tutorial: string;
      readonly count: number;
      readonly title: string;
      readonly text: readonly Words[];
      /** The tutorial that follows this one in Help's list, to take next. */
      readonly next?: { readonly id: string; readonly title: string };
      /** The page of the guide that goes deeper. */
      readonly deeper?: { readonly label: string; readonly page: string };
      /** Its ways on start a diagram of the person's own (`TutorialFinish.starts`). */
      readonly starts: boolean;
    }
  | {
      /** The tutorial offered to a newcomer, before it is taken. */
      readonly kind: 'offer';
      readonly tutorial: string;
      /**
       * The heading, over a sentence and beside Not now. Without one the offer is one line that
       * opens with the heading's words: it stands beside a diagram of the person's own.
       */
      readonly title?: string;
      readonly text: readonly Words[];
      /** What the button that starts the tutorial says. */
      readonly start: string;
    };

/** A run of the bar's words: plain, strong (`**…**`) or code (`` `…` ``). */
export interface Words {
  readonly text: string;
  readonly as: 'plain' | 'strong' | 'code';
}

/**
 * A step's words as runs: `` `…` `` is code and `**…**` is strong; a mark without its pair stays
 * as typed.
 */
export function words(text: string): Words[] {
  const out: Words[] = [];
  const mark = /`([^`]+)`|\*\*([^*]+)\*\*/g;
  let at = 0;
  for (const match of text.matchAll(mark)) {
    if (match.index > at) {
      out.push({ text: text.slice(at, match.index), as: 'plain' });
    }
    out.push(
      match[1] !== undefined ? { text: match[1], as: 'code' } : { text: match[2]!, as: 'strong' },
    );
    at = match.index + match[0].length;
  }
  if (at < text.length) {
    out.push({ text: text.slice(at), as: 'plain' });
  }
  return out;
}

/** `text` with each `{key}` of `values` filled in. */
export const filled = (text: string, values: Readonly<Record<string, string>>): string =>
  text.replace(/\{(\w+)\}/g, (whole, key: string) =>
    Object.hasOwn(values, key) ? values[key]! : whole,
  );

/**
 * A step's words as runs, with each `{key}` of `values` filled in. The marks are read first: what
 * is filled in comes from the document, where a backtick or a star is only a character.
 */
export const phrased = (text: string, values: Readonly<Record<string, string>>): Words[] =>
  words(text)
    .map((run) => ({ ...run, text: filled(run.text, values) }))
    .filter((run) => run.text !== '');

/** `names` as a sentence lists them, each strong: `Shop`, `Shop and Payments`, `A, B and C`. */
const listed = (names: readonly string[]): Words[] =>
  names.flatMap((name, n): Words[] => {
    const between = n === 0 ? '' : n === names.length - 1 ? ' and ' : ', ';
    return [
      ...(between ? [{ text: between, as: 'plain' as const }] : []),
      { text: name, as: 'strong' },
    ];
  });

/**
 * What the bar shows to offer `tutorial` to a newcomer who has open what `arrival` says; none for
 * a tutorial that is not offered.
 */
export function offerBar(tutorial: Tutorial, arrival: Arrival): TutorialBar | undefined {
  const offer = tutorial.offer;
  if (!offer) {
    return undefined;
  }
  const head = { kind: 'offer' as const, tutorial: tutorial.title };
  const text = words(offer.text[arrival]);
  return arrival === 'welcome'
    ? { ...head, title: offer.title, text, start: offer.start }
    : {
        ...head,
        text: [{ text: offer.title, as: 'strong' }, { text: ' ', as: 'plain' }, ...text],
        start: offer.take,
      };
}

/**
 * What the bar shows for `run` with the document at `now`; `alt` names the key `{alt}` stands
 * for, and `next` is the tutorial its finish leads on to.
 */
export function tutorialBar(
  run: TutorialRun,
  now: Snapshot,
  alt: string,
  next?: Tutorial,
): TutorialBar {
  const { tutorial } = run;
  const count = tutorial.steps.length;
  const step = run.step;
  if (!step) {
    const { finish } = tutorial;
    return {
      kind: 'finish',
      tutorial: tutorial.title,
      count,
      title: finish.title,
      text: phrased(finish.text, { alt }),
      ...(next && { next: { id: next.id, title: next.title } }),
      ...(finish.deeper && { deeper: finish.deeper }),
      starts: finish.starts ?? false,
    };
  }
  const head = {
    kind: 'step' as const,
    tutorial: tutorial.title,
    number: run.index + 1,
    count,
    title: step.title,
    last: run.index === count - 1,
  };
  const done = run.done;
  if (done) {
    const values = { alt, written: done.written };
    return {
      ...head,
      state: 'done',
      text: phrased(doneWords(step, done.how), values),
      note: phrased(step.doneNote ?? '', values),
    };
  }
  const missing = run.missing(now);
  if (missing.length) {
    return {
      ...head,
      state: 'missing',
      text: [
        { text: 'This step needs ', as: 'plain' },
        ...listed(missing),
        { text: ', which the diagram does not have.', as: 'plain' },
      ],
      note: phrased('**Put it back** adds what is missing and keeps the rest of your diagram.', {}),
    };
  }
  return {
    ...head,
    state: 'waiting',
    text: phrased(step.task, { alt }),
    note: phrased(step.note ?? '', { alt }),
  };
}

/** What a done step says, by how it got done. */
function doneWords(step: TutorialStep, how: How): string {
  switch (how) {
    case 'shown':
      return step.doneShown ?? step.done;
    case 'ahead':
      return step.doneAhead ?? step.done;
    default:
      // Done the way the task says, or the other way round.
      return (how === 'typed') === (step.by === 'text') ? step.done : (step.doneOther ?? step.done);
  }
}

/** Where a waiting step's rings go: ranges of the text, boxes on the canvas, and controls by id. */
export interface Rings {
  readonly text: readonly Range[];
  readonly canvas: readonly CanvasRing[];
  readonly controls: readonly string[];
}

export const NO_RINGS: Rings = { text: [], canvas: [], controls: [] };

/**
 * The rings of `step` in the document at `now`. `start` is the document as the step began: the
 * lines of what a view picks are ringed in the views the step's check counts (`counterparts`),
 * and in every view the ring names only when it counts none.
 */
export function ringsOf(step: TutorialStep, now: Snapshot, start: Model): Rings {
  const text: Range[] = [];
  const canvas: CanvasRing[] = [];
  const controls: string[] = [];
  for (const ring of step.rings) {
    const { inView, outsideView } = ring;
    if (
      (inView !== undefined && now.view !== inView) ||
      (outsideView !== undefined && now.view === outsideView)
    ) {
      continue;
    }
    switch (ring.kind) {
      case 'label': {
        const at = now.map && own(now.map.elements, ring.element);
        const range = at?.label ?? at?.name;
        if (range) {
          text.push(range);
        }
        break;
      }
      case 'box':
      case 'handle':
        canvas.push({ id: ring.element, handle: ring.kind === 'handle' });
        break;
      case 'control':
        controls.push(ring.id);
        break;
      case 'layout': {
        const range = now.map && own(now.map.views, ring.view)?.layout;
        if (range) {
          text.push(range);
        }
        break;
      }
      case 'style': {
        const range = blockHead(
          now,
          (now.model.styles ?? []).findIndex((rule) => ownBlock(rule, ring.of, ring.tag)),
        );
        if (range) {
          text.push(range);
        }
        break;
      }
      case 'line': {
        const line = lineBetween(now.model, ring.line);
        const range = line && now.map && own(now.map.relationships, line.id)?.decl;
        if (line && ring.on === 'canvas') {
          canvas.push({ line: line.id, ...(ring.end && { end: ring.end }) });
        } else if (range) {
          text.push(range);
        }
        break;
      }
      case 'selectors': {
        // A view added since the step began is not the step's: its lines get no ring while a
        // view the check counts is there.
        const counted = counterparts(ring.view, start, now.model).map(([view]) => view);
        // Each line once: `include a b` is one statement with two selectors.
        const seen = new Set<number>();
        for (const view of counted.length ? counted : viewsOf(ring.view, now.model)) {
          for (const { statement } of (now.map && own(now.map.views, view.id))?.selectors ?? []) {
            if (!seen.has(statement.from)) {
              seen.add(statement.from);
              text.push(statement);
            }
          }
        }
        break;
      }
      case 'lifeline':
        canvas.push({ lifeline: ring.element });
        break;
      case 'message': {
        const { scenario, ends } = ring.message;
        const placed = stepsOf(now.model, now.map, scenario).find((it) => joinsEnds(it.step, ends));
        if (placed) {
          canvas.push({ step: placed.row });
        }
        break;
      }
      case 'last-step': {
        // The last of the scenario's own steps: a frame is one, with all it holds.
        const last = (scenarioOf(now.model, ring.scenario)?.steps.length ?? 0) - 1;
        const range = stepsOf(now.model, now.map, ring.scenario).find(({ top }) => top === last)
          ?.spans?.decl;
        if (range) {
          text.push(range);
        }
        break;
      }
    }
  }
  return { text, canvas, controls };
}

import type {
  Box,
  DiaDraw,
  LayoutHint,
  Operation,
  RenderedView,
  Session,
  TextEdit,
} from '@diadraw/wasm';
import { changeBetween } from './format-settings';
import { showsElement } from './selection-edits';
import type { Range } from './source-marks';
import type { TutorialPlace } from './tutorial-record';
import {
  type Arrival,
  type DemoAction,
  grownText,
  NO_RINGS,
  offerBar,
  type Rings,
  type Snapshot,
  type Tutorial,
  type TutorialBar,
  tutorialBar,
  TutorialRun,
} from './tutorials';

/**
 * Runs a tutorial in the app (docs/design/onboarding.md): it reads the document each time the
 * canvas draws it, says through the bar where the person is, and does what the bar's buttons ask.
 * Before any is taken, it offers one to a newcomer through the same bar. The app is its host; it
 * holds no model logic and touches the page through the host only.
 */

/** A view as it is laid out, as far as telling what it draws takes. */
type Drawing = Pick<RenderedView, 'nodes' | 'listed'>;

/**
 * What a snapshot says its views draw (`Snapshot.draws`), for the host that takes the snapshot. A
 * view is laid out when first asked about, once: by `live`, the app's session, while `current`
 * says the app still has the snapshot's document, and after that by `own`, a session opened
 * with the snapshot's text. So the snapshot answers for its own moment whenever it is asked, and
 * keeps the answer. `live` and `own` give nothing for a view that cannot be laid out.
 */
export function drawsOf(
  current: () => boolean,
  live: (view: string) => Drawing | undefined,
  own: (view: string) => Drawing | undefined,
): NonNullable<Snapshot['draws']> {
  const shown = new Map<string, Drawing | undefined>();
  return (view, element) => {
    if (!shown.has(view)) {
      const drawn = current() ? live(view) : own(view);
      // Kept as long as the snapshot is: what tells whether an element is drawn, not the drawing.
      shown.set(view, drawn && { nodes: drawn.nodes, listed: drawn.listed });
    }
    const drawn = shown.get(view);
    return drawn && showsElement(drawn, element);
  };
}

/**
 * A view of the document `source` as the core draws it after some operations, for `redrawsOf`: a
 * session opened with the text does the operations and draws the view, so the document the app
 * has stays as it is. Nothing while the core is not loaded, and when the view cannot be laid
 * out or an operation cannot be done.
 */
export function drawnIn(
  core: Pick<DiaDraw, 'createSession'> | undefined,
  source: string,
): (view: string, operations: readonly Operation[]) => string | undefined {
  return (view, operations) => {
    let session: Session | undefined;
    try {
      session = core?.createSession(source);
      for (const operation of operations) {
        session?.apply(operation);
      }
      return session?.render(view).content;
    } catch {
      return undefined;
    } finally {
      session?.dispose();
    }
  };
}

/**
 * What a snapshot says of its drawing after a change (`Snapshot.redraws`), for the host that
 * takes the snapshot. `drawn` gives a view of the snapshot's document as the core draws it after
 * some operations, done to a copy (`drawnIn`); the same text for the same drawing, and nothing
 * when the view cannot be laid out or an operation cannot be done. A snapshot's document does
 * not change, so each answer is kept, and each view as it is drawn with nothing done: a step's
 * check and the place of what it found ask the same thing in turn. That holds one drawing for
 * each view asked about, for as long as the snapshot is held.
 */
export function redrawsOf(
  drawn: (view: string, operations: readonly Operation[]) => string | undefined,
): NonNullable<Snapshot['redraws']> {
  const unchanged = new Map<string, string | undefined>();
  const answers = new Map<string, boolean | undefined>();
  return (view, operations) => {
    const asked = JSON.stringify([view, operations]);
    if (!answers.has(asked)) {
      if (!unchanged.has(view)) {
        unchanged.set(view, drawn(view, []));
      }
      const is = unchanged.get(view);
      const then = is === undefined ? undefined : drawn(view, operations);
      answers.set(asked, then === undefined ? undefined : then !== is);
    }
    return answers.get(asked);
  };
}

/**
 * The one change of `source` that adds `steps` at the end of `scenario`: each goes below the one
 * before, so those after a frame's line (`opt "late"`) go into that frame. The core writes them one
 * at a time, in a session of its own with a copy of the text, so the text itself takes all of them
 * at once and one undo takes them back. Throws, as the core does, for a step that cannot be
 * written; none is then.
 */
export function stepsAdded(
  dd: Pick<DiaDraw, 'createSession'>,
  source: string,
  scenario: string,
  steps: readonly string[],
): TextEdit | undefined {
  const draft = dd.createSession(source);
  try {
    let row: number | undefined;
    for (const step of steps) {
      row = draft.editSteps(scenario, 'insert', row, step).row;
    }
    return changeBetween(source, draft.source);
  } finally {
    draft.dispose();
  }
}

/** What a tutorial asks of the app it runs in. */
export interface TutorialHost {
  /** The key that places a dragged box by its neighbours: Alt, or Option on a Mac. */
  readonly alt: string;
  /** The document as it is, with the view shown; none before a document is open. */
  snapshot(): Snapshot | undefined;

  /** `text` as a document just opened with it reads; none when it cannot be read here. */
  read(text: string): Snapshot | undefined;

  /** A view as the layout draws it now. */
  drawn(view: string): RenderedView | undefined;

  /**
   * The layout hint that dropping `element` at `box` in `view` would write, the box being placed
   * by its neighbours as a drag with the Alt key places it. Nothing is changed. None when the
   * drop would write no hint, or the core cannot say.
   */
  placed(view: string, element: string, box: Box): LayoutHint | undefined;

  /**
   * Does what a gesture would, as one change that undo takes back: an operation of the core, a
   * line drawn, moved or given a look, a box dropped or taken out of a view, a view chosen, a
   * message moved, steps added to a scenario. A line without a name is named before it is given
   * a look, as the properties panel names it, and that is a change of its own.
   */
  perform(action: DemoAction): void;

  /** Replaces the whole text as one change that undo takes back. */
  replace(text: string): void;

  /** Says `message` where the app says what it just did (its status line). */
  tell(message: string): void;

  /**
   * Opens `tutorial`'s practice diagram and starts it there (`TutorialDriver.start`), as the Help
   * menu's entry does. The person may decline, when that would discard their changes.
   */
  take(tutorial: Tutorial): void;

  /**
   * Asked as an offer is about to show: remembers that it was made, so that it is made once.
   * False when it was made before or cannot be remembered; the offer then does not show.
   */
  offering(): boolean;

  /** Shows the bar; none hides it. */
  show(bar: TutorialBar | undefined): void;

  /**
   * Rings what a step points at and tints the text it wrote. `written` undefined leaves the tint
   * where it is: it follows the text as that is edited.
   */
  mark(rings: Rings, written: readonly Range[] | undefined): void;

  /** Keeps where the person is for the next visit; none forgets it. */
  remember(place: TutorialPlace | undefined): void;

  /** Keeps that `tutorial` was taken to its end, for the tick beside it in Help's list. */
  finished(tutorial: Tutorial): void;
}

/** How a change the canvas drew was made: in the text, or by a gesture or another view. */
export type Change = 'typed' | 'drawn';

/**
 * How long the text rests before a typed step counts as done, in milliseconds: a label is typed a
 * letter at a time, and each letter is a change that leaves it different.
 */
export const QUIET = 900;

/** What the status line says when Put it back had to open the practice diagram again. */
export const STARTED_AFRESH = 'Opened the practice diagram afresh. Undo brings yours back.';

/**
 * What the status line says when Show me finds nothing it can do: the diagram has what the step
 * needs, but not as the step's gesture needs it (a box the view shown leaves out, a name taken).
 */
export const CANNOT_SHOW =
  'Show me cannot do this step in the diagram as it is. Skip step moves on.';

/** What the status line says when Show me is pressed while the text cannot be read. */
export const FIX_FIRST = 'Show me needs a text without errors. Fix it first.';

/** A button of the bar: a step's, and the offer's Start the tour (`start`) and Not now (`later`). */
export type TutorialButton = 'next' | 'skip' | 'show' | 'restore' | 'close' | 'start' | 'later';

const BUTTONS: readonly string[] = ['next', 'skip', 'show', 'restore', 'close', 'start', 'later'];

/** Whether this is the name of one of the bar's buttons. */
export const isTutorialButton = (name: string): name is TutorialButton => BUTTONS.includes(name);

/** Where `now`'s text has what made `run`'s step done, for the tint; nowhere when it is not. */
function tint(run: TutorialRun, now: Snapshot): readonly Range[] {
  const range = run.where(now);
  return range ? [range] : [];
}

/** Runs the tutorials: shows the bar, watches the document for a step being done, and moves on. */
export class TutorialDriver {
  readonly #host: TutorialHost;
  /** The tutorials in Help's order: a finish leads on to the one that follows. */
  readonly #tutorials: readonly Tutorial[];
  #run: TutorialRun | undefined;
  /**
   * The tutorial the bar offers to a newcomer, and in which words; none once it is taken or the
   * offer is closed.
   */
  #offered: { readonly tutorial: Tutorial; readonly arrival: Arrival } | undefined;
  /** The bar shows; false after the person closed it, while the practice diagram stays open. */
  #shown = false;
  /** A typed change waiting for the text to rest, with the document as it was typed. */
  #typed: { readonly now: Snapshot; readonly timer: ReturnType<typeof setTimeout> } | undefined;
  /** Show me is doing its step: what the host draws meanwhile is Show me's doing. */
  #showing = false;
  /** The bar as last shown, to show it again only when it differs. */
  #bar = '';

  constructor(host: TutorialHost, tutorials: readonly Tutorial[] = []) {
    this.#host = host;
    this.#tutorials = tutorials;
  }

  /** The tutorial the open document is the practice diagram of, its bar shown or closed. */
  get tutorial(): Tutorial | undefined {
    return this.#run?.tutorial;
  }

  /** Whether the tutorial is past its last step. */
  get finished(): boolean {
    return !!this.#run?.finished;
  }

  /**
   * Offers `tutorial` to a newcomer who has open what `arrival` says, if the host can remember
   * that it did. The offer stays until they answer it or take a tutorial; nothing starts by
   * itself.
   */
  offer(tutorial: Tutorial, arrival: Arrival): void {
    const bar = this.#run ? undefined : offerBar(tutorial, arrival);
    if (bar && this.#host.offering()) {
      this.#offered = { tutorial, arrival };
      this.#host.show(bar);
    }
  }

  /**
   * Another document took the place of the open one. A tutorial is over: it runs in its practice
   * diagram alone. An offer waits on, in the words that hold beside any diagram: what it said of
   * the diagram the person arrived with is not true of this one.
   */
  replaced(): void {
    this.end();
    const offered = this.#offered;
    if (!offered || offered.arrival === 'file') {
      return;
    }
    const bar = offerBar(offered.tutorial, 'file');
    if (bar) {
      this.#offered = { tutorial: offered.tutorial, arrival: 'file' };
      this.#host.show(bar);
    }
  }

  /** Starts `tutorial` in its practice diagram, which the host has just opened. */
  start(tutorial: Tutorial): void {
    this.end();
    const now = this.#host.snapshot();
    if (now) {
      // The step's bar takes the offer's place.
      this.#offered = undefined;
      this.#run = new TutorialRun(tutorial, now, undefined, this.#grown(tutorial));
      this.#shown = true;
      this.#entered(now);
    }
  }

  /**
   * Picks `tutorial` up where `place` says, in its practice diagram as a reload restored it.
   * `origin` is that diagram as the tutorial opens it.
   */
  resume(tutorial: Tutorial, origin: Snapshot, place: TutorialPlace): void {
    this.end();
    const now = this.#host.snapshot();
    if (now) {
      this.#offered = undefined;
      const at = { index: place.step, now };
      this.#run = new TutorialRun(tutorial, origin, at, this.#grown(tutorial));
      this.#shown = place.shown;
      this.#entered(now);
    }
  }

  /**
   * Shows the bar again at the step it was closed on. Whether there was a tutorial to go back
   * to.
   */
  reopen(): boolean {
    const run = this.#run;
    const now = run && this.#host.snapshot();
    if (!run || !now) {
      return false;
    }
    if (!this.#shown) {
      this.#shown = true;
      this.#remember();
      // Closing the bar took the tint away with it.
      this.#refresh(now, tint(run, now));
    }
    return true;
  }

  /**
   * The tutorial is over: its practice diagram is no longer the open document, or the person
   * left the finish.
   */
  end(): void {
    if (!this.#run) {
      return;
    }
    this.#rest();
    this.#run = undefined;
    this.#showing = false;
    this.#hide();
    this.#host.remember(undefined);
  }

  /**
   * The canvas drew the document: after a change made `how`, or with another view shown (`drawn`).
   * A drawn change counts at once. A typed one counts when the text has rested, so the step is
   * not done by the first letter of a name.
   */
  observed(how: Change): void {
    const run = this.#run;
    const now = run && this.#host.snapshot();
    if (!run || !now) {
      return;
    }
    const showing = this.#showing;
    // The run keeps the last text that could be read, for a step entered later in one that
    // cannot. A tutorial picked up in a text with an error starts its step at the first text
    // that can be read, and may find the step done there.
    let written: readonly Range[] | undefined = run.seen(now) ? tint(run, now) : undefined;
    if (!run.done && !run.finished) {
      const waited = this.#typed?.now;
      this.#rest();
      if (how === 'typed' && !showing) {
        this.#typed = { now, timer: setTimeout(() => this.#rested(), QUIET) };
      } else {
        // What was typed just before counts as typed, whatever was drawn after it.
        written =
          (waited && this.#settle(run, waited, 'typed', now)) ??
          this.#settle(run, now, showing ? 'shown' : how, now);
      }
    }
    this.#refresh(now, written);
  }

  /** A button of the bar was pressed. */
  press(button: TutorialButton): void {
    const offered = this.#offered;
    if (offered) {
      if (button === 'start') {
        // The offer stays if the person declines to leave their diagram for the practice one.
        this.#host.take(offered.tutorial);
      } else if (button === 'later' || button === 'close') {
        this.#offered = undefined;
        this.#host.show(undefined);
      }
      return;
    }
    const run = this.#run;
    const now = run && this.#host.snapshot();
    if (!run || !now) {
      return;
    }
    // A button pressed is the text at rest: what was typed and waiting counts now, before the
    // button does anything.
    if (this.#typed) {
      this.#rested();
    }
    switch (button) {
      case 'next':
      case 'skip':
        run.advance(now);
        this.#entered(now);
        break;
      case 'show': {
        const step = run.step;
        if (!step || run.done) {
          break;
        }
        // A text with an error has only part of a model, and nothing done in it would count.
        if (now.errors) {
          this.#host.tell(FIX_FIRST);
          break;
        }
        const action = run.demo(
          now,
          (view) => this.#host.drawn(view),
          (view, element, box) => this.#host.placed(view, element, box),
        );
        if (!action) {
          this.#host.tell(CANNOT_SHOW);
        } else {
          this.#showing = true;
          try {
            this.#host.perform(action);
          } finally {
            this.#showing = false;
          }
          // The host may draw the change only later, as the person's own. It is read here, as
          // Show me's.
          const after = this.#host.snapshot();
          if (after && !run.done) {
            run.seen(after);
            this.#refresh(after, this.#settle(run, after, 'shown', after));
          }
        }
        break;
      }
      case 'restore': {
        if (!run.missing(now).length) {
          break;
        }
        const back = run.putBack(now);
        if (back) {
          this.#host.perform(back);
        }
        let after = this.#host.snapshot();
        // The last resort, for what the core refuses to add (it then changes nothing): the
        // practice diagram afresh, with what the steps add to it, which has all a step needs.
        // It takes the person's diagram with it, so they are told, and undo brings theirs back.
        if (after && (after.errors || run.missing(after).length)) {
          this.#host.replace(grownText(run.tutorial));
          this.#host.tell(STARTED_AFRESH);
          after = this.#host.snapshot();
        }
        if (after) {
          run.restart(after);
          this.#entered(after);
        }
        break;
      }
      case 'close':
        if (run.finished) {
          this.end();
        } else {
          this.#shown = false;
          this.#hide();
          this.#remember();
        }
        break;
    }
  }

  /** The text rested after a typed change, or a button was pressed. */
  #rested(): void {
    const run = this.#run;
    this.#rest();
    const now = run && this.#host.snapshot();
    if (run && now) {
      const written = run.seen(now) ? tint(run, now) : this.#settle(run, now, 'typed', now);
      if (written) {
        this.#refresh(now, written);
      }
    }
  }

  /** Forgets the typed change that was waiting. */
  #rest(): void {
    clearTimeout(this.#typed?.timer);
    this.#typed = undefined;
  }

  /**
   * Reads the document as it was at `at`, after a change made `how`. When that made the step
   * done: where `now`'s text has what the step wrote (nowhere, once the text no longer has it).
   */
  #settle(
    run: TutorialRun,
    at: Snapshot,
    how: Change | 'shown',
    now: Snapshot,
  ): readonly Range[] | undefined {
    return run.observe(at, how) ? tint(run, now) : undefined;
  }

  /**
   * The practice diagram of `tutorial` with what its steps add to it, as a document reads; none
   * for a tutorial whose steps add nothing a later step needs.
   */
  #grown(tutorial: Tutorial): Snapshot | undefined {
    return tutorial.adds === undefined ? undefined : this.#host.read(grownText(tutorial));
  }

  /** The tutorial that follows `tutorial` in Help's list. */
  #next(tutorial: Tutorial): Tutorial | undefined {
    const at = this.#tutorials.indexOf(tutorial);
    return at < 0 ? undefined : this.#tutorials[at + 1];
  }

  /** A step was entered (or the finish): the place is kept and the bar says it. */
  #entered(now: Snapshot): void {
    this.#remember();
    const run = this.#run;
    if (run?.finished) {
      this.#host.finished(run.tutorial);
    }
    // A step that is done already tints what made it so; any other takes the last tint away.
    this.#refresh(now, run ? tint(run, now) : []);
  }

  /** Remembers the step the person is on, for the next visit. */
  #remember(): void {
    const run = this.#run;
    if (run) {
      this.#host.remember({ tutorial: run.tutorial.id, step: run.index, shown: this.#shown });
    }
  }

  /** Shows the bar and the marks for the document at `now`; `written` as `mark` takes it. */
  #refresh(now: Snapshot, written: readonly Range[] | undefined): void {
    const run = this.#run;
    if (!run || !this.#shown) {
      return;
    }
    const bar = tutorialBar(run, now, this.#host.alt, this.#next(run.tutorial));
    const key = JSON.stringify(bar);
    if (key !== this.#bar) {
      this.#bar = key;
      this.#host.show(bar);
    }
    if (bar.kind === 'step' && bar.state === 'waiting' && run.step) {
      this.#host.mark(run.rings(now), []);
    } else if (bar.kind === 'step' && bar.state === 'done') {
      this.#host.mark(NO_RINGS, written);
    } else {
      this.#host.mark(NO_RINGS, []);
    }
  }

  /** Takes the bar and the marks away. */
  #hide(): void {
    this.#bar = '';
    this.#host.show(undefined);
    this.#host.mark(NO_RINGS, []);
  }
}

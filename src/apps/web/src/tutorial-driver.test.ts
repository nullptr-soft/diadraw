import {
  type Box,
  loadDiaDraw,
  type Operation,
  type RenderedView,
  type Session,
  type Style,
} from '@diadraw/wasm';
import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { styleId } from './automation-ids';
import { LAYOUT } from './layout';
import { LINES } from './lines';
import { LOOK } from './look';
import { showsElement } from './selection-edits';
import type { Range } from './source-marks';
import { STORY } from './story';
import { documentFields, documentOperation, restyled, writeRelationship } from './style-fields';
import { TOUR } from './tour';
import {
  CANNOT_SHOW,
  drawnIn,
  drawsOf,
  FIX_FIRST,
  isTutorialButton,
  QUIET,
  redrawsOf,
  STARTED_AFRESH,
  stepsAdded,
  TutorialDriver,
  type TutorialHost,
} from './tutorial-driver';
import { TUTORIALS } from './tutorial-list';
import type { TutorialPlace } from './tutorial-record';
import {
  type DemoAction,
  grownText,
  type Rings,
  type Snapshot,
  type Tutorial,
  type TutorialBar,
  type Words,
} from './tutorials';
import { VIEWS } from './views';

const dd = await loadDiaDraw();

const snap = (session: Session, view: string | undefined): Snapshot => {
  const state = session.state();
  const source = session.source;
  // What each view draws, laid out now: the session may be gone when a check asks.
  const drawn = new Map(
    state.views.map(({ id }) => {
      try {
        return [id, session.render(id)] as const;
      } catch {
        return [id, undefined] as const;
      }
    }),
  );
  return {
    model: state.model,
    view,
    source: session.source,
    map: dd.parse(session.source).sourceMap,
    errors: state.diagnostics.some((d) => d.severity === 'error'),
    warnings: state.diagnostics.filter((d) => d.severity === 'warning'),
    redraws: redrawsOf(drawnIn(dd, source)),
    draws: (id, element) => {
      const rendered = drawn.get(id);
      return rendered && showsElement(rendered, element);
    },
  };
};

/** `view` as `session` lays it out; none when it cannot. */
const laidOut = (session: Session, view: string): RenderedView | undefined => {
  try {
    return session.render(view);
  } catch {
    return undefined;
  }
};

/** The bar's words with their marks, as a tutorial writes them. */
const marked = (runs: readonly Words[]): string =>
  runs
    .map((run) =>
      run.as === 'code' ? `\`${run.text}\`` : run.as === 'strong' ? `**${run.text}**` : run.text,
    )
    .join('');

/** The tour's practice diagram as it opens, for a tutorial picked up again. */
function origin(): Snapshot {
  const session = dd.createSession(TOUR.document);
  try {
    return snap(session, undefined);
  } finally {
    session.dispose();
  }
}

/** How long the app takes to draw a change a gesture made, in milliseconds. */
const DRAWS = 60;

/**
 * A host as the app is one: a session, the view shown, and what the driver last asked of it.
 * With `late`, it draws what Show me and Put it back change a moment later, as the app does: the
 * driver hears of the change only then.
 */
function app(text = TOUR.document, late = false, tutorials: readonly Tutorial[] = []) {
  const session = dd.createSession(text);
  const page = {
    session,
    view: session.state().views[0]?.id,
    bar: undefined as TutorialBar | undefined,
    rings: undefined as Rings | undefined,
    /** The tint, as the text pane keeps it: `mark` without one leaves it. */
    written: [] as readonly Range[],
    place: undefined as TutorialPlace | undefined,
    shows: 0,
    /** The core refuses every operation, as it does one that cannot be applied. */
    refuses: false,
    /** What the status line was last told. */
    told: undefined as string | undefined,
    /** The tutorial the offer's button asked for. */
    took: undefined as Tutorial | undefined,
    /** The person keeps their diagram when asked whether to discard its changes. */
    declines: false,
    /** The browser can remember that an offer was made, and how often it was asked to. */
    remembers: true,
    offerings: 0,
    /** The tutorials the driver said were taken to their end, each time it said so. */
    finished: [] as string[],
    /** The finish's bar; fails when a step, an offer or no bar shows. */
    get finish(): TutorialBar & { kind: 'finish' } {
      if (page.bar?.kind !== 'finish') {
        throw new Error('no finish shows');
      }
      return page.bar;
    },

    /** The offer's bar; fails when a step, the finish or no bar shows. */
    get offer(): TutorialBar & { kind: 'offer' } {
      if (page.bar?.kind !== 'offer') {
        throw new Error('no offer shows');
      }
      return page.bar;
    },

    /** The person opens another document, as the app loads one. */
    open(next: string) {
      session.setSource(next);
      page.view = session.state().views[0]?.id;
      driver.replaced();
    },

    /** What the step says, with its marks. */
    get said(): string {
      return marked(page.step.text);
    },

    /** The step's bar; fails when the finish or no bar shows. */
    get step(): TutorialBar & { kind: 'step' } {
      if (page.bar?.kind !== 'step') {
        throw new Error('no step shows');
      }
      return page.bar;
    },
    quoted: () => page.written.map((r) => session.source.slice(r.from, r.to)),
    /** The person types: the whole text becomes `next`. */
    type(next: string) {
      session.setSource(next);
      driver.observed('typed');
    },

    /** The person chooses another view. */
    show(view: string) {
      page.view = view;
      driver.observed('drawn');
    },

    /** The person draws a line. */
    connect(from: string, to: string) {
      session.connect(from, to);
      driver.observed('drawn');
    },

    /** The person deletes an element on the canvas. */
    remove(id: string) {
      session.apply({ type: 'removeElement', id });
      driver.observed('drawn');
    },

    /** The person takes an element out of the view shown, as Remove from this view does. */
    leaveOut(id: string) {
      session.removeFromView(page.view!, { elements: [id], relationships: [] });
      driver.observed('drawn');
    },

    /**
     * The person drags a box of the view shown to `box`: `freeform` as a plain drag leaves it,
     * otherwise placed by its neighbours, as a drag with the Alt key places it.
     */
    drop(id: string, box: Box, freeform: boolean) {
      session.drop(page.view!, id, box, freeform);
      driver.observed('drawn');
    },

    /** The person changes the document beside the text, as a field of the properties panel does. */
    apply(operation: Operation) {
      session.apply(operation);
      driver.observed('drawn');
    },

    /** The person deletes a view. */
    removeView(id: string) {
      session.apply({ type: 'removeView', id });
      page.view = session.state().views[0]?.id;
      driver.observed('drawn');
    },

    /**
     * The person gives line `id` a look in the properties panel, as the app applies it
     * (`#updateRelationship` in app.ts): a line without a name is named, which the canvas draws,
     * and then the `style` block of that name is written, which it draws again.
     */
    style(id: string, style: Style) {
      styleLine(id, style, () => driver.observed('drawn'));
    },

    /** The person drags the circle at an end of line `id` onto `onto`. */
    reconnect(id: string, end: 'source' | 'target', onto: string) {
      session.reconnect(id, end, onto);
      driver.observed('drawn');
    },
  };
  /**
   * Line `id` given the look `style` through what the app calls for the properties panel and for
   * Show me: named if it has no name, then the block of that name. `drawn` after each change.
   */
  const styleLine = (id: string, style: Style, drawn: () => void): void => {
    const asked = restyled(session.state().model, id, style);
    expect(asked, id).toBeDefined();
    /** `run`, and `drawn` when it changed the text. */
    const changing = <T>(run: () => T): T => {
      const was = session.source;
      const result = run();
      if (session.source !== was) {
        drawn();
      }
      return result;
    };
    writeRelationship(
      {
        model: () => session.state().model,
        lineName: (line) => session.lineName(line),
        apply: (operation) => changing(() => session.apply(operation)),
        update: (relationship, name) =>
          changing(() => session.updateRelationship(relationship, name).id),
        tell: (message) => expect.fail(message),
      },
      asked!.relationship,
      asked!.name,
    );
  };
  /** The canvas draws a change the session made. */
  const draw = (): void => {
    if (late) {
      setTimeout(() => driver.observed('drawn'), DRAWS);
    } else {
      driver.observed('drawn');
    }
  };
  const perform = (action: DemoAction): void => {
    switch (action.kind) {
      case 'apply': {
        if (page.refuses) {
          break;
        }
        const { view } = page;
        const show = view !== undefined && action.show?.length ? action.show : undefined;
        session.apply(action.operation, show && view ? { view, elements: show } : undefined);
        draw();
        // The view the step is about is chosen at once, as the app does it.
        if (action.view !== undefined) {
          page.show(action.view);
        }
        break;
      }
      case 'connect':
        session.connect(action.from, action.to);
        draw();
        break;
      case 'leave-out':
        page.show(action.view);
        session.removeFromView(action.view, { elements: [action.element], relationships: [] });
        draw();
        break;
      case 'drop':
        // Another view is drawn at once; the drop in it a moment later.
        page.show(action.view);
        session.drop(action.view, action.element, action.box, action.freeform);
        draw();
        break;
      case 'show-view':
        page.show(action.view);
        break;
      case 'style-line':
        styleLine(action.id, action.style, draw);
        break;
      case 'reconnect':
        session.reconnect(action.id, action.end, action.onto);
        draw();
        break;
      case 'add-steps': {
        page.show(action.view);
        // One change of the text, as the app makes it.
        const { source } = session;
        const { from, to, insert } = stepsAdded(dd, source, action.scenario, action.steps)!;
        session.setSource(source.slice(0, from) + insert + source.slice(to));
        draw();
        break;
      }
      case 'step-gesture':
        page.show(action.view);
        session.editStepsOnCanvas(action.scenario, action.gesture);
        draw();
        break;
    }
  };
  const host: TutorialHost = {
    alt: 'Alt',
    snapshot: () => {
      const taken = snap(session, page.view);
      // As the app answers what a view draws: by its session while that has this text, and by
      // a session opened with the text once it has another.
      const draws = drawsOf(
        () => session.source === taken.source,
        (view) => laidOut(session, view),
        (view) => {
          const own = dd.createSession(taken.source);
          try {
            return laidOut(own, view);
          } finally {
            own.dispose();
          }
        },
      );
      return { ...taken, draws };
    },
    read: (text) => {
      const opened = dd.createSession(text);
      try {
        return snap(opened, undefined);
      } finally {
        opened.dispose();
      }
    },
    drawn: (view) => session.render(view),
    placed: (view, element, box) => session.dropHint(view, element, box, false),
    perform,
    replace: (next) => session.setSource(next),
    tell: (message) => {
      page.told = message;
    },
    take: (tutorial) => {
      page.took = tutorial;
      if (!page.declines) {
        // As the app does it: the practice diagram opens, and the tutorial starts in it.
        page.open(tutorial.document);
        driver.start(tutorial);
      }
    },
    offering: () => {
      page.offerings++;
      return page.remembers;
    },
    show: (bar) => {
      page.bar = bar;
      page.shows++;
    },
    mark: (rings, written) => {
      page.rings = rings;
      page.written = written ?? page.written;
    },
    remember: (place) => {
      page.place = place;
    },
    finished: (tutorial) => {
      page.finished.push(tutorial.id);
    },
  };
  const driver = new TutorialDriver(host, tutorials);
  return { page, driver };
}

const renamed = (text: string, to: string): string => text.replace('"Shop"', `"${to}"`);

describe('TutorialDriver', () => {
  beforeEach(() => {
    vi.useFakeTimers();
  });

  afterEach(() => {
    vi.useRealTimers();
  });

  it('starts at the first step, rings what it points at and keeps the place', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    expect(driver.tutorial).toBe(TOUR);
    expect(page.step).toMatchObject({ number: 1, count: 4, title: 'Write it', state: 'waiting' });
    expect(page.rings?.text.map((r) => TOUR.document.slice(r.from, r.to))).toEqual(['"Shop"']);
    expect(page.place).toEqual({ tutorial: 'tour', step: 0, shown: true });
  });

  it('counts a typed change once the text has rested', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    page.type(renamed(TOUR.document, 'B'));
    expect(page.step.state).toBe('waiting');
    // Another letter before the rest starts the wait again.
    vi.advanceTimersByTime(QUIET - 1);
    page.type(renamed(TOUR.document, 'Bo'));
    vi.advanceTimersByTime(QUIET - 1);
    expect(page.step.state).toBe('waiting');
    vi.advanceTimersByTime(1);
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(TOUR.steps[0]!.done);
    expect(page.quoted()).toEqual(['"Bo"']);
    expect(page.rings).toEqual({ text: [], canvas: [], controls: [] });
  });

  it('waits while the text has an error', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    // The label's closing quote is not typed yet: the core reads no Payments from such a text,
    // which is not the person deleting it.
    page.type(TOUR.document.replace('"Shop"', '"Bookshop'));
    expect(page.session.state().model.elements.payments).toBeUndefined();
    expect(page.step.state).toBe('waiting');
    vi.advanceTimersByTime(QUIET);
    expect(page.step.state).toBe('waiting');
    expect(page.rings?.text).toHaveLength(1);
    page.type(renamed(TOUR.document, 'Bookshop'));
    vi.advanceTimersByTime(QUIET);
    expect(page.step.state).toBe('done');
  });

  it('counts a drawn change at once, and quotes what it wrote', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    driver.press('skip');
    expect(page.step).toMatchObject({ number: 2, state: 'waiting' });
    expect(page.rings?.canvas).toEqual([
      { id: 'shop', handle: true },
      { id: 'payments', handle: false },
    ]);
    page.connect('shop', 'payments');
    expect(page.step.state).toBe('done');
    expect(page.said).toContain('DiaDraw wrote `shop -> payments` for you');
    expect(page.quoted()).toEqual(['shop -> payments']);
  });

  it('counts what was typed as typed when something is drawn before the text rested', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    page.type(renamed(TOUR.document, 'Bookshop'));
    page.connect('shop', 'payments');
    expect(page.step).toMatchObject({ number: 1, state: 'done' });
    expect(page.said).toBe(TOUR.steps[0]!.done);
    // The tint is on the label where the text has it now.
    expect(page.quoted()).toEqual(['"Bookshop"']);
    vi.advanceTimersByTime(QUIET);
    expect(page.step.number).toBe(1);
  });

  it('keeps a done step done and its tint in place while the person goes on editing', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    driver.press('skip');
    page.connect('shop', 'payments');
    const shows = page.shows;
    page.type(page.session.source.replace('shop -> payments', ''));
    vi.advanceTimersByTime(QUIET);
    expect(page.step).toMatchObject({ number: 2, state: 'done' });
    // The same bar is not shown twice.
    expect(page.shows).toBe(shows);
  });

  it('does each step by Show me, at once, to the finish', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    for (const [index, step] of TOUR.steps.entries()) {
      expect(page.step).toMatchObject({ number: index + 1, state: 'waiting' });
      driver.press('show');
      expect(page.step.state).toBe('done');
      // Show me did it, typed step or drawn: the words say so and not that the person did.
      expect(page.said).toBe(
        (step.doneShown ?? step.done).replace('{written}', page.quoted()[0] ?? ''),
      );
      expect(page.said).not.toMatch(/\{\w+\}/);
      expect(page.step.last).toBe(index === TOUR.steps.length - 1);
      expect(step.title).toBe(page.step.title);
      driver.press('next');
    }
    expect(page.bar).toMatchObject({ kind: 'finish', title: TOUR.finish.title });
    expect(driver.finished).toBe(true);
    expect(page.place).toEqual({ tutorial: 'tour', step: 4, shown: true });
    expect(page.view).toBe('inside');
    // Keep drawing: the tutorial is over and the diagram stays.
    driver.press('close');
    expect(page.bar).toBeUndefined();
    expect(page.place).toBeUndefined();
    expect(driver.tutorial).toBeUndefined();
    expect(page.session.source).toContain('shop -> payments');
  });

  it('shows a step that is done already as done', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    page.connect('shop', 'payments');
    expect(page.step).toMatchObject({ number: 1, state: 'waiting' });
    driver.press('skip');
    expect(page.step).toMatchObject({ number: 2, state: 'done' });
    expect(page.quoted()).toEqual(['shop -> payments']);
  });

  it('takes a button pressed for the text at rest: what was typed counts before it', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    driver.press('skip');
    // The step's line is typed, and Show me pressed before the text has rested.
    const typed = TOUR.document.replace(
      '  customer -> shop.web "orders"\n',
      '  customer -> shop.web "orders"\n  shop -> payments\n',
    );
    page.type(typed);
    expect(page.step.state).toBe('waiting');
    driver.press('show');
    // The step is done by what was typed, and Show me draws no second line.
    expect(page.step.state).toBe('done');
    expect(page.said).toContain('You wrote `shop -> payments`');
    expect(page.session.source).toBe(typed);
    expect(page.quoted()).toEqual(['shop -> payments']);
    vi.advanceTimersByTime(QUIET);
    expect(page.session.source).toBe(typed);
    // A label half typed is done the same way: its name is the person's, not Show me's.
    const naming = app();
    naming.driver.start(TOUR);
    naming.page.type(renamed(TOUR.document, 'B'));
    naming.driver.press('show');
    expect(naming.page.said).toBe(TOUR.steps[0]!.done);
    expect(naming.page.quoted()).toEqual(['"B"']);
    // And Skip step moves on from a step that what was typed had done.
    const skipping = app();
    skipping.driver.start(TOUR);
    skipping.page.type(renamed(TOUR.document, 'B'));
    skipping.driver.press('skip');
    expect(skipping.page.step).toMatchObject({ number: 2, state: 'waiting' });
    vi.advanceTimersByTime(QUIET);
    expect(skipping.page.step).toMatchObject({ number: 2, state: 'waiting' });
  });

  it('does not show a step while the text has an error, and says why', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    const broken = TOUR.document.replace('"Shop"', '"Shop');
    page.type(broken);
    vi.advanceTimersByTime(QUIET);
    driver.press('show');
    expect(page.told).toBe(FIX_FIRST);
    expect(page.session.source).toBe(broken);
    expect(page.step.state).toBe('waiting');
  });

  it('tells what Show me did as Show me’s when the app draws it only later', () => {
    const { page, driver } = app(TOUR.document, true);
    driver.start(TOUR);
    for (const step of TOUR.steps) {
      driver.press('show');
      // Done at once, in Show me's words, before the canvas has drawn anything.
      const said = (step.doneShown ?? step.done).replace('{written}', page.quoted()[0] ?? '');
      expect(page.step.state, step.title).toBe('done');
      expect(page.said, step.title).toBe(said);
      const tinted = page.quoted();
      const shows = page.shows;
      // The canvas draws it: that is no change of the person's, and nothing is said again.
      vi.advanceTimersByTime(DRAWS);
      expect(page.said, step.title).toBe(said);
      expect(page.quoted(), step.title).toEqual(tinted);
      expect(page.shows, step.title).toBe(shows);
      driver.press('next');
    }
    expect(driver.finished).toBe(true);
  });

  it('tells what Show me did as Show me’s, also when it first shows another view', () => {
    const shown = 'Shown `{written}`.';
    const { page, driver } = app();
    driver.start({
      ...TOUR,
      steps: TOUR.steps.map((step, n) => (n === 2 ? { ...step, doneShown: shown } : step)),
    });
    driver.press('skip');
    driver.press('skip');
    page.show('inside');
    expect(page.step).toMatchObject({ number: 3, state: 'waiting' });
    driver.press('show');
    expect(page.view).toBe('overview');
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(shown.replace('{written}', page.quoted()[0]!));
    expect(page.quoted()[0]).toMatch(/^pin payments at /);
  });

  it('counts the change after a Show me that changed nothing as the person’s own', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    page.refuses = true;
    driver.press('show');
    expect(page.step.state).toBe('waiting');
    // Typed after it, a label waits for the text to rest as any typed label does.
    page.type(renamed(TOUR.document, 'B'));
    expect(page.step.state).toBe('waiting');
    vi.advanceTimersByTime(QUIET);
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(TOUR.steps[0]!.done);
  });

  it('puts back what a step needs and keeps the rest of the diagram', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    page.type(renamed(TOUR.document, 'Bookshop'));
    vi.advanceTimersByTime(QUIET);
    driver.press('next');
    page.remove('payments');
    expect(page.session.source).not.toContain('payments');
    expect(page.step).toMatchObject({ number: 2, state: 'missing' });
    expect(page.said).toBe('This step needs **Payments**, which the diagram does not have.');
    expect(page.rings?.canvas).toEqual([]);
    driver.press('restore');
    expect(page.session.state().diagnostics).toEqual([]);
    expect(page.session.source).toContain('payments = system "Payments"');
    // The name the person gave the shop in the step before is still theirs.
    expect(page.session.source).toContain('"Bookshop"');
    // Payments is drawn again in the view shown, so the step can be done.
    expect(Object.keys(page.session.render('overview').nodes)).toContain('payments');
    expect(page.step).toMatchObject({ number: 2, state: 'waiting' });
    page.connect('shop', 'payments');
    expect(page.step.state).toBe('done');
  });

  it('puts back an element with what it held, its lines and the view of it', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    driver.press('skip');
    page.remove('shop');
    expect(Object.keys(page.session.state().model.views)).toEqual(['overview']);
    expect(page.said).toBe('This step needs **Shop**, which the diagram does not have.');
    driver.press('restore');
    const { model, diagnostics } = page.session.state();
    const start = origin().model;
    expect(diagnostics).toEqual([]);
    expect(Object.keys(model.elements).sort()).toEqual(Object.keys(start.elements).sort());
    expect(Object.keys(model.relationships).sort()).toEqual(
      Object.keys(start.relationships).sort(),
    );
    expect(page.step).toMatchObject({ number: 2, state: 'waiting' });
    // The last step needs the view of the shop, which went with it.
    driver.press('skip');
    driver.press('skip');
    expect(page.said).toBe('This step needs **inside**, which the diagram does not have.');
    driver.press('restore');
    expect(page.session.state().diagnostics).toEqual([]);
    expect(page.session.state().model.views.inside).toMatchObject({ scope: 'shop' });
    expect(page.step).toMatchObject({ number: 4, state: 'waiting' });
  });

  it('puts a view back as the diagram is now, without what the person deleted', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    page.type(renamed(TOUR.document, 'Bookshop'));
    vi.advanceTimersByTime(QUIET);
    driver.press('next');
    page.connect('shop', 'payments');
    driver.press('next');
    // The person deletes the customer, and then the view the step is done in.
    page.remove('customer');
    page.removeView('overview');
    expect(page.step).toMatchObject({ number: 3, state: 'missing' });
    expect(page.said).toBe('This step needs **overview**, which the diagram does not have.');
    driver.press('restore');
    const { model, diagnostics } = page.session.state();
    expect(diagnostics).toEqual([]);
    // The view is back and shows what is there; nothing was opened afresh.
    expect(page.told).toBeUndefined();
    expect(model.views.overview?.include).toEqual(['shop', 'payments']);
    expect(model.elements.customer).toBeUndefined();
    expect(model.elements.shop?.name).toBe('Bookshop');
    expect(Object.keys(model.relationships)).toContain('shop->payments');
    expect(page.step).toMatchObject({ number: 3, state: 'waiting' });
  });

  it('opens the practice diagram afresh when the core cannot put it back, and says so', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    driver.press('skip');
    page.remove('payments');
    page.refuses = true;
    driver.press('restore');
    expect(page.session.source).toBe(TOUR.document);
    expect(page.told).toBe(STARTED_AFRESH);
    expect(page.step).toMatchObject({ number: 2, state: 'waiting' });
  });

  it('puts nothing back when nothing is missing', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    page.type(renamed(TOUR.document, 'Bookshop'));
    vi.advanceTimersByTime(QUIET);
    const text = page.session.source;
    driver.press('restore');
    expect(page.session.source).toBe(text);
    expect(page.step).toMatchObject({ number: 1, state: 'done' });
  });

  it('closes its bar and comes back at the same step', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    driver.press('skip');
    driver.press('close');
    expect(page.bar).toBeUndefined();
    expect(page.rings).toEqual({ text: [], canvas: [], controls: [] });
    expect(page.place).toEqual({ tutorial: 'tour', step: 1, shown: false });
    expect(driver.tutorial).toBe(TOUR);
    // What the person does meanwhile still counts.
    page.connect('shop', 'payments');
    expect(page.bar).toBeUndefined();
    expect(page.quoted()).toEqual([]);
    expect(driver.reopen()).toBe(true);
    expect(page.step).toMatchObject({ number: 2, state: 'done' });
    // The tint is back with the bar, on what the step wrote.
    expect(page.quoted()).toEqual(['shop -> payments']);
    expect(page.place).toEqual({ tutorial: 'tour', step: 1, shown: true });
  });

  it('has nothing to go back to before a tutorial starts or after it ends', () => {
    const { page, driver } = app();
    expect(driver.reopen()).toBe(false);
    driver.press('next');
    driver.observed('drawn');
    expect(page.bar).toBeUndefined();
    driver.start(TOUR);
    driver.end();
    expect(page.bar).toBeUndefined();
    expect(page.place).toBeUndefined();
    expect(driver.reopen()).toBe(false);
    // A change that was waiting for the text to rest is forgotten with it.
    driver.start(TOUR);
    page.type(renamed(TOUR.document, 'Bookshop'));
    driver.end();
    vi.advanceTimersByTime(QUIET);
    expect(page.bar).toBeUndefined();
  });

  it('picks a tutorial up at its step after a reload', () => {
    const { page, driver } = app(renamed(TOUR.document, 'Bookshop'));
    driver.resume(TOUR, origin(), { tutorial: 'tour', step: 1, shown: true });
    expect(page.step).toMatchObject({ number: 2, state: 'waiting' });
    // A step left done is done again: its result is in the diagram.
    driver.resume(TOUR, origin(), { tutorial: 'tour', step: 0, shown: true });
    expect(page.step).toMatchObject({ number: 1, state: 'done' });
    expect(page.quoted()).toEqual(['"Bookshop"']);
    // Typed, drawn or shown before the reload: the bar says what is there, not who made it.
    expect(page.said).toBe(TOUR.steps[0]!.doneAhead?.replace('{written}', '"Bookshop"'));
    // A bar that was closed stays closed, and a step number that cannot be is brought into range.
    driver.resume(TOUR, origin(), { tutorial: 'tour', step: 99, shown: false });
    expect(page.bar).toBeUndefined();
    expect(driver.finished).toBe(true);
  });
});

/** A diagram a newcomer may arrive with: it is not the tour's practice diagram. */
const THEIRS = 'model {\n  a = system "A"\n}\n\nview v {\n  include *\n}\n';

describe('drawnIn', () => {
  const text = LOOK.document;

  it('draws a view of a text after operations done to a copy, the same each time', () => {
    const drawn = drawnIn(dd, text);
    const is = drawn('main', []);
    expect(is).toContain('data-id="mail"');
    expect(drawn('main', [])).toBe(is);
    const sunset = drawn('main', [{ type: 'setTheme', theme: 'sunset' }]);
    expect(sunset).toContain('data-id="mail"');
    expect(sunset).not.toBe(is);
    // The operations were done to a copy: the text draws as it did.
    expect(drawn('main', [])).toBe(is);
  });

  it('draws nothing where it cannot, and closes every session it opened', () => {
    const drawn = drawnIn(dd, text);
    expect(drawn('nowhere', [])).toBeUndefined();
    expect(drawn('main', [{ type: 'removeStyleRule', index: 7 }])).toBeUndefined();
    expect(drawnIn(undefined, text)('main', [])).toBeUndefined();
    // Whether it drew, could not, or could not do an operation.
    const disposed = vi.fn();
    const counting = {
      createSession: (source?: string) => {
        const session = dd.createSession(source);
        return {
          ...session,
          dispose: () => {
            disposed();
            session.dispose();
          },
        };
      },
    };
    const counted = drawnIn(counting, text);
    expect(counted('main', [])).toBeDefined();
    expect(counted('nowhere', [])).toBeUndefined();
    expect(counted('main', [{ type: 'removeStyleRule', index: 7 }])).toBeUndefined();
    expect(disposed).toHaveBeenCalledTimes(3);
    // A core that cannot open a session is one that cannot draw.
    const broken = {
      createSession: (): Session => {
        throw new Error('no memory');
      },
    };
    expect(drawnIn(broken, text)('main', [])).toBeUndefined();
  });
});

describe('redrawsOf', () => {
  const text = LOOK.document;
  const sunset: Operation[] = [{ type: 'setTheme', theme: 'sunset' }];

  it('says whether a view of the document would be drawn otherwise, and leaves the document be', () => {
    const drawn = vi.fn(drawnIn(dd, text));
    const redraws = redrawsOf(drawn);
    expect(redraws('main', sunset)).toBe(true);
    // A theme that is the one the view has, and no operation at all, draw the same.
    expect(redraws('main', [{ type: 'setTheme', theme: 'default' }])).toBe(false);
    expect(redraws('main', [])).toBe(false);
    // The view with nothing done is drawn once for the three, and each of them once.
    expect(drawn).toHaveBeenCalledTimes(4);
    expect(drawn.mock.calls.filter(([, operations]) => operations.length === 0)).toHaveLength(2);
  });

  it('keeps each answer, for each view, as a snapshot is of one document', () => {
    const drawn = vi.fn(drawnIn(dd, text));
    const redraws = redrawsOf(drawn);
    expect(redraws('main', sunset)).toBe(true);
    expect(redraws('main', [{ type: 'setTheme', theme: 'sunset' }])).toBe(true);
    expect(drawn).toHaveBeenCalledTimes(2);
    // Another view, and the same view after other operations, are other questions.
    expect(redraws('nowhere', sunset)).toBeUndefined();
    expect(redraws('nowhere', sunset)).toBeUndefined();
    expect(drawn).toHaveBeenCalledTimes(3);
    expect(redraws('main', [{ type: 'setTheme', theme: 'ocean' }])).toBe(true);
    expect(drawn).toHaveBeenCalledTimes(4);
    // Another snapshot has its own answers.
    expect(redrawsOf(drawn)('main', sunset)).toBe(true);
    expect(drawn).toHaveBeenCalledTimes(6);
  });

  it('cannot say for a view that cannot be drawn, or after an operation that cannot be done', () => {
    const redraws = redrawsOf(drawnIn(dd, text));
    expect(redraws('nowhere', sunset)).toBeUndefined();
    expect(redraws('main', [{ type: 'removeStyleRule', index: 7 }])).toBeUndefined();
    // The drawing after the operations is not asked for where there is none to compare with.
    const drawn = vi.fn((_: string, operations: readonly Operation[]) =>
      operations.length ? 'after' : undefined,
    );
    expect(redrawsOf(drawn)('main', sunset)).toBeUndefined();
    expect(drawn).toHaveBeenCalledTimes(1);
  });
});

describe('drawsOf', () => {
  const text = VIEWS.document;
  const without = text.replace('include customer shop payments', 'include customer shop');
  /** Lays a view of the document `source()` out, with a session of its own. */
  const opened =
    (source: () => string) =>
    (view: string): RenderedView | undefined => {
      const session = dd.createSession(source());
      try {
        return laidOut(session, view);
      } finally {
        session.dispose();
      }
    };

  it('asks the session the app has while it has the document, and lays a view out once', () => {
    const live = vi.fn(opened(() => text));
    const own = vi.fn(opened(() => text));
    const draws = drawsOf(() => true, live, own);
    expect(draws('overview', 'payments')).toBe(true);
    expect(draws('overview', 'customer')).toBe(true);
    // The overview draws the shop as one box: what is in it is not drawn there.
    expect(draws('overview', 'shop.web')).toBe(false);
    expect(live).toHaveBeenCalledTimes(1);
    expect(own).not.toHaveBeenCalled();
  });

  it('answers for its own moment once the app has another document', () => {
    // The app has moved on to a text whose view leaves Payments out.
    const live = vi.fn(opened(() => without));
    const own = vi.fn(opened(() => text));
    const draws = drawsOf(() => false, live, own);
    expect(draws('overview', 'payments')).toBe(true);
    expect(live).not.toHaveBeenCalled();
    expect(own).toHaveBeenCalledTimes(1);
  });

  it('keeps an answer it gave, whatever the app has since', () => {
    let current = true;
    let source = text;
    const live = vi.fn(opened(() => source));
    const own = vi.fn(opened(() => without));
    const draws = drawsOf(() => current, live, own);
    expect(draws('overview', 'payments')).toBe(true);
    current = false;
    source = without;
    expect(draws('overview', 'payments')).toBe(true);
    expect(live).toHaveBeenCalledTimes(1);
    expect(own).not.toHaveBeenCalled();
  });

  it('cannot say for a view that cannot be laid out, and asks once', () => {
    const none = vi.fn((): undefined => undefined);
    const draws = drawsOf(() => true, none, none);
    expect(draws('gone', 'payments')).toBeUndefined();
    expect(draws('gone', 'customer')).toBeUndefined();
    expect(none).toHaveBeenCalledTimes(1);
  });
});

describe('a tutorial whose steps add to its practice diagram', () => {
  beforeEach(() => {
    vi.useFakeTimers();
  });

  afterEach(() => {
    vi.useRealTimers();
  });

  const TYPED = `${VIEWS.document}\nview inside of shop { include ** }\n`;

  it('is done by hand: a view typed and chosen, its line changed, a box taken out', () => {
    const { page, driver } = app(VIEWS.document, false, [TOUR, VIEWS]);
    driver.start(VIEWS);
    expect(page.step).toMatchObject({ number: 1, count: 3, state: 'waiting' });
    expect(page.rings?.controls).toEqual(['views']);
    // Typed, the view is in the text; the step is about seeing it.
    page.type(TYPED);
    vi.advanceTimersByTime(QUIET);
    expect(page.step.state).toBe('waiting');
    page.show('inside');
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(VIEWS.steps[0]!.done.replace('{written}', 'view inside of shop'));
    expect(page.quoted()).toEqual(['view inside of shop']);
    driver.press('next');
    // The second step rings the line it is about.
    expect(page.step).toMatchObject({ number: 2, state: 'waiting' });
    expect(page.rings?.text.map((r) => page.session.source.slice(r.from, r.to))).toEqual([
      'include **',
    ]);
    page.type(TYPED.replace('include **', 'include *'));
    expect(page.step.state).toBe('waiting');
    vi.advanceTimersByTime(QUIET);
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(VIEWS.steps[1]!.done.replace('{written}', 'include *'));
    driver.press('next');
    // The third is done in the overview: the picker is ringed until that view shows.
    expect(page.rings).toMatchObject({ controls: ['views'], canvas: [] });
    page.show('overview');
    expect(page.rings).toMatchObject({ controls: [], canvas: [{ id: 'payments' }] });
    page.leaveOut('payments');
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(VIEWS.steps[2]!.done.replace('{written}', 'include customer shop'));
    expect(page.session.state().model.elements.payments).toBeDefined();
    expect(page.finished).toEqual([]);
    driver.press('next');
    // The last of the list: its finish names the page that goes deeper, and no next tutorial.
    expect(page.finish).toMatchObject({ title: VIEWS.finish.title, starts: false });
    expect(page.finish.deeper).toEqual(VIEWS.finish.deeper);
    expect(page.finish.next).toBeUndefined();
    expect(page.finished).toEqual(['views']);
  });

  it('waits where no view picks otherwise, and where a view still draws what it named', () => {
    const { page, driver } = app(VIEWS.document, false, [TOUR, VIEWS]);
    driver.start(VIEWS);
    page.type(TYPED);
    vi.advanceTimersByTime(QUIET);
    page.show('inside');
    driver.press('next');
    // A second view of the shop, typed beside the first: `inside` picks what it did.
    const two = `${TYPED}view parts of shop { include shop.web }\n`;
    page.type(two);
    vi.advanceTimersByTime(QUIET);
    expect(page.step).toMatchObject({ number: 2, state: 'waiting' });
    driver.press('skip');
    // `include *` in place of the names still draws Payments: it has not left the view.
    page.show('overview');
    page.type(two.replace('include customer shop payments', 'include *'));
    vi.advanceTimersByTime(QUIET);
    expect(page.session.render('overview').nodes.payments).toBeDefined();
    expect(page.step).toMatchObject({ number: 3, state: 'waiting' });
    // Taken out there, it is left out by a line of its own, which the bar quotes.
    page.leaveOut('payments');
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(VIEWS.steps[2]!.done.replace('{written}', 'exclude payments'));
  });

  it('counts no view added beside one the person named their own way', () => {
    const { page, driver } = app(VIEWS.document, false, [TOUR, VIEWS]);
    driver.start(VIEWS);
    // Their name for the view, not the tutorial's `inside`.
    const theirs = `${VIEWS.document}\nview inner of shop { include ** }\n`;
    const added = 'view parts of shop { include shop.web }\n';
    page.type(theirs);
    vi.advanceTimersByTime(QUIET);
    page.show('inner');
    expect(page.step.state).toBe('done');
    driver.press('next');
    page.type(`${theirs}${added}`);
    vi.advanceTimersByTime(QUIET);
    expect(page.step).toMatchObject({ number: 2, state: 'waiting' });
    // Their own view changed is the step.
    page.type(`${theirs.replace('include **', 'include *')}${added}`);
    vi.advanceTimersByTime(QUIET);
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(VIEWS.steps[1]!.done.replace('{written}', 'include *'));
  });

  it('shows the second step in the view it began with, whatever was typed above it', () => {
    const { page, driver } = app(VIEWS.document, false, [TOUR, VIEWS]);
    driver.start(VIEWS);
    page.type(TYPED);
    vi.advanceTimersByTime(QUIET);
    page.show('inside');
    driver.press('next');
    // A view of the shop typed above the others is the first the document has.
    const above = TYPED.replace(
      'view overview {',
      'view parts of shop { include ** }\n\nview overview {',
    );
    page.type(above);
    vi.advanceTimersByTime(QUIET);
    expect(Object.keys(page.session.state().model.views)[0]).toBe('parts');
    expect(page.step).toMatchObject({ number: 2, state: 'waiting' });
    // The ring stays on the view the step began with: one line, and not the new view's.
    const ringed = page.rings?.text ?? [];
    expect(ringed.map((r) => page.session.source.slice(r.from, r.to))).toEqual(['include **']);
    expect(ringed[0]!.from).toBeGreaterThan(page.session.source.indexOf('view inside of shop'));
    driver.press('show');
    vi.advanceTimersByTime(DRAWS);
    // One press does the step, and the person's new view is as they typed it.
    expect(page.step.state).toBe('done');
    expect(page.view).toBe('inside');
    expect(page.session.source).toContain('view parts of shop { include ** }');
    expect(page.session.state().model.views.inside?.include).toEqual(['*']);
  });

  it('takes a box typed out of a view as typed, whatever was drawn just after', () => {
    const { page, driver } = app(VIEWS.document, false, [TOUR, VIEWS]);
    driver.start(VIEWS);
    driver.press('skip');
    driver.press('skip');
    page.show('overview');
    expect(page.step).toMatchObject({ number: 3, state: 'waiting' });
    page.type(VIEWS.document.replace('include customer shop payments', 'include customer shop'));
    // Before the text has rested, a line drawn on the canvas: the document is another one by
    // the time the typed one is read, and that one still says what its view drew.
    page.connect('customer', 'shop.web');
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(
      VIEWS.steps[2]!.doneOther!.replace('{written}', 'include customer shop'),
    );
  });

  it('is done by Show me, step by step, in the words for it', () => {
    for (const late of [false, true]) {
      const { page, driver } = app(VIEWS.document, late);
      driver.start(VIEWS);
      for (const step of VIEWS.steps) {
        driver.press('show');
        vi.advanceTimersByTime(DRAWS);
        expect(page.step.state, step.title).toBe('done');
        expect(page.said, step.title).toBe(
          (step.doneShown ?? step.done).replace('{written}', page.quoted()[0] ?? ''),
        );
        expect(page.said).not.toMatch(/\{\w+\}/);
        driver.press('next');
      }
      expect(page.finish.title).toBe(VIEWS.finish.title);
      expect(page.view).toBe('overview');
      expect(page.session.source).toBe(
        grownText(VIEWS)
          .replace('include customer shop payments', 'include customer shop')
          .replace('include **', 'include *'),
      );
      expect(page.session.state().diagnostics).toEqual([]);
    }
  });

  it('takes a view of the shop under any name, as Open inside writes one', () => {
    const { page, driver } = app(VIEWS.document);
    driver.start(VIEWS);
    page.session.addView('shop', 'shop');
    page.show('shop');
    expect(page.step.state).toBe('done');
    expect(page.said).toContain('`view shop of shop`');
    driver.press('next');
    // Open inside writes `include *`: the second step finds its result there already.
    expect(page.step).toMatchObject({ number: 2, state: 'done' });
    expect(page.said).toBe(VIEWS.steps[1]!.doneAhead!.replace('{written}', 'include *'));
  });

  it('chooses a view of the shop that is there instead of adding another', () => {
    const { page, driver } = app(VIEWS.document);
    driver.start(VIEWS);
    // The person typed the view and did not choose it.
    page.type(TYPED);
    vi.advanceTimersByTime(QUIET);
    driver.press('show');
    expect(page.view).toBe('inside');
    expect(page.session.source).toBe(TYPED);
    // Show me only chose it, and its words do not say that DiaDraw wrote the view.
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(VIEWS.steps[0]!.doneShown!.replace('{written}', 'view inside of shop'));
    expect(page.said).not.toMatch(/DiaDraw (added|wrote)/);
  });

  it('takes a view typed before a reload and chosen after it as there already', () => {
    const { page, driver } = app(TYPED);
    const session = dd.createSession(VIEWS.document);
    const opened = snap(session, undefined);
    session.dispose();
    driver.resume(VIEWS, opened, { tutorial: 'views', step: 0, shown: true });
    expect(page.step).toMatchObject({ number: 1, state: 'waiting' });
    page.show('inside');
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(VIEWS.steps[0]!.doneAhead!.replace('{written}', 'view inside of shop'));
  });

  it('puts in the view a skipped step would have made', () => {
    const { page, driver } = app(VIEWS.document);
    driver.start(VIEWS);
    driver.press('skip');
    expect(page.step).toMatchObject({ number: 2, state: 'missing' });
    expect(page.said).toBe('This step needs **inside**, which the diagram does not have.');
    driver.press('restore');
    expect(page.session.source).toBe(grownText(VIEWS));
    expect(page.step).toMatchObject({ number: 2, state: 'waiting' });
    expect(page.told).toBeUndefined();
    driver.press('show');
    expect(page.step.state).toBe('done');
    expect(page.view).toBe('inside');
  });

  it('opens the practice diagram afresh with what the steps add, when the core cannot', () => {
    const { page, driver } = app(VIEWS.document);
    driver.start(VIEWS);
    driver.press('skip');
    page.refuses = true;
    driver.press('restore');
    expect(page.told).toBe(STARTED_AFRESH);
    expect(page.session.source).toBe(grownText(VIEWS));
    expect(page.step).toMatchObject({ number: 2, state: 'waiting' });
  });

  it('says so when Show me can do nothing in the diagram as it is', () => {
    const { page, driver } = app(VIEWS.document);
    driver.start(VIEWS);
    // The name of the view Show me would add is taken, by a view of the whole model.
    page.type(`${VIEWS.document}\nview inside {\n  include *\n}\n`);
    vi.advanceTimersByTime(QUIET);
    driver.press('show');
    expect(page.told).toBe(CANNOT_SHOW);
    expect(page.step.state).toBe('waiting');
    expect(page.session.state().diagnostics).toEqual([]);
  });

  it('picks up after a reload with the practice diagram as its steps leave it', () => {
    const { page, driver } = app(TYPED.replace('include **', 'include *'));
    const session = dd.createSession(VIEWS.document);
    const opened = snap(session, undefined);
    session.dispose();
    // The second step was done before the reload: set against what the first adds, it is done.
    driver.resume(VIEWS, opened, { tutorial: 'views', step: 1, shown: true });
    expect(page.step).toMatchObject({ number: 2, state: 'done' });
    expect(page.said).toBe(VIEWS.steps[1]!.doneAhead!.replace('{written}', 'include *'));
  });
});

describe('the tutorial that steers a layout', () => {
  beforeEach(() => {
    vi.useFakeTimers();
  });

  afterEach(() => {
    vi.useRealTimers();
  });

  const RIGHT = LAYOUT.document.replace('include *\n', 'include *\n  layout direction right\n');
  /** What the view `main` says after its `include`, a line each. */
  const steering = (session: Session): string[] =>
    session.source
      .slice(
        session.source.indexOf('include *') + 'include *'.length,
        session.source.lastIndexOf('}'),
      )
      .split('\n')
      .map((line) => line.trim())
      .filter((line) => line !== '');
  /** Where a drag lets go of `id`: under the middle of `under`, or as far past `past` as it is before it. */
  const under = (session: Session, id: string, other: string): Box => {
    const { nodes } = session.render('main');
    const box = nodes[id]!;
    const above = nodes[other]!;
    return { ...box, x: above.x + (above.width - box.width) / 2, y: above.y + above.height + 60 };
  };
  const past = (session: Session, id: string, other: string): Box => {
    const { nodes } = session.render('main');
    const box = nodes[id]!;
    const passed = nodes[other]!;
    return {
      ...box,
      x: 2 * passed.x + passed.width - box.x - box.width,
      y: 2 * passed.y + passed.height - box.y - box.height,
    };
  };

  it('is done by hand: the flow turned in the text, a box placed, a layer put in order', () => {
    const { page, driver } = app(LAYOUT.document, false, [TOUR, VIEWS, LAYOUT]);
    driver.start(LAYOUT);
    expect(page.step).toMatchObject({ number: 1, count: 3, state: 'waiting' });
    // The first step rings the line the new one goes under, and the field that writes it too.
    const ringed = (): string[] =>
      (page.rings?.text ?? []).map((r) => page.session.source.slice(r.from, r.to));
    expect(ringed()).toEqual(['include *']);
    expect(page.rings?.controls).toEqual([styleId('direction')]);
    // A `layout` line that says nothing new yet is where the direction goes: it is ringed too.
    page.type(LAYOUT.document.replace('include *\n', 'include *\n  layout tree\n'));
    vi.advanceTimersByTime(QUIET);
    expect(page.step.state).toBe('waiting');
    expect(ringed()).toEqual(['include *', 'layout tree']);
    page.type(RIGHT);
    vi.advanceTimersByTime(QUIET);
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(LAYOUT.steps[0]!.done.replace('{written}', 'layout direction right'));
    expect(page.quoted()).toEqual(['layout direction right']);
    driver.press('next');
    expect(page.rings).toMatchObject({ canvas: [{ id: 'payments' }, { id: 'api' }], text: [] });
    // A plain drag writes a point: the step is about a place beside a neighbour, and waits.
    page.drop('payments', under(page.session, 'payments', 'api'), true);
    expect(steering(page.session)).toEqual([
      'layout direction right',
      expect.stringMatching(/^pin payments at /),
    ]);
    expect(page.step.state).toBe('waiting');
    // With the Alt key the same drop lines the box up, and the point goes in the same change.
    page.drop('payments', under(page.session, 'payments', 'api'), false);
    expect(steering(page.session)).toEqual(['layout direction right', 'align api payments']);
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(LAYOUT.steps[1]!.done.replace('{written}', 'align api payments'));
    expect(page.quoted()).toEqual(['align api payments']);
    driver.press('next');
    expect(page.rings).toMatchObject({ canvas: [{ id: 'cache' }, { id: 'db' }] });
    // Out of its layer the box is lined up, not put in order: the step waits for an order.
    page.drop('cache', under(page.session, 'cache', 'web'), false);
    expect(steering(page.session).at(-1)).toMatch(/^align /);
    expect(page.step.state).toBe('waiting');
    page.type(page.session.source.replace(/\n +align web cache\n/, '\n'));
    vi.advanceTimersByTime(QUIET);
    page.drop('cache', past(page.session, 'cache', 'db'), false);
    expect(steering(page.session)).toEqual([
      'layout direction right',
      'align api payments',
      'order cache db',
    ]);
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(LAYOUT.steps[2]!.done.replace('{written}', 'order cache db'));
    expect(page.session.render('main').ignoredHints).toEqual([]);
    driver.press('next');
    expect(page.finish).toMatchObject({ title: LAYOUT.finish.title, starts: false });
    expect(page.finish.deeper).toEqual(LAYOUT.finish.deeper);
    expect(page.finished).toEqual(['layout']);
  });

  it('is done by Show me, step by step, in the words for it', () => {
    for (const late of [false, true]) {
      const { page, driver } = app(LAYOUT.document, late);
      driver.start(LAYOUT);
      for (const step of LAYOUT.steps) {
        driver.press('show');
        vi.advanceTimersByTime(DRAWS);
        expect(page.step.state, step.title).toBe('done');
        expect(page.said, step.title).toBe(
          (step.doneShown ?? step.done).replace('{written}', page.quoted()[0] ?? ''),
        );
        expect(page.said).not.toMatch(/\{\w+\}/);
        driver.press('next');
      }
      expect(page.finish.title).toBe(LAYOUT.finish.title);
      // What the task of each step asks for is what Show me wrote.
      expect(steering(page.session)).toEqual([
        'layout direction right',
        'align api payments',
        'order cache db',
      ]);
      expect(page.session.state().diagnostics).toEqual([]);
      expect(page.session.render('main').ignoredHints).toEqual([]);
    }
  });

  it('takes the Direction of the properties panel for the line, in the words for it', () => {
    const { page, driver } = app(LAYOUT.document);
    driver.start(LAYOUT);
    const { layout } = page.session.state().model.views.main!;
    page.apply({ type: 'setLayout', view: 'main', layout: { ...layout, direction: 'left' } });
    expect(page.step.state).toBe('done');
    // Any other way than it flowed: the words quote the line, whatever it says.
    expect(page.said).toBe(
      LAYOUT.steps[0]!.doneOther!.replace('{written}', 'layout direction left'),
    );
  });

  it('takes a line typed for a step that is done on the canvas', () => {
    const { page, driver } = app(RIGHT);
    driver.start(LAYOUT);
    driver.press('skip');
    page.type(RIGHT.replace('direction right\n', 'direction right\n  align api payments\n'));
    vi.advanceTimersByTime(QUIET);
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(LAYOUT.steps[1]!.doneOther!.replace('{written}', 'align api payments'));
  });

  it('takes an order made for the second step as there when the third begins', () => {
    const { page, driver } = app(LAYOUT.document);
    driver.start(LAYOUT);
    driver.press('skip');
    // Flowing down still, under API is the row of the databases: the drop puts that row in order.
    page.drop('payments', under(page.session, 'payments', 'api'), false);
    const [order] = steering(page.session);
    expect(order).toMatch(/^order /);
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(LAYOUT.steps[1]!.done.replace('{written}', order!));
    driver.press('next');
    expect(page.step).toMatchObject({ number: 3, state: 'done' });
    expect(page.said).toBe(LAYOUT.steps[2]!.doneAhead!.replace('{written}', order!));
  });

  it('says so, and writes nothing, where Show me’s drop would write another line', () => {
    // A fixed view places a box at a point, with the Alt key or without it.
    const fixed = LAYOUT.document.replace('include *\n', 'include *\n  layout fixed\n');
    const { page, driver } = app(fixed);
    driver.start(LAYOUT);
    driver.press('skip');
    expect(page.step).toMatchObject({ number: 2, state: 'waiting' });
    driver.press('show');
    expect(page.told).toBe(CANNOT_SHOW);
    expect(page.step.state).toBe('waiting');
    expect(page.session.source).toBe(fixed);
    // The third step wants an order: with the two boxes in different layers a drop writes none.
    const apart = app(RIGHT.replace('direction right\n', 'direction right\n  align web cache\n'));
    apart.driver.start(LAYOUT);
    apart.driver.press('skip');
    apart.driver.press('next');
    expect(apart.page.step).toMatchObject({ number: 3, state: 'waiting' });
    const before = apart.page.session.source;
    apart.driver.press('show');
    expect(apart.page.told).toBe(CANNOT_SHOW);
    expect(apart.page.session.source).toBe(before);
  });

  it('picks up after a reload at a step whose line is there', () => {
    const made = RIGHT.replace('direction right\n', 'direction right\n  align api payments\n');
    const { page, driver } = app(made);
    const session = dd.createSession(LAYOUT.document);
    const opened = snap(session, undefined);
    session.dispose();
    driver.resume(LAYOUT, opened, { tutorial: 'layout', step: 1, shown: true });
    expect(page.step).toMatchObject({ number: 2, state: 'done' });
    expect(page.said).toBe(LAYOUT.steps[1]!.doneAhead!.replace('{written}', 'align api payments'));
  });
});

describe('the finish of a tutorial', () => {
  /** A tour taken to its finish, in a list of tutorials. */
  function finishedTour(tutorials: readonly Tutorial[]) {
    const made = app(TOUR.document, false, tutorials);
    made.driver.start(TOUR);
    for (const _ of TOUR.steps) {
      made.driver.press('skip');
    }
    return made;
  }

  it('leads on to the tutorial that follows in the list', () => {
    const { page } = finishedTour([TOUR, VIEWS]);
    expect(page.finish).toMatchObject({
      starts: true,
      next: { id: 'views', title: VIEWS.title },
    });
    // The last of a list, and a tutorial that is in none, lead on to nothing.
    expect(finishedTour([VIEWS, TOUR]).page.finish.next).toBeUndefined();
    expect(finishedTour([]).page.finish.next).toBeUndefined();
  });

  it('is remembered as the tutorial taken to its end, however its steps were passed', () => {
    const { page, driver } = app(TOUR.document, false, [TOUR, VIEWS]);
    driver.start(TOUR);
    driver.press('skip');
    expect(page.finished).toEqual([]);
    driver.press('show');
    driver.press('next');
    driver.press('skip');
    expect(page.finished).toEqual([]);
    driver.press('skip');
    expect(page.finished).toEqual(['tour']);
    // A tutorial left before its end is not one taken to it.
    const left = app(TOUR.document, false, [TOUR, VIEWS]);
    left.driver.start(TOUR);
    left.driver.press('skip');
    left.driver.end();
    expect(left.page.finished).toEqual([]);
  });
});

describe('the offer to a newcomer', () => {
  beforeEach(() => {
    vi.useFakeTimers();
  });

  afterEach(() => {
    vi.useRealTimers();
  });

  it('offers the tour at the Welcome diagram, and starts nothing', () => {
    const { page, driver } = app(THEIRS);
    driver.offer(TOUR, 'welcome');
    expect(page.offer).toMatchObject({
      tutorial: 'Take the tour',
      title: 'New to DiaDraw?',
      start: 'Start the tour',
    });
    expect(page.offerings).toBe(1);
    expect(driver.tutorial).toBeUndefined();
    expect(page.place).toBeUndefined();
    expect(page.rings).toBeUndefined();
    expect(page.session.source).toBe(THEIRS);
  });

  it.each(['link', 'file'] as const)(
    'is one line beside a diagram the person arrived with by a %s',
    (arrival) => {
      const { page, driver } = app(THEIRS);
      driver.offer(TOUR, arrival);
      expect(page.offer.title).toBeUndefined();
      expect(page.offer.start).toBe('Take the tour');
      expect(marked(page.offer.text)).toBe(`**New to DiaDraw?** ${TOUR.offer!.text[arrival]}`);
    },
  );

  it('is not made where it cannot be remembered, or was made before', () => {
    const { page, driver } = app(THEIRS);
    page.remembers = false;
    driver.offer(TOUR, 'welcome');
    expect(page.offerings).toBe(1);
    expect(page.bar).toBeUndefined();
    expect(page.shows).toBe(0);
    driver.press('start');
    expect(page.took).toBeUndefined();
  });

  it.each(['welcome', 'link'] as const)(
    'says what holds beside any diagram once another opens over the %s one',
    (arrival) => {
      const { page, driver } = app(THEIRS);
      driver.offer(TOUR, arrival);
      page.open('model {\n  mine = system "Mine"\n}\n');
      // What it said of the diagram the person arrived with is not true of this one.
      expect(page.offer.title).toBeUndefined();
      expect(marked(page.offer.text)).toBe(`**New to DiaDraw?** ${TOUR.offer!.text.file}`);
      expect(page.offer.start).toBe('Take the tour');
      // The same offer, not another one: it is remembered once and shown again once.
      expect(page.offerings).toBe(1);
      const shows = page.shows;
      page.open(THEIRS);
      expect(page.shows).toBe(shows);
      driver.press('start');
      expect(page.step.number).toBe(1);
    },
  );

  it('opens no offer again over another document once it was answered', () => {
    const { page, driver } = app(THEIRS);
    driver.offer(TOUR, 'link');
    driver.press('close');
    page.open(THEIRS);
    expect(page.bar).toBeUndefined();
  });

  it('starts the tour in its practice diagram when the person says yes', () => {
    const { page, driver } = app(THEIRS);
    driver.offer(TOUR, 'welcome');
    driver.press('start');
    expect(page.took).toBe(TOUR);
    expect(driver.tutorial).toBe(TOUR);
    expect(page.step).toMatchObject({ number: 1, state: 'waiting' });
    expect(page.place).toEqual({ tutorial: 'tour', step: 0, shown: true });
    // The offer is gone for good: closing the tutorial's bar does not bring it back.
    driver.press('close');
    expect(page.bar).toBeUndefined();
    driver.press('start');
    expect(page.bar).toBeUndefined();
  });

  it('stays when the person keeps their diagram, and can be taken later', () => {
    const { page, driver } = app(THEIRS);
    driver.offer(TOUR, 'link');
    page.declines = true;
    driver.press('start');
    expect(page.took).toBe(TOUR);
    expect(page.bar?.kind).toBe('offer');
    expect(page.session.source).toBe(THEIRS);
    page.declines = false;
    driver.press('start');
    expect(page.step.number).toBe(1);
  });

  it.each(['later', 'close'] as const)('goes for good at %s', (button) => {
    const { page, driver } = app(THEIRS);
    driver.offer(TOUR, 'welcome');
    driver.press(button);
    expect(page.bar).toBeUndefined();
    expect(page.place).toBeUndefined();
    const shows = page.shows;
    driver.press('start');
    expect(page.took).toBeUndefined();
    expect(page.shows).toBe(shows);
  });

  it('waits through whatever else the person does', () => {
    const { page, driver } = app(THEIRS);
    driver.offer(TOUR, 'welcome');
    const offer = page.bar;
    page.type(THEIRS.replace('"A"', '"B"'));
    // Nothing waits for the text to rest: no tutorial reads it.
    expect(vi.getTimerCount()).toBe(0);
    page.remove('a');
    // Ending a tutorial ends no offer.
    driver.end();
    // A step's buttons are not the offer's.
    driver.press('next');
    driver.press('show');
    expect(page.bar).toBe(offer);
    expect(page.place).toBeUndefined();
  });

  it('gives way to a tutorial taken from the Help menu', () => {
    const { page, driver } = app();
    driver.offer(TOUR, 'welcome');
    driver.start(TOUR);
    expect(page.step.number).toBe(1);
    driver.press('skip');
    expect(page.step.number).toBe(2);
  });

  it('is not made while a tutorial is taken, or for a tutorial that has no offer', () => {
    const { page, driver } = app();
    driver.start(TOUR);
    driver.offer(TOUR, 'welcome');
    expect(page.bar?.kind).toBe('step');
    const other = app(THEIRS);
    const { offer: _, ...plain } = TOUR;
    other.driver.offer(plain, 'welcome');
    expect(other.page.bar).toBeUndefined();
    expect(other.page.shows).toBe(0);
    // An offer that does not show is not remembered as made.
    expect(page.offerings + other.page.offerings).toBe(0);
  });
});

describe('isTutorialButton', () => {
  it('knows the bar’s buttons and nothing else', () => {
    expect(
      ['next', 'skip', 'show', 'restore', 'close', 'start', 'later'].every(isTutorialButton),
    ).toBe(true);
    expect(isTutorialButton('toString')).toBe(false);
    expect(isTutorialButton('')).toBe(false);
  });
});

describe('the tutorial about lines', () => {
  beforeEach(() => {
    vi.useFakeTimers();
  });

  afterEach(() => {
    vi.useRealTimers();
  });

  /** The lines of the model as the text writes them, in its order. */
  const lines = (session: Session): string[] =>
    session.source
      .slice(0, session.source.indexOf('view main'))
      .split('\n')
      .map((line) => line.trim())
      .filter((line) => / <?-[->[]/.test(line));
  /** The `style` blocks of the text, each on one line. */
  const blocks = (session: Session): string[] =>
    (session.source.match(/^style [^{]*\{[^}]*\}/gm) ?? []).map((block) =>
      block.replace(/\s+/g, ' '),
    );
  const [say, arrow, look, move] = LINES.steps as [
    Tutorial['steps'][number],
    Tutorial['steps'][number],
    Tutorial['steps'][number],
    Tutorial['steps'][number],
  ];

  it('is done by hand: a label, an arrow typed, a look from the panel, an end dragged', () => {
    const { page, driver } = app(LINES.document, false, [TOUR, VIEWS, LAYOUT, LINES]);
    driver.start(LINES);
    expect(page.step).toMatchObject({ number: 1, count: 4, state: 'waiting' });
    expect(page.rings).toEqual({ text: [], canvas: [{ line: 'api->db' }], controls: [] });
    // The label typed on the canvas.
    page.apply({ type: 'setRelationshipLabel', id: 'api->db', label: 'saves orders' });
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(say.done.replace('{written}', 'api -> db "saves orders"'));
    expect(page.quoted()).toEqual(['api -> db "saves orders"']);
    driver.press('next');
    // The second step is done in the text, and rings the line there.
    expect(page.rings?.canvas).toEqual([]);
    expect((page.rings?.text ?? []).map((r) => page.session.source.slice(r.from, r.to))).toEqual([
      'api -> mailer "notifies"',
    ]);
    page.type(page.session.source.replace('api -> mailer', 'api ->> mailer'));
    expect(page.step.state).toBe('waiting');
    vi.advanceTimersByTime(QUIET);
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(arrow.done.replace('{written}', 'api ->> mailer "notifies"'));
    driver.press('next');
    expect(page.rings?.canvas).toEqual([{ line: 'old->db' }]);
    // The panel names the line first: a name alone is no look, and the step waits.
    const { id } = page.session.updateRelationship(
      page.session.state().model.relationships['old->db']!,
      'writes',
    );
    driver.observed('drawn');
    expect(id).toBe('writes');
    expect(page.step.state).toBe('waiting');
    // The ring follows the line under its name.
    expect(page.rings?.canvas).toEqual([{ line: 'writes' }]);
    page.style('writes', { endArrow: 'cross' });
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(look.done.replace('{written}', 'writes = old -> db "writes"'));
    expect(page.quoted()).toEqual(['writes = old -> db "writes"']);
    expect(blocks(page.session)).toEqual(['style writes { endArrow cross }']);
    driver.press('next');
    // The line to move, the circle at its arrowhead once it is selected, and where to drop it.
    expect(page.rings?.canvas).toEqual([
      { line: 'web->old', end: 'target' },
      { id: 'api', handle: false },
    ]);
    // Turned round, the line has both ends elsewhere: no end was moved.
    page.apply({
      type: 'reconnectRelationship',
      id: 'web->old',
      source: { element: 'old' },
      target: { element: 'web' },
    });
    expect(page.step.state).toBe('missing');
    page.apply({
      type: 'reconnectRelationship',
      id: 'old->web',
      source: { element: 'web' },
      target: { element: 'old' },
    });
    expect(page.step.state).toBe('waiting');
    page.reconnect('web->old', 'target', 'api');
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(move.done.replace('{written}', 'web -> api "calls"'));
    expect(lines(page.session)).toEqual([
      'customer -> web "orders"',
      'web -> api "calls"',
      'writes = old -> db "writes"',
      'api -> db "saves orders"',
      'api ->> mailer "notifies"',
    ]);
    expect(page.session.state().diagnostics).toEqual([]);
    driver.press('next');
    expect(page.finish).toMatchObject({ title: LINES.finish.title, starts: false });
    expect(page.finish.deeper).toEqual(LINES.finish.deeper);
    expect(page.finished).toEqual(['lines']);
  });

  it('is done by Show me, step by step, in the words for it', () => {
    for (const late of [false, true]) {
      const { page, driver } = app(LINES.document, late);
      driver.start(LINES);
      for (const step of LINES.steps) {
        driver.press('show');
        vi.advanceTimersByTime(DRAWS);
        expect(page.step.state, step.title).toBe('done');
        expect(page.said, step.title).toBe(
          (step.doneShown ?? step.done).replace('{written}', page.quoted()[0] ?? ''),
        );
        expect(page.said).not.toMatch(/\{\w+\}/);
        expect(page.quoted()[0], step.title).toBeTruthy();
        driver.press('next');
      }
      expect(page.finish.title).toBe(LINES.finish.title);
      // What the task of each step asks for is what Show me wrote.
      expect(lines(page.session)).toEqual([
        'customer -> web "orders"',
        'web -> api "calls"',
        'writes = old -> db "writes"',
        'api -> db "saves orders"',
        'api ->> mailer "notifies"',
      ]);
      expect(blocks(page.session)).toEqual(['style writes { dashed true dashPattern "1 3" }']);
      expect(page.session.state().diagnostics).toEqual([]);
    }
  });

  it('gets each step done the other way, in the words for that', () => {
    const { page, driver } = app(LINES.document);
    driver.start(LINES);
    // The label typed in the text, where the task changes it on the canvas.
    page.type(page.session.source.replace('"uses"', '"reads"'));
    vi.advanceTimersByTime(QUIET);
    expect(page.said).toBe(say.doneOther!.replace('{written}', 'api -> db "reads"'));
    driver.press('next');
    // Both ways, from the Arrow field of the properties panel.
    const line = page.session.state().model.relationships['api->mailer']!;
    page.apply({ type: 'updateRelationship', relationship: { ...line, bidirectional: true } });
    expect(page.said).toBe(arrow.doneOther!.replace('{written}', 'api <-> mailer "notifies"'));
    driver.press('next');
    // The name and the block typed.
    page.type(
      `style out { dashed true }\n\n${page.session.source.replace('old -> db', 'out = old -> db')}`,
    );
    vi.advanceTimersByTime(QUIET);
    expect(page.session.state().diagnostics).toEqual([]);
    expect(page.said).toBe(look.doneOther!.replace('{written}', 'out = old -> db "writes"'));
    driver.press('next');
    // The name of the element changed in the text.
    page.type(page.session.source.replace('web -> old', 'web -> api'));
    vi.advanceTimersByTime(QUIET);
    expect(page.said).toBe(move.doneOther!.replace('{written}', 'web -> api "calls"'));
  });

  it('takes a line that is gone for missing, and puts it back beside what the person made', () => {
    const { page, driver } = app(LINES.document);
    driver.start(LINES);
    page.apply({ type: 'removeRelationship', id: 'api->db' });
    expect(page.step.state).toBe('missing');
    expect(marked(page.step.text)).toBe(
      'This step needs **the line from API to Orders**, which the diagram does not have.',
    );
    expect(page.rings?.canvas).toEqual([]);
    // Show me has no line to label.
    driver.press('show');
    expect(page.told).toBe(CANNOT_SHOW);
    driver.press('restore');
    expect(page.step.state).toBe('waiting');
    expect(lines(page.session)).toContain('api -> db "uses"');
    expect(page.session.state().diagnostics).toEqual([]);
    expect(page.told).not.toBe(STARTED_AFRESH);
    // The line that came back is the one to label.
    expect(page.rings?.canvas).toEqual([{ line: 'api->db' }]);
    page.apply({ type: 'setRelationshipLabel', id: 'api->db', label: 'saves' });
    expect(page.step.state).toBe('done');
  });

  it('takes a step whose result an earlier step left for done already', () => {
    const { page, driver } = app(LINES.document);
    driver.start(LINES);
    // While the first step waits: the end of the fourth step moved, and a line given a look.
    page.reconnect('web->old', 'target', 'api');
    page.style('old->db', { dashed: '1' });
    expect(page.step).toMatchObject({ number: 1, state: 'waiting' });
    driver.press('skip');
    driver.press('skip');
    expect(page.step).toMatchObject({ number: 3, state: 'done' });
    expect(page.said).toBe(look.doneAhead!.replace('{written}', 'writes = old -> db "writes"'));
    driver.press('next');
    // The line the fourth step names is gone because the step is done, and it says so.
    expect(page.step).toMatchObject({ number: 4, state: 'done' });
    expect(page.said).toBe(move.doneAhead!.replace('{written}', 'web -> api "calls"'));
  });

  it('is picked up at its step after a reload, with the lines as they are', () => {
    const { page, driver } = app(LINES.document);
    driver.start(LINES);
    driver.press('show');
    driver.press('next');
    driver.press('show');
    driver.press('next');
    const place = page.place!;
    expect(place).toMatchObject({ tutorial: 'lines', step: 2 });
    const again = app(page.session.source);
    const opened = dd.createSession(LINES.document);
    again.driver.resume(LINES, snap(opened, undefined), place);
    opened.dispose();
    expect(again.page.step).toMatchObject({ number: 3, state: 'waiting' });
    again.driver.press('show');
    expect(again.page.step.state).toBe('done');
    expect(blocks(again.page.session)).toEqual(['style writes { dashed true dashPattern "1 3" }']);
  });
});

describe('the tutorial about looks', () => {
  beforeEach(() => {
    vi.useFakeTimers();
  });

  afterEach(() => {
    vi.useRealTimers();
  });

  /** What the text says of the diagram's look: the theme, the head of each block, what has a tag. */
  const looks = (session: Session): string[] =>
    session.source
      .split('\n')
      .map((line) => line.trim().replace(/ \{$/, ''))
      .filter((line) => /^(theme|style) |tag "/.test(line));
  /** The text a step's rings are on. */
  const ringed = (page: ReturnType<typeof app>['page']): string[] =>
    (page.rings?.text ?? []).map((r) => page.session.source.slice(r.from, r.to));
  /** The theme picked in the Theme of the properties panel, as the app applies it. */
  const pick = (page: ReturnType<typeof app>['page'], theme: string): void => {
    const model = page.session.state().model;
    const operation = documentOperation(model, page.view, {
      ...documentFields(model, page.view),
      theme,
    });
    expect(operation, theme).toBeDefined();
    page.apply(operation!);
  };
  const mail = { elements: ['mail'], relationships: [] };
  const [kind, tag, theme] = LOOK.steps as [
    Tutorial['steps'][number],
    Tutorial['steps'][number],
    Tutorial['steps'][number],
  ];

  it('is done by hand: a block typed, a tag typed, a theme from the panel', () => {
    const { page, driver } = app(LOOK.document, false, [TOUR, VIEWS, LAYOUT, LINES, LOOK]);
    driver.start(LOOK);
    expect(page.step).toMatchObject({ number: 1, count: 3, state: 'waiting' });
    // The block the task points at, as an example of one.
    expect(ringed(page)).toEqual(['style tag "external"']);
    expect(page.rings).toMatchObject({ canvas: [], controls: [] });
    page.type(
      page.session.source.replace('\nmodel {', '\nstyle database { fill teal }\n\nmodel {'),
    );
    expect(page.step.state).toBe('waiting');
    vi.advanceTimersByTime(QUIET);
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(kind.done.replace('{written}', 'style database'));
    expect(page.quoted()).toEqual(['style database']);
    driver.press('next');
    // The label the tag goes after.
    expect(ringed(page)).toEqual(['"Mail"']);
    page.type(page.session.source.replace('"Mail"', '"Mail" tag "external"'));
    vi.advanceTimersByTime(QUIET);
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(tag.done.replace('{written}', 'mail = system "Mail" tag "external"'));
    expect(page.quoted()).toEqual(['mail = system "Mail" tag "external"']);
    driver.press('next');
    // The field of the properties panel, which the app rings while the panel shows it.
    expect(page.rings).toEqual({ text: [], canvas: [], controls: ['style.theme'] });
    pick(page, 'sunset');
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(theme.done.replace('{written}', 'theme sunset'));
    expect(page.quoted()).toEqual(['theme sunset']);
    expect(looks(page.session)).toEqual([
      'theme sunset',
      'style tag "external"',
      'style database { fill teal }',
      'bank = system "Bank" tag "external"',
      'mail = system "Mail" tag "external"',
    ]);
    expect(page.session.state().diagnostics).toEqual([]);
    driver.press('next');
    expect(page.finish).toMatchObject({ title: LOOK.finish.title, starts: false });
    expect(page.finish.deeper).toEqual(LOOK.finish.deeper);
    expect(page.finished).toEqual(['look']);
  });

  it('is done by Show me, step by step, in the words for it', () => {
    for (const late of [false, true]) {
      const { page, driver } = app(LOOK.document, late);
      driver.start(LOOK);
      for (const step of LOOK.steps) {
        driver.press('show');
        vi.advanceTimersByTime(DRAWS);
        expect(page.step.state, step.title).toBe('done');
        expect(page.said, step.title).toBe(
          (step.doneShown ?? step.done).replace('{written}', page.quoted()[0] ?? ''),
        );
        expect(page.said).not.toMatch(/\{\w+\}/);
        expect(page.quoted()[0], step.title).toBeTruthy();
        driver.press('next');
      }
      expect(page.finish.title).toBe(LOOK.finish.title);
      // What the task of each step asks for is what Show me wrote.
      expect(looks(page.session)).toEqual([
        'theme sunset',
        'style tag "external"',
        'style database',
        'bank = system "Bank" tag "external"',
        'mail = system "Mail" tag "external"',
      ]);
      expect(page.session.source).toContain('style database {\n  fill teal\n}');
      expect(page.session.state().diagnostics).toEqual([]);
    }
  });

  it('gets each step done the other way, in the words for that', () => {
    const { page, driver } = app(LOOK.document);
    driver.start(LOOK);
    // A block from the Styles of the properties panel, and for another kind than the task names.
    page.apply({
      type: 'addStyleRule',
      rule: { target: 'elements', kind: 'container', style: { fill: '#14b8a6' } },
    });
    expect(page.said).toBe(kind.doneOther!.replace('{written}', 'style container'));
    driver.press('next');
    // A swatch of the properties panel: the tag is one that the theme styles, with no block.
    page.session.setStyleTag('main', mail, 'orange');
    driver.observed('drawn');
    expect(page.said).toBe(
      tag.doneOther!.replace('{written}', 'mail = system "Mail" tag "orange"'),
    );
    driver.press('next');
    // The theme typed: a name that no theme has leaves the step waiting.
    page.type(`theme oceann\n\n${page.session.source}`);
    vi.advanceTimersByTime(QUIET);
    expect(page.session.state().diagnostics.map((d) => d.severity)).toEqual(['warning']);
    expect(page.step.state).toBe('waiting');
    page.type(page.session.source.replace('theme oceann', 'theme ocean'));
    vi.advanceTimersByTime(QUIET);
    expect(page.said).toBe(theme.doneOther!.replace('{written}', 'theme ocean'));
  });

  it('waits while a block is being typed, and through a theme that has nothing in it', () => {
    const { page, driver } = app(LOOK.document);
    driver.start(LOOK);
    // The editor closes the brace, so each letter of the colour leaves a block that reads.
    const typed = (body: string): string =>
      LOOK.document.replace('\nmodel {', `\nstyle database { ${body} }\n\nmodel {`);
    for (const body of ['', 'f', 'fill', 'fill t', 'fill te', 'fill tea']) {
      page.type(typed(body));
      vi.advanceTimersByTime(QUIET);
      expect(page.step.state, body).toBe('waiting');
    }
    // A key that is none is kept without a warning, and gives the kind nothing.
    page.type(typed('colr teal'));
    vi.advanceTimersByTime(QUIET);
    expect(page.step.state).toBe('waiting');
    page.type(typed('fill teal'));
    vi.advanceTimersByTime(QUIET);
    expect(page.step.state).toBe('done');
    expect(page.quoted()).toEqual(['style database']);
    driver.press('next');
    driver.press('skip');
    expect(page.step).toMatchObject({ number: 3, state: 'waiting' });
    // A name no theme has, typed into Theme, declares a theme with nothing in it: the canvas
    // draws the diagram as it did.
    pick(page, 'sunet');
    expect(page.session.state().model.themes).toEqual([{ name: 'sunet' }]);
    expect(page.session.state().model.theme).toBe('sunet');
    expect(page.step.state).toBe('waiting');
    pick(page, 'sunset');
    expect(page.step.state).toBe('done');
    expect(page.quoted()).toEqual(['theme sunset']);
  });

  it('waits through a block and a tag that give nothing a look', () => {
    const { page, driver } = app(LOOK.document);
    driver.start(LOOK);
    // A block for a kind that no element has, and one that names a single element.
    for (const block of ['style queue { fill teal }', 'style mail { fill teal }']) {
      page.type(LOOK.document.replace('\nmodel {', `\n${block}\n\nmodel {`));
      vi.advanceTimersByTime(QUIET);
      expect(page.step.state, block).toBe('waiting');
    }
    driver.press('skip');
    // A tag that nothing styles; then Show me gives the one that a block does, beside it.
    page.type(page.session.source.replace('"Mail"', '"Mail" tag "vip"'));
    vi.advanceTimersByTime(QUIET);
    expect(page.step).toMatchObject({ number: 2, state: 'waiting' });
    driver.press('show');
    expect(page.step.state).toBe('done');
    expect(page.quoted()).toEqual(['mail = system "Mail" tag "vip" tag "external"']);
  });

  it('takes a box that is gone for missing, and puts it back beside what the person made', () => {
    const { page, driver } = app(LOOK.document);
    driver.start(LOOK);
    page.apply({ type: 'removeElement', id: 'db' });
    expect(page.step.state).toBe('missing');
    expect(marked(page.step.text)).toBe(
      'This step needs **Orders**, which the diagram does not have.',
    );
    driver.press('restore');
    expect(page.step.state).toBe('waiting');
    expect(page.session.source).toContain('db = database "Orders"');
    expect(page.session.state().diagnostics).toEqual([]);
    expect(page.told).not.toBe(STARTED_AFRESH);
    driver.press('show');
    driver.press('next');
    // The Mail deleted: the second step has no box to tag.
    page.apply({ type: 'removeElement', id: 'mail' });
    expect(page.step).toMatchObject({ number: 2, state: 'missing' });
    driver.press('show');
    expect(page.told).toBe(CANNOT_SHOW);
    driver.press('restore');
    expect(page.step.state).toBe('waiting');
    expect(ringed(page)).toEqual(['"Mail"']);
    // What the person made stays: the block of the first step.
    expect(looks(page.session)).toContain('style database');
  });

  it('takes a step whose result an earlier step left for done already', () => {
    const { page, driver } = app(LOOK.document);
    driver.start(LOOK);
    // While the first step waits: a theme, and a tag for the Mail.
    pick(page, 'blueprint');
    page.session.setStyleTag('main', mail, 'teal');
    driver.observed('drawn');
    expect(page.step).toMatchObject({ number: 1, state: 'waiting' });
    driver.press('skip');
    expect(page.step).toMatchObject({ number: 2, state: 'done' });
    expect(page.said).toBe(tag.doneAhead!.replace('{written}', 'mail = system "Mail" tag "teal"'));
    driver.press('next');
    expect(page.step).toMatchObject({ number: 3, state: 'done' });
    expect(page.said).toBe(theme.doneAhead!.replace('{written}', 'theme blueprint'));
  });

  it('is picked up at its step after a reload, with the look as it is', () => {
    const { page, driver } = app(LOOK.document);
    driver.start(LOOK);
    driver.press('show');
    driver.press('next');
    driver.press('show');
    driver.press('next');
    const place = page.place!;
    expect(place).toMatchObject({ tutorial: 'look', step: 2 });
    const again = app(page.session.source);
    const opened = dd.createSession(LOOK.document);
    again.driver.resume(LOOK, snap(opened, undefined), place);
    opened.dispose();
    expect(again.page.step).toMatchObject({ number: 3, state: 'waiting' });
    again.driver.press('show');
    expect(again.page.step.state).toBe('done');
    expect(looks(again.page.session)[0]).toBe('theme sunset');
  });
});

describe('stepsAdded', () => {
  const FRAME = ['opt "late"', 'web -> customer "sorry"', 'customer --> web'];

  it('is one change that adds every step, those after a frame into it', () => {
    const { from, to, insert } = stepsAdded(dd, STORY.document, 'checkout', FRAME)!;
    // Nothing of the text goes, and nothing beside the steps is written.
    expect(from).toBe(to);
    expect(insert.trim()).toMatch(/^opt "late" \{\n {6}web -> .*\n {6}customer --> web\n {4}\}$/);
    const session = dd.createSession(
      STORY.document.slice(0, from) + insert + STORY.document.slice(to),
    );
    expect(session.state().diagnostics).toEqual([]);
    expect(
      session
        .scenarioSteps('checkout')
        .rows.slice(-3)
        .map(({ depth }) => depth),
    ).toEqual([0, 1, 1]);
    session.dispose();
  });

  it('writes nothing when one of the steps cannot be written, and leaves no session open', () => {
    let open = 0;
    const counting = {
      createSession: (source?: string): Session => {
        const session = dd.createSession(source);
        const { dispose } = session;
        open++;
        return Object.assign(session, {
          dispose: () => {
            open--;
            dispose();
          },
        });
      },
    };
    expect(() =>
      stepsAdded(counting, STORY.document, 'checkout', ['opt "late"', 'web -> nobody']),
    ).toThrow(/nobody/);
    expect(() => stepsAdded(counting, STORY.document, 'refund', FRAME)).toThrow();
    expect(stepsAdded(counting, STORY.document, 'checkout', [])).toBeUndefined();
    expect(open).toBe(0);
  });
});

describe('the tutorial about a checkout', () => {
  beforeEach(() => {
    vi.useFakeTimers();
  });

  afterEach(() => {
    vi.useRealTimers();
  });

  /** The steps of the checkout, as the Steps panel lists them. */
  const steps = (session: Session): string[] =>
    session.scenarioSteps('checkout').rows.map(({ text, depth }) => '  '.repeat(depth) + text);
  /** The text a step's rings are on. */
  const ringed = (page: ReturnType<typeof app>['page']): string[] =>
    (page.rings?.text ?? []).map((r) => page.session.source.slice(r.from, r.to));
  /** The last line of the scenario, and the text with `more` on the line under it. */
  const under = (page: ReturnType<typeof app>['page'], more: string): string => {
    const { source } = page.session;
    const last = steps(page.session).at(-1)!.trim();
    expect(source.split(last)).toHaveLength(2);
    return source.replace(last, `${last}\n    ${more}`);
  };
  const [open, message, order, frame] = STORY.steps as [
    Tutorial['steps'][number],
    Tutorial['steps'][number],
    Tutorial['steps'][number],
    Tutorial['steps'][number],
  ];
  const TOLD = [
    'customer -> web "place order"',
    'web -> api "send order"',
    'api -> mail "confirm order"',
    'api -> payments "charge card"',
  ];

  it('is done by hand: a view chosen, a message drawn, one dragged, a frame typed', () => {
    const { page, driver } = app(STORY.document, false, TUTORIALS);
    driver.start(STORY);
    expect(page.step).toMatchObject({ number: 1, count: 4, state: 'waiting' });
    expect(page.rings).toEqual({ text: [], canvas: [], controls: ['views'] });
    page.show('checkout');
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(open.done);
    driver.press('next');
    expect(page.rings).toEqual({
      text: [],
      canvas: [{ lifeline: 'web' }, { lifeline: 'customer' }],
      controls: [],
    });
    // Another view: the picker leads back to the one the step is done in.
    page.show('overview');
    expect(page.rings).toEqual({ text: [], canvas: [], controls: ['views'] });
    page.show('checkout');
    page.session.editStepsOnCanvas('checkout', {
      kind: 'add',
      gap: 4,
      from: 'web',
      to: 'customer',
    });
    driver.observed('drawn');
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(message.done.replace('{written}', 'web -> customer "message"'));
    expect(page.quoted()).toEqual(['web -> customer "message"']);
    driver.press('next');
    // The message on the canvas, by its row.
    expect(page.rings).toEqual({ text: [], canvas: [{ step: 2 }], controls: [] });
    page.session.editStepsOnCanvas('checkout', { kind: 'move', line: 2, gap: 4 });
    driver.observed('drawn');
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(order.done.replace('{written}', TOLD[2]!));
    expect(page.quoted()).toEqual([TOLD[2]]);
    driver.press('next');
    expect(ringed(page)).toEqual(['web -> customer "message"']);
    page.type(under(page, 'opt "cancelled" { customer -> web "cancel order" }'));
    expect(page.step.state).toBe('waiting');
    vi.advanceTimersByTime(QUIET);
    expect(page.step.state).toBe('done');
    expect(page.said).toBe(frame.done.replace('{written}', 'opt "cancelled"'));
    expect(page.quoted()).toEqual(['opt "cancelled"']);
    expect(steps(page.session)).toEqual([
      TOLD[0],
      TOLD[1],
      TOLD[3],
      TOLD[2],
      'web -> customer "message"',
      'opt "cancelled"',
      '  customer -> web "cancel order"',
    ]);
    expect(page.session.state().diagnostics).toEqual([]);
    driver.press('next');
    expect(page.finish).toMatchObject({ title: STORY.finish.title, starts: false });
    expect(page.finish.deeper).toEqual(STORY.finish.deeper);
    expect(page.finished).toEqual(['story']);
  });

  it('is done by Show me, step by step, in the words for it', () => {
    for (const late of [false, true]) {
      const { page, driver } = app(STORY.document, late);
      driver.start(STORY);
      for (const step of STORY.steps) {
        driver.press('show');
        vi.advanceTimersByTime(DRAWS);
        expect(page.step.state, step.title).toBe('done');
        expect(page.view, step.title).toBe('checkout');
        expect(page.said, step.title).toBe(
          (step.doneShown ?? step.done).replace('{written}', page.quoted()[0] ?? ''),
        );
        driver.press('next');
      }
      expect(page.finish.title).toBe(STORY.finish.title);
      // What the task of each step asks for is what Show me wrote.
      expect(steps(page.session)).toEqual([
        TOLD[0],
        TOLD[1],
        TOLD[3],
        TOLD[2],
        'web -> customer "thank you"',
        'opt "cancelled"',
        '  customer -> web "cancel order"',
      ]);
      expect(page.session.state().diagnostics).toEqual([]);
    }
  });

  it('is done by Show me from another view, with what the person wrote kept', () => {
    const { page, driver } = app(STORY.document);
    driver.start(STORY);
    driver.press('skip');
    page.type(under(page, '// my own words'));
    vi.advanceTimersByTime(QUIET);
    for (const step of STORY.steps.slice(1)) {
      page.show('overview');
      expect(page.step.state, step.title).toBe('waiting');
      driver.press('show');
      expect(page.step.state, step.title).toBe('done');
      expect(page.view, step.title).toBe('checkout');
      driver.press('next');
    }
    expect(page.session.source).toContain('// my own words');
  });

  it('gets each step done the other way, in the words for that', () => {
    const { page, driver } = app(STORY.document);
    driver.start(STORY);
    driver.press('show');
    driver.press('next');
    page.type(under(page, 'web --> customer "thank you"'));
    vi.advanceTimersByTime(QUIET);
    expect(page.said).toBe(message.doneOther!.replace('{written}', 'web --> customer "thank you"'));
    driver.press('next');
    // The line moved in the text: the words are the same.
    page.type(
      page.session.source
        .replace(`    ${TOLD[2]}\n`, '')
        .replace(TOLD[3]!, `${TOLD[3]}\n    ${TOLD[2]}`),
    );
    vi.advanceTimersByTime(QUIET);
    expect(page.said).toBe(order.done.replace('{written}', TOLD[2]!));
    driver.press('next');
    // Add in the Steps panel writes an empty frame first; a step in it then ends the tutorial's.
    const { row } = page.session.editSteps('checkout', 'insert', undefined, 'opt "cancelled"');
    driver.observed('drawn');
    expect(page.step.state).toBe('waiting');
    page.session.editSteps('checkout', 'insert', row, 'customer -> web "cancel order"');
    driver.observed('drawn');
    expect(page.said).toBe(frame.done.replace('{written}', 'opt "cancelled"'));
  });

  it('says who wrote a frame of neither, where one opened it and the other filled it', () => {
    const { page, driver } = app(STORY.document);
    driver.start(STORY);
    for (const _ of STORY.steps.slice(1)) {
      driver.press('skip');
    }
    // Opened in the text, and its message drawn into it.
    page.type(under(page, 'opt "cancelled" { }'));
    vi.advanceTimersByTime(QUIET);
    page.session.editStepsOnCanvas('checkout', {
      kind: 'add',
      gap: 5,
      from: 'customer',
      to: 'web',
    });
    driver.observed('drawn');
    expect(steps(page.session).at(-1)).toBe('  customer -> web "message"');
    expect(page.said).toBe(frame.done.replace('{written}', 'opt "cancelled"'));
    expect(page.said).not.toMatch(/You|DiaDraw/);
  });

  it('waits while a frame is being typed', () => {
    const { page, driver } = app(STORY.document);
    driver.start(STORY);
    for (const _ of STORY.steps.slice(1)) {
      driver.press('skip');
    }
    expect(page.step).toMatchObject({ number: 4, state: 'waiting' });
    const { source } = page.session;
    // The editor closes the quote and the brace as they are typed.
    for (const typed of [
      'o',
      'opt',
      'opt "cancel"',
      'opt "cancelled" { }',
      'opt "cancelled" { customer }',
      'opt "cancelled" { customer -> }',
      'opt "cancelled" { customer -> we }',
    ]) {
      page.type(source.replace(TOLD[3]!, `${TOLD[3]}\n    ${typed}`));
      vi.advanceTimersByTime(QUIET);
      expect(page.step.state, typed).toBe('waiting');
    }
    page.type(source.replace(TOLD[3]!, `${TOLD[3]}\n    opt "cancelled" { customer -> web }`));
    vi.advanceTimersByTime(QUIET);
    expect(page.step.state).toBe('done');
    expect(page.quoted()).toEqual(['opt "cancelled"']);
  });

  it('takes what is gone for missing, and puts it back beside what the person made', () => {
    const { page, driver } = app(STORY.document);
    driver.start(STORY);
    page.apply({ type: 'removeScenario', id: 'checkout' });
    expect(page.step.state).toBe('missing');
    expect(marked(page.step.text)).toBe(
      'This step needs **the scenario Check out**, which the diagram does not have.',
    );
    driver.press('restore');
    expect(page.step.state).toBe('waiting');
    expect(steps(page.session)).toEqual(TOLD);
    expect(page.session.source).toContain('view checkout of checkout {');
    driver.press('show');
    driver.press('next');
    driver.press('show');
    driver.press('next');
    // The message to drag, deleted on the canvas; then the Mail, and its messages with it.
    page.session.editSteps('checkout', 'remove', 2);
    driver.observed('drawn');
    expect(marked(page.step.text)).toBe(
      'This step needs **the message from API to Mail**, which the diagram does not have.',
    );
    driver.press('restore');
    expect(page.step.state).toBe('waiting');
    expect(steps(page.session)).toEqual([...TOLD, 'web -> customer "thank you"']);
    // Nor can it go below a message that is not there.
    page.session.editSteps('checkout', 'remove', 3);
    driver.observed('drawn');
    expect(marked(page.step.text)).toContain('**the message from API to Payments**');
    driver.press('restore');
    expect(steps(page.session)).toEqual([...TOLD, 'web -> customer "thank you"']);
    page.apply({ type: 'removeElement', id: 'mail' });
    expect(marked(page.step.text)).toBe(
      'This step needs **Mail**, which the diagram does not have.',
    );
    driver.press('restore');
    expect(steps(page.session)).toEqual([...TOLD, 'web -> customer "thank you"']);
    expect(page.session.state().diagnostics).toEqual([]);
    expect(page.told).not.toBe(STARTED_AFRESH);
    expect(page.rings?.canvas).toEqual([{ step: 2 }]);
  });

  it('takes a step whose result an earlier step left for done already', () => {
    const { page, driver } = app(STORY.document);
    driver.start(STORY);
    // While the first step waits: the messages in order and a frame, both typed.
    page.type(
      page.session.source
        .replace(`    ${TOLD[2]}\n`, '')
        .replace(TOLD[3]!, `${TOLD[3]}\n    ${TOLD[2]}\n    loop { api -> api }`),
    );
    vi.advanceTimersByTime(QUIET);
    expect(page.step).toMatchObject({ number: 1, state: 'waiting' });
    driver.press('skip');
    // The message in the frame is a message more.
    expect(page.said).toBe(message.doneAhead!.replace('{written}', 'api -> api'));
    driver.press('next');
    expect(page.said).toBe(order.doneAhead!.replace('{written}', TOLD[2]!));
    driver.press('next');
    expect(page.said).toBe(frame.done.replace('{written}', 'loop'));
  });

  it('is picked up at its step after a reload, with the scenario as it is', () => {
    const { page, driver } = app(STORY.document);
    driver.start(STORY);
    for (const _ of STORY.steps.slice(0, 2)) {
      driver.press('show');
      driver.press('next');
    }
    const place = page.place!;
    expect(place).toMatchObject({ tutorial: 'story', step: 2 });
    const again = app(page.session.source);
    const opened = dd.createSession(STORY.document);
    again.driver.resume(STORY, snap(opened, undefined), place);
    opened.dispose();
    expect(again.page.step).toMatchObject({ number: 3, state: 'waiting' });
    again.driver.press('show');
    expect(again.page.step.state).toBe('done');
    expect(again.page.quoted()).toEqual([TOLD[2]]);
  });
});

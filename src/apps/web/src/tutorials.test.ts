import {
  type LayoutHint,
  loadDiaDraw,
  type Model,
  type Operation,
  type RenderedView,
  type Session,
  type Style,
} from '@diadraw/wasm';
import { existsSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { isName } from './relationship-fields';
import { showsElement } from './selection-edits';
import { documentFields, documentOperation, restyled, writeRelationship } from './style-fields';
import { LOOK } from './look';
import { TOUR } from './tour';
import { drawnIn, redrawsOf, stepsAdded } from './tutorial-driver';
import { TUTORIALS } from './tutorial-list';
import {
  type Check,
  type Demo,
  type DemoAction,
  demoAction,
  filled,
  grownText,
  holds,
  offerBar,
  phrased,
  putBack,
  ringsOf,
  type Snapshot,
  type Tutorial,
  tutorialBar,
  TutorialRun,
  type ViewRef,
  type Words,
  words,
  written,
} from './tutorials';

const dd = await loadDiaDraw();

const DOC = `model {
  a = process "A"
  b = process "B" {
    c = process "C"
  }
}

view main {
  include *
}

view other {
  include *
}
`;

/** The document `session` holds, showing `view`. */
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

/** `text` as a snapshot showing `view`. */
const of = (text: string, view: string | undefined = 'main'): Snapshot => {
  const session = dd.createSession(text);
  try {
    return snap(session, view);
  } finally {
    session.dispose();
  }
};

const quoted = (snapshot: Snapshot, check: Check, before: Snapshot): string | undefined => {
  const range = written(check, before, snapshot);
  return range && snapshot.source.slice(range.from, range.to);
};

/** The bar's words with their marks, as a tutorial writes them. */
const marked = (runs: readonly Words[]): string =>
  runs
    .map((run) =>
      run.as === 'code' ? `\`${run.text}\`` : run.as === 'strong' ? `**${run.text}**` : run.text,
    )
    .join('');

describe('holds', () => {
  const before = of(DOC);

  it('finds a label that changed, of any element or of the one named', () => {
    const now = of(DOC.replace('"A"', '"Alpha"'));
    expect(holds({ kind: 'label-changed' }, before, before)).toBe(false);
    expect(holds({ kind: 'label-changed' }, before, now)).toBe(true);
    expect(holds({ kind: 'label-changed', element: 'a' }, before, now)).toBe(true);
    expect(holds({ kind: 'label-changed', element: 'b' }, before, now)).toBe(false);
    expect(quoted(now, { kind: 'label-changed' }, before)).toBe('"Alpha"');
  });

  it('does not take a new or a removed element for a changed label', () => {
    const more = of(DOC.replace('  a = process "A"\n', '  a = process "A"\n  d = process "D"\n'));
    const fewer = of(DOC.replace('  a = process "A"\n', ''));
    expect(holds({ kind: 'label-changed' }, before, more)).toBe(false);
    expect(holds({ kind: 'label-changed' }, before, fewer)).toBe(false);
  });

  it('does not take a label deleted for one changed', () => {
    // Without its label the element is called by its id, which is no name it was given.
    const bare = of(DOC.replace('a = process "A"', 'a = process'));
    expect(bare.errors).toBe(false);
    expect(bare.model.elements.a?.name).not.toBe('A');
    expect(holds({ kind: 'label-changed' }, before, bare)).toBe(false);
    expect(holds({ kind: 'label-changed', element: 'a' }, before, bare)).toBe(false);
    expect(written({ kind: 'label-changed' }, before, bare)).toBeUndefined();
    // And a label given to one that had none is a change.
    expect(holds({ kind: 'label-changed' }, bare, before)).toBe(true);
  });

  it('reads an id that is a name every object has as an id', () => {
    // `constructor` is new here: nothing of it was there before, so no label of it changed.
    const added = of(
      DOC.replace('  a = process "A"\n', '  a = process "A"\n  constructor = process "Maker"\n'),
    );
    expect(added.errors).toBe(false);
    expect(added.model.elements.constructor).toMatchObject({ name: 'Maker' });
    expect(holds({ kind: 'label-changed' }, before, added)).toBe(false);
    expect(holds({ kind: 'label-changed', element: 'constructor' }, before, added)).toBe(false);
    expect(holds({ kind: 'label-changed', element: 'toString' }, before, before)).toBe(false);
    expect(holds({ kind: 'view-shown', view: 'toString' }, before, before)).toBe(false);
    expect(holds({ kind: 'hint-added' }, before, { ...before, view: 'constructor' })).toBe(false);
  });

  it('finds a relationship that was not there', () => {
    const now = of(DOC.replace('\n}\n\nview main', '\n  a -> b\n}\n\nview main'));
    const check: Check = { kind: 'relationship-added' };
    expect(holds(check, before, before)).toBe(false);
    expect(holds(check, before, now)).toBe(true);
    expect(holds(check, now, now)).toBe(false);
    expect(quoted(now, check, before)).toBe('a -> b');
  });

  it('takes a relationship between two elements either way round, and from what they hold', () => {
    const check: Check = { kind: 'relationship-added', between: ['a', 'b'] };
    const line = (text: string) =>
      of(DOC.replace('\n}\n\nview main', `\n  ${text}\n}\n\nview main`));
    expect(holds(check, before, line('a -> b'))).toBe(true);
    expect(holds(check, before, line('b -> a'))).toBe(true);
    expect(holds(check, before, line('b.c -> a'))).toBe(true);
    expect(
      holds({ kind: 'relationship-added', between: ['a', 'b.c'] }, before, line('a -> b')),
    ).toBe(false);
    // One that joined them before does not count again.
    expect(holds(check, line('a -> b'), line('a -> b "calls"'))).toBe(false);
    // A line inside one of them joins nothing.
    const inside = of(
      DOC.replace(
        '    c = process "C"\n',
        '    c = process "C"\n    e = process "E"\n    c -> e\n',
      ),
    );
    expect(holds(check, before, inside)).toBe(false);
  });

  it('finds a layout hint the view shown did not have', () => {
    const pinned = of(
      DOC.replace('view main {\n  include *\n', 'view main {\n  include *\n  pin a below b\n'),
    );
    const check: Check = { kind: 'hint-added' };
    expect(holds(check, before, before)).toBe(false);
    expect(holds(check, before, pinned)).toBe(true);
    expect(quoted(pinned, check, before)).toBe('pin a below b');
    // A hint in another view than the one shown is not this view's.
    expect(holds(check, of(DOC, 'other'), { ...pinned, view: 'other' })).toBe(false);
    // The same hint written again is not new; one rewritten is.
    expect(holds(check, pinned, pinned)).toBe(false);
    const moved = of(pinned.source.replace('pin a below b', 'pin a right of b'));
    expect(holds(check, pinned, moved)).toBe(true);
    expect(quoted(moved, check, pinned)).toBe('pin a right of b');
  });

  /** The document with `lines` after the `include` of the view `main`. */
  const steered = (lines: string, view = 'main'): Snapshot =>
    of(DOC.replace('view main {\n  include *\n', `view main {\n  include *\n  ${lines}\n`), view);

  it('counts only the hints a step names, by the kind the core read them as', () => {
    const beside: Check = { kind: 'hint-added', kinds: ['pin', 'pinEnd', 'align', 'order'] };
    // A point on the canvas is no place beside a neighbour.
    const pinned = steered('pin a at 40, 60');
    expect(pinned.errors).toBe(false);
    expect(holds({ kind: 'hint-added' }, before, pinned)).toBe(true);
    expect(holds(beside, before, pinned)).toBe(false);
    const lines = [
      'pin a below b',
      'pin a first',
      'align a b',
      'align a b vertically',
      'order b a',
    ];
    for (const line of lines) {
      const now = steered(line);
      expect(now.errors, line).toBe(false);
      expect(holds(beside, before, now), line).toBe(true);
      expect(quoted(now, beside, before), line).toBe(line);
    }
    const order: Check = { kind: 'hint-added', kinds: ['order'] };
    expect(holds(order, before, steered('align a b'))).toBe(false);
    expect(holds(order, before, steered('order b a'))).toBe(true);
    // The new hint that counts is the one quoted, past a new one that does not.
    const both = steered('pin a at 40, 60\n  order b a');
    expect(quoted(both, order, before)).toBe('order b a');
    expect(quoted(both, { kind: 'hint-added' }, before)).toBe('pin a at 40, 60');
    // One that was there is not new, whatever was written before it since.
    expect(holds(order, steered('order b a'), both)).toBe(false);
  });

  it("does not tell a hint's kind from a model that is not this text's own", () => {
    const beside: Check = { kind: 'hint-added', kinds: ['align'] };
    const now = steered('align a b');
    const main = now.model.views.main!;
    // One hint more than the text writes, as a file the document imports may give the model.
    const extra: LayoutHint = { kind: 'order', elements: ['a', 'b'] };
    const more: Snapshot = {
      ...now,
      model: {
        ...now.model,
        views: { ...now.model.views, main: { ...main, hints: [...main.hints, extra] } },
      },
    };
    expect(holds(beside, before, now)).toBe(true);
    expect(holds(beside, before, more)).toBe(false);
    // Any hint still counts where the step names no kind: the text alone says it is new.
    expect(holds({ kind: 'hint-added' }, before, more)).toBe(true);
  });

  it('finds a view that flows another way than it did', () => {
    const check: Check = { kind: 'direction-changed' };
    const right = steered('layout direction right');
    expect(holds(check, before, before)).toBe(false);
    expect(holds(check, right, right)).toBe(false);
    expect(holds(check, before, right)).toBe(true);
    expect(quoted(right, check, before)).toBe('layout direction right');
    // The way it flowed already, written out, is no other way; nor is another layout.
    expect(holds(check, before, steered('layout direction down'))).toBe(false);
    expect(holds(check, before, steered('layout tree spacing 40'))).toBe(false);
    // A layout that reads no direction draws the same picture whatever direction it names.
    for (const layout of ['radial', 'force', 'fixed']) {
      const named = steered(`layout ${layout} direction right`);
      expect(named.errors, layout).toBe(false);
      expect(named.model.views.main?.layout.direction, layout).toBe('right');
      expect(holds(check, before, named), layout).toBe(false);
      // Nor did it flow that way: layered and flowing down after it, the view has not turned.
      expect(holds(check, named, before), layout).toBe(false);
      expect(holds(check, named, steered('layout direction down')), layout).toBe(false);
    }
    // The whole `layout` line is what the step wrote.
    const tree = steered('layout tree direction up spacing 40');
    expect(quoted(tree, check, before)).toBe('layout tree direction up spacing 40');
    // Without its line the view flows down again: another way than it did, and no line says so.
    expect(holds(check, right, before)).toBe(true);
    expect(written(check, right, before)).toBeUndefined();
    // Another view than the one shown turned.
    expect(holds(check, of(DOC, 'other'), steered('layout direction right', 'other'))).toBe(false);
    // A view the document did not have flowed no way before.
    const added = of(`${DOC}\nview third {\n  include *\n  layout direction right\n}\n`, 'third');
    expect(holds(check, before, added)).toBe(false);
    expect(holds(check, before, { ...right, view: undefined })).toBe(false);
  });

  it('finds the view shown', () => {
    const check: Check = { kind: 'view-shown', view: 'other' };
    expect(holds(check, before, before)).toBe(false);
    expect(holds(check, before, { ...before, view: 'other' })).toBe(true);
    expect(written(check, before, { ...before, view: 'other' })).toBeUndefined();
  });

  it('finds a view that was added once it is the one shown', () => {
    const added = DOC + '\nview inner of b { include ** }\n';
    const check: Check = { kind: 'view-added' };
    // Added, and not yet chosen: the step is about a picture the person has not seen.
    expect(holds(check, before, of(added))).toBe(false);
    expect(holds(check, before, of(added, 'inner'))).toBe(true);
    expect(quoted(of(added, 'inner'), check, before)).toBe('view inner of b');
    // A view the document had is not one that was added, whichever is shown.
    expect(holds(check, before, of(DOC, 'other'))).toBe(false);
    expect(holds(check, of(added), of(added, 'inner'))).toBe(false);
    // Deleted again, there is nowhere the text has it.
    expect(written(check, before, of(DOC, 'inner'))).toBeUndefined();
  });

  it('takes an added view of the element named, under any name', () => {
    const check: Check = { kind: 'view-added', of: 'b' };
    const whole = of(DOC + '\nview third {\n  include *\n}\n', 'third');
    const inner = of(DOC + '\nview parts of b {\n  include *\n}\n', 'parts');
    expect(holds(check, before, whole)).toBe(false);
    expect(holds(check, before, inner)).toBe(true);
    expect(quoted(inner, check, before)).toBe('view parts of b');
  });

  it('finds what a view picks changed, in either list and whatever the order', () => {
    const check: Check = { kind: 'selection-changed', view: 'main' };
    const picks = (lines: string): Snapshot =>
      of(DOC.replace('view main {\n  include *\n}', `view main {\n${lines}\n}`));
    expect(holds(check, before, before)).toBe(false);
    expect(holds(check, before, picks('  include a b'))).toBe(true);
    expect(quoted(picks('  include a b'), check, before)).toBe('include a b');
    expect(holds(check, before, picks('  include *\n  exclude a'))).toBe(true);
    expect(quoted(picks('  include *\n  exclude a'), check, before)).toBe('exclude a');
    // The same names in another order pick the same.
    expect(holds(check, picks('  include a b'), picks('  include b a'))).toBe(false);
    // Another view's lists are not this one's, and a hint is not a list.
    expect(
      holds(
        check,
        before,
        of(DOC.replace('view other {\n  include *', 'view other {\n  include a')),
      ),
    ).toBe(false);
    expect(holds(check, before, picks('  include *\n  layout direction right'))).toBe(false);
    // A view that is gone picks nothing that could have changed.
    expect(
      holds(check, before, of(DOC.replace('view main {\n  include *\n}\n\n', ''), 'other')),
    ).toBe(false);
  });

  it('finds what a view of an element picks changed, under any name', () => {
    const check: Check = { kind: 'selection-changed', view: { of: 'b' } };
    const inner = (name: string, picks: string): Snapshot =>
      of(`${DOC}\nview ${name} of b {\n  include ${picks}\n}\n`);
    expect(holds(check, inner('inner', '**'), inner('inner', '**'))).toBe(false);
    expect(holds(check, inner('inner', '**'), inner('inner', '*'))).toBe(true);
    expect(quoted(inner('inner', '*'), check, inner('inner', '**'))).toBe('include *');
    // Renamed and picking the same is no change; renamed and picking otherwise is one.
    expect(holds(check, inner('inner', '**'), inner('parts', '**'))).toBe(false);
    expect(holds(check, inner('inner', '**'), inner('parts', '*'))).toBe(true);
    // A view of the whole model is not a view of the element.
    expect(holds(check, before, of(DOC.replace('include *', 'include a')))).toBe(false);
    // There was no view of it to set this one against.
    expect(holds(check, before, inner('inner', '*'))).toBe(false);
    // A view added beside the one that was there is new: no view picks otherwise than it did.
    const beside = of(
      `${DOC}\nview inner of b {\n  include **\n}\nview parts of b {\n  include c\n}\n`,
    );
    expect(holds(check, inner('inner', '**'), beside)).toBe(false);
    // With the old one changed as well, that is the one found.
    const both = of(
      `${DOC}\nview inner of b {\n  include *\n}\nview parts of b {\n  include c\n}\n`,
    );
    expect(holds(check, inner('inner', '**'), both)).toBe(true);
    expect(quoted(both, check, inner('inner', '**'))).toBe('include *');
    // One view gone and two new: which of them is the old one renamed cannot be told, so
    // neither is set against it, whatever they pick and in whatever order they stand.
    for (const [first, second] of [
      ['named', 'parts'],
      ['parts', 'named'],
    ]) {
      const two = of(
        `${DOC}\nview ${first} of b {\n  include **\n}\nview ${second} of b {\n  include c\n}\n`,
      );
      expect(holds(check, inner('inner', '**'), two), first).toBe(false);
    }
  });

  it('finds an element left out of a view that named it, while the model keeps it', () => {
    const named = DOC.replace('view main {\n  include *\n}', 'view main {\n  include a b\n}');
    const check: Check = { kind: 'left-out', view: 'main', element: 'a' };
    const from = of(named);
    const without = of(named.replace('include a b', 'include b'));
    expect(holds(check, from, from)).toBe(false);
    expect(holds(check, from, without)).toBe(true);
    // The line the name was taken from, as it reads now.
    expect(quoted(without, check, from)).toBe('include b');
    // Another name gone is not this one, and a name added is not one gone.
    expect(holds(check, from, of(named.replace('include a b', 'include a')))).toBe(false);
    expect(holds(check, of(named.replace('include a b', 'include b')), from)).toBe(false);
    // The name is gone from the list and the view still draws the element: it is not left out.
    for (const all of ['include *', 'include **', 'include process']) {
      expect(holds(check, from, of(named.replace('include a b', all))), all).toBe(false);
    }
    // What a view draws is the core's to say: a snapshot that cannot say leaves the step waiting.
    const { draws: _, ...unsaid } = without;
    expect(holds(check, from, unsaid)).toBe(false);
    expect(holds(check, from, { ...without, draws: () => undefined })).toBe(false);
    // Left out by `exclude`, where the view picks everything.
    const excluded = of(
      DOC.replace('view main {\n  include *', 'view main {\n  include *\n  exclude a'),
    );
    expect(holds(check, before, excluded)).toBe(true);
    expect(quoted(excluded, check, before)).toBe('exclude a');
    // Of two new lines, the one that takes it out is the one to quote.
    const rewritten = of(named.replace('include a b', 'include *\n  exclude a'));
    expect(holds(check, from, rewritten)).toBe(true);
    expect(quoted(rewritten, check, from)).toBe('exclude a');
    // In a view of an element the text may name what is in it by its short name: the source
    // map and the model both have the whole id, so the line is found by it.
    const part: Check = { kind: 'left-out', view: { of: 'b' }, element: 'b.c' };
    const inside = (lines: string): Snapshot => of(`${DOC}\nview inner of b {\n${lines}\n}\n`);
    const short = inside('  include *\n  exclude c');
    expect(holds(part, inside('  include **'), short)).toBe(true);
    expect(quoted(short, part, inside('  include **'))).toBe('exclude c');
    // Deleted from the model, it is not left out of a view: it is gone from them all.
    const session = dd.createSession(named);
    session.apply({ type: 'removeElement', id: 'a' });
    const deleted = snap(session, 'main');
    session.dispose();
    expect(deleted.model.views.main?.include).toEqual(['b']);
    expect(holds(check, from, deleted)).toBe(false);
  });
});

const tutorial: Tutorial = {
  id: 'test',
  title: 'Test',
  about: 'A test',
  name: 'Practice',
  document: DOC,
  steps: [
    {
      title: 'Connect',
      by: 'canvas',
      task: 'Join **A** and **B**. Hold {alt}.',
      note: 'Or type `a -> b`',
      done: 'Drew `{written}`.',
      doneOther: 'Typed `{written}`.',
      doneShown: 'Shown `{written}`.',
      doneAhead: 'Has `{written}`.',
      doneNote: 'With {alt}.',
      needs: { elements: ['a', 'b'] },
      check: { kind: 'relationship-added', between: ['a', 'b'] },
      demo: { kind: 'connect', from: 'a', to: 'b' },
      rings: [
        { kind: 'handle', element: 'a' },
        { kind: 'box', element: 'b' },
        { kind: 'label', element: 'a' },
      ],
    },
    {
      title: 'Look',
      by: 'canvas',
      task: 'Show **other**.',
      done: 'Shown.',
      needs: { views: ['other'] },
      check: { kind: 'view-shown', view: 'other' },
      demo: { kind: 'show-view', view: 'other' },
      rings: [{ kind: 'control', id: 'views' }],
    },
  ],
  finish: { title: 'Done', text: 'All of it.' },
};

const joined = DOC.replace('\n}\n\nview main', '\n  a -> b\n}\n\nview main');

/** The view the first step of `growing` makes. */
const INNER = `
view inner of b {
  include **
}
`;

/** A tutorial whose first step makes a view that its later steps need. */
const growing: Tutorial = {
  id: 'growing',
  title: 'Growing',
  about: 'A test that grows',
  name: 'Practice',
  document: DOC,
  adds: INNER,
  steps: [
    {
      title: 'Add',
      by: 'text',
      task: 'Add a view of **B**.',
      done: 'Added `{written}`.',
      doneShown: 'Shown `{written}`.',
      doneAhead: 'Has `{written}`.',
      needs: { elements: ['b'] },
      check: { kind: 'view-added', of: 'b' },
      demo: { kind: 'add-view', view: 'inner' },
      rings: [{ kind: 'control', id: 'views' }],
    },
    {
      title: 'Choose',
      by: 'text',
      task: 'Change what it picks.',
      done: 'Now `{written}`.',
      doneAhead: 'Says `{written}`.',
      needs: { views: [{ of: 'b' }] },
      check: { kind: 'selection-changed', view: { of: 'b' } },
      demo: { kind: 'select', view: { of: 'b' }, include: ['*'] },
      rings: [{ kind: 'selectors', view: { of: 'b' } }],
    },
    {
      title: 'Leave out',
      by: 'canvas',
      task: 'Take **A** out of main.',
      done: 'Left `{written}`.',
      needs: { elements: ['a'], views: ['main'] },
      check: { kind: 'left-out', view: 'main', element: 'a' },
      demo: { kind: 'leave-out', view: 'main', element: 'a' },
      rings: [
        { kind: 'control', id: 'views', outsideView: 'main' },
        { kind: 'box', element: 'a', inView: 'main' },
      ],
    },
  ],
  finish: {
    title: 'Grown',
    text: 'All of it.',
    deeper: { label: 'What a view shows', page: 'what-a-view-shows' },
  },
};

/** `growing` taken from its start, with the practice diagram as its steps leave it. */
const grows = (at?: { index: number; now: Snapshot }): TutorialRun =>
  new TutorialRun(growing, of(DOC), at, of(grownText(growing)));

const WIRED = `model {
  a = process "A"
  b = process "B"
  c = process "C"

  a -> b "uses"
  b -> c
}

view main {
  include *
}
`;

describe('holds, for a line', () => {
  const before = of(WIRED);
  const label: Check = { kind: 'line-changed', what: 'label' };
  const arrow: Check = { kind: 'line-changed', what: 'arrow' };
  const look: Check = { kind: 'line-changed', what: 'look' };
  const moved: Check = { kind: 'end-moved' };
  /** The document with `to` where it has `from`. */
  const wired = (from: string, to: string, text = WIRED): Snapshot => {
    expect(text).toContain(from);
    const now = of(text.replace(from, to));
    expect(now.errors, to).toBe(false);
    return now;
  };

  it('finds a label that changed, and one given to a line that had none', () => {
    const said = wired('a -> b "uses"', 'a -> b "saves orders"');
    expect(holds(label, before, before)).toBe(false);
    expect(holds(label, before, said)).toBe(true);
    expect(quoted(said, label, before)).toBe('a -> b "saves orders"');
    const given = wired('b -> c', 'b -> c "feeds"');
    expect(holds(label, before, given)).toBe(true);
    expect(quoted(given, label, before)).toBe('b -> c "feeds"');
    // Nothing else of the line changed.
    for (const other of [arrow, look, moved]) {
      expect(holds(other, before, said), other.kind).toBe(false);
    }
  });

  it('does not take a label deleted, or a new line that has one, for a label changed', () => {
    expect(holds(label, before, wired('a -> b "uses"', 'a -> b'))).toBe(false);
    expect(written(label, before, wired('a -> b "uses"', 'a -> b'))).toBeUndefined();
    expect(holds(label, before, wired('  b -> c\n', '  b -> c\n  a -> c "skips"\n'))).toBe(false);
    // A line turned round joins what none joined: it is set against none.
    expect(holds(label, before, wired('a -> b "uses"', 'b -> a "serves"'))).toBe(false);
  });

  it('finds an arrow that changed: the kind of the line, or one way and both', () => {
    for (const to of ['a ->> b "uses"', 'a <-> b "uses"', 'a <-[async]-> b "uses"']) {
      const now = wired('a -> b "uses"', to);
      expect(holds(arrow, before, now), to).toBe(true);
      expect(quoted(now, arrow, before), to).toBe(to);
      expect(holds(label, before, now), to).toBe(false);
      // And back again.
      expect(holds(arrow, now, before), to).toBe(true);
    }
    expect(holds(arrow, before, before)).toBe(false);
  });

  it('finds a look of its own that changed, under the name that styling gave the line', () => {
    // As the properties panel styles a line: it names it, then writes the block of that name.
    const session = dd.createSession(WIRED);
    styleLine(session, 'a->b', { dashed: '1', dashPattern: '1 3' });
    const styled = snap(session, 'main');
    session.dispose();
    expect(styled.source).toContain('style uses {');
    expect(holds(look, before, styled)).toBe(true);
    expect(quoted(styled, look, before)).toBe('uses = a -> b "uses"');
    expect(holds(label, before, styled)).toBe(false);
    expect(holds(arrow, before, styled)).toBe(false);
    // A name alone is no look, and a look taken away again is a change like any other.
    const named = wired('a -> b "uses"', 'uses = a -> b "uses"');
    expect(holds(look, before, named)).toBe(false);
    expect(holds(look, styled, named)).toBe(true);
    // The same keys in another order are the same look; another value is another look.
    const block = (keys: string): Snapshot => {
      const now = of(`style uses { ${keys} }\n\n${named.source}`);
      expect(now.errors, keys).toBe(false);
      return now;
    };
    const dashed = block('dashed true endArrow open');
    expect(holds(look, named, dashed)).toBe(true);
    expect(holds(look, dashed, block('endArrow open dashed true'))).toBe(false);
    expect(holds(look, dashed, block('dashed true endArrow diamond'))).toBe(true);
  });

  it('does not take a block for every line, or for a kind, for a look of its own', () => {
    const all = of(`style relationship { dashed true }\n\n${WIRED}`);
    expect(all.errors).toBe(false);
    expect(all.model.styles).toHaveLength(1);
    expect(holds(look, before, all)).toBe(false);
    // A line named like a kind in use: the block of that name styles the kind.
    const kind = of(
      `style process { dashed true }\n\n${WIRED.replace('a -> b "uses"', 'process = a -> b "uses"')}`,
    );
    expect(kind.model.relationships.process).toBeDefined();
    expect(holds(look, before, kind)).toBe(false);
  });

  it('sets a line against the one it was, of several between the same two elements', () => {
    const twice = WIRED.replace('  b -> c\n', '  b -> c\n  a -> b "reads"\n');
    // The second of two changed: it is set against the second, which had its label.
    const second = wired('a -> b "reads"', 'a -> b "reads all"', twice);
    expect(holds(label, of(twice), second)).toBe(true);
    expect(quoted(second, label, of(twice))).toBe('a -> b "reads all"');
    // The first changed: the second still says what it said, and is not the one set against it.
    const first = wired('a -> b "uses"', 'a -> b "asks"', twice);
    expect(quoted(first, label, of(twice))).toBe('a -> b "asks"');
    // A line moved to where another goes already says what it said: no label changed, though
    // it now stands first of the two, under the id the other had.
    const beside = WIRED.replace('  b -> c\n', '  b -> c\n  a -> c "feeds"\n');
    const joined = wired('a -> b "uses"', 'a -> c "uses"', beside);
    expect(joined.model.relationships['a->c']?.label).toBe('uses');
    expect(of(beside).model.relationships['a->c']?.label).toBe('feeds');
    expect(holds(label, of(beside), joined)).toBe(false);
    expect(holds(moved, of(beside), joined)).toBe(true);
    expect(quoted(joined, moved, of(beside))).toBe('a -> c "uses"');
  });

  it('knows a line by its ends when it was given a name', () => {
    const named = wired('a -> b "uses"', 'calls = a -> b "uses"');
    expect(Object.keys(named.model.relationships)).toContain('calls');
    for (const check of [label, arrow, look, moved]) {
      expect(holds(check, before, named), check.kind).toBe(false);
    }
    const said = of(named.source.replace('"uses"', '"asks"'));
    expect(holds(label, before, said)).toBe(true);
    expect(quoted(said, label, before)).toBe('calls = a -> b "asks"');
  });

  it('finds a line whose end was moved, either end', () => {
    const target = wired('a -> b "uses"', 'a -> c "uses"');
    expect(holds(moved, before, before)).toBe(false);
    expect(holds(moved, before, target)).toBe(true);
    expect(quoted(target, moved, before)).toBe('a -> c "uses"');
    const source = wired('a -> b "uses"', 'c -> b "uses"');
    expect(holds(moved, before, source)).toBe(true);
    expect(quoted(source, moved, before)).toBe('c -> b "uses"');
    // What the line says is not the check's: a label changed on the way counts no less.
    expect(holds(moved, before, wired('a -> b "uses"', 'a -> c "asks"'))).toBe(true);
  });

  it('does not take a line turned round, added or deleted for one whose end was moved', () => {
    expect(holds(moved, before, wired('a -> b "uses"', 'b -> a "uses"'))).toBe(false);
    expect(holds(moved, before, wired('  b -> c\n', '  b -> c\n  a -> c\n'))).toBe(false);
    expect(holds(moved, before, wired('  b -> c\n', ''))).toBe(false);
    // One deleted and one drawn between two other elements share no end.
    const apart = WIRED.replace('  c = process "C"\n', '  c = process "C"\n  d = process "D"\n');
    expect(holds(moved, of(apart), wired('a -> b "uses"', 'c -> d "uses"', apart))).toBe(false);
  });

  it('does not take an element given another id for an end moved', () => {
    // As Properties renames an id: every line that names it is rewritten. No end left anything.
    const session = dd.createSession(WIRED);
    session.renameElement('b', 'bee');
    const renamed = snap(session, 'main');
    session.dispose();
    expect(renamed.source).toContain('a -> bee "uses"');
    expect(renamed.source).toContain('bee -> c');
    for (const check of [moved, label, arrow, look]) {
      expect(holds(check, before, renamed), check.kind).toBe(false);
    }
    // Typed, with the old element gone, it is the same. With the old element still there the
    // end did move, onto a new element.
    const typed = of(WIRED.replaceAll(/\bb\b/g, 'bee'));
    expect(typed.errors).toBe(false);
    expect(holds(moved, before, typed)).toBe(false);
    const beside = wired('a -> b "uses"', 'bee = process "Bee"\n  a -> bee "uses"');
    expect(holds(moved, before, beside)).toBe(true);
  });

  it('takes an end moved off an element that was deleted with it for an end moved', () => {
    // B retired and its line pointed at C, which was there: the end went somewhere known.
    const retired = of(
      WIRED.replace('  b = process "B"\n', '')
        .replace('  b -> c\n', '')
        .replace('a -> b "uses"', 'a -> c "uses"'),
    );
    expect(retired.errors).toBe(false);
    expect(retired.model.elements.b).toBeUndefined();
    expect(holds(moved, before, retired)).toBe(true);
    expect(quoted(retired, moved, before)).toBe('a -> c "uses"');
  });

  it('does not take a line given another name for an end moved on the line that ends on it', () => {
    const onLine = WIRED.replace('  b -> c\n', '  w = b -> c\n  a -> w "watches"\n');
    const start = of(onLine);
    expect(start.errors).toBe(false);
    const renamed = of(
      onLine.replace('w = b -> c', 'wire = b -> c').replace('a -> w ', 'a -> wire '),
    );
    expect(renamed.errors).toBe(false);
    expect(
      Object.values(renamed.model.relationships).some((r) => r.target.relationship === 'wire'),
    ).toBe(true);
    expect(holds(moved, start, renamed)).toBe(false);
    // Moved off the line onto an element, with the line still there, it did move.
    const off = of(onLine.replace('a -> w "watches"', 'a -> c "watches"'));
    expect(off.errors).toBe(false);
    expect(holds(moved, start, off)).toBe(true);
    // And with that line deleted in the same edit: C was there before.
    const cut = of(
      onLine.replace('  w = b -> c\n', '').replace('a -> w "watches"', 'a -> c "watches"'),
    );
    expect(cut.errors).toBe(false);
    expect(holds(moved, start, cut)).toBe(true);
  });
});

/** A document with a `style` block for a tag, two elements of one kind, and two views. */
const STYLED = `style tag "external" {
  fill "#64748b"
  dashed true
}

model {
  db = database "Orders"
  cache = database "Cache"
  api = container "API"
  bank = system "Bank" tag "external"
  mail = system "Mail"
  api -> db "saves"
}

view main {
  include *
}

view other {
  include *
}
`;

describe('holds, for a look', () => {
  const before = of(STYLED);
  const kind: Check = { kind: 'kind-styled' };
  const tag: Check = { kind: 'tag-given' };
  const theme: Check = { kind: 'theme-changed' };
  /** The document with `to` where it has `from`; it may have warnings, and no error. */
  const styled = (from: string, to: string, text = STYLED): Snapshot => {
    expect(text).toContain(from);
    const now = of(text.replace(from, to));
    expect(now.errors, to).toBe(false);
    return now;
  };
  /** The document with `blocks` between its own block and the model. */
  const withBlocks = (blocks: string, text = STYLED): Snapshot =>
    styled('\nmodel {', `\n${blocks}\n\nmodel {`, text);
  /** The document with the statement `theme name` as its first line. */
  const themed = (name: string, text = STYLED): Snapshot =>
    styled('style tag', `theme ${name}\n\nstyle tag`, text);

  it('finds a kind that a block gives a look, and says where the block begins', () => {
    const teal = withBlocks('style database { fill teal }');
    expect(holds(kind, before, before)).toBe(false);
    expect(holds(kind, before, teal)).toBe(true);
    expect(quoted(teal, kind, before)).toBe('style database');
    // A check that names a kind counts only that one.
    expect(holds({ kind: 'kind-styled', of: 'database' }, before, teal)).toBe(true);
    expect(holds({ kind: 'kind-styled', of: 'container' }, before, teal)).toBe(false);
    // Nothing else of the look changed.
    expect(holds(tag, before, teal)).toBe(false);
    expect(holds(theme, before, teal)).toBe(false);
    // As the core writes a block, over several lines: the head is what stands before the brace.
    const session = dd.createSession(STYLED);
    session.apply({
      type: 'addStyleRule',
      rule: { target: 'elements', kind: 'container', style: { fill: 'teal' } },
    });
    const written = snap(session, 'main');
    session.dispose();
    expect(written.source).toContain('style container {\n  fill teal\n}');
    expect(quoted(written, kind, before)).toBe('style container');
  });

  it('takes a block that says otherwise than it did for a look given, whatever the order of its keys', () => {
    const teal = withBlocks('style database { fill teal }');
    const both = withBlocks('style database { fill teal stroke navy }');
    expect(holds(kind, teal, both)).toBe(true);
    expect(holds(kind, both, withBlocks('style database { stroke navy fill teal }'))).toBe(false);
    expect(holds(kind, both, withBlocks('style database { fill teal stroke black }'))).toBe(true);
    // A look taken away is not a look given, and then the text has nothing of the step.
    expect(holds(kind, teal, before)).toBe(false);
    expect(written(kind, teal, before)).toBeUndefined();
    const emptied = withBlocks('style database { }');
    expect(emptied.model.styles).toHaveLength(2);
    expect(holds(kind, teal, emptied)).toBe(false);
    expect(holds(kind, before, emptied)).toBe(false);
  });

  it('reads the keys of the later of several blocks of a kind, and says where that one begins', () => {
    const teal = withBlocks('style database { fill teal }');
    const twice = withBlocks('style database { fill teal }\nstyle database { fill navy }');
    expect(holds(kind, teal, twice)).toBe(true);
    const range = written(kind, teal, twice);
    expect(range?.from).toBe(twice.source.lastIndexOf('style database'));
    expect(twice.source.slice(range!.from, range!.to)).toBe('style database');
    // A second block that says what the first says changes nothing; one with another key does.
    const same = 'style database { fill teal }\nstyle database { fill teal }';
    expect(holds(kind, teal, withBlocks(same))).toBe(false);
    const more = 'style database { fill teal }\nstyle database { stroke navy }';
    expect(holds(kind, teal, withBlocks(more))).toBe(true);
    expect(
      holds(kind, withBlocks('style database { stroke navy fill teal }'), withBlocks(more)),
    ).toBe(false);
  });

  it('does not take a block for a tag, for one element or for a kind no element has for a kind styled', () => {
    for (const block of [
      'style tag "external" { fill navy }',
      'style system tag "external" { fill navy }',
      'style mail { fill navy }',
      'style queue { fill navy }',
      'style * { fill navy }',
      'style relationship { dashed true }',
    ]) {
      const now = withBlocks(block);
      expect(now.model.styles, block).toHaveLength(2);
      expect(holds(kind, before, now), block).toBe(false);
      expect(written(kind, before, now), block).toBeUndefined();
    }
    // Nor a block for the lines of a relationship kind that is named as the elements' kind is.
    const lines: Snapshot = {
      ...before,
      model: {
        ...before.model,
        styles: [
          ...(before.model.styles ?? []),
          { target: 'relationships', kind: 'database', style: { dashed: '1' } },
        ],
      },
    };
    expect(holds(kind, before, lines)).toBe(false);
    // Nor a block that an import brought: it is written in another file.
    const brought: Snapshot = {
      ...before,
      model: {
        ...before.model,
        styles: [
          ...(before.model.styles ?? []),
          {
            target: 'elements',
            kind: 'database',
            style: { fill: 'teal' },
            importedFrom: '/a.draw',
          },
        ],
      },
    };
    expect(holds(kind, before, brought)).toBe(false);
  });

  it('does not take a block that shows nothing, or one being typed, for a kind styled or a tag given', () => {
    // A colour half typed, which the brace the editor closes makes a whole block of, and other
    // values the core does not read: the text has a warning in the block.
    for (const body of ['fill t', 'opacity abc', 'dashed maybe', 'fill teal dashed maybe']) {
      const now = withBlocks(`style database { ${body} }`);
      expect(now.errors, body).toBe(false);
      expect(now.warnings, body).toHaveLength(1);
      expect(holds(kind, before, now), body).toBe(false);
      expect(written(kind, before, now), body).toBeUndefined();
    }
    // The warning is what holds the step: the core draws the databases by `fill t` as it reads it.
    const { warnings: _, ...unwarned } = withBlocks('style database { fill t }');
    expect(holds(kind, before, unwarned)).toBe(true);
    // A key that is none, which the core keeps without a word, and keys that this shape does
    // not draw by: the canvas shows the databases as it did.
    for (const body of ['colr teal', 'rounded true', 'bodyFill teal', 'opacity 100']) {
      const now = withBlocks(`style database { ${body} }`);
      expect(now.warnings, body).toEqual([]);
      expect(now.model.styles?.[1]?.style, body).not.toEqual({});
      expect(holds(kind, before, now), body).toBe(false);
      expect(written(kind, before, now), body).toBeUndefined();
    }
    // Whatever the core draws by counts, a key of the properties panel or not.
    for (const body of [
      'colr teal fill teal',
      'shape hexagon',
      'fontFamily "Courier New"',
      'double true',
    ]) {
      const now = withBlocks(`style database { ${body} }`);
      expect(now.warnings, body).toEqual([]);
      expect(holds(kind, before, now), body).toBe(true);
      expect(quoted(now, kind, before), body).toBe('style database');
    }
    // A key added that shows nothing, to a block that showed something, is no look given.
    const teal = withBlocks('style database { fill teal }');
    expect(holds(kind, teal, withBlocks('style database { fill teal colr teal }'))).toBe(false);
    expect(holds(kind, teal, withBlocks('style database { fill teal stroke navy }'))).toBe(true);
    // A kind that the view shown does not draw shows nothing there.
    const hidden = styled(
      'view main {\n  include *',
      'view main {\n  include *\n  exclude db cache',
    );
    const unseen = withBlocks('style database { fill teal }', hidden.source);
    expect(holds(kind, hidden, unseen)).toBe(false);
    expect(holds(kind, { ...hidden, view: 'other' }, { ...unseen, view: 'other' })).toBe(true);
    // A snapshot that cannot say what would be drawn, or shows no view, leaves the step waiting.
    const { redraws: __, ...blind } = teal;
    expect(holds(kind, before, blind)).toBe(false);
    expect(holds(kind, before, { ...teal, view: undefined })).toBe(false);
    expect(holds(kind, before, { ...teal, redraws: () => undefined })).toBe(false);
    // The drawing is asked only once the blocks say otherwise than they did.
    let asked = 0;
    const counting: Snapshot = {
      ...teal,
      redraws: () => {
        asked++;
        return true;
      },
    };
    expect(holds(kind, teal, counting)).toBe(false);
    expect(holds(tag, teal, counting)).toBe(false);
    expect(holds(theme, teal, counting)).toBe(false);
    expect(
      holds(theme, themed('sunset'), { ...themed('sunset'), redraws: counting.redraws! }),
    ).toBe(false);
    expect(asked).toBe(0);
    expect(holds(kind, before, counting)).toBe(true);
    expect(asked).toBe(1);
    // Only a warning inside the braces is about what the block says.
    const head = teal.map?.styles?.[1]?.selector;
    expect(head && teal.source.slice(head.from, head.to)).toBe('database');
    expect(holds(kind, before, { ...teal, warnings: [head!] })).toBe(true);
    // A warning elsewhere in the text takes nothing from a block.
    const elsewhere = withBlocks('style database { fill teal }\nstyle tag "vip" { fill t }');
    expect(elsewhere.warnings?.length).toBeGreaterThan(0);
    expect(holds(kind, before, elsewhere)).toBe(true);
    // A warning in one of two blocks of the kind: the kind's look is being written.
    const two = 'style database { fill teal }\nstyle database { stroke nav }';
    expect(holds(kind, before, withBlocks(two))).toBe(false);
    // A tag whose block shows nothing, or is being typed, is a tag without a look.
    for (const body of ['colr teal', 'fill t', '']) {
      const block = `style tag "vip" { ${body} }\n\n${STYLED}`;
      const vip = styled('mail = system "Mail"', 'mail = system "Mail" tag "vip"', block);
      expect(vip.errors, body).toBe(false);
      expect(vip.model.elements.mail?.tags, body).toEqual(['vip']);
      expect(holds(tag, of(block), vip), body).toBe(false);
    }
    const block = `style tag "vip" { fill teal }\n\n${STYLED}`;
    const vip = styled('mail = system "Mail"', 'mail = system "Mail" tag "vip"', block);
    expect(holds(tag, of(block), vip)).toBe(true);
    // A warning in a block for something else does not hold the tag, and a tag without a look
    // beside one that has a look is still without one.
    const beside = styled('mail = system "Mail"', 'mail = system "Mail" tag "vip"', teal.source);
    const typing = beside.source.replace('fill teal', 'fill t');
    expect(of(typing).warnings).toHaveLength(1);
    expect(holds(tag, teal, beside)).toBe(false);
    const external = styled('"Mail"', '"Mail" tag "external"', typing);
    expect(holds(tag, of(typing), external)).toBe(true);
    const both = styled('"Bank" tag "external"', '"Bank" tag "external" tag "vip"');
    expect(both.model.elements.bank?.tags).toEqual(['external', 'vip']);
    expect(holds(tag, before, both)).toBe(false);
    const { redraws: ___, ...unsure } = vip;
    expect(holds(tag, of(block), unsure)).toBe(false);
    expect(holds(tag, of(block), { ...vip, view: undefined })).toBe(false);
  });

  it('finds an element given a tag that a block styles, or one that a theme has a look for', () => {
    const external = styled('mail = system "Mail"', 'mail = system "Mail" tag "external"');
    expect(holds(tag, before, before)).toBe(false);
    expect(holds(tag, before, external)).toBe(true);
    expect(quoted(external, tag, before)).toBe('mail = system "Mail" tag "external"');
    expect(holds(kind, before, external)).toBe(false);
    expect(holds(theme, before, external)).toBe(false);
    // A tag that the theme styles needs no block.
    const blue = styled('api = container "API"', 'api = container "API" tag "blue"');
    expect(holds(tag, before, blue)).toBe(true);
    expect(quoted(blue, tag, before)).toBe('api = container "API" tag "blue"');
    // An element that holds others is quoted before what it holds.
    const holding = styled(
      'mail = system "Mail"',
      'mail = system "Mail" tag "external" {\n    inbox = container "Inbox"\n  }',
    );
    expect(holds(tag, before, holding)).toBe(true);
    expect(quoted(holding, tag, before)).toBe('mail = system "Mail" tag "external"');
    // Beside a tag it had: only the new one is the step's.
    const second = styled('"Bank" tag "external"', '"Bank" tag "external" tag "blue"');
    expect(holds(tag, before, second)).toBe(true);
    expect(quoted(second, tag, before)).toBe('bank = system "Bank" tag "external" tag "blue"');
  });

  it('does not take a tag without a look, a new element that has one, or a tag taken off', () => {
    const vip = styled('mail = system "Mail"', 'mail = system "Mail" tag "vip"');
    expect(vip.model.elements.mail?.tags).toEqual(['vip']);
    expect(holds(tag, before, vip)).toBe(false);
    expect(written(tag, before, vip)).toBeUndefined();
    // A new element with the tag, and an element given another id, had no tags to lack it in.
    const added = styled(
      'mail = system "Mail"',
      'mail = system "Mail"\n  sms = system "SMS" tag "external"',
    );
    expect(holds(tag, before, added)).toBe(false);
    expect(holds(tag, before, styled('bank = system', 'bank2 = system'))).toBe(false);
    // A tag taken off is not a tag given, and then the text has nothing of the step.
    const given = styled('mail = system "Mail"', 'mail = system "Mail" tag "external"');
    expect(holds(tag, given, before)).toBe(false);
    expect(written(tag, before, given)).toBeDefined();
    expect(written(tag, given, before)).toBeUndefined();
    // A block for the tag and another kind does not style this element.
    const narrow = `style system tag "vip" { fill teal }\n\n${STYLED}`;
    const system = styled('mail = system "Mail"', 'mail = system "Mail" tag "vip"', narrow);
    const container = styled('api = container "API"', 'api = container "API" tag "vip"', narrow);
    expect(holds(tag, of(narrow), system)).toBe(true);
    expect(holds(tag, of(narrow), container)).toBe(false);
    // The default theme has a look for `external` of its own, with no block in the text.
    const themes = STYLED.slice(STYLED.indexOf('model {'));
    const plain = styled('api = container "API"', 'api = container "API" tag "external"', themes);
    expect(plain.model.styles ?? []).toEqual([]);
    expect(holds(tag, of(themes), plain)).toBe(true);
  });

  it('does not take a tag that the view shown picks elements by', () => {
    const MAIN = 'view main {\n  include *';
    const tagged = (text: string, name: string): Snapshot =>
      styled('mail = system "Mail"', `mail = system "Mail" tag "${name}"`, text);
    const untagged = (now: Snapshot): Operation[] => [
      { type: 'updateElement', element: { ...now.model.elements.mail!, tags: [] } },
    ];
    // What the view draws, or where: it is drawn otherwise without the tag, by no look.
    for (const statements of [
      'include *\n  exclude tag "old"',
      'include *\n  exclude system tag "old"',
      'include db cache api bank\n  include tag "old"',
      'include *\n  pin tag "old" last',
      'include *\n  pin system tag "old" last',
    ]) {
      const picking = STYLED.replace(MAIN, `view main {\n  ${statements}`);
      expect(picking, statements).toContain(statements);
      const old = tagged(picking, 'old');
      expect(old.warnings, statements).toEqual([]);
      expect(old.redraws?.('main', untagged(old)), statements).toBe(true);
      expect(holds(tag, of(picking), old), statements).toBe(false);
      expect(written(tag, of(picking), old), statements).toBeUndefined();
    }
    // Nor where the tag has a look as well: a drawing does not say which of the two it shows.
    // The view shown is the one that counts, and the other view shows the look alone.
    const pinned = `style tag "old" { fill teal }\n\n${STYLED}`.replace(
      MAIN,
      `${MAIN}\n  pin tag "old" last`,
    );
    const both = tagged(pinned, 'old');
    expect(holds(tag, of(pinned), both)).toBe(false);
    expect(holds(tag, of(pinned, 'other'), of(both.source, 'other'))).toBe(true);
    const lined = styled(MAIN, `${MAIN}\n  align tag "external"`);
    const joined = tagged(lined.source, 'external');
    expect(joined.model.views.main?.hints).toEqual([
      { kind: 'align', elements: ['tag:external'], axis: 'across' },
    ]);
    expect(holds(tag, lined, joined)).toBe(false);
    // A statement that picks by another tag, by a kind alone or by a name is none of this tag's.
    const others = `style tag "old" { fill teal }\n\n${STYLED}`.replace(
      MAIN,
      `${MAIN}\n  exclude tag "external"\n  exclude database\n  pin api last`,
    );
    const free = tagged(others, 'old');
    expect(free.warnings).toEqual([]);
    expect(holds(tag, of(others), free)).toBe(true);
    // A kind may have a colon in its name and end in `tag`: that selector names no tag.
    const colon: Snapshot = {
      ...free,
      model: {
        ...free.model,
        views: {
          ...free.model.views,
          main: { ...free.model.views.main!, exclude: ['kind:lib:hashtag:old'] },
        },
      },
    };
    expect(holds(tag, of(others), colon)).toBe(true);
    const spaced: Snapshot = {
      ...free,
      model: {
        ...free.model,
        views: {
          ...free.model.views,
          main: { ...free.model.views.main!, exclude: ['kind:lib:hashtag tag:old'] },
        },
      },
    };
    expect(holds(tag, of(others), spaced)).toBe(false);
  });

  it('does not take a tag in a view with a notation, which may draw by any tag', () => {
    // `uml:interfacelists` lists an interface in the boxes of the components that provide or
    // require it, and draws it as a ball of its own once it has a tag, with a look or without.
    const uml = (ipay: string, notation = '\n  notation uml:interfacelists'): Snapshot =>
      of(`import "uml"

model {
  shop = uml:component "Shop"
  billing = uml:component "Billing"
  ipay = uml:interface "IPayment"${ipay}
  billing -[uml:provides]-> ipay
  shop -[uml:requires]-> ipay
}

view main {
  include *${notation}
}
`);
    const listed = uml('');
    const ball = uml(' tag "nolook"');
    expect(ball.errors).toBe(false);
    expect(ball.model.views.main?.notation).toBe('uml:interfacelists');
    const untagged: Operation[] = [
      { type: 'updateElement', element: { ...ball.model.elements.ipay!, tags: [] } },
    ];
    expect(ball.redraws?.('main', untagged)).toBe(true);
    expect(holds(tag, listed, ball)).toBe(false);
    expect(written(tag, listed, ball)).toBeUndefined();
    // Nor a tag with a look there: the step waits, as it does for a tag the view picks by.
    expect(holds(tag, listed, uml(' tag "blue"'))).toBe(false);
    // Without the notation the first changes nothing, and the second is a look.
    expect(uml(' tag "nolook"', '').redraws?.('main', untagged)).toBe(false);
    expect(holds(tag, uml('', ''), uml(' tag "nolook"', ''))).toBe(false);
    expect(holds(tag, uml('', ''), uml(' tag "blue"', ''))).toBe(true);
  });

  it('finds a theme named for the document, or for the view shown', () => {
    const sunset = themed('sunset');
    expect(holds(theme, before, before)).toBe(false);
    expect(holds(theme, before, sunset)).toBe(true);
    expect(quoted(sunset, theme, before)).toBe('theme sunset');
    expect(holds(kind, before, sunset)).toBe(false);
    expect(holds(tag, before, sunset)).toBe(false);
    // With no view shown nothing is drawn, and a snapshot that cannot say what would be leaves
    // the step waiting.
    expect(holds(theme, { ...before, view: undefined }, { ...sunset, view: undefined })).toBe(
      false,
    );
    const { redraws: _, ...blind } = sunset;
    expect(holds(theme, before, blind)).toBe(false);
    // The view's own statement, which the document's then does not change.
    const own = styled('view main {\n  include *', 'view main {\n  include *\n  theme dark');
    expect(holds(theme, before, own)).toBe(true);
    expect(quoted(own, theme, before)).toBe('theme dark');
    const both = themed('sunset', own.source);
    expect(holds(theme, own, both)).toBe(false);
    expect(quoted(both, theme, before)).toBe('theme dark');
    // Under a view's own theme, another theme for the document changes nothing in that view.
    expect(holds(theme, themed('ocean', own.source), both)).toBe(false);
    // A document without a view is drawn as one, which has no statement of its own to be set.
    const bare = 'model {\n  db = database "Orders"\n}\n';
    const drawn = of(`theme sunset\n\n${bare}`, 'default');
    expect(drawn.errors).toBe(false);
    expect(Object.keys(drawn.model.views)).toEqual(['default']);
    expect(holds(theme, of(bare, 'default'), drawn)).toBe(true);
    expect(quoted(drawn, theme, of(bare, 'default'))).toBe('theme sunset');
    // Choosing a view that has a theme of its own is no theme picked: it was drawn with it.
    expect(holds(theme, { ...own, view: 'other' }, own)).toBe(false);
    expect(holds(theme, own, { ...own, view: 'other' })).toBe(false);
    // Another view is drawn as it was, and takes the document's theme.
    expect(holds(theme, { ...before, view: 'other' }, { ...own, view: 'other' })).toBe(false);
    expect(holds(theme, { ...own, view: 'other' }, { ...both, view: 'other' })).toBe(true);
    expect(quoted({ ...both, view: 'other' }, theme, { ...own, view: 'other' })).toBe(
      'theme sunset',
    );
  });

  it('takes a theme that the document declares by the look it has', () => {
    // A name no theme has, typed into the Theme field, declares a theme with nothing in it:
    // the canvas draws the view as it did, so no theme is picked yet.
    const session = dd.createSession(STYLED);
    const fields = documentFields(session.state().model, 'main');
    session.apply(documentOperation(session.state().model, 'main', { ...fields, theme: 'sunet' })!);
    const empty = snap(session, 'main');
    session.dispose();
    expect(empty.errors).toBe(false);
    expect(empty.model.theme).toBe('sunet');
    expect(empty.model.themes).toEqual([{ name: 'sunet' }]);
    expect(holds(theme, before, empty)).toBe(false);
    expect(written(theme, before, empty)).toBeUndefined();
    // With a look of its own, by a key or by a block, it is a theme picked.
    for (const body of ['background "#fef3c7"', 'style database { fill teal }']) {
      const brand = themed('brand', `theme brand {\n  ${body}\n}\n\n${STYLED}`);
      expect(brand.errors, body).toBe(false);
      expect(
        brand.model.themes?.map((it) => it.name),
        body,
      ).toEqual(['brand']);
      expect(holds(theme, before, brand), body).toBe(true);
      expect(quoted(brand, theme, before), body).toBe('theme brand');
    }
    // One that only extends another looks as that one does: picked from the default one, and
    // nothing new for a view that the other drew.
    const based = themed('mine', `theme mine extends ocean {}\n\n${STYLED}`);
    expect(based.errors).toBe(false);
    expect(based.warnings).toEqual([]);
    expect(based.model.themes).toEqual([{ name: 'mine', extends: 'ocean' }]);
    expect(holds(theme, before, based)).toBe(true);
    expect(quoted(based, theme, before)).toBe('theme mine');
    expect(holds(theme, themed('ocean', based.source.replace('theme mine\n', '')), based)).toBe(
      false,
    );
    expect(holds(theme, themed('sunset'), based)).toBe(true);
    // A name no theme has in the text, and then another typed into Theme, which declares a
    // theme that extends it: both are drawn as the default theme.
    const typo = dd.createSession(themed('sunet').source);
    const typed = documentFields(typo.state().model, 'main');
    typo.apply(documentOperation(typo.state().model, 'main', { ...typed, theme: 'brand' })!);
    const onTypo = snap(typo, 'main');
    typo.dispose();
    expect(onTypo.errors).toBe(false);
    expect(onTypo.model.theme).toBe('brand');
    expect(onTypo.model.themes).toEqual([{ name: 'brand', extends: 'sunet' }]);
    expect(holds(theme, before, onTypo)).toBe(false);
    expect(holds(theme, themed('sunet'), onTypo)).toBe(false);
  });

  it('does not take a name no theme has, the default named, or a statement deleted for a theme picked', () => {
    const unknown = themed('oceann');
    expect(unknown.model.theme).toBe('oceann');
    expect(holds(theme, before, unknown)).toBe(false);
    expect(written(theme, before, unknown)).toBeUndefined();
    // The default is what a view is drawn with until a statement names another.
    const named = themed('default');
    expect(named.model.theme).toBe('default');
    expect(holds(theme, before, named)).toBe(false);
    const sunset = themed('sunset');
    expect(holds(theme, sunset, named)).toBe(true);
    expect(quoted(named, theme, sunset)).toBe('theme default');
    // A statement deleted is not a theme picked, and then the text has nothing of the step.
    expect(holds(theme, sunset, before)).toBe(false);
    expect(written(theme, before, sunset)).toBeDefined();
    expect(written(theme, sunset, before)).toBeUndefined();
  });
});

/** A scenario of four messages, one of them in a frame, beside one of a single message. */
const TOLD = `model {
  a = person "A"
  b = system "B"
  c = system "C"

  s = scenario "Talk" {
    a -> b "ask"
    b -> c "look up"
    c --> b
    opt "late" {
      b -> a "wait"
    }
  }
  t = scenario {
    a -> c "hello"
  }
}

view main of s {
}

view other of t {
}
`;

describe('holds, for a scenario', () => {
  const before = of(TOLD);
  const message: Check = { kind: 'scenario-changed', scenario: 's', what: 'message' };
  const order: Check = { kind: 'scenario-changed', scenario: 's', what: 'order' };
  const frame: Check = { kind: 'scenario-changed', scenario: 's', what: 'frame' };
  const all = [message, order, frame] as const;
  /** The document with each `[from, to]` replaced in turn. */
  const told = (...changes: (readonly [string, string])[]): Snapshot => {
    let text = TOLD;
    for (const [from, to] of changes) {
      expect(text).toContain(from);
      text = text.replace(from, to);
    }
    const now = of(text);
    expect(now.errors, text).toBe(false);
    return now;
  };
  /** What of the scenario `now` tells otherwise, each with what the text has for it. */
  const changed = (now: Snapshot, since = before): Record<string, string | undefined> =>
    Object.fromEntries(
      all.flatMap((check) =>
        holds(check, since, now)
          ? [[check.kind === 'scenario-changed' ? check.what : '', quoted(now, check, since)]]
          : [],
      ),
    );

  it('finds nothing where nothing changed, or another scenario did', () => {
    expect(changed(before)).toEqual({});
    expect(changed(told(['a -> c "hello"', 'a -> c "hello"\n    c -> a "hi"']))).toEqual({});
    // A comment and other blanks are not steps.
    expect(changed(told(['b -> c "look up"', '// why\n\n    b  ->  c   "look up"']))).toEqual({});
  });

  it('finds a message that is new: at the end, between others, in a frame, in a new one', () => {
    const last = told([
      '      b -> a "wait"\n    }',
      '      b -> a "wait"\n    }\n    b -> a "bye"',
    ]);
    expect(changed(last)).toEqual({ message: 'b -> a "bye"' });
    // Said word for word as one there is: one of the two is new.
    const twice = told(['a -> b "ask"', 'a -> b "ask"\n    a -> b "ask"']);
    expect(changed(twice)).toEqual({ message: 'a -> b "ask"' });
    expect(changed(told(['b -> a "wait"', 'b -> a "wait"\n      c -> a']))).toEqual({
      message: 'c -> a',
    });
    const framed = told(['c --> b', 'c --> b\n    alt "{ok}" { a -> c "x" } else "no" { }']);
    expect(changed(framed)).toEqual({ message: 'a -> c "x"', frame: 'alt "{ok}"' });
    // In a coregion too.
    expect(changed(told(['c --> b', 'c --> b\n    coregion over a { a -> c "x" }']))).toEqual({
      message: 'a -> c "x"',
    });
  });

  it('takes a message said otherwise, drawn otherwise or put on other lifelines for the one it was', () => {
    for (const to of ['a -> b "beg"', 'a -> b', 'a ->> b "ask"', 'a -> c "ask"', 'b -> a "ask"']) {
      expect(changed(told(['a -> b "ask"', to])), to).toEqual({});
    }
    // An element given another id is another end of each message on it.
    const session = dd.createSession(TOLD);
    expect(session.renameElement('c', 'sea').id).toBe('sea');
    expect(session.source).toContain('b -> sea "look up"');
    expect(changed(snap(session, 'main'))).toEqual({});
    session.dispose();
    // One deleted is not one more, and another in its place is.
    expect(changed(told(['    a -> b "ask"\n', '']))).toEqual({});
    expect(changed(told(['a -> b "ask"', 'c -> a "sorry"']))).toEqual({
      message: 'c -> a "sorry"',
    });
  });

  it('finds messages that happen the other way round, and quotes the one that comes later', () => {
    const swap = [
      ['a -> b "ask"', 'X'],
      ['b -> c "look up"', 'a -> b "ask"'],
      ['X', 'b -> c "look up"'],
    ] as const;
    const swapped = of(swap.reduce((text, [from, to]) => text.replace(from, to), TOLD));
    expect(changed(swapped)).toEqual({ order: 'a -> b "ask"' });
    // Back again it is the other.
    expect(changed(before, swapped)).toEqual({ order: 'b -> c "look up"' });
    // Into a frame below it, past nothing: the same order. Past the frame's message: another.
    const into = told(['    c --> b\n', ''], ['opt "late" {', 'opt "late" {\n      c --> b']);
    expect(changed(into)).toEqual({});
    const past = told(['    c --> b\n', ''], ['b -> a "wait"', 'b -> a "wait"\n      c --> b']);
    expect(changed(past)).toEqual({ order: 'c --> b' });
    // Two that differ in the arrow alone are two messages.
    const pair = of(TOLD.replace('c --> b', 'c --> b\n    c -> b'));
    const turned = of(TOLD.replace('c --> b', 'c -> b\n    c --> b'));
    expect(changed(turned, pair)).toEqual({ order: 'c --> b' });
    // A message deleted and one like it but for its words written elsewhere is no order.
    const other = told(['    a -> b "ask"\n', ''], ['c --> b', 'c --> b\n    a -> b "tell"']);
    expect(changed(other)).toEqual({});
  });

  it('finds a frame once it holds a step, and none that is only told otherwise', () => {
    const typed = (frame: string) => told(['c --> b', `c --> b\n    ${frame}`]);
    expect(changed(typed('opt "x" { }'))).toEqual({});
    expect(changed(typed('loop { b -> a "wait" }')).frame).toBe('loop');
    expect(changed(typed('opt "a \\" { b" { note "n" over a }'))).toEqual({
      frame: 'opt "a \\" { b"',
    });
    // What it is ends where the core says, not at the first brace of a comment.
    expect(changed(typed('opt "x" /* { */ { note "n" over a }'))).toEqual({ frame: 'opt "x"' });
    // One round steps there were, and one in another.
    expect(
      changed(
        told([
          '    b -> c "look up"\n    c --> b\n',
          '    loop "x" { b -> c "look up"\n c --> b }\n',
        ]),
      ),
    ).toEqual({ frame: 'loop "x"' });
    expect(changed(told(['b -> a "wait"', 'break { b -> a "wait" }']))).toEqual({
      frame: 'break',
    });
    for (const to of ['opt "soon" {', 'loop "late" {', 'opt {']) {
      expect(changed(told(['opt "late" {', to])), to).toEqual({});
    }
    // Two frames now, and the one there was has another step: the other is new.
    expect(
      changed(told(['opt "late" {', 'loop "x" { c -> a }\n    opt "late" {\n      c -> b'])).frame,
    ).toBe('loop "x"');
    // Another step in it, or a second section, makes it no other frame.
    expect(changed(told(['b -> a "wait"', 'b -> a "wait"\n      note "n" over a']))).toEqual({});
    // One that was there without a step, and has one now.
    const empty = told(['b -> a "wait"', '']);
    expect(changed(told(['b -> a "wait"', 'c -> a']), empty)).toEqual({
      frame: 'opt "late"',
      message: 'c -> a',
    });
  });

  it('finds nothing of a scenario that was not there, or is gone', () => {
    const without = told(
      [/ {2}s = scenario[\s\S]*?\n {2}\}\n/.exec(TOLD)![0], ''],
      ['view main of s {\n}\n', ''],
    );
    expect(changed(before, without)).toEqual({});
    expect(changed(without)).toEqual({});
  });

  it('says nowhere for a step that is gone again, and follows the one it found', () => {
    const story: Tutorial = {
      id: 'told',
      title: 'Told',
      about: 'A scenario',
      name: 'Told',
      document: TOLD,
      steps: all.map((check) => ({
        title: check.kind,
        task: 'Do it.',
        by: 'text',
        done: 'Done.',
        check,
        demo: { kind: 'show-view', view: 'main' },
        rings: [],
      })),
      finish: { title: 'Done', text: 'Done.' },
    };
    /** A run at step `index` that `now` made done, and where a later text has it. */
    const done = (index: number, now: Snapshot) => {
      const run = new TutorialRun(story, before, { index, now: before });
      expect(run.observe(now, 'typed')).toBe(true);
      return (later: Snapshot): string | undefined => {
        const at = run.where(later);
        return at && later.source.slice(at.from, at.to);
      };
    };
    const added = done(0, told(['c --> b', 'c --> b\n    b -> a "bye"']));
    expect(added(before)).toBeUndefined();
    expect(added(told(['c --> b', 'c --> b\n    b -> a "see you"']))).toBe('b -> a "see you"');
    // Another one before it: the mark stays on the one the step found.
    expect(added(told(['c --> b', 'c -> a\n    c --> b\n    b -> a "bye"']))).toBe('b -> a "bye"');
    const moved = done(
      1,
      told(['    c --> b\n', ''], ['b -> c "look up"', 'c --> b\n    b -> c "look up"']),
    );
    expect(moved(before)).toBeUndefined();
    // Moved up past another: it still comes after the ones it came before.
    const reply = ['    c --> b\n', ''] as const;
    expect(moved(told(reply, ['a -> b "ask"', 'c --> b\n    a -> b "ask"']))).toBe(
      'b -> c "look up"',
    );
    const framed = done(2, told(['c --> b', 'loop "x" { c --> b }']));
    expect(framed(before)).toBeUndefined();
    expect(framed(told(['c --> b', 'loop "y" { c --> b }']))).toBe('loop "y"');
    // A text with an error in the scenario: the model is the last one read, and the map this
    // text's own, so the place of a step is not known while they have not as many.
    const now = told(['c --> b', 'c --> b\n    b -> a "bye"']);
    const broken = now.source.replace('a -> b "ask"', 'a -> b "ask"\n    a -> c "new"\n    a -> ');
    expect(added({ ...now, source: broken, map: dd.parse(broken).sourceMap, errors: true })).toBe(
      undefined,
    );
  });
});

describe('TutorialRun', () => {
  it('waits, gets done by the fact, stays done, and moves on', () => {
    const run = new TutorialRun(tutorial, of(DOC));
    expect(run.index).toBe(0);
    expect(run.done).toBeUndefined();
    expect(run.observe(of(DOC.replace('"A"', '"Alpha"')), 'typed')).toBe(false);
    expect(run.observe(of(joined), 'drawn')).toBe(true);
    expect(run.done).toMatchObject({ how: 'drawn', written: 'a -> b' });
    // Undone after: the step stays done, and nothing is observed twice.
    expect(run.observe(of(DOC), 'typed')).toBe(false);
    expect(run.done?.how).toBe('drawn');
    run.advance(of(joined));
    expect(run.index).toBe(1);
    expect(run.done).toBeUndefined();
    expect(run.observe(of(joined, 'other'), 'drawn')).toBe(true);
    run.advance(of(joined, 'other'));
    expect(run.finished).toBe(true);
    expect(run.step).toBeUndefined();
    run.advance(of(joined, 'other'));
    expect(run.index).toBe(2);
  });

  it('does not read a text with an error', () => {
    const run = new TutorialRun(tutorial, of(DOC));
    const broken = of(joined.replace('process "A"', 'process "A'));
    expect(broken.errors).toBe(true);
    expect(run.observe(broken, 'typed')).toBe(false);
    expect(run.observe(of(joined), 'typed')).toBe(true);
    expect(run.done?.how).toBe('typed');
  });

  it('takes nothing for missing while the text has an error', () => {
    const inner: Tutorial = {
      ...tutorial,
      steps: [{ ...tutorial.steps[0]!, needs: { elements: ['a', 'b.c'] } }],
    };
    const run = new TutorialRun(inner, of(DOC));
    // A string left open while it is typed takes the brace after it: what `b` holds is not read.
    const typing = of(DOC.replace('process "B" {', 'process "B {'));
    expect(typing.errors).toBe(true);
    expect(typing.model.elements['b.c']).toBeUndefined();
    expect(run.missing({ ...typing, errors: false })).toEqual(['C']);
    expect(run.missing(typing)).toEqual([]);
    expect(run.putBack(typing)).toBeUndefined();
    expect(tutorialBar(run, typing, 'Alt')).toMatchObject({ state: 'waiting' });
  });

  it('starts a step entered with an error from the last text that could be read', () => {
    const [connect, look] = tutorial.steps;
    const turned: Tutorial = { ...tutorial, steps: [look!, connect!] };
    const broken = (text: string): Snapshot => of(text.replace('process "A"', 'process "A'));
    // The line was drawn during the step before, and Next pressed with a quote left open.
    const run = new TutorialRun(turned, of(DOC));
    expect(run.seen(of(joined))).toBe(false);
    run.advance(broken(joined));
    expect(run.index).toBe(1);
    // The line was there before the step: nobody drew or typed it for the step.
    expect(run.done).toMatchObject({ how: 'ahead', written: 'a -> b' });
    // Nobody knows any more how it was made: the bar only says that it is there.
    expect(marked(tutorialBar(run, of(joined), 'Alt').text)).toBe('Has `a -> b`.');

    // Next with a quote left open, and then the line typed: it is typed for the step, and
    // counts once the text can be read.
    const typed = new TutorialRun(turned, of(DOC));
    typed.advance(broken(DOC));
    expect(typed.done).toBeUndefined();
    expect(typed.seen(broken(joined))).toBe(false);
    expect(typed.observe(broken(joined), 'typed')).toBe(false);
    expect(typed.seen(of(joined))).toBe(false);
    expect(typed.observe(of(joined), 'typed')).toBe(true);
    expect(typed.done).toMatchObject({ how: 'typed', written: 'a -> b' });
    expect(marked(tutorialBar(typed, of(joined), 'Alt').text)).toBe('Typed `a -> b`.');
  });

  it('starts a step picked up in a text with an error at the first text that can be read', () => {
    const broken = of(joined.replace('process "A"', 'process "A'));
    // No text of this visit could be read yet: what the first one has was there before.
    const resumed = new TutorialRun(tutorial, of(DOC), { index: 0, now: broken });
    expect(resumed.done).toBeUndefined();
    expect(resumed.seen(broken)).toBe(false);
    expect(tutorialBar(resumed, broken, 'Alt')).toMatchObject({ state: 'waiting' });
    expect(resumed.seen(of(joined))).toBe(true);
    expect(resumed.done?.how).toBe('ahead');
    // The same when the run is only asked whether the step is done.
    const asked = new TutorialRun(tutorial, of(DOC), { index: 0, now: broken });
    expect(asked.observe(of(joined), 'drawn')).toBe(true);
    expect(asked.done?.how).toBe('ahead');
    // Without the result, the step waits from that text on.
    const waiting = new TutorialRun(tutorial, of(DOC), {
      index: 0,
      now: of(DOC.replace('process "A"', 'process "A')),
    });
    expect(waiting.seen(of(DOC))).toBe(false);
    expect(waiting.observe(of(joined), 'typed')).toBe(true);
    expect(waiting.done?.how).toBe('typed');
  });

  it('says where the text has what made the step done, while it has it', () => {
    const run = new TutorialRun(tutorial, of(DOC));
    expect(run.where(of(joined))).toBeUndefined();
    run.observe(of(joined), 'drawn');
    const at = (now: Snapshot): string | undefined => {
      const range = run.where(now);
      return range && now.source.slice(range.from, range.to);
    };
    expect(at(of(joined))).toBe('a -> b');
    // The text moved on: the line is found where it is now, and nowhere once it is gone.
    expect(at(of(joined.replace('"A"', '"Alpha"')))).toBe('a -> b');
    expect(at(of(DOC))).toBeUndefined();
  });

  it('follows a hint that was written again for the same box', () => {
    const pinning: Tutorial = {
      ...tutorial,
      steps: [{ ...tutorial.steps[0]!, needs: {}, check: { kind: 'hint-added' } }],
    };
    const pinned = (hint: string): Snapshot =>
      of(DOC.replace('view main {\n  include *\n', `view main {\n  include *\n${hint}`));
    const run = new TutorialRun(pinning, of(DOC));
    run.observe(pinned('  pin a at 10, 20\n'), 'drawn');
    const at = (now: Snapshot): string | undefined => {
      const range = run.where(now);
      return range && now.source.slice(range.from, range.to);
    };
    expect(at(pinned('  pin a at 10, 20\n'))).toBe('pin a at 10, 20');
    // Dragged again, the box has its pin written again; another box's pin is not it.
    expect(at(pinned('  pin b at 1, 2\n  pin a at 30, 40\n'))).toBe('pin a at 30, 40');
    expect(at(pinned('  pin b at 1, 2\n'))).toBeUndefined();
    expect(at(pinned('  pin ab at 1, 2\n'))).toBeUndefined();
    // The hint as it was written wins over one like it.
    expect(at(pinned('  pin a below b\n  pin a at 10, 20\n'))).toBe('pin a at 10, 20');
    // A hint that names several boxes is found only as it was written.
    const aligning = new TutorialRun(pinning, of(DOC));
    aligning.observe(pinned('  align a b vertically\n'), 'drawn');
    const other = pinned('  align a b horizontally\n');
    expect(aligning.where(other)).toBeUndefined();
  });

  it('says nowhere for the way a view flows once it flows as it did', () => {
    const turning: Tutorial = {
      ...tutorial,
      steps: [{ ...tutorial.steps[0]!, needs: {}, check: { kind: 'direction-changed' } }],
    };
    const flowing = (line: string): Snapshot =>
      of(DOC.replace('view main {\n  include *\n', `view main {\n  include *\n${line}`));
    const run = new TutorialRun(turning, of(DOC));
    expect(run.observe(flowing('  layout direction right\n'), 'typed')).toBe(true);
    expect(run.done).toEqual({ how: 'typed', written: 'layout direction right' });
    const at = (now: Snapshot): string | undefined => {
      const range = run.where(now);
      return range && now.source.slice(range.from, range.to);
    };
    // Turned again, the line is still what the step wrote; turned back, nothing is, nor in a
    // layout that no longer reads the direction.
    expect(at(flowing('  layout direction left\n'))).toBe('layout direction left');
    expect(at(flowing('  layout direction down\n'))).toBeUndefined();
    expect(at(flowing('  layout radial direction right\n'))).toBeUndefined();
    expect(at(of(DOC))).toBeUndefined();
    expect(at(of(DOC.replace('view main {\n  include *\n}\n\n', ''), 'other'))).toBeUndefined();
  });

  it('counts no turn from a view that read no direction, but one from the practice diagram', () => {
    const turning: Tutorial = {
      ...tutorial,
      steps: [{ ...tutorial.steps[0]!, needs: {}, check: { kind: 'direction-changed' } }],
    };
    const flowing = (line: string): Snapshot =>
      of(DOC.replace('view main {\n  include *\n', `view main {\n  include *\n${line}`));
    // Picked up after a reload in a view that names a direction its layout does not read.
    const radial = flowing('  layout radial direction right\n');
    const picked = (): TutorialRun => new TutorialRun(turning, of(DOC), { index: 0, now: radial });
    expect(picked().done).toBeUndefined();
    // The line deleted, the view is the practice diagram's again: nothing turned.
    const back = picked();
    expect(back.observe(of(DOC), 'typed')).toBe(false);
    expect(back.observe(flowing('  layout direction down\n'), 'typed')).toBe(false);
    expect(back.done).toBeUndefined();
    // A real turn is one against the practice diagram, in the words for a result that was there.
    const left = picked();
    expect(left.observe(flowing('  layout direction left\n'), 'typed')).toBe(true);
    expect(left.done).toEqual({ how: 'ahead', written: 'layout direction left' });
  });

  it('has Show me drop a box by its neighbours only for a line the step counts', () => {
    const nodes = {
      a: { x: 0, y: 0, width: 100, height: 40 },
      b: { x: 0, y: 100, width: 100, height: 40 },
    };
    const drawn = (): RenderedView => ({ nodes }) as unknown as RenderedView;
    const placing = (demo: Demo, check: Check): TutorialRun =>
      new TutorialRun(
        { ...tutorial, steps: [{ ...tutorial.steps[0]!, needs: {}, check, demo }] },
        of(DOC),
      );
    const past: Demo = { kind: 'place', view: 'main', element: 'a', past: 'b' };
    const order: LayoutHint = { kind: 'order', elements: ['b', 'a'] };
    const align: LayoutHint = { kind: 'align', elements: ['b', 'a'], axis: 'across' };
    const run = placing(past, { kind: 'hint-added', kinds: ['order'] });
    const asked: unknown[] = [];
    const action = run.demo(of(DOC), drawn, (view, element, box) => {
      asked.push([view, element, box]);
      return order;
    });
    expect(action).toMatchObject({ kind: 'drop', view: 'main', element: 'a', freeform: false });
    // The core is asked about the very drop Show me would make.
    expect(asked).toEqual([['main', 'a', (action as DemoAction & { kind: 'drop' }).box]]);
    // Another line than the step counts, or none: Show me leaves the text as it is.
    expect(run.demo(of(DOC), drawn, () => align)).toBeUndefined();
    expect(run.demo(of(DOC), drawn, () => undefined)).toBeUndefined();
    // A step that counts any hint takes whatever the drop writes.
    expect(placing(past, { kind: 'hint-added' }).demo(of(DOC), drawn, () => align)).toBeDefined();
    // A check that counts no hint is not done by a drop.
    const other = placing(past, { kind: 'relationship-added' });
    expect(other.demo(of(DOC), drawn, () => order)).toBeUndefined();
    // A plain drag writes a point, which nobody needs to ask the core about.
    const move: Demo = { kind: 'move', view: 'main', element: 'a', below: 'b' };
    const plain = placing(move, { kind: 'hint-added' });
    expect(
      plain.demo(of(DOC), drawn, () => {
        throw new Error('not asked');
      }),
    ).toMatchObject({ kind: 'drop', freeform: true });
  });

  it('keeps to the label that made the step done when another one changes after it', () => {
    const naming: Tutorial = {
      ...tutorial,
      steps: [{ ...tutorial.steps[0]!, needs: {}, check: { kind: 'label-changed' } }],
    };
    const run = new TutorialRun(naming, of(DOC));
    const beta = DOC.replace('"B"', '"Beta"');
    run.observe(of(beta), 'typed');
    const at = (text: string): string | undefined => {
      const now = of(text);
      const range = run.where(now);
      return range && now.source.slice(range.from, range.to);
    };
    expect(at(beta)).toBe('"Beta"');
    // `a` comes before `b`, and its new label is not what the step wrote.
    expect(at(beta.replace('"A"', '"Alpha"'))).toBe('"Beta"');
    expect(at(beta.replace('"Beta"', '"Better"'))).toBe('"Better"');
    // Called what it was again, the label is no longer the step's.
    expect(at(DOC.replace('"A"', '"Alpha"'))).toBeUndefined();
  });

  it('takes a step done ahead of the tutorial as done when it reaches it', () => {
    const run = new TutorialRun(tutorial, of(DOC));
    // The second step's view shows before the first step is done.
    run.advance(of(DOC, 'other'));
    expect(run.done).toMatchObject({ how: 'ahead', written: '' });
    // And a first step whose line is there already, in a tutorial opened on such a document.
    const skipped = new TutorialRun(tutorial, of(DOC));
    skipped.advance(of(DOC));
    expect(skipped.done).toBeUndefined();
  });

  it('says nowhere for what a view picks once it picks what it did', () => {
    const picking: Tutorial = {
      ...tutorial,
      steps: [{ ...tutorial.steps[0]!, check: { kind: 'selection-changed', view: 'main' } }],
    };
    const run = new TutorialRun(picking, of(DOC));
    const narrowed = of(DOC.replace('view main {\n  include *', 'view main {\n  include a'));
    expect(run.observe(narrowed, 'typed')).toBe(true);
    expect(run.done).toMatchObject({ how: 'typed', written: 'include a' });
    const range = run.where(narrowed);
    expect(range && narrowed.source.slice(range.from, range.to)).toBe('include a');
    // Undone: the step stays done, and the text no longer has what it wrote.
    expect(run.where(of(DOC))).toBeUndefined();
  });

  it('takes a view made before the step and chosen during it as there already', () => {
    // After a reload the view the person typed is in the text, and another view shows.
    const typed = DOC + INNER;
    const run = grows({ index: 0, now: of(typed) });
    expect(run.done).toBeUndefined();
    // The step started with the view there: choosing it now is what was left to do.
    expect(run.observe(of(typed, 'inner'), 'drawn')).toBe(true);
    expect(run.done).toEqual({ how: 'ahead', written: 'view inner of b' });
  });

  it('sets a step against what the steps before it add', () => {
    // The person wrote the view with `*` at once: the second step finds its result there.
    const own = `${DOC}\nview inner of b {\n  include *\n}\n`;
    const run = grows();
    expect(run.observe(of(own, 'inner'), 'typed')).toBe(true);
    run.advance(of(own, 'inner'));
    expect(run.done).toEqual({ how: 'ahead', written: 'include *' });
    // And under a name of their own, as Open inside writes one.
    const named = `${DOC}\nview b of b {\n  include *\n}\n`;
    const other = grows({ index: 1, now: of(named, 'b') });
    expect(other.done).toEqual({ how: 'ahead', written: 'include *' });
    // As the first step leaves it, the second waits.
    const waits = grows({ index: 1, now: of(DOC + INNER, 'inner') });
    expect(waits.done).toBeUndefined();
    expect(waits.observe(of(own, 'inner'), 'typed')).toBe(true);
    expect(waits.done).toEqual({ how: 'typed', written: 'include *' });
  });

  it('says nowhere for what a line says once it says what it did', () => {
    const step: Tutorial['steps'][number] = {
      ...tutorial.steps[0]!,
      check: { kind: 'line-changed', what: 'label' },
    };
    const run = new TutorialRun({ ...tutorial, steps: [step] }, of(WIRED));
    const said = of(WIRED.replace('"uses"', '"saves"'));
    expect(run.observe(said, 'drawn')).toBe(true);
    expect(run.done).toMatchObject({ how: 'drawn', written: 'a -> b "saves"' });
    const at = (now: Snapshot): string | undefined => {
      const range = run.where(now);
      return range && now.source.slice(range.from, range.to);
    };
    // Changed again, it is still another label; undone, the text has nothing of the step.
    expect(at(of(WIRED.replace('"uses"', '"asks"')))).toBe('a -> b "asks"');
    expect(at(of(WIRED))).toBeUndefined();
    expect(at(of(WIRED.replace('  a -> b "uses"\n', '')))).toBeUndefined();
    // Deleted, the label is not one the step wrote: a label deleted does not count for it.
    expect(at(of(WIRED.replace('a -> b "uses"', 'a -> b')))).toBeUndefined();
  });

  it('names a line that a step needs by the elements it joins, as they are called now', () => {
    const step: Tutorial['steps'][number] = {
      ...tutorial.steps[0]!,
      needs: { elements: ['a', 'b'], lines: [['a', 'b']] },
    };
    const run = new TutorialRun({ ...tutorial, steps: [step] }, of(WIRED));
    expect(run.missing(of(WIRED))).toEqual([]);
    const renamed = WIRED.replace('"B"', '"Billing"');
    for (const [what, to] of [
      ['deleted', ''],
      ['turned round', '  b -> a "uses"\n'],
      ['moved', '  a -> c "uses"\n'],
    ] as const) {
      const now = of(renamed.replace('  a -> b "uses"\n', to));
      expect(now.errors, what).toBe(false);
      expect(run.missing(now), what).toEqual(['the line from A to Billing']);
    }
    // A line given a name is the line still, and so is one that says something else.
    expect(run.missing(of(WIRED.replace('a -> b "uses"', 'calls = a ->> b')))).toEqual([]);
    // Without one of its elements only the element is named: its lines come back with it.
    const session = dd.createSession(WIRED);
    session.apply({ type: 'removeElement', id: 'b' });
    expect(run.missing(snap(session, 'main'))).toEqual(['B']);
    session.dispose();
  });

  it('names a view of an element that is missing by what the tutorial calls it', () => {
    // The first step was skipped: the view it makes was never there.
    const run = grows({ index: 1, now: of(DOC) });
    expect(run.missing(of(DOC))).toEqual(['inner']);
    // Any view of the element will do, whatever it is called.
    expect(run.missing(of(`${DOC}\nview parts of b {\n  include *\n}\n`))).toEqual([]);
    const back = run.putBack(of(DOC));
    expect(back?.operation).toMatchObject({
      type: 'batch',
      operations: [{ type: 'addView', view: { id: 'inner', scope: 'b', include: ['**'] } }],
    });
    const session = dd.createSession(DOC);
    session.apply(back!.operation);
    expect(session.state().diagnostics).toEqual([]);
    expect(session.source).toBe(DOC + INNER);
    expect(run.missing(snap(session, 'main'))).toEqual([]);
    session.dispose();
  });

  it('names what a step needs and the document lacks', () => {
    const run = new TutorialRun(tutorial, of(DOC));
    const without = of(DOC.replace('  a = process "A"\n', ''));
    expect(run.missing(of(DOC))).toEqual([]);
    expect(run.putBack(of(DOC))).toBeUndefined();
    expect(run.missing(without)).toEqual(['A']);
    run.advance(without);
    expect(run.missing(without)).toEqual([]);
    const noView = of(without.source.replace(/\nview other \{\n {2}include \*\n\}\n/, ''));
    expect(run.missing(noView)).toEqual(['other']);
  });
});

/** `text` after Put it back for a step that needs `needs`, in a tutorial that opened on `from`. */
function restored(
  needs: Tutorial['steps'][number]['needs'],
  from: string,
  text: string,
  view = 'main',
): { source: string; session: Session } {
  const session = dd.createSession(text);
  const back = putBack(needs, of(from).model, session.state().model);
  if (back) {
    session.apply(back.operation, back.show?.length ? { view, elements: back.show } : undefined);
  }
  return { source: session.source, session };
}

describe('putBack', () => {
  const LINKED = `model {
  a = process "A"
  b = process "B" {
    c = process "C"
    d = process "D"
    c -> d "feeds"
  }
  e = process "E"

  a -> b.c "starts"
  e -> a "asks"
}

view main {
  include a b e
}

view inside of b {
  include **
}
`;

  it('asks nothing when nothing the step needs is gone', () => {
    const model = of(LINKED).model;
    expect(putBack({ elements: ['a', 'b'], views: ['inside'] }, model, model)).toBeUndefined();
    expect(putBack(undefined, model, of(DOC).model)).toBeUndefined();
    // What the tutorial never had cannot be put back.
    expect(putBack({ elements: ['z'], views: ['z'] }, model, model)).toBeUndefined();
  });

  it('adds the one element that is gone and keeps what the person made of the rest', () => {
    const session = dd.createSession(LINKED);
    session.apply({ type: 'renameElement', id: 'e', name: 'Mine' });
    session.apply({ type: 'removeElement', id: 'a' });
    expect(session.state().model.elements.a).toBeUndefined();
    const { source, session: after } = restored({ elements: ['a', 'b'] }, LINKED, session.source);
    const { model, diagnostics } = after.state();
    expect(diagnostics).toEqual([]);
    expect(source).toContain('a = process "A"');
    // The person's own change is still there, which the practice diagram does not have.
    expect(model.elements.e?.name).toBe('Mine');
    // Its lines come back with it, and the view shown draws it again.
    expect(Object.keys(model.relationships).sort()).toEqual(
      Object.keys(of(LINKED).model.relationships).sort(),
    );
    expect(Object.keys(after.render('main').nodes)).toContain('a');
    session.dispose();
    after.dispose();
  });

  it('adds an element with what it held, and the view of it', () => {
    const session = dd.createSession(LINKED);
    session.apply({ type: 'removeElement', id: 'b' });
    const gone = session.state();
    expect(Object.keys(gone.model.elements).sort()).toEqual(['a', 'e']);
    const { session: after } = restored(
      { elements: ['b'], views: ['inside'] },
      LINKED,
      session.source,
    );
    const { model, diagnostics } = after.state();
    const origin = of(LINKED).model;
    expect(diagnostics).toEqual([]);
    expect(Object.keys(model.elements).sort()).toEqual(Object.keys(origin.elements).sort());
    expect(Object.keys(model.relationships).sort()).toEqual(
      Object.keys(origin.relationships).sort(),
    );
    expect(model.views.inside).toMatchObject({ scope: 'b' });
    expect(Object.keys(after.render('main').nodes)).toContain('b');
    session.dispose();
    after.dispose();
  });

  it('adds what held an element that is needed, and the element a needed view is of', () => {
    const session = dd.createSession(LINKED);
    session.apply({ type: 'removeElement', id: 'b' });
    if (session.state().model.views.inside) {
      session.apply({ type: 'removeView', id: 'inside' });
    }
    // Only `b.c` is needed: `b` comes back to hold it, and `b.d`, which nothing needs, does not.
    const inner = restored({ elements: ['b.c'] }, LINKED, session.source);
    expect(inner.session.state().diagnostics).toEqual([]);
    expect(Object.keys(inner.session.state().model.elements).sort()).toEqual([
      'a',
      'b',
      'b.c',
      'e',
    ]);
    // The line to `b.c` comes back; the one inside `b` has lost an end.
    expect(Object.keys(inner.session.state().model.relationships).sort()).toEqual([
      'a->b.c',
      'e->a',
    ]);
    // Only the view is needed: it is a view of `b`, which comes back with it.
    const view = restored({ views: ['inside'] }, LINKED, session.source);
    expect(view.session.state().diagnostics).toEqual([]);
    expect(view.session.state().model.views.inside).toMatchObject({ scope: 'b' });
    expect(view.session.state().model.elements['b.c']).toBeDefined();
    session.dispose();
    inner.session.dispose();
    view.session.dispose();
  });

  it('puts a view back without what names an element that is gone', () => {
    const HINTED = LINKED.replace('process "A"', 'process "A" tag "kept"')
      .replace('process "B"', 'process "B" tag "kept"')
      .replace(
        'view main {\n  include a b e\n}',
        `view main {
  include a b e
  exclude b.d
  pin e below a
  pin b right of a
  align a e
  align tag "kept" vertically
  pin tag "kept" e last
  note memo "About E" below e
  note keep "About A" below a
  memo -> a
  keep -> b
}`,
      );
    expect(of(HINTED).errors).toBe(false);
    const whole = of(HINTED).model.views.main!;
    expect(whole.hints).toHaveLength(5);
    expect(whole.decorations).toHaveLength(4);
    // The person deletes `e`, and then the view: it comes back for the diagram as it is.
    const session = dd.createSession(HINTED);
    session.apply({ type: 'removeElement', id: 'e' });
    session.apply({ type: 'removeView', id: 'main' });
    expect(session.state().diagnostics).toEqual([]);
    const { session: after } = restored({ views: ['main'] }, HINTED, session.source, 'inside');
    const { model, diagnostics } = after.state();
    expect(diagnostics).toEqual([]);
    expect(model.elements.e).toBeUndefined();
    const view = model.views.main!;
    expect(view.include).toEqual(['a', 'b']);
    expect(view.exclude).toEqual(['b.d']);
    // The hints and the notes that named `e` are left out, and the arrow from a note left out.
    expect(view.hints).toEqual([
      { kind: 'pin', element: 'b', placement: 'right-of', reference: 'a' },
      { kind: 'align', elements: ['tag:kept'], axis: 'vertical' },
    ]);
    expect(view.decorations?.map((d) => d.name ?? `${d.from?.id}->${d.to?.id}`)).toEqual([
      'keep',
      'keep->b',
    ]);
    // With nothing deleted but the view, it comes back whole.
    const all = dd.createSession(HINTED);
    all.apply({ type: 'removeView', id: 'main' });
    const again = restored({ views: ['main'] }, HINTED, all.source, 'inside');
    expect(again.session.state().diagnostics).toEqual([]);
    expect(again.session.state().model.views.main).toEqual(whole);
    session.dispose();
    after.dispose();
    all.dispose();
    again.session.dispose();
  });

  it('leaves out a line whose other end is still gone', () => {
    const session = dd.createSession(LINKED);
    session.apply({ type: 'removeElement', id: 'a' });
    session.apply({ type: 'removeElement', id: 'e' });
    // `a` is needed and `e` is not: `e -> a` stays out, `a -> b.c` comes back.
    const { session: after } = restored({ elements: ['a'] }, LINKED, session.source);
    expect(after.state().diagnostics).toEqual([]);
    expect(Object.keys(after.state().model.relationships).sort()).toEqual(['a->b.c', 'b.c->b.d']);
    session.dispose();
    after.dispose();
  });

  it('adds a line a step needs that is gone, as the practice diagram had it', () => {
    const needs = { elements: ['a', 'b'], lines: [['a', 'b']] } as const;
    expect(putBack(needs, of(WIRED).model, of(WIRED).model)).toBeUndefined();
    for (const [what, to, lines] of [
      ['deleted', '', ['a -> b "uses"', 'b -> c']],
      // Turned round, or moved, the line the person made stays beside the one that comes back.
      ['turned round', '  b -> a "serves"\n', ['a -> b "uses"', 'b -> a "serves"', 'b -> c']],
      ['moved', '  a -> c "uses"\n', ['a -> b "uses"', 'a -> c "uses"', 'b -> c']],
    ] as const) {
      const { source, session } = restored(needs, WIRED, WIRED.replace('  a -> b "uses"\n', to));
      expect(session.state().diagnostics, what).toEqual([]);
      const model = source.slice(0, source.indexOf('view main'));
      expect(
        model
          .match(/^ {2}\w+ -> \w+.*$/gm)
          ?.map((line) => line.trim())
          .sort(),
        what,
      ).toEqual(lines);
      session.dispose();
    }
  });

  it('adds a needed line once with the element it comes back with', () => {
    const session = dd.createSession(WIRED);
    session.apply({ type: 'removeElement', id: 'b' });
    expect(Object.keys(session.state().model.relationships)).toEqual([]);
    const needs = { elements: ['a', 'b'], lines: [['a', 'b']] } as const;
    const back = putBack(needs, of(WIRED).model, session.state().model);
    const added = (back?.operation.type === 'batch' ? back.operation.operations : []).flatMap(
      (op) => (op.type === 'addRelationship' ? [op.relationship.id] : []),
    );
    expect(added.sort()).toEqual(['a->b', 'b->c']);
    const { session: after } = restored(needs, WIRED, session.source);
    expect(after.state().diagnostics).toEqual([]);
    expect(Object.keys(after.state().model.relationships).sort()).toEqual(['a->b', 'b->c']);
    session.dispose();
    after.dispose();
  });

  it('leaves a needed line out while one of its elements is gone and not needed', () => {
    const session = dd.createSession(WIRED);
    session.apply({ type: 'removeElement', id: 'b' });
    // Only the line is needed: nothing can be put back, and the core is not asked for the line.
    expect(
      putBack({ lines: [['a', 'b']] }, of(WIRED).model, session.state().model),
    ).toBeUndefined();
    session.dispose();
  });
});

describe('putBack, for a scenario', () => {
  const back = (
    needs: Tutorial['steps'][number]['needs'],
    text: string,
  ): { readonly source: string; readonly messages: string[] } => {
    const { source, session } = restored(needs, TOLD, text);
    expect(session.state().diagnostics).toEqual([]);
    session.dispose();
    const body = / {2}s = scenario[\s\S]*?\n {2}\}\n/.exec(source)?.[0] ?? '';
    return { source, messages: body.split('\n').map((line) => line.trim()) };
  };
  const gone = (...lines: string[]): string =>
    lines.reduce((text, line) => {
      expect(text).toContain(`    ${line}\n`);
      return text.replace(`    ${line}\n`, '');
    }, TOLD);
  const looked = { scenario: 's', ends: ['b', 'c'] } as const;
  const replied = { scenario: 's', ends: ['c', 'b'] } as const;

  it('puts a message back after the one it came after, first when none is there', () => {
    const { messages } = back({ messages: [looked] }, gone('b -> c "look up"'));
    expect(messages.slice(1, 4)).toEqual(['a -> b "ask"', 'b -> c "look up"', 'c --> b']);
    const both = back({ messages: [looked, replied] }, gone('b -> c "look up"', 'c --> b'));
    expect(both.messages.slice(1, 4)).toEqual(['a -> b "ask"', 'b -> c "look up"', 'c --> b']);
    const first = back({ messages: [looked] }, gone('a -> b "ask"', 'b -> c "look up"'));
    expect(first.messages.slice(1, 3)).toEqual(['b -> c "look up"', 'c --> b']);
    // The one before it moved into a frame: after that frame.
    const framed = gone('a -> b "ask"', 'b -> c "look up"').replace(
      'c --> b',
      'loop { a -> b "ask" }\n    c --> b',
    );
    const after = back({ messages: [looked] }, framed).messages;
    expect(after.indexOf('b -> c "look up"')).toBe(after.indexOf('c --> b') - 1);
    // What the step does not name stays deleted.
    expect(both.messages).not.toContain('c --> a');
    expect(
      back({ messages: [looked] }, gone('b -> c "look up"', 'c --> b')).messages,
    ).not.toContain('c --> b');
  });

  it('asks nothing for a message that is there under other words', () => {
    const { model } = of(TOLD.replace('"look up"', '"search"'));
    expect(putBack({ messages: [looked] }, of(TOLD).model, model)).toBeUndefined();
    // Nor for one between others in another scenario, or of an element that stays gone.
    const { model: silent } = of(TOLD.replace('    a -> c "hello"\n', ''));
    const hello = { scenario: 's', ends: ['a', 'c'] } as const;
    expect(
      putBack({ messages: [hello], scenarios: ['t'] }, of(TOLD).model, silent),
    ).toBeUndefined();
    const session = dd.createSession(TOLD);
    session.apply({ type: 'removeElement', id: 'c' });
    expect(putBack({ messages: [looked] }, of(TOLD).model, session.state().model)).toBeUndefined();
    session.dispose();
    // Nor for a scenario the tutorial never had.
    expect(putBack({ scenarios: ['z'] }, of(TOLD).model, model)).toBeUndefined();
  });

  it('brings the messages of an element back with it', () => {
    const session = dd.createSession(TOLD);
    session.apply({ type: 'removeElement', id: 'c' });
    expect(session.source).not.toContain('look up');
    const { messages } = back({ elements: ['c'], scenarios: ['s'] }, session.source);
    expect(messages.slice(1, 4)).toEqual(['a -> b "ask"', 'b -> c "look up"', 'c --> b']);
    session.dispose();
  });

  it('brings a scenario back with its view, for those who are there', () => {
    const session = dd.createSession(TOLD);
    session.apply({ type: 'removeScenario', id: 's' });
    session.apply({ type: 'removeElement', id: 'c' });
    const { source, messages } = back({ views: ['main'] }, session.source);
    expect(messages).toContain('a -> b "ask"');
    expect(messages).toContain('b -> a "wait"');
    expect(messages).not.toContain('b -> c "look up"');
    expect(source).toContain('view main of s {');
    session.dispose();
  });

  it('names a message and a scenario that are missing, each once', () => {
    const step = {
      ...tutorial.steps[0]!,
      needs: {
        elements: ['b', 'c'],
        views: ['main'],
        scenarios: ['s'],
        messages: [looked, replied],
      },
    };
    const run = new TutorialRun({ ...tutorial, document: TOLD, steps: [step] }, of(TOLD));
    expect(run.missing(of(TOLD))).toEqual([]);
    expect(run.missing(of(gone('b -> c "look up"', 'c --> b')))).toEqual([
      'the message from B to C',
      'the message from C to B',
    ]);
    const session = dd.createSession(TOLD);
    // Another message may say what it said: it is named for what the diagram lacks.
    session.editStepsOnCanvas('s', { kind: 'reconnect', row: 1, end: 'target', to: 'a' });
    expect(session.source).toContain('b -> a "look up"');
    expect(run.missing(snap(session, 'main'))).toEqual(['the message from B to C']);
    session.apply({ type: 'removeScenario', id: 's' });
    expect(run.missing(snap(session, 'other'))).toEqual(['the scenario Talk']);
    session.apply({ type: 'removeElement', id: 'c' });
    expect(run.missing(snap(session, 'other'))).toEqual(['C', 'the scenario Talk']);
    session.dispose();
  });
});

describe('demoAction, for a scenario', () => {
  const show = (demo: Demo, session: Session): DemoAction | undefined => {
    const now = snap(session, 'other');
    return demoAction(demo, now, (id) => session.render(id), now.model);
  };

  it('moves a message below another, past a frame it finds on the way', () => {
    const session = dd.createSession(TOLD);
    const demo: Demo = {
      kind: 'move-message',
      view: 'main',
      message: { scenario: 's', ends: ['a', 'b'] },
      below: ['c', 'b'],
    };
    const action = show(demo, session);
    expect(action).toMatchObject({ kind: 'step-gesture', view: 'main', scenario: 's' });
    expect(perform(action!, session, 'other')).toBe('main');
    const order = (): string[] =>
      session.scenarioSteps('s').rows.map(({ text, depth }) => `${depth} ${text}`);
    expect(order()).toEqual([
      '0 b -> c "look up"',
      '0 c --> b',
      '0 a -> b "ask"',
      '0 opt "late"',
      '1 b -> a "wait"',
    ]);
    // Below it already.
    expect(show(demo, session)).toBeUndefined();
    // Into the frame that holds the other message; the lines count its braces.
    perform(show({ ...demo, below: ['b', 'a'] }, session)!, session, 'main');
    expect(order().slice(2)).toEqual(['0 opt "late"', '1 b -> a "wait"', '1 a -> b "ask"']);
    expect(show({ ...demo, below: ['a', 'c'] }, session)).toBeUndefined();
    expect(
      show({ ...demo, message: { scenario: 's', ends: ['c', 'a'] } }, session),
    ).toBeUndefined();
    expect(
      show({ ...demo, message: { scenario: 'z', ends: ['a', 'b'] } }, session),
    ).toBeUndefined();
    session.dispose();
  });

  it('adds steps at the end, those after a frame into it', () => {
    const session = dd.createSession(TOLD);
    const steps = ['loop "x"', 'a -> b "again"', 'b --> a'];
    const demo: Demo = { kind: 'add-steps', view: 'main', scenario: 's', steps };
    perform(show(demo, session)!, session, 'other');
    expect(session.source).toContain(
      '    loop "x" {\n      a -> b "again"\n      b --> a\n    }\n  }\n',
    );
    expect(show({ ...demo, view: 'gone' }, session)).toBeUndefined();
    expect(show({ ...demo, scenario: 'gone' }, session)).toBeUndefined();
    session.dispose();
  });
});

describe('tutorialBar', () => {
  it('shows the task, then what the step wrote, in the words for how it was done', () => {
    const run = new TutorialRun(tutorial, of(DOC));
    expect(tutorialBar(run, of(DOC), 'Option')).toEqual({
      kind: 'step',
      tutorial: 'Test',
      number: 1,
      count: 2,
      title: 'Connect',
      last: false,
      state: 'waiting',
      text: [
        { text: 'Join ', as: 'plain' },
        { text: 'A', as: 'strong' },
        { text: ' and ', as: 'plain' },
        { text: 'B', as: 'strong' },
        { text: '. Hold Option.', as: 'plain' },
      ],
      note: [
        { text: 'Or type ', as: 'plain' },
        { text: 'a -> b', as: 'code' },
      ],
    });
    const said = (how: 'typed' | 'drawn' | 'shown'): string => {
      const done = new TutorialRun(tutorial, of(DOC));
      done.observe(of(joined), how);
      const bar = tutorialBar(done, of(joined), 'Alt');
      expect(bar).toMatchObject({ state: 'done', note: [{ text: 'With Alt.', as: 'plain' }] });
      return marked(bar.text);
    };
    expect(said('typed')).toBe('Typed `a -> b`.');
    expect(said('drawn')).toBe('Drew `a -> b`.');
    expect(said('shown')).toBe('Shown `a -> b`.');
  });

  it('shows what the step wrote as one run of code, whatever marks it has', () => {
    const run = new TutorialRun(tutorial, of(DOC));
    const labelled = of(joined.replace('a -> b', 'a -> b "a `tick` and **stars**"'));
    expect(labelled.errors).toBe(false);
    run.observe(labelled, 'drawn');
    expect(tutorialBar(run, labelled, 'Alt').text).toEqual([
      { text: 'Drew ', as: 'plain' },
      { text: 'a -> b "a `tick` and **stars**"', as: 'code' },
      { text: '.', as: 'plain' },
    ]);
  });

  it('says what is missing, and finishes', () => {
    const run = new TutorialRun(tutorial, of(DOC));
    const without = of(DOC.replace('  a = process "A"\n', '').replace('    c = process "C"\n', ''));
    const bare = of('model {\n}\n\nview main {\n  include *\n}\n');
    const missing = tutorialBar(run, without, 'Alt');
    expect(missing).toMatchObject({ state: 'missing' });
    expect(marked(missing.text)).toBe('This step needs **A**, which the diagram does not have.');
    expect(missing.kind === 'step' && marked(missing.note)).toBe(
      '**Put it back** adds what is missing and keeps the rest of your diagram.',
    );
    expect(marked(tutorialBar(run, bare, 'Alt').text)).toBe(
      'This step needs **A** and **B**, which the diagram does not have.',
    );
    run.advance(of(DOC));
    expect(tutorialBar(run, of(DOC), 'Alt')).toMatchObject({ number: 2, last: true });
    run.advance(of(DOC));
    expect(tutorialBar(run, of(DOC), 'Alt')).toEqual({
      kind: 'finish',
      tutorial: 'Test',
      count: 2,
      title: 'Done',
      text: [{ text: 'All of it.', as: 'plain' }],
      starts: false,
    });
  });

  it('gives the finish the tutorial that follows, the page that goes deeper, and its kind', () => {
    const run = grows({ index: growing.steps.length, now: of(DOC) });
    expect(tutorialBar(run, of(DOC), 'Alt', tutorial)).toEqual({
      kind: 'finish',
      tutorial: 'Growing',
      count: 3,
      title: 'Grown',
      text: [{ text: 'All of it.', as: 'plain' }],
      next: { id: 'test', title: 'Test' },
      deeper: { label: 'What a view shows', page: 'what-a-view-shows' },
      starts: false,
    });
    // The last tutorial of the list leads on to none.
    expect(tutorialBar(run, of(DOC), 'Alt')).not.toHaveProperty('next');
    const first: Tutorial = { ...tutorial, finish: { ...tutorial.finish, starts: true } };
    const done = new TutorialRun(first, of(DOC), { index: 2, now: of(DOC) });
    expect(tutorialBar(done, of(DOC), 'Alt', growing)).toMatchObject({
      starts: true,
      next: { id: 'growing', title: 'Growing' },
    });
    expect(tutorialBar(done, of(DOC), 'Alt', growing)).not.toHaveProperty('deeper');
  });

  it('says that a view is missing in words true of one that was never made', () => {
    const run = grows({ index: 1, now: of(DOC) });
    expect(marked(tutorialBar(run, of(DOC), 'Alt').text)).toBe(
      'This step needs **inner**, which the diagram does not have.',
    );
  });
});

describe('demoAction', () => {
  const grown = of(grownText(growing)).model;
  const render = (): undefined => undefined;
  /** What Show me does in `now`, for a step that began in that document or in `start`. */
  const shown = (demo: Demo, now: Snapshot, start: Model = now.model): DemoAction | undefined =>
    demoAction(demo, now, render, start, grown);
  const [add, select, leave] = growing.steps.map((step) => step.demo) as [
    Tutorial['steps'][number]['demo'],
    Tutorial['steps'][number]['demo'],
    Tutorial['steps'][number]['demo'],
  ];

  it('adds the view a step makes as the tutorial declares it, and shows it', () => {
    const action = shown(add, of(DOC));
    expect(action).toMatchObject({
      kind: 'apply',
      view: 'inner',
      operation: { type: 'addView', view: { id: 'inner', scope: 'b', include: ['**'] } },
    });
    const session = dd.createSession(DOC);
    session.apply((action as DemoAction & { kind: 'apply' }).operation);
    expect(session.source).toBe(DOC + INNER);
    session.dispose();
  });

  it('shows a view of that element the person has already, under any name', () => {
    const theirs = of(`${DOC}\nview parts of b {\n  include *\n}\n`);
    expect(shown(add, theirs)).toEqual({ kind: 'show-view', view: 'parts' });
  });

  it('adds no view where the name is taken, what it is of is gone, or none is declared', () => {
    const taken = of(`${DOC}\nview inner {\n  include a\n}\n`);
    expect(shown(add, taken)).toBeUndefined();
    const gone = of(DOC.replace('  b = process "B" {\n    c = process "C"\n  }\n', ''));
    expect(gone.errors).toBe(false);
    expect(shown(add, gone)).toBeUndefined();
    expect(demoAction(add, of(DOC), render, of(DOC).model)).toBeUndefined();
    expect(shown({ kind: 'add-view', view: 'none' }, of(DOC))).toBeUndefined();
  });

  it('gives a view of an element its lists, by whatever name it has', () => {
    const theirs = of(`${DOC}\nview parts of b {\n  include **\n}\n`);
    expect(shown(select, theirs)).toEqual({
      kind: 'apply',
      view: 'parts',
      operation: { type: 'setSelectors', view: 'parts', include: ['*'], exclude: [] },
    });
    expect(shown(select, of(DOC))).toBeUndefined();
  });

  it('keeps what the person excluded, and takes the first view that picks otherwise', () => {
    const view = (name: string, lines: string): string => `\nview ${name} of b {\n${lines}\n}\n`;
    // The demo names no `exclude`, so theirs stays.
    const excluding = of(`${DOC}${view('parts', '  include **\n  exclude c')}`);
    expect(shown(select, excluding)).toEqual({
      kind: 'apply',
      view: 'parts',
      operation: { type: 'setSelectors', view: 'parts', include: ['*'], exclude: ['b.c'] },
    });
    // A demo that names one sets it.
    const emptied: Demo = { kind: 'select', view: { of: 'b' }, include: ['*'], exclude: [] };
    expect(shown(emptied, excluding)).toMatchObject({
      operation: { include: ['*'], exclude: [] },
    });
    // The first view picks this already: Show me changes the next one, or nothing.
    const two = of(`${DOC}${view('parts', '  include *')}${view('inner', '  include **')}`);
    expect(shown(select, two)).toMatchObject({ view: 'inner' });
    const done = of(`${DOC}${view('parts', '  include *')}`);
    expect(shown(select, done)).toBeUndefined();
  });

  it('changes a view the step began with, not one added since', () => {
    const view = (name: string): string => `view ${name} of b {\n  include **\n}\n`;
    const start = of(`${DOC}\n${view('inner')}`).model;
    // Typed above the others, the new view is the first in the document.
    const above = of(
      `${DOC.replace('view main {', `${view('parts')}\nview main {`)}\n${view('inner')}`,
    );
    expect(Object.keys(above.model.views)[0]).toBe('parts');
    expect(shown(select, above, start)).toMatchObject({ view: 'inner' });
    // The one view renamed is still the step's.
    const renamed = of(`${DOC}\n${view('named')}`);
    expect(shown(select, renamed, start)).toMatchObject({ view: 'named' });
    // Two new views in place of the old one: the check counts neither, so Show me changes none.
    const replaced = of(`${DOC}\n${view('one')}${view('two')}`);
    expect(shown(select, replaced, start)).toBeUndefined();
  });

  it('drops a box under another or past it, to be placed by its neighbours', () => {
    const nodes = {
      a: { x: 10, y: 20, width: 100, height: 40 },
      b: { x: 200, y: 50, width: 60, height: 30 },
    };
    const drawn = (view: string): RenderedView | undefined =>
      view === 'main' ? ({ nodes } as unknown as RenderedView) : undefined;
    const placed = (demo: Demo): DemoAction | undefined =>
      demoAction(demo, of(DOC), drawn, of(DOC).model);
    // Under the middle of `b`, as far below it as a plain Show me drop is.
    expect(placed({ kind: 'place', view: 'main', element: 'a', below: 'b' })).toEqual({
      kind: 'drop',
      view: 'main',
      element: 'a',
      box: { x: 180, y: 140, width: 100, height: 40 },
      freeform: false,
    });
    // Past `b`: the middle of `a` goes from (60, 40) through (230, 65) to (400, 90).
    expect(placed({ kind: 'place', view: 'main', element: 'a', past: 'b' })).toEqual({
      kind: 'drop',
      view: 'main',
      element: 'a',
      box: { x: 350, y: 70, width: 100, height: 40 },
      freeform: false,
    });
    // A box the view does not draw, or a view that is not laid out: nothing to drag.
    expect(placed({ kind: 'place', view: 'main', element: 'a', below: 'c' })).toBeUndefined();
    expect(placed({ kind: 'place', view: 'main', element: 'toString', past: 'b' })).toBeUndefined();
    expect(placed({ kind: 'place', view: 'other', element: 'a', past: 'b' })).toBeUndefined();
    // The plain drag still writes a point.
    expect(placed({ kind: 'move', view: 'main', element: 'a', below: 'b' })).toMatchObject({
      box: { x: 200, y: 140 },
      freeform: true,
    });
  });

  it('turns a view that reads a direction, to a way it does not flow yet', () => {
    const turn: Demo = { kind: 'turn', view: 'main', direction: 'right' };
    const flowing = (line: string): Snapshot =>
      of(DOC.replace('view main {\n  include *\n', `view main {\n  include *\n${line}`));
    const action = shown(turn, of(DOC));
    expect(action).toEqual({
      kind: 'apply',
      view: 'main',
      operation: {
        type: 'setLayout',
        view: 'main',
        layout: { algorithm: 'layered', direction: 'right' },
      },
    });
    // The core writes the line, and what the view's layout says besides stays.
    const session = dd.createSession(flowing('  layout tree direction down spacing 40\n').source);
    session.apply((shown(turn, snap(session, 'main')) as DemoAction & { kind: 'apply' }).operation);
    expect(session.source).toContain('  layout tree direction right spacing 40\n');
    session.dispose();
    // It flows that way already, its layout has no direction, or it is gone.
    expect(shown(turn, flowing('  layout direction right\n'))).toBeUndefined();
    expect(shown(turn, flowing('  layout radial\n'))).toBeUndefined();
    expect(shown({ ...turn, view: 'gone' }, of(DOC))).toBeUndefined();
  });

  it('takes an element out of a view while the document has both', () => {
    expect(shown(leave, of(DOC))).toEqual({
      kind: 'leave-out',
      view: 'main',
      element: 'a',
    });
    expect(shown(leave, of(DOC.replace('  a = process "A"\n', '')))).toBeUndefined();
    expect(
      shown(leave, of(DOC.replace('view main {\n  include *\n}\n\n', ''), 'other')),
    ).toBeUndefined();
  });

  it('labels a line, and has nothing to do where the label is there or the line is gone', () => {
    const demo: Demo = { kind: 'label-line', line: ['a', 'b'], label: 'saves' };
    expect(shown(demo, of(WIRED))).toEqual({
      kind: 'apply',
      operation: { type: 'setRelationshipLabel', id: 'a->b', label: 'saves' },
    });
    // Under the name it was given, too.
    expect(shown(demo, of(WIRED.replace('a -> b "uses"', 'calls = a -> b')))).toMatchObject({
      operation: { id: 'calls' },
    });
    expect(shown(demo, of(WIRED.replace('"uses"', '"saves"')))).toBeUndefined();
    expect(shown(demo, of(WIRED.replace('  a -> b "uses"\n', '')))).toBeUndefined();
    // A line the other way round is another line.
    expect(shown({ ...demo, line: ['b', 'a'] }, of(WIRED))).toBeUndefined();
  });

  it('writes a line with the arrow of a kind, and keeps what else the line says', () => {
    const demo: Demo = { kind: 'arrow', line: ['a', 'b'], as: 'async' };
    const action = shown(demo, of(WIRED));
    expect(action).toMatchObject({
      kind: 'apply',
      operation: { type: 'updateRelationship', relationship: { id: 'a->b', kind: 'async' } },
    });
    const session = dd.createSession(WIRED);
    session.apply((action as DemoAction & { kind: 'apply' }).operation);
    expect(session.source).toBe(WIRED.replace('a -> b "uses"', 'a ->> b "uses"'));
    session.dispose();
    // A line that points both ways still does.
    const both = shown(demo, of(WIRED.replace('a -> b', 'a <-> b')));
    expect(both).toMatchObject({ operation: { relationship: { bidirectional: true } } });
    expect(shown(demo, of(WIRED.replace('a -> b', 'a ->> b')))).toBeUndefined();
    expect(shown(demo, of(WIRED.replace('  a -> b "uses"\n', '')))).toBeUndefined();
  });

  it('gives a line a look beside the one it has, and has nothing to do where it is there', () => {
    const demo: Demo = { kind: 'style-line', line: ['a', 'b'], style: { dashed: '1' } };
    expect(shown(demo, of(WIRED))).toEqual({
      kind: 'style-line',
      id: 'a->b',
      style: { dashed: '1' },
    });
    const named = WIRED.replace('a -> b "uses"', 'uses = a -> b "uses"');
    const open = of(`style uses { endArrow open }\n\n${named}`);
    expect(open.errors).toBe(false);
    expect(shown(demo, open)).toEqual({
      kind: 'style-line',
      id: 'uses',
      style: { endArrow: 'open', dashed: '1' },
    });
    expect(shown(demo, of(`style uses { dashed true endArrow open }\n\n${named}`))).toBeUndefined();
    expect(shown(demo, of(WIRED.replace('  a -> b "uses"\n', '')))).toBeUndefined();
  });

  it('moves an end of a line onto an element the line can go to', () => {
    const demo: Demo = { kind: 'reconnect', line: ['a', 'b'], end: 'target', onto: 'c' };
    expect(shown(demo, of(WIRED))).toEqual({
      kind: 'reconnect',
      id: 'a->b',
      end: 'target',
      onto: 'c',
    });
    expect(shown({ ...demo, end: 'source' }, of(WIRED))).toMatchObject({ end: 'source' });
    // A line cannot loop back to the element its other end is on.
    expect(shown({ ...demo, onto: 'a' }, of(WIRED))).toBeUndefined();
    expect(shown({ ...demo, end: 'source', onto: 'b' }, of(WIRED))).toBeUndefined();
    // Nothing to move, or nowhere to move it to.
    expect(shown(demo, of(WIRED.replace('  a -> b "uses"\n', '')))).toBeUndefined();
    expect(
      shown(demo, of(WIRED.replace('  c = process "C"\n', '').replace('  b -> c\n', ''))),
    ).toBeUndefined();
  });

  it('gives a kind a look in a block of that kind, beside the keys its block has', () => {
    const demo: Demo = { kind: 'style-kind', of: 'database', style: { fill: 'teal' } };
    expect(shown(demo, of(STYLED))).toEqual({
      kind: 'apply',
      operation: {
        type: 'addStyleRule',
        rule: { target: 'elements', kind: 'database', style: { fill: 'teal' } },
      },
    });
    /** The document with `blocks` between its own block and the model. */
    const withBlocks = (blocks: string): Snapshot => {
      const now = of(STYLED.replace('\nmodel {', `\n${blocks}\n\nmodel {`));
      expect(now.errors, blocks).toBe(false);
      return now;
    };
    // Of several blocks of the kind the last, whose keys win: its other keys stay.
    const has = withBlocks('style database { fill navy }\nstyle database { stroke navy }');
    const action = shown(demo, has);
    expect(action).toEqual({
      kind: 'apply',
      operation: {
        type: 'updateStyleRule',
        index: 2,
        rule: { target: 'elements', kind: 'database', style: { stroke: 'navy', fill: 'teal' } },
      },
    });
    // What it writes is a look that the step's check counts.
    const session = dd.createSession(has.source);
    perform(action!, session, 'main');
    expect(session.source).toContain('style database { stroke navy fill teal }');
    expect(holds({ kind: 'kind-styled', of: 'database' }, has, snap(session, 'main'))).toBe(true);
    session.dispose();
    // Nothing to do where the kind has the look, in whichever block, or no element is of it.
    expect(shown(demo, withBlocks('style database { fill teal stroke navy }'))).toBeUndefined();
    expect(
      shown(demo, withBlocks('style database { fill teal }\nstyle database { stroke navy }')),
    ).toBeUndefined();
    expect(shown({ ...demo, of: 'queue' }, of(STYLED))).toBeUndefined();
    // A later block that says otherwise wins on the canvas, so there is something to do.
    expect(
      shown(demo, withBlocks('style database { fill teal }\nstyle database { fill navy }')),
    ).toMatchObject({
      operation: { type: 'updateStyleRule', index: 2, rule: { style: { fill: 'teal' } } },
    });
    // A block for the kind and a tag is not the kind's own.
    expect(shown(demo, withBlocks('style database tag "external" { fill teal }'))).toMatchObject({
      operation: { type: 'addStyleRule' },
    });
  });

  it('gives an element a tag after those it has', () => {
    const demo: Demo = { kind: 'tag', element: 'mail', tag: 'external' };
    const now = of(STYLED);
    expect(shown(demo, now)).toEqual({
      kind: 'apply',
      operation: {
        type: 'updateElement',
        element: { ...now.model.elements.mail!, tags: ['external'] },
      },
    });
    expect(shown({ ...demo, element: 'bank', tag: 'blue' }, now)).toMatchObject({
      operation: { element: { id: 'bank', tags: ['external', 'blue'] } },
    });
    // Nothing to do where the element has the tag, or is gone.
    expect(shown({ ...demo, element: 'bank' }, now)).toBeUndefined();
    expect(shown({ ...demo, element: 'gone' }, now)).toBeUndefined();
  });

  it('names a theme for the document, or for the view shown where it has one of its own', () => {
    const demo: Demo = { kind: 'theme', theme: 'sunset' };
    expect(shown(demo, of(STYLED))).toEqual({
      kind: 'apply',
      operation: { type: 'setTheme', theme: 'sunset' },
    });
    const own = of(
      STYLED.replace('view main {\n  include *', 'view main {\n  include *\n  theme dark'),
    );
    expect(own.model.views.main?.theme).toBe('dark');
    expect(shown(demo, own)).toEqual({
      kind: 'apply',
      operation: { type: 'setTheme', view: 'main', theme: 'sunset' },
    });
    // Another view is drawn with the document's, and so is the diagram with no view shown.
    for (const view of ['other', undefined]) {
      expect(shown(demo, { ...own, view }), view).toEqual({
        kind: 'apply',
        operation: { type: 'setTheme', theme: 'sunset' },
      });
    }
    // Nothing to do where the view is drawn with that theme already.
    expect(shown(demo, of(`theme sunset\n\n${STYLED}`))).toBeUndefined();
    expect(shown({ kind: 'theme', theme: 'dark' }, own)).toBeUndefined();
    expect(shown({ kind: 'theme', theme: 'default' }, of(STYLED))).toBeUndefined();
  });
});

describe('offerBar', () => {
  it('is a heading and a sentence at the Welcome diagram', () => {
    expect(offerBar(TOUR, 'welcome')).toEqual({
      kind: 'offer',
      tutorial: 'Take the tour',
      title: 'New to DiaDraw?',
      text: [
        {
          text: 'Learn it by doing: four steps, about two minutes, in a small practice diagram.',
          as: 'plain',
        },
      ],
      start: 'Start the tour',
    });
  });

  it.each(['link', 'file'] as const)(
    'is one line that opens with the heading for an arrival by a %s',
    (arrival) => {
      // No heading: the bar draws it as one line.
      expect(offerBar(TOUR, arrival)).toEqual({
        kind: 'offer',
        tutorial: 'Take the tour',
        text: [
          { text: 'New to DiaDraw?', as: 'strong' },
          { text: ' ', as: 'plain' },
          { text: TOUR.offer!.text[arrival], as: 'plain' },
        ],
        start: 'Take the tour',
      });
    },
  );

  it('counts the steps the tour has', () => {
    // The offer says how long the tour is: a step added or removed must change its words.
    const count = ['no', 'one', 'two', 'three', 'four', 'five', 'six'][TOUR.steps.length];
    expect(TOUR.offer?.text.welcome).toContain(`${count} steps`);
  });

  it('is none for a tutorial that is not offered', () => {
    const { offer: _, ...plain } = TOUR;
    expect(offerBar(plain, 'welcome')).toBeUndefined();
  });
});

describe('words', () => {
  it("splits a step's words into plain, strong and code runs", () => {
    expect(words('Drag **Payments** or type `a -> b`.')).toEqual([
      { text: 'Drag ', as: 'plain' },
      { text: 'Payments', as: 'strong' },
      { text: ' or type ', as: 'plain' },
      { text: 'a -> b', as: 'code' },
      { text: '.', as: 'plain' },
    ]);
    expect(words('')).toEqual([]);
    expect(words('a ` b ** c')).toEqual([{ text: 'a ` b ** c', as: 'plain' }]);
  });

  it('fills the keys it is given and leaves the others', () => {
    expect(filled('Hold {alt}: {written} {other}', { alt: 'Alt', written: 'x' })).toBe(
      'Hold Alt: x {other}',
    );
    // A key that is a name every object has is not one it was given.
    expect(filled('{constructor} {toString}', {})).toBe('{constructor} {toString}');
  });

  it('reads the marks before it fills the keys in', () => {
    expect(
      phrased('Hold **{alt}**, wrote `{written}`{end}', { alt: 'Alt', written: '`x`**', end: '' }),
    ).toEqual([
      { text: 'Hold ', as: 'plain' },
      { text: 'Alt', as: 'strong' },
      { text: ', wrote ', as: 'plain' },
      { text: '`x`**', as: 'code' },
    ]);
    expect(phrased('', {})).toEqual([]);
  });
});

describe('ringsOf', () => {
  /** The rings of a step that began in the document at `now`, or in `start`. */
  const ringed = (step: Tutorial['steps'][number], now: Snapshot, start: Model = now.model) =>
    ringsOf(step, now, start);

  it('finds a label in the text, boxes and handles on the canvas, and controls', () => {
    const now = of(DOC);
    const rings = ringed(tutorial.steps[0]!, now);
    expect(rings.text.map((r) => now.source.slice(r.from, r.to))).toEqual(['"A"']);
    expect(rings.canvas).toEqual([
      { id: 'a', handle: true },
      { id: 'b', handle: false },
    ]);
    expect(ringed(tutorial.steps[1]!, now).controls).toEqual(['views']);
    // What is gone gets no ring in the text.
    expect(ringed(tutorial.steps[0]!, of(DOC.replace('  a = process "A"\n', ''))).text).toEqual([]);
  });

  it('rings the lifelines and a message of a sequence diagram, and the last step in the text', () => {
    const steps = `s = scenario {
    alt "x" {
      a -> b "one"
    } else "y" {
      b -> a "two"
    }
    coregion over a {
      a -> b "three"
    }
    note "n" over a
    a -> c "four"
    opt { b -> c "five" }
  }`;
    const text = TOLD.replace(/s = scenario[\s\S]*?\n {2}\}/, steps);
    const now = of(text);
    expect(now.errors).toBe(false);
    const step = (ends: readonly [string, string]): Tutorial['steps'][number] => ({
      ...tutorial.steps[0]!,
      rings: [
        { kind: 'lifeline', element: 'a' },
        { kind: 'message', message: { scenario: 's', ends }, inView: 'main' },
        { kind: 'last-step', scenario: 's' },
      ],
    });
    const session = dd.createSession(text);
    const { rows } = session.scenarioSteps('s');
    session.dispose();
    for (const [ends, says] of [
      [['a', 'b'], 'a -> b "one"'],
      [['b', 'a'], 'b -> a "two"'],
      [['a', 'c'], 'a -> c "four"'],
      [['b', 'c'], 'b -> c "five"'],
    ] as const) {
      const rings = ringed(step(ends), now);
      const [lifeline, message] = rings.canvas;
      expect(lifeline).toEqual({ lifeline: 'a' });
      // The rows are those that the core counts, for the Steps panel and for the canvas.
      expect(rows[(message as { step: number }).step]?.text, says).toBe(says);
      expect(rings.text.map((r) => text.slice(r.from, r.to))).toEqual(['opt { b -> c "five" }']);
    }
    // The last step is the scenario's own, not one in a frame that is as far down in it.
    const long = TOLD.replace(
      'b -> a "wait"',
      'b -> a "wait"\n      b -> a\n      b -> c\n      c -> a',
    )
      .replace('    a -> b "ask"\n    b -> c "look up"\n    c --> b\n', '')
      .replace('c -> a\n    }\n', 'c -> a\n    }\n    a -> b "last"\n');
    const after = of(long);
    expect(after.errors).toBe(false);
    expect(ringed(step(['a', 'b']), after).text.map((r) => long.slice(r.from, r.to))).toEqual([
      'a -> b "last"',
    ]);
    // A message that is not there has no ring, nor has one while another view shows.
    expect(ringed(step(['c', 'a']), now).canvas).toHaveLength(1);
    expect(ringed(step(['a', 'b']), { ...now, view: 'other' }).canvas).toHaveLength(1);
    const none = of(TOLD.replace(/s = scenario[\s\S]*?\n {2}\}/, 's = scenario { }'));
    expect(ringed(step(['a', 'b']), none).text).toEqual([]);
  });

  it('rings the lines that say what a view picks, each once', () => {
    const now = of(`${DOC}\nview parts of b {\n  include c b\n  exclude a\n}\n`);
    const rings = ringed(growing.steps[1]!, now);
    expect(rings.text.map((r) => now.source.slice(r.from, r.to))).toEqual([
      'include c b',
      'exclude a',
    ]);
    // No view of the element, no line to ring.
    expect(ringed(growing.steps[1]!, of(DOC)).text).toEqual([]);
    // A view added since the step began is not the step's: the ring stays on the one it is.
    const inner = `view inner of b {\n  include **\n}\n`;
    const start = of(`${DOC}\n${inner}`).model;
    const beside = of(
      `${DOC.replace('view main {', 'view parts of b {\n  include c\n}\n\nview main {')}\n${inner}`,
    );
    expect(Object.keys(beside.model.views)[0]).toBe('parts');
    const quoted = (rings: { text: readonly { from: number; to: number }[] }, at: Snapshot) =>
      rings.text.map((r) => at.source.slice(r.from, r.to));
    expect(quoted(ringed(growing.steps[1]!, beside, start), beside)).toEqual(['include **']);
    // Where the step counts none (two new views for the one it began with), every view of
    // the element is ringed, so the step still points somewhere.
    const replaced = of(
      `${DOC}\nview one of b {\n  include c\n}\nview two of b {\n  include *\n}\n`,
    );
    expect(quoted(ringed(growing.steps[1]!, replaced, start), replaced)).toEqual([
      'include c',
      'include *',
    ]);
    // A ring that is not for one view shows before any view does.
    const unshown: Snapshot = {
      ...of(`${DOC}\nview parts of b {\n  include c\n}\n`),
      view: undefined,
    };
    expect(ringed(growing.steps[1]!, unshown).text).toHaveLength(1);
    expect(ringed(growing.steps[2]!, unshown)).toEqual({
      text: [],
      canvas: [],
      controls: ['views'],
    });
  });

  it('rings the layout line of a view, while it has one', () => {
    const step: Tutorial['steps'][number] = {
      ...tutorial.steps[0]!,
      rings: [{ kind: 'layout', view: 'main' }],
    };
    const now = of(
      DOC.replace(
        'view main {\n  include *\n',
        'view main {\n  include *\n  layout direction down\n',
      ),
    );
    const rings = ringed(step, now);
    expect(rings.text.map((r) => now.source.slice(r.from, r.to))).toEqual([
      'layout direction down',
    ]);
    expect(rings).toMatchObject({ canvas: [], controls: [] });
    // A view without the line, or a view that is gone, has nothing to ring.
    expect(ringed(step, of(DOC)).text).toEqual([]);
    expect(ringed({ ...step, rings: [{ kind: 'layout', view: 'gone' }] }, now).text).toEqual([]);
  });

  it('rings the head of the style block for a kind and a tag, and no block that only stands in its place', () => {
    const step = (ring: { of?: string; tag?: string }): Tutorial['steps'][number] => ({
      ...tutorial.steps[0]!,
      rings: [{ kind: 'style', ...ring }],
    });
    const heads = (ring: { of?: string; tag?: string }, now: Snapshot): string[] =>
      ringed(step(ring), now).text.map((r) => now.source.slice(r.from, r.to));
    const now = of(STYLED);
    expect(heads({ tag: 'external' }, now)).toEqual(['style tag "external"']);
    expect(ringed(step({ tag: 'external' }), now)).toMatchObject({ canvas: [], controls: [] });
    // Exactly this kind and this tag: no other block, and none where the text has none.
    expect(heads({ of: 'database' }, now)).toEqual([]);
    expect(heads({ of: 'system', tag: 'external' }, now)).toEqual([]);
    expect(heads({}, now)).toEqual([]);
    const more = of(
      STYLED.replace(
        '\nmodel {',
        '\nstyle database\n  tag   "external" { fill navy }\nstyle database { fill teal }\n\nmodel {',
      ),
    );
    expect(more.errors).toBe(false);
    expect(heads({ of: 'database' }, more)).toEqual(['style database']);
    // However the selector is spaced out in the text.
    expect(heads({ of: 'database', tag: 'external' }, more)).toEqual([
      'style database\n  tag   "external"',
    ]);
    // While the text has an error the model is the last one read and the map is the text's own.
    // A block being typed above the others stands where the model has the block for the tag.
    const typing = `style database {\n${STYLED}`;
    const broken: Snapshot = {
      ...now,
      source: typing,
      map: dd.parse(typing).sourceMap,
      errors: true,
    };
    expect(broken.map?.styles).toHaveLength(2);
    expect(heads({ tag: 'external' }, broken)).toEqual([]);
    // A block for the lines of a relationship kind is not the block of a kind of that name.
    const async = of(`style relationship async { dashed true }\n\n${STYLED}`);
    expect(async.model.styles?.[0]).toMatchObject({ target: 'relationships', kind: 'async' });
    expect(heads({ of: 'async' }, async)).toEqual([]);
    expect(heads({ tag: 'external' }, async)).toEqual(['style tag "external"']);
    // A block that an import brought is written in another file: the document's own is ringed.
    const [rule] = now.model.styles!;
    const none = { from: 0, to: 0 };
    const brought: Snapshot = {
      ...now,
      model: { ...now.model, styles: [{ ...rule!, importedFrom: '/a.draw' }, rule!] },
      map: {
        ...now.map!,
        styles: [{ decl: none, selector: none, body: none }, ...now.map!.styles!],
      },
    };
    expect(heads({ tag: 'external' }, brought)).toEqual(['style tag "external"']);
    expect(
      heads(
        { tag: 'external' },
        { ...brought, model: { ...brought.model, styles: [brought.model.styles![0]!] } },
      ),
    ).toEqual([]);
    // An error further down leaves the block in its place, and its ring on it.
    const below = STYLED.replace('mail = system "Mail"', 'mail = system "Mail" tag');
    const still: Snapshot = { ...now, source: below, map: dd.parse(below).sourceMap, errors: true };
    expect(dd.parse(below).diagnostics.some((d) => d.severity === 'error')).toBe(true);
    expect(heads({ tag: 'external' }, still)).toEqual(['style tag "external"']);
  });

  it('rings a line where the text declares it, or on the canvas, under the id it has now', () => {
    const step = (rings: Tutorial['steps'][number]['rings']): Tutorial['steps'][number] => ({
      ...tutorial.steps[0]!,
      rings,
    });
    const text = step([{ kind: 'line', line: ['a', 'b'], on: 'text' }]);
    const drawn = step([{ kind: 'line', line: ['a', 'b'], on: 'canvas' }]);
    const end = step([
      { kind: 'line', line: ['a', 'b'], on: 'canvas', end: 'target', inView: 'main' },
    ]);
    const now = of(WIRED);
    expect(ringed(text, now).text.map((r) => now.source.slice(r.from, r.to))).toEqual([
      'a -> b "uses"',
    ]);
    expect(ringed(text, now).canvas).toEqual([]);
    expect(ringed(drawn, now)).toEqual({ text: [], canvas: [{ line: 'a->b' }], controls: [] });
    expect(ringed(end, now).canvas).toEqual([{ line: 'a->b', end: 'target' }]);
    expect(ringed(end, { ...now, view: 'other' }).canvas).toEqual([]);
    // A line given a name is ringed under it.
    const named = of(WIRED.replace('a -> b "uses"', 'calls = a -> b "uses"'));
    expect(ringed(drawn, named).canvas).toEqual([{ line: 'calls' }]);
    expect(ringed(text, named).text.map((r) => named.source.slice(r.from, r.to))).toEqual([
      'calls = a -> b "uses"',
    ]);
    // A line that is gone, or goes the other way, has no ring.
    for (const gone of ['', '  b -> a "uses"\n']) {
      const without = of(WIRED.replace('  a -> b "uses"\n', gone));
      expect(ringed(text, without).text, gone).toEqual([]);
      expect(ringed(drawn, without).canvas, gone).toEqual([]);
    }
  });

  it("rings the view picker until the step's view shows, and a box only in that view", () => {
    const step = growing.steps[2]!;
    expect(ringed(step, of(DOC, 'other'))).toEqual({ text: [], canvas: [], controls: ['views'] });
    expect(ringed(step, of(DOC, 'main'))).toEqual({
      text: [],
      canvas: [{ id: 'a', handle: false }],
      controls: [],
    });
  });
});

/** Does `action` to `session` as the app does it, and gives the view then shown. */
function perform(
  action: DemoAction,
  session: Session,
  view: string | undefined,
): string | undefined {
  switch (action.kind) {
    case 'apply':
      session.apply(
        action.operation,
        view !== undefined && action.show?.length ? { view, elements: action.show } : undefined,
      );
      return action.view ?? view;
    case 'connect':
      session.connect(action.from, action.to);
      return view;
    case 'leave-out':
      session.removeFromView(action.view, { elements: [action.element], relationships: [] });
      return action.view;
    case 'drop':
      session.drop(action.view, action.element, action.box, action.freeform);
      return action.view;
    case 'show-view':
      return action.view;
    case 'style-line':
      styleLine(session, action.id, action.style);
      return view;
    case 'reconnect':
      session.reconnect(action.id, action.end, action.onto);
      return view;
    case 'add-steps':
      addSteps(session, action.scenario, action.steps);
      return action.view;
    case 'step-gesture':
      session.editStepsOnCanvas(action.scenario, action.gesture);
      return action.view;
  }
}

/**
 * Gives line `id` the look `style` of its own through what the app calls for the properties
 * panel and for Show me (`#updateRelationship` and `#perform` in app.ts): a line without a name
 * is named first, then the `style` block of that name is written.
 */
function styleLine(session: Session, id: string, style: Style): void {
  const asked = restyled(session.state().model, id, style);
  expect(asked, id).toBeDefined();
  writeRelationship(
    {
      model: () => session.state().model,
      lineName: (line) => session.lineName(line),
      apply: (operation) => session.apply(operation),
      update: (relationship, name) => session.updateRelationship(relationship, name).id,
      tell: (message) => expect.fail(message),
    },
    asked!.relationship,
    asked!.name,
  );
}

/** Adds `steps` to `scenario` as the app does for Show me: as one change of the text. */
function addSteps(session: Session, scenario: string, steps: readonly string[]): void {
  const { source } = session;
  const added = stepsAdded(dd, source, scenario, steps);
  expect(added).toBeDefined();
  const { from, to, insert } = added!;
  session.setSource(source.slice(0, from) + insert + source.slice(to));
}

/** The practice diagram of `played` with what its steps add, where they add something. */
const grownOf = (played: Tutorial): Snapshot | undefined =>
  played.adds === undefined ? undefined : of(grownText(played), undefined);

/** The ids of the views that `ref` names in `snapshot`. */
const named = (ref: ViewRef, snapshot: Snapshot): string[] =>
  Object.values(snapshot.model.views)
    .filter((view) => (typeof ref === 'string' ? view.id === ref : view.scope === ref.of))
    .map((view) => view.id);

describe('the tutorial Make it yours', () => {
  const select = { elements: ['mail'], relationships: [] };

  it('says nowhere for a look once the text no longer has what the step wrote', () => {
    const origin = of(LOOK.document);
    /** A run at step `index` of the practice diagram, done by the text `to` typed for `from`. */
    const done = (index: number, from: string, to: string): [TutorialRun, Snapshot] => {
      expect(LOOK.document).toContain(from);
      const run = new TutorialRun(LOOK, origin, { index, now: origin });
      const now = of(LOOK.document.replace(from, to));
      expect(run.observe(now, 'typed'), to).toBe(true);
      return [run, now];
    };
    const at = (run: TutorialRun, now: Snapshot): string | undefined => {
      expect(now.errors).toBe(false);
      const range = run.where(now);
      return range && now.source.slice(range.from, range.to);
    };
    const edited = (now: Snapshot, from: string, to: string): Snapshot => {
      expect(now.source).toContain(from);
      return of(now.source.replace(from, to));
    };
    // Another colour is still a look the kind was given. A block left without a key is not.
    const [kind, teal] = done(0, '\nmodel {', '\nstyle database { fill teal }\n\nmodel {');
    expect(at(kind, teal)).toBe('style database');
    expect(at(kind, edited(teal, 'fill teal', 'fill navy'))).toBe('style database');
    expect(at(kind, edited(teal, 'fill teal ', ''))).toBeUndefined();
    // Nor is a block with a colour half deleted, or with a key that is none in its place.
    const half = edited(teal, 'fill teal', 'fill tea');
    expect(half.warnings).toHaveLength(1);
    expect(kind.where(half)).toBeUndefined();
    expect(at(kind, edited(teal, 'fill teal', 'colr teal'))).toBeUndefined();
    expect(at(kind, origin)).toBeUndefined();
    // A kind that had a look, was given another and is then left without one: nothing is quoted.
    const navy = edited(origin, '\nmodel {', '\nstyle database { fill navy }\n\nmodel {');
    const again = new TutorialRun(LOOK, navy, { index: 0, now: navy });
    const recoloured = edited(navy, 'fill navy', 'fill teal');
    expect(again.observe(recoloured, 'typed')).toBe(true);
    expect(at(again, recoloured)).toBe('style database');
    expect(at(again, navy)).toBeUndefined();
    expect(at(again, edited(navy, 'fill navy ', ''))).toBeUndefined();
    // The element is quoted while it has the tag the step counted, and not for another.
    const [tag, tagged] = done(1, '"Mail"', '"Mail" tag "external"');
    expect(at(tag, tagged)).toBe('mail = system "Mail" tag "external"');
    expect(at(tag, edited(tagged, '"Mail" tag "external"', '"Post" tag "external"'))).toBe(
      'mail = system "Post" tag "external"',
    );
    expect(at(tag, edited(tagged, '"Mail" tag "external"', '"Mail" tag "blue"'))).toBeUndefined();
    expect(at(tag, origin)).toBeUndefined();
    // Another theme is still a theme picked. The default named is what the view was drawn with.
    const [theme, sunset] = done(2, 'style tag', 'theme sunset\n\nstyle tag');
    expect(at(theme, sunset)).toBe('theme sunset');
    expect(at(theme, edited(sunset, 'theme sunset', 'theme ocean'))).toBe('theme ocean');
    expect(at(theme, edited(sunset, 'theme sunset', 'theme default'))).toBeUndefined();
    expect(at(theme, edited(sunset, 'theme sunset', 'theme oceann'))).toBeUndefined();
    expect(at(theme, origin)).toBeUndefined();
  });

  it('is done by typing what each task says, and says what the text then has', () => {
    const session = dd.createSession(LOOK.document);
    const run = new TutorialRun(LOOK, snap(session, 'main'));
    /** The text with `to` where it has `from`, as typing it leaves the document. */
    const typed = (from: string, to: string): Snapshot => {
      expect(session.source).toContain(from);
      session.setSource(session.source.replace(from, to));
      return snap(session, 'main');
    };
    // What the words of each step say to type, where it goes, and what the bar then quotes.
    const steps: [code: string, from: string, to: string, written: string][] = [
      ['style database { fill teal }', '\nmodel {', '\n$&\n\nmodel {', 'style database'],
      ['tag "external"', '"Mail"', '"Mail" $&', 'mail = system "Mail" tag "external"'],
      ['theme sunset', 'style tag', '$&\n\nstyle tag', 'theme sunset'],
    ];
    expect(steps).toHaveLength(LOOK.steps.length);
    for (const [code, from, into, written] of steps) {
      const step = LOOK.steps[run.index]!;
      expect(step.task + (step.note ?? ''), code).toContain(`\`${code}\``);
      const to = into.replace('$&', code);
      const now = typed(from, to);
      expect(run.observe(now, 'typed'), to).toBe(true);
      expect(run.done, to).toEqual({ how: 'typed', written });
      run.advance(now);
    }
    expect(run.finished).toBe(true);
    expect(session.state().diagnostics).toEqual([]);
    session.dispose();
  });

  it('counts every swatch of the properties panel as a tag that gives a look', () => {
    const check = LOOK.steps[1]!.check;
    const origin = of(LOOK.document);
    const session = dd.createSession(LOOK.document);
    const swatches = session.styleSwatches('main', select).map((swatch) => swatch.tag);
    expect(swatches).toHaveLength(9);
    for (const swatch of swatches) {
      const clicked = dd.createSession(LOOK.document);
      clicked.setStyleTag('main', select, swatch);
      const now = snap(clicked, 'main');
      clicked.dispose();
      expect(now.model.elements.mail?.tags, swatch).toEqual([swatch]);
      expect(holds(check, origin, now), swatch).toBe(true);
    }
    // As a click on one gives the tag.
    const run = new TutorialRun(LOOK, snap(session, 'main'), {
      index: 1,
      now: snap(session, 'main'),
    });
    session.setStyleTag('main', select, 'teal');
    expect(run.observe(snap(session, 'main'), 'drawn')).toBe(true);
    expect(run.done).toEqual({ how: 'drawn', written: 'mail = system "Mail" tag "teal"' });
    session.dispose();
  });

  it('takes the Theme of the properties panel for a theme picked', () => {
    const session = dd.createSession(LOOK.document);
    const run = new TutorialRun(LOOK, snap(session, 'main'), {
      index: 2,
      now: snap(session, 'main'),
    });
    const pick = (theme: string): Snapshot => {
      const model = session.state().model;
      const operation = documentOperation(model, 'main', {
        ...documentFields(model, 'main'),
        theme,
      });
      expect(operation, theme).toBeDefined();
      session.apply(operation!);
      return snap(session, 'main');
    };
    expect(run.observe(pick('blueprint'), 'drawn')).toBe(true);
    expect(run.done).toEqual({ how: 'drawn', written: 'theme blueprint' });
    // The field cleared takes the statement away: the step stays done, with nothing to quote.
    const cleared = pick('');
    expect(cleared.source).not.toContain('theme');
    expect(run.where(cleared)).toBeUndefined();
    session.dispose();
  });

  it('has a theme, a kind and a tag in its Show me that its practice diagram can take', () => {
    const origin = of(LOOK.document);
    const demos = LOOK.steps.map((step) => step.demo);
    expect(demos.map((demo) => demo.kind)).toEqual(['style-kind', 'tag', 'theme']);
    for (const demo of demos) {
      const action = demoAction(demo, origin, () => undefined, origin.model);
      expect(action, demo.kind).toMatchObject({ kind: 'apply' });
    }
    // The block the first task points at is there to point at.
    expect(
      ringsOf(LOOK.steps[0]!, origin, origin.model).text.map((r) =>
        origin.source.slice(r.from, r.to),
      ),
    ).toEqual(['style tag "external"']);
  });
});

describe('the tutorials', () => {
  it('have ids, titles and one line each of their own, and the tour comes first', () => {
    expect(TUTORIALS[0]).toBe(TOUR);
    for (const key of ['id', 'title', 'about'] as const) {
      const values = TUTORIALS.map((t) => t[key]);
      expect(new Set(values).size, key).toBe(TUTORIALS.length);
      expect(
        values.every((value) => value.trim() !== ''),
        key,
      ).toBe(true);
    }
    // Only the tutorial a newcomer takes first leads on to a diagram of their own.
    expect(TUTORIALS.filter((t) => t.finish.starts)).toEqual([TOUR]);
  });

  it('need the elements of every line they need', () => {
    // A line is not named as missing while an element of it is: the element is, and the line
    // comes back with it. So a step that needs a line needs both of its elements.
    for (const step of TUTORIALS.flatMap((t) => t.steps)) {
      for (const ends of step.needs?.lines ?? []) {
        expect(step.needs?.elements, step.title).toEqual(expect.arrayContaining([...ends]));
      }
    }
  });

  it('need no line that their practice diagram names', () => {
    // Put it back adds a line under the id the practice diagram has for it. A line with a name
    // keeps it when the person moves an end, and the core takes no second line of that name.
    let lines = 0;
    for (const played of TUTORIALS) {
      const origin = of(grownText(played), undefined).model;
      for (const [from, to] of played.steps.flatMap((step) => step.needs?.lines ?? [])) {
        const line = Object.values(origin.relationships).find(
          (r) => r.source.element === from && r.target.element === to,
        );
        expect(line, `${played.id}: ${from} to ${to}`).toBeDefined();
        expect(isName(line!.id), `${played.id}: ${line!.id}`).toBe(false);
        lines++;
      }
    }
    expect(lines).toBeGreaterThan(0);
  });

  it('need messages between elements they need, each a step of the scenario itself', () => {
    // As a line is, a message is not named as missing while an element of it is. Put it back
    // puts a message among the scenario's own steps, and knows no place for one in a frame.
    let messages = 0;
    for (const played of TUTORIALS) {
      const { model } = of(grownText(played), undefined);
      for (const step of played.steps) {
        for (const { scenario, ends } of step.needs?.messages ?? []) {
          expect(step.needs?.elements, step.title).toEqual(expect.arrayContaining([...ends]));
          expect(step.needs?.scenarios, step.title).toContain(scenario);
          const steps = model.scenarios?.find(({ id }) => id === scenario)?.steps ?? [];
          const own = steps.filter(
            (it) => it.kind === 'message' && it.from === ends[0] && it.to === ends[1],
          );
          expect(own, step.title).toHaveLength(1);
          messages++;
        }
      }
    }
    expect(messages).toBeGreaterThan(0);
  });

  it('send the person who wants more to a page the guide has', () => {
    const pages = TUTORIALS.flatMap((t) => (t.finish.deeper ? [t.finish.deeper.page] : []));
    expect(pages).not.toEqual([]);
    for (const page of pages) {
      const file = new URL(`../../../../docs/guide/${page}.md`, import.meta.url);
      expect(existsSync(file), page).toBe(true);
    }
  });
});

describe.each([...TUTORIALS])('the tutorial $id', (played) => {
  it('opens on a practice diagram without problems', () => {
    // As it opens, and with what its steps add to it.
    for (const text of new Set([played.document, grownText(played)])) {
      const session = dd.createSession(text);
      expect(session.state().diagnostics).toEqual([]);
      session.dispose();
    }
    expect(played.steps.length).toBeGreaterThan(0);
  });

  it('is done step by step by its own Show me, and each step then says what it wrote', () => {
    const session = dd.createSession(played.document);
    let view = session.state().views[0]?.id;
    const run = new TutorialRun(played, snap(session, view), undefined, grownOf(played));
    for (const step of played.steps) {
      const before = snap(session, view);
      expect(run.step).toBe(step);
      expect(run.done, step.title).toBeUndefined();
      expect(run.missing(before), step.title).toEqual([]);
      expect(tutorialBar(run, before, 'Alt')).toMatchObject({
        state: 'waiting',
        title: step.title,
      });
      const action = run.demo(
        before,
        (id) => session.render(id),
        (id, element, box) => session.dropHint(id, element, box, false),
      );
      expect(action, step.title).toBeDefined();
      view = perform(action!, session, view);
      expect(run.observe(snap(session, view), 'shown'), step.title).toBe(true);
      // Show me did it now: nothing of it was there before the step.
      expect(run.done?.how, step.title).toBe('shown');
      const bar = tutorialBar(run, snap(session, view), 'Alt');
      expect(bar).toMatchObject({ state: 'done' });
      // Every `{…}` of the done words is filled in, with something.
      const said = bar.kind === 'step' ? marked(bar.text) + marked(bar.note) : '';
      expect(said, step.title).not.toMatch(/[{}]|``/);
      // Show me cannot type: a step done in the text has words for what Show me did instead.
      if (step.by === 'text') {
        expect(step.doneShown, step.title).toBeDefined();
      }
      run.advance(snap(session, view));
    }
    expect(run.finished).toBe(true);
    expect(session.state().diagnostics).toEqual([]);
    session.dispose();
  });

  it('gets every step done by its other way too, with words for it', () => {
    for (const step of played.steps) {
      const ways = [step.done, step.doneOther, step.doneShown, step.doneAhead];
      // No `{key}` is left unfilled. A brace of the language (`view … { include ** }`) is text.
      for (const done of ways.flatMap((words) => words ?? [])) {
        expect(filled(done, { alt: 'Alt', written: 'x' }), step.title).not.toMatch(/\{\w*\}/);
      }
      expect(filled(step.task + (step.note ?? ''), { alt: 'Alt' })).not.toMatch(/\{\w*\}/);
    }
  });

  it('puts back whatever a step needs, one thing deleted at a time', () => {
    const origin = of(played.document, undefined);
    // The diagram as the steps before leave it at most: all that any step needs.
    const whole = grownOf(played) ?? origin;
    const first = Object.keys(whole.model.views)[0]!;
    for (const step of played.steps) {
      const removals = [
        ...(step.needs?.elements ?? []).map((id) => ({ type: 'removeElement' as const, id })),
        ...(step.needs?.lines ?? [])
          .flatMap(([from, to]) =>
            Object.values(whole.model.relationships).filter(
              (line) => line.source.element === from && line.target.element === to,
            ),
          )
          .map(({ id }) => ({ type: 'removeRelationship' as const, id })),
        ...(step.needs?.views ?? [])
          .flatMap((ref) => named(ref, whole))
          .map((id) => ({ type: 'removeView' as const, id })),
        ...(step.needs?.scenarios ?? []).map((id) => ({ type: 'removeScenario' as const, id })),
        ...(step.needs?.messages ?? []).map(({ scenario, ends }) => {
          const has = whole.model.scenarios?.find(({ id }) => id === scenario);
          const steps = has?.steps.filter(
            (it) => !(it.kind === 'message' && it.from === ends[0] && it.to === ends[1]),
          );
          expect(steps, step.title).toHaveLength(has!.steps.length - 1);
          return {
            type: 'replaceScenario' as const,
            id: ends.join('->'),
            scenario: { ...has!, steps: steps! },
          };
        }),
      ];
      expect(removals.length, step.title).toBe(
        (step.needs?.elements?.length ?? 0) +
          (step.needs?.lines?.length ?? 0) +
          (step.needs?.views?.length ?? 0) +
          (step.needs?.scenarios?.length ?? 0) +
          (step.needs?.messages?.length ?? 0),
      );
      for (const removal of removals) {
        const what = `${step.title}: ${removal.id}`;
        const session = dd.createSession(whole.source);
        // The view shown is another than the one that goes.
        const shown =
          removal.type === 'removeView' && removal.id === first
            ? Object.keys(whole.model.views).find((id) => id !== first)!
            : first;
        session.apply(removal);
        expect(session.state().diagnostics, what).toEqual([]);
        const at = { index: played.steps.indexOf(step), now: snap(session, shown) };
        const run = new TutorialRun(played, origin, at, grownOf(played));
        if (removal.type === 'removeView' && whole.model.views[removal.id]?.scenario) {
          // A scenario that no `view` statement draws has a view all the same.
          expect(run.missing(snap(session, shown)), what).toEqual([]);
          expect(run.putBack(snap(session, shown)), what).toBeUndefined();
          session.dispose();
          continue;
        }
        expect(run.missing(snap(session, shown)), what).not.toEqual([]);
        const back = run.putBack(snap(session, shown));
        expect(back, what).toBeDefined();
        perform(back!, session, shown);
        expect(session.state().diagnostics, what).toEqual([]);
        expect(run.missing(snap(session, shown)), what).toEqual([]);
        // What comes back is drawn: the step can be done where the person is.
        if (removal.type === 'removeElement') {
          expect(Object.keys(session.render(shown).nodes), what).toContain(removal.id);
        }
        session.dispose();
      }
    }
  });

  it('puts a view back when an element it showed was deleted first', () => {
    const origin = of(played.document, undefined);
    const whole = grownOf(played) ?? origin;
    for (const step of played.steps) {
      const needed = step.needs?.elements ?? [];
      for (const view of (step.needs?.views ?? []).flatMap((ref) => named(ref, whole))) {
        const scope = whole.model.views[view]?.scope;
        // Every element the step can do without: not needed, not holding or held by what is.
        const spare = Object.keys(whole.model.elements).filter((id) =>
          [...needed, ...(scope === undefined ? [] : [scope])].every(
            (kept) => !kept.startsWith(`${id}.`) && !id.startsWith(`${kept}.`) && id !== kept,
          ),
        );
        for (const id of spare) {
          const what = `${step.title}: ${id}, then ${view}`;
          const session = dd.createSession(whole.source);
          session.apply({ type: 'removeElement', id });
          // A scenario's view goes with it: without the view alone, the scenario still has one.
          const scenario = whole.model.views[view]?.scenario;
          if (session.state().model.views[view]) {
            session.apply(
              scenario === undefined
                ? { type: 'removeView', id: view }
                : { type: 'removeScenario', id: scenario },
            );
          }
          const shown = Object.keys(session.state().model.views)[0];
          const at = { index: played.steps.indexOf(step), now: snap(session, shown) };
          const run = new TutorialRun(played, origin, at, grownOf(played));
          const story = whole.model.scenarios?.find((it) => it.id === scenario);
          expect(run.missing(snap(session, shown)), what).toEqual([
            story ? `the scenario ${story.name}` : view,
          ]);
          perform(run.putBack(snap(session, shown))!, session, shown);
          expect(session.state().diagnostics, what).toEqual([]);
          expect(run.missing(snap(session, shown)), what).toEqual([]);
          // What the person deleted stays deleted.
          expect(session.state().model.elements[id], what).toBeUndefined();
          session.dispose();
        }
      }
    }
  });
});

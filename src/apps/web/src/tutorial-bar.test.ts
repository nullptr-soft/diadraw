// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import { TutorialBarElement } from './tutorial-bar';
import { type TutorialBar, words } from './tutorials';

const step = (over: Partial<TutorialBar & { kind: 'step' }> = {}): TutorialBar => ({
  kind: 'step',
  tutorial: 'Take the tour',
  number: 2,
  count: 4,
  title: 'Draw it',
  text: words('Drag its handle onto **Payments**.'),
  note: words('Or type it: `shop -> payments`'),
  state: 'waiting',
  last: false,
  ...over,
});

/** The finish of the tutorial a newcomer takes first, with the tutorial that follows it. */
const FINISH: TutorialBar = {
  kind: 'finish',
  tutorial: 'Take the tour',
  count: 4,
  title: 'That is DiaDraw',
  text: words('Text and canvas edit one model.'),
  next: { id: 'views', title: 'One model, many views' },
  starts: true,
};

/** The finish of a tutorial about one feature. */
const finish = (over: Partial<TutorialBar & { kind: 'finish' }> = {}): TutorialBar => ({
  kind: 'finish',
  tutorial: 'One model, many views',
  count: 3,
  title: 'That is how views work',
  text: words('A view picks what to draw.'),
  next: { id: 'layout', title: 'Steer the layout' },
  deeper: { label: 'What a view shows', page: 'what-a-view-shows' },
  starts: false,
  ...over,
});

/** The finish's links as `[words, action, value]`, in order. */
const links = (el: Element) =>
  [...el.querySelectorAll<HTMLButtonElement>('.tutorial-link')].map((b) => [
    b.textContent?.trim(),
    b.dataset.action,
    b.dataset.value,
  ]);

const offer = (over: Partial<TutorialBar & { kind: 'offer' }> = {}): TutorialBar => ({
  kind: 'offer',
  tutorial: 'Take the tour',
  title: 'New to DiaDraw?',
  text: words('Learn it by doing.'),
  start: 'Start the tour',
  ...over,
});

/** The offer as one line: it has no heading. */
const LINE: TutorialBar = {
  kind: 'offer',
  tutorial: 'Take the tour',
  text: [{ text: 'New to DiaDraw?', as: 'strong' }, ...words(' This is your own copy.')],
  start: 'Take the tour',
};

async function shown(bar: TutorialBar | undefined): Promise<TutorialBarElement> {
  const el = new TutorialBarElement();
  el.bar = bar;
  document.body.append(el);
  await el.updateComplete;
  return el;
}

/** The bar's buttons as `id action value`, in order. */
const buttons = (el: Element): string[] =>
  [...el.querySelectorAll<HTMLButtonElement>('.tutorial-actions button')].map((b) =>
    [b.id, b.dataset.action, b.dataset.value].filter((part) => part !== undefined).join(' '),
  );

describe('<dd-tutorial>', () => {
  afterEach(() => document.body.replaceChildren());

  it('is hidden while no tutorial runs', async () => {
    const el = await shown(undefined);
    expect(el.hidden).toBe(true);
    expect(el.childElementCount).toBe(0);
    el.bar = step();
    await el.updateComplete;
    expect(el.hidden).toBe(false);
  });

  it('says a waiting step and offers to show it or skip it', async () => {
    const el = await shown(step());
    expect(el.querySelector('.tutorial-bar')?.id).toBe('tutorial');
    expect(el.querySelector('.tutorial-bar')?.getAttribute('aria-label')).toBe('Take the tour');
    expect(el.querySelector('.tutorial-progress span')?.textContent).toBe('Step 2 of 4');
    expect(el.querySelector('.tutorial-title')?.textContent?.trim()).toBe('Draw it');
    expect(el.querySelector('.tutorial-check')).toBeNull();
    expect(el.querySelector('.tutorial-text strong')?.textContent).toBe('Payments');
    expect(el.querySelector('.tutorial-note code')?.textContent).toBe('shop -> payments');
    expect(el.querySelectorAll('.tutorial-dots .on')).toHaveLength(1);
    expect(buttons(el)).toEqual([
      'tutorial.show tutorial show',
      'tutorial.skip tutorial skip',
      'tutorial.close tutorial close',
    ]);
  });

  it('ticks a done step and offers the next, or the finish after the last', async () => {
    const el = await shown(step({ state: 'done', note: [] }));
    expect(el.querySelector('.tutorial-check')).not.toBeNull();
    expect(el.querySelector('.tutorial-note')).toBeNull();
    expect(el.querySelectorAll('.tutorial-dots .on')).toHaveLength(2);
    expect(buttons(el)).toEqual(['tutorial.next tutorial next', 'tutorial.close tutorial close']);
    expect(el.querySelector('.tutorial-actions button')?.textContent?.trim()).toBe('Next');
    el.bar = step({ state: 'done', number: 4, last: true });
    await el.updateComplete;
    expect(el.querySelector('.tutorial-actions button')?.textContent?.trim()).toBe('Finish');
  });

  it('offers to put back what a step needs', async () => {
    const el = await shown(step({ state: 'missing', note: [] }));
    expect(buttons(el)).toEqual([
      'tutorial.restore tutorial restore',
      'tutorial.skip tutorial skip',
      'tutorial.close tutorial close',
    ]);
  });

  it('ends the first tutorial with three ways on and the links to go further', async () => {
    const el = await shown(FINISH);
    expect(el.querySelector('.tutorial-progress span')?.textContent).toBe('Done');
    expect(el.querySelectorAll('.tutorial-dots .on')).toHaveLength(4);
    expect(buttons(el)).toEqual([
      'tutorial.close tutorial close',
      'tutorial.examples tutorial-examples',
      'tutorial.import tutorial-import',
      // The close button does what Keep drawing does, so it has no id of its own here.
      ' tutorial close',
    ]);
    // The next tutorial is a link here: the choices are the ways to a diagram of one's own.
    expect(links(el)).toEqual([
      ['One model, many views', 'take-tutorial', 'views'],
      ['Mouse and keyboard', 'help', undefined],
      ['Tell us', 'send-feedback', undefined],
    ]);
    expect(el.querySelector('.tutorial-note')?.textContent?.replace(/\s+/g, ' ').trim()).toBe(
      'Next tutorial: One model, many views · Mouse and keyboard · Was this useful? Tell us',
    );
  });

  it('ends a tutorial about one feature with the next one and the page that goes deeper', async () => {
    const el = await shown(finish());
    expect(el.querySelectorAll('.tutorial-dots .on')).toHaveLength(3);
    expect(buttons(el)).toEqual([
      'tutorial.next-tutorial take-tutorial layout',
      'tutorial.close tutorial close',
      ' tutorial close',
    ]);
    const next = el.querySelector('[data-action="take-tutorial"]');
    expect(next?.querySelector('strong')?.textContent).toBe('Next tutorial');
    expect(next?.querySelector('small')?.textContent).toBe('Steer the layout');
    expect(links(el)).toEqual([
      ['What a view shows', 'help-page', 'guide/what-a-view-shows'],
      ['Tell us', 'send-feedback', undefined],
    ]);
    expect(el.querySelector('.tutorial-note')?.textContent?.replace(/\s+/g, ' ').trim()).toBe(
      'Go deeper: What a view shows · Was this useful? Tell us',
    );
  });

  it('ends the last tutorial with one way on, and one without a page with feedback alone', async () => {
    const { next: _, deeper: __, ...last } = finish() as TutorialBar & { kind: 'finish' };
    const el = await shown(last);
    expect(buttons(el)).toEqual(['tutorial.close tutorial close', ' tutorial close']);
    expect(links(el)).toEqual([['Tell us', 'send-feedback', undefined]]);
    expect(el.querySelector('.tutorial-note')?.textContent?.replace(/\s+/g, ' ').trim()).toBe(
      'Was this useful? Tell us',
    );
  });

  it('offers the tour to a newcomer with a heading, a sentence and two answers', async () => {
    const el = await shown(offer());
    const bar = el.querySelector('.tutorial-bar')!;
    expect(bar.id).toBe('tutorial');
    expect(bar.getAttribute('aria-label')).toBe('Take the tour');
    expect(bar.classList.contains('offer')).toBe(true);
    expect(bar.classList.contains('brief')).toBe(false);
    expect(el.querySelector('.tutorial-progress')).toBeNull();
    expect(el.querySelector('.tutorial-title')?.textContent?.trim()).toBe('New to DiaDraw?');
    expect(el.querySelector('.tutorial-text')?.textContent).toBe('Learn it by doing.');
    expect(buttons(el)).toEqual([
      'tutorial.start tutorial start',
      'tutorial.later tutorial later',
      'tutorial.close tutorial close',
    ]);
    expect(el.querySelector('[data-value="start"]')?.textContent?.trim()).toBe('Start the tour');
    expect(el.querySelector('[data-value="close"]')?.getAttribute('aria-label')).toBe(
      'Close the offer',
    );
  });

  it('offers it in one line beside a diagram the person arrived with', async () => {
    const el = await shown(LINE);
    expect(el.querySelector('.tutorial-bar')?.classList.contains('brief')).toBe(true);
    expect(el.querySelector('.tutorial-title')).toBeNull();
    expect(el.querySelector('.tutorial-text strong')?.textContent).toBe('New to DiaDraw?');
    expect(el.querySelector('.tutorial-text')?.textContent).toBe(
      'New to DiaDraw? This is your own copy.',
    );
    expect(buttons(el)).toEqual(['tutorial.start tutorial start', 'tutorial.close tutorial close']);
    expect(el.querySelector('[data-value="start"]')?.textContent?.trim()).toBe('Take the tour');
  });

  it('keeps the focus in the bar when the offer gives way to the first step', async () => {
    const el = await shown(offer());
    el.querySelector<HTMLButtonElement>('[data-value="start"]')!.focus();
    el.bar = step({ number: 1 });
    await el.updateComplete;
    expect((document.activeElement as HTMLElement).dataset.value).toBe('show');
  });

  it('writes a step’s words as text, never as markup', async () => {
    const el = await shown(
      step({
        text: [
          { text: 'You wrote ', as: 'plain' },
          { text: '<img src=x onerror=alert(1)>', as: 'code' },
          { text: ' <b>here</b>.', as: 'plain' },
        ],
      }),
    );
    expect(el.querySelector('.tutorial-text b')).toBeNull();
    expect(el.querySelector('.tutorial-text img')).toBeNull();
    expect(el.querySelector('.tutorial-text code')?.textContent).toBe(
      '<img src=x onerror=alert(1)>',
    );
  });

  it('keeps the focus in the bar when the button that had it goes, and takes it from nowhere else', async () => {
    const el = await shown(step());
    const outside = document.createElement('button');
    document.body.append(outside);
    outside.focus();
    el.bar = step({ state: 'done' });
    await el.updateComplete;
    expect(document.activeElement).toBe(outside);

    el.bar = step();
    await el.updateComplete;
    el.querySelector<HTMLButtonElement>('[data-value="show"]')!.focus();
    el.bar = step({ state: 'done' });
    await el.updateComplete;
    expect((document.activeElement as HTMLElement).dataset.value).toBe('next');
  });

  it('says whether the focus is in it, for the app to move it on when the bar goes', async () => {
    const el = await shown(step());
    const outside = document.createElement('button');
    document.body.append(outside);
    outside.focus();
    expect(el.focused).toBe(false);
    el.querySelector<HTMLButtonElement>('[data-value="close"]')!.focus();
    expect(el.focused).toBe(true);
  });
});

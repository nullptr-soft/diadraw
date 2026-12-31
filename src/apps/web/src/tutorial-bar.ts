import { html, nothing } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { TUTORIAL_ID, tutorialId } from './automation-ids';
import { LightElement } from './lit-field';
import { i } from './menu-bar';
import type { TutorialBar, Words } from './tutorials';

// The bar a tutorial speaks through, along the bottom of the window under both panes
// (docs/design/onboarding.md): the step the person is on and what to do, and once the document
// shows the result, what that did. Before a tutorial is taken, the same bar offers the tour to a
// newcomer. The app lays itself out above it, so it covers nothing.

/** A step's words, run by run: plain, strong or code. */
const said = (runs: readonly Words[]) =>
  runs.map((run) =>
    run.as === 'code'
      ? html`<code>${run.text}</code>`
      : run.as === 'strong'
        ? html`<strong>${run.text}</strong>`
        : run.text,
  );

/**
 * A button of a step or of the offer: it runs `<dd-app>`'s `tutorial` command with its name (see
 * `TutorialButton`). The way on is `primary`, an offer of help is `quiet` and a way past is
 * `plain`.
 */
const button = (name: string, label: string, look: 'primary' | 'quiet' | 'plain') =>
  html`<button
    type="button"
    class="tool ${look}"
    data-action="tutorial"
    data-value=${name}
    id=${tutorialId(name)}
  >
    ${label}
  </button>`;

/** One of the finish's ways on: what it is called and, smaller, what it leads to. */
const choice = (name: string, action: string, label: string, about: string, value?: string) =>
  html`<button
    type="button"
    class="tutorial-choice"
    data-action=${action}
    data-value=${value ?? nothing}
    id=${tutorialId(name)}
  >
    <strong>${label}</strong><small>${about}</small>
  </button>`;

/** A link in the finish's last line: it runs one of the app's commands. */
const link = (action: string, label: string, value?: string) =>
  html`<button
    type="button"
    class="tutorial-link"
    data-action=${action}
    data-value=${value ?? nothing}
  >
    ${label}
  </button>`;

/** The button that closes the bar, named for what it closes. */
const close = (label: string, id: string | typeof nothing) =>
  html`<button
    type="button"
    class="tool icon-only"
    data-action="tutorial"
    data-value="close"
    id=${id}
    title=${label}
    aria-label=${label}
  >
    ${i('close')}
  </button>`;

/**
 * `<dd-tutorial>`: the tutorial's bar. `bar` is what it shows; with none it is hidden. Its buttons
 * are commands of `<dd-app>`, which it sits in.
 */
export class TutorialBarElement extends LightElement {
  static override properties: PropertyDeclarations = { bar: { attribute: false } };

  /** What the bar shows; undefined while no tutorial runs. */
  declare bar: TutorialBar | undefined;
  /** The focus was in the bar before it drew again. */
  #focused = false;

  constructor() {
    super();
    this.bar = undefined;
  }

  /** Whether the focus is in the bar, on one of its buttons. */
  get focused(): boolean {
    return this.contains(document.activeElement);
  }

  /** Notes whether the focus is in the bar, for `updated` to keep it there. */
  protected override willUpdate(): void {
    this.#focused = this.focused;
  }

  /** Hides the bar when there is nothing to show. If the focus was in the bar, keeps it there. */
  protected override updated(): void {
    this.hidden = this.bar === undefined;
    // A button pressed with the keys may be gone from the bar as drawn again: the focus stays in
    // the bar, on what comes next. The bar never takes the focus from anywhere else.
    if (this.#focused && !this.contains(document.activeElement)) {
      this.querySelector<HTMLElement>('.tutorial-actions button')?.focus();
    }
  }

  /** Draws the offer of a tutorial, the step that the person is on, or the finish. */
  protected override render() {
    const bar = this.bar;
    if (!bar) {
      return nothing;
    }
    if (bar.kind === 'offer') {
      return this.#offer(bar);
    }
    const done = bar.kind === 'finish' || bar.state === 'done';
    // The steps behind the person, with the one they are on once it is done.
    const behind = bar.kind === 'finish' ? bar.count : bar.number - (done ? 0 : 1);
    return html`<aside class="tutorial-bar" id=${TUTORIAL_ID} aria-label=${bar.tutorial}>
      <div class="tutorial-progress">
        <span>${bar.kind === 'step' ? `Step ${bar.number} of ${bar.count}` : 'Done'}</span>
        <span class="tutorial-dots" aria-hidden="true"
          >${Array.from(
            { length: bar.count },
            (_, n) => html`<i class=${n < behind ? 'on' : ''}></i>`,
          )}</span
        >
      </div>
      <div class="tutorial-words" role="status">
        <div class="tutorial-title">
          ${done ? html`<span class="tutorial-check">${i('check')}</span>` : nothing}${bar.title}
        </div>
        <p class="tutorial-text">${said(bar.text)}</p>
        ${bar.kind === 'step' ? this.#note(bar.note) : this.#links(bar)}
      </div>
      <div class="tutorial-actions">
        ${bar.kind === 'step' ? this.#stepButtons(bar) : this.#choices(bar)}
        ${close('Close the tutorial', bar.kind === 'step' ? tutorialId('close') : nothing)}
      </div>
    </aside>`;
  }

  /**
   * The offer to a newcomer: a heading and a sentence at the Welcome diagram, one line beside a
   * diagram of their own. Not now and the close button both answer no; the one line has only the
   * close button.
   */
  #offer(bar: TutorialBar & { kind: 'offer' }) {
    const brief = bar.title === undefined;
    return html`<aside
      class="tutorial-bar offer ${brief ? 'brief' : ''}"
      id=${TUTORIAL_ID}
      aria-label=${bar.tutorial}
    >
      <div class="tutorial-words" role="status">
        ${brief ? nothing : html`<div class="tutorial-title">${bar.title}</div>`}
        <p class="tutorial-text">${said(bar.text)}</p>
      </div>
      <div class="tutorial-actions">
        ${button('start', bar.start, 'primary')}
        ${brief ? nothing : button('later', 'Not now', 'plain')}
        ${close('Close the offer', tutorialId('close'))}
      </div>
    </aside>`;
  }

  /** The small print under a step; nothing when it has none. */
  #note(note: readonly Words[]) {
    return note.length ? html`<p class="tutorial-note">${said(note)}</p>` : nothing;
  }

  /** The buttons of a step that is done, waits to be done, or needs something put back. */
  #stepButtons(bar: TutorialBar & { kind: 'step' }) {
    switch (bar.state) {
      case 'done':
        return button('next', bar.last ? 'Finish' : 'Next', 'primary');
      case 'missing':
        return html`${button('restore', 'Put it back', 'primary')}${button('skip', 'Skip step', 'plain')}`;
      default:
        return html`${button('show', 'Show me', 'quiet')}${button('skip', 'Skip step', 'plain')}`;
    }
  }

  /**
   * The finish's ways on. Keep drawing closes the bar, as its close button does. The tutorial a
   * newcomer takes first leads on to a diagram of their own; any other leads on to the next
   * tutorial.
   */
  #choices(bar: TutorialBar & { kind: 'finish' }) {
    const keep = choice('close', 'tutorial', 'Keep drawing', 'This diagram is yours', 'close');
    if (bar.starts) {
      return html`${keep}
      ${choice('examples', 'tutorial-examples', 'Examples', 'Flowcharts, UML, C4…')}
      ${choice('import', 'tutorial-import', 'Import', 'Mermaid, draw.io…')}`;
    }
    const { next } = bar;
    return html`${
      next
        ? choice('next-tutorial', 'take-tutorial', 'Next tutorial', next.title, next.id)
        : nothing
    }
    ${keep}`;
  }

  /**
   * Where to go after the last step: the next tutorial, where no choice offers it, the page of
   * the guide that goes deeper, and the form for feedback.
   */
  #links(bar: TutorialBar & { kind: 'finish' }) {
    const { next, deeper } = bar;
    return html`<p class="tutorial-note">
      ${
        bar.starts && next
          ? html`Next tutorial: ${link('take-tutorial', next.title, next.id)} · `
          : nothing
      }${
        deeper
          ? html`Go deeper: ${link('help-page', deeper.label, `guide/${deeper.page}`)} · `
          : nothing
      }${bar.starts ? html`${link('help', 'Mouse and keyboard')} · ` : nothing}Was this useful?
      ${link('send-feedback', 'Tell us')}
    </p>`;
  }
}

customElements.define('dd-tutorial', TutorialBarElement);

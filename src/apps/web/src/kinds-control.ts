import { html, nothing } from 'lit';
import type { PropertyDeclarations, PropertyValues } from 'lit';
import { live } from 'lit/directives/live.js';
import { repeat } from 'lit/directives/repeat.js';
import type { CompartmentDef } from '@diadraw/wasm';
import { actionId, kindId, styleId } from './automation-ids';
import './controls';
import type { StyleEditor } from './controls';
import type { KindChoices, KindEdit, KindFields } from './kind-fields';
import { LightElement, typingIn } from './lit-field';
import { fileName } from './view-removal';

let lists = 0;

/** What a new kind is built on until the person picks another: a box. */
const FIRST_BASE = 'process';

/**
 * `<dd-kinds>`: the kinds a document declares as a list, each a name with a remove button and, when
 * opened, what it is built on, its shape, its compartments and its look. Every change fires a
 * bubbling `dd-kind-update` whose detail is a KindEdit; the app applies it and sets `kinds` again,
 * so an edit it refuses leaves the fields as they were. A new kind is written once it has a name.
 */
export class KindsControl extends LightElement {
  static override properties: PropertyDeclarations = {
    kinds: { attribute: false },
    choices: { attribute: false },
    open: { state: true },
    draft: { state: true },
    adding: { state: true },
  };

  /** The kinds the document declares or imports. */
  declare kinds: readonly KindFields[];
  /** What the fields suggest. */
  declare choices: KindChoices;
  /** The names of the kinds whose fields show. */
  declare private open: ReadonlySet<string>;
  /** The kind being added, which the text does not have yet. */
  declare private draft: { readonly name: string; readonly base: string } | undefined;
  /** The compartment being added to a kind, which the text does not have yet. */
  declare private adding: { readonly kind: string; readonly name: string } | undefined;
  /**
   * The path (`#path`) that an edit sent to the app gives a kind or a compartment, and the one it
   * had; an added kind had none.
   */
  #sent: { readonly from: string | undefined; readonly to: string } | undefined;
  /**
   * A number for the row of each kind and compartment, by its path. A row keeps it under a new
   * name, so that the field with the focus stays, whatever comes or goes above it.
   */
  readonly #keys = new Map<string, number>();
  #lastKey = 0;
  /**
   * The kind whose fields get the focus from the ones that go, once they are drawn, and what was
   * typed there for its base.
   */
  #focus: { readonly kind: string; readonly base: string | undefined } | undefined;
  /** Set while Escape takes the focus away, so that leaving the field does not write it. */
  #reverting = false;
  readonly #list = `dd-kinds-${++lists}`;

  constructor() {
    super();
    this.kinds = [];
    this.choices = { bases: [], lineBases: [], shapes: [] };
    this.open = new Set();
    this.draft = undefined;
    this.adding = undefined;
  }

  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('dd-blocks', 'dd-kinds');
  }

  /**
   * Once a kind or a compartment has the name it was given, its row goes on under it, and an added
   * one is no draft: an added kind's fields are open.
   */
  protected override willUpdate(changed: PropertyValues<this>): void {
    const sent = this.#sent;
    if (!changed.has('kinds') || !sent) {
      return;
    }
    const [name, part] = sent.to.split('/') as [string, string?];
    const kind = this.kinds.find((k) => k.name === name);
    if (!kind || (part !== undefined && !kind.compartments.some((c) => c.name === part))) {
      return;
    }
    this.#sent = undefined;
    const { from } = sent;
    if (from !== undefined) {
      for (const [path, key] of [...this.#keys]) {
        if (path === from || path.startsWith(`${from}/`)) {
          this.#keys.delete(path);
          this.#keys.set(sent.to + path.slice(from.length), key);
        }
      }
    }
    if (part !== undefined) {
      if (from === `${name}/`) {
        this.adding = undefined;
      }
      return;
    }
    const open = new Set(this.open);
    if (from === undefined) {
      if (this.querySelector('[data-kind-draft]')?.contains(this.#active)) {
        const base = this.#draftBase;
        this.#focus = { kind: name, base: base && typingIn(base) ? base.value : undefined };
      }
      this.draft = undefined;
      open.add(name);
    } else {
      if (open.delete(from)) {
        open.add(name);
      }
      if (this.adding?.kind === from) {
        this.adding = { ...this.adding, kind: name };
      }
    }
    this.open = open;
  }

  /** After a draw: moves the focus on from fields that went. */
  protected override updated(): void {
    const next = this.#focus;
    const field = next && this.#part(next.kind, 'base');
    this.#focus = undefined;
    if (!field) {
      return;
    }
    field.focus();
    const { base } = next;
    if (base !== undefined && base !== field.value) {
      field.value = base;
      // A field changed from here fires no change of its own when it is left.
      const left = () => field.dispatchEvent(new Event('change', { bubbles: true }));
      field.addEventListener('blur', left, { once: true });
    }
  }

  /** The element with the focus. */
  get #active(): Element | null {
    return (this.getRootNode() as Document | ShadowRoot).activeElement;
  }

  /** The number of the row with a path: a kind's name, or `kind/compartment`. */
  #key(path: string): number {
    const known = this.#keys.get(path);
    if (known !== undefined) {
      return known;
    }
    this.#keys.set(path, ++this.#lastKey);
    return this.#lastKey;
  }

  /** A field of the row with a path. */
  #part(path: string, part: string): HTMLInputElement | null {
    return this.querySelector<HTMLInputElement>(`[data-part="${this.#key(path)}.${part}"]`);
  }

  /** Draws each kind and the one being added. */
  protected override render() {
    const { draft } = this;
    return html`<datalist id="${this.#list}-bases">
        ${this.choices.bases.map((b) => html`<option value=${b}></option>`)}
      </datalist>
      <datalist id="${this.#list}-shapes">
        ${this.choices.shapes.map((s) => html`<option value=${s}></option>`)}
      </datalist>
      <div class="dd-block-list" @change=${(e: Event) => e.stopPropagation()}>
        ${repeat(
          this.kinds,
          (k) => this.#key(k.name),
          (k) => this.#kind(k),
        )}
        ${draft ? this.#draft(draft) : nothing}
      </div>
      <button
        type="button"
        class="dd-add-block"
        id=${actionId('add-kind')}
        ?disabled=${draft !== undefined}
        @click=${this.#add}
      >
        Add kind
      </button>`;
  }

  /** One kind: its name, and its fields when it is open. */
  #kind(kind: KindFields) {
    const imported = kind.declaredIn !== '';
    const open = !imported && this.open.has(kind.name);
    const where = imported ? `Declared in ${fileName(kind.declaredIn)}: change it there` : nothing;
    return html`<div class="dd-block" data-kind=${kind.name}>
      <div class="dd-block-head">
        <button
          type="button"
          class="dd-toggle"
          id=${kindId(`${kind.name}.open`)}
          aria-expanded=${String(open)}
          title=${imported ? where : "Edit this kind's fields"}
          aria-label="Edit ${kind.name}"
          ?disabled=${imported}
          @click=${() => this.#toggle(kind.name)}
        >
          ${open ? '▾' : '▸'}</button
        ><input
          class="dd-selector"
          id=${kindId(`${kind.name}.name`)}
          data-part="${this.#key(kind.name)}.name"
          aria-label="Name"
          spellcheck="false"
          ?readonly=${imported}
          title=${where}
          .value=${live(this.#typed(this.#part(kind.name, 'name'), kind.name))}
          @change=${this.#field((name) => this.#rename(kind, name))}
          @keydown=${this.#keydown}
        /><button
          type="button"
          class="dd-remove"
          id=${kindId(`${kind.name}.remove`)}
          title=${imported ? where : this.#removal(kind)}
          aria-label="Remove ${kind.name}"
          ?disabled=${imported}
          @click=${() => this.#send({ name: kind.name, fields: undefined })}
        >
          −
        </button>
      </div>
      ${
        open
          ? this.#fields(kind)
          : html`<code class="dd-block-summary">${this.#summary(kind)}</code>`
      }
    </div>`;
  }

  /** What removing the kind does to what has it. */
  #removal(kind: KindFields): string {
    return kind.lines && kind.base === 'relationship'
      ? 'Remove this kind: its lines become plain ones'
      : kind.base
        ? `Remove this kind: what has it becomes ${kind.base}`
        : 'Remove this kind';
  }

  /** What a closed kind says of itself: its base, its shape and its look. */
  #summary(kind: KindFields): string {
    return [kind.base, kind.shape, kind.style].filter(Boolean).join(' · ') || 'a plain box';
  }

  /** The fields of an open kind. */
  #fields(kind: KindFields) {
    const change = (fields: Partial<KindFields>) =>
      this.#send({ name: kind.name, fields: { ...kind, ...fields } });
    const text = (
      key: 'base' | 'shape',
      label: string,
      dsl: string,
      hint: string,
      list: string,
      put: (value: string) => Partial<KindFields>,
    ) =>
      html`<label
        ><span title="In the text: ${dsl}">${label}</span
        ><input
          id=${kindId(`${kind.name}.${key}`)}
          data-part="${this.#key(kind.name)}.${key}"
          list="${this.#list}-${list}"
          placeholder=${hint}
          spellcheck="false"
          .value=${live(this.#typed(this.#part(kind.name, key), kind[key]))}
          @change=${this.#field((value) => change(put(value)))}
          @keydown=${this.#keydown}
      /></label>`;
    return html`<div class="dd-kind-fields">
      ${text('base', 'Built on', 'kind … = base', 'nothing: a plain box', 'bases', (base) =>
        // A line has no shape and no compartments.
        this.choices.lineBases.includes(base) ? { base, shape: '', compartments: [] } : { base },
      )}
      ${
        kind.lines && !kind.shape
          ? nothing
          : text(
              'shape',
              'Shape',
              'shape, in the kind',
              'as what it is built on',
              'shapes',
              (shape) => ({ shape }),
            )
      }
      ${
        kind.lines && !kind.compartments.length
          ? nothing
          : this.#compartments(kind, (compartments) => change({ compartments }))
      }
      <dd-style-editor
        id=${kindId(`${kind.name}.style`)}
        target=${kind.lines ? 'relationships' : 'elements'}
        .value=${kind.style}
        @change=${(e: Event) => {
          if (e.target === e.currentTarget) {
            e.stopPropagation();
            change({ style: (e.target as StyleEditor).value });
          }
        }}
      ></dd-style-editor>
    </div>`;
  }

  /** The compartments a kind declares: each a name, a heading and when and where it is drawn. */
  #compartments(kind: KindFields, change: (compartments: readonly CompartmentDef[]) => void) {
    const { compartments } = kind;
    const adding = this.adding?.kind === kind.name ? this.adding : undefined;
    // The one being added has no name in its path, whatever is typed for it.
    const path = (c: CompartmentDef) => `${kind.name}/${c === added ? '' : c.name}`;
    const added = adding && { name: adding.name };
    const row = (c: CompartmentDef, i: number) => {
      const key = `${kind.name}.compartment.${i}`;
      /** Writes the row with these parts; a part that is undefined goes. */
      const put = (parts: { [Key in keyof CompartmentDef]?: CompartmentDef[Key] | undefined }) => {
        const { name = c.name, title, keepEmpty, placement } = { ...c, ...parts };
        const next: CompartmentDef = {
          name,
          ...(title !== undefined && { title }),
          ...(keepEmpty !== undefined && { keepEmpty }),
          ...(placement !== undefined && { placement }),
        };
        change([...compartments.slice(0, i), next, ...compartments.slice(i + 1)]);
      };
      return html`<div class="dd-compartment">
        <input
          id=${kindId(`${key}.name`)}
          data-part="${this.#key(path(c))}.name"
          aria-label="Compartment"
          placeholder="name, such as risk"
          title="The word that adds a line to it. In the text: compartment …"
          spellcheck="false"
          .value=${live(this.#typed(this.#part(path(c), 'name'), c.name))}
          @change=${this.#field((name) => {
            if (c === added) {
              this.adding = { kind: kind.name, name };
            }
            if (c !== added || name) {
              const taken = compartments.some((other) => other.name === name);
              const sent = { from: path(c), to: `${kind.name}/${name}` };
              put({ name });
              this.#sent = taken ? undefined : sent;
            }
          })}
          @keydown=${(e: KeyboardEvent) => {
            const { value } = e.target as HTMLInputElement;
            if (c === added && e.key === 'Escape' && !value && !added.name) {
              e.stopPropagation();
              void this.#dropCompartment(kind.name);
            } else {
              this.#keydown(e);
            }
          }}
        /><button
          type="button"
          class="dd-remove"
          id=${kindId(`${key}.remove`)}
          title="Remove this compartment"
          aria-label="Remove the compartment ${c.name}"
          @click=${() => {
            if (c !== added) {
              change(compartments.filter((_, at) => at !== i));
            } else {
              void this.#dropCompartment(kind.name);
            }
          }}
        >
          −</button
        >${
          c !== added
            ? html`<input
                  id=${kindId(`${key}.title`)}
                  data-part="${this.#key(path(c))}.title"
                  aria-label="Heading"
                  placeholder=${c.title === '' ? 'no heading' : 'heading'}
                  .value=${live(this.#typed(this.#part(path(c), 'title'), c.title ?? ''))}
                  @change=${this.#field((title) => put({ title: title || undefined }))}
                  @keydown=${this.#keydown}
                /><select
                  id=${kindId(`${key}.empty`)}
                  aria-label="When it has no lines"
                  title="In the text: keepEmpty"
                  @change=${(e: Event) => {
                    const { value } = e.target as HTMLSelectElement;
                    put({ keepEmpty: value === '' ? undefined : value === 'true' });
                  }}
                >
                  ${[
                    ['', 'When empty: automatic'],
                    ['true', 'When empty: shown'],
                    ['false', 'When empty: hidden'],
                  ].map(
                    ([value, label]) =>
                      html`<option value=${value!} ?selected=${value === String(c.keepEmpty ?? '')}>
                        ${label}
                      </option>`,
                  )}</select
                ><label class="tick"
                  ><span title="In the text: placement corner">In the corner</span
                  ><input
                    type="checkbox"
                    id=${kindId(`${key}.corner`)}
                    .checked=${live(c.placement === 'corner')}
                    @change=${(e: Event) =>
                      put({
                        placement: (e.target as HTMLInputElement).checked ? 'corner' : undefined,
                      })}
                /></label>`
            : nothing
        }
      </div>`;
    };
    return html`<div class="field">
      <span title="In the text: compartment, in the kind">Compartments</span>
      ${repeat(added ? [...compartments, added] : compartments, (c) => this.#key(path(c)), row)}
      <button
        type="button"
        class="dd-add-block"
        id=${kindId(`${kind.name}.add-compartment`)}
        ?disabled=${adding !== undefined}
        @click=${async () => {
          this.adding = { kind: kind.name, name: '' };
          await this.updateComplete;
          this.#part(`${kind.name}/`, 'name')?.focus();
        }}
      >
        Add compartment
      </button>
    </div>`;
  }

  /** The kind being added: a name and what it is built on. Leaving the name writes it. */
  #draft(draft: { readonly name: string; readonly base: string }) {
    return html`<div class="dd-block" data-kind-draft>
      <div class="dd-block-head">
        <span class="dd-toggle" aria-hidden="true">▾</span
        ><input
          class="dd-selector"
          id=${styleId('newKindName')}
          aria-label="Name of the new kind"
          placeholder="name, such as phase"
          spellcheck="false"
          .value=${live(this.#typed(this.#draftName, draft.name))}
          @change=${this.#field((name) => {
            this.draft = { ...draft, name };
            if (name) {
              const taken = this.kinds.some((k) => k.name === name);
              this.#send({
                name: undefined,
                fields: {
                  name,
                  base: draft.base,
                  shape: '',
                  style: '',
                  compartments: [],
                  lines: false,
                  declaredIn: '',
                },
              });
              this.#sent = taken ? undefined : { from: undefined, to: name };
            }
          })}
          @keydown=${this.#draftKeydown}
        /><button
          type="button"
          class="dd-remove"
          title="Do not add it"
          aria-label="Do not add a kind"
          @click=${() => this.#dropDraft()}
        >
          −
        </button>
      </div>
      <div class="dd-kind-fields">
        <label
          ><span title="In the text: kind … = base">Built on</span
          ><input
            id=${styleId('newKindBase')}
            list="${this.#list}-bases"
            spellcheck="false"
            .value=${live(this.#typed(this.#draftBase, draft.base))}
            @change=${this.#field((base) => {
              this.draft = { ...draft, base };
            })}
            @keydown=${this.#keydown}
        /></label>
      </div>
    </div>`;
  }

  /** The name field of the kind being added. */
  get #draftName(): HTMLInputElement | null {
    return this.querySelector<HTMLInputElement>(`[id="${styleId('newKindName')}"]`);
  }

  /** The field for what the kind being added is built on. */
  get #draftBase(): HTMLInputElement | null {
    return this.querySelector<HTMLInputElement>(`[id="${styleId('newKindBase')}"]`);
  }

  /** What a field shows: what is being typed in it, else `value`. */
  #typed(input: HTMLInputElement | null, value: string): string {
    return input && typingIn(input) ? input.value : value;
  }

  /** A listener that hands what a field was changed to, unless Escape left it. */
  #field(change: (value: string) => void) {
    return (e: Event): void => {
      e.stopPropagation();
      if (!this.#reverting) {
        change((e.target as HTMLInputElement).value.trim());
      }
    };
  }

  /** The keys of a field: Enter applies it, and Escape puts back what it was. */
  #keydown = (e: KeyboardEvent): void => {
    const input = e.target as HTMLInputElement;
    if (e.key === 'Enter') {
      e.preventDefault();
      e.stopPropagation();
      input.blur();
    } else if (e.key === 'Escape') {
      e.stopPropagation();
      this.#reverting = true;
      input.blur();
      this.#reverting = false;
      this.requestUpdate();
    }
  };

  /**
   * The keys of a new kind's name. Tab writes it as leaving the field does, which takes the field
   * that is next away: the same field of the kind it became gets the focus. Escape in an empty one
   * adds nothing.
   */
  #draftKeydown = async (e: KeyboardEvent): Promise<void> => {
    const input = e.target as HTMLInputElement;
    if (e.key === 'Tab' && !e.shiftKey && input.value.trim()) {
      e.preventDefault();
      const name = input.value.trim();
      input.blur();
      await this.updateComplete;
      (this.draft ? this.#draftBase : this.#part(name, 'base'))?.focus();
    } else if (e.key === 'Escape' && !input.value && !this.draft?.name) {
      e.stopPropagation();
      await this.#dropDraft();
    } else {
      this.#keydown(e);
    }
  };

  /** Adds no kind after all, and goes back to the button that started it. */
  async #dropDraft(): Promise<void> {
    this.draft = undefined;
    await this.updateComplete;
    this.querySelector<HTMLButtonElement>(`[id="${actionId('add-kind')}"]`)?.focus();
  }

  /** Adds no compartment after all, and goes back to the button that started it. */
  async #dropCompartment(kind: string): Promise<void> {
    this.adding = undefined;
    await this.updateComplete;
    this.querySelector<HTMLButtonElement>(`[id="${kindId(`${kind}.add-compartment`)}"]`)?.focus();
  }

  /** Opens or closes a kind. */
  #toggle(name: string): void {
    const open = new Set(this.open);
    if (!open.delete(name)) {
      open.add(name);
    }
    this.open = open;
  }

  /** Gives a kind another name. */
  #rename(kind: KindFields, name: string): void {
    const taken = this.kinds.some((k) => k.name === name);
    this.#send({ name: kind.name, fields: { ...kind, name } });
    this.#sent = taken ? undefined : { from: kind.name, to: name };
  }

  /** Asks the app for an edit, and shows the kinds as they are after it. */
  #send(edit: KindEdit): void {
    this.#sent = undefined;
    this.dispatchEvent(new CustomEvent('dd-kind-update', { detail: edit, bubbles: true }));
    this.requestUpdate();
  }

  /** Starts a kind, with the focus in its name. */
  #add = async (): Promise<void> => {
    this.draft = { name: '', base: FIRST_BASE };
    await this.updateComplete;
    this.querySelector<HTMLInputElement>('[data-kind-draft] .dd-selector')?.focus();
  };
}

customElements.define('dd-kinds', KindsControl);

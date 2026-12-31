// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import type { ImportEdit, ImportFields } from './import-fields';
import type { ImportsControl } from './imports-control';
import './imports-control';

const UML: ImportFields = {
  id: 'uml',
  file: false,
  name: 'uml',
  alias: 'uml',
  version: '',
  builtin: true,
  found: true,
  declaredIn: '',
};
const TEAM: ImportFields = {
  ...UML,
  id: 'team',
  name: 'team',
  alias: 'team',
  version: '^1',
  builtin: false,
};
const PEOPLE: ImportFields = {
  ...UML,
  id: 'people.draw',
  file: true,
  name: 'people.draw',
  alias: '',
  builtin: false,
};

/** The control with these imports, and the edits it asks for. */
async function control(...imports: ImportFields[]) {
  const el = document.createElement('dd-imports') as ImportsControl;
  const asked: ImportEdit[] = [];
  el.addEventListener('dd-import-update', (e) => asked.push((e as CustomEvent<ImportEdit>).detail));
  document.body.append(el);
  el.choices = ['er'];
  el.imports = imports;
  await el.updateComplete;
  const part = <T extends HTMLElement = HTMLInputElement>(id: string) =>
    el.querySelector<T>(`[id="${id}"]`);
  const type = async (id: string, value: string) => {
    const input = part(id)!;
    input.value = value;
    input.dispatchEvent(new Event('change', { bubbles: true }));
    await el.updateComplete;
  };
  const start = async () => {
    part('action.add-import')!.click();
    await el.updateComplete;
    await Promise.resolve();
  };
  return { el, asked, part, type, start };
}

afterEach(() => document.body.replaceChildren());

describe('<dd-imports>', () => {
  it('shows an alias for a library, and versions for one that is not built in', async () => {
    const { el, part } = await control(UML, TEAM, PEOPLE);
    expect([...el.querySelectorAll('.dd-import-name')].map((e) => e.textContent)).toEqual([
      'uml',
      'team',
      'people.draw',
    ]);
    expect(part('import.uml.alias')!.value).toBe('uml');
    expect(part('import.uml.version')).toBeNull();
    expect(part('import.team.version')!.value).toBe('^1');
    expect(part('import.people.draw.alias')).toBeNull();
    el.imports = [
      { ...UML, version: '^9' },
      { ...TEAM, found: false },
    ];
    await el.updateComplete;
    expect(part('import.uml.version')!.value).toBe('^9');
    expect(el.textContent).toContain('not installed here');
  });

  it('asks for each edit once, and not for one that changes nothing', async () => {
    const { asked, part, type } = await control(UML, TEAM, PEOPLE);
    await type('import.uml.alias', 'u');
    await type('import.uml.alias', 'uml');
    await type('import.team.version', '');
    part('import.people.draw.remove')!.click();
    part('import.team.remove')!.click();
    expect(asked).toEqual([
      { type: 'alias', id: 'uml', value: 'u' },
      { type: 'version', id: 'team', value: '' },
      { type: 'remove', id: 'people.draw', file: true },
      { type: 'remove', id: 'team', file: false },
    ]);
  });

  it('puts a refused alias back, and keeps the field under a new one', async () => {
    const { el, part, type } = await control(UML);
    await type('import.uml.alias', 'tag');
    expect(part('import.uml.alias')!.value).toBe('uml');
    const field = part('import.uml.alias')!;
    el.imports = [{ ...UML, id: 'u', alias: 'u' }];
    await el.updateComplete;
    expect(part('import.u.alias')).toBe(field);
  });

  it('does not edit what another file imports', async () => {
    const { el, part } = await control({ ...UML, declaredIn: '/w/people.draw' });
    expect(part('import.uml.alias')!.readOnly).toBe(true);
    expect(part<HTMLButtonElement>('import.uml.remove')!.disabled).toBe(true);
    expect(el.textContent).toContain('from people.draw');
  });

  it('writes a new import when its name is left, and waits for the app to have it', async () => {
    const { el, asked, part, type, start } = await control(UML);
    await start();
    const name = part('style.new-import-name')!;
    expect(document.activeElement).toBe(name);
    expect(el.querySelector('datalist option')!.getAttribute('value')).toBe('er');
    name.blur();
    await type('style.new-import-name', ' people.draw ');
    expect(asked).toEqual([{ type: 'add', name: 'people.draw' }]);
    expect(part('style.new-import-name')!.value).toBe('people.draw');
    // Any other change leaves it, and one that adds an import ends it.
    el.imports = [UML];
    await el.updateComplete;
    expect(part('style.new-import-name')).not.toBeNull();
    el.imports = [UML, PEOPLE];
    await el.updateComplete;
    expect(part('style.new-import-name')).toBeNull();
    expect(document.activeElement).toBe(part('action.add-import'));
  });

  it('keeps the name being added until the document has it, whatever else it imports', async () => {
    const { el, part, type, start } = await control(UML);
    await start();
    await type('style.new-import-name', 'team @^1');
    el.imports = [UML, PEOPLE];
    await el.updateComplete;
    expect(part('style.new-import-name')!.value).toBe('team @^1');
    el.imports = [UML, TEAM, PEOPLE];
    await el.updateComplete;
    expect(part('style.new-import-name')).toBeNull();
  });

  it('takes back an import that was sent, and says so once', async () => {
    const { el, part, type, start } = await control(UML);
    let cancelled = 0;
    el.addEventListener('dd-import-cancel', () => cancelled++);
    await start();
    await type('style.new-import-name', 'people.draw');
    part('style.new-import-name')!.parentElement!.querySelector('button')!.click();
    await el.updateComplete;
    expect(cancelled).toBe(1);
    await start();
    part('style.new-import-name')!.parentElement!.querySelector('button')!.click();
    expect(cancelled).toBe(1);
  });

  it('keeps the focus in the list when an import is refused or goes', async () => {
    const { el, part, start } = await control(UML, TEAM);
    await start();
    const name = part('style.new-import-name')!;
    name.value = 'people.draw';
    name.dispatchEvent(new KeyboardEvent('keydown', { key: 'Enter', bubbles: true }));
    await new Promise((done) => setTimeout(done));
    expect(document.activeElement).toBe(name);
    const remove = part('import.uml.remove')!;
    remove.focus();
    remove.click();
    remove.blur();
    el.imports = [TEAM];
    await el.updateComplete;
    expect(document.activeElement).toBe(part('import.team.remove'));
    part('import.team.remove')!.click();
    part('import.team.remove')!.blur();
    el.imports = [];
    await el.updateComplete;
    // The import being added has the button off, so its name is where to go on.
    expect(document.activeElement).toBe(part('style.new-import-name'));
  });

  it('adds nothing on Escape or with its button', async () => {
    const { asked, part, start } = await control();
    await start();
    const pressed = new KeyboardEvent('keydown', { key: 'Escape', bubbles: true });
    part('style.new-import-name')!.dispatchEvent(pressed);
    await new Promise((done) => setTimeout(done));
    expect(part('style.new-import-name')).toBeNull();
    await start();
    part('style.new-import-name')!.parentElement!.querySelector('button')!.click();
    await new Promise((done) => setTimeout(done));
    expect(part('style.new-import-name')).toBeNull();
    expect(asked).toEqual([]);
  });

  it('applies on Enter and reverts on Escape', async () => {
    const { el, asked, part } = await control(UML);
    const alias = part('import.uml.alias')!;
    alias.focus();
    alias.value = 'u';
    alias.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true }));
    await el.updateComplete;
    expect(alias.value).toBe('uml');
    expect(document.activeElement).not.toBe(alias);
    alias.focus();
    alias.dispatchEvent(new KeyboardEvent('keydown', { key: 'Enter', bubbles: true }));
    expect(document.activeElement).not.toBe(alias);
    expect(asked).toEqual([]);
  });
});

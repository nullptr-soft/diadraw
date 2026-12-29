import { afterEach, describe, expect, it } from 'vitest';
import { loadDiaDraw, type Operation, type Session } from '@diadraw/wasm';
import { fieldChoices } from './field-editors';
import type { ContentsField } from './view-contents';
import { contentsOperation, selectorText, viewContents } from './view-contents';

const dd = await loadDiaDraw();

const MODEL = `model {
  shop = system "Shop" {
    web = container "Web" {
      page = component "Page"
    }
    db = container "Orders" tag "old"
    web -> db
  }
  mail = system "Shop" {
    out = queue "Out"
  }
  db = database "Stock" tag "a \\"b\\", c"
  user = person "User"
  user -> shop.web
  login = scenario "Log in" {
    user -> shop.web "hello"
  }
}
`;

let session: Session;
afterEach(() => session.dispose());

function open(view: string) {
  session = dd.createSession(`${MODEL}${view}`);
}

const model = () => session.state().model;
const contents = () => viewContents(model(), 'v')!;
const kinds = () => fieldChoices(model()).kinds.map((k) => k.value);
const operation = (field: ContentsField, text: string): Operation | undefined =>
  contentsOperation(model(), 'v', field, text, kinds());

/** The view's text once a field is set as the app sets it. */
function set(field: ContentsField, text: string): string {
  const op = operation(field, text);
  expect(op).toBeDefined();
  expect(session.apply(op!).minimal).toBe(true);
  expect(session.state().diagnostics.filter((d) => d.severity === 'error')).toEqual([]);
  return session.source.slice(MODEL.length);
}

describe('what a view is of', () => {
  it('offers what holds something, and the scenarios', () => {
    open('view v {\n  include *\n}\n');
    expect(contents().of).toBe('');
    // Two are called Shop, so their ids tell them apart.
    expect(contents().subjects.map((s) => [s.value, s.label, s.group])).toEqual([
      ['shop', 'Shop (shop)', 'Elements'],
      ['shop.web', 'Shop › Web', 'Elements'],
      ['mail', 'Shop (mail)', 'Elements'],
      ['login', 'Log in', 'Scenarios'],
    ]);
    // One with nothing in it is there while the view is of it.
    session.setSource(`${MODEL}view v of user {\n}\n`);
    expect(contents().of).toBe('user');
    expect(contents().subjects.map((s) => s.value)).toContain('user');
  });

  it('is written after the name, and the names keep what they name', () => {
    open('view v of shop {   // main\n  include db user\n}\n');
    expect(operation('of', 'shop')).toBeUndefined();
    expect(set('of', '')).toBe('view v {   // main\n  include shop.db user\n}\n');
    expect(set('of', 'shop.web')).toBe(
      'view v of shop.web {   // main\n  include shop.db user\n}\n',
    );
    expect(set('of', 'login')).toBe('view v of login {   // main\n  include shop.db user\n}\n');
    expect(contents()).toMatchObject({ of: 'login', shows: 'list' });
  });
});

describe('what a view shows', () => {
  const ways = () => contents().ways.map((w) => w.value);

  it('is everything, or what is inside with or without the neighbours, or a list', () => {
    open('view v {\n  include *   // all of it\n}\n');
    expect(contents()).toMatchObject({ shows: 'all', include: '*', exclude: '' });
    expect(ways()).toEqual(['all', 'list']);
    set('of', 'shop');
    expect(ways()).toEqual(['all', 'neighbours', 'list']);
    expect(set('shows', 'neighbours')).toBe('view v of shop {\n  include **   // all of it\n}\n');
    expect(contents().shows).toBe('neighbours');
    expect(operation('shows', 'neighbours')).toBeUndefined();
    // Nothing is on the list yet.
    expect(operation('shows', 'list')).toBeUndefined();
    expect(set('include', 'container')).toBe(
      'view v of shop {\n  include container   // all of it\n}\n',
    );
    expect(contents()).toMatchObject({ shows: 'list', include: 'container' });
    expect(set('shows', 'all')).toBe('view v of shop {\n  include *   // all of it\n}\n');
  });

  it('is every participant of a scenario without a list', () => {
    open('view v of login {\n}\n');
    expect(ways()).toEqual(['all', 'list']);
    expect(contents().shows).toBe('all');
    expect(set('include', 'user')).toBe('view v of login {\n  include user\n}\n');
    expect(contents().shows).toBe('list');
    expect(set('shows', 'all')).toBe('view v of login {\n}\n');
  });

  it('reads names, kinds and tags as the text does', () => {
    open('view v of shop {\n}\n');
    // `db` is the shop's; the names stand alone, with commas, or a line each.
    set('include', 'db, .db\nweb.page container tag "old" tag old queue');
    expect(model().views.v!.include).toEqual([
      'shop.db',
      'db',
      'shop.web.page',
      'kind:container tag:old',
      'tag:old',
      'kind:queue',
    ]);
    expect(contents().include).toBe(
      'shop.db\n.db\nshop.web.page\ncontainer tag "old"\ntag "old"\nqueue',
    );
    expect(contents().suggestions).toContainEqual({
      value: '.db',
      label: 'Stock',
      group: 'Elements',
    });
    // As the panel sends a list back with one more, or one less.
    expect(operation('include', contents().include)).toBeUndefined();
    set('exclude', `${contents().exclude}\ntag "a \\"b\\", c"`);
    expect(model().views.v!.exclude).toEqual(['tag:a "b", c']);
    expect(contents().exclude).toBe('tag "a \\"b\\", c"');
    expect(operation('exclude', contents().exclude)).toBeUndefined();
    set('exclude', '');
    expect(session.source).not.toContain('exclude');
  });

  it('shows everything again once nothing is on the list', () => {
    open('view v {\n  include user   // one\n}\n');
    expect(set('include', '')).toBe('view v {\n  include *   // one\n}\n');
    expect(contents().shows).toBe('all');
  });

  it('stays as it is while nothing is on a list', () => {
    // Only these, before anything is on it: the view has no list, whatever its text says.
    for (const text of [
      'view v {\n  include **\n}\n',
      'view v of shop {\n  include * **\n}\n',
      'view v of login {\n}\n',
    ]) {
      open(text);
      expect(operation('include', ''), text).toBeUndefined();
      expect(operation('exclude', ''), text).toBeUndefined();
      expect(() => operation('include', ','), text).toThrow('"," is not an element or a kind');
    }
  });

  it('says so when what is typed is there already', () => {
    open('view v of shop {\n  include tag "old" db\n  exclude web.page\n}\n');
    const include = contents().include;
    expect(include).toBe('tag "old"\nshop.db');
    expect(() => operation('include', `${include}\ndb`)).toThrow('"db" is on the list already');
    expect(() => operation('include', `${include}\ntag old`)).toThrow(
      '"tag old" is on the list already',
    );
    expect(() => operation('include', `${include}\ntag  "old"`)).toThrow(
      /^tag {2}"old" is on the list already$/,
    );
    expect(() => operation('exclude', 'shop.web.page\nweb.page')).toThrow(
      '"web.page" is on the list already',
    );
    open('view v {\n  include *\n}\n');
    expect(() => operation('include', '*')).toThrow('"*" is what the view shows already');
  });

  it('refuses a name nothing has', () => {
    open('view v {\n}\n');
    expect(() => operation('include', 'user ghost')).toThrow(
      '"ghost" is not an element or a kind of this diagram; a tag is written tag "old"',
    );
    expect(() => operation('exclude', '"old"')).toThrow('"old" is not an element or a kind');
    expect(() => operation('include', 'login')).toThrow(
      '"login" is a scenario: pick it in View of',
    );
    expect(() => operation('exclude', 'constructor')).toThrow('"constructor" is not an element');
  });

  it('keeps what is listed and finds nothing', () => {
    session = dd.createSession(
      `model {\n  a = person "A"\n  b = robot "B"\n}\nkind robot = system\nview v {\n  include a robot\n}\n`,
    );
    const kindless = (text: string) => contentsOperation(model(), 'v', 'include', text, []);
    expect(contents().include).toBe('a\nrobot');
    expect(kindless('a\nrobot\nb')).toMatchObject({ include: ['a', 'kind:robot', 'b'] });
    expect(() => kindless('a\nrobot\nsystem')).toThrow('"system" is not');
  });

  it('refuses a tag right after a name, which the text reads as a kind', () => {
    open('view v {\n}\n');
    for (const text of ['mail tag "old"', 'user mail tag old']) {
      expect(() => operation('exclude', text)).toThrow('"mail" is an element, and a tag after');
    }
    for (const text of ['tag, user', 'container tag, user', 'tag ,', 'tag']) {
      expect(() => operation('exclude', text)).toThrow('"tag" is not an element or a kind');
    }
    expect(operation('exclude', 'mail, tag "old"')).toMatchObject({ exclude: ['mail', 'tag:old'] });
    expect(operation('exclude', 'queue, tag "old"')).toMatchObject({
      exclude: ['kind:queue', 'tag:old'],
    });
  });

  it('suggests the kinds and the tags in use, and the elements by name', () => {
    open('view v {\n}\n');
    const offered = contents().suggestions;
    expect(offered.filter((s) => s.group === 'Kinds').map((s) => s.value)).toEqual([
      'system',
      'container',
      'component',
      'queue',
      'database',
      'person',
    ]);
    expect(offered.filter((s) => s.group === 'Tags').map((s) => s.value)).toEqual([
      'tag "a \\"b\\", c"',
      'tag "old"',
    ]);
    expect(offered).toContainEqual({ value: 'shop.db', label: 'Orders', group: 'Elements' });
    for (const { value } of offered) {
      expect(operation('exclude', value), value).toBeDefined();
    }
  });
});

describe("a scenario's messages", () => {
  it('are numbered in a sequence', () => {
    open('view v of login {\n  order user shop.web   // left to right\n}\n');
    expect(contents().autonumber).toBe(false);
    expect(set('autonumber', 'true')).toBe(
      'view v of login {\n  order user shop.web   // left to right\n  autonumber\n}\n',
    );
    expect(contents().autonumber).toBe(true);
    expect(operation('autonumber', 'true')).toBeUndefined();
    expect(set('autonumber', 'false')).not.toContain('autonumber');
  });

  it('have no such choice on the boxes, but one that is written can be cleared', () => {
    open('view v of login {\n  layout layered\n}\n');
    expect(contents()).not.toHaveProperty('autonumber');
    session.setSource(`${MODEL}view v of login {\n  layout layered\n  autonumber\n}\n`);
    expect(contents().autonumber).toBe(true);
    session.setSource(`${MODEL}view v {\n}\n`);
    expect(contents()).not.toHaveProperty('autonumber');
  });
});

describe('a big diagram', () => {
  it('offers the first elements, and always the one the view is of', () => {
    const lines = Array.from(
      { length: 1200 },
      (_, i) => `  s${i} = system "S${i}" { c = component }`,
    );
    session = dd.createSession(`model {\n${lines.join('\n')}\n}\nview v of s1199 {\n}\n`);
    const { of, subjects, suggestions } = contents();
    expect(of).toBe('s1199');
    expect(subjects.length).toBe(1001);
    expect(subjects.at(-1)).toEqual({ value: 's1199', label: 'S1199', group: 'Elements' });
    expect(suggestions.filter((s) => s.group === 'Elements').length).toBe(500);
    expect(operation('exclude', 's1100')).toMatchObject({ exclude: ['s1100'] });
  });
});

describe('a view that is not there', () => {
  it('has nothing to show or to set', () => {
    open('view v {\n}\n');
    for (const id of [undefined, 'w', 'constructor']) {
      expect(viewContents(model(), id)).toBeUndefined();
      expect(contentsOperation(model(), id, 'of', 'shop', [])).toBeUndefined();
    }
  });

  it('is written first when the document draws it without saying so', () => {
    session = dd.createSession(MODEL);
    const op = contentsOperation(model(), 'default', 'of', 'shop', []);
    session.apply(op!);
    expect(session.source).toContain('view default of shop {\n  include *\n}');
  });
});

it('writes a selector as the text does', () => {
  open('view v {\n}\n');
  const text = (selector: string) => selectorText(model(), model().views.v!, selector);
  expect(
    ['*', '**', 'shop.web', 'kind:c4:person', 'tag:a b', 'kind:db tag:x y', 'tag:'].map(text),
  ).toEqual(['*', '**', 'shop.web', 'c4:person', 'tag "a b"', 'db tag "x y"', 'tag ""']);
});

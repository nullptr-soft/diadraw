import { expect, it } from 'vitest';
import { applySpacing } from '../lib/spacing.mjs';

function check(input, expected, path = 'example.ts') {
  const result = applySpacing(path, input);
  expect(result.text).toBe(expected);
  expect(applySpacing(path, result.text).edits).toEqual([]);
}

it('keeps multiline, type and side-effect imports together before documentation', () => {
  const imports = "import type {\n  State,\n} from './state';\nimport './init'; // setup";
  const component = '/** docs */\n@component()\nclass View {}';
  check(imports + '\n' + component, imports + '\n\n' + component);
  check(imports, imports);
});

it('separates constructors, accessors, methods and class callbacks without splitting comments', () => {
  const methods = [
    '  constructor() {} // ready',
    "  /** Title */\n  get title() { return ''; }",
    '  set title(value: string) {}',
    '  // shared\n  @event()\n  async update() {}',
    '  callback = () => {};',
    '  static make() {}',
  ];
  const wrap = (gap) => 'class Example {\n' + methods.join(gap) + '\n}';
  check(wrap('\n'), wrap('\n\n'));
});

it('handles same-line object methods and nested classes', () => {
  const before = 'const view = { show() { class C { a() {} b() {} } }, hide() {} };';
  const after = 'const view = { show() { class C { a() {}\n\n b() {} } },\n\n hide() {} };';
  check(before, after, 'fixture.js');
});

it('leaves template strings, dynamic imports and existing spacing alone', () => {
  const source =
    "const markup = `import 'x';\nclass Test { a() {} b() {} }`;\nconst mod = import('./init');\nclass A {\n  a = 1;\n  b = 2;\n\n  first() {}\n\n  second() {}\n}";
  check(source, source);
});

it('preserves CRLF and separates interface method signatures', () => {
  const src = "import X = require('x');\r\ninterface Service {\r\n  a(): X;\r\n  b(): X;\r\n}";
  check(
    src,
    src.replace(';\r\ninterface', ';\r\n\r\ninterface').replace(';\r\n  b', ';\r\n\r\n  b'),
  );
});

it('groups static and instance fields in place and separates every method on both sides', () => {
  const members = [
    '  static readonly first = 1; // shared',
    '  static second = 2;',
    '  /** Value */\n  @property() value = 0;',
    '  #hidden = true;',
    '  start() {}',
    '  stop() {}',
    '  private done = false;',
    '  static last = 3;',
    '  callback = () => {};',
    '  active = false;',
  ];
  const wrap = (body) => 'class Example {\n' + body + '\n}';
  const expected = wrap(
    [members.slice(0, 2).join('\n'), members.slice(2, 4).join('\n'), ...members.slice(4)].join(
      '\n\n',
    ),
  );
  check(wrap(members.join('\n')), expected);
  check(wrap(members.join('\n \n\n\n')), expected);
});

it('coalesces class member gaps with CRLF and keeps the braces tight', () => {
  const source = 'class A {\r\n  a() {}\r\n\r\n\r\n  b() {}\r\n}';
  check(source, source.replace('\r\n\r\n\r\n', '\r\n\r\n'));
  check('class A {}', 'class A {}');
  check('class A {\n  run() {}\n}', 'class A {\n  run() {}\n}');
});

it('groups imports and export clauses separately without grouping exported declarations', () => {
  const imports = ["import './init';", "import type { T } from './t';"];
  const exports = [
    'export {\n  type T,\n};',
    "export type { U } from './u';",
    "export * from './api';",
    "export * as tools from './tools';",
  ];
  const declarations = 'export class A {}\nexport function run() {}';
  const expected = [imports.join('\n'), exports.join('\n'), declarations, 'export default A;'].join(
    '\n\n',
  );
  const input = [...imports, ...exports, declarations, 'export default A;'];
  check(input.join('\n'), expected);
  check(input.join('\n\n\n'), expected);
});

it('keeps comments with exports and separates groups without padding file edges', () => {
  const exports = "export { x } from './x'; // api\n/** docs */\nexport { y } from './y';";
  check(exports, exports);
  check('const a = 1;\n' + exports, 'const a = 1;\n\n' + exports);
  check(exports + '\nconst b = 2;', exports + '\n\nconst b = 2;');
});

it('separates adjacent cases with exactly one blank line in test and spec files', () => {
  const cases = [
    "it('first', () => {}); // first",
    "// second\ntest('second', () => {});",
    "it.only('third', () => {});",
    "test.skip('fourth', async () => {});",
    "it.todo('fifth');",
  ];
  check(cases.join('\n'), cases.join('\n\n'), 'unit.test.mjs');
  check(cases.join('\n\n\n'), cases.join('\n\n'), 'ui.spec.ts');
  check(cases.join('\n'), cases.join('\n'), 'src/helpers.ts');
});

it('separates cases inside suites, including parameterized tests', () => {
  const wrap = (gap) =>
    "describe('suite', () => {\n  it.each([1, 2])('case %i', run);" +
    gap +
    "  test.concurrent('next', run);\n});";
  check(wrap('\n'), wrap('\n\n'), 'example.test.ts');
});

it('separates Playwright hooks and tests in component specs', () => {
  const blocks = [
    "test.beforeEach(async ({ page }) => {\n  await page.goto('/tests/fixture.html');\n});",
    "test('submits the form', async ({ page }) => {});",
    'test.afterEach(cleanup);',
  ];
  check(blocks.join('\n'), blocks.join('\n\n'), 'check-box.spec.ts');
});

it('separates Vitest hooks and cases inside a suite', () => {
  const blocks = [
    'beforeAll(setup);',
    'beforeEach(reset);',
    "it('runs', run);",
    'afterAll(cleanup);',
  ];
  const wrap = (gap) => "describe('suite', () => {\n  " + blocks.join(gap + '  ') + '\n});';
  check(wrap('\n\n\n'), wrap('\n\n'), 'suite.test.ts');
  check(wrap('\n'), wrap('\n\n'), 'suite.test.ts');
});

it('leaves runtime annotations, steps and unrelated calls alone', () => {
  const source = [
    "test('a', run);",
    "test.skip(isWindows, 'unsupported');",
    "test.step('step', run);",
    "test('b', run);",
    'pattern.test(value);',
    "it('c', run);",
    'router.afterEach(cleanup);',
  ].join('\n');
  check(source, source, 'ui.spec.ts');
});

it('separates element registration and global typings with one blank line', () => {
  const registration =
    "if (!customElements.get('np-item')) {\n  customElements.define('np-item', Item);\n}";
  const types =
    "/** Element types */\ndeclare global {\n  interface HTMLElementTagNameMap {\n    'np-item': Item;\n  }\n}";
  const expected = registration + '\n\n' + types;
  check(registration + '\n' + types, expected, 'src/components/item/index.ts');
  check(registration + '\n\n\n' + types, expected, 'src/components/item/index.ts');
});

it('separates code and typings in either order without splitting consecutive declarations', () => {
  const code = 'const item = makeItem();\nregister(item);';
  const types =
    'export interface Item {}\nexport type Items = Item[];\ndeclare const names: string[];';
  const view = 'export class View {}';
  check([code, types, view].join('\n'), [code, types, view].join('\n\n'));
  const ambient = 'declare module "items" {\n  interface Item {}\n  const item: Item;\n}';
  check(ambient, ambient);
});

it('keeps type imports and re-exports grouped and separates local types from code', () => {
  const source =
    "import type { A } from './a';\nimport './init';\n\nexport type { A };\nexport * from './b';";
  check(source, source);
  const local = 'function load() {\n  type Key = string;\n  const key: Key = read();\n}';
  check(local, local.replace(';\n  const', ';\n\n  const'));
});

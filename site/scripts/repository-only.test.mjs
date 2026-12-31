import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withoutRepositoryOnly } from './repository-only.mjs';

const note = '<!-- repository-only -->\n\n_Written with AI._\n\n<!-- /repository-only -->\n';

test('a page without the markers is left as it is', () => {
  const page = '# Guide\n\nA chapter.\n\n\n```\ntwo blank lines above stay\n```\n';
  assert.equal(withoutRepositoryOnly(page, 'docs/guide/README.md'), page);
});

test('a block at the end of a page goes, with the blank line before it', () => {
  assert.equal(
    withoutRepositoryOnly(`# Guide\n\nA chapter.\n\n${note}`, 'docs/guide/README.md'),
    '# Guide\n\nA chapter.\n',
  );
});

test('a block between two paragraphs leaves one blank line between them', () => {
  assert.equal(
    withoutRepositoryOnly(`Before.\n\n${note}\nAfter.\n`, 'docs/guide/README.md'),
    'Before.\n\nAfter.\n',
  );
});

test('each of two blocks goes, and what is between them stays', () => {
  assert.equal(
    withoutRepositoryOnly(`${note}\nBetween.\n\n${note}`, 'docs/guide/README.md'),
    '\nBetween.\n',
  );
});

test('a block that ends the file without a line break goes too', () => {
  assert.equal(
    withoutRepositoryOnly(`Before.\n\n${note.trimEnd()}`, 'docs/guide/README.md'),
    'Before.\n',
  );
});

test('a marker without its other half is an error that names the file', () => {
  assert.throws(
    () => withoutRepositoryOnly('Before.\n\n<!-- repository-only -->\n\nA note.\n', 'docs/a.md'),
    /docs\/a\.md: <!-- repository-only --> without its other half/,
  );
  assert.throws(
    () => withoutRepositoryOnly('A note.\n\n<!-- /repository-only -->\n', 'docs/a.md'),
    /docs\/a\.md: <!-- \/repository-only --> without its other half/,
  );
});

test('a marker inside a line is not a marker, and is an error rather than a silent miss', () => {
  assert.throws(
    () =>
      withoutRepositoryOnly(
        'Text <!-- repository-only --> a note <!-- /repository-only -->\n',
        'docs/a.md',
      ),
    /docs\/a\.md/,
  );
});

test('an opening marker that is never closed is an error, though a whole block follows it', () => {
  assert.throws(
    () =>
      withoutRepositoryOnly(
        `A.\n\n<!-- repository-only -->\n\nFor the site.\n\n${note}\nEnd.\n`,
        'docs/a.md',
      ),
    /docs\/a\.md: <!-- repository-only --> without its other half/,
  );
});

test('a block goes from a file with Windows line endings too', () => {
  assert.equal(
    withoutRepositoryOnly(
      `Before.\r\n\r\n${note.replaceAll('\n', '\r\n')}\r\nAfter.\r\n`,
      'docs/a.md',
    ),
    'Before.\r\n\r\nAfter.\r\n',
  );
});

test('with Windows line endings and no blank line before the block, no carriage return is left alone', () => {
  assert.equal(
    withoutRepositoryOnly(`Before.\r\n${note.replaceAll('\n', '\r\n')}After.\r\n`, 'docs/a.md'),
    'Before.\r\nAfter.\r\n',
  );
});

test('a marker line in a code block is a marker like any other', () => {
  assert.equal(withoutRepositoryOnly(`\`\`\`md\n${note}\`\`\`\n`, 'docs/a.md'), '```md\n```\n');
});

test('a marker indented in a code block is an error too: a page cannot show the markers', () => {
  const page = '```md\n  <!-- repository-only -->\n  A note.\n  <!-- /repository-only -->\n```\n';
  assert.throws(() => withoutRepositoryOnly(page, 'docs/a.md'), /docs\/a\.md/);
});

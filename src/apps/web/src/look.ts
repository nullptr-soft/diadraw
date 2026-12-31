import document from './look.draw?raw';
import type { Tutorial } from './tutorials';

/**
 * Make it yours: the fifth tutorial (docs/design/onboarding.md). Its practice diagram is a shop
 * with two databases and two systems outside it, drawn flat in one view. Its text begins with a
 * `style` block for the tag `external`, which only the Bank has. The steps give a kind a look,
 * hand the tag's look to the Mail, and pick a theme: a look for a kind, for the elements you
 * choose, and for the whole diagram.
 *
 * The steps name a kind, a tag and a theme, and each is done by any other that shows as much: a
 * block for another kind that some element has, a tag that gives its element a look, any theme
 * that looks otherwise. Their words hold for all of them: a block for `system` leaves the Bank
 * grey, since its tag's block wins over the kind's, and the words for a kind say so.
 */

/** What a kind's block does, said after every way the first step gets done. */
const KIND =
  'Every element of that kind takes its look, and so does one you add later. Only the look of a tag the element has, or of the element itself, wins over it.';

/** What a tag does, said after every way the second step gets done. */
const TAG =
  'The tag is part of the element in the text, and whatever has a tag takes its look, of any kind.';

/** What a theme leaves alone, said after every way the third step gets done. */
const THEME =
  'A theme sets the background, the fonts and the colours every kind starts with. Your `style` blocks win over it, so what you styled stays as you made it.';

export const LOOK: Tutorial = {
  id: 'look',
  title: 'Make it yours',
  about: 'Colouring a kind, styling by a tag, picking a theme',
  name: 'Shop look',
  document,
  steps: [
    {
      title: 'Colour a kind',
      by: 'text',
      task: 'The text begins with a `style` block: it says how everything tagged `external` looks. Add one for a kind on a line of its own under it: `style database { fill teal }`.',
      done: `You wrote the block \`{written}\`. ${KIND}`,
      // By the Styles of the properties panel, or by Show me: the same words hold for both.
      doneOther: `DiaDraw wrote the block \`{written}\`. ${KIND}`,
      doneShown: `DiaDraw wrote the block \`{written}\`. ${KIND}`,
      doneAhead: `The text has the block \`{written}\`. ${KIND}`,
      doneNote:
        'A colour is a web colour name, such as `teal`, or a hex code in quotes. More keys fit in the same braces: `stroke` colours the outline and `fontColor` the text.',
      needs: { elements: ['db'] },
      check: { kind: 'kind-styled' },
      demo: { kind: 'style-kind', of: 'database', style: { fill: 'teal' } },
      rings: [{ kind: 'style', tag: 'external' }],
    },
    {
      title: 'Style by a tag',
      by: 'text',
      task: '**Bank** is grey and dashed because it has the tag `external`, which the first block styles. Mail is outside the shop too: in the text, add `tag "external"` after `"Mail"`.',
      done: `The text says \`{written}\`, and the box took the look of the tag. ${TAG}`,
      // By the properties panel, or by Show me: the same words hold for both.
      doneOther: `DiaDraw wrote the tag: the text now says \`{written}\`, and the box took the look of the tag. ${TAG}`,
      doneShown: `DiaDraw wrote the tag: the text now says \`{written}\`, and the box took the look of the tag. ${TAG}`,
      doneAhead: `The text says \`{written}\`, and the box has the look of the tag. ${TAG}`,
      doneNote:
        'For a quick colour, select a box and open **Advanced** in **Properties**: each of its nine swatches writes a tag, such as `tag "blue"`, that every theme has a look for.',
      needs: { elements: ['mail'] },
      check: { kind: 'tag-given' },
      demo: { kind: 'tag', element: 'mail', tag: 'external' },
      rings: [{ kind: 'label', element: 'mail' }],
    },
    {
      title: 'Pick a theme',
      by: 'canvas',
      task: 'Now the whole diagram. Click an empty part of the canvas, open **Properties** and, under **General**, pick a theme in **Theme**, such as `sunset`.',
      note: 'Or type it as the first line of the text: `theme sunset`',
      done: `DiaDraw wrote \`{written}\` into the text and drew the diagram anew. ${THEME}`,
      doneOther: `You wrote \`{written}\`, and the canvas drew the diagram anew. ${THEME}`,
      doneAhead: `The text says \`{written}\`. ${THEME}`,
      doneNote:
        "Clearing **Theme** goes back to the default one. **This view's theme**, under **Advanced**, gives one view a theme of its own.",
      check: { kind: 'theme-changed' },
      demo: { kind: 'theme', theme: 'sunset' },
      // The field of the properties panel, which shows a ring only while the panel shows it.
      rings: [{ kind: 'control', id: 'style.theme' }],
    },
  ],
  finish: {
    title: 'That is how you make it yours',
    text: 'A `style` block gives a look to a kind or to a tag, a tag hands that look to the elements you choose, and a theme sets what you left alone. All of it is text you can read.',
    deeper: { label: 'Styles and themes', page: 'styles-and-themes' },
  },
};

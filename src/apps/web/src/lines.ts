import document from './lines.draw?raw';
import type { Tutorial } from './tutorials';

/**
 * Lines that say more: the fourth tutorial (docs/design/onboarding.md). Its practice diagram is
 * a shop that is moving from an old API to a new one, drawn flat in one view. The steps give a
 * line a label that says something, an arrow that says how it is meant, a look of its own, and
 * another element at its end.
 *
 * Every line has a label as the diagram opens, and each task points at one: a line is a hair's
 * breadth to click, and its label is not.
 */

/** What an arrow is, said after every way the second step gets done. */
const ARROWS =
  'The arrow says how a line is meant: `->>` is a flow that nobody waits for, drawn dashed.';

/** What a look of its own is made of, said after every way the third step gets done. */
const LOOK =
  'The line has a name, as in `{written}`, and the `style` block of that name says how it looks.';

export const LINES: Tutorial = {
  id: 'lines',
  title: 'Lines that say more',
  about: 'Labelling a line, changing its arrow and its look, moving its end',
  name: 'Shop lines',
  document,
  steps: [
    {
      title: 'Say what it does',
      by: 'canvas',
      task: 'The line from **API** to **Orders** only says `uses`. Double-click that label, type what the API does there, such as `saves orders`, and press Enter.',
      note: 'Or change it in the text: `api -> db "saves orders"`',
      done: 'DiaDraw wrote `{written}`. The label is part of the line in the text, after the element the line goes to.',
      doneOther:
        'You wrote `{written}`, and the canvas shows the label. The label is part of the line in the text, after the element the line goes to.',
      doneAhead:
        'The text says `{written}`, and the canvas shows the label. The label is part of the line in the text, after the element the line goes to.',
      doneNote: 'In the bar that appears by a selected line, **Edit label** does the same.',
      needs: { elements: ['api', 'db'], lines: [['api', 'db']], views: ['main'] },
      check: { kind: 'line-changed', what: 'label' },
      demo: { kind: 'label-line', line: ['api', 'db'], label: 'saves orders' },
      rings: [{ kind: 'line', line: ['api', 'db'], on: 'canvas', inView: 'main' }],
    },
    {
      title: 'Change its arrow',
      by: 'text',
      task: 'The API does not wait for the Mailer. In the text, change the `->` of `api -> mailer` to `->>`.',
      done: `The text says \`{written}\`, and the canvas drew the line anew. ${ARROWS}`,
      // By the properties panel, or by Show me: the same words hold for both.
      doneOther: `DiaDraw wrote \`{written}\` and drew the line anew. ${ARROWS}`,
      doneShown: `DiaDraw wrote \`{written}\` and drew the line anew. ${ARROWS}`,
      doneAhead: `The text says \`{written}\`. ${ARROWS}`,
      doneNote:
        '`<->` points both ways. For a selected line, **Arrow** in Properties switches between one way and both.',
      needs: { elements: ['api', 'mailer'], lines: [['api', 'mailer']] },
      check: { kind: 'line-changed', what: 'arrow' },
      demo: { kind: 'arrow', line: ['api', 'mailer'], as: 'async' },
      rings: [{ kind: 'line', line: ['api', 'mailer'], on: 'text' }],
    },
    {
      title: 'Give it a look of its own',
      by: 'canvas',
      task: 'The old API is on its way out. Click **writes**, the label of its line to Orders, choose **Style** in the bar that appears by it, and pick **Dotted** for **Line pattern**.',
      note: 'Further down, **Source** and **Target** pick what the line ends in: an open arrow, a diamond, a cross.',
      done: `${LOOK} DiaDraw names a line when you first style it, and writes the block at the top of the text.`,
      doneOther: `${LOOK} Styling a line on the canvas writes both for you.`,
      doneAhead: `${LOOK} DiaDraw names a line when you first style it.`,
      doneNote: 'The colour, the width and the routing of a line are in the same section.',
      needs: { elements: ['old', 'db'], lines: [['old', 'db']], views: ['main'] },
      check: { kind: 'line-changed', what: 'look' },
      // What Dotted writes: `dashed true` and `dashPattern "1 3"`.
      demo: { kind: 'style-line', line: ['old', 'db'], style: { dashed: '1', dashPattern: '1 3' } },
      rings: [{ kind: 'line', line: ['old', 'db'], on: 'canvas', inView: 'main' }],
    },
    {
      title: 'Move its end',
      by: 'canvas',
      task: 'The Web app should call the new API. Click **calls**, the label of its line to the Old API, then drag the circle at the arrowhead onto **API**.',
      note: 'Or change the name in the text: `web -> api "calls"`',
      done: 'The text now says `{written}`. Only the end changed: the label and all else the line says came along.',
      doneOther:
        'You wrote `{written}`, and the canvas moved the line. Dragging the circle at an end of a line changes that name for you.',
      doneAhead:
        'The text says `{written}`, and the canvas draws the line there. Dragging the circle at an end of a line changes that name for you.',
      doneNote: 'An end let go over empty canvas stays where it was.',
      needs: { elements: ['web', 'old', 'api'], lines: [['web', 'old']], views: ['main'] },
      check: { kind: 'end-moved' },
      demo: { kind: 'reconnect', line: ['web', 'old'], end: 'target', onto: 'api' },
      rings: [
        { kind: 'line', line: ['web', 'old'], on: 'canvas', end: 'target', inView: 'main' },
        { kind: 'box', element: 'api', inView: 'main' },
      ],
    },
  ],
  finish: {
    title: 'That is what a line can say',
    text: 'A line has a label, an arrow that says how it is meant, a look of its own when it needs one, and two ends you can move. All of it is text you can read.',
    deeper: { label: 'Relationships', page: 'relationships' },
  },
};

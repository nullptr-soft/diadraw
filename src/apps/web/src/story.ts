import document from './story.draw?raw';
import type { Tutorial } from './tutorials';

/**
 * Tell a story: the sixth tutorial (docs/design/onboarding.md). Its practice diagram is a shop
 * with one scenario, a checkout, and two views: the boxes and lines, which it opens on, and the
 * scenario as a sequence diagram. The scenario lacks a message and has two in the wrong order. The
 * steps open the diagram, draw the message, put the two in order and frame what only happens
 * sometimes.
 *
 * The scenario's view numbers its messages, so their order is there to see.
 */

/** Where a message is, said after every way the second step gets done. */
const MESSAGE =
  'It is one more step of the scenario. The lines of your other view stay as they were.';

/** What the order of the steps is, said after every way the third step gets done. */
const ORDER = 'A scenario happens in the order its steps are written, from top to bottom.';

/** What a frame is, said after every way the fourth step gets done. */
const FRAME = 'The diagram draws it as a box round the steps in its braces.';

export const STORY: Tutorial = {
  id: 'story',
  title: 'Tell a story',
  about: 'Opening a sequence diagram, adding a message, putting steps in order, framing them',
  name: 'Shop checkout',
  document,
  steps: [
    {
      title: 'Open the story',
      by: 'canvas',
      task: 'Boxes and lines say who talks to whom, not when. The model also has a scenario that does. Open the view picker and choose **checkout**.',
      done: 'This is a sequence diagram. Those who take part stand in a row, each with a dashed line down, and the messages between them happen from top to bottom.',
      doneNote:
        'In the text, `checkout = scenario` in the model holds the steps, and the view `of checkout` draws them.',
      needs: { views: ['checkout'], scenarios: ['checkout'] },
      check: { kind: 'view-shown', view: 'checkout' },
      demo: { kind: 'show-view', view: 'checkout' },
      rings: [{ kind: 'control', id: 'views' }],
    },
    {
      title: 'Add a message',
      by: 'canvas',
      task: 'Nobody tells the customer that it worked. Below the last arrow, drag from the dashed line under **Web app** to the one under **Customer**.',
      note: 'Or type it as the last step in the text: `web -> customer "thank you"`',
      done: `DiaDraw wrote \`{written}\` into the text. ${MESSAGE}`,
      doneOther: `You wrote \`{written}\`, and the diagram draws it. ${MESSAGE}`,
      doneAhead: `The scenario has the message \`{written}\`. ${MESSAGE}`,
      doneNote:
        'What a message says is in its quotes: change it in the text or, in Properties, under **Steps**. `-->` in place of `->` draws a reply.',
      needs: {
        elements: ['web', 'customer'],
        views: ['checkout'],
        scenarios: ['checkout'],
      },
      check: { kind: 'scenario-changed', scenario: 'checkout', what: 'message' },
      demo: {
        kind: 'add-steps',
        view: 'checkout',
        scenario: 'checkout',
        steps: ['web -> customer "thank you"'],
      },
      rings: [
        { kind: 'control', id: 'views', outsideView: 'checkout' },
        { kind: 'lifeline', element: 'web', inView: 'checkout' },
        { kind: 'lifeline', element: 'customer', inView: 'checkout' },
      ],
    },
    {
      title: 'Put it in order',
      by: 'canvas',
      task: 'The order is confirmed before the card is charged. Drag the message **confirm order** down, to below **charge card**.',
      note: 'Or move its line in the text.',
      done: `\`{written}\` now comes later in the text. ${ORDER}`,
      doneAhead: `The scenario has \`{written}\` further down than it was. ${ORDER}`,
      doneNote:
        'An end of a selected message drags onto another dashed line, and a box at the top drags sideways.',
      needs: {
        elements: ['api', 'mail', 'payments'],
        views: ['checkout'],
        scenarios: ['checkout'],
        messages: [
          { scenario: 'checkout', ends: ['api', 'mail'] },
          { scenario: 'checkout', ends: ['api', 'payments'] },
        ],
      },
      check: { kind: 'scenario-changed', scenario: 'checkout', what: 'order' },
      demo: {
        kind: 'move-message',
        view: 'checkout',
        message: { scenario: 'checkout', ends: ['api', 'mail'] },
        below: ['api', 'payments'],
      },
      rings: [
        { kind: 'control', id: 'views', outsideView: 'checkout' },
        {
          kind: 'message',
          message: { scenario: 'checkout', ends: ['api', 'mail'] },
          inView: 'checkout',
        },
      ],
    },
    {
      title: 'Frame what may happen',
      by: 'text',
      task: 'A customer may think twice. In the text, on a new line under the last step of the scenario, type `opt "cancelled" { customer -> web "cancel order" }`.',
      // Whoever wrote the frame: one that the person opened in the text may get its step on the
      // diagram, and one that Add in the Steps panel wrote may get it in the text.
      done: `The scenario has the frame \`{written}\`. ${FRAME}`,
      doneShown: `DiaDraw wrote the frame \`{written}\`. ${FRAME}`,
      doneNote:
        '`opt` holds what happens only sometimes. `alt` with `else` holds one way or another, and `loop` what is repeated.',
      needs: {
        elements: ['web', 'customer'],
        views: ['checkout'],
        scenarios: ['checkout'],
      },
      check: { kind: 'scenario-changed', scenario: 'checkout', what: 'frame' },
      demo: {
        kind: 'add-steps',
        view: 'checkout',
        scenario: 'checkout',
        steps: ['opt "cancelled"', 'customer -> web "cancel order"'],
      },
      rings: [{ kind: 'last-step', scenario: 'checkout' }],
    },
  ],
  finish: {
    title: 'That is how you tell a story',
    text: 'A scenario is part of the model, like the boxes and lines it is told with, and a view of it draws its steps from top to bottom. **New sequence diagram…** in the view picker starts one of your own.',
    deeper: { label: 'Steps of a sequence diagram', page: 'scenario-steps' },
  },
};

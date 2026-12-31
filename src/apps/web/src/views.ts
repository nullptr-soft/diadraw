import type { Tutorial } from './tutorials';
import document from './views.draw?raw';

/**
 * One model, many views: the second tutorial (docs/design/onboarding.md). Its practice diagram is
 * a shop made of parts, with one view that draws the shop as a box. The steps give it a second
 * view, choose what that view draws, and take a box out of one view while the model keeps it.
 */

/**
 * The view the first step makes, as Show me writes it. The second step needs a view of the shop,
 * so Put it back adds this one for a person who skipped the first.
 */
const INSIDE = `
view inside of shop {
  include **
}
`;

export const VIEWS: Tutorial = {
  id: 'views',
  title: 'One model, many views',
  about: 'Adding a view, choosing what it shows, removing a box from one view only',
  name: 'Shop views',
  document,
  adds: INSIDE,
  steps: [
    {
      title: 'Add a view',
      by: 'text',
      task: 'At the end of the text, type `view inside of shop { include ** }`. Then choose **inside** in the view picker.',
      // Typed and then chosen, or written by Open inside: the same words hold for both.
      done: 'A second picture of the same model: `{written}` looks inside the shop. A view only picks what to draw, so the model did not change.',
      // Show me adds the view, or only chooses one the person typed: the words hold for both.
      doneShown:
        'The text now has `{written}`, and the view picker shows it: a second picture of the same model. A view only picks what to draw, so the model did not change.',
      doneAhead:
        'The text has `{written}`: a second picture of the same model. A view only picks what to draw, so the model did not change.',
      needs: { elements: ['shop'] },
      check: { kind: 'view-added', of: 'shop' },
      demo: { kind: 'add-view', view: 'inside' },
      rings: [{ kind: 'control', id: 'views' }],
    },
    {
      title: 'Choose what it shows',
      by: 'text',
      task: 'In the text, change that view’s `include **` to `include *`, and watch the canvas.',
      // The step is done by any change to the lists, so the words hold whatever `{written}` is.
      done: 'The view now says `{written}`, and the canvas drew it again. In a view of the shop, `*` picks what is inside it, and `**` adds the shop’s outline and its neighbours.',
      doneShown:
        'DiaDraw changed the line to `{written}`, and the canvas drew the view again. In a view of the shop, `*` picks what is inside it, and `**` adds the shop’s outline and its neighbours.',
      doneAhead:
        'The view says `{written}`. In a view of the shop, `*` picks what is inside it, and `**` adds the shop’s outline and its neighbours.',
      doneNote:
        'Each view has an `include` line of its own. The **View** section of the properties panel writes it too.',
      needs: { elements: ['shop'], views: [{ of: 'shop' }] },
      check: { kind: 'selection-changed', view: { of: 'shop' } },
      demo: { kind: 'select', view: { of: 'shop' }, include: ['*'] },
      rings: [{ kind: 'selectors', view: { of: 'shop' } }],
    },
    {
      title: 'Remove a box from one view',
      by: 'canvas',
      task: 'Choose **overview** in the view picker. Then right-click **Payments** and choose **Remove from this view**.',
      note: 'Or in the text: delete `payments` from the `include` line of `view overview`.',
      done: 'Payments left this view, which now says `{written}`. The model still has it, and any view can show it.',
      doneOther:
        'You wrote `{written}`, and Payments left this view. The model still has it, and any view can show it.',
      doneAhead:
        'This view says `{written}` and leaves Payments out. The model still has it, and any view can show it.',
      doneNote: '**Delete** would take it out of the model, and so out of every view.',
      needs: { elements: ['payments'], views: ['overview'] },
      check: { kind: 'left-out', view: 'overview', element: 'payments' },
      demo: { kind: 'leave-out', view: 'overview', element: 'payments' },
      rings: [
        { kind: 'control', id: 'views', outsideView: 'overview' },
        { kind: 'box', element: 'payments', inView: 'overview' },
      ],
    },
  ],
  finish: {
    title: 'That is how views work',
    text: 'A view picks what to draw with `include` and `exclude`. Adding a view, narrowing it or taking a box out of it never changes the model.',
    deeper: { label: 'What a view shows', page: 'what-a-view-shows' },
  },
};

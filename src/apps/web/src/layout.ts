import document from './layout.draw?raw';
import type { Tutorial } from './tutorials';

/**
 * Steer the layout: the third tutorial (docs/design/onboarding.md). Its practice diagram is a
 * shop drawn flat, six boxes in one view that DiaDraw lays out. The steps turn the way the view
 * flows, place a box by its neighbours with a drag, and choose the order of two boxes that
 * share a layer. The tour's third step is the plain drag, which pins a point.
 *
 * The view has no `layout` line as it opens: the core writes no default, so a view that Put it
 * back adds, or one turned back to flow down, has none either, and the first step's words hold
 * for all of them.
 */

/** What the first step says when DiaDraw wrote the direction: for the panel, or for Show me. */
const TURNED =
  'DiaDraw wrote `{written}` into the view and laid the diagram out again, flowing that way. One line turned it.';

export const LAYOUT: Tutorial = {
  id: 'layout',
  title: 'Steer the layout',
  about: 'Turning the flow, placing a box by its neighbours, choosing the order in a layer',
  name: 'Shop layout',
  document,
  steps: [
    {
      title: 'Turn the flow',
      by: 'text',
      task: 'DiaDraw placed every box, and the view flows down. To turn it, add a line to the view in the text, under `include *`: `layout direction right`.',
      note: 'Or click an empty part of the canvas, open **Properties** and choose **Right** under **Direction**.',
      // Done by any other direction too, so the words hold whatever `{written}` says.
      done: 'The view now says `{written}`, and DiaDraw laid the diagram out again, flowing that way. One line turned it.',
      // By the Direction of the properties panel, or by Show me: the same words hold for both.
      doneOther: TURNED,
      doneShown: TURNED,
      doneAhead:
        'The view says `{written}`, and the diagram is laid out flowing that way. One line turns it.',
      doneNote:
        'The directions are `down`, `right`, `up` and `left`. Without the line, a view flows down.',
      needs: { views: ['main'] },
      check: { kind: 'direction-changed' },
      demo: { kind: 'turn', view: 'main', direction: 'right' },
      // The line the new one goes under, a `layout` line the view has by then, and the field of
      // the properties panel, which shows a ring only while the panel shows the field.
      rings: [
        { kind: 'selectors', view: 'main' },
        { kind: 'layout', view: 'main' },
        { kind: 'control', id: 'style.direction' },
      ],
    },
    {
      title: 'Place a box by its neighbours',
      by: 'canvas',
      task: 'Payments is no database. Hold {alt} and drag **Payments** to just under **API**. A label on the box says what letting go will write.',
      note: 'Or type it in the view: `align api payments`',
      // The line is the core's choice, by where the box lands: an `align`, an `order` or a `pin`
      // beside a box. The words hold for each.
      done: 'DiaDraw wrote `{written}`. The line names boxes, not a point on the canvas, so it still holds when the diagram grows or its flow turns.',
      doneOther:
        'You wrote `{written}`, and the layout follows it. The line names boxes, not a point on the canvas, so it still holds when the diagram grows or its flow turns.',
      doneAhead:
        'The view says `{written}`. The line names boxes, not a point on the canvas, so it still holds when the diagram grows or its flow turns.',
      doneNote:
        'Where the box lands decides the line: `align`, `order` or `pin`. A drag without {alt} writes `pin … at`, a point.',
      needs: { elements: ['api', 'payments'], views: ['main'] },
      check: { kind: 'hint-added', kinds: ['align', 'order', 'pin', 'pinEnd'] },
      demo: { kind: 'place', element: 'payments', below: 'api', view: 'main' },
      rings: [
        { kind: 'box', element: 'payments', inView: 'main' },
        { kind: 'box', element: 'api', inView: 'main' },
      ],
    },
    {
      title: 'Choose the order',
      by: 'canvas',
      task: 'Orders and Cache share a layer, which is a column while the view flows right. Hold {alt} and drag **Cache** past **Orders**, staying in the layer.',
      note: 'Or type it in the view: `order cache db`',
      done: 'DiaDraw wrote `{written}`: the boxes of one layer, in the order you want them. Everything you left open is still laid out for you.',
      doneOther:
        'You wrote `{written}`: the boxes of one layer, in the order you want them. Everything you left open is still laid out for you.',
      doneAhead:
        'The view says `{written}`: the boxes of one layer, in the order they are drawn. Everything left open is still laid out for you.',
      doneNote: 'Undo takes a line back, and so does deleting it from the text.',
      needs: { elements: ['db', 'cache'], views: ['main'] },
      check: { kind: 'hint-added', kinds: ['order'] },
      demo: { kind: 'place', element: 'cache', past: 'db', view: 'main' },
      rings: [
        { kind: 'box', element: 'cache', inView: 'main' },
        { kind: 'box', element: 'db', inView: 'main' },
      ],
    },
  ],
  finish: {
    title: 'That is how you steer a layout',
    text: 'The `layout` line says how a view is laid out and which way it flows. `align`, `order` and `pin` place boxes by their neighbours, and DiaDraw lays out the rest.',
    deeper: { label: 'Layouts', page: 'layouts' },
  },
};

import document from './tour.draw?raw';
import type { Tutorial } from './tutorials';

/**
 * The tour: DiaDraw in four steps, in a small practice diagram (docs/design/onboarding.md). Its
 * steps follow what the README says DiaDraw is: write diagrams as text, draw them on a canvas,
 * steer the layout, one model with many views.
 */
export const TOUR: Tutorial = {
  id: 'tour',
  title: 'Take the tour',
  about: 'Text and canvas edit one model',
  name: 'First diagram',
  document,
  steps: [
    {
      title: 'Write it',
      by: 'text',
      task: 'In the text, change **"Shop"** to the name of a shop you know, and watch the canvas.',
      done: 'The box changed as you typed. The text is the diagram: it is the file DiaDraw saves.',
      doneOther:
        'You renamed the box, and the text changed with it. The text is the diagram: it is the file DiaDraw saves.',
      doneShown:
        'The text now says `{written}`, and the box changed with it. The text is the diagram: it is the file DiaDraw saves.',
      doneAhead:
        'The text says `{written}`, and so does the box. The text is the diagram: it is the file DiaDraw saves.',
      needs: { elements: ['shop'] },
      check: { kind: 'label-changed' },
      demo: { kind: 'rename', element: 'shop', name: 'Bookshop' },
      rings: [{ kind: 'label', element: 'shop' }],
    },
    {
      title: 'Draw it',
      by: 'canvas',
      task: 'On the canvas, click the shop, then drag its round handle onto **Payments**.',
      note: 'Or type it: `shop -> payments`',
      done: 'DiaDraw wrote `{written}` for you. Every edit on the canvas is a small edit of the text.',
      doneOther:
        'You wrote `{written}`, and the canvas drew the line. A drag from the round handle writes the same text.',
      doneAhead:
        'The text has `{written}`, and the canvas draws the line. A drag from the round handle writes that same text.',
      needs: { elements: ['shop', 'payments'] },
      check: { kind: 'relationship-added', between: ['shop', 'payments'] },
      demo: { kind: 'connect', from: 'shop', to: 'payments' },
      rings: [
        { kind: 'handle', element: 'shop' },
        { kind: 'box', element: 'payments' },
      ],
    },
    {
      title: 'Steer it',
      by: 'canvas',
      task: 'DiaDraw placed the boxes. Drag **Payments** to where you want it.',
      note: 'Hold {alt} while you drag to place it by its neighbours instead.',
      done: 'It stays there, by one line in this view: `{written}`. The rest is still laid out for you.',
      doneOther:
        'You wrote `{written}`, and the layout follows it. The rest is still laid out for you.',
      doneNote:
        'A plain drag pins the exact spot. A drag with {alt} places a box by its neighbours, which holds as the diagram grows.',
      needs: { elements: ['shop', 'payments'], views: ['overview'] },
      check: { kind: 'hint-added' },
      demo: { kind: 'move', element: 'payments', below: 'shop', view: 'overview' },
      rings: [{ kind: 'box', element: 'payments' }],
    },
    {
      title: 'Look inside',
      by: 'canvas',
      task: 'This picture is one view of the model. Open the view picker and choose **inside**.',
      done: 'Same model, another picture: what the shop is made of, and what it talks to.',
      doneNote:
        'A name or a line belongs to the model: change it in one view and every view shows the change.',
      needs: { views: ['inside'] },
      check: { kind: 'view-shown', view: 'inside' },
      demo: { kind: 'show-view', view: 'inside' },
      rings: [{ kind: 'control', id: 'views' }],
    },
  ],
  finish: {
    title: 'That is DiaDraw',
    text: 'Text and canvas edit one model, the layout takes hints, and each view is one picture of it. Undo covers both sides.',
    starts: true,
  },
  offer: {
    title: 'New to DiaDraw?',
    text: {
      welcome: 'Learn it by doing: four steps, about two minutes, in a small practice diagram.',
      // A share link opens a copy: nothing done here reaches whoever sent it. The tour leaves
      // the person's diagram for its own, and the line says so.
      link: 'This is your own copy, safe to change. The tour teaches the app in about two minutes, in a practice diagram.',
      // True beside any diagram: these words also take the place of the others once the person
      // opens another document.
      file: 'The tour teaches it in about two minutes, in a practice diagram of its own.',
    },
    start: 'Start the tour',
    take: 'Take the tour',
  },
};

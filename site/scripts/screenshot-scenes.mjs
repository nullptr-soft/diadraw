// The pictures of the app in the guide, each a scene that scripts/screenshots.mjs takes and
// saves as docs/guide/images/<name>.png. A scene is:
//
//   name      the picture's file name, and the name to pass to `npm run screenshots -- <name>`
//   about     what the picture shows, for whoever takes it again
//   document  the DiaDraw text the app opens on; without one, the app as it first opens
//   steps     what a person does to reach the state, with Playwright's page; `control(id)` finds
//             a control by its automation id (tools/automation/ids.json), as the end-to-end tests
//             do. What has no id is found by an attribute the app's own tests use, not by its
//             text, which a translation or a rewording changes
//   size      the window's width and height in CSS pixels, where the usual one is too small
//   labels    the parts to number in the picture, from 1 in their order: `on` is a part's
//             selector, `x` and `y` where the disc's middle is in it, from 0 to 1 (its middle
//             without them)
//   clip      a selector of the one element to show, by an automation id where it can be (the
//             Add shape dialog is the one that holds the search field); without one, the whole
//             window
//
// A page uses a picture as `![what it shows](images/<name>.png)`, from docs/guide/.

/**
 * The shop of docs/guide/canvas-tutorial.md at the points its pictures show, as the canvas writes
 * it: the names are the ones the canvas gives. A scene opens on one of these, and its `steps` do
 * the gesture the picture is about, or only select what the step has made. Nothing compares these
 * texts with what the gestures write: follow the page once when the canvas writes differently.
 */
const shop = {
  named: `model {
  person1 = person "Customer"
  system1 = system "Shop"
}
`,
  connected: `model {
  person1 = person "Customer"
  system1 = system "Shop"
  person1 -> system1
}
`,
  opened: `model {
  person1 = person "Customer"
  system1 = system "Shop" {
    container1 = container "Web app"
    container2 = container "API"
    database1 = database "Orders DB"
  }
  person1 -> system1 "buys from"
}

view default {
  include *
}

view system1 of system1 {
  include *
}
`,
  linked: `model {
  person1 = person "Customer"
  system1 = system "Shop" {
    container1 = container "Web app"
    container2 = container "API"
    database1 = database "Orders DB"
  }
  person1 -> system1 "buys from"
  system1.container1 -> system1.container2
  system1.container2 -> system1.database1
}

view default {
  include *
}

view system1 of system1 {
  include *
}
`,
  moved: `model {
  person1 = person "Customer"
  system1 = system "Shop" {
    container1 = container "Web app"
    container2 = container "API"
    database1 = database "Orders DB"
  }
  person1 -> system1 "buys from"
  system1.container1 -> system1.container2
  system1.container2 -> system1.database1
}

view default {
  include *
}

view system1 of system1 {
  include *
  pin system1.database1 at 200, 89
}
`,
};

/** The middle of a part of the page. A straight line is as thin as nothing, so Playwright's own click calls it hidden. */
const middle = (part) =>
  part.evaluate((element) => {
    const { x, y, width, height } = element.getBoundingClientRect();
    return { x: x + width / 2, y: y + height / 2 };
  });

/** Draws the shop's inside, the view that Open inside makes. */
async function showInside({ page, control }) {
  await control('views').click();
  await page.locator('[data-action="view"][data-value="system1"]:visible').click();
  await control('item.system1.container2').waitFor();
}

export const scenes = [
  {
    name: 'first-open',
    about: 'The app as it first opens: the Welcome document as text and on the canvas',
  },
  {
    name: 'add-shape',
    about: 'Add shape, opened from the toolbar over the canvas, with the Flowchart library chosen',
    document: `import "flowchart" as fc

model {
  order = start "Order placed"
  stock = decision "In stock?"
  ship = process "Ship it"
  order -> stock
  stock -> ship "yes"
}
`,
    steps: async ({ page, control }) => {
      await control('add').click();
      await page.locator('[data-gallery="flowchart"]').click();
    },
    clip: 'dialog:has([id="add-search"])',
  },
  {
    name: 'window',
    about: "The app's window with its parts numbered, a box selected and Properties open",
    size: { width: 1180, height: 700 },
    document: `model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    orders = container "Orders"
    db = database "Orders DB"
  }

  shop.web -> shop.orders "places"
  shop.orders -> shop.db "saves"
  customer -> shop.web
}

view inside {
  include *
}

view context {
  include customer shop
}
`,
    steps: async ({ page, control }) => {
      await control('item.shop.orders').click();
      await page.keyboard.press('Control+Alt+KeyB');
      await control('inspector').waitFor();
    },
    labels: [
      { on: '[id="tab.view"]', y: 1.4 },
      { on: '.workspace', x: 1.08 },
      { on: '[id="action.present"]', x: -0.55 },
      { on: 'dd-text', x: 0.88, y: 0.72 },
      { on: 'dd-text .status', x: 0.5 },
      { on: '.toolbar [data-action="redo"]', x: 1.5 },
      { on: '#add', x: 1.18 },
      { on: '#views', x: -0.15 },
      { on: '#canvas', x: 0.1, y: 0.12 },
      { on: '.zoom-control', x: 1.1 },
      { on: '.grid-control', x: -0.5 },
      { on: '.properties .panel-head strong', x: 1.3 },
    ],
  },
  {
    name: 'tutorial-shapes',
    about: 'The canvas tutorial, step 1: two boxes added and named, the second one selected',
    document: shop.named,
    steps: ({ control }) => control('item.system1').click(),
  },
  {
    name: 'tutorial-connect',
    about: 'Step 2: the round handle to drag from and the box to drop on, numbered',
    document: shop.named,
    steps: async ({ control }) => {
      await control('item.person1').click();
      await control('connect-handle').waitFor();
    },
    labels: [
      { on: '[id="connect-handle"]', y: 2.4 },
      { on: '[id="item.system1"]', x: 1.2 },
    ],
  },
  {
    name: 'tutorial-label',
    about: 'Step 3: the label of the line, being typed',
    document: shop.connected,
    steps: async ({ page, control }) => {
      const { x, y } = await middle(control('item.person1->system1'));
      await page.mouse.dblclick(x, y);
      await page.keyboard.type('buys from');
    },
  },
  {
    name: 'tutorial-inside',
    about: 'Step 4: the inside of the shop, a view of its own, with its three parts',
    document: shop.opened,
    steps: showInside,
  },
  {
    name: 'tutorial-move',
    about: 'Step 5: the database on its way to the right of the API, lined up with it',
    document: shop.linked,
    steps: async ({ page, control }) => {
      await showInside({ page, control });
      const from = await middle(control('item.system1.database1'));
      const beside = await middle(control('item.system1.container2'));
      await page.mouse.move(from.x, from.y);
      await page.mouse.down();
      await page.mouse.move(beside.x + 95, (from.y + beside.y) / 2, { steps: 5 });
      await page.mouse.move(beside.x + 190, beside.y, { steps: 5 });
    },
  },
  {
    name: 'tutorial-colour',
    about: 'Step 6: the database selected, and the colours that Fill offers',
    document: shop.moved,
    steps: async ({ page, control }) => {
      await showInside({ page, control });
      await control('item.system1.database1').click();
      await page.locator('.toolbar [data-action="properties-panel"]').click();
      await page.locator('.properties .dd-well').first().click();
    },
  },
];

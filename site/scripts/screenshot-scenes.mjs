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
//   clip      a selector of the one element to show, by an automation id where it can be (the
//             Add shape dialog is the one that holds the search field); without one, the whole
//             window
//
// A page uses a picture as `![what it shows](images/<name>.png)`, from docs/guide/.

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
];

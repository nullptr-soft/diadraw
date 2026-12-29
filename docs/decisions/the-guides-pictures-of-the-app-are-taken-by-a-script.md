# The guide's pictures of the app are taken by a script

- **A picture of the app in the guide is a scene that a script plays** in the built web app
  (`site/scripts/screenshots.mjs`, the scenes in `site/scripts/screenshot-scenes.mjs`): the
  document the app opens on, what a person does to reach the state, and the element to show.
  The guide had no picture of the app at all, so a page about the canvas described it in words
  alone. A picture taken by hand is not taken again when the app changes; a scene is one command.
- **The pictures are committed** (`docs/guide/images/`), not taken when the website is built. A
  page then shows them on GitHub as well as on the website, a pull request shows the picture it
  adds or changes, and publishing the website does not depend on driving the app: a control
  that moved would otherwise stop the deploy of the site and of the app with it. The cost is that
  a picture can fall behind the app until someone takes it again, and each new version of a
  picture stays in the repository's history.
- **A picture that is missing stops the website's build**, with the file that shows it, as a
  picture kept outside `docs/guide/images/` does: the page would have a broken image. A
  translation is the exception. A pull request that renames or removes a picture does not edit
  the translations, which follow in a pull request of their own, so a translated page that still
  shows the old picture goes without it, with a warning, until it is translated again.
- **A picture is the same from run to run**, so `npm run screenshots -- --check` and
  `git status` say which pictures a change to the app altered. The version beside the app's name
  is left out, with the room it takes, so that a release does not move the menus by the width
  of a digit. The text cursor and the animations are off, in the source pane and the canvas too,
  and the app is served from the disk with the network closed. Fonts differ between systems, so
  the pictures are taken in one kind of place, a cloud session.
- **A picture is saved with a palette of 256 colours**, about a third of the size of the same
  PNG in full colour, and looks the same: the app is drawn in few flat colours. It is taken at
  two device pixels per CSS pixel, so it is sharp on a high-density screen, and Astro serves it
  to the page as WebP.
- **A scene finds a control by its automation id** (`tools/automation/ids.json`), as the
  end-to-end tests do, and waits for the app as they wait. What has no id it finds by an id
  inside it (the Add shape dialog is the one with the search field) or by an attribute the app's
  own tests use (a library's tab), and not by its text, which a rewording changes. It drives
  Playwright itself and not the end-to-end runner: the runner's commands are the shared
  scenarios' language, made to compare logs across apps, and a scene needs only a few clicks
  and the picture.
- **Taking a picture again is by hand.** Nothing fails when a picture is out of date. A rule
  that a change to the app's look runs `npm run screenshots -- --check`, or a weekly job that
  does, would close that gap.

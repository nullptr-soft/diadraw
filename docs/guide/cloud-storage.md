# Google Drive and OneDrive

DiaDraw opens and saves diagrams in Google Drive and OneDrive, in the web app and in the desktop
app on macOS, Linux and Windows. A diagram saved from one app opens in the others, because they
all use the same place in each service.

## Where a diagram can live

**File ▸ Open…** and **File ▸ Save as…** show a tile for each place:

| Place             | What it holds                                                                     |
| ----------------- | --------------------------------------------------------------------------------- |
| **This browser**  | Diagrams in the browser's own storage. Clearing the site's data deletes them      |
| **This computer** | A `.draw` file on disk. The tile reads **This tablet** or **This phone** on those |
| **Google Drive**  | `.draw` files in My Drive, after a sign-in                                        |
| **OneDrive**      | `.draw` files in the **Apps › DiaDraw** folder, after a sign-in                   |
| **URL**           | The web address of a `.draw` file, or a share link. In **Open…** only             |

## Signing in

Pick **Google Drive** or **OneDrive** in either dialog, then choose **Sign in to Google Drive**
(or **Sign in to OneDrive**). The service's own sign-in page opens: in a popup in the web app, in
your browser in the desktop app. **Sign out** then appears in its place.

| App         | How long the sign-in lasts                                             |
| ----------- | ---------------------------------------------------------------------- |
| Web app     | For the browser tab. A reload stays signed in; closing the tab ends it |
| Desktop app | Until the window closes. Each window signs in for itself               |

## Opening a diagram

1. Choose **File ▸ Open…** and pick the place.
2. Under **Saved diagrams**, click the diagram's name. The newest is first.

The diagram replaces the one being edited, so **Open…** first asks about unsaved changes.

In the desktop app, **Open…** shows this dialog only in a new, untouched window. In a window that
already holds a diagram, it picks a `.draw` file from disk for a new window. So to open a diagram
from a service there, choose **File ▸ New** first.

## Saving a diagram

1. Choose **File ▸ Save as…**.
2. Type the **Diagram name** and pick the place under **Save to**.
3. Choose **Save**.

The button reads **Replace** when the place already has a diagram of that name, and DiaDraw asks
before it overwrites another diagram.

From then on, **File ▸ Save** (Ctrl+S, ⌘S on a Mac) saves back to the same diagram in that place.
If the sign-in has run out by then, the **Save as** dialog opens on that service. Sign in again,
then save once more.

## Renaming and deleting

In **File ▸ Open…**, each diagram in the list has two buttons:

| Button     | What it does                                                                        |
| ---------- | ----------------------------------------------------------------------------------- |
| **Rename** | Turns the name into a field. Press Enter to rename, or Escape to keep the old name  |
| **Delete** | Asks first, then moves the diagram to the service's trash, where it can be restored |

The trash is the Google Drive trash or the OneDrive recycle bin. **This browser** has none, so a
diagram deleted there is gone.

Deleting the diagram that is open leaves its text in the editor, unsaved.

## Sharing a copy by link

1. Choose **File ▸ Share link**.
2. Choose **Copy link**, and send the link.

Anyone with the link can open a copy in the web app. The link holds the entire source, including
comments, other views and unsaved edits. Later changes stay in your own document.

DiaDraw makes the link on your device, so you can share a local file without signing in. If the
source is over 8 MiB, or a messaging app cuts a long link off, send the `.draw` file instead.

## Where diagrams go, and what DiaDraw can see

DiaDraw asks each service for the least access it offers:

| Service      | What DiaDraw can see                            | Where diagrams are saved                       |
| ------------ | ----------------------------------------------- | ---------------------------------------------- |
| Google Drive | Only the files DiaDraw itself created or opened | `<name>.draw` in the root of My Drive          |
| OneDrive     | Only DiaDraw's own folder in your drive         | `<name>.draw` in the **Apps › DiaDraw** folder |

So DiaDraw cannot read your other files. The two permissions are named `drive.file` and
`Files.ReadWrite.AppFolder`.

In OneDrive, `.draw` files you copy into **Apps › DiaDraw** yourself show up in DiaDraw too. In
Google Drive, only the files DiaDraw saved do.

## If it says that DiaDraw is not set up

A copy that someone built from the source may say “This copy of DiaDraw is not set up for Google
Drive.” (or OneDrive) in place of the sign-in button. Whoever built it can
[set up the two services](../cloud-storage-setup.md).

"""Starts the GTK app and checks that AT-SPI shows the automation ids of its window's controls.

Run in the GTK e2e image (run.sh check-ids), which has GTK 4.22, the first GTK that shows a
widget's buildable id as its accessible id. Prints every id it finds, and exits 1 when one of the
controls that are always in sight has none.
"""

import os
import subprocess
import sys
import tempfile
import time

import gi

gi.require_version("Atspi", "2.0")
from gi.repository import Atspi, GLib

# The controls a window shows with nothing selected (tools/automation/ids.json).
EXPECTED = ["canvas", "text-pane", "status", "views", "add", "styles"]
DOCUMENT = 'model {\n  shop = system "Web shop"\n  db = database "Orders"\n  shop -> db "reads"\n}\n'
TIMEOUT = 60.0  # seconds; the dev preset's build has the sanitizers, and starts slowly


def find_app(process, deadline):
    """The app's accessible, once it is on the bus with a window; None if it exits or times out."""
    while time.monotonic() < deadline and process.poll() is None:
        desktop = Atspi.get_desktop(0)
        for i in range(desktop.get_child_count()):
            try:
                app = desktop.get_child_at_index(i)
                if (
                    app
                    and app.get_process_id() == process.pid
                    and app.get_child_count() > 0
                ):
                    return app
            except GLib.Error:
                pass  # an app that left the bus while we looked
        time.sleep(0.5)
    return None


def ids_in(node, found, depth=0):
    """Adds the accessible id of `node` and its descendants to `found`, id → role names."""
    if node is None or depth > 60:
        return
    try:
        accessible_id = node.get_accessible_id()
        if accessible_id:
            found.setdefault(accessible_id, []).append(node.get_role_name())
        children = [node.get_child_at_index(i) for i in range(node.get_child_count())]
    except GLib.Error:
        return  # a widget that went away while we walked the tree
    for child in children:
        ids_in(child, found, depth + 1)


def main():
    binary = sys.argv[1] if len(sys.argv) > 1 else ""
    if not os.access(binary, os.X_OK):
        print(f"no app at {binary!r}: build it first (run.sh build)")
        return 1
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "check.draw")
        with open(path, "w") as f:
            f.write(DOCUMENT)
        process = subprocess.Popen([binary, path])
        try:
            deadline = time.monotonic() + TIMEOUT
            app = find_app(process, deadline)
            if app is None:
                if process.poll() is not None:
                    print(
                        f"the app exited with status {process.returncode} before it showed up"
                    )
                else:
                    print("the app did not show up on the accessibility bus")
                return 1
            # The panels fill in after the window shows: look again until every id is there.
            while True:
                found = {}
                ids_in(app, found)
                missing = [i for i in EXPECTED if i not in found]
                if process.poll() is not None:
                    print(f"the app exited with status {process.returncode}")
                    return 1
                if not missing or time.monotonic() >= deadline:
                    break
                time.sleep(0.5)
        finally:
            process.terminate()
            try:
                process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
    for accessible_id in sorted(found):
        print(f"{accessible_id}\t{', '.join(found[accessible_id])}")
    if missing:
        print("missing: " + ", ".join(missing))
        return 1
    print(f"ok: {len(found)} ids, every expected one among them")
    return 0


if __name__ == "__main__":
    sys.exit(main())

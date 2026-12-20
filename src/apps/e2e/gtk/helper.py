"""The GTK adapter's hands and eyes: a small process that maps the end-to-end runner's requests
onto AT-SPI (to find and read things) and XTest (to press, move and type). The adapter (src/gtk/adapter.ts) starts it and writes one JSON request per
line on its stdin ({"op": "find", "id": "item.shop"}); it answers each with one JSON line on
stdout ({"ok": true, "value": …} or {"ok": false, "error": "…"}).

It runs in a desktop session that AT-SPI clients can read (src/apps/e2e/gtk/session.sh: Xvfb, a
session bus and the accessibility bus), with GTK 4.22 or later, the first GTK that shows a
widget's buildable id, and the canvas items' ids, as their accessible id. It reads the tree with
libatspi, which dogtail's tree also wraps. The input is real: xdotool synthesizes it with XTest,
so it passes through the X server and GTK's own event handling as a person's would. (dogtail's
rawinput would send it through AT-SPI's device event controller, which in Ubuntu 26.04's
at-spi2-core answers but moves nothing on X11.)

Requests:
  launch {argv, env}         starts the app and waits until its window shows the canvas
  find {id}                  the control or canvas item with that automation id, or null:
                             {x, y, width, height} on the screen, name, role, selected, focused
  items {prefix}             every item whose id starts with prefix, in order, as `find` gives them
  inside {id, role}          the first node with that role (an AT-SPI role name) under the one
                             with that id, as `find` gives it: the canvas's drawing, a tree
  text {id}                  the text a text view or label shows
  state                      {text, items}: the text pane's text and the canvas items, in one walk
                             of the tree (the adapter waits until it stops changing)
  press/release/move {x, y}  the left mouse button, and the pointer
  click/double {x, y}        a click, a double-click
  wheel {x, y, button, count}  turns the mouse wheel there: button 4 up, 5 down, 6 left, 7 right
  key {combo}                a key with modifiers, as xdotool writes it: "ctrl+z", "Delete"
  hold/let-go {key}          holds a key down (a modifier through a drag), lets it go
  type {text}                types text
  tree                       the app's accessibility tree as text, for a failed run
  quit                       stops the app
"""

import json
import os
import subprocess
import sys
import time

import gi

gi.require_version("Atspi", "2.0")
from gi.repository import Atspi, GLib  # noqa: E402

app_process = None
app = None


def accessible_id(node, web=False):
    """A node's automation id: its accessible id (a GTK widget's buildable id, a canvas item's
    id), or, inside a web page (`web`), the HTML element's id, which WebKitGTK shows as the `id`
    attribute. Only web pages are asked for attributes: it is a call to the app per node."""
    value = node.get_accessible_id()
    if value or not web:
        return value or ""
    try:
        return (node.get_attributes() or {}).get("id", "")
    except GLib.Error:
        return ""


def walk(node, depth=0, web=False):
    """The node and everything under it, depth first, as (node, depth, inside a web page),
    skipping what goes away while we look."""
    if node is None or depth > 80:
        return
    try:
        web = web or node.get_role() == Atspi.Role.DOCUMENT_WEB
    except GLib.Error:
        return
    yield node, depth, web
    try:
        children = [node.get_child_at_index(i) for i in range(node.get_child_count())]
    except GLib.Error:
        return
    for child in children:
        yield from walk(child, depth + 1, web)


def xdotool(*args):
    """Runs xdotool, which sends the input through XTest; waits until the X server has it."""
    subprocess.run(["xdotool", *args], check=True, timeout=30, capture_output=True)


def window_origin():
    """Where a node's window coordinates are on the screen. GTK 4 answers window coordinates only
    (its screen coordinates are always 0, 0), so this asks X where the window is. GTK also counts
    them from the window's own bounds, which start at minus its CSS margin (the frame's shadow and
    resize border: the frame answers -5, -5 for itself), while the window's content starts that
    margin inside the X window; so a point is twice that margin further in than GTK says."""
    x, y = 0, 0
    try:
        out = subprocess.run(
            ["xdotool", "search", "--onlyvisible", "--pid", str(app_process.pid)],
            capture_output=True, text=True, timeout=5, check=False,
        ).stdout.split()
        if out:
            geometry = subprocess.run(
                ["xdotool", "getwindowgeometry", "--shell", out[-1]],
                capture_output=True, text=True, timeout=5, check=False,
            ).stdout
            values = dict(line.split("=", 1) for line in geometry.splitlines() if "=" in line)
            x, y = int(values.get("X", 0)), int(values.get("Y", 0))
    except (OSError, subprocess.SubprocessError, ValueError):
        pass
    frame = next((app.get_child_at_index(i) for i in range(app.get_child_count())
                  if app.get_child_at_index(i).get_role_name() == "frame"), None)
    if frame is not None:
        own = frame.get_extents(Atspi.CoordType.PARENT)
        x, y = x - 2 * own.x, y - 2 * own.y
    return x, y


def describe(node, origin):
    extents = node.get_extents(Atspi.CoordType.WINDOW)
    states = node.get_state_set()
    return {
        "id": accessible_id(node, True),
        "x": extents.x + origin[0],
        "y": extents.y + origin[1],
        "width": extents.width,
        "height": extents.height,
        "name": node.get_name() or "",
        "role": node.get_role_name(),
        "selected": states.contains(Atspi.StateType.SELECTED),
        "focused": states.contains(Atspi.StateType.FOCUSED),
        "showing": states.contains(Atspi.StateType.SHOWING),
    }


def matching(test):
    """The nodes whose automation ids pass `test`, read fresh (the app changes between steps)."""
    app.clear_cache()
    found = []
    for node, _, web in walk(app):
        try:
            if test(accessible_id(node, web)):
                found.append(node)
        except GLib.Error:
            continue
    return found


def find_node(automation_id):
    nodes = matching(lambda value: value == automation_id)
    # A panel that is not in sight keeps its controls: prefer one that shows.
    for node in nodes:
        if node.get_state_set().contains(Atspi.StateType.SHOWING):
            return node
    return nodes[0] if nodes else None


def fill_screen():
    """Makes the window as big as the screen, as a person would to see the canvas beside the open
    panels (the window opens at 1280 × 800); there is no window manager to maximize it."""
    windows = subprocess.run(
        ["xdotool", "search", "--sync", "--onlyvisible", "--pid", str(app_process.pid)],
        capture_output=True, text=True, timeout=30, check=False,
    ).stdout.split()
    width, height = subprocess.run(
        ["xdotool", "getdisplaygeometry"], capture_output=True, text=True, timeout=5, check=True
    ).stdout.split()
    if windows:
        xdotool("windowmove", windows[-1], "0", "0", "windowsize", windows[-1], width, height)


def launch(argv, env):
    global app_process, app
    app_process = subprocess.Popen(argv, env={**os.environ, **(env or {})})
    deadline = time.monotonic() + 90  # the dev build has the sanitizers and starts slowly
    while time.monotonic() < deadline and app_process.poll() is None:
        desktop = Atspi.get_desktop(0)
        for i in range(desktop.get_child_count()):
            try:
                candidate = desktop.get_child_at_index(i)
                if candidate and candidate.get_process_id() == app_process.pid:
                    app = candidate
            except GLib.Error:
                continue
        if app is not None and find_node("canvas") is not None:
            fill_screen()
            return {"pid": app_process.pid}
        time.sleep(0.25)
    raise RuntimeError(f"the app did not show its canvas (exit status {app_process.poll()})")


def text_of(node):
    text = node.get_text_iface() if hasattr(node, "get_text_iface") else None
    if text is not None:
        return Atspi.Text.get_text(node, 0, Atspi.Text.get_character_count(node))
    return node.get_name() or ""


def tree():
    app.clear_cache()
    lines = []
    for node, depth, _ in walk(app):
        try:
            d = describe(node, (0, 0))
            lines.append(f"{'  ' * depth}{d['role']} {d['id']!r} {d['name']!r} "
                         f"({d['x']}, {d['y']}, {d['width']}, {d['height']})")
        except GLib.Error:
            continue
    return "\n".join(lines)


def handle(request):
    op = request["op"]
    if op == "launch":
        return launch(request["argv"], request.get("env"))
    if app is None:
        raise RuntimeError("launch the app first")
    if op == "find":
        node = find_node(request["id"])
        return describe(node, window_origin()) if node else None
    if op == "items":
        origin = window_origin()
        prefix = request["prefix"]
        return [describe(n, origin) for n in matching(lambda value: value.startswith(prefix))]
    if op == "inside":
        outer = find_node(request["id"])
        node = next((n for n, _, _ in walk(outer) if n.get_role_name() == request["role"]), None) if outer else None
        return describe(node, window_origin()) if node else None
    if op == "state":
        origin = window_origin()
        text, items = "", []
        for node in matching(lambda value: value == "text-pane" or value.startswith("item.")):
            if accessible_id(node, True) == "text-pane":
                text = text_of(node)
            else:
                items.append(describe(node, origin))
        return {"text": text, "items": items}
    if op == "text":
        node = find_node(request["id"])
        return text_of(node) if node else None
    x, y = str(round(request.get("x", 0))), str(round(request.get("y", 0)))
    if op == "press":
        xdotool("mousemove", x, y, "mousedown", "1")
    elif op == "release":
        xdotool("mousemove", x, y, "mouseup", "1")
    elif op == "move":
        xdotool("mousemove", x, y)
    elif op == "click":
        xdotool("mousemove", x, y, "click", "1")
    elif op == "double":
        xdotool("mousemove", x, y, "click", "--repeat", "2", "--delay", "80", "1")
    elif op == "wheel":
        xdotool("mousemove", x, y, "click", "--repeat", str(request.get("count", 1)), "--delay", "30",
                str(request["button"]))
    elif op == "key":
        xdotool("key", "--clearmodifiers", request["combo"])
    elif op == "hold":
        xdotool("keydown", request["key"])
    elif op == "let-go":
        xdotool("keyup", request["key"])
    elif op == "type":
        xdotool("type", "--delay", "8", "--", request["text"])
    elif op == "tree":
        return tree()
    elif op == "quit":
        if app_process and app_process.poll() is None:
            app_process.terminate()
            try:
                app_process.wait(10)
            except subprocess.TimeoutExpired:
                app_process.kill()
    else:
        raise ValueError(f"no such request: {op}")
    return None


def main():
    for line in sys.stdin:
        if not line.strip():
            continue
        try:
            answer = {"ok": True, "value": handle(json.loads(line))}
        except Exception as error:  # pylint: disable=broad-exception-caught
            answer = {"ok": False, "error": f"{type(error).__name__}: {error}"}
        sys.stdout.write(json.dumps(answer) + "\n")
        sys.stdout.flush()
    if app_process and app_process.poll() is None:
        app_process.terminate()


if __name__ == "__main__":
    main()

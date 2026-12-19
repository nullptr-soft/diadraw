#!/bin/sh
# Runs a command in a desktop session that AT-SPI clients can read: a virtual display (Xvfb),
# a D-Bus session bus, and the accessibility bus with its registry, which apps register with when
# they start. The entry point of the GTK e2e image (Dockerfile beside this file).
set -eu
mkdir -p "$XDG_RUNTIME_DIR" && chmod 700 "$XDG_RUNTIME_DIR"
# GTK_A11Y picks GTK's AT-SPI backend; Xvfb is an X server, and it has no GPU to render with.
# The accessibility bus starts on demand (D-Bus activation) when the app or a client asks for it.
export GTK_A11Y=atspi GDK_BACKEND=x11 GSK_RENDERER=cairo
exec dbus-run-session -- xvfb-run -a -s "-screen 0 1600x1000x24" "$@"

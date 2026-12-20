#!/bin/sh
# Runs a command in the GTK e2e image (Ubuntu 26.04, GTK 4.22), with this checkout at
# /src/diadraw and a build directory of its own, so that a build made against the host's GTK is
# never mixed with one made against the image's:
#
#   src/apps/e2e/gtk/run.sh                    # a shell
#   src/apps/e2e/gtk/run.sh build              # build the gtkmm app (the dev preset) in it
#   src/apps/e2e/gtk/run.sh check-ids          # build it, start it, and check AT-SPI shows its ids
#   src/apps/e2e/gtk/run.sh <command…>         # any command, under Xvfb with AT-SPI running
#
# Needs Docker with BuildKit (buildx). The build goes to ../diadraw-build/gtk-e2e beside the
# checkout (the presets' binaryDir is ../diadraw-build/<preset>, so in the image it is
# /src/diadraw-build/dev).
set -eu
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../../../.." && pwd)
build="$(dirname "$repo")/diadraw-build/gtk-e2e"
image=diadraw-e2e-gtk
mkdir -p "$build"

# A network that re-signs TLS (a proxy) is passed on: its variables, and its CA bundle when
# $SSL_CERT_FILE names one, for the image's Node download and the build's downloads.
secret=
ca_args=
if [ -n "${SSL_CERT_FILE:-}" ] && [ -f "$SSL_CERT_FILE" ]; then
  secret="--secret id=ca,src=$SSL_CERT_FILE"
  ca_args="-v $SSL_CERT_FILE:/etc/diadraw-e2e-ca.crt:ro -e SSL_CERT_FILE=/etc/diadraw-e2e-ca.crt -e CURL_CA_BUNDLE=/etc/diadraw-e2e-ca.crt -e GIT_SSL_CAINFO=/etc/diadraw-e2e-ca.crt -e PIP_CERT=/etc/diadraw-e2e-ca.crt -e NODE_EXTRA_CA_CERTS=/etc/diadraw-e2e-ca.crt"
fi
proxy_args=
build_proxy_args=
for v in HTTPS_PROXY https_proxy HTTP_PROXY http_proxy NO_PROXY no_proxy; do
  eval "val=\${$v:-}"
  if [ -n "$val" ]; then
    proxy_args="$proxy_args -e $v"
    build_proxy_args="$build_proxy_args --build-arg $v"
  fi
done
# On Linux the container runs as the caller, so the build it writes stays the caller's to remove
# (rootful Docker; rootless Docker or Podman already maps root in the container to the caller).
user_args=
[ "$(uname -s)" = Linux ] && user_args="--user $(id -u):$(id -g) -e HOME=/tmp"

echo "Building the $image image (a few minutes the first time)…" >&2
# shellcheck disable=SC2086 # the argument lists are meant to split
DOCKER_BUILDKIT=1 docker build --network host $build_proxy_args $secret -q -t "$image" "$here" >/dev/null

# The app only, without the unit tests; $DIADRAW_CMAKE_ARGS adds options (FETCHCONTENT_SOURCE_DIR_<NAME>
# for a dependency the network cannot download, say).
build_cmd="cmake --preset dev -DDIADRAW_BUILD_GTK=ON -DDIADRAW_BUILD_TESTS=OFF ${DIADRAW_CMAKE_ARGS:-} >/dev/null && cmake --build --preset dev --target diadraw_gtk"
case "${1:-}" in
  build) set -- sh -c "$build_cmd" ;;
  check-ids) set -- sh -c "$build_cmd && python3 src/apps/e2e/gtk/check_ids.py /src/diadraw-build/dev/apps/gtk/diadraw-gtk" ;;
esac
[ $# -eq 0 ] && set -- bash
tty=
[ -t 0 ] && [ -t 1 ] && tty=-it
# shellcheck disable=SC2086
exec docker run --rm $tty --network host $user_args $proxy_args $ca_args \
  -v "$repo:/src/diadraw" -v "$build:/src/diadraw-build" "$image" "$@"

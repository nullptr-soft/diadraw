# The Linux system the GTK end-to-end runs happen in: Ubuntu 26.04, whose GTK (4.22) is the first
# that shows a widget's buildable id to AT-SPI as its accessible id. Ubuntu 24.04's GTK 4.14
# always answers an empty AccessibleId, so the runs cannot find controls by id there.
# src/apps/e2e/gtk/run.sh builds this image and runs commands in it; see the e2e README.
FROM ubuntu:26.04

ENV DEBIAN_FRONTEND=noninteractive
# The e2e runner (Node, below) starts the helper (helper.py: libatspi through PyGObject to find
# things, xdotool's XTest for input) in the same image.
RUN apt-get update && apt-get install -y --no-install-recommends \
      ca-certificates cmake ninja-build g++ git pkg-config \
      libgtkmm-4.0-dev libcurl4-openssl-dev \
      xvfb xauth xdotool dbus dbus-x11 at-spi2-core \
      python3 python3-gi python3-pyatspi gir1.2-atspi-2.0 \
      curl xz-utils \
    && rm -rf /var/lib/apt/lists/*

# Node from nodejs.org, the version .nvmrc names: Ubuntu's nodejs is built without TypeScript
# support, and the runner's sources are TypeScript that Node runs as they are.
ARG NODE_VERSION=22.24.0
RUN --mount=type=secret,id=ca,required=false \
    if [ -s /run/secrets/ca ]; then export CURL_CA_BUNDLE=/run/secrets/ca; fi; \
    arch=$(dpkg --print-architecture | sed 's/amd64/x64/'); \
    curl -fsSL "https://nodejs.org/dist/v$NODE_VERSION/node-v$NODE_VERSION-linux-$arch.tar.xz" \
      | tar -xJ -C /usr/local --strip-components=1 --exclude='*.md' --exclude=LICENSE

# A session bus and the accessibility bus need a writable runtime directory, for whichever user
# run.sh runs as.
ENV XDG_RUNTIME_DIR=/tmp/runtime-dir
COPY session.sh /usr/local/bin/diadraw-e2e-session
RUN chmod +x /usr/local/bin/diadraw-e2e-session
WORKDIR /src/diadraw
ENTRYPOINT ["/usr/local/bin/diadraw-e2e-session"]
CMD ["bash"]

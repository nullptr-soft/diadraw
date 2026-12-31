# Installing DiaDraw

You need to install nothing to draw: the [web app](https://nullptr-soft.github.io/diadraw/app/) runs
in your browser, with no account. Install DiaDraw for its own window, for scripts, or for a program
you write.

| You want                                                | Get                                                                           |
| ------------------------------------------------------- | ----------------------------------------------------------------------------- |
| To draw in the browser                                  | [The web app](https://nullptr-soft.github.io/diadraw/app/)                    |
| An app that opens `.draw` files with a double click     | [The desktop app](#the-desktop-app)                                           |
| To check, render and convert diagrams in scripts and CI | [The command line](#the-command-line)                                         |
| To let an AI agent draw                                 | [The command line](#the-command-line), then [set up the agent](agents.md)     |
| To edit `.draw` files in VS Code                        | [The VS Code extension](vscode.md), built [from the source](#from-the-source) |
| To show diagrams in a site written in Markdown          | [The Markdown plugins](#from-the-source)                                      |
| To use DiaDraw from Python, Node.js or Rust             | [The packages](#from-the-source)                                              |

The desktop app and the command line are on
[the releases page](https://github.com/nullptr-soft/diadraw/releases), under **Assets** of the
newest release. `SHA256SUMS` beside them lists their checksums.

They need macOS 13.3 or newer, a 64-bit Windows, or a Linux at least as new as Ubuntu 24.04, on a
64-bit Intel or AMD computer.

## The desktop app

It is the web app in a window of its own, with your system's menus and file dialogs.

| Your system                           | The file to download              |
| ------------------------------------- | --------------------------------- |
| macOS, Apple silicon or Intel         | `DiaDraw-…-macos-universal.dmg`   |
| Windows, for you alone                | `DiaDraw-…-windows-x64-setup.exe` |
| Windows, for everyone on the computer | `DiaDraw-…-windows-x64.msi`       |
| Debian and Ubuntu                     | `DiaDraw-…-linux-x86_64.deb`      |
| Fedora and openSUSE                   | `DiaDraw-…-linux-x86_64.rpm`      |
| Another Linux                         | `DiaDraw-…-linux-x86_64.AppImage` |

### On macOS

Open the `.dmg` and drag DiaDraw into **Applications**.

If macOS refuses to open the app because it can't check it, open **System Settings ▸ Privacy &
Security**, find the message about DiaDraw and choose **Open Anyway**.

### On Windows

Run the installer. If Windows shows a blue **Windows protected your PC** window, choose
**More info**, then **Run anyway**.

### On Linux

Install the package that you downloaded:

```bash
sudo apt install ./DiaDraw-*-linux-x86_64.deb      # Debian and Ubuntu
sudo dnf install ./DiaDraw-*-linux-x86_64.rpm      # Fedora
sudo zypper install ./DiaDraw-*-linux-x86_64.rpm   # openSUSE
```

An AppImage needs no installation. Make it executable and run it:

```bash
chmod +x DiaDraw-*-linux-x86_64.AppImage
./DiaDraw-*-linux-x86_64.AppImage
```

## The command line

`diadraw` is a single program, in an archive with its licence:

| Your system                   | The file to download                |
| ----------------------------- | ----------------------------------- |
| macOS, Apple silicon or Intel | `diadraw-…-cli-macos-universal.zip` |
| Windows                       | `diadraw-…-cli-windows-x64.zip`     |
| Linux                         | `diadraw-…-cli-linux-x86_64.tar.gz` |

1. Unpack the archive.
2. Put `diadraw` (`diadraw.exe` on Windows) in a folder on your `PATH`, such as `/usr/local/bin`.
3. Check that it runs, in a new terminal:

   ```bash
   diadraw --version
   ```

If macOS refuses to run it, choose **Open Anyway** in **System Settings ▸ Privacy & Security**, as
for [the app](#on-macos), and run it again.

[The command line](command-line.md) describes its commands.

## Updating

Nothing updates itself. The web app is always the newest version. For the desktop app and the
command line, download the newest release and install it over the old one.

**Help ▸ About DiaDraw** shows the version of the app that you have.
[What is new](releases.md) lists what each version added, and what to change in an older diagram.

## From the source

These have no download yet. Each is built from a copy of
[DiaDraw's repository](https://github.com/nullptr-soft/diadraw):

| What                  | How                                                        |
| --------------------- | ---------------------------------------------------------- |
| The VS Code extension | [Its README](../../src/apps/vscode/README.md#develop)      |
| The Python package    | [DiaDraw in Python](python.md#installing)                  |
| The Node.js package   | [Its README](../../bindings/node/README.md)                |
| The Rust crate        | [Its README](../../bindings/rust/README.md#building)       |
| The Confluence app    | [Diagrams in Confluence](confluence.md#installing-the-app) |
| The Markdown plugins  | [Diagrams in Markdown](markdown.md#when-the-site-is-built) |

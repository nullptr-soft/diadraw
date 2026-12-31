# DiaDraw installieren

Zum Zeichnen musst du nichts installieren: Die [Web-App](https://nullptr-soft.github.io/diadraw/app/) läuft im Browser, ohne Konto. Installiere DiaDraw, wenn du ein eigenes Fenster willst, für Skripte oder für ein Programm, das du schreibst.

| Du willst                                                      | Nimm                                                                                 |
| -------------------------------------------------------------- | ------------------------------------------------------------------------------------ |
| Im Browser zeichnen                                            | [Die Web-App](https://nullptr-soft.github.io/diadraw/app/)                           |
| Eine App, die `.draw`-Dateien per Doppelklick öffnet           | [Die Desktop-App](#die-desktop-app)                                                  |
| Diagramme in Skripten und in CI prüfen, zeichnen und umwandeln | [Die Befehlszeile](#die-befehlszeile)                                                |
| Einen KI-Agenten zeichnen lassen                               | [Die Befehlszeile](#die-befehlszeile), dann [richte den Agenten ein](agents.md)      |
| `.draw`-Dateien in VS Code bearbeiten                          | [Die VS-Code-Erweiterung](vscode.md), [aus dem Quellcode](#aus-dem-quellcode) gebaut |
| Diagramme in einer in Markdown geschriebenen Website zeigen    | [Die Markdown-Plugins](#aus-dem-quellcode)                                           |
| DiaDraw in Python, Node.js oder Rust verwenden                 | [Die Pakete](#aus-dem-quellcode)                                                     |

Die Desktop-App und die Befehlszeile findest du auf [der Seite der Releases](https://github.com/nullptr-soft/diadraw/releases), unter **Assets** des neuesten Release. `SHA256SUMS` daneben enthält ihre Prüfsummen.

Sie brauchen macOS 13.3 oder neuer, ein 64-Bit-Windows oder ein Linux, das mindestens so neu ist wie Ubuntu 24.04, auf einem 64-Bit-Rechner mit Intel oder AMD.

## Die Desktop-App

Sie ist die Web-App in einem eigenen Fenster, mit den Menüs und Dateidialogen deines Systems.

| Dein System                        | Die Datei zum Herunterladen       |
| ---------------------------------- | --------------------------------- |
| macOS, Apple silicon oder Intel    | `DiaDraw-…-macos-universal.dmg`   |
| Windows, nur für dich              | `DiaDraw-…-windows-x64-setup.exe` |
| Windows, für alle auf dem Computer | `DiaDraw-…-windows-x64.msi`       |
| Debian und Ubuntu                  | `DiaDraw-…-linux-x86_64.deb`      |
| Fedora und openSUSE                | `DiaDraw-…-linux-x86_64.rpm`      |
| Ein anderes Linux                  | `DiaDraw-…-linux-x86_64.AppImage` |

### Unter macOS

Öffne die `.dmg` und ziehe DiaDraw nach **Programme** (Applications).

Weigert sich macOS, die App zu öffnen, weil es sie nicht prüfen kann, öffne **Systemeinstellungen ▸ Datenschutz & Sicherheit** (System Settings ▸ Privacy & Security), suche die Meldung über DiaDraw und wähle **Dennoch öffnen** (Open Anyway).

### Unter Windows

Starte das Installationsprogramm. Zeigt Windows ein blaues Fenster **Der Computer wurde durch Windows geschützt** (Windows protected your PC), wähle **Weitere Informationen** (More info) und dann **Trotzdem ausführen** (Run anyway).

### Unter Linux

Installiere das heruntergeladene Paket:

```bash
sudo apt install ./DiaDraw-*-linux-x86_64.deb      # Debian and Ubuntu
sudo dnf install ./DiaDraw-*-linux-x86_64.rpm      # Fedora
sudo zypper install ./DiaDraw-*-linux-x86_64.rpm   # openSUSE
```

Ein AppImage braucht keine Installation. Mach es ausführbar und starte es:

```bash
chmod +x DiaDraw-*-linux-x86_64.AppImage
./DiaDraw-*-linux-x86_64.AppImage
```

## Die Befehlszeile

`diadraw` ist ein einzelnes Programm, in einem Archiv mit seiner Lizenz:

| Dein System                     | Die Datei zum Herunterladen         |
| ------------------------------- | ----------------------------------- |
| macOS, Apple silicon oder Intel | `diadraw-…-cli-macos-universal.zip` |
| Windows                         | `diadraw-…-cli-windows-x64.zip`     |
| Linux                           | `diadraw-…-cli-linux-x86_64.tar.gz` |

1. Entpacke das Archiv.
2. Lege `diadraw` (`diadraw.exe` unter Windows) in einen Ordner deines `PATH`, etwa `/usr/local/bin`.
3. Prüfe in einem neuen Terminal, ob es läuft:

   ```bash
   diadraw --version
   ```

Weigert sich macOS, es zu starten, wähle **Dennoch öffnen** (Open Anyway) unter **Systemeinstellungen ▸ Datenschutz & Sicherheit** (System Settings ▸ Privacy & Security), wie bei [der App](#unter-macos), und starte es noch einmal.

[Die Befehlszeile](command-line.md) beschreibt ihre Befehle.

## Aktualisieren

Nichts aktualisiert sich von selbst. Die Web-App ist immer die neueste Version. Für die Desktop-App und die Befehlszeile lädst du das neueste Release herunter und installierst es über das alte.

**Help ▸ About DiaDraw** zeigt die Version deiner App. [Was ist neu](releases.md) nennt, was jede Version gebracht hat und was in einem älteren Diagramm zu ändern ist.

## Aus dem Quellcode

Diese gibt es noch nicht zum Herunterladen. Jedes wird aus einer Kopie des [DiaDraw-Repositorys](https://github.com/nullptr-soft/diadraw) gebaut:

| Was                     | Wie                                                           |
| ----------------------- | ------------------------------------------------------------- |
| Die VS-Code-Erweiterung | [Ihre README](../../src/apps/vscode/README.md#develop)        |
| Das Python-Paket        | [DiaDraw in Python](python.md#installieren)                   |
| Das Node.js-Paket       | [Ihre README](../../bindings/node/README.md)                  |
| Das Rust-Crate          | [Ihre README](../../bindings/rust/README.md#building)         |
| Die Confluence-App      | [Diagramme in Confluence](confluence.md#die-app-installieren) |
| Die Markdown-Plugins    | [Diagramme in Markdown](markdown.md#beim-bauen-der-website)   |

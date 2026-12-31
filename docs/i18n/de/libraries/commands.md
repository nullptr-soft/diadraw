# Die Befehle von diadraw lib

`diadraw lib` erstellt eine Bibliothek und installiert Bibliotheken für die Dokumente eines Projekts.

| Befehl                                  | Wirkung                                                                                        |
| --------------------------------------- | ---------------------------------------------------------------------------------------------- |
| `diadraw lib init [dir] [--name NAME]`  | Legt eine Bibliothek an: ein Manifest, eine Beispielform, ein Beispielfragment und eine README |
| `diadraw lib build [dir] [-o file]`     | Prüft die Bibliothek und baut sie zu einem einzigen Bundle, `dist/library.json`                |
| `diadraw lib pack [dir] [-o dir]`       | Baut sie, schreibt `dist/<name>-<version>.ddlib` und gibt ihre Prüfsumme aus                   |
| `diadraw lib add <library> [--range R]` | Installiert eine Bibliothek in den Cache und legt sie in `diadraw-lock.json` fest              |
| `diadraw lib install`                   | Sorgt dafür, dass der Cache alles enthält, was die Lockdatei festlegt                          |
| `diadraw lib list`                      | Listet die eingebauten und die installierten Bibliotheken auf                                  |

`dir` ist der Ordner der Bibliothek. Ohne ihn arbeitet der Befehl im aktuellen Ordner.

Kein Befehl benutzt das Netz. Um eine Bibliothek aus dem Web zu verwenden, lade ihre `.ddlib` herunter und füge die Datei hinzu.

## Von einer neuen Bibliothek zu einem Dokument

```bash
diadraw lib init shapes --name team-shapes
diadraw lib build shapes
diadraw lib pack shapes
diadraw lib add shapes/dist/team-shapes-0.1.0.ddlib
```

`lib add` gibt das `import` aus, das du in das Dokument einfügst:

```
added team-shapes@0.1.0 as team-shapes@^0.1.0 (/work/diadraw-lock.json)
import it with: import "team-shapes@^0.1.0" as team_shapes
```

[Das Manifest](manifest.md) sagt, was der Ordner einer Bibliothek enthält, und [Bundles und Bereinigung](bundles.md), was `lib build` schreibt.

## Wohin lib build und lib pack schreiben

| Der Befehl            | Die Datei, die er schreibt                             |
| --------------------- | ------------------------------------------------------ |
| `lib build`           | `dist/library.json` im Ordner der Bibliothek           |
| `lib build -o <file>` | `<file>`                                               |
| `lib pack`            | `dist/<name>-<version>.ddlib` im Ordner der Bibliothek |
| `lib pack -o <dir>`   | `<name>-<version>.ddlib` im Ordner `<dir>`             |

Ohne `-o` ersetzt die Datei, was an ihrer Stelle steht. Steht dort ein symbolischer Link, ersetzt die Datei den Link, und die Datei, zu der er führte, bleibt, wie sie ist. In ein `dist`, das ein Link aus dem Ordner der Bibliothek hinaus oder ins Leere ist, schreibt der Befehl nicht:

```text
lib build: /work/shapes/dist is a link that does not lead to a folder inside the library; name the output with -o
```

Auch `lib init` schreibt durch keinen solchen Link. Es lässt eine vorhandene Datei stehen, auch wenn sie ein Link ist, und bricht bei einem Ordner `shapes` oder `fragments` ab, der ein Link aus dem Ordner der Bibliothek hinaus ist.

Ein Befehl, der seine Datei nicht schreiben kann, sagt, welche, und schlägt fehl:

```text
lib pack: cannot write /work/afile/team-shapes-0.1.0.ddlib
```

## Was lib add annimmt

| Was du angibst                                     | Was es installiert                                                        |
| -------------------------------------------------- | ------------------------------------------------------------------------- |
| Den Ordner einer Bibliothek                        | Die Bibliothek, die zuerst gebaut wird                                    |
| Eine Datei `.ddlib` oder die `.json` eines Bundles | Dieses Bundle                                                             |
| `name` oder `name@range`                           | Die eingebaute Bibliothek oder die aus dem Cache: `diadraw lib add c4@^1` |

Die Lockdatei legt den Bereich fest, den du angegeben hast. Ohne Bereich legt sie `^` mit der Version der Bibliothek fest, und `--range` legt einen anderen fest: `diadraw lib add shapes --range "~0.1"`.

## Die Lockdatei

`lib add` aktualisiert die nächstgelegene `diadraw-lock.json`, im aktuellen Ordner oder darüber. Gibt es keine, schreibt es eine in den aktuellen Ordner. Checke die Lockdatei mit dem Projekt ein: [Eine Bibliothek finden](resolution.md) sagt, wie das `import` eines Dokuments sie liest.

```json
{
  "lockfileVersion": 1,
  "libraries": {
    "c4@^1": { "version": "1.0.0", "resolved": "builtin", "integrity": "sha256-…" },
    "team-shapes@^0.1.0": {
      "version": "0.1.0",
      "resolved": "libs/team-shapes-0.1.0.ddlib",
      "integrity": "sha256-…"
    }
  }
}
```

| Schlüssel   | Inhalt                                        |
| ----------- | --------------------------------------------- |
| Der Name    | Das `name@range`, das ein Dokument importiert |
| `version`   | Die Version, die dieser Import bekommt        |
| `resolved`  | Woher `lib install` die Bibliothek nimmt      |
| `integrity` | `sha256-…` des kanonischen JSON des Bundles   |

`resolved` hat eine dieser Formen:

| `resolved`               | Woher die Bibliothek kommt                                                                       |
| ------------------------ | ------------------------------------------------------------------------------------------------ |
| Ein Pfad                 | Ein Ordner, eine `.ddlib` oder ein Bundle, relativ zur Lockdatei                                 |
| `builtin`                | Die eingebauten Bibliotheken                                                                     |
| `cache:<name>@<version>` | Nur aus dem lokalen Cache, `lib install` kann sie also nicht anderswo wiederherstellen           |
| Eine URL                 | Von nirgends: `lib install` lädt sie nicht herunter und meldet die Bibliothek als fehlgeschlagen |

## Was lib install prüft

`lib install` liest die nächstgelegene Lockdatei. Eine Bibliothek, die der Cache schon mit der Prüfsumme aus der Lockdatei hat, bleibt, wie sie ist. Jede andere wird aus `resolved` gelesen und zweifach geprüft, bevor sie in den Cache kommt:

- Ihre Version ist die `version`, die die Lockdatei festlegt.
- Ihre Prüfsumme ist die `integrity` der Lockdatei.

Der Befehl gibt für jede Bibliothek `installed`, `cached` oder `failed` aus und schlägt fehl, wenn eine fehlgeschlagen ist.

## Die Schablonensätze von draw.io

`lib build --drawio` wandelt die Schablonensätze von draw.io um, eine Bibliothek pro Satz:

```bash
diadraw lib build --drawio stencils.min.js --set aws4,flowchart -o libs
```

`--set` nennt die Sätze, die umgewandelt werden sollen; ohne es werden alle umgewandelt. `-o` nennt den Ordner, in den die Bibliotheken kommen, und ist Pflicht. [draw.io-Schablonen](drawio-stencils.md) sagt, was die Sätze sind und warum DiaDraw sie nicht mitliefert.

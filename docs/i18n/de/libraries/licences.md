# Lizenzen

Jede Bibliothek nennt die Lizenz ihrer Zeichnungen in `license`, als SPDX-Ausdruck. `lib build`, `lib add` und der Generator der eingebauten Bibliotheken lesen sie und geben der Bibliothek einen Status:

| Status       | Fall                                                         | Was geschieht                                                              |
| ------------ | ------------------------------------------------------------ | -------------------------------------------------------------------------- |
| `allowed`    | Eine Lizenz auf der Liste der erlaubten, ohne `licenseNotes` | Die Bibliothek darf mit DiaDraw ausgeliefert werden                        |
| `restricted` | Eine Lizenz auf der Liste der erlaubten, mit `licenseNotes`  | Eine Warnung: für den lokalen Gebrauch in Ordnung, wird nicht mitgeliefert |
| `disallowed` | Eine der nicht erlaubten Lizenzen, die unten stehen          | `lib build` schlägt fehl                                                   |
| `unknown`    | Alles andere                                                 | Eine Warnung: für den lokalen Gebrauch in Ordnung, wird nicht mitgeliefert |

`licenseNotes` enthält Bedingungen, die über die Lizenz hinausgehen. Ein Manifest ohne `license` ist ein Fehler.

`lib add` mit dem Ordner einer Bibliothek baut sie und schlägt deshalb bei einer Lizenz `disallowed` ebenfalls fehl. Ein schon gebautes Bundle wird mit einer Warnung hinzugefügt.

## Die Liste der erlaubten Lizenzen

Diese Lizenzen sind erlaubt: `MIT`, `MIT-0`, `Apache-2.0`, `BSD-2-Clause`, `BSD-3-Clause`, `ISC`, `0BSD`, `CC0-1.0`, `CC-BY-4.0` und `Unlicense`.

Erlaubt ist auch eine Bibliothek, deren Manifest `"license": "UNLICENSED"` und `"source": { "kind": "original" }` sagt. Die Prüfung liest sie als eigenes Werk dieses Projekts.

## Lizenzen, die nicht erlaubt sind

Eine Lizenz ist `disallowed`, wenn ihr Name mit einem von diesen beginnt:

| Was die Lizenz tut                                            | Anfang des Namens                     |
| ------------------------------------------------------------- | ------------------------------------- |
| Verbietet kommerzielle Nutzung                                | `CC-BY-NC`                            |
| Verbietet geänderte Kopien                                    | `CC-BY-ND`                            |
| Ist Copyleft oder beschränkt, wer die Software ausführen darf | `GPL`, `AGPL`, `LGPL`, `SSPL`, `BUSL` |
| Gibt gar keine Lizenz                                         | `proprietary`                         |

## Ausdrücke mit AND und OR

`OR` trennt Alternativen, und `AND` verbindet die Glieder einer Alternative. Groß- und Kleinschreibung spielt keine Rolle, und ein `+` am Ende eines Namens wird ignoriert.

| Status       | Der Ausdruck                                                         | Beispiel              |
| ------------ | -------------------------------------------------------------------- | --------------------- |
| `allowed`    | Jedes Glied einer der Alternativen steht auf der Liste der erlaubten | `GPL-3.0-only OR MIT` |
| `disallowed` | Jede Alternative hat ein nicht erlaubtes Glied                       | `MIT AND GPL-2.0`     |
| `unknown`    | Keins von beiden                                                     | `MPL-2.0`             |

„Nicht erlaubt“ meint hier einen der Namen aus der Tabelle oben, nicht jeden Namen, der auf der Liste der erlaubten fehlt.

## Die zwei Ausnahmen für Anbieter

AWS und Google veröffentlichen ihre Symbole für Diagramme ohne eigene Lizenz, und die eingebauten Bibliotheken liefern sie so mit, wie sie veröffentlicht sind. Deshalb sind zwei Lizenznamen `allowed`, jeder nur für eine eingebaute Bibliothek:

| Name der Lizenz                     | Erlaubt für                         |
| ----------------------------------- | ----------------------------------- |
| `LicenseRef-AWS-Architecture-Icons` | `aws`: [Die Bibliothek aws](aws.md) |
| `LicenseRef-Google-Cloud-Icons`     | `gcp`: [Die Bibliothek gcp](gcp.md) |

Das Manifest muss den Namen dieser Bibliothek haben, die Seite des Anbieters als Quelle und keine zusätzlichen Bedingungen. In jeder anderen Bibliothek sind die beiden Namen `unknown`.

## Was mit DiaDraw ausgeliefert wird

Nur Bibliotheken mit `allowed` kommen aus `assets/builtin/` in die eingebauten Bibliotheken.

Die Schablonensätze von draw.io sind `restricted` und werden gar nicht mitgeliefert. [draw.io-Schablonen](drawio-stencils.md) sagt, wie du sie selbst baust. Der Entscheidungseintrag [draw.io stencils are not shipped](../decisions/drawio-stencils-are-not-shipped.md) (auf Englisch) sagt, warum.

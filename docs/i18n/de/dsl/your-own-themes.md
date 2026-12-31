# Eigene Designs

Ein Dokument deklariert ein Design mit einem Rumpf und wählt es wie ein eingebautes:

```
theme brand extends dark {
  background "#101418"
  fontFamily "IBM Plex Sans, sans-serif"
  style * { fill "#1e293b" }
  style person { fill "#08427b" stroke "#052e56" fontColor "#ffffff" }
  style tag "external" { fill "#444444" }
  style relationship { stroke "#9aa5b1" fontColor "#cbd5e1" }
}

theme brand
```

## Was es erweitert

`extends` nennt ein eingebautes Design, ein anderes deklariertes oder eines aus einer Bibliothek. Ohne diese Angabe geht das Design von `default` aus. Jedes Design ändert nur, was es setzt.

Auch Bibliotheken liefern Designs (siehe [Das Manifest](../libraries/manifest.md)). Mit `import "acme-brand@^1" as acme` wählt `theme acme:corporate` eines aus, und `theme mine extends acme:corporate { … }` baut darauf auf.

## Schlüssel eines Designs

| Schlüssel                  | Was er einstellt                                                                                                   |
| -------------------------- | ------------------------------------------------------------------------------------------------------------------ |
| `background`               | Den Hintergrund                                                                                                    |
| `fontFamily`               | Die Schriftart                                                                                                     |
| `fontSize`                 | Die Textgröße dort, wo keine Regel eine setzt. Die `fontSize` einer Regel gewinnt für alles, was die Regel erfasst |
| `smallFontSize`            | Die Größe von kleinem Text, etwa der Beschriftung einer Linie                                                      |
| `boundary`, `boundaryText` | Die Rahmen von Containern und Gruppen und deren Text                                                               |
| `surface`                  | Aktivierungen und leere Pfeilspitzen                                                                               |
| `dividerFill`              | Die Füllung hinter der Beschriftung einer Trennlinie in einem Sequenzdiagramm                                      |
| `labelText`                | Beschriftungen außerhalb einer Form                                                                                |

`background`, `boundary`, `boundaryText`, `surface`, `dividerFill` und `labelText` nehmen [eine Farbe](styles-and-themes.md#farben) an, wie die Farbschlüssel eines Stilblocks.

## Regeln

Alles andere in einem Design sind `style`-Regeln, geschrieben wie die des Dokuments:

| Regel                                                                | Was sie gestaltet                       |
| -------------------------------------------------------------------- | --------------------------------------- |
| `style *`                                                            | Jedes Element                           |
| `style person`, `style uml:class`                                    | Eine Art, auch die einer Bibliothek     |
| `style tag "external"`                                               | Einen Tag                               |
| `style relationship`                                                 | Jede Linie                              |
| `style relationship uml:inherits`                                    | Eine Beziehungsart                      |
| Ein Tag nach `*`, einer Art, `relationship` oder einer Beziehungsart | Diejenigen davon, die den Tag haben     |
| `style note`                                                         | Auch die Notizen, die Dekorationen sind |

Ein Design dient jedem Dokument, seine Regeln nennen daher Arten und Tags, und es färbt, was das Dokument zeichnet:

| In einer Regel                                                                                    | Was geschieht                                                    |
| ------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------- |
| Die ID eines Elements oder der Name einer Linie                                                   | Ein Fehler                                                       |
| `shape`                                                                                           | Ein Fehler                                                       |
| `labelAt` oder `align` und `verticalAlign` einer Linie                                            | Eine Warnung: Wohin Beschriftungen kommen, bestimmt das Dokument |
| Eine Art, die kein Element, keine Deklaration, keine Bibliothek und auch das Eingebaute nicht hat | Eine Warnung, wie im Dokument                                    |

Die Regeln eines Designs sind eingerückt. Ein `style` am Anfang einer Zeile beendet ein Design, dem die `}` fehlt, wie im Dokument.

## Wo seine Regeln stehen

Ein Design ist die unterste Schicht im Aussehen einer Zeichnung, und nur seine Tag-Regeln, außer der für `external`, stehen höher. Die Reihenfolge, und was sie für eine Beschriftung außerhalb ihrer Form bedeutet, steht unter [Welcher Stil gewinnt](which-style-wins.md#wo-die-regeln-eines-designs-stehen).

## Entfernte Schreibweisen

Vor den Regeln schrieb man `node kind { … }`, `edge` und `edgeText`. Jedes davon ist ein Fehler, der sagt, welche Regel zu schreiben ist:

| Früher                | Schreibe                             |
| --------------------- | ------------------------------------ |
| `node default { … }`  | `style * { … }`                      |
| `node external { … }` | `style tag "external" { … }`         |
| `node person { … }`   | `style person { … }`                 |
| `edge`                | `style relationship { stroke … }`    |
| `edgeText`            | `style relationship { fontColor … }` |

## Was gemeldet wird

| Geschrieben                           | Was geschieht |
| ------------------------------------- | ------------- |
| Ein unbekannter Schlüssel             | Eine Warnung  |
| Ein unbekanntes Design nach `extends` | Eine Warnung  |
| Ein zweimal deklarierter Name         | Ein Fehler    |
| Der Name eines eingebauten Designs    | Ein Fehler    |
| Ein `extends`-Zyklus                  | Ein Fehler    |

Ein Design, das sich nicht auflösen lässt, wird als `default` gezeichnet.

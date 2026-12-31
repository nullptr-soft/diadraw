# Bundles und Bereinigung

Ein Bundle ist eine ganze Bibliothek in einer JSON-Datei: das Manifest, in das jede Zeichnung und jedes Fragment eingefügt ist. `diadraw lib build` schreibt das Bundle, und die `.ddlib`, die `diadraw lib pack` schreibt, ist dasselbe Bundle, mit gzip komprimiert. Beide Befehle stehen unter [Die Befehle von diadraw lib](commands.md).

## Was lib build tut

1. Es prüft das Manifest und bricht bei einem Fehler ab ([Das Manifest](manifest.md)).
2. Es liest das SVG jeder Form und jedes Teils, bereinigt es und legt es in das Bundle.
3. Es legt den Text jedes Fragments in das Bundle und prüft, ob sich das Fragment lesen lässt.
4. Es prüft die Lizenz ([Lizenzen](licences.md)).

Das Bundle beginnt mit `"format": "diadraw-library"` und `"formatVersion": 1`. Die Schlüssel des Manifests selbst folgen.

## Was die Bereinigung behält

Eine SVG-Datei kann Skripte und Links zu anderen Websites enthalten. Die Bereinigung liest deshalb jede Zeichnung anhand einer Liste erlaubter Elemente und Attribute und schreibt sie in einer einzigen maskierten Form zurück. Alles, was nicht auf der Liste steht, fällt weg.

| In der Zeichnung                                                                                | Was damit passiert                                |
| ----------------------------------------------------------------------------------------------- | ------------------------------------------------- |
| Formen, Gruppen, Verläufe, Muster, Beschneidungspfade, Masken, Marker, Text und Filterprimitive | Bleiben erhalten                                  |
| Skripte, Elemente `<style>`, `foreignObject` und Animationen                                    | Entfernt, samt ihrem Inhalt                       |
| Ereignis-Handler, etwa `onclick`                                                                | Entfernt                                          |
| Das Attribut `style`                                                                            | Behält nur Darstellungseigenschaften              |
| Eine CSS-Zeichenkette in Anführungszeichen                                                      | Bleibt nur in einer Schriftfamilie erhalten       |
| Ein Verweis innerhalb der Zeichnung: `#id` oder `url(#id)`                                      | Bleibt erhalten                                   |
| Ein Bild in PNG, JPEG, GIF oder WebP, eingebettet in ein `<image>`                              | Bleibt erhalten                                   |
| Jede andere URL                                                                                 | Entfernt                                          |
| Ein Link `<a>`                                                                                  | Der Link fällt weg, und was er umschließt, bleibt |

## IDs

`lib build` setzt den Namen der Bibliothek und die ID der Form vor jede ID in der Zeichnung einer Form. Die IDs eines Teils bekommen den Namen der Bibliothek, `part` und die ID des Teils. So stören sich zwei Symbole auf einer Seite nicht.

## Bei jedem Zeichnen neu bereinigt

Ein Bundle kann von irgendwem kommen, deshalb vertraut DiaDraw nicht darauf, dass es bereinigt wurde. Es bereinigt jede Zeichnung noch einmal, wenn es sie zeichnet, auf jeder Plattform.

| Was                     | Wenn die Zeichnung gezeichnet wird                                            |
| ----------------------- | ----------------------------------------------------------------------------- |
| Die IDs der Zeichnung   | Bekommen ein zweites Präfix, `lib-<alias>-<shape>-`                           |
| `colors` der Bibliothek | Nur einfache Farben bleiben: `#rgb` bis `#rrggbbaa` oder der Name einer Farbe |

`colors` enthält zwei Listen, `fill` und `stroke`: die Farben in den Zeichnungen der Bibliothek, die für die Füllung und den Umriss eines Elements stehen.

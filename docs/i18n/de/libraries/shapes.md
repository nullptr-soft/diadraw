# Formen und zusammengesetzte Formen

Eine Form ist eine Zeichnung mit einer ID, unter `shapes` im [Manifest](manifest.md):

```json
"shapes": {
  "gateway": {
    "label": "API gateway",
    "category": "Edge",
    "kind": "component",
    "svg": "shapes/gateway.svg",
    "keywords": ["api", "ingress"]
  },
  "queue": { "label": "Queue", "svg": "shapes/queue.svg", "kind": "queue" },
  "store": { "label": "Store", "base": "cylinder", "kind": "database" }
}
```

Ein Stilblock gibt einem Element eine Form:

```
style gw { shape team:gateway }
```

Eine Form, die die Bibliothek nicht hat, ist eine Warnung. Mit `team:gatway` in diesem Block:

```text
style gw: no shape "team:gatway" in its library
```

## Die Schlüssel einer Form

| Schlüssel              | Was er sagt                                                                                                                                                |
| ---------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `svg`                  | Die Zeichnung: [Das Feld svg einer Form](#das-feld-svg-einer-form)                                                                                         |
| `base`                 | Eine [Grundform](../dsl/base-shapes.md), die gezeichnet wird, wenn eine Form keine eigene Zeichnung hat                                                    |
| `viewBox`              | Die Koordinaten der Zeichnung, für `svg`-Markup ohne `<svg>`-Element                                                                                       |
| `width`, `height`      | Die Größe der Zeichnung. Ohne sie gilt die Größe, die das SVG angibt                                                                                       |
| `labelPosition`        | `inside` zeichnet den Namen des Elements über die Zeichnung. Jeder andere Wert oder keiner setzt ihn darunter. Es ist nicht der gleichnamige Stilschlüssel |
| `label`                | Ihr Name in einer Liste von Formen. Fehlt er, die ID wie ein Titel geschrieben, mit großen Anfangsbuchstaben                                               |
| `category`, `keywords` | Die Gruppe, unter der sie aufgeführt ist, und weitere Suchwörter: [Der Web-Editor](where-libraries-show-up.md#der-web-editor)                              |
| `kind`                 | Die Art des Elements, das sie zeichnet; damit ist die Form auch eine Art: [Arten im Manifest](kinds.md#formen-die-arten-sind-und-umbenannte-arten)         |
| `facts`                | Die Fakten dieser Art: [Fakten im Manifest](facts.md#wo-fakten-deklariert-werden)                                                                          |

Eine Form ohne `svg` und ohne `base` wird als Kasten gezeichnet, und `lib build` warnt davor. Einen Schlüssel, den eine Form, eine zusammengesetzte Form oder ein Teil nicht hat, meldet es nicht.

`kind` einer Form nennt eine eigene Art der Bibliothek, wenn sie eine mit diesem Namen hat. Sonst nennt es eine eingebaute Art. Dasselbe gilt für eine zusammengesetzte Form.

## Das Feld svg einer Form

| Was `svg` enthält                 | Wie es gelesen wird                                                                     |
| --------------------------------- | --------------------------------------------------------------------------------------- |
| Text mit einem `<svg`-Element     | Als die Zeichnung selbst                                                                |
| Anderer Text, der mit `<` beginnt | Als Markup, das in ein `<svg>` mit `viewBox` der Form oder mit `0 0 48 48` gesetzt wird |
| Jeder andere Text                 | Als Pfad einer SVG-Datei im Ordner der Bibliothek                                       |

`lib build` liest die Zeichnung, bereinigt sie und legt sie ins Bundle ([Bundles und Bereinigung](bundles.md)). Bei einer Zeichnung, die es nicht verwenden kann, hält es an:

```text
team-shapes: error: shapes.gateway.svg: Cannot read shapes/gatway.svg
team-shapes: error: shapes.gateway.svg: Not an SVG with a viewBox or size
```

## Eine offene Bibliothek

Manche Symbolsätze haben mehr Namen, als ein Manifest aufführen kann. `open` nimmt jeden Formnamen an und zeichnet jede dieser Formen als eine einzige Grundform:

```json
"open": { "base": "image" }
```

Ohne `base` ist diese Form `image`. Eine Form, die die Bibliothek aufführt, wird weiterhin nach ihrem eigenen Eintrag gezeichnet.

Die mit DiaDraw gelieferten `plantuml-`-Bibliotheken sind offen: Jede nimmt die Namen eines der Symbolsätze von PlantUML an. Sie schreiben unter `open` auch ein `kind`, das heute nichts liest.

Ein Name einer offenen Bibliothek ist eine Form, keine Art. `x = icons:anything "X"` ist eine Warnung, die sagt, dass die Art und ein Stilblock zu schreiben sind.

## Zusammengesetzte Formen

Eine zusammengesetzte Form ist eine Form, die aus anderen Formen gezeichnet wird. Ein Dokument nennt sie so, wie es eine Form nennt.

```json
"composites": {
  "gateway_with_queue": {
    "width": 120,
    "height": 48,
    "parts": [
      { "shape": "gateway", "x": 0, "y": 0, "width": 48, "height": 48 },
      { "shape": "queue", "x": 72, "y": 0, "width": 48, "height": 48 }
    ]
  }
}
```

| Schlüssel                       | Was er sagt                                                                                                       |
| ------------------------------- | ----------------------------------------------------------------------------------------------------------------- |
| `width`, `height`               | Die Maße der zusammengesetzten Form. Beide sind nötig                                                             |
| `parts`                         | Die Formen, aus denen sie gezeichnet wird, jede mit `shape`, `x`, `y`, `width` und `height` innerhalb dieser Maße |
| `kind`                          | Die Art des Elements, das eine Liste von Formen für sie hinzufügt                                                 |
| `label`, `category`, `keywords` | Wie bei einer Form                                                                                                |

`shape` eines Teils ist eine Form dieser Bibliothek oder `dep:shape` aus einer [Abhängigkeit](manifest.md#abhängigkeiten). Eine zusammengesetzte Form kann es nicht sein. Eine zusammengesetzte Form kann auch nicht die ID einer Form haben.

Ein Teil braucht eine Form mit `svg`. Ein Teil, dessen Form nur `base` hat, wie `store` im Beispiel, fehlt in der Zeichnung, und nichts meldet es.

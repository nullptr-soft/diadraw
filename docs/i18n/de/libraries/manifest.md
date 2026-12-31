# Das Manifest

Der Quellordner einer Bibliothek enthält `diadraw-library.json`, das Manifest. Es nennt die Bibliothek und führt auf, was sie enthält. `diadraw lib init` schreibt ein erstes, und `diadraw lib build` prüft es und baut daraus die Bibliothek ([Die Befehle von diadraw lib](commands.md)).

```json
{
  "name": "team-shapes",
  "version": "0.1.0",
  "description": "Shapes for our services",
  "license": "MIT",
  "source": { "kind": "original" },
  "shapes": {
    "gateway": {
      "label": "API gateway",
      "category": "Edge",
      "kind": "component",
      "svg": "shapes/gateway.svg",
      "width": 48,
      "height": 48,
      "keywords": ["api", "ingress"]
    },
    "queue": { "label": "Queue", "svg": "shapes/queue.svg", "kind": "queue" },
    "store": { "label": "Store", "base": "cylinder", "kind": "database" }
  },
  "kinds": {
    "edge": {
      "label": "Edge service",
      "description": "Anything that terminates client traffic",
      "shape": "gateway",
      "stereotype": "edge"
    },
    "topic": { "label": "Topic", "base": "hexagon", "fill": "#fde68a", "stroke": "#b45309" }
  },
  "composites": {
    "gateway_with_queue": {
      "width": 120,
      "height": 48,
      "parts": [
        { "shape": "gateway", "x": 0, "y": 0, "width": 48, "height": 48 },
        { "shape": "queue", "x": 72, "y": 0, "width": 48, "height": 48 }
      ]
    }
  },
  "fragments": {
    "edge": {
      "label": "Gateway in front of a service",
      "params": [{ "name": "service", "default": "api" }],
      "text": "fragments/edge.draw"
    }
  },
  "mappings": { "drawio": { "mxgraph.team.gateway": "gateway" } },
  "themes": {
    "corporate": {
      "extends": "default",
      "background": "#fafafa",
      "rules": [
        {
          "kind": "system",
          "style": { "fill": "#aa0000", "stroke": "#7a0000", "fontColor": "#ffffff" }
        },
        { "tag": "external", "style": { "fill": "#e5e5e5" } },
        { "target": "relationships", "style": { "stroke": "#4a4a4a" } }
      ]
    }
  },
  "dependencies": { "c4": "^1" }
}
```

## Die Felder

| Feld                                 | Inhalt                                                                                                                                           |
| ------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------ |
| `name`, `version`, `description`     | Der Name der Bibliothek, ihre Version und ein Satz über sie: [Name und Version](#name-und-version)                                               |
| `license`, `licenseNotes`, `source`  | Die Lizenz der Zeichnungen und ihre Herkunft: [Lizenz und Quelle](#lizenz-und-quelle)                                                            |
| `shapes`                             | Zeichnungen, die `shape` in einem Stilblock nennt: [Formen und zusammengesetzte Formen](shapes.md)                                               |
| `open`                               | Dass jeder Formname angenommen wird: [Eine offene Bibliothek](shapes.md#eine-offene-bibliothek)                                                  |
| `colors`                             | Die Farben in den Zeichnungen, die für die eigenen eines Elements stehen: [Bundles und Bereinigung](bundles.md#bei-jedem-zeichnen-neu-bereinigt) |
| `composites`                         | Formen, die aus anderen Formen gezeichnet werden: [Zusammengesetzte Formen](shapes.md#zusammengesetzte-formen)                                   |
| `kinds`                              | Elementarten: [Arten im Manifest](kinds.md)                                                                                                      |
| `parts`                              | Die Zeichnungen, aus denen sich `drawing` einer Art zusammensetzt: [Eine Zeichnung aus Teilen](kind-looks.md#eine-zeichnung-aus-teilen)          |
| `relationships`, `plainRelationship` | Linienarten und die Fakten einer einfachen Linie: [Beziehungsarten im Manifest](relationships.md)                                                |
| `notations`                          | Andere Möglichkeiten, die Arten der Bibliothek zu zeichnen: [Notationen im Manifest](notations.md)                                               |
| `themes`                             | Designs, die ein Dokument wählen kann: [Designs](#designs)                                                                                       |
| `fragments`                          | Stücke von DiaDraw-Text zum Einfügen: [Fragmente](#fragmente)                                                                                    |
| `mappings`                           | Die Namen, die andere Formate für den Inhalt der Bibliothek verwenden: [Zuordnungen](#zuordnungen)                                               |
| `renamed`                            | Die Arten, die eine Version umbenannt hat, und was jetzt zu schreiben ist: [Umbenannte Arten](#umbenannte-arten)                                 |
| `dependencies`                       | Die Bibliotheken, deren Namen diese verwendet: [Abhängigkeiten](#abhängigkeiten)                                                                 |

Die ID einer Form, einer zusammengesetzten Form, einer Art, einer Beziehungsart, eines Teils, eines Designs, einer Notation oder eines Fragments ist ein Bezeichner: ein Buchstabe oder `_`, dann Buchstaben, Ziffern und `_`.

Jeden anderen Schlüssel kopiert `lib build` unverändert ins Bundle. Die mit DiaDraw gelieferten Bibliotheken nennen so ihren Autor (`author`).

## Name und Version

| Feld          | Was angenommen wird                                                                                                     |
| ------------- | ----------------------------------------------------------------------------------------------------------------------- |
| `name`        | Kleinbuchstaben, Ziffern, `-`, `.` und `_`, wie im Namen eines npm-Pakets. Davor kann ein npm-Scope stehen: `@acme/kit` |
| `version`     | Eine Semver-Version wie `1.0.0`                                                                                         |
| `description` | Ein Satz, der sagt, was die Bibliothek ist                                                                              |

Ein Name beginnt mit einem Buchstaben oder einer Ziffer, der npm-Scope ebenso. Er ist höchstens 214 Zeichen lang.

## Lizenz und Quelle

`license` ist ein SPDX-Ausdruck für die Zeichnungen, und `licenseNotes` enthält Bedingungen, die darüber hinausgehen. Ein Manifest ohne `license` ist ein Fehler. [Lizenzen](licences.md) sagt, welche Lizenzen `lib build` annimmt.

`source` hält fest, woher die Zeichnungen stammen:

| Schlüssel | Was er sagt                                                                                                         |
| --------- | ------------------------------------------------------------------------------------------------------------------- |
| `kind`    | `original` für ein eigenes Werk der Bibliothek. Die eingebauten Bibliotheken schreiben auch `other`                 |
| `url`     | Die Seite oder das Repository, aus dem die Zeichnungen stammen                                                      |
| `sets`    | Die Schablonendateien, in einer Bibliothek, die `lib build --drawio` erstellt hat. Ihr `kind` ist `drawio-stencils` |

Die Lizenzprüfung liest `kind` und `url`. Sonst liest nichts `source`.

## Designs

Ein Dokument wählt das Design einer Bibliothek mit `theme team:corporate` und baut mit `theme mine extends team:corporate { … }` darauf auf ([Eigene Designs](../dsl/your-own-themes.md)). Das Manifest schreibt ein Design als JSON:

| Schlüssel                    | Was er sagt                                                                                                                |
| ---------------------------- | -------------------------------------------------------------------------------------------------------------------------- |
| `extends`                    | Das Design, von dem es ausgeht: ein eingebautes Design, ein anderes Design dieser Bibliothek oder `dep:theme`              |
| `label`, `description`       | Ein Name für das Design und ein Satz darüber                                                                               |
| `background` und die übrigen | Die [Schlüssel eines Designs](../dsl/your-own-themes.md#schlüssel-eines-designs), wie das Design eines Dokuments sie setzt |
| `rules`                      | Eine Liste von Regeln; jede ist das Aussehen der Elemente oder Linien, die sie erreicht                                    |

Ein Name in `extends`, den die Bibliothek und DiaDraw beide haben, meint das Design der Bibliothek. Ein Design, das seinen eigenen Namen erweitert, erweitert das eingebaute.

### Die Regeln eines Designs

| Schlüssel | Was er sagt                                                                                           |
| --------- | ----------------------------------------------------------------------------------------------------- |
| `target`  | `elements` oder `relationships`. Fehlt es, gilt die Regel für Elemente                                |
| `kind`    | Die Art, die sie erreicht: eine eingebaute Art, eine Art dieser Bibliothek oder `dep:kind`            |
| `tag`     | Der Tag, den sie erreicht                                                                             |
| `style`   | Die Stilschlüssel, die sie setzt, für ein Element oder eine Linie. Ein Stilwert ist eine Zeichenkette |

Eine Regel ohne `kind` und ohne `tag` erreicht jedes Element oder jede Linie. Eine Regel für Linien nennt eine Beziehungsart der Bibliothek oder `async`.

| In einem Design                                         | Was `lib build` sagt                                    |
| ------------------------------------------------------- | ------------------------------------------------------- |
| `shape` im `style` einer Regel                          | Ein Fehler: Ein Design färbt, was ein Dokument zeichnet |
| Ein `target`, das keines der beiden ist                 | Ein Fehler                                              |
| Eine Art, die weder die Bibliothek noch DiaDraw hat     | Eine Warnung, die die nächstliegende Art nennt          |
| Ein Schlüssel, den ein Design oder eine Regel nicht hat | Eine Warnung                                            |
| Die alten Schlüssel `nodes`, `edge` und `edgeText`      | Ein Fehler, der die zu schreibende Regel zeigt          |

## Fragmente

Ein Fragment ist ein Stück DiaDraw-Text, das ein Editor in ein Modell einfügt.

| Schlüssel                          | Was er sagt                                                                                               |
| ---------------------------------- | --------------------------------------------------------------------------------------------------------- |
| `text`                             | Der Text selbst oder der Pfad einer `.draw`-Datei im Ordner der Bibliothek                                |
| `params`                           | Eine Liste von Parametern, jeder mit einem `name` und einem `default`                                     |
| `label`, `description`, `category` | Sein Name, ein Satz darüber und seine Gruppe in einer Liste. Ohne `category` ist die Gruppe **Fragments** |

Der Text kommt in `model { … }`. Er kann zwei Arten von Feldern zum Ausfüllen enthalten:

| Feld zum Ausfüllen | Was an seiner Stelle geschrieben wird                                        |
| ------------------ | ---------------------------------------------------------------------------- |
| `${alias}`         | Der Alias, unter dem das Dokument die Bibliothek importiert                  |
| `${name}`          | Der Wert des Parameters, sonst sein `default`, sonst der Name des Parameters |

`fragments/edge.draw` aus dem Beispiel könnte so aussehen:

```
gw = ${alias}:edge "Gateway"
${service} = system "Service"
gw -> ${service}
```

`lib build` setzt die Vorgabewerte ein und liest das Ergebnis. Ein Fragment, das sich nicht lesen lässt, ist ein Fehler:

```text
team-shapes: error: fragments.edge: Fragment does not parse: Expected an element kind after =, such as container, found "=" (line 1)
```

[Wo Bibliotheken auftauchen](where-libraries-show-up.md) sagt, wo ein Editor ein Fragment anbietet.

## Zuordnungen

`mappings` hält die Namen fest, die andere Formate für den Inhalt der Bibliothek verwenden. Unter jedem Format führt ein Name dieses Formats zur ID einer Form oder einer Art:

| Format                               | Seine Namen                                                           |
| ------------------------------------ | --------------------------------------------------------------------- |
| `drawio`                             | Der Stilname einer draw.io-Form, etwa `mxgraph.team.gateway`          |
| `plantuml`                           | Ein PlantUML-Makro, etwa `Person_Ext`                                 |
| `plantuml-include`, `plantuml-local` | Ein Muster für den Pfad eines `!include`, jedes mit `"*"` geschrieben |
| `structurizr`                        | Eine Structurizr-Form, etwa `WebBrowser`                              |
| `bpmn`                               | Ein BPMN-Elementtyp, etwa `startEvent`                                |

Die Importer kennen die mit DiaDraw gelieferten Bibliotheken und die Schablonensätze von draw.io ([draw.io-Schablonen](drawio-stencils.md)). Die `mappings` einer Bibliothek, die du hinzufügst, lesen sie nicht. Eine draw.io-Zelle mit `mxgraph.team.gateway` aus dem Beispiel wird deshalb trotzdem als einfacher Kasten mit Symbol importiert.

## Umbenannte Arten

`renamed` bewahrt die alten IDs von Arten und Beziehungsarten auf, die eine Version umbenannt hat:

```json
"renamed": {
  "kinds": { "lb": "${alias}:edge" },
  "relationships": { "called": "${alias}:calls" }
}
```

Ein Dokument, das noch eine alte ID schreibt, bekommt einen Fehler, der sagt, was jetzt zu schreiben ist:

```text
"team:lb" was renamed: write team:edge
```

Bei einer Bibliothek, die du hinzufügst, bekommen drei Stellen diesen Fehler nicht:

| Wo die alte ID steht                                                   | Was die Stelle bekommt                                           |
| ---------------------------------------------------------------------- | ---------------------------------------------------------------- |
| Ein Block `style relationship`                                         | Eine Warnung, dass die Bibliothek keine solche Beziehungsart hat |
| Eine Art, die auf einer Beziehungsart aufbaut: `kind r = team:invokes` | Eine Warnung, dass die Bibliothek keine solche Art hat           |
| `include` oder `exclude` einer Ansicht                                 | Nichts                                                           |

Bei einer eingebauten Bibliothek sind auch das Fehler, der zweite erst, wenn eine Linie die Art verwendet.

`${alias}` steht für den Alias des Dokuments, wie in einem Fragment. Der Text kann mehr sagen als eine Art, wie `"${alias}:start trigger timer"` in bpmn. Wo nur eine Art passt, etwa in einer Stilregel, nennt die Meldung die Art: den Text bis zum ersten Leerzeichen.

## Abhängigkeiten

`dependencies` nennt die Bibliotheken, deren Namen diese verwendet, jede mit einem Versionsbereich:

```json
"dependencies": { "c4": "^1" }
```

Ein Name aus einer Abhängigkeit wird `dep:id` geschrieben: `c4:person` ist die Form `person` aus `c4`. `dep` ist der Alias, den die Abhängigkeit hat, wenn sie ohne `as` importiert wird ([Eine Bibliothek importieren](importing.md)); aus `team-shapes` wird also `team_shapes`.

| Wo                                    | Was `dep:id` dort benennt                 |
| ------------------------------------- | ----------------------------------------- |
| Ein Teil einer zusammengesetzten Form | Eine Form                                 |
| `shape` einer Art                     | Eine Form oder eine zusammengesetzte Form |
| `extends` eines Designs               | Ein Design                                |
| `kind` einer Designregel              | Eine Art                                  |

Ein Dokument, das die Bibliothek importiert, muss auch die Abhängigkeit importieren. DiaDraw liest `c4:person` dann unter dem Alias, den das Dokument `c4` gibt. Ohne diesen Import wird der Teil, die Form oder das Design weggelassen, und nichts meldet es.

`lib build` warnt bei einem Teil und bei `shape` einer Art, wenn deren Bibliothek nicht unter den Abhängigkeiten steht. Es prüft, ob ein Bereich als Bereich geschrieben ist. Nichts vergleicht damit die Version, die das Dokument importiert.

## Was lib build meldet

`lib build` prüft das ganze Manifest, bevor es baut. Ein Fehler hält es an, eine Warnung nicht. Jede Meldung beginnt mit dem Ordner der Bibliothek, wie er eingegeben wurde, und der Stelle im Manifest:

```text
team-shapes: error: version: version must be a semver version such as 1.0.0
team-shapes: warning: shapes.empty: Shape has neither svg nor base; it draws as a box
```

[Fakten im Manifest](facts.md#was-lib-build-und-lib-add-melden) sagt, was `lib add` bei einer schon gebauten Bibliothek meldet.

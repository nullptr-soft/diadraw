# Formenbibliotheken

Eine Bibliothek ist eine benannte, versionierte Sammlung von **Formen** (Zeichnungen), **zusammengesetzten Formen** (aus anderen Formen aufgebaut), **Arten** (nicht in die DSL eingebauten Elementarten) und **Fragmenten** (einfügbaren Stücken DiaDraw-Quelltext). Hinzu kommen **Zuordnungen** für die Namen anderer Werkzeuge. Über Bibliotheken lässt sich DiaDraw erweitern: Ein Plugin ist eine Bibliothek. Dokumente nennen die verwendeten Bibliotheken; die Host-Anwendungen lösen sie auf. Beim Rendern und Importieren erfolgt kein Netzwerkzugriff.

```
use "c4@^1"
use "aws-icons@^2.1" as aws

style user { shape c4.person }
style fn { shape aws.lambda }

model {
  user = person "User"
  fn = component "Handler" classifier "Node"
  user -> fn
}
```

- `use "<name>[@<range>]" [as <alias>]` steht vor dem Modell. Ohne `as` dient das letzte Namenssegment als Alias, wobei Sonderzeichen durch `_` ersetzt werden (`@acme/cloud-shapes` → `cloud_shapes`). Aliase müssen im Dokument eindeutig sein.
- `shape <alias>.<shape>` verweist auf eine einfache oder zusammengesetzte Form der Bibliothek. Kann der Host den Verweis nicht auflösen, erscheint die übliche Form der Elementart. `diadraw check`, `diadraw render` und der Editor geben eine Warnung aus.
- `<id> = <alias>.<kind>` deklariert ein Element einer von der Bibliothek ergänzten Art (siehe [Elementarten](#elementarten)). Eine unbekannte Art erscheint mit derselben Warnung als Kasten.
- Versionsbereiche folgen SemVer: `^1`, `~1.2`, `1.x`, `>=1.2 <2`, `1.2 - 1.6`, `^1 || ^2` oder exakte Versionen.

## Auflösung

Für ein `use` gilt folgende Suchreihenfolge:

1. die Version, die `diadraw-lock.json` für genau dieses `name@range` festschreibt (die nächstgelegene Lockdatei im Dokumentverzeichnis oder darüber), sofern sie im Cache liegt;
2. die höchste zum Bereich passende Version im Cache;
3. die höchste zum Bereich passende eingebaute Version.

Der Cache liegt unter `$DIADRAW_CACHE`, andernfalls unter `$XDG_CACHE_HOME/diadraw/libraries`, sonst unter `~/.cache/diadraw/libraries`. Er enthält ein JSON-Bundle je Version. Hier wird nichts heruntergeladen: Eine Bibliothek, die an keinem dieser Orte liegt, wird als nicht installiert gemeldet. Die Web-App enthält nur die eingebauten Bibliotheken.

## Befehle

```bash
diadraw lib init shapes --name team-shapes   # manifest, an example shape and fragment, README
diadraw lib build shapes                     # check and build → shapes/dist/library.json
diadraw lib pack shapes                      # → shapes/dist/team-shapes-0.1.0.ddlib and its integrity
diadraw lib add shapes/dist/team-shapes-0.1.0.ddlib   # install into the cache, pin in diadraw-lock.json
diadraw lib add https://example.com/libs/aws-icons-2.1.0.ddlib
diadraw lib add c4@^1                        # pin a built-in (or cached) library
diadraw lib install                          # make the cache hold everything the lockfile pins
diadraw lib list                             # built-in and installed libraries
diadraw lib build --drawio stencils.min.js --set aws4,flowchart -o libs
```

`add` akzeptiert einen Bibliotheksordner, eine `.ddlib`-Datei, ein `.json`-Bundle, eine `http(s)`-URL oder `name[@range]` einer eingebauten oder im Cache vorhandenen Bibliothek. Der Befehl gibt die einzufügende `use`-Zeile aus. Nur `add` und `install` greifen auf das Netzwerk zu, und nur für URLs, die an `add` übergeben wurden oder in der Lockdatei stehen. `install` prüft jedes Bundle gegen den `integrity`-Wert der Lockdatei (`sha256-…` des kanonischen Bundle-JSON) und die festgeschriebene Version.

Die Lockdatei `diadraw-lock.json` gehört in die Versionsverwaltung:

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

`resolved` ist ein Pfad relativ zur Lockdatei, eine URL, `builtin` oder `cache:<name>@<version>` für eine Bibliothek, die ausschließlich im lokalen Cache lag (und die `install` daher anderswo nicht wiederherstellen kann).

## Das Manifest

Der Quellordner einer Bibliothek enthält `diadraw-library.json`:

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
    "gateway_with_store": {
      "width": 120,
      "height": 48,
      "parts": [
        { "shape": "gateway", "x": 0, "y": 0, "width": 48, "height": 48 },
        { "shape": "store", "x": 72, "y": 0, "width": 48, "height": 48 }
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

| Feld              | Bedeutung                                                                                                                                                                                                                                                                                                                                                                                                                                                                        |
| ----------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `name`, `version` | Name im npm-Stil (Kleinbuchstaben, `-._`, optional `@scope/`), SemVer-Version                                                                                                                                                                                                                                                                                                                                                                                                    |
| `license`         | SPDX-Ausdruck für die Zeichnungen; `licenseNotes` für zusätzliche Bedingungen                                                                                                                                                                                                                                                                                                                                                                                                    |
| `source`          | Herkunft der Zeichnungen: `original`, `drawio-stencils`, `plantuml-stdlib`, `svg`, `other`, mit `url`, `commit`, `sets`                                                                                                                                                                                                                                                                                                                                                          |
| `shapes`          | ID (ein Bezeichner) → `svg` (Dateipfad oder Inline-Markup) oder `base` (Grundform des Renderers), `label`, `category`, `kind` für neue Elemente, Größe, `keywords`, `style`                                                                                                                                                                                                                                                                                                      |
| `composites`      | eine aus `parts` aufgebaute Form; jeder Teil ist eine Form dieser Bibliothek (oder `dep.shape` aus einer Abhängigkeit), platziert im Rahmen der zusammengesetzten Form                                                                                                                                                                                                                                                                                                           |
| `kinds`           | ID (ein Bezeichner) → Elementart: `shape` (einfache oder zusammengesetzte Form dieser Bibliothek oder `dep.shape`) oder `base`, `kind` (die Art, auf der sie aufbaut), `fill`, `stroke`, `fontColor`, `stereotype`, `width` und `height` (ihre Standardgröße), `hideName`, `owns`, `closed`, `compartments`, `marks`, `factStyles` und `facts` (siehe unten), `label`, `description`, `category`, `keywords`, `abstract`, `drawing`, `on`                                        |
| `parts`           | ID → `svg`: die Zeichnungen, aus denen das `drawing` einer Art zusammengesetzt wird                                                                                                                                                                                                                                                                                                                                                                                              |
| `renamed`         | `kinds` und `relationships`, je alte ID → was jetzt zu schreiben ist (`${alias}` steht für den Alias, wie in `fragments`)                                                                                                                                                                                                                                                                                                                                                        |
| `fragments`       | DiaDraw-Quelltext (`.draw`-Datei oder inline) für das Innere von `model { … }`; `${param}` übernimmt einen Parameter, `${alias}` den Alias, unter dem die Bibliothek verwendet wird                                                                                                                                                                                                                                                                                              |
| `open`            | beliebige Formnamen akzeptieren und als `base` zeichnen (für Symbolsätze ohne Namensliste)                                                                                                                                                                                                                                                                                                                                                                                       |
| `mappings`        | je Format (`plantuml`, `plantuml-include`, `plantuml-local`, `structurizr`, `drawio`, `bpmn`): Fremdname → Form-ID                                                                                                                                                                                                                                                                                                                                                               |
| `themes`          | ID → Design wie in `theme … { … }` ([dsl.md](dsl.md#eigene-designs)): `extends` (Design dieser Bibliothek, eingebautes Design oder `dep.theme`; ein Design dieser Bibliothek hat Vorrang vor einem gleichnamigen eingebauten, außer ein Design erweitert seinen eigenen Namen), Designschlüssel, `rules` (Objekte aus `target`, `kind`, `tag` und `style` wie im Modell-JSON: eine Art ist eingebaut, eine eigene dieser Bibliothek, unter ihrem Alias gelesen, oder `dep.kind`) |
| `dependencies`    | Bibliotheken, auf denen zusammengesetzte Formen aufbauen: `name` → Versionsbereich                                                                                                                                                                                                                                                                                                                                                                                               |

`kind` einer einfachen oder zusammengesetzten Form (die Art des von der Palette dafür eingefügten Elements) bezeichnet eine bibliothekseigene Art, wenn es dort eine dieses Namens gibt, andernfalls eine eingebaute Art.

## Elementarten

Dreizehn Elementarten sind in die DSL eingebaut (`person`, `system`, `container`, `component`, `database`, `queue`, `process`, `decision`, `start`, `end`, `note`, `group` und `port`); die UML-, BPMN-, ER- und Flussdiagramm-Arten gehören den eingebauten Bibliotheken `uml`, `bpmn`, `er` und `flowchart`. Eine Bibliothek ergänzt weitere unter `kinds`. Dokumente verwenden sie über den Alias:

```
use "team-shapes@^0.1" as team

model {
  lb = team.edge "Load balancer"
  orders = team.topic "Orders"
  lb -> orders
}
```

Eine Art bestimmt das Aussehen ihrer Elemente. Alles andere (Beschriftungen, `classifier`, Kindelemente, Ports, Beziehungen, Ansichten) funktioniert wie bei jedem Element.

- **Form.** `shape` zeichnet die Elemente mit einer Bibliothekszeichnung (Größe und Beschriftung wie bei einem `shape`-Verweis), `base` mit einer Grundform des Renderers (`hexagon`, `cylinder`, …). Ein eigenes `shape` des Elements hat Vorrang.
- **Farben.** `fill`, `stroke` und `fontColor` sind das eigene Aussehen der Art, wie bei einer deklarierten Art: Sie werden über die Regeln des Designs gezeichnet (auch über dessen Regel für die Art oder für `tag "external"`), und die Stilblöcke des Dokuments über sie.
- **Aufgebaut auf.** `kind` nennt eine andere Art der Bibliothek, auf der diese aufbaut: deren Fakten und Aussehen gelten auch für sie, und Stilregeln und `include` für jene Art erreichen ihre Elemente (`style bpmn.event { … }` erreicht jedes BPMN-Ereignis). Auf einer `abstract`-Art wird nur aufgebaut: Ein Element davon ist ein Fehler, der die zu schreibenden Arten nennt.
- **Fakten.** `facts` sind, was ihre Elemente über sich angeben (`trigger timer`), wie in [dsl.md](dsl.md); eine auf einer anderen aufbauende Art hat auch deren Fakten.
- **Zeichnung.** `drawing` setzt die Notation der Art aus den `parts` der Bibliothek nach den Fakten ihrer Elemente zusammen: `width` und `height` (der Rahmen), `labelPosition` (`inside`; sonst steht der Name darunter), `row` (`x`, `y` und `step`: wo Markierungen entlang einer Kante zentriert werden) und `layers`, in Reihenfolge gezeichnet. Der `part` einer Ebene nennt einen Teil oder mit `{fact}` den Teil für den Wert des Fakts (`marker_{trigger}` ist `marker_timer` für `trigger timer`; da der Name eines Teils seinen Wert bis zum nächsten `_` nennt, ist `marker_timer_filled` kein `marker_{trigger}`); `if` zeichnet sie nur für diese Werte, `unlessStyle` nicht, wenn der Stil des Elements diesen Wert hat (`{"gatewayMarker": "0"}`; ein Ein/Aus-Schlüssel nimmt `"1"` oder `"0"`, wie im Stil einer Art), und `row: true` setzt sie in die Reihe. `lib build` prüft, dass die Fakten, die eine Ebene nennt, die der Art oder einer Art sind, auf der sie aufbaut.
- **Auf einem anderen Element.** `on: true` sagt, dass ihre Elemente auf dem Rand eines anderen sitzen (`bpmn.boundary … on review`): Eines ohne `on` erzeugt eine Warnung, ebenso ein Element mit `on` einer anderen Art auf derselben Basis.
- **Größe.** `width` und `height`, zusammen angegeben, sind die Größe, in der ihre Elemente gezeichnet werden, wenn eine Ansicht keine setzt (`size a 40, 40` gewinnt): Der Lollipop der `uml`-Bibliothek ist 24 × 24.
- **Kein Name.** `hideName: true` zeichnet ihre Elemente ohne Namen, außer einer ist angegeben: Ein Startknoten der `uml`-Bibliothek ist `begin = uml.initial`, und `begin = uml.initial "Start"` zeigt Start.
- **Bereiche.** `compartments` listet die Bereiche, die ihre Elemente zeichnen, in Reihenfolge: jeder ein Name (`"slot"`) oder `{ "name", "title", "keepEmpty", "placement" }`. Eine Zeile wird mit dem Namen des Bereichs geschrieben (`slot "id = 42"`), und ein Wort, für das die Art keinen Bereich hat, ist ein Fehler. `title` überschreibt den Bereich kursiv (`"extension points"`), `keepEmpty: true` zeichnet ihn auch ohne Zeilen (die Attribute einer Klasse), und `placement: "corner"` zeichnet ihn in einem gestrichelten Kasten in der oberen rechten Ecke (die Vorlagenparameter einer Klasse; höchstens ein Bereich). Ein Name kann nicht der einer anderen Klausel (`classifier`, `tag`, `on`, …), eine Angabe eines Endes (`composite`, …) oder ein Stilschlüssel (`fill`, …) sein. Siehe [Bereiche](dsl.md#bereiche).
- **Geschlossen.** `closed: true` macht die Kindelemente eines Elements zu seiner Definition: Eine Ansicht von allem (`*` und dort eine Art oder ein Tag) lässt sie weg und zeichnet das Element selbst, und eine `view … of` des Elements zeichnet sie. Eine Ansicht, die eines davon nennt, zeigt es. Der vordefinierte Prozess der Bibliothek `flowchart` ist geschlossen: Das Hauptdiagramm zeichnet den Aufruf, eine Ansicht von ihm das Unterprogramm.
- **Tabellen und Zeilen.** Eine Art auf der Grundform `table` zeichnet ihre Elemente, wenn alle Kindelemente als `row` gezeichnet werden, als Tabelle: den Namen in einer Kopfzeile und jedes Kindelement darunter als Zeile, die das Layout nicht als eigenen Kasten platziert (eine Tabelle mit einem anderen Kindelement ist ein gewöhnlicher Container; ein Port zählt nicht). Eine Art auf `row` ist eine solche Zeile: ihr Name in einer Zeile, ihre Klassifikatoren rechts und eine Spalte für ihre `marks`, also was die Zeile für einen Fakt zeigt, den sie angibt (`"marks": { "key": { "text": "PK" } }` zeigt `PK`; eine Markierung ohne `text`, `"alternate": {}`, zeigt den Wert des Fakts, `AK1`). Die Kindelemente einer Zeile sind eingerückte Zeilen derselben Tabelle. Eine Linie zu einer Zeile verlässt die Tabelle an der Seite dieser Zeile. Keine der beiden hat Bereiche. So werden Entität und Attribut der `er`-Bibliothek gezeichnet.
- **Kategoriemengen und exklusive Bögen.** Eine Art auf der Grundform `category` wird aus den Linien gezeichnet, die `in` ihren Elementen sind, als Kreis zwischen dem Element, das sie teilen, und ihren anderen Enden (siehe [die DSL-Referenz](dsl.md#kategoriemengen-und-exklusive-bögen)). Ihr Kreis nimmt seine Zeichen aus den Fakten, die die Art deklariert, geschrieben oder ihre Vorgaben: `o`, wenn `overlap` `overlapping` ist (sonst `d`), und einen doppelten Stiel, wenn `complete` `true` ist; eine Art, die keinen von beiden deklariert, zeichnet `d` und einen einfachen Stiel. Eine Art auf `arc` wird über ihre Linien nahe dem Element gezeichnet, das sie teilen, und nimmt im Layout keinen Platz ein. So werden `category` und `arc` der `er`-Bibliothek gezeichnet.
- **Fakt-Darstellung.** `factStyles` gibt die Stilschlüssel, die ein Fakt dem Aussehen der Art hinzufügt, wenn ein Element ihn angibt und er nicht `false` ist, unter den Stilblöcken: `"factStyles": { "key": { "fontStyle": "4" } }` unterstreicht den Namen eines Schlüsselattributs. Unter `relationships` gilt dasselbe für Linien, und `endArrows` gibt die Pfeilspitze, die eine Multiplizität an ihrem Ende statt ihres Texts zeichnet (`"1..*": { "arrow": "ERoneToMany" }`, ein Krähenfuß).
- **Fakten.** `facts` deklariert, was ein Element der Art angeben kann (`"key": { "type": "bool", "default": false }`). Ein Dokument schreibt sie als Klauseln (`key true`, `alternate "AK1"`), siehe [Fakten](#fakten) unten.
- **Was sie besitzt.** `owns`, eine Liste von Arten der Bibliothek, ist alles, was ein Element der Art in sich haben darf (eine darauf aufbauende Art zählt mit); alles andere, was darin deklariert ist, ist ein Fehler, der das stattdessen zu schreibende `in` zeigt. Die Lane der Bibliothek `bpmn` hat `"owns": ["lane"]`: Eine Lane besitzt ihre untergeordneten Lanes, und ihre Flussknoten bleiben im Pool und sagen `in` der Lane. Ein Element `in` einer solchen Gruppe erhält eine Warnung, wenn es nicht direkt im Besitzer der Gruppe deklariert ist, in zwei Gruppen eines Besitzers ist oder in einer Gruppe und der Gruppe, die sie enthält. Die Sprache prüft `owns` nur für die eingebauten Bibliotheken.
- **Stereotyp.** Ein Element dieser Art mit Kindelementen erscheint als Begrenzung mit der Beschriftung `Name [stereotype]`.
- **Wo die Arten erscheinen.** Der Sprachserver vervollständigt `alias.`-Arten nach `=` und warnt an der Art selbst, wenn die Bibliothek sie nicht enthält. `diadraw check` und `render` warnen ebenso. Die Webpalette listet sie unter _Kinds_ auf. Das Hinzufügen deklariert ein Element dieser Art.

Arten bleiben im Modell qualifiziert (`team.topic`) und gehen bei der Textausgabe des Dokuments nicht verloren.

Eine Form, deren Manifesteintrag ein `kind` hat, ist zugleich eine Art und wird mit dieser Form gezeichnet: `db = c4.database "Orders"` ist eine Datenbank. Eine Art, die die Bibliothek unter `renamed` führt, ist ein Fehler, der die neue Schreibweise zeigt. Das `kind` einer Art nennt die Art, auf der sie aufbaut, eine eingebaute oder eine andere der Bibliothek (`"merge": { "kind": "process", "base": "merge" }`): Ein Stilblock oder Selektor für diese Art erreicht sie wie bei einer deklarierten Art, und ohne eigenes `base` oder `shape` wird sie wie diese Art gezeichnet: mit der nächsten `shape` entlang der Arten, auf denen sie aufbaut, und dem nächsten Umriss für Layout und Exporte. Wie eine deklarierte Art übernimmt sie auch die Bereiche der Bibliotheksarten, auf denen sie aufbaut (vor ihren eigenen; ein Bereich, den sie wiederholt, bleibt an der Stelle der Basis, und `lib build` warnt davor), und deren nächste `width` und `height` sowie `hideName`, wenn sie keine angibt. Ein Dokument kann außerdem eigene Arten auf Basis einer Bibliotheksart oder einer eingebauten Art deklarieren ([dsl.md](dsl.md#eigene-arten)).

### Fakten

Eine Art, eine Form, die eine Art zeichnet, eine Beziehungsart und `plainRelationship` können `facts` deklarieren: Klauseln, die ihre Elemente oder Linien angeben (`trigger message`, [dsl.md](dsl.md#fakten-von-arten)). Jeder Fakt ist ein Name mit den `values`, die er annimmt, oder einem `type`, dazu optional `default` und `description`:

```json
{
  "name": "team-flows",
  "version": "1.0.0",
  "license": "MIT",
  "kinds": {
    "event": {
      "base": "ellipse",
      "facts": {
        "trigger": {
          "values": ["none", "message", "timer"],
          "default": "none",
          "description": "What starts it"
        },
        "interrupting": { "type": "bool", "default": true }
      }
    },
    "task": {
      "base": "rounded",
      "facts": { "loop": { "values": ["none", "standard"], "default": "none" } }
    },
    "end": { "base": "ellipse" },
    "exchange": {
      "base": "rect",
      "facts": { "party": { "type": "elements" }, "initiator": { "type": "element" } }
    }
  },
  "relationships": {
    "message": { "label": "Message", "facts": { "message": { "type": "element" } } }
  },
  "plainRelationship": {
    "facts": { "condition": { "type": "text" }, "default": { "type": "bool", "default": false } }
  }
}
```

- `type` ist `bool` (`true` oder `false`), `text` (ein Text in Anführungszeichen), `element` oder `elements` (ein Element pro Klausel, die Klausel wiederholt). `values` sind Wörter; ein Fakt hat `values` oder einen `type`.
- `default` ist einer der `values`, `true` oder `false` bei `bool`, eine Zeichenkette bei `text`; ein Elementfakt hat keinen.
- Der Name eines Fakts ist ein Bezeichner, keine Klausel der Sprache (`on`, `tag`, `shape`, `style`, `classifier`, `in`, `source`, `compartment`, …), kein Fakt eines Linienendes (`navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`), nicht `attribute` oder `method` (aus Kompatibilitätsgründen reserviert) und kein Stilschlüssel, ob für Elemente oder für Linien (`fill`, `dashed`, `participant`, …), denn der ist ein Aussehen. Ein `elements`-Fakt hat einen Namen im Singular, da er einmal pro Element geschrieben wird.
- Eine Art, die auf einer anderen aufbaut (das `kind` einer Form, eine deklarierte Art des Dokuments), hat die Fakten jeder Art in ihrer Linie, die nächste zuerst.
- Ein Textfakt und eine Zeile eines Bereichs werden beide `name "text"` geschrieben, daher hat keine Art einen Fakt und einen Bereich gleichen Namens, die Arten eingerechnet, auf denen sie aufbaut. Was eine Klausel ist, sagt die Art: ihr Fakt, wenn sie einen dieses Namens deklariert, sonst ihr Bereich.
- `lib build` und `lib add` melden einen Fakt ohne `values` oder `type`, einen unbekannten Typ, einen doppelt aufgeführten Wert, einen Standardwert, den der Fakt nicht annimmt, den Namen einer Klausel und den eines Stilschlüssels sowie einen Fakt und einen Bereich gleichen Namens in der Linie einer Art.

`lib build` liest die SVG-Dateien und bereinigt sie: keine Skripte, Ereignishandler, Fremdobjekte oder externen Verweise. IDs erhalten pro Form ein Präfix, damit Symbole auf derselben Seite nicht kollidieren. Der Befehl bettet alles in ein Bundle ein (`format: "diadraw-library"`, `formatVersion: 1`) und prüft, ob jedes Fragment geparst werden kann. Eine `.ddlib` ist dieses Bundle in gzip-komprimierter Form.

## Lizenzen

Jede Bibliothek enthält eine Lizenz, die `lib build`, `lib add` und der Generator für eingebaute Bibliotheken prüfen:

| Status       | Bedingung                                                                                                                                                                                                                                     | Wirkung                                              |
| ------------ | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------- |
| `allowed`    | Alle Bestandteile einer Lizenzalternative stehen auf der Positivliste (MIT, MIT-0, Apache-2.0, BSD-2/3-Clause, ISC, 0BSD, CC0-1.0, CC-BY-4.0, Unlicense), ohne Zusatzbedingungen; oder es handelt sich um eine eigene Arbeit dieses Projekts. | Darf mit DiaDraw ausgeliefert werden.                |
| `restricted` | Erlaubte Lizenzen mit `licenseNotes`.                                                                                                                                                                                                         | Warnung; lokale Nutzung möglich, keine Auslieferung. |
| `disallowed` | Jede Alternative enthält eine nichtkommerzielle Lizenz, ein Bearbeitungsverbot oder Copyleft (CC-BY-NC/ND, GPL, AGPL, LGPL, SSPL, BUSL).                                                                                                      | `lib build` schlägt fehl.                            |
| `unknown`    | Alle anderen Fälle.                                                                                                                                                                                                                           | Warnung.                                             |

Nur Bibliotheken mit Status `allowed` werden aus `assets/builtin/` in die eingebauten Bibliotheken aufgenommen. Die einzige Ausnahme sind die Schablonensätze von draw.io, die aufgrund einer ausdrücklichen Entscheidung als `restricted` ausgeliefert werden (siehe unten und `docs/decisions.md`).

## Eingebaute Bibliotheken

Die Quellen liegen in `assets/builtin/`. `node tools/gen/builtin_libraries.mjs` baut sie nach `npm run build -w @diadraw/wasm` mit dem Kern und schreibt `src/library/src/builtin_libraries.inc`, das beim Kompilieren in den Kern eingebunden wird.

- **`c4`**: Person, Softwaresystem, Container, Komponente, Datenbank, Warteschlange, Webbrowser und mobile App, jeweils auch als externe Variante, sofern C4 eine vorsieht; eine zusammengesetzte Form „Dienst mit Datenbank“ sowie die Fragmente „Systemkontext“ und „Web, API und Datenbank“. Zuordnungen: die C4-PlantUML-Makros (`Person`, `System_Ext`, `ContainerDb`, `ComponentQueue`, …) und die Structurizr-Formen (`WebBrowser`, `Cylinder`, `Pipe`, …). Eigene Zeichnungen.
- **`drawio-*`**: die 204 Schablonensätze von draw.io, mit Einschränkungen; siehe [draw.io-Schablonen](#drawio-schablonen).
- **`plantuml-aws`, `plantuml-azure`, `plantuml-gcp`, `plantuml-kubernetes`, `plantuml-tupadr3`, `plantuml-office`, `plantuml-cloudinsight`, `plantuml-logos`, `plantuml-material`, `plantuml-elastic`, `plantuml-osa`, `plantuml-cloudogu`, `plantuml-ibm`, `plantuml-archimate`**: die Symbolsätze der PlantUML-Standardbibliothek als offene Bibliotheken. An ihren `plantuml-include`- und `plantuml-local`-Zuordnungen erkennt der PlantUML-Importer `!include <awslib/…>`, die üblichen URLs und lokal mitgelieferte Kopien. Ein Symbolmakro wie `Lambda(fn, "Handler")` wird als `style fn { shape aws.Lambda }` mit `use "plantuml-aws@^1" as aws` importiert. Die Symbole selbst sind wegen ihrer unterschiedlichen Lizenzen nicht enthalten, daher erscheinen diese Formen als Symbolkästen.
- **`er`**: Entity-Relationship-Arten, `entity`, `attribute`, `relationship`, `associative`, `category` und `arc`, und die Beziehungsarten `relates`, `participates` und `subtype`, mit ihren Fakten. Gezeichnet in Krähenfuß-Notation: Eine Entität ist eine Tabelle ihrer Attribute mit `PK`-, `FK`- und `AK`-Markierungen und unterstrichenen Schlüsseln, eine `relates`-Linie ist gestrichelt (durchgezogen, wenn `identifying`), und die Multiplizität jedes Endes ist ein Krähenfuß (`"1"`, `"0..1"`, `"1..*"`, `"0..*"` sowie `"*"`, `"N"` und `"M"`; andere bleiben Text). Eine Linie zu einem Attribut verlässt ihre Tabelle an dieser Zeile. Die Arten haben keine Bereiche: Die Attribute einer Entität sind Elemente in ihr. Eine Kategorie wird als Kategoriemenge und ein Bogen als exklusiver Bogen aus den Linien gezeichnet, die `in` ihnen sind.
- **`bpmn`**: BPMN 2.0 mit einer Art je Element: `task`, `usertask`, `servicetask`, `sendtask`, `receivetask`, `manualtask`, `businessruletask`, `scripttask`, `subprocess`, `transaction`, `adhocsubprocess`, `eventsubprocess`, `callactivity`, `start`, `catch`, `throw`, `boundary`, `end`, `exclusive`, `inclusive`, `parallel`, `complex`, `eventbased`, `dataobject`, `datainput`, `dataoutput`, `datastore`, `message`, `annotation`, `group`, `pool`, `lane`, `choreographytask`, `subchoreography`, `callchoreography`, `conversation`, `subconversation`, `callconversation`. Ereignisse, Gateways und Daten bauen auf den abstrakten `event`, `gateway` und `data` auf, die typisierten Aufgaben auf `task`. Was BPMN als Markierung zeichnet, ist ein Fakt: `trigger`, `interrupting`, `loop`, `compensation`, `calls`, `instantiate`, `parallel`, `collection`, `state`, `multiple`, `party` und `initiator`; die Notation wird daraus in eigenen Zeichnungen zusammengesetzt. Beziehungsarten `messageflow`, `association` (mit `towards`), `dataassociation` und `conversationlink`, dazu die Fakten `condition "…"` und `default true` eines einfachen `->`. Fragmente „Genehmigungsschleife“ und „Aufgabe mit Zeitüberschreitung“. Die Zuordnung `bpmn` liefert die Art für jeden BPMN-Elementtyp; der draw.io-Import liest die BPMN-Palette von draw.io als diese Arten (ihre Markierungen als die Fakten, ihre Lanes als `in`-Gruppen). Die Namen vor Version 1.1 stehen unter `renamed`. Erzeugt durch `tools/gen/bpmn_library.mjs`.
- **`flowchart`**: die Flussdiagramm-Symbole von Ecma-4, ISO 5807 und der draw.io-Palette als 27 Elementarten (`use "flowchart@^1" as fc`, `read = fc.data "Read record"`). Die Operationen `predefined`, `preparation`, `manual`, `auxiliary`, `merge`, `extract`, `collate`, `sort` und `delay` bauen auf dem eingebauten `process` auf, die Medien `document`, `documents`, `manualinput`, `card`, `carddeck`, `cardfile`, `papertape`, `tape`, `drum`, `disk`, `internal`, `stored`, `offline` und `display` auf `data` der Bibliothek; dazu `parallel`, `loop` und `comment`. `process`, `decision`, `start` und `end` bleiben eingebaut. Ihre Linienarten sind `transport` (doppelte Pfeilspitze), `link` (Zickzack), `deferred` (gepunktet), `jump` (Pfeil mit Strich) und `annotates` (gestrichelte Kommentarlinie). Eine `loop` wird mit ihrer Anfangs- und Endbegrenzung um die Schritte gezeichnet, die sie wiederholt, ihre Kindelemente; ein `predefined`-Prozess ist `closed`, seine Kindelemente sind seine Definition: Das Hauptdiagramm zeichnet ihn geschlossen, eine Ansicht von ihm das Unterprogramm.

## draw.io-Schablonen

Alle Schablonensätze von draw.io werden als eingebaute Bibliotheken unter dem Namen `drawio-<set>` ausgeliefert (`drawio-aws4`, `drawio-azure`, `drawio-cisco19`, `drawio-flowchart`, …): 204 Sätze mit 9.088 Formen aus draw.io 32.6.9. Du verwendest sie wie jede Bibliothek:

```
use "drawio-aws4@^32" as aws4

style fn { shape aws4.lambda_function }

model {
  fn = component "Handler"
}
```

**Ihre Nutzung ist eingeschränkt.** draw.io steht unter Apache-2.0, aber seine Schablonen dürfen ohne schriftliche Genehmigung weder in Atlassian-Produkten oder dem Atlassian Marketplace verwendet oder in diese integriert noch zur Verwendung damit verbreitet werden. Herstellersätze (AWS, Azure, GCP, Cisco, IBM, …) unterliegen den Markenbedingungen der jeweiligen Hersteller. Siehe `assets/NOTICE`. `diadraw lib list` und die Webpalette kennzeichnen jeden Satz als eingeschränkt.

Sie liegen gzip-komprimiert in `assets/drawio/` und werden erst bei Bedarf geladen: Erst wenn ein Dokument einen Satz verwendet oder die Palette ihn öffnet, wird er eingelesen (native Hosts sowie WebAssembly-Hosts, denen mit `setFileSystem(fs, { drawio })` ein Dateisystem übergeben wurde) oder abgerufen und mit `addLibrary` hinzugefügt (Web-App).

Der draw.io-Importer zeichnet Schablonenformen mit diesen Bibliotheken in den Füll- und Linienfarben der Zelle, einschließlich der Kacheln für Ressourcensymbole. Die Konvertierung folgt mxStencil: Pfade, Rechtecke, abgerundete Rechtecke und Ellipsen mit Füllung, Kontur, Farben, Strichelung, Alpha und Sichern/Wiederherstellen des Zeichenzustands. Text, Bilder und verschachtelte Schablonen werden nicht gezeichnet. Formen, die draw.io per Code zeichnet, sind keine Schablonen.

So erzeugst du die Sätze aus der festgeschriebenen Version (`DRAWIO` im Skript) neu:

```bash
npm run build -w @diadraw/wasm
node tools/gen/drawio_stencils.mjs                   # downloads the pinned files
node tools/gen/drawio_stencils.mjs --from ../drawio  # or a local checkout
```

`diadraw lib build --drawio <stencils.min.js|set.xml> -o <dir>` konvertiert weiterhin andere Versionen oder einzelne Sätze in separate Bibliotheken.

## Wo Bibliotheken zum Einsatz kommen

- **CLI**: `render` und `check` lösen die Dokumentbibliotheken auf; `render` zeichnet Bibliotheksformen.
- **Sprachserver**: vervollständigt Bibliotheksnamen in `use "…"`, Formen nach `shape` (alle bei höchstens 400, sonst zuerst die Aliase) und nach Präfixen wie `alias.` sowie Bibliotheksarten nach `=`. Innerhalb von `model { … }` bietet er Fragmente als Snippets mit Platzhaltern für ihre Parameter an. Fehlende Bibliotheken, unbekannte Formen und unbekannte Arten lösen Warnungen aus.
- **Webeditor**: Die Schaltfläche **Shapes** öffnet eine nach Namen und Schlüsselwörtern durchsuchbare Palette mit einfachen und zusammengesetzten Formen, Arten und Fragmenten der eingebauten Bibliotheken. Ein Klick auf eine Form fügt in einem rückgängig machbaren Schritt ein Element mit dieser Form hinzu (sowie das `use` der Bibliothek, falls es noch fehlt). Ein Klick auf ein Fragment fügt dessen Text am Modellende ein.
- **Designs**: `theme alias.name` wählt ein Bibliotheksdesign. `RenderOptions.themes` (`LibrarySet::theme_resolver()`) löst es auf. CLI und Sprachserver warnen, wenn die Bibliothek das Design nicht enthält.
- **Renderer**: `RenderOptions.shapes` löst Verweise auf Zeichnungen auf, die mit der Beschriftung darunter gezeichnet werden; `RenderOptions.kinds` ordnet Bibliotheksarten eine Form und Farben zu. `create_measure(theme, shapes, kinds)` bestimmt die dazu passende Größe. `LibrarySet::renderer()` liefert beides.

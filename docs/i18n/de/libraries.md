# Formenbibliotheken

Eine Bibliothek ist eine benannte, versionierte Sammlung von **Formen** (Zeichnungen), **zusammengesetzten Formen** (aus anderen Formen aufgebaut), **Arten** (nicht in die DSL eingebauten Elementarten) und **Fragmenten** (einfügbaren Stücken DiaDraw-Quelltext). Hinzu kommen **Zuordnungen** für die Namen anderer Werkzeuge. Über Bibliotheken lässt sich DiaDraw erweitern: Ein Plugin ist eine Bibliothek. Dokumente nennen die verwendeten Bibliotheken; die Host-Anwendungen lösen sie auf. Beim Rendern und Importieren erfolgt kein Netzwerkzugriff.

```
use "c4@^1"
use "cloud-icons@^2.1" as icons

style user { shape c4:person }
style fn { shape icons:function }

model {
  user = person "User"
  fn = component "Handler" classifier "Node"
  user -> fn
}
```

- `use "<name>[@<range>]" [as <alias>]` steht vor dem Modell. Ohne `as` dient das letzte Namenssegment als Alias, wobei Sonderzeichen durch `_` ersetzt werden (`@acme/cloud-shapes` → `cloud_shapes`). Aliase müssen im Dokument eindeutig sein.
- `shape <alias>:<shape>` verweist auf eine einfache oder zusammengesetzte Form der Bibliothek. Kann der Host den Verweis nicht auflösen, erscheint die übliche Form der Elementart. `diadraw check`, `diadraw render` und der Editor geben eine Warnung aus.
- `<id> = <alias>:<kind>` deklariert ein Element einer von der Bibliothek ergänzten Art (siehe [Elementarten](#elementarten)). Eine unbekannte Art erscheint mit derselben Warnung als Kasten.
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

| Feld              | Bedeutung                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          |
| ----------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `name`, `version` | Name im npm-Stil (Kleinbuchstaben, `-._`, optional `@scope/`), SemVer-Version                                                                                                                                                                                                                                                                                                                                                                                                                      |
| `license`         | SPDX-Ausdruck für die Zeichnungen; `licenseNotes` für zusätzliche Bedingungen                                                                                                                                                                                                                                                                                                                                                                                                                      |
| `source`          | Herkunft der Zeichnungen: `original`, `drawio-stencils`, `plantuml-stdlib`, `svg`, `other`, mit `url`, `commit`, `sets`                                                                                                                                                                                                                                                                                                                                                                            |
| `shapes`          | ID (ein Bezeichner) → `svg` (Dateipfad oder Inline-Markup) oder `base` (Grundform des Renderers), `label`, `category`, `kind` für neue Elemente, Größe, `keywords`, `style`                                                                                                                                                                                                                                                                                                                        |
| `composites`      | eine aus `parts` aufgebaute Form; jeder Teil ist eine Form dieser Bibliothek (oder `dep:shape` aus einer Abhängigkeit), platziert im Rahmen der zusammengesetzten Form                                                                                                                                                                                                                                                                                                                             |
| `kinds`           | ID (ein Bezeichner) → Elementart: `shape` (einfache oder zusammengesetzte Form dieser Bibliothek oder `dep:shape`) oder `base`, `kind` (die Art, auf der sie aufbaut), `fill`, `stroke`, `fontColor`, `stereotype`, `width` und `height` (ihre Standardgröße), `hideName`, `kindLabel`, `owns`, `closed`, `compartments`, `marks`, `factStyles` und `facts` (siehe unten), `label`, `description`, `category`, `keywords`, `abstract`, `drawing`, `on`                                             |
| `parts`           | ID → `svg`: die Zeichnungen, aus denen das `drawing` einer Art zusammengesetzt wird                                                                                                                                                                                                                                                                                                                                                                                                                |
| `renamed`         | `kinds` und `relationships`, je alte ID → was jetzt zu schreiben ist (`${alias}` steht für den Alias, wie in `fragments`)                                                                                                                                                                                                                                                                                                                                                                          |
| `fragments`       | DiaDraw-Quelltext (`.draw`-Datei oder inline) für das Innere von `model { … }`; `${param}` übernimmt einen Parameter, `${alias}` den Alias, unter dem die Bibliothek verwendet wird                                                                                                                                                                                                                                                                                                                |
| `open`            | beliebige Formnamen akzeptieren und als `base` zeichnen (für Symbolsätze ohne Namensliste)                                                                                                                                                                                                                                                                                                                                                                                                         |
| `mappings`        | je Format (`plantuml`, `plantuml-include`, `plantuml-local`, `structurizr`, `drawio`, `bpmn`): Fremdname → Form-ID                                                                                                                                                                                                                                                                                                                                                                                 |
| `themes`          | ID → Design wie in `theme … { … }` ([dsl.md](dsl/styles-and-themes.md#eigene-designs)): `extends` (Design dieser Bibliothek, eingebautes Design oder `dep:theme`; ein Design dieser Bibliothek hat Vorrang vor einem gleichnamigen eingebauten, außer ein Design erweitert seinen eigenen Namen), Designschlüssel, `rules` (Objekte aus `target`, `kind`, `tag` und `style` wie im Modell-JSON: eine Art ist eingebaut, eine eigene dieser Bibliothek, unter ihrem Alias gelesen, oder `dep:kind`) |
| `dependencies`    | Bibliotheken, auf denen zusammengesetzte Formen aufbauen: `name` → Versionsbereich                                                                                                                                                                                                                                                                                                                                                                                                                 |

`kind` einer einfachen oder zusammengesetzten Form (die Art des von der Palette dafür eingefügten Elements) bezeichnet eine bibliothekseigene Art, wenn es dort eine dieses Namens gibt, andernfalls eine eingebaute Art.

## Elementarten

Dreizehn Elementarten sind in die DSL eingebaut (`person`, `system`, `container`, `component`, `database`, `queue`, `process`, `decision`, `start`, `end`, `note`, `group` und `port`); die UML-, BPMN-, ER- und Flussdiagramm-Arten gehören den eingebauten Bibliotheken `uml`, `bpmn`, `er` und `flowchart`. Eine Bibliothek ergänzt weitere unter `kinds`. Dokumente verwenden sie über den Alias:

```
use "team-shapes@^0.1" as team

model {
  lb = team:edge "Load balancer"
  orders = team:topic "Orders"
  lb -> orders
}
```

Eine Art bestimmt das Aussehen ihrer Elemente. Alles andere (Beschriftungen, `classifier`, Kindelemente, Ports, Beziehungen, Ansichten) funktioniert wie bei jedem Element.

- **Form.** `shape` zeichnet die Elemente mit einer Bibliothekszeichnung (Größe und Beschriftung wie bei einem `shape`-Verweis), `base` mit einer Grundform des Renderers (`hexagon`, `cylinder`, …). Ein eigenes `shape` des Elements hat Vorrang.
- **Farben.** `fill`, `stroke` und `fontColor` sind das eigene Aussehen der Art, wie bei einer deklarierten Art: Sie werden über die Regeln des Designs gezeichnet (auch über dessen Regel für die Art oder für `tag "external"`), und die Stilblöcke des Dokuments über sie.
- **Aufgebaut auf.** `kind` nennt eine andere Art der Bibliothek, auf der diese aufbaut: deren Fakten und Aussehen gelten auch für sie, und Stilregeln und `include` für jene Art erreichen ihre Elemente (`style bpmn:event { … }` erreicht jedes BPMN-Ereignis). Auf einer `abstract`-Art wird nur aufgebaut: Ein Element davon ist ein Fehler, der die zu schreibenden Arten nennt.
- **Fakten.** `facts` sind, was ihre Elemente über sich angeben (`trigger timer`), wie in [dsl.md](dsl/README.md); eine auf einer anderen aufbauende Art hat auch deren Fakten.
- **Zeichnung.** `drawing` setzt die Notation der Art aus den `parts` der Bibliothek nach den Fakten ihrer Elemente zusammen: `width` und `height` (der Rahmen), `labelPosition` (`inside`; sonst steht der Name darunter), `row` (`x`, `y` und `step`: wo Markierungen entlang einer Kante zentriert werden) und `layers`, in Reihenfolge gezeichnet. Der `part` einer Ebene nennt einen Teil oder mit `{fact}` den Teil für den Wert des Fakts (`marker_{trigger}` ist `marker_timer` für `trigger timer`; da der Name eines Teils seinen Wert bis zum nächsten `_` nennt, ist `marker_timer_filled` kein `marker_{trigger}`); `if` zeichnet sie nur für diese Werte, `unlessStyle` nicht, wenn der Stil des Elements diesen Wert hat (`{"gatewayMarker": "0"}`; ein Ein/Aus-Schlüssel nimmt `"1"` oder `"0"`, wie im Stil einer Art), und `row: true` setzt sie in die Reihe. `lib build` prüft, dass die Fakten, die eine Ebene nennt, die der Art oder einer Art sind, auf der sie aufbaut. Ein Element der Art mit Kindelementen wird als Begrenzung um sie gezeichnet, mit der Zeichnung in 24 × 24 in der oberen linken Ecke und dem Namen dahinter (die Flagge einer `aws:region`, das Symbol eines `gcp:gke`), außer `labelPosition` der Zeichnung ist `inside` oder ein Stilblock gibt dem Element ein `shape`. Ein solcher Rahmen hat eckige Ecken, außer sein Stil sagt `rounded`.
- **Auf einem anderen Element.** `on: true` sagt, dass ihre Elemente auf dem Rand eines anderen sitzen (`bpmn:boundary … on review`): Eines ohne `on` erzeugt eine Warnung, ebenso ein Element mit `on` einer anderen Art auf derselben Basis.
- **Größe.** `width` und `height`, zusammen angegeben, sind die Größe, in der ihre Elemente gezeichnet werden, wenn eine Ansicht keine setzt (`size a 40, 40` gewinnt): Der Lollipop der `uml`-Bibliothek ist 24 × 24.
- **Kein Name.** `hideName: true` zeichnet ihre Elemente ohne Namen, außer einer ist angegeben: Ein Startknoten der `uml`-Bibliothek ist `begin = uml:initial`, und `begin = uml:initial "Start"` zeigt Start.
- **Die Art unter dem Namen.** `kindLabel: true` zeichnet das `label` der Art in der Klassifikatorzeile unter den Namen ihrer Elemente, vor ihren Klassifikatoren: `db = gcp:cloudsql "Orders" classifier "PostgreSQL 15"` zeichnet Orders über `[Cloud SQL: PostgreSQL 15]`. Ein Element ohne geschriebenen Namen (`db = gcp:cloudsql`), oder dessen Name die Beschriftung ist, zeichnet die Beschriftung einmal, als seinen Namen. Die Arten der Bibliothek, die darauf aufbauen, zeichnen ihre eigene Beschriftung, außer sie setzen `kindLabel: false`; eine darauf aufbauende Art des Dokuments zeichnet die der Bibliotheksart. Eine Notation kann es für ihre Zeichnung ein- oder ausschalten. Die Beschriftung tritt neben dem geschriebenen Namen einer Begrenzung an die Stelle des `stereotype` der Art, und ein Kasten mit Bereichszeilen, der seine Klassifikatoren wie eine Klasse nennt, zeichnet keine Beschriftung. `lib build` warnt bei einer Art, die ihre Beschriftung zeichnet und einen Stereotyp (ihren eigenen oder den ihrer direkten Basis) oder Bereiche (eigene oder geerbte) hat, und bei einer ohne eigenes `label`, deren ID großgeschrieben gezeichnet würde; ebenso bei einer Art, die ihre Beschriftung nur in einer Notation zeichnet, die es für sie oder eine Art, auf der sie aufbaut, einschaltet.
- **Bereiche.** `compartments` listet die Bereiche, die ihre Elemente zeichnen, in Reihenfolge: jeder ein Name (`"slot"`) oder `{ "name", "title", "keepEmpty", "placement" }`. Eine Zeile wird mit dem Namen des Bereichs geschrieben (`slot "id = 42"`), und ein Wort, für das die Art keinen Bereich hat, ist ein Fehler. `title` überschreibt den Bereich kursiv (`"extension points"`), `keepEmpty: true` zeichnet ihn auch ohne Zeilen (die Attribute einer Klasse), und `placement: "corner"` zeichnet ihn in einem gestrichelten Kasten in der oberen rechten Ecke (die Vorlagenparameter einer Klasse; höchstens ein Bereich). Ein Name kann nicht der einer anderen Klausel (`classifier`, `tag`, `on`, …), eine Angabe eines Endes (`composite`, …) oder ein Stilschlüssel (`fill`, …) sein. Siehe [Bereiche](dsl/compartments-and-ends.md#bereiche).
- **Geschlossen.** `closed: true` macht die Kindelemente eines Elements zu seiner Definition: Eine Ansicht von allem (`*` und dort eine Art oder ein Tag) lässt sie weg und zeichnet das Element selbst, und eine `view … of` des Elements zeichnet sie. Eine Ansicht, die eines davon nennt, zeigt es. Der vordefinierte Prozess der Bibliothek `flowchart` ist geschlossen: Das Hauptdiagramm zeichnet den Aufruf, eine Ansicht von ihm das Unterprogramm.
- **Tabellen und Zeilen.** Eine Art auf der Grundform `table` zeichnet ihre Elemente, wenn alle Kindelemente als `row` gezeichnet werden, als Tabelle: den Namen in einer Kopfzeile und jedes Kindelement darunter als Zeile, die das Layout nicht als eigenen Kasten platziert (eine Tabelle mit einem anderen Kindelement ist ein gewöhnlicher Container; ein Port zählt nicht). Eine Art auf `row` ist eine solche Zeile: ihr Name in einer Zeile, ihre Klassifikatoren rechts und eine Spalte für ihre `marks`, also was die Zeile für einen Fakt zeigt, den sie angibt (`"marks": { "key": { "text": "PK" } }` zeigt `PK`; eine Markierung ohne `text`, `"alternate": {}`, zeigt den Wert des Fakts, `AK1`). Die Kindelemente einer Zeile sind eingerückte Zeilen derselben Tabelle. Eine Linie zu einer Zeile verlässt die Tabelle an der Seite dieser Zeile. Keine der beiden hat Bereiche. So werden Entität und Attribut der `er`-Bibliothek gezeichnet.
- **Kategoriemengen und exklusive Bögen.** Eine Art auf der Grundform `category` wird aus den Linien gezeichnet, die `in` ihren Elementen sind, als Kreis zwischen dem Element, das sie teilen, und ihren anderen Enden (siehe [die DSL-Referenz](dsl/ports-and-groups.md#kategoriemengen-und-exklusive-bögen)). Ihr Kreis nimmt seine Zeichen aus den Fakten, die die Art deklariert, geschrieben oder ihre Vorgaben: `o`, wenn `overlap` `overlapping` ist (sonst `d`), und einen doppelten Stiel, wenn `complete` `true` ist; eine Art, die keinen von beiden deklariert, zeichnet `d` und einen einfachen Stiel. Eine Art auf `arc` wird über ihre Linien nahe dem Element gezeichnet, das sie teilen, und nimmt im Layout keinen Platz ein. So werden `category` und `arc` der `er`-Bibliothek gezeichnet.
- **Fakt-Darstellung.** `factStyles` gibt die Stilschlüssel, die ein Fakt dem Aussehen der Art hinzufügt, wenn ein Element ihn angibt und er nicht `false` ist, unter den Stilblöcken: `"factStyles": { "key": { "fontStyle": "4" } }` unterstreicht den Namen eines Schlüsselattributs. Unter `relationships` gilt dasselbe für Linien, und `endArrows` gibt die Pfeilspitze, die eine Multiplizität an ihrem Ende statt ihres Texts zeichnet (`"1..*": { "arrow": "ERoneToMany" }`, ein Krähenfuß).
- **Fakten.** `facts` deklariert, was ein Element der Art angeben kann (`"key": { "type": "bool", "default": false }`). Ein Dokument schreibt sie als Klauseln (`key true`, `alternate "AK1"`), siehe [Fakten](#fakten) unten.
- **Was sie besitzt.** `owns`, eine Liste von Arten der Bibliothek, ist alles, was ein Element der Art in sich haben darf (eine darauf aufbauende Art zählt mit); alles andere, was darin deklariert ist, ist ein Fehler, der das stattdessen zu schreibende `in` zeigt. Die Lane der Bibliothek `bpmn` hat `"owns": ["lane"]`: Eine Lane besitzt ihre untergeordneten Lanes, und ihre Flussknoten bleiben im Pool und sagen `in` der Lane. Ein Element `in` einer solchen Gruppe erhält eine Warnung, wenn es nicht direkt im Besitzer der Gruppe deklariert ist, in zwei Gruppen eines Besitzers ist oder in einer Gruppe und der Gruppe, die sie enthält. Die Sprache prüft `owns` nur für die eingebauten Bibliotheken.
- **Stereotyp.** Ein Element dieser Art mit Kindelementen erscheint als Begrenzung mit der Beschriftung `Name [stereotype]`.
- **Wo die Arten erscheinen.** Der Sprachserver vervollständigt `alias:`-Arten nach `=` und warnt an der Art selbst, wenn die Bibliothek sie nicht enthält. `diadraw check` und `render` warnen ebenso. Die Webpalette listet sie unter _Kinds_ auf. Das Hinzufügen deklariert ein Element dieser Art.

Arten bleiben im Modell qualifiziert (`team:topic`) und gehen bei der Textausgabe des Dokuments nicht verloren.

Eine Form, deren Manifesteintrag ein `kind` hat, ist zugleich eine Art und wird mit dieser Form gezeichnet: `db = team:store "Orders"` ist eine Datenbank. Eine Art, die die Bibliothek unter `renamed` führt, ist ein Fehler, der die neue Schreibweise zeigt. Das `kind` einer Art nennt die Art, auf der sie aufbaut, eine eingebaute oder eine andere der Bibliothek (`"merge": { "kind": "process", "base": "merge" }`): Ein Stilblock oder Selektor für diese Art erreicht sie wie bei einer deklarierten Art, und ohne eigenes `base` oder `shape` wird sie wie diese Art gezeichnet: mit der nächsten `shape` entlang der Arten, auf denen sie aufbaut, und dem nächsten Umriss für Layout und Exporte. Wie eine deklarierte Art übernimmt sie auch die Bereiche der Bibliotheksarten, auf denen sie aufbaut (vor ihren eigenen; ein Bereich, den sie wiederholt, bleibt an der Stelle der Basis, und `lib build` warnt davor), und deren nächste `width` und `height`, `hideName` und `kindLabel`, wenn sie keine angibt. Ein Dokument kann außerdem eigene Arten auf Basis einer Bibliotheksart oder einer eingebauten Art deklarieren ([dsl.md](dsl/styles-and-themes.md#eigene-arten)).

### Fakten

Eine Art, eine Form, die eine Art zeichnet, eine Beziehungsart und `plainRelationship` können `facts` deklarieren: Klauseln, die ihre Elemente oder Linien angeben (`trigger message`, [dsl.md](dsl/libraries-and-facts.md#fakten-von-arten)). Jeder Fakt ist ein Name mit den `values`, die er annimmt, oder einem `type`, dazu optional `default` und `description`:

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

Es gibt zwei Herstellerausnahmen, jede nur für eine eingebaute Bibliothek erlaubt (ihr Name, die Seite des Herstellers als Quelle, keine Zusatzbedingungen): `LicenseRef-AWS-Architecture-Icons` für `aws` und `LicenseRef-Google-Cloud-Icons` für `gcp`. AWS und Google veröffentlichen ihre Symbole für Diagramme ohne eigene Lizenz, und die Bibliotheken liefern sie so aus, wie sie veröffentlicht sind (siehe die [Bibliotheken `aws` und `gcp`](#eingebaute-bibliotheken)). In jeder anderen Bibliothek sind sie `unknown`. Nur Bibliotheken mit Status `allowed` werden aus `assets/builtin/` in die eingebauten Bibliotheken aufgenommen. Die Schablonensätze von draw.io sind `restricted` und werden gar nicht ausgeliefert (siehe [draw.io-Schablonen](#drawio-schablonen) und [docs/decisions/drawio-stencils-are-not-shipped.md](decisions/drawio-stencils-are-not-shipped.md)).

## Eingebaute Bibliotheken

Die Quellen liegen in `assets/builtin/`. `node tools/gen/builtin_libraries.mjs` baut sie nach `npm run build -w @diadraw/wasm` mit dem Kern und schreibt je Bibliothek eine `src/library/src/builtin/<name>.inc`, ihr JSON mit einem Wert pro Zeile, und `src/library/src/builtin_libraries.inc`, das sie einbindet und jede mit Name, Version und Beschreibung aufführt; der Kern kompiliert sie ein. Änderungen an verschiedenen Bibliotheken oder an verschiedenen Arten einer Bibliothek lassen sich so ohne Konflikte zusammenführen. Der Kern liest eine eingebaute Bibliothek erst, wenn ein Dokument oder ein Host sie zum ersten Mal anfordert: Ein Dokument, das keine verwendet, zahlt nichts für sie, und ihre Auflistung liest nur diese Liste.

- **`c4`**: die Arten des C4-Modells, die nicht eingebaut sind. Die Abstraktionen von C4 sind `person`, `system`, `container` und `component` sowie `database` und `queue`; die Ebene ergibt sich aus der Verschachtelung, und ein externes Element ist `tag "external"`. Die Bibliothek ergänzt:
  - `c4:browserapp` und `c4:mobileapp`, Container, die auf dem Gerät des Nutzers laufen (auf `container` aufgebaut, sodass `style container` und `include container` sie erreichen), gezeichnet mit den Browser- und Telefonbildern der Bibliothek;
  - `c4:environment`, eine Verteilungsumgebung, als Begrenzung um ihre Knoten gezeichnet;
  - `c4:node`, einen Verteilungsknoten, beliebig verschachtelt, seine Technologie sein Klassifikator, mit dem Fakt `instances` (Text: `"3"`, `"1..N"`), unten rechts als `x3` gezeichnet;
  - `c4:infrastructure`, einen DNS-Dienst, Load Balancer oder eine Firewall;
  - `c4:instance`, eine laufende Kopie eines Systems, Containers, einer Datenbank oder Warteschlange, mit dem Fakt `of` (dem Element, von dem sie eine Instanz ist). Sie wird als dieses Element gezeichnet (seine Art, Form und Farben, Name, Klassifikatoren, Beschreibung und seine Tags vor denen der Instanz), außer wo die Instanz Eigenes sagt; ohne Namen geschrieben, übernimmt sie den des Elements. Ein Selektor wählt sie so, wie sie geschrieben ist, über `c4:instance`, eine an ihr deklarierte Art und ihre eigenen Tags, sodass `include container` die Container holt und nicht ihre Instanzen. Sie wird wie dieses Element gestaltet, dann durch das Aussehen einer an ihr deklarierten Art und darüber durch die Blöcke für ihre eigenen Arten, Tags und ihren Namen, in der üblichen Reihenfolge; Art und Tag eines Blocks müssen beide die der Instanz sein (`style c4:instance tag "hot"`). Ein draw.io-Export behält eine Instanz vorerst so, wie sie geschrieben ist, aber mit dem Namen beschriftet, unter dem sie gezeichnet wird. Eine Instanz ohne `of` oder von etwas anderem ist eine Warnung; ohne Namen geschrieben, wird eine Instanz keines Elements (oder einer anderen Instanz) ohne Namen gezeichnet (`hideName` ihrer Art). Eine Ansicht zeichnet zwischen zwei Instanzen in einer Umgebung eine Linie für jede Linie zwischen dem, wovon sie Instanzen sind (oder die erste zwischen Elementen darin), mit deren Beschriftung, Klassifikatoren, Art, Tags und Aussehen: Die Linien zwischen Instanzen werden gezeichnet, nicht geschrieben. Eine zwischen Instanzen oder von einem Infrastrukturknoten geschriebene Linie wird gezeichnet, wie sie geschrieben ist.

  ```
  use "c4@^1"

  model {
    bank = system "Internet banking" {
      api = container "API" classifier "Java"
    }
    live = c4:environment "Live" {
      web1 = c4:node "bigbank-web" classifier "Ubuntu 22.04" instances "4" {
        api = c4:instance of bank.api
      }
      lb = c4:infrastructure "Load balancer" classifier "F5"
    }
    live.lb -> live.web1 "forwards to" classifier "HTTPS"
  }
  ```

  Die Arten von C4 schreiben ihren Typ mit ihrer Technologie, `[Deployment Node: Ubuntu 22.04]` (siehe die Klassifikatoren in [dsl.md](dsl/README.md#beispiel)). Ihre Formen (Person, Softwaresystem, Container, Komponente, Datenbank, Warteschlange, Webbrowser und mobile App, jeweils auch extern, wo C4 das vorsieht) sind Aussehen, `style db { shape c4:database }`, keine Arten: `c4:person_ext` und die anderen sind Fehler, die zeigen, was zu schreiben ist (`person … tag "external"`, `database`, `c4:browserapp`). Eine zusammengesetzte Form „Dienst mit Datenbank“ sowie die Fragmente „Systemkontext“ und „Web, API und Datenbank“. Zuordnungen: die C4-PlantUML-Makros (`Person`, `System_Ext`, `ContainerDb`, `ComponentQueue`, `Deployment_Node`, `Node`, …) und die Structurizr-Formen (`WebBrowser`, `Cylinder`, `Pipe`, …). Der Structurizr-Import schreibt das Verteilungsmodell eines Workspace als diese Arten, der C4-PlantUML-Import einen `Deployment_Node` oder `Node` als `c4:node` mit seinem Typ als Technologie. Eigene Zeichnungen.

- **`aws`**: die Dienste und Ressourcen von AWS als Arten, gezeichnet mit den Architektursymbolen von AWS (Symbolpaket vom 31. Juli 2026): `db = aws:dynamodb "Orders"`. Die ID einer Art ist der Name bei AWS in Kleinbuchstaben ohne Leerzeichen und Satzzeichen und ohne vorangestelltes „Amazon“ oder „AWS“ (`aws:lambda`, `aws:apigateway`, `aws:cloudfront`, `aws:stepfunctions`), und wo der Kurzname von AWS das ist, was alle schreiben, dieser Name: `aws:s3`, `aws:s3glacier`, `aws:sqs`, `aws:sns`, `aws:ses`, `aws:ecs`, `aws:eks`, `aws:ecr`, `aws:iam`, `aws:kms`, `aws:vpc`, `aws:elb`, `aws:ebs`, `aws:efs`, `aws:msk`, `aws:mwaa`, `aws:dms`, `aws:cli`, `aws:cdk`, `aws:evs`, `aws:flink`, `aws:prometheus` und `aws:grafana`. Jede baut auf einer eingebauten Art auf, sodass `include database` und `style container` sie erreichen: Datenspeicher auf `database` (RDS, Aurora, DynamoDB, S3, EBS, EFS, …), Nachrichtendienste auf `queue` (SQS, SNS, MQ, EventBridge, Kinesis, MSK, …), was deinen Code ausführt, auf `container` (EC2, Lambda, ECS, EKS, Fargate, App Runner, Step Functions, …) und der Rest auf `component`. Der Klassifikator bleibt deiner (`classifier "MySQL 8"`).
  - **Dienste.** Es gibt 302, einen für jedes Dienstsymbol, mit den 26 Kategorien von AWS als ihren Kategorien. Ein Dienst wird mit seinem Symbol gezeichnet, einer Glyphe auf einer Kachel in der Farbe seiner Kategorie, mit seinem Namen darunter und dem Dienst darunter (`kindLabel`): Orders über `[Amazon RDS: MySQL 8]`. Eine Ressource zeichnet ihre eigene Beschriftung ebenso.
  - **Ressourcen.** Es gibt 445, eine für jedes Ressourcensymbol, das ein eigenes Ding ist. Die ID einer Ressource ist die ID ihres Dienstes und der Name der Ressource zusammengeschrieben (`aws:ec2instance`, `aws:s3bucket`, `aws:lambdafunction`, `aws:iamrole`, `aws:auroramysqlinstance`, `aws:iotthingfreertosdevice`, `aws:iotgreengrasscomponent`, `aws:route53hostedzone`), und sie baut auf der Art ihres Dienstes auf, sodass ein Bucket eine Datenbank ist wie S3. Die allgemeinen Symbole von AWS sind Ressourcen ohne Dienst (`aws:client`, `aws:internet`, `aws:officebuilding`, `aws:server`, …). Wo eine ID die eines Dienstes wäre, endet sie auf `resource`: `aws:cloudmapresource` ist die Ressource namens Resource von Cloud Map.
  - **Andere Bilder sind Formen.** Ein Symbol, das etwas zeichnet, das schon eine Art ist, ist eine Form, die ein Stilblock wählt, keine Art: die alternativen Symbole von AWS (`aws:aurorainstancealternate`, `aws:internetalt1`, …), die Ressourcensymbole, die noch einmal einen Dienst zeichnen (`aws:ec2autoscalingresource`, `aws:s3onoutpostsresource`, `aws:cloud9resource`, `aws:managementconsoleresource`, `aws:iotlambdafunction`), die allgemeinen Symbole Database und Shield (`aws:database`, `aws:shieldresource`) und die Personensymbole von AWS (`aws:user`, `aws:users`, `aws:authenticateduser`): `style db { shape aws:aurorainstancealternate }`, `style customers { shape aws:users }` für eine `person`. Wer eines als Art schreibt, erhält einen Hinweis, der das sagt.
  - `aws:service` ist ein Dienst, den die Bibliothek nicht führt: Sein Fakt `category` (eine der 26 Kategorie-IDs, etwa `compute` oder `databases`) wählt das Symbol, und sein Klassifikator nennt ihn. Sein Standardwert `other` zeichnet eine schlichte Kachel von DiaDraw.
  - **Gruppen.** Die Gruppen von AWS sind auf `group` aufgebaute Arten, gezeichnet wie bei AWS: ein Umriss in der Farbe der Gruppe, gestrichelt, wo AWS ihn strichelt, eckige Ecken und das Symbol der Gruppe in der oberen linken Ecke, wo AWS ihr eines gibt: `aws:cloud`, `aws:region`, `aws:availabilityzone`, `aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`, `aws:autoscalinggroup`, `aws:ec2instancecontents`, `aws:servercontents`, `aws:corporatedatacenter`, `aws:spotfleet` und `aws:iotgreengrassdeployment`. Sie enthalten, was in ihnen geschrieben ist oder sie mit `in` nennt (ein Subnetz liegt in einer Availability Zone und einer VPC). Eine VPC, eine Elastic-Beanstalk-Umgebung, ein Step-Functions-Workflow oder ein IoT-Greengrass-Core ist sein Dienst mit Kindelementen, gezeichnet in der Gruppenfarbe von AWS mit dem Symbol des Dienstes in der Ecke und dem Dienst hinter seinem Namen, außer er hat einen Klassifikator: `Shop [Amazon Virtual Private Cloud]`. Jede andere Gruppierung ist eine schlichte `group`.
  - Das Design `aws:amazon` zeichnet Linien und ihre Beschriftungen in Squid Ink von AWS, jeden anderen Rahmen (eine schlichte `group`, ein System mit Kindelementen) im Grau der allgemeinen Gruppe von AWS und eine schlichte `group` gestrichelt mit eckigen Ecken, wie AWS seine allgemeine Gruppe zeichnet.
  - **draw.io.** Der draw.io-Import liest die AWS-Symbole, Ressourcenformen und Gruppen von draw.io (seine Palette aws4 und die ältere aws3) als diese Arten und seine Kästen für Availability Zones und Sicherheitsgruppen als diese Gruppen, mit den darin gezeichneten Kästen; der Export schreibt die Arten als AWS-Formen von draw.io zurück. Siehe [draw.io’s AWS shapes are read as the aws kinds](decisions/drawios-aws-shapes-are-read-as-the-aws-kinds.md).

  ```
  use "aws@^1"

  model {
    cloud = aws:cloud "AWS Cloud" {
      eu = aws:region "eu-west-1" {
        vpc = aws:vpc "Shop" {
          az = aws:availabilityzone "eu-west-1a" {
            web = aws:ec2instance "Storefront"
            db = aws:rds "Orders" classifier "MySQL 8"
          }
        }
        orders = aws:sqs "orders"
        fn = aws:lambda "Fulfilment"
      }
    }
    users = person "Customers"
    users -> cloud.eu.vpc.az.web
    cloud.eu.vpc.az.web -> cloud.eu.vpc.az.db
    cloud.eu.vpc.az.web -> cloud.eu.orders "order placed"
    cloud.eu.orders -> cloud.eu.fn
  }

  style users { shape aws:users }

  view shop {
    include **
    theme aws:amazon
  }
  ```

  Die Symbole sind die von AWS, wie AWS sie für Diagramme veröffentlicht; sie tragen keine eigene Lizenz, daher ist die Lizenz der Bibliothek `LicenseRef-AWS-Architecture-Icons`, die die Lizenzprüfung nur für diese Bibliothek erlaubt (`assets/builtin/aws/NOTICE`). `node tools/gen/aws_library.mjs` schreibt die Bibliothek aus dem Symbolpaket von AWS und `tools/gen/aws_catalog.json`.

  Importe schreiben diese Arten. Der PlantUML-Import liest die Makros der Sätze `awslib10` und `awslib14` der Standardbibliothek (`awslib` ist `awslib14`) und die von aws-icons-for-plantuml über die URL `AWSPuml` oder eine lokale Kopie: `Lambda(fn, "Handler")` ist `fn = aws:lambda "Handler"`, ein Gruppenmakro enthält, was in ihm geschrieben ist (`VPCGroup(vpc, "Shop") {` ist eine `aws:vpc` mit Kindelementen, `AWSCloudGroup(cloud)` ohne Beschriftung heißt AWS Cloud), und die allgemeinen Gruppen von AWS sind die eingebaute `group`. Ein drittes Argument, das nur den Namen des Dienstes wiederholt, entfällt, jedes andere ist der Klassifikator. Ein anderes Bild einer Art ist diese Art mit der Form: `Users(u, "Customers")` ist eine `person` mit `style u { shape aws:users }`, ein alternatives Symbol seine Art mit der alternativen Form. Ein von AWS umbenannter Dienst ist der heutige (`KinesisFirehose` ist `aws:datafirehose`); ein eingestellter (`OpsWorks`) und ein Kategoriesymbol (`Analytics`) werden als `aws:service` mit ihrer Kategorie importiert, der Name des eingestellten Dienstes als Klassifikator; ein EC2-Instanztyp ist eine `aws:ec2instance` mit dem Typ als Klassifikator (`EC2C5Instance` ist `classifier "C5"`). Der Structurizr-Import liest ein Element mit einem Tag der AWS-Designs von Structurizr (`Amazon Web Services - Lambda`) als seine Art und lässt den Tag weg; ein Tag für ein Personensymbol gibt dem Element die Form von AWS und behält seine Art (auch die einer Person), eine Instanz bleibt eine Instanz dessen, was sie war, und ein Verteilungsknoten, der sagt, wie viele `instances` er hat, bleibt ein `c4:node`. `node tools/gen/aws_import_names.mjs` schreibt die Namen aus `tools/gen/aws_import_names.json`, das jedes Makro und jeden Tag dieser Sätze zuordnet. Die Makros des älteren Satzes `aws` der Standardbibliothek in Großbuchstaben (`LAMBDAFUNCTION`) gehören nicht dazu: Sie bleiben Symbolkästen, `shape image`.

  `plantuml-aws`, das die AWS-Namen von PlantUML als Symbolkästen zeichnete, wurde zugunsten dieser Bibliothek eingestellt: `use "plantuml-aws@…"` wird als fehlende Bibliothek gemeldet, mit einer Warnung, die `aws` nennt.

- **`drawio-*`**: die 204 Schablonensätze von draw.io. Sie sind eingeschränkt und werden nicht ausgeliefert, nur aus einer Kopie gelesen, auf die du verweist; siehe [draw.io-Schablonen](#drawio-schablonen).
- **`gcp`**: die Produkte von Google Cloud als Arten, eine für jedes der 205 Produkte in Googles Leitfaden „Google Cloud product icons“ (Mai 2026), mit den 26 Kategorien des Leitfadens als ihren Kategorien: `db = gcp:cloudsql "Orders"`. Die ID einer Art ist der Produktname in Kleinbuchstaben ohne Leerzeichen und Satzzeichen und ohne vorangestelltes „Google“ oder „Google Cloud“ (`gcp:cloudrun`, `gcp:bigquery`, `gcp:pubsub`, `gcp:spanner`), und sieben lange Namen sind gekürzt, sechs so, wie Google sie abkürzt: `gcp:gke`, `gcp:iam`, `gcp:kms`, `gcp:vpc`, `gcp:secops`, `gcp:managedad` und `gcp:fleetrouting` (Cloud Optimization AI Fleet Routing API). Jede baut auf einer eingebauten Art auf, sodass `include database` und `style container` sie erreichen: Datenspeicher auf `database` (Cloud SQL, Spanner, BigQuery, Cloud Storage, …), Pub/Sub und Cloud Tasks auf `queue`, was deinen Code ausführt, auf `container` (Compute Engine, Cloud Run, Cloud Functions, App Engine, GKE, Dataflow, …) und der Rest auf `component`. Der Klassifikator bleibt deiner (`classifier "PostgreSQL 15"`).
  - Ein Produkt wird mit dem Symbol von Google gezeichnet, sein Name darunter: die 19 Kernprodukte mit ihren eigenen vierfarbigen Symbolen, jedes andere Produkt mit dem zweifarbigen Symbol seiner Kategorie, wie es Googles Symbolsystem vorsieht. Unter dem Namen zeichnet es das Produkt (`kindLabel`), vor den Klassifikatoren: Orders über `[Cloud SQL: PostgreSQL 15]`. Ein unbenanntes, `db = gcp:cloudsql`, zeichnet Cloud SQL einmal.
  - `gcp:product` ist ein Produkt, das die Bibliothek nicht führt: Sein Fakt `category` (eine der 26 Kategorie-IDs, etwa `networking` oder `databases`) wählt das Symbol, und sein Klassifikator nennt es. Sein Standardwert `other` zeichnet eine schlichte Kachel von DiaDraw.
  - Die Begrenzungen von Google Cloud sind auf `group` aufgebaute Arten, gefüllt, wie Googles Zonenpalette sie füllt: `gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`, `gcp:instancegroup` und `gcp:pod`. Sie enthalten, was in ihnen geschrieben ist oder sie mit `in` nennt. Ein VPC-Netzwerk oder ein GKE-Cluster ist sein Produkt mit Kindelementen, gezeichnet als Begrenzung wie jedes Element mit Kindelementen, mit seinem Symbol in der Ecke und dem Produkt (und seinen Klassifikatoren) hinter seinem Namen: `Prod [Google Kubernetes Engine]`. Der Rahmen richtet sich nach seinem Inhalt, nicht nach seinem Titel, ein langer Titel kann also über ihn hinausragen. Ein Nutzer ist eine `person`, ein fremdes System `system tag "external"`, ein Rechenzentrum `group tag "on-premises"`.
  - Das Design `gcp:google` zeichnet die Farben von Google: Linien blau, grau mit `tag "secondary"`, grün mit `tag "success"`, rot mit `tag "failure"` und gepunktet mit `tag "optional"`, sowie die Füllung eines externen Systems.

  ```
  use "gcp@^1"

  model {
    shop = gcp:project "shop-prod" {
      eu = gcp:region "europe-west1" {
        web = gcp:cloudrun "Storefront"
        db = gcp:cloudsql "Orders" classifier "PostgreSQL 15"
        orders = gcp:pubsub "orders"
      }
      bq = gcp:bigquery "Analytics"
    }
    shop.eu.web -> shop.eu.db
    shop.eu.web -> shop.eu.orders "order placed"
    shop.eu.orders -> shop.bq tag "secondary"
  }

  view shop {
    include **
    theme gcp:google
  }
  ```

  Die Symbole sind die von Google, wie Google sie für Diagramme veröffentlicht; sie tragen keine eigene Lizenz, daher ist die Lizenz der Bibliothek `LicenseRef-Google-Cloud-Icons`, die die Lizenzprüfung nur für diese Bibliothek erlaubt (`assets/builtin/gcp/NOTICE`). `node tools/gen/gcp_library.mjs` schreibt die Bibliothek aus Googles zwei ZIP-Dateien und `tools/gen/gcp_catalog.json`.

  Importe schreiben diese Arten. Der PlantUML-Import liest die Makros der Sätze `gcp1` und `gcp2026` der Standardbibliothek und des älteren Satzes gcp-icons (`CloudRun(api, "API")`, `Cloud_SQL(db, "Orders", "PostgreSQL")`) als ihre Produkte, `gcp:cloudrun` und `gcp:cloudsql`; ein drittes Argument, das nur den Produktnamen wiederholt, entfällt, jedes andere ist der Klassifikator. Ein von Google eingestelltes Produkt (`CloudTestLab`) und ein Kategoriesymbol (`Networking`) werden als `gcp:product` mit ihrer Kategorie importiert, der Name des eingestellten Produkts als Klassifikator. Der Structurizr-Import liest ein Element mit einem Tag der Google-Cloud-Designs von Structurizr (`Google Cloud Platform - Cloud Run`, `Google Cloud - Cloud Run`) als seine Art und lässt den Tag weg; eine Instanz bleibt eine Instanz dessen, was sie war, und ein Verteilungsknoten, der sagt, wie viele `instances` er hat, bleibt ein `c4:node`. `node tools/gen/gcp_import_names.mjs` schreibt die Namen aus `tools/gen/gcp_import_names.json`, das jede Symboldatei dieser Sätze zuordnet.

  `plantuml-gcp`, das die Google-Cloud-Namen von PlantUML als Symbolkästen zeichnete, wurde zugunsten dieser Bibliothek eingestellt: `use "plantuml-gcp@…"` wird als fehlende Bibliothek gemeldet, mit einer Warnung, die `gcp` nennt.

- **`plantuml-azure`, `plantuml-kubernetes`, `plantuml-tupadr3`, `plantuml-office`, `plantuml-cloudinsight`, `plantuml-logos`, `plantuml-material`, `plantuml-elastic`, `plantuml-osa`, `plantuml-cloudogu`, `plantuml-ibm`, `plantuml-archimate`**: die Symbolsätze der PlantUML-Standardbibliothek als offene Bibliotheken. An ihren `plantuml-include`- und `plantuml-local`-Zuordnungen erkennt der PlantUML-Importer `!include <azure/…>`, die üblichen URLs und lokal mitgelieferte Kopien; ein Symbolmakro wie `AzureFunction(fn, "Handler")` wird mit `use "plantuml-azure@^1" as azure` als `style fn { shape azure:AzureFunction }` importiert.
- **`er`**: Entity-Relationship-Arten, `entity`, `attribute`, `relationship`, `associative`, `category` und `arc`, und die Beziehungsarten `relates`, `participates` und `subtype`, mit ihren Fakten. Gezeichnet in Krähenfuß-Notation: Eine Entität ist eine Tabelle ihrer Attribute mit `PK`-, `FK`- und `AK`-Markierungen und unterstrichenen Schlüsseln, eine `relates`-Linie ist gestrichelt (durchgezogen, wenn `identifying`), und die Multiplizität jedes Endes ist ein Krähenfuß (`"1"`, `"0..1"`, `"1..*"`, `"0..*"` sowie `"*"`, `"N"` und `"M"`; andere bleiben Text). Eine Linie zu einem Attribut verlässt ihre Tabelle an dieser Zeile. Die Arten haben keine Bereiche: Die Attribute einer Entität sind Elemente in ihr. Eine Kategorie wird als Kategoriemenge und ein Bogen als exklusiver Bogen aus den Linien gezeichnet, die `in` ihnen sind.
- **`bpmn`**: BPMN 2.0 mit einer Art je Element: `task`, `usertask`, `servicetask`, `sendtask`, `receivetask`, `manualtask`, `businessruletask`, `scripttask`, `subprocess`, `transaction`, `adhocsubprocess`, `eventsubprocess`, `callactivity`, `start`, `catch`, `throw`, `boundary`, `end`, `exclusive`, `inclusive`, `parallel`, `complex`, `eventbased`, `dataobject`, `datainput`, `dataoutput`, `datastore`, `message`, `annotation`, `group`, `pool`, `lane`, `choreographytask`, `subchoreography`, `callchoreography`, `conversation`, `subconversation`, `callconversation`. Ereignisse, Gateways und Daten bauen auf den abstrakten `event`, `gateway` und `data` auf, die typisierten Aufgaben auf `task`. Was BPMN als Markierung zeichnet, ist ein Fakt: `trigger`, `interrupting`, `loop`, `compensation`, `calls`, `instantiate`, `parallel`, `collection`, `state`, `multiple`, `party` und `initiator`; die Notation wird daraus in eigenen Zeichnungen zusammengesetzt. Beziehungsarten `messageflow`, `association` (mit `towards`), `dataassociation` und `conversationlink`, dazu die Fakten `condition "…"` und `default true` eines einfachen `->`. Fragmente „Genehmigungsschleife“ und „Aufgabe mit Zeitüberschreitung“. Die Zuordnung `bpmn` liefert die Art für jeden BPMN-Elementtyp; der draw.io-Import liest die BPMN-Palette von draw.io als diese Arten (ihre Markierungen als die Fakten, ihre Lanes als `in`-Gruppen). Die Namen vor Version 1.1 stehen unter `renamed`. Erzeugt durch `tools/gen/bpmn_library.mjs`.
- **`flowchart`**: die Flussdiagramm-Symbole von Ecma-4, ISO 5807 und der draw.io-Palette als 27 Elementarten (`use "flowchart@^1" as fc`, `read = fc:data "Read record"`). Die Operationen `predefined`, `preparation`, `manual`, `auxiliary`, `merge`, `extract`, `collate`, `sort` und `delay` bauen auf dem eingebauten `process` auf, die Medien `document`, `documents`, `manualinput`, `card`, `carddeck`, `cardfile`, `papertape`, `tape`, `drum`, `disk`, `internal`, `stored`, `offline` und `display` auf `data` der Bibliothek; dazu `parallel`, `loop` und `comment`. `process`, `decision`, `start` und `end` bleiben eingebaut. Ihre Linienarten sind `transport` (doppelte Pfeilspitze), `link` (Zickzack), `deferred` (gepunktet), `jump` (Pfeil mit Strich) und `annotates` (gestrichelte Kommentarlinie). Eine `loop` wird mit ihrer Anfangs- und Endbegrenzung um die Schritte gezeichnet, die sie wiederholt, ihre Kindelemente; ein `predefined`-Prozess ist `closed`, seine Kindelemente sind seine Definition: Das Hauptdiagramm zeichnet ihn geschlossen, eine Ansicht von ihm das Unterprogramm.

## draw.io-Schablonen

Die Schablonensätze von draw.io werden in Bibliotheken namens `drawio-<set>` konvertiert (`drawio-aws4`, `drawio-azure`, `drawio-cisco19`, `drawio-flowchart`, …): 204 Sätze mit 9.088 Formen aus draw.io 32.6.9. Sobald auf eine Kopie verwiesen ist (siehe unten), verwendest du sie wie jede Bibliothek:

```
use "drawio-aws4@^32" as aws4

style fn { shape aws4:lambda_function }

model {
  fn = component "Handler"
}
```

**Ihre Nutzung ist eingeschränkt, und DiaDraw liefert sie nicht aus.** draw.io steht unter Apache-2.0, aber seine Schablonen dürfen ohne schriftliche Genehmigung weder in Atlassian-Produkten oder dem Atlassian Marketplace verwendet oder in diese integriert noch zur Verwendung damit verbreitet werden. Herstellersätze (AWS, Azure, GCP, Cisco, IBM, …) unterliegen den Markenbedingungen der jeweiligen Hersteller. Siehe `assets/NOTICE`. Deshalb enthält keine App, kein Paket und keine Anbindung sie. Sie liegen gzip-komprimiert in `assets/drawio/` des Repositorys, nur zum Bauen und Testen.

Um sie zu verwenden, verweise DiaDraw auf einen Ordner mit konvertierten Sätzen (`index.json.gz` und `sets/`): deine eigene Konvertierung oder `assets/drawio/` in einem Checkout. Native Hosts, die VS-Code-Erweiterung und das Python-Paket lesen `$DIADRAW_DRAWIO`, WebAssembly-Hosts nehmen `setFileSystem(fs, { drawio })`. Ein Satz wird dann erst gelesen, wenn ein Dokument ihn verwendet, und `diadraw lib list` kennzeichnet jeden Satz als eingeschränkt. Ohne sie zeichnet ein draw.io-Import Schablonenformen als Symbolkästen.

Ist auf die Sätze verwiesen, zeichnet Schablonenformen mit diesen Bibliotheken in den Füll- und Linienfarben der Zelle, einschließlich der Kacheln für Ressourcensymbole. Die Konvertierung folgt mxStencil: Pfade, Rechtecke, abgerundete Rechtecke und Ellipsen mit Füllung, Kontur, Farben, Strichelung, Alpha und Sichern/Wiederherstellen des Zeichenzustands. Text, Bilder und verschachtelte Schablonen werden nicht gezeichnet. Formen, die draw.io per Code zeichnet, sind keine Schablonen.

So erzeugst du die Sätze aus der festgeschriebenen Version (`DRAWIO` im Skript) neu:

```bash
npm run build -w @diadraw/wasm
node tools/gen/drawio_stencils.mjs                   # downloads the pinned files
node tools/gen/drawio_stencils.mjs --from ../drawio  # or a local checkout
```

`diadraw lib build --drawio <stencils.min.js|set.xml> -o <dir>` konvertiert weiterhin andere Versionen oder einzelne Sätze in separate Bibliotheken.

## Wo Bibliotheken zum Einsatz kommen

- **CLI**: `render` und `check` lösen die Dokumentbibliotheken auf; `render` zeichnet Bibliotheksformen.
- **Sprachserver**: vervollständigt Bibliotheksnamen in `use "…"`, Formen nach `shape` (alle bei höchstens 400, sonst zuerst die Aliase) und nach Präfixen wie `alias:` sowie Bibliotheksarten nach `=`. Innerhalb von `model { … }` bietet er Fragmente als Snippets mit Platzhaltern für ihre Parameter an. Fehlende Bibliotheken, unbekannte Formen und unbekannte Arten lösen Warnungen aus.
- **Webeditor**: Die Schaltfläche **Add** öffnet ein nach Namen und Schlüsselwörtern durchsuchbares Panel mit den eingebauten Arten und den einfachen und zusammengesetzten Formen, Arten und Fragmenten der eingebauten Bibliotheken. Ein Klick auf eine Form fügt in einem rückgängig machbaren Schritt ein Element mit dieser Form hinzu (sowie das `use` der Bibliothek, falls es noch fehlt). Ein Klick auf ein Fragment fügt dessen Text am Modellende ein.
- **Reihenfolge in Add**: Das Add der nativen Apps listet die Arten einer Bibliothek nach Kategorien, die Kategorien in der Reihenfolge ihres ersten Auftretens in `kinds` des Manifests und die Arten darin in der Reihenfolge des Manifests. Die Galerie im Web macht es ebenso, wenn jede Form der Bibliothek in einer Kategorie mit Arten liegt; sonst behält sie die Reihenfolge des Kerns, Formen zuerst.
- **Designs**: `theme alias:name` wählt ein Bibliotheksdesign. `RenderOptions.themes` (`LibrarySet::theme_resolver()`) löst es auf. CLI und Sprachserver warnen, wenn die Bibliothek das Design nicht enthält.
- **Renderer**: `RenderOptions.shapes` löst Verweise auf Zeichnungen auf, die mit der Beschriftung darunter gezeichnet werden; `RenderOptions.kinds` ordnet Bibliotheksarten eine Form und Farben zu. `create_measure(theme, shapes, kinds)` bestimmt die dazu passende Größe. `LibrarySet::renderer()` liefert beides.

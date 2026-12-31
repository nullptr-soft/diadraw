# Die DSL von DiaDraw

Eine Grammatik für jeden Diagrammtyp: ein `model`-Block nach Art von Structurizr, der alles einmal definiert, und `view`-Blöcke, die daraus Elemente auswählen, sie anordnen und einschränken. Dateien haben die Endung `.draw` und sind maßgeblich, Unterschiede zwischen Diagrammen lassen sich also in Git gut lesen und prüfen.

Das ist die Referenz. Wofür die Funktionen da sind und wann du sie verwendest, steht im [Editor-Handbuch](../guide/README.md). Die Prinzipien, nach denen die Sprache entworfen ist, stehen in [dsl-principles.md](../dsl-principles.md).

## Beispiel

```
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db  = database "Orders DB" classifier "Postgres"
  }
  customer -> shop.web "places order"
  shop.web -> shop.db "writes"
}

view checkout of shop {
  include *
  layout direction right
  pin shop.db below shop.web    // written by a canvas drag
}
```

### Pfeile

| Pfeil               | Was es ist                                                                                                               |
| ------------------- | ------------------------------------------------------------------------------------------------------------------------ |
| `->`                | Eine einfache Linie mit einer Pfeilspitze am Ziel                                                                        |
| `<->`               | Eine Linie mit Pfeilspitzen an beiden Enden                                                                              |
| `->>`               | Ein **asynchroner** Ablauf, gestrichelt gezeichnet. Das ist die Kurzform von `-[async]->`                                |
| `-[uml:inherits]->` | Eine Vererbung, gezeichnet mit dem leeren Dreieck der Bibliothek uml                                                     |
| `-->`               | Im Modell ein Fehler, der `->>` und `->` nennt. In einem Szenario eine Antwort: siehe [Szenarien](scenarios.md#schritte) |

Eine Beziehung kann sagen, von welcher Art sie ist, wie `->>` und `book -[uml:inherits]-> item` es tun, und die Art bringt ihre Zeichnung mit. Siehe [Beziehungsarten](relationship-kinds.md#die-art-schreiben).

## Die Wörter dieser Referenz

| Wort                                 | Bedeutung                                                                                                                                        | Beispiel             |
| ------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------ | -------------------- |
| Ein **Element**                      | Ein Ding im Modell. Die Zeichenfläche zeichnet es als **Kasten**                                                                                 | `web = container …`  |
| Ein **Container**                    | Jedes Element, in dem andere Elemente deklariert sind, seine **Kinder**. Nicht die C4-Art `container`                                            | `shop`               |
| Eine **Beziehung**                   | Sie verbindet zwei Elemente. Die Zeichenfläche zeichnet sie als **Linie**                                                                        | `web -> db`          |
| Der **Name** eines Elements          | Der Bezeichner vor `=`                                                                                                                           | `web`                |
| Die **Beschriftung** eines Elements  | Der Text in Anführungszeichen nach der Art, den die Zeichenfläche zeigt                                                                          | `"Web app"`          |
| Die **ID** eines Elements            | Der Pfad aus Namen, durch Punkte getrennt, den der Bereich Properties als **Id** zeigt                                                           | `shop.web`           |
| Die **Beschriftung** einer Beziehung | Ihr Text in Anführungszeichen                                                                                                                    | `"writes"`           |
| Der **Name** einer Beziehung         | Der optionale Bezeichner vor `=`, der zur ID der Beziehung wird                                                                                  | `writes = web -> db` |
| Ein **Klassifikator**                | Eine kurze Zeile neben der Beschriftung eines Elements, die sagt, was es ist oder womit es gebaut ist. Siehe [Klassifikatoren](#klassifikatoren) | `classifier "React"` |

Wo eine Ansicht die Kinder eines Containers zeichnet, wird der Container als Grenze um sie gezeichnet. Siehe [Container und Verschachtelung](containers.md#wie-ein-container-gezeichnet-wird).

### Ein Element ohne Beschriftung

| Das Element hat                                | Die Zeichenfläche zeigt       |
| ---------------------------------------------- | ----------------------------- |
| Eine Beschriftung: `web = container "Web app"` | Die Beschriftung              |
| Keine Beschriftung: `web = container`          | Den Namen, `web`              |
| Eine leere Beschriftung: `web = container ""`  | Weder Beschriftung noch Namen |

Drei Fälle sind anders, egal ob die Beschriftung fehlt oder leer ist:

| Das Element                                                                                                                                             | Es zeigt                                                   |
| ------------------------------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------- |
| Ist von einer Bibliotheksart, die die Beschriftung der Art zeichnet ([`kindLabel`](../libraries/kind-text.md#die-beschriftung-der-art-unter-dem-namen)) | Die Beschriftung der Art: `gcp:cloudsql` zeigt `Cloud SQL` |
| Ist eine `c4:instance`                                                                                                                                  | Die Beschriftung dessen, worauf sein `of` zeigt            |
| Ist von einer Art, die ihren Namen verbirgt ([`hideName`](../libraries/kind-text.md#kein-name)), etwa `uml:initial`                                     | Keinen Text                                                |

## Klassifikatoren

Ein Klassifikator ist eine kurze Zeile neben der Beschriftung eines Elements, die sagt, was es ist (`entity`) oder womit es gebaut ist (`Postgres`). Schreibe `classifier "…"` so oft wie nötig.

Das ist nicht der Klassifikator der UML, der den Elementtyp selbst meint (eine Klasse, eine Schnittstelle). Hier ist es die Zeile, die UML Stereotyp und C4 Technologie nennt.

Die Zeichnung der Art zeigt ihn:

| Was                                            | Der Klassifikator wird gezeichnet                                                  | So sieht es aus       |
| ---------------------------------------------- | ---------------------------------------------------------------------------------- | --------------------- |
| Eine UML-Art, etwa eine Klasse oder ein Objekt | Über der Beschriftung, in spitzen Anführungszeichen. Siehe [UML-Arten](#uml-arten) | `«entity, Java»`      |
| Jede andere Art                                | Unter der Beschriftung                                                             | `[React, TypeScript]` |
| Eine Grenze jeder anderen Art                  | Neben der Beschriftung                                                             | `Shop [Kubernetes]`   |
| Eine Beziehung                                 | Unter der Beschriftung oder, wenn sie keine hat, an deren Stelle                   | `[HTTPS]`             |

Einige Arten zeichnen keinen Klassifikator. Dazu gehören eine Aufgabe und ein Teilprozess in BPMN, eine Aufgabe in CMMN, eine Entscheidung in DMN, ein `uml:actor` und ein `uml:interface` ohne Attribute und Methoden.

### Arten, die zuerst ihren Typ schreiben

Die C4-Arten schreiben zuerst ihren Typ, wie C4 es tut. Das sind `person`, `system`, `container`, `component`, `database`, `queue` und die Arten der [Bibliothek c4](../libraries/c4.md).

| Geschrieben                                                            | Gezeichnet                           |
| ---------------------------------------------------------------------- | ------------------------------------ |
| `web = container "Web app" classifier "React" classifier "TypeScript"` | `[Container: React, TypeScript]`     |
| `shop = system "Shop" classifier "Kubernetes" { … }`                   | `Shop [Software System: Kubernetes]` |
| `billing = system "Billing"`, ohne Klassifikator                       | `[Software System]`                  |
| `orders = gcp:cloudsql "Orders" classifier "PostgreSQL 15"`            | `[Cloud SQL: PostgreSQL 15]`         |

Die letzte Tabellenzeile zeigt eine Bibliotheksart, die auf dieselbe Weise zuerst ihre Beschriftung schreibt (`kindLabel`). `kindText false` in einem Stilblock lässt den Text der Art weg ([Der Text der Art](element-style-keys.md#der-text-der-art)).

### UML-Arten

Eine UML-Art zeichnet ihre Klassifikatoren in spitzen Anführungszeichen, nach dem eigenen Schlüsselwort der Art, wenn sie eines hat:

| Geschrieben                                   | Gezeichnet                                  |
| --------------------------------------------- | ------------------------------------------- |
| `phone = uml:device "Phone" classifier "iOS"` | `«device, iOS»` über der Beschriftung       |
| `a -[uml:merges]-> b classifier "deep"`       | Ein gestrichelter Pfeil mit `«merge, deep»` |

Ein Schlüsselwort, für das UML eine eigene Art hat, wird als diese Art geschrieben, nicht als Klassifikator:

| Schreibe            | Nicht                                     |
| ------------------- | ----------------------------------------- |
| `uml:enumeration`   | `uml:class … classifier "enumeration"`    |
| `-[uml:includes]->` | `-[uml:depends]-> … classifier "include"` |

Zwei Warnungen fangen einen solchen Klassifikator ab. Eine Art, die auf einer UML-Art deklariert ist, wird wie diese geprüft.

| Der Klassifikator                                                                                                      | Die Warnung                                               |
| ---------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------- |
| Ist das Schlüsselwort irgendeiner UML-Art, egal in welcher Groß- und Kleinschreibung: `uml:node … classifier "device"` | Zeigt die Art, die du schreiben sollst, hier `uml:device` |
| Wiederholt das Schlüsselwort seiner eigenen Art: `uml:device … classifier "device"`                                    | Sagt, dass die Art es schon zeichnet                      |

## Kapitel

### Syntax und Bedeutung

- [Lexikalische Regeln und Grammatik](syntax.md): Zeilen und Anweisungen, Leerraum, Kommentare, Bezeichner, Zeichenketten, Zahlen und Schlüsselwörter sowie die informelle Grammatik.
- [Zeilen und Anweisungen](lines.md): wo eine Anweisung endet, wie sie über mehrere Zeilen geht, Blöcke und die Fehler, wenn eine Zeile an der falschen Stelle steht, mit Beispielen.
- [Was mit seiner Zeile endet](line-ends.md): Listen von Namen, die Fakten eines Linienendes und Schritte, die mit einem Namen enden, mit Beispielen und ihren Fehlern.
- [Schlüsselwörter](keywords.md): alle Schlüsselwörter, wo sie als solche gelesen werden, was sie tun und welches Kapitel sie erklärt.
- [Verweise](references-and-diagnostics.md): was die ID einer Beziehung ist, wie eine Route ihre Linie nennt und wie ein Name sein Element findet.
- [Semantik](semantics.md): was jede Anweisung bedeutet, das Layout und was geschieht, wenn eine Angabe zweimal geschrieben ist.

### Elemente

- [Elementarten](element-kinds.md): die eingebauten Arten, wie der Name einer Art lauten darf und die Warnungen vor einer Art oder Form, die nicht passt.
- [Eigene Arten](your-own-kinds.md): eine Elementart, die ein Dokument deklariert, mit Grundlage, Form, Aussehen und Abschnitten.
- [Container und Verschachtelung](containers.md): welche Elemente andere enthalten können, wie eine Ansicht einen Container zeichnet und anordnet, was keiner ist (Ports und Gruppen) und das Verschachteln auf der Zeichenfläche.
- [Was andere Elemente enthalten kann](what-can-contain-other-elements.md): die Arten, deren Elemente keine anderen enthalten.
- [Grenzen](boundaries.md): wie ein Element mit Kindern gezeichnet wird, seine Größe und was in seiner Ecke steht.
- [Abschnitte](compartments-and-ends.md): die Textzeilen, die ein Element in seinem Kasten aufführt, etwa die Attribute einer Klasse, und wie eine Art ihre Abschnitte deklariert.

### Ports, angehängte Elemente und Gruppen

- [Ports](ports-and-groups.md): Punkte am Rand eines Elements, an denen Linien enden, mit Seite, Reihenfolge und Arten.
- [Angehängte Elemente und Linien auf Linien](attached-elements.md): `on`, das ein Element an ein anderes oder an eine Linie hängt, und Linien, die auf einer Linie enden.
- [Zugehörigkeit zu Gruppen](belonging-to-groups.md): `in` für Lanes, Regionen und andere Gruppen, die quer durch den Baum der Elemente gehen.
- [Kategoriemengen und exklusive Bögen](category-sets-and-exclusive-arcs.md): zwei Formen, die aus den Linien darin gezeichnet werden.

### Beziehungen

- [Beziehungsarten](relationship-kinds.md): was eine Linie bedeutet, die Arten aus Bibliotheken und deine eigenen.
- [Die Enden einer Beziehung](relationship-ends.md): was `source` und `target` über jedes Ende sagen: Rolle, Multiplizität, Navigierbarkeit, Aggregation und Qualifizierer.
- [Bereitgestellte und benötigte Schnittstellen](provided-and-required-interfaces.md): die Kugeln und Buchsen der UML, gezeichnet aus den Linien zu einer Schnittstelle, oder Listen von Namen im Kasten einer Komponente.

### Ansichten und Szenarien

- [Ansichten](views-and-scenarios.md): Ansichten eines Modells und was sie einschließen.
- [Szenarien](scenarios.md): Szenarien und ihre Schritte, gezeichnet als Sequenzdiagramme oder auf Kästen.
- [Notationen](notations.md): `notation er:chen`, was eine Notation in einer Ansicht ändert und was die Notationen der Bibliotheken ER und UML zeichnen.
- [Notizen und Dekorationen](decorations-and-connectors.md): Notizen, freier Text, Rahmen und Legenden, die zu einer Ansicht gehören und sie erläutern.
- [Pfeile zu und von Dekorationen](decoration-arrows.md): eine Linie von einer Notiz, einem Text, einem Rahmen oder einer Legende zu einem Element oder zu einer anderen Dekoration.

### Pins, gedrehte Elemente, Routen und Konnektoren

- [Freie Diagramme](freeform.md): von Hand gezeichnete Diagramme, die ihre Geometrie und ihr Aussehen im Text behalten.
- [Pins in einem Container](pins-inside-a-container.md): von wo aus der Punkt eines `pin … at` zählt.
- [Gedrehte Elemente](turned-elements.md): was `rotate` dreht und welche Hinweise es außer Kraft setzt.
- [Routen](routes.md): die Knicke und Enden einer Linie in einer festen Ansicht und Linien auf einer Spur.
- [Konnektoren](connectors.md): eine lange Linie als Paar beschrifteter Konnektoren zeichnen oder als Konnektor zu einer anderen Seite.

### Stile, Designs und Formen

- [Stile und Designs](styles-and-themes.md): Designs, Stilblöcke, ihre Selektoren und Werte sowie Farben.
- [Welcher Stil gewinnt](which-style-wins.md): in welcher Reihenfolge Designs, Arten und Stilblöcke gelten.
- [Vordefinierte Stile](predefined-styles.md): die Farb-Tags, die jedes Design hat, und ihre Farbfelder.
- [Eigene Designs](your-own-themes.md): ein Design, das ein Dokument deklariert, mit seinen Schlüsseln und Regeln.
- [Stilschlüssel für Elemente](element-style-keys.md): die Schlüssel für das Aussehen eines Elements.
- [Stilschlüssel für Linien](line-style-keys.md): die Schlüssel einer Linie, ihre Enden und der Platz ihrer Beschriftung.
- [Grundformen](base-shapes.md): was `shape` annimmt.

### Bibliotheken und Modelle in mehreren Dateien

- [Elementarten aus Bibliotheken](library-element-kinds.md): Arten, die eine Bibliothek hinzufügt, etwa `acme:topic`, wie ihre Elemente gezeichnet werden und was gemeldet wird.
- [Arten der eingebauten Bibliotheken](built-in-library-kinds.md): die Arten von C4, UML, BPMN, CMMN, DMN, ER, Flussdiagrammen, AWS und Google Cloud und wie der Name einer Bibliothek geschrieben wird.
- [Was die eingebauten Bibliotheken zeichnen](library-drawings.md): die Zeichnung jeder Bibliotheksart und die eigenen Größen, die manche haben.
- [Fakten einer Art](kind-facts.md): Angaben, die eine Bibliotheksart deklariert, etwa `trigger timer`: ihre Typen, wo sie geschrieben werden und was gemeldet wird.
- [Modelle in mehreren Dateien](models-in-several-files.md): `import "people.draw"`, was ein Import mitbringt, die Namen, die sich die Dateien teilen und woher die Apps importierte Dateien lesen.

### Eigenschaften und andere Werkzeuge

- [Eigenschaften, die DiaDraw liest](libraries-and-facts.md): die Schlüssel `drawio.` und `bpmn.` in `prop`, die DiaDraw liest, und was jeder davon festhält.
- [Entfernte Eigenschaftsschlüssel](removed-property-keys.md): die Eigenschaftsschlüssel `uml.` und `bpmn.`, die jetzt Angaben, Arten und Fakten sind, und wie ein BPMN-Attribut geschrieben wird.
- [Aus draw.io importierte Diagramme](drawio-diagrams.md): das Design `drawio` und was ein Import schreibt.
- [Stolperfallen für Structurizr-Nutzer](gotchas-for-structurizr-users.md): was gleich aussieht und etwas anderes bedeutet.

### Diagnosen und Zurückschreiben

- [Diagnosen](diagnostics.md): wie ein Fehler gemeldet wird und welche Fehler es gibt.
- [Warnungen](warnings.md): die Zeilen, die nichts oder etwas anderes tun würden, als sie sagen, und die Notationsprüfung.
- [Regeln für das Zurückschreiben](round-trip-rules.md): wie eine Änderung auf der Zeichenfläche den Text ändert.

Die [Grammatik](../diadraw.grammar) ist als Referenz aufgeschrieben. Wie der Text gelesen wird, sagt [Der Code von DiaDraw](../guide/code.md#wie-der-text-gelesen-wird) für alle, die daran arbeiten.

<!-- repository-only -->

_Diese Referenz wurde mit KI geschrieben. Einen Fehler gefunden? [Sag es uns](https://github.com/nullptr-soft/diadraw/issues/new?template=feedback.yml)._

<!-- /repository-only -->

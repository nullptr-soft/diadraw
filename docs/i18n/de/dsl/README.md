# Die DSL von DiaDraw

Eine Grammatik für alle Diagrammtypen: Ein `model`-Block im Stil von Structurizr definiert die Elemente einmalig; `view`-Blöcke wählen sie aus, ordnen sie an und geben Bedingungen für ihre Platzierung vor. Dateien haben die Endung `.draw` und sind die maßgebliche Quelle. So lassen sich Änderungen an Diagrammen in Git leicht vergleichen und begutachten.

Die Grammatik ist in [`diadraw.grammar`](../diadraw.grammar) in Lezer-Notation als Referenz festgehalten; sie wird nicht kompiliert. Der Parser des Kerns (`src/dsl/src/syntax.cpp`) ist ein handgeschriebener, fehlertoleranter Parser mit rekursivem Abstieg. Er erzeugt den von der Grammatik beschriebenen Baum mit denselben Knotennamen. `parse(source)` (`src/dsl/src/lower.cpp`) übersetzt den Syntaxbaum in Modelloperationen und liefert das Modell, Diagnosen mit Zeile und Spalte sowie eine Zuordnung zu den Quelltextstellen. `print(model)` schreibt kanonischen Text. Bei jeder Datei des Korpus ergibt die Ausgabe mit anschließendem erneuten Parsen dasselbe Modell.

Dies ist die Referenz. Wozu die Funktionen dienen und wann du sie einsetzt, erklärt das [Benutzerhandbuch](../guide/README.md). Die Prinzipien, nach denen die Sprache entworfen ist, stehen in [dsl-principles.md](../dsl-principles.md) (Englisch).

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
  layout layered direction right
  pin shop.db below shop.web    // written by a canvas drag
}
```

`->` zeichnet eine einfache Linie, `<->` eine mit Pfeilspitzen an beiden Enden. Eine Beziehung kann außerdem sagen, welcher Art sie ist, und die Art bringt ihre Zeichnung mit: `->>` ist ein **asynchroner** Fluss (kurz für `-[async]->`, gestrichelt gezeichnet), `book -[uml:inherits]-> item` eine Vererbung mit dem hohlen Dreieck der uml-Bibliothek (siehe [Beziehungsarten](styles-and-themes.md#beziehungsarten)). Im Modell ist `-->` ein Fehler, der `->>` und `->` nennt; in einem Szenario ist `-->` eine Antwort (siehe [Szenarien](views-and-scenarios.md#szenarien)).

Die Begriffe dieser Referenz:

- Ein **Element** ist ein Ding im Modell (`web = container …`); die Zeichenfläche zeigt es als **Kasten**.
- Eine **Beziehung** verbindet zwei Elemente (`web -> db`); die Zeichenfläche zeigt sie als **Linie**.
- Der **Name** eines Elements ist der Bezeichner vor `=` (`web`), seine **Beschriftung** der Text in Anführungszeichen nach der Art (`"Web app"`), den die Zeichenfläche zeigt. Ohne Beschriftung wird der Name gezeigt, bei einer Bibliotheksart, die ihre eigene Beschriftung zeichnet ([`kindLabel`](../libraries.md#elementarten)), die Beschriftung der Art. Seine **ID** ist der Punktpfad der Namen (`shop.web`), im Inspektor als Id. Modell und JSON speichern die Beschriftung im Feld `name`.
- Die **Beschriftung** einer Beziehung ist ihr Text in Anführungszeichen (`"writes"`), ihr **Name** der optionale Bezeichner vor `=` (`writes = web -> db`), der zu ihrer ID wird.
- Ein **Klassifikator** (`classifier "…"`, beliebig oft) ist eine kurze Zeile neben der Beschriftung eines Elements: was es ist (`entity`) oder womit es gebaut ist (`Postgres`). Das ist nicht der Klassifikator der UML, der den Elementtyp selbst meint (eine Klasse, eine Schnittstelle); hier ist es die Zeile, die UML Stereotyp und C4 Technologie nennt. Die Zeichnung der Art zeigt sie: Klasse und Objekt setzen `«entity, Java»` über den Namen, jede andere Art `[React, TypeScript]` darunter, eine Begrenzung `Shop [Kubernetes]` daneben und eine Beziehung `[HTTPS]` unter ihre Beschriftung oder, wenn sie keine hat, an ihre Stelle. Die C4-Arten (`person`, `system`, `container`, `component`, `database`, `queue` und die der [c4-Bibliothek](../libraries.md#eingebaute-bibliotheken)) schreiben, wie C4, zuerst ihren Typ: `[Container: React, TypeScript]`, `Shop [Software System: Kubernetes]` und ohne Klassifikator `[Software System]`. Eine Bibliotheksart kann ihre Beschriftung ebenso voranstellen (`kindLabel`): `gcp:cloudsql "Orders" classifier "PostgreSQL 15"` zeigt `[Cloud SQL: PostgreSQL 15]`. Jede UML-Art setzt ihn in spitze Anführungszeichen, nach dem eigenen Schlüsselwort der Art, wenn sie eines hat: `uml:device "Phone" classifier "iOS"` zeigt `«device, iOS»` über dem Namen, und `a -[uml:merges]-> b classifier "deep"` ist ein gestrichelter Pfeil mit `«merge, deep»`. Ein Schlüsselwort, für das UML eine eigene Art hat, wird als diese Art geschrieben, nicht als Klassifikator: `uml:enumeration` statt `uml:class … classifier "enumeration"` und `-[uml:includes]->` statt `-[uml:depends]-> … classifier "include"`. Ein Klassifikator, der das Schlüsselwort irgendeiner UML-Art ist, in beliebiger Schreibung, erzeugt eine Warnung, die die zu schreibende Art nennt (`uml:node … classifier "device"` ist ein `uml:device`), und einer, der das Schlüsselwort seiner eigenen Art wiederholt (`uml:device … classifier "device"`), eine Warnung, dass die Art es schon zeichnet. Eine auf einer UML-Art deklarierte Art wird wie diese geprüft.

## Kapitel

- [Freiformdiagramme](freeform.md): von Hand gezeichnete oder aus draw.io importierte Diagramme, die ihre Geometrie und ihr Aussehen im Text behalten.
- [Stile und Designs](styles-and-themes.md): Stilblöcke, vordefinierte Stile, eigene Designs und Arten sowie Beziehungsarten.
- [Ansichten und Szenarien](views-and-scenarios.md): Ansichten eines Modells und was sie enthalten, und Szenarien, als Sequenzdiagramme gezeichnet.
- [Notizen, Dekorationen und Konnektoren](decorations-and-connectors.md): Notizen, Legenden und andere Dekorationen sowie eine lange Linie als Paar von Konnektoren.
- [Lexikalische Regeln und Grammatik](syntax.md): Leerraum, Kommentare, Bezeichner, Zeichenketten, Zahlen und Schlüsselwörter sowie die informelle Grammatik.
- [Semantik](semantics.md): was jede Anweisung bedeutet und was geschieht, wenn eine Klausel zweimal geschrieben wird.
- [Bereiche, Enden und `on`](compartments-and-ends.md): Bereiche, `on`, Linien an Linien und die Enden einer Linie.
- [Ports und Gruppen](ports-and-groups.md): Ports, bereitgestellte und benötigte Schnittstellen sowie Gruppen, Kategoriemengen und exklusive Bögen.
- [Eigenschaften, Arten aus Bibliotheken und Fakten von Arten](libraries-and-facts.md): die Eigenschaften, die DiaDraw liest, Arten aus Bibliotheken, Notationen und Fakten von Arten.
- [Verweise, Diagnosen und Hin- und Rückweg](references-and-diagnostics.md): wie man eine Linie bezeichnet, die Diagnosen, die Regeln für den Hin- und Rückweg und Stolperfallen für Structurizr-Nutzer.

## Offene Punkte

Offene Arbeiten an der DSL und ihrer Bearbeitung über die Zeichenfläche stehen im [Backlog](../backlog.md#dsl).

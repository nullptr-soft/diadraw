# Formenbibliotheken

Eine Bibliothek ist eine benannte Sammlung von Dingen, mit denen ein Dokument zeichnen kann, mit eigener Version. Über Bibliotheken wird DiaDraw erweitert: Ein Plugin ist eine Bibliothek.

| Eine Bibliothek enthält     | Was sie sind                                                                     |
| --------------------------- | -------------------------------------------------------------------------------- |
| **Formen**                  | Zeichnungen                                                                      |
| **Zusammengesetzte Formen** | Formen, die aus anderen Formen gezeichnet sind                                   |
| **Arten**                   | Elementarten, die nicht in die DSL eingebaut sind                                |
| **Beziehungsarten**         | Arten von Linien, jede mit ihrer Zeichnung                                       |
| **Fragmente**               | Stücke DiaDraw-Text zum Einfügen                                                 |
| **Designs**                 | Designs, die ein Dokument wählen kann                                            |
| **Notationen**              | Andere Möglichkeiten, die Arten der Bibliothek zu zeichnen                       |
| **Zuordnungen**             | Die Namen, die andere Werkzeuge für ihre Formen verwenden; die Importe lesen sie |

Ein Dokument nennt die Bibliotheken, die es verwendet, und die Anwendung findet sie. Zeichnen und Importieren greifen nie auf das Netz zu.

```
import "c4"
import "cloud-icons@^2.1" as icons

style user { shape c4:person }
style fn { shape icons:function }

model {
  user = person "User"
  fn = component "Handler" classifier "Node"
  user -> fn
}
```

Die beiden Stilblöcke geben je einem Element eine Form aus einer der Bibliotheken. [Eine Bibliothek importieren](libraries/importing.md) erklärt die Zeile `import` und wie ein Dokument die Namen einer Bibliothek schreibt.

## Kapitel

### Bibliotheken verwenden

- [Eine Bibliothek importieren](libraries/importing.md): die Zeile `import`, ihr Alias und ihr Versionsbereich und wie ein Dokument die Namen schreibt, die eine Bibliothek hinzufügt.
- [Eine Bibliothek finden](libraries/resolution.md): wo ein `import` seine Bibliothek findet: die Version, die die Lockdatei festlegt, der Cache, dann die eingebauten Bibliotheken.
- [Die Befehle von diadraw lib](libraries/commands.md): Bibliotheken in der Befehlszeile anlegen, bauen, packen, hinzufügen, installieren und auflisten, und die Lockdatei, die `lib add` schreibt.
- [Wo Bibliotheken auftauchen](libraries/where-libraries-show-up.md): was die CLI, der Language Server, der Web-Editor und der Renderer mit den Bibliotheken eines Dokuments machen.

### Eingebaute Bibliotheken

- [Eingebaute Bibliotheken](libraries/built-in-libraries.md): die 21 Bibliotheken, die DiaDraw mitbringt, darunter die Symbolsätze von PlantUML, und wie sie in den Kern eingebaut sind.
- [Die Bibliothek c4](libraries/c4.md): die C4-Arten, die nicht eingebaut sind, für Browser- und Mobil-Apps, für Umgebungen, Knoten und Infrastruktur im Deployment und für Instanzen.
- [Die Bibliothek uml](libraries/uml.md): die Elementarten von UML nach Gruppen, ihre 25 Beziehungsarten mit ihrer Zeichnung und ihre Notation für Schnittstellenlisten.
- [Die Bibliothek er](libraries/er.md): Entity-Relationship-Arten und ihre Fakten, Linien mit Krähenfüßen, die drei Notationen, die eine Ansicht wählen kann, und was der Mermaid-Import schreibt.
- [ER-Diagramme und draw.io](libraries/er-drawio.md): welche draw.io-Seiten als ER-Diagramme gelesen werden, als was jede Form und jede Linie gelesen wird und was der Export zurückschreibt.
- [Die Bibliothek flowchart](libraries/flowchart.md): die Symbole und Linienarten des Flussdiagramms, die Arten, die Schritte enthalten, und was draw.io-Export und -Import damit machen.

### Prozesse, Entscheidungen und Fälle

- [Die Bibliothek bpmn](libraries/bpmn.md): die Arten von BPMN, die Fakten, die seine Marker zeichnen, seine Linien und Fragmente, Import und Export und die Namen früherer Versionen.
- [Die Bibliothek dmn](libraries/dmn.md): die Arten und Anforderungen in den Entscheidungsanforderungsdiagrammen von DMN, die Fakten einer Entscheidung und was der Import schreibt.
- [Die Bibliothek cmmn](libraries/cmmn.md): die Arten der Fallmodelle von CMMN, die Fakten, die seine Marker zeichnen, seine Linien und was der Import schreibt.

### Cloud-Symbole und draw.io-Schablonen

- [Die Bibliothek aws](libraries/aws.md): die Dienste, Ressourcen und Gruppen von AWS als Arten, ihr Design und wie die Importe aus PlantUML, Structurizr und draw.io sie schreiben.
- [Die Bibliothek gcp](libraries/gcp.md): die Produkte und Grenzen von Google Cloud als Arten, ihr Design und wie die Importe aus PlantUML, Structurizr und draw.io sie schreiben.
- [draw.io-Schablonen](libraries/drawio-stencils.md): die Schablonensätze von draw.io als Bibliotheken, was ihre Lizenz erlaubt und zwei Wege, eine eigene Kopie zu verwenden.

### Eine Bibliothek schreiben

- [Das Manifest](libraries/manifest.md): `diadraw-library.json` mit einem Beispiel, einer Tabelle seiner Felder und seinen Designs, Fragmenten, Zuordnungen, umbenannten Arten und Abhängigkeiten.
- [Formen und zusammengesetzte Formen](libraries/shapes.md): die Schlüssel einer Form, die drei Wege, ihr SVG anzugeben, eine Bibliothek, die jeden Formnamen annimmt, und Formen, die aus anderen Formen gezeichnet sind.
- [Bundles und Bereinigung](libraries/bundles.md): was `lib build` in ein Bundle legt und wie eine Zeichnung bereinigt wird, dann und bei jedem Zeichnen.
- [Lizenzen](libraries/licences.md): die Lizenz, die jede Bibliothek trägt, die vier Ergebnisse der Prüfung und die zwei Ausnahmen für Anbieter.

### Elementarten

- [Arten im Manifest](libraries/kinds.md): was eine Art aus einer Bibliothek ist, die Schlüssel einer Art und wo jeder erklärt ist, und eine Art, die auf einer anderen aufbaut.
- [Wie eine Art gezeichnet wird](libraries/kind-looks.md): Form, Farben, Stilschlüssel und Größe einer Art und eine Zeichnung, die nach den Fakten eines Elements aus Teilen zusammengesetzt wird.
- [Name, Beschriftung und Abschnitte einer Art](libraries/kind-text.md): Arten, die den Namen verbergen oder ihre Beschriftung darunter zeichnen, Stereotype und die Abschnitte, die eine Art deklariert.
- [Was die Elemente einer Art enthalten können](libraries/kind-contents.md): Arten, die keine anderen enthalten können, was einer Art gehört, geschlossene Arten und Arten, die auf einem anderen Element sitzen.
- [Tabellen, Zeilen, Kategoriemengen und Bögen](libraries/kind-tables.md): die vier Grundformen, die ein Element aus seinen Kindern oder seinen Linien zeichnen, und die Kennzeichen einer Zeile.

### Beziehungsarten, Fakten und Notationen

- [Beziehungsarten im Manifest](libraries/relationships.md): die Zeichnung, die Fakten und die vorgegebenen Enden einer Linienart, was eine Multiplizität zeichnet und welche Elemente sie auf der Zeichenfläche verbindet.
- [Fakten im Manifest](libraries/facts.md): die Fakten, die eine Element- oder Beziehungsart deklariert, ihre Typen, Werte und Standardwerte und was `lib build` meldet.
- [Notationen im Manifest](libraries/notations.md): andere Möglichkeiten, die Arten einer Bibliothek zu zeichnen, aus denen eine Ansicht wählt, und was eine Notation ändern darf und was nicht.
- [Was nur eine Notation zeichnet](libraries/notation-drawings.md): die sieben Schlüssel, die nur eine Notation annimmt, mit den Ovalen und Rauten von Chen, den Subtypen von Barker, dem Schlüsselbereich von IDEF1X und Schnittstellenlisten.

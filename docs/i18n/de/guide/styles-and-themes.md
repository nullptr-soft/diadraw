# Stile und Designs auf der Zeichenfläche

Das Aussehen eines Diagramms kommt aus drei Quellen: dem **Design**, den **Stilblöcken** für Arten und Tags und dem Block, der ein einzelnes Element oder eine einzelne Linie nennt. Alle drei kannst du auf der Zeichenfläche ändern, und jede Änderung landet in deinem Text.

```diadraw example
theme brand extends dark {
  background "#101418"
  style person { fill "#08427b" stroke "#052e56" fontColor "#ffffff" }
}

theme brand

style container { fill "#438dd5" }
style tag "external" { fill "#999999" dashed true }
style relationship tag "legacy" { dashed true }
style shop.db { shape cylinder fill "#f5a623" }

model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db  = container "Orders DB"
    web -> db "writes" tag "legacy"
  }
  mail = system "Mail service" tag "external"
  customer -> shop.web "places order"
  shop.web -> mail "sends receipts"
}

view main {
  include customer shop.web shop.db mail
}
```

Eine Farbe ist hexadezimal wie oben oder eine der benannten Webfarben: `fill aliceblue` und `stroke forestgreen` zeichnen dasselbe wie `"#f0f8ff"` und `"#228b22"`.

Bei [Designs auf der Zeichenfläche](themes.md) geht es darum, ein Design zu wählen und ein eigenes anzulegen, und die [DSL-Referenz](../dsl/styles-and-themes.md) enthält alle Selektoren und Schlüssel.

## Was wann verwenden

| Das Aussehen gilt für                                | Verwende                                                                                                     | Im Text                |
| ---------------------------------------------------- | ------------------------------------------------------------------------------------------------------------ | ---------------------- |
| Eine Art oder ein Tag: „jede Datenbank ist orange“   | Einen [Stilblock](#stilblöcke), auch in den [Shared styles](#gemeinsame-stile-eines-elements) eines Elements | `style database { … }` |
| Das eine Element oder die eine Linie, die anders ist | Den [eigenen Block](#das-aussehen-eines-elements)                                                            | `style shop.db { … }`  |
| Etwas, das nur eine Farbe braucht                    | Einen [vordefinierten Stil](#vordefinierte-stile)                                                            | `tag "blue"`           |
| Das ganze Diagramm: Hintergrund, Schriften, Farben   | Ein [Design](themes.md)                                                                                      | `theme ocean`          |

Neue Elemente dieser Art oder mit diesem Tag übernehmen einen Stilblock von selbst.

Treffen mehrere zu, gewinnt das Genauere: das Design, dann `*`-Blöcke, Blöcke für Arten, die [vordefinierten Stile](#vordefinierte-stile) des Designs, Blöcke für Tags, Blöcke für Art und Tag und zuletzt der eigene Block des Elements.

## Vordefinierte Stile

Am schnellsten färbst du etwas mit einem **vordefinierten Stil**. Wähle ein Element oder eine Linie aus und öffne **Advanced** im Bereich Properties. Die Rubrik beginnt mit einer Reihe von Farbfeldern: Grau, Rot, Orange, Gelb, Grün, Blaugrün, Blau, Violett und Rosa.

| Du klickst auf         | Was geschieht                                                                          |
| ---------------------- | -------------------------------------------------------------------------------------- |
| Ein Farbfeld           | Das Ausgewählte bekommt das passende Tag, `tag "blue"` im Text, und nimmt die Farbe an |
| Ein anderes Farbfeld   | Dessen Tag ersetzt das erste                                                           |
| Das gedrückte Farbfeld | Das Tag wird entfernt                                                                  |

Andere Tags, darunter `external`, bleiben, wie sie sind. Ein aus draw.io importiertes Element behält sein eigenes Aussehen und zeigt keine Farbfelder.

```diadraw example
model {
  api = container "API" tag "blue"
  db  = database "Orders DB" tag "green"
  jobs = queue "Jobs" tag "orange"
  api -> db "writes" tag "red"
  api -> jobs "queues"
}
```

Die Farben kommen aus dem Design. Ein blauer Kasten ist in einem hellen Design hellblau mit dunklem Text und in einem dunklen dunkelblau mit hellem Text.

Ein vordefinierter Stil zählt als Block für ein Tag. Er gewinnt gegen die eigenen Farben einer Art und wirkt deshalb auch bei Formen aus Bibliotheken, und er gewinnt gegen deine `*`-Blöcke und deine Blöcke für Arten. Deine eigenen Blöcke für Tags und die Blöcke, die das Ausgewählte beim Namen nennen, gewinnen weiterhin gegen ihn.

### Eigene vordefinierte Stile

Ein eigenes Design kann weitere Stile hinzufügen, mit beliebigen Schlüsseln, indem es einem Tag eine Regel gibt:

```
theme brand extends default {
  style tag "critical" { fill "#fee2e2" stroke "#b91c1c" strokeWidth 3 }
}
```

Das zugehörige Farbfeld steht hinter den neun Farben. Ein Stil, der mehr als eine Farbe festlegt, etwa `critical`, bleibt, wenn du auf eine Farbe klickst. Legt er dieselben Farben fest, wird der Klick abgelehnt, und die Statuszeile bittet dich, ihn zuerst zu entfernen.

## Das Aussehen eines Elements

Wähle ein Element aus. **Shape** unter **General** und die Einstellungen unter **Appearance** schreiben den Block, der es nennt, etwa `style shop.web { fill "#15803d" }`. [Das Aussehen eines Elements](element-look.md) beschreibt die Einstellungen, den Farbwähler und die Hinweise, woher jeder Wert kommt.

Das eigene Aussehen einer Linie steht unter **Connection style**; siehe [Linienenden und Linienstile](line-styles.md#in-der-app-auswählen).

## Gemeinsame Stile eines Elements

Wähle ein Element aus und öffne **Advanced**. Das Feld **Shared styles** nennt die Stilblöcke, die für dieses Element gelten, einen pro Zeile, in der Reihenfolge, in der sie geschrieben sind:

```
container: fill=#438dd5
tag "external": fill=#999999;dashed=1
```

Jede Zeile besteht aus einem Selektor, einem Doppelpunkt und den Schlüsseln als `key=value`, getrennt durch `;`. Wer das Feld bearbeitet, bearbeitet die Blöcke:

| Du                                                | Text                                                    |
| ------------------------------------------------- | ------------------------------------------------------- |
| änderst einen Wert                                | diese Zeile des Blocks wird neu geschrieben             |
| fügst einer Zeile einen Schlüssel hinzu           | der Schlüssel kommt ans Ende des Blocks                 |
| entfernst einen Schlüssel                         | seine Zeile im Block wird gelöscht                      |
| fügst eine Zeile hinzu, etwa `database: fill=red` | ein neuer `style`-Block nach den gezeigten Blöcken      |
| löschst eine Zeile                                | ihr Block wird gelöscht                                 |
| änderst den Selektor einer Zeile                  | der Selektor des Blocks ändert sich, sein Inhalt bleibt |

Eine Änderung hier gestaltet **jedes** Element um, für das der Block gilt, nicht nur das ausgewählte; genau dafür ist sie da. Willst du nur dieses Element ändern, verwende stattdessen [sein eigenes Aussehen](#das-aussehen-eines-elements).

### Selektoren, die das Feld annimmt

Das Feld nimmt nur Selektoren an, die für das ausgewählte Element gelten:

| Selektor                                      | Beispiel                   |
| --------------------------------------------- | -------------------------- |
| Seine Art                                     | `container`                |
| Eines seiner Tags                             | `tag "external"`           |
| Seine Art oder seine ID und eines seiner Tags | `container tag "external"` |
| Jedes Element                                 | `*`                        |
| Seine ID                                      | `shop.db`                  |

Eine Zeile mit seiner ID, etwa `shop.db: fill=#fee2e2`, gestaltet nur dieses Element, als Block im Text. Ein Schlüssel `shape` gibt ihm seinen Umriss, wie es eine Angabe `shape` tut. Diesen Block zeigt das Feld nicht: Er ist das eigene Aussehen des Elements.

Eine Zeile für eine andere Art oder für Beziehungen wird abgelehnt, und die Statuszeile sagt, warum: `style person does not apply to shop.db; edit it with nothing selected`.

## Design und Stile des Dokuments

Klicke auf eine leere Stelle der Zeichenfläche. Solange nichts ausgewählt ist, zeigt der Bereich Properties das Dokument in sechs Rubriken:

| Rubrik         | Inhalt                                                                                                                                                     |
| -------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **View**       | Was die aktuelle Ansicht zeigt und ihr [Layout](layouts.md#das-layout-auf-der-zeichenfläche-einstellen)                                                    |
| **General**    | [Titel und Beschreibung](element-properties.md#titel-und-beschreibung-des-modells) des Modells und das [Design](themes.md#ein-design-wählen) des Dokuments |
| **Appearance** | [Das Aussehen der Zeichenfläche](themes.md#das-aussehen-der-zeichenfläche): ihr Hintergrund, **Show kind text** und **Preview export**                     |
| **Styles**     | Jeder [Stilblock](#stilblöcke) des Dokuments                                                                                                               |
| **Kinds**      | Jede [Art, die du deklariert hast](#eigene-arten)                                                                                                          |
| **Advanced**   | Design und Notation dieser Ansicht und [das Design, das du deklariert hast](themes.md#ein-eigenes-design)                                                  |

**Styles**, **Kinds** und **Advanced** sind anfangs eingeklappt, und die App merkt sich, welche Rubriken du geöffnet hast.

### Stilblöcke

**Styles** hat eine Zeile für jeden Stilblock im Dokument, auch für die der Beziehungen. Eine Zeile zeigt den Selektor des Blocks und eine kurze Zusammenfassung seiner Schlüssel, etwa `fill=#438dd5`.

| Ziel                            | So geht es                                                                                            |
| ------------------------------- | ----------------------------------------------------------------------------------------------------- |
| Ändern, was ein Block gestaltet | Wähle seinen Selektor oder gib ihn ein                                                                |
| Seine Schlüssel ändern          | Öffne die Zeile mit **▸** und verwende ihre Einstellungen, dieselben wie bei einem Element            |
| Den Block entfernen             | Klicke auf **−**                                                                                      |
| Einen Block hinzufügen          | Klicke auf **Add style block**, gib der neuen Zeile einen Selektor und lege dann einen Schlüssel fest |

Ein Selektor ist `*`, `relationship`, eine Art, eine Beziehungsart wie `relationship async` oder ein Tag wie `tag "external"` oder `relationship tag "legacy"`. Eine neue Zeile wird in den Text geschrieben, sobald sie ihren ersten Schlüssel hat.

### Eigene Arten

**Kinds** hat eine Zeile für jede [Art, die das Dokument deklariert](../dsl/your-own-kinds.md), auch für Beziehungsarten. Eine Zeile zeigt den Namen der Art und eine kurze Zusammenfassung: worauf sie aufbaut, ihre Form und ihr Aussehen.

| Ziel                       | So geht es                                                                                                    |
| -------------------------- | ------------------------------------------------------------------------------------------------------------- |
| Eine Art hinzufügen        | Klicke auf **Add kind**, wähle, worauf sie aufbaut, und gib ihren Namen ein                                   |
| Eine Art umbenennen        | Überschreibe ihren Namen. Alles, was von dieser Art ist, ändert sich mit                                      |
| Ändern, was sie festlegt   | Öffne die Zeile mit **▸**: worauf sie aufbaut, ihre Form, ihre Abschnitte und ihr Aussehen                    |
| Einen Abschnitt hinzufügen | Klicke in der offenen Zeile auf **Add compartment** und gib ihm einen Namen. Danach kann er einen Titel haben |
| Eine Art entfernen         | Klicke auf **−**. Was von dieser Art ist, bekommt deren Grundlage als Art, und ihre Stilblöcke fallen weg     |

Eine neue Art steht im Text, sobald sie einen Namen hat, und dann bieten **Add shape** und das Feld **Kind** eines Elements sie an. Eine Beziehungsart baut auf `relationship`, `async` oder einer anderen Beziehungsart auf und hat weder Form noch Abschnitte.

Wenn eine Änderung nicht möglich ist, sagt die App, warum, und lässt den Text unverändert:

- Den Namen trägt schon eine andere Art (auch eine eingebaute), ein Element, eine Beziehung oder ein Szenario, oder der Text verwendet ihn schon als Art, ohne ihn zu deklarieren.
- Ein Element oder eine Beziehung hat die Art, und die Art, auf der sie aufbauen soll, passt nicht dazu.
- Eine Ansicht wählt ihre Elemente nach der Art aus, die entfernt werden soll, oder Elemente haben diese Art, und sie baut auf nichts oder auf `note` auf.
- Elemente haben Zeilen in einem Abschnitt, der wegfallen oder einen anderen Namen bekommen würde.

Eine Art aus einer [importierten Datei](../dsl/models-in-several-files.md) steht auch in der Liste und wird in jener Datei geändert.

## Eingebaute Designs

[Designs auf der Zeichenfläche](themes.md#eingebaute-designs) nennt die achtzehn eingebauten Designs, von `default` bis `terminal`, und sagt, wie du eines auswählst.

## Eine Änderung übernehmen

Ein Textfeld wird übernommen, wenn du die Eingabetaste drückst oder es nach einer Änderung verlässt, und Escape setzt es zurück. **Shared styles** mit seinen mehreren Zeilen wird übernommen, wenn du es verlässt oder Ctrl+Eingabe drückst (⌘Eingabe auf dem Mac). Eine Farbe, eine Auswahl oder ein Kontrollkästchen wirkt sofort.

Jede Änderung ist ein Rückgängig-Schritt, gemeinsam mit dem Texteditor: Ctrl+Z (⌘Z auf dem Mac) auf einer der beiden Seiten nimmt sie zurück.

## Was mit deinem Text passiert

Der Text bleibt maßgeblich, und der Bereich ändert so wenig wie möglich daran:

| Änderung                   | Im Text                                                                                         |
| -------------------------- | ----------------------------------------------------------------------------------------------- |
| Ein geänderter Wert        | Wird an Ort und Stelle neu geschrieben, Kommentare und Ausrichtung in dieser Zeile bleiben also |
| Ein entfernter Schlüssel   | Seine Zeile wird gelöscht. Ein einzeiliger Block bleibt einzeilig                               |
| Ein neuer Schlüssel        | Kommt ans Ende seines Blocks                                                                    |
| Ein neuer Block            | Kommt nach den anderen Stilblöcken oder vor `model`, wenn es keine gibt                         |
| Eine neue Design-Anweisung | Kommt nach den Deklarationen der Designs                                                        |
| Ein umbenanntes Design     | Sein Name ändert sich überall, wo der Text es nennt                                             |
| Ein entferntes Design      | Seine Zeilen verschwinden, und was es nannte, nennt nun das Design, das es erweitert            |
| Eine neue Art              | Kommt nach den anderen Arten oder über die Stilblöcke                                           |
| Eine umbenannte Art        | Ihr Name ändert sich überall, wo der Text sie nennt                                             |
| Eine entfernte Art         | Ihre Zeilen und ihre Stilblöcke fallen weg, und was sie nannte, nennt ihre Grundlage            |

Die Reihenfolge, in der du alles geschrieben hast, bleibt erhalten, egal in welcher Reihenfolge du es in einem Feld eingibst. Änderst du die Füllung des Containers im Bereich Properties, wird aus

```
style container {
  fill "#438dd5"   // brand blue
  stroke "#3c7fc0"
}
```

dies:

```
style container {
  fill "#1168bd"   // brand blue
  stroke "#3c7fc0"
}
```

## Gut zu wissen

| Worum es geht                     | Was du wissen solltest                                                                                                                                                     |
| --------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `true` und `false`                | Stehen in den Feldern als `1` und `0`, wie draw.io sie schreibt: `dashed true` ist `dashed=1`. Ein Eintrag, den du nicht änderst, behält das Wort, das du geschrieben hast |
| `;` in einem Wert                 | Nicht möglich in **Shared styles** und **Other**, wo `;` die Schlüssel trennt                                                                                              |
| Der Name einer Art                | Kein Element trägt ihn: `database = component "…"` ist ein Fehler, `style database { … }` meint also immer die Art                                                         |
| Arten, die auf einer Art aufbauen | Ein Block für die Art erreicht sie: `style container` gestaltet auch eine `kind store = container` und `style bpmn:task` auch die Benutzeraufgaben                         |
| Mehrere Blöcke mit einem Selektor | Erscheinen als mehrere Zeilen. Wo sie denselben Schlüssel festlegen, gewinnt der spätere                                                                                   |
| Wo es das gibt                    | Web-App und Desktop-App                                                                                                                                                    |

### Pools und Lanes

Pools und Lanes werden aufgrund ihrer Art als Bahnen gezeichnet. Ein `bpmn:pool` oder eine `bpmn:lane` trägt den Namen an der linken Seite, wie BPMN-Werkzeuge es zeichnen, und `style bpmn:pool { horizontal true }` setzt ihn nach oben.

Eine Lane, die ein automatisches Layout platziert, ist ein Band quer zum Fluss. Ihr Name steht deshalb dort, wo der Fluss Platz lässt: an der Seite, wenn der Fluss nach rechts geht, und oben, wenn er nach unten geht.

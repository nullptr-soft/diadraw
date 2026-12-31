# Flussdiagramme auf der Zeichenfläche zeichnen

Die Bibliothek flowchart gibt einem Flussdiagramm seine Symbole: Dokumente, Bänder, manuelle Vorgänge, Schleifen, vordefinierte Prozesse und Kommentare, insgesamt 27 Arten. In der Web-App und in der Desktop-App fügst du sie hinzu, füllst eine Schleife oder einen vordefinierten Prozess mit Schritten und heftest Kommentare an, alles ohne zu tippen.

```diadraw example
import "flowchart" as fc

model {
  order = fc:document "Order"
  check = decision "In stock?"
  each = fc:loop "For each line" {
    pick = process "Pick"
    pack = fc:manual "Pack"
    pick -> pack
  }
  bill = fc:predefined "Bill"
  remark = fc:comment "Ask the warehouse"
  order -> check
  check -> each "yes"
  each -> bill
  remark -[fc:annotates]-> check
}

view main {
  include *
}
```

| Ziel                                                               | So geht es                                                  | Was geschrieben wird                 |
| ------------------------------------------------------------------ | ----------------------------------------------------------- | ------------------------------------ |
| Ein Symbol hinzufügen                                              | Wähle es in **Add shape**                                   | `loop1 = fc:loop "New loop"`         |
| Ändern, was ein Schritt ist                                        | Wähle einen anderen Wert für **Kind** im Bereich Properties | `ship = fc:document "Ship"`          |
| Schritte in eine Schleife oder einen vordefinierten Prozess setzen | Wähle das Element aus und dann **Diagram ▸ Open inside**    | `view each of each`, beim ersten Mal |
| Einen Kommentar an einen Schritt heften                            | Zieh eine Linie zwischen den beiden                         | `remark -[fc:annotates]-> check`     |

[Die Bibliothek flowchart](../libraries/flowchart.md) nennt ihre Arten und was jede zeichnet.

## Ein Symbol hinzufügen

**Add shape** in der Leiste über der Zeichenfläche öffnet die Liste dessen, was du hinzufügen kannst. Von der Zeichenfläche aus öffnet ⇧A sie.

![Add shape in der Web-App mit ausgewählter Bibliothek Flowchart: ihre Arten nach Gruppen, jede mit einem kleinen Bild](images/add-shape.png)

| Teil der Liste                 | Inhalt                                                                                            |
| ------------------------------ | ------------------------------------------------------------------------------------------------- |
| Die Namen auf der linken Seite | **Common shapes**, dann jede eingebaute Bibliothek: **Flowchart**, **UML**, **ER**, **BPMN**…     |
| **Common shapes**              | Die eingebauten Arten, darunter `process`, `decision`, `start` und `end`                          |
| **Flowchart**                  | Die Arten der Bibliothek in vier Gruppen: Operations, Data and media, Flow control und Annotation |
| Das Suchfeld                   | Durchsucht alle Bibliotheken auf einmal, nach Name, Art, Bibliothek, Gruppe oder Schlüsselwort    |

Klicke auf eine Art, um sie hinzuzufügen: Die Liste schließt sich, und das neue Symbol ist auf der Zeichenfläche ausgewählt. Die **Eingabetaste** im Suchfeld fügt den ersten Treffer hinzu. Beim nächsten Mal öffnet sich die Liste bei der zuletzt verwendeten Bibliothek.

### Was dabei geschrieben wird

Das neue Element kommt ins Modell und auch in die Ansicht, wenn diese ihre Elemente aufzählt. Das erste Symbol eines Flussdiagramms bringt den `import` der Bibliothek mit:

```
import "flowchart" as fc

model {
  loop1 = fc:loop "New loop"
}
```

Undo nimmt beides in zwei Schritten zurück. Welchen Namen die Bibliothek bekommt, hängt vom Dokument ab:

| Das Dokument                              | Eine neue Schleife ist                      |
| ----------------------------------------- | ------------------------------------------- |
| Importiert die Bibliothek flowchart nicht | `fc:loop`, mit `import "flowchart" as fc`   |
| Ebenso, und `fc` benennt schon etwas      | `fc2:loop`, mit `import "flowchart" as fc2` |
| Enthält `import "flowchart" as f`         | `f:loop`                                    |
| Enthält `import "flowchart"`              | `flowchart:loop`                            |

`fc` benennt etwas, wenn ein Element, eine benannte Linie, ein Szenario, eine deklarierte Art oder eine andere Bibliothek so heißt.

## Eine Art ändern

Wähle einen Schritt aus und tippe oder wähle eine andere Art im Feld **Kind**, unter **General** im Bereich [Properties](panels.md#der-bereich-properties). Das Feld bietet die eingebauten Arten an und die der Bibliotheken, die das Dokument importiert.

Auch eine Linie hat eine Art. Ihr Feld **Kind** steht unter **Advanced** im Bereich Properties der Linie:

| Die Art der Linie | Wie die Linie gezeichnet wird  |
| ----------------- | ------------------------------ |
| `fc:transport`    | Mit doppelter Pfeilspitze      |
| `fc:link`         | Mit einem Zickzack             |
| `fc:deferred`     | Gepunktet                      |
| `fc:jump`         | Mit einem Querstrich am Anfang |

Leere das Feld, und die Linie ist wieder eine einfache Flusslinie.

## Schritte in einer Schleife oder einem vordefinierten Prozess

Eine Schleife (`fc:loop`) enthält die Schritte, die sie wiederholt, und ein vordefinierter Prozess (`fc:predefined`) die Schritte seines Unterprogramms. Das Diagramm zeichnet die beiden verschieden:

| Das Symbol                 | In einer Ansicht des ganzen Diagramms                                      |
| -------------------------- | -------------------------------------------------------------------------- |
| Eine Schleife              | Ihre Grenzen am Anfang und am Ende, dazwischen ihre Schritte               |
| Ein vordefinierter Prozess | Nur der Prozess. Seine Schritte zeichnet eine Ansicht des Prozesses selbst |

Um Schritte hinzuzufügen, wähle die Schleife oder den Prozess aus und dann **Diagram ▸ Open inside**. Die Zeichenfläche zeigt die Ansicht dieses Elements. Beim ersten Mal schreibt sie eine, die nach dem Element benannt ist:

```
view each of each {
  include *
}
```

| In dieser Ansicht                          | Was geschieht                                                                    |
| ------------------------------------------ | -------------------------------------------------------------------------------- |
| **Add shape**                              | Fügt den Schritt innerhalb des Elements hinzu                                    |
| Noch ist nichts darin                      | Die Statuszeile warnt, dass die Ansicht nichts zeigt                             |
| Der Name der Ansicht, rechts in der Leiste | Listet die Ansichten auf: Wähle die Hauptansicht, um das ganze Diagramm zu sehen |

In der Hauptansicht fügt Add shape einen Schritt neben der Schleife hinzu, ob sie ausgewählt ist oder nicht.

**Open inside** funktioniert bei jedem Element, das andere enthalten kann, auch bei einem einfachen `process` und einem System. Bei einem, das es nicht kann, etwa einer Entscheidung, einem Dokument oder einem Kommentar, ist es ausgegraut.

## Einen Kommentar anheften

Zieh eine Linie zwischen einem Kommentar (`fc:comment` oder einer eigenen Art, die darauf aufbaut) und einem Schritt, von welcher Seite du willst:

- Zieh den runden Griff rechts am ausgewählten Element auf das andere;
- oder wähle **Connect** in der Leiste bei der Auswahl und klicke dann auf das andere.

Die Linie wird zur Verbindung des Kommentars, gestrichelt und ohne Pfeilspitzen. Geschrieben wird sie vom Kommentar aus, egal in welche Richtung du sie gezogen hast:

```
remark -[fc:annotates]-> check
```

Jede andere Linie zwischen Symbolen eines Flussdiagramms ist eine einfache Flusslinie (`->`). Zwei Bibliotheken wählen die Art einer Linie genauso: [ER-Diagramme](er-diagrams.md#linien-zwischen-entitäten) und UML bei [einer Schnittstelle und dem Element, von dem sie bereitgestellt wird](relationships.md#endpunkte-und-ports).

Eine Bibliothek sagt in `connects` ihres Manifests, welche Arten jede ihrer Linienarten verbindet ([Beziehungsarten im Manifest](../libraries/relationships.md#auf-der-zeichenfläche-gezogene-linien)).

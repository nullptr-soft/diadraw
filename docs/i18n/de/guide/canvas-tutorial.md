# Tutorial auf der Zeichenfläche

In diesem Tutorial zeichnest du mit der Maus einen kleinen Onlineshop: wer ihn nutzt, woraus er besteht und wie seine Teile miteinander reden. Du tippst nur die Beschriftungen. Neben der Zeichenfläche schreibt DiaDraw das Diagramm als Text.

Öffne [die Web-App](https://nullptr-soft.github.io/diadraw/app/) oder die Desktop-App und wähle **File ▸ New** für ein leeres Diagramm.

## 1. Füge zwei Kästen hinzu

1. Klicke auf **Add shape** und wähle **person**.
2. Doppelklicke auf die Figur, tippe `Customer` und drücke die Eingabetaste.
3. Füge auf dieselbe Weise ein **system** hinzu und nenne es `Shop`.

![Customer und Shop nebeneinander auf der Zeichenfläche und die zwei Textzeilen, die sie deklarieren](images/tutorial-shapes.png)

Jede Form ist eine Textzeile. `person1` ist der Name, den die Zeichenfläche der Figur gegeben hat, damit der übrige Text ihn verwenden kann, und `"Customer"` ist die Beschriftung, die du getippt hast:

```
  person1 = person "Customer"
```

## 2. Verbinde sie

1. Klicke auf `Customer`. An der rechten Seite erscheint ein runder Griff.
2. Ziehe diesen Griff (1) auf `Shop` (2) und lass los.

![Customer ausgewählt, mit 1 am runden Griff und 2 neben Shop](images/tutorial-connect.png)

`Shop` rückt unter `Customer`: Das Layout folgt den Pfeilen, und du musstest nichts platzieren. Auch im Text steht die Linie, als `person1 -> system1`.

## 3. Sag, was die Linie bedeutet

Doppelklicke auf die Linie, tippe `buys from` und drücke die Eingabetaste.

![Die Beschriftung "buys from" wird auf der Linie zwischen Customer und Shop getippt](images/tutorial-label.png)

## 4. Sieh in den Shop hinein

1. Klicke auf `Shop` und wähle **Diagram ▸ Open inside**. Die Zeichenfläche ist leer, und die Statuszeile warnt davor, bis der Shop einen Teil hat.
2. Füge einen **container** hinzu und nenne ihn `Web app`.
3. Füge noch einen hinzu und nenne ihn `API`.
4. Füge eine **database** hinzu und nenne sie `Orders DB`.

![Das Innere des Shops: Web app, API und Orders DB in einer Reihe, in der Ansicht system1](images/tutorial-inside.png)

Du hast jetzt zwei Ansichten eines Modells. Die Liste rechts über der Zeichenfläche sagt, welche du siehst. Wähle dort `default`, um das ganze Diagramm mit den Teilen im Shop zu sehen, und `system1`, um zurückzukommen.

Verbinde die Teile wie in Schritt 2: `Web app` mit `API` und `API` mit `Orders DB`.

## 5. Verschiebe einen Kasten

Ziehe `Orders DB` rechts neben `API`. Eine rote Linie zeigt, wann beide auf einer Höhe sind.

![Orders DB auf dem Weg rechts neben API, mit einer roten Linie durch die Mitte beider](images/tutorial-move.png)

Beim Loslassen wird der Platz des Kastens in diese Ansicht geschrieben, bei dir mit anderen Zahlen:

```
  pin system1.database1 at 200, 89
```

Halte beim Ziehen die Wahltaste gedrückt (Alt unter Windows und Linux), und statt Zahlen wird eine Regel geschrieben: hier `align system1.container2 system1.database1`, die beide auf einer Höhe hält. [Kästen verschieben](moving.md#nach-den-nachbarn-ausrichten) nennt die anderen.

## 6. Gib ihm eine Farbe

1. Klicke auf `Orders DB` und öffne **Properties** mit der Schaltfläche am rechten Ende der Leiste über der Zeichenfläche.
2. Klicke unter **Appearance** auf die Farbe neben **Fill** und wähle **Orange**.

![Orders DB ausgewählt und die Farben, die Fill im Bereich Properties anbietet](images/tutorial-colour.png)

Die Farbe kommt in einen `style`-Block am Anfang des Textes und gilt deshalb in jeder Ansicht.

## Was du gezeichnet hast

Das ist das ganze Dokument, wie es die Ansicht `default` zeigt:

```diadraw example
style system1.database1 {
  fill "#f97316"
}

model {
  person1 = person "Customer"
  system1 = system "Shop" {
    container1 = container "Web app"
    container2 = container "API"
    database1 = database "Orders DB"
  }
  person1 -> system1 "buys from"
  system1.container1 -> system1.container2
  system1.container2 -> system1.database1
}

view default {
  include *
}

view system1 of system1 {
  include *
  pin system1.database1 at 200, 89
}
```

Speichere es mit **File ▸ Save** oder mach mit [**File ▸ Export**](exporting.md) ein Bild daraus.

## Wie es weitergeht

| Ziel                                             | Lies                                                                                                                   |
| ------------------------------------------------ | ---------------------------------------------------------------------------------------------------------------------- |
| Denselben Shop durch Schreiben bauen             | [Das Tutorial](https://nullptr-soft.github.io/diadraw/de/learn/tutorial/), das bis zu einem Sequenzdiagramm weitergeht |
| In der App eine Funktion nach der anderen lernen | [Die Tutorials der App](tutorials.md), unter **Help ▸ Tutorials**                                                      |
| `person1` und den anderen eigene Namen geben     | [Ein Element umbenennen](renaming.md)                                                                                  |
| Einen anderen Diagrammtyp zeichnen               | [Flussdiagramme](flowcharts.md), [UML](uml.md), [Sequenzdiagramme](sequence-diagrams.md) oder [BPMN](bpmn-diagrams.md) |

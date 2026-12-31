# BPMN-Diagramme

Ein BPMN-Diagramm zeigt Schritt für Schritt, wer in einem Prozess was tut. Seine Symbole kommen aus der Bibliothek `bpmn`, mit einer Art für jedes.

```diadraw example
import "bpmn"

model {
  received = bpmn:start "Order received" trigger message
  check = bpmn:usertask "Check stock"
  ok = bpmn:exclusive "In stock?"
  ship = bpmn:servicetask "Ship"
  sorry = bpmn:sendtask "Apologise"
  done = bpmn:end "Done"

  received -> check
  check -> ok
  ok -> ship "yes"
  ok -> sorry "no" default true
  ship -> done
  sorry -> done
}

view process {
  include *
  layout direction right
}
```

## Die Symbole

| Was du zeichnest                | Schreibe                                                                                                  |
| ------------------------------- | --------------------------------------------------------------------------------------------------------- |
| Anfang und Ende                 | `bpmn:start "Order received"`, `bpmn:end "Done"`                                                          |
| Eine Aufgabe                    | `bpmn:task "Pack"`, oder `bpmn:usertask` für eine Person, `bpmn:servicetask` für ein Programm und weitere |
| Die Wahl eines Weges            | `bpmn:exclusive "In stock?"`                                                                              |
| Wege, die nebeneinander laufen  | `bpmn:parallel ""`, eines zum Teilen und eines zum Zusammenführen                                         |
| Ein Prozess im Prozess          | `bpmn:subprocess "Pay" { … }`                                                                             |
| Ein Dokument, ein Datenspeicher | `bpmn:dataobject "Invoice"`, `bpmn:datastore "Orders"`                                                    |
| Eine Anmerkung                  | `bpmn:annotation "Within a day"`                                                                          |

Was BPMN in ein Symbol zeichnet, ist ein Wort nach seinem Namen: `trigger message` an einem Ereignis ist ein Umschlag, `trigger timer` eine Uhr, `loop parallel` an einer Aufgabe drei Striche.

[Die Bibliothek bpmn](../libraries/bpmn.md) beschreibt den Rest der 41 Arten und jedes solche Wort.

## Die Linien

| Was du zeichnest                     | Schreibe                                 |
| ------------------------------------ | ---------------------------------------- |
| Die Reihenfolge der Schritte         | `check -> ok`                            |
| Der Weg, wenn kein anderer passt     | `ok -> sorry "no" default true`          |
| Eine Nachricht an einen anderen Pool | `order -[bpmn:messageflow]-> seller`     |
| Das Dokument eines Schritts          | `invoice -[bpmn:dataassociation]-> bill` |

## Pools, Lanes und angeheftete Ereignisse

| Was du zeichnest                   | Schreibe                                              |
| ---------------------------------- | ----------------------------------------------------- |
| Ein Pool mit seinen Schritten      | `shop = bpmn:pool "Web shop" { … }`                   |
| Eine Lane                          | `sales = bpmn:lane "Sales"`, im Pool                  |
| Die Lane, in der ein Schritt liegt | `in sales` am Ende der Zeile des Schritts             |
| Ein Ereignis am Rand einer Aufgabe | `late = bpmn:boundary "2 days" on ship trigger timer` |

Mit `layout direction right` liegen die Lanes übereinander, so wie BPMN-Werkzeuge sie zeichnen.

DiaDraw setzt ein Ereignis nicht von selbst an den Rand seiner Aufgabe. Zeichne den Prozess dafür von Hand in einer [festen Ansicht](fixed-views.md).

## Auf der Zeichenfläche

| Ziel                                     | So geht es                                                                                     |
| ---------------------------------------- | ---------------------------------------------------------------------------------------------- |
| Ein Symbol hinzufügen                    | **Add shape**, dann **BPMN**. Die Arten stehen in Gruppen wie Activities und Gateways          |
| Ändern, was ein Symbol ist               | Wähle es aus und dann einen anderen Wert für **Kind** im Bereich Properties                    |
| Einen Auslöser oder eine Schleife setzen | Wähle das Element aus und schreibe `trigger timer` in das Feld **Facts** im Bereich Properties |
| Zwei Schritte verbinden                  | Zieh den runden Griff des einen auf den anderen                                                |

## Weiter

- Unter **File ▸ Examples… ▸ BPMN** gibt es [zwei Prozesse](examples.md#bpmn) mit Pools und Lanes.
- [Import und Export](import-export.md#bpmn-dmn-und-cmmn) liest eine `.bpmn`-Datei und schreibt sie auch wieder.

# Die Bibliothek bpmn

`import "bpmn"` gibt dir die Elemente von BPMN 2.0, je eine Art für jedes. Was BPMN als Zeichen darstellt, ist ein Fakt, den das Element angibt: `trigger timer`, `loop parallel`. Version 1.1.0 hat 41 Arten, 4 Beziehungsarten und 2 Fragmente.

```diadraw example
import "bpmn"

model {
  received = bpmn:start "Order received" trigger message
  check = bpmn:usertask "Check stock" loop parallel
  ok = bpmn:exclusive "In stock?"
  ship = bpmn:servicetask "Ship"
  sorry = bpmn:sendtask "Apologise"
  done = bpmn:end "Done"
  received -> check
  check -> ok
  ok -> ship "yes" condition "in stock"
  ok -> sorry "no" default true
  ship -> done
  sorry -> done
}

view process {
  include *
}
```

## Alle Arten

[Alle Arten der Bibliothek bpmn](../../assets/builtin/bpmn/diadraw-library.json)

### Alle Arten von Linien

[Alle Arten von Linien der Bibliothek bpmn](../../assets/builtin/bpmn/diadraw-library.json#relationships)

## Arten

| Gruppe             | Arten                                                                     |
| ------------------ | ------------------------------------------------------------------------- |
| Aktivitäten        | `task`, sieben darauf aufbauende typisierte Aufgaben und `callactivity`   |
| Teilprozesse       | `subprocess` und drei darauf aufbauende Arten, zum Beispiel `transaction` |
| Ereignisse         | `start`, `catch`, `throw`, `boundary` und `end`, aufbauend auf `event`    |
| Gateways           | Fünf, zum Beispiel `exclusive` und `parallel`, aufbauend auf `gateway`    |
| Daten              | Vier aufbauend auf `data`, zum Beispiel `dataobject`, und `message`       |
| Artefakte          | `annotation` und `group`                                                  |
| Bahnen (Swimlanes) | `pool` und `lane`                                                         |
| Choreografien      | `choreographytask`, `subchoreography` und `callchoreography`              |
| Konversationen     | `conversation` und zwei darauf aufbauende Arten                           |

Das sind die Gruppen, unter denen die Apps die Arten auflisten. Die Sprachreferenz führt jeden Namen auf, mit den Teilprozessen bei den Aktivitäten ([Arten der eingebauten Bibliotheken](../dsl/built-in-library-kinds.md#bpmn)), und sagt, was aus welchem Fakt gezeichnet wird ([Was die eingebauten Bibliotheken zeichnen](../dsl/library-drawings.md#bpmn)).

Eine Art, die auf einer anderen aufbaut, übernimmt deren Fakten, daher hat ein `usertask` das `loop` einer Aufgabe. Die Notation besteht aus eigenen Zeichnungen, zusammengesetzt aus den 65 Teilen der Bibliothek.

`event`, `gateway` und `data` geben `abstract: true` an. Kein Element ist eines davon:

```text
"bpmn:event" is what other kinds are built on; write one of them: bpmn:start, bpmn:catch,
bpmn:throw, bpmn:boundary or bpmn:end
```

## Die Fakten einer Aktivität

| Fakt           | Werte                                        | Unten im Kasten gezeichnet                                      |
| -------------- | -------------------------------------------- | --------------------------------------------------------------- |
| `loop`         | `none`, `standard`, `parallel`, `sequential` | Ein Schleifenpfeil, senkrechte Striche oder waagerechte Striche |
| `compensation` | `true` oder `false`                          | Ein Rückspulzeichen                                             |

Ein `task`, ein `subprocess`, ein `callactivity` und die darauf aufbauenden Arten nehmen beide an. Die drei Choreografiearten nehmen `loop` an.

`calls` sagt, was eine Aufrufart aufruft. Der erste Wert ist der, den sie ohne den Fakt hat:

| Art                | Werte von `calls`                                                             |
| ------------------ | ----------------------------------------------------------------------------- |
| `callactivity`     | `process`, `task`, `usertask`, `manualtask`, `scripttask`, `businessruletask` |
| `callchoreography` | `choreography`, `choreographytask`                                            |
| `callconversation` | `conversation`, `collaboration`                                               |

Ein `process`, eine `choreography` und eine `collaboration` werden mit einem Plus gezeichnet.

## Die Fakten eines Ereignisses

`trigger` ist das Zeichen im Ring eines Ereignisses. Jede Ereignisart hat eigene Werte, und der erste ist der, den sie ohne den Fakt hat:

| Art        | Werte von `trigger`                                                                                                          |
| ---------- | ---------------------------------------------------------------------------------------------------------------------------- |
| `start`    | `none`, `message`, `timer`, `conditional`, `signal`, `multiple`, `parallelmultiple`, `error`, `escalation`, `compensation`   |
| `catch`    | `message`, `timer`, `conditional`, `link`, `signal`, `multiple`, `parallelmultiple`                                          |
| `throw`    | `none`, `message`, `escalation`, `compensation`, `link`, `signal`, `multiple`                                                |
| `boundary` | `message`, `timer`, `escalation`, `error`, `cancel`, `compensation`, `conditional`, `signal`, `multiple`, `parallelmultiple` |
| `end`      | `none`, `message`, `escalation`, `error`, `cancel`, `compensation`, `signal`, `terminate`, `multiple`                        |

Ein `start` und ein `boundary` nehmen auch `interrupting` an. Mit `interrupting false` ist der Ring gestrichelt.

Ein `boundary` wird mit `on` und seiner Aktivität geschrieben. Das sagt, wozu es gehört, aber den Platz bestimmt weiterhin die Ansicht ([Angehängte Elemente](../dsl/attached-elements.md)).

## Weitere Fakten

| Fakt                 | Arten                                   | Was er sagt                                                          |
| -------------------- | --------------------------------------- | -------------------------------------------------------------------- |
| `instantiate`        | `receivetask`, `eventbased`             | Es startet eine neue Prozessinstanz                                  |
| `parallel`           | `eventbased`                            | Ein startendes Gateway wartet auf alle seine Ereignisse              |
| `collection`         | `dataobject`, `datainput`, `dataoutput` | Es ist eine Sammlung: drei Striche                                   |
| `state`              | `dataobject`, `datainput`, `dataoutput` | Sein Zustand, unter dem Namen gezeichnet: `[paid]`                   |
| `multiple`           | `pool`                                  | Viele Teilnehmer derselben Art: drei Striche                         |
| `party`, `initiator` | Die drei Choreografiearten              | Die Pools in ihren Bändern und der, dessen Band nicht schattiert ist |

`party` wird für jeden Pool einmal geschrieben: `party buyer party seller` ([Fakten einer Art](../dsl/kind-facts.md)).

## Linien

Ein einfaches `->` zwischen Flussknoten ist ein Sequenzfluss. Die Bibliothek gibt ihm zwei Fakten ([Einfache Linien](relationships.md#einfache-linien)):

| Fakt            | Gezeichnet als                                                             |
| --------------- | -------------------------------------------------------------------------- |
| `condition "…"` | Eine kleine Raute am Anfang eines Flusses, der von einer Aktivität ausgeht |
| `default true`  | Ein Schrägstrich quer über den Anfang des Flusses                          |

Die vier Beziehungsarten:

| Art                | Gezeichnet als                                                  |
| ------------------ | --------------------------------------------------------------- |
| `messageflow`      | Gestrichelt, von einem leeren Kreis zu einer leeren Pfeilspitze |
| `association`      | Gepunktet                                                       |
| `dataassociation`  | Gepunktet, mit einer offenen Pfeilspitze                        |
| `conversationlink` | Eine dicke Linie                                                |

Zwei davon nehmen einen Fakt an:

- Ein `messageflow` nennt die `message`, die er transportiert, eine `bpmn:message`.
- Eine `association` sagt `towards none`, `towards target` oder `towards both` und bekommt dadurch ihre Pfeilspitzen. Die Art gibt `twoWay: "towards both"` an ([Fakten](relationships.md#fakten)).

## Fragmente

| Fragment            | Was es ergänzt                                                                                  |
| ------------------- | ----------------------------------------------------------------------------------------------- |
| Approval loop       | Einen Start durch eine Nachricht, eine Prüfaufgabe und ein exklusives Gateway, das zurückführt  |
| Task with a timeout | Eine Benutzeraufgabe mit einem angehefteten Zeitereignis, das zu einer Eskalationsaufgabe führt |

## Import und Export

| Was                  | Was es tut                                                                                       |
| -------------------- | ------------------------------------------------------------------------------------------------ |
| Der BPMN-Import      | Schreibt diese Arten und ihre Fakten und behält jede ID als `prop "bpmn.id"`                     |
| Der BPMN-Export      | Schreibt die Arten und Fakten als Elemente und Attribute von BPMN zurück                         |
| Der draw.io-Import   | Liest die BPMN-Palette von draw.io als diese Arten: ihre Zeichen als Fakten, ihre Lanes als `in` |
| Die Zuordnung `bpmn` | Hält die Art für jeden der 39 BPMN-Elementtypen fest, zum Beispiel `userTask`                    |

## Namen vor Version 1.1

Vor Version 1.1 hatte die Bibliothek für jedes Zeichen eine Form, zum Beispiel `user_task` und `start_event_timer`, und eine Linie `message`. Ihr `renamed` führt 140 solche Arten und 2 Beziehungsarten auf, sodass ein alter Name ein Fehler ist, der sagt, was du schreiben musst ([Umbenannte Arten](manifest.md#umbenannte-arten)):

```text
"bpmn:user_task" was renamed: write bpmn:usertask
```

[Der Code von DiaDraw](../guide/code.md#bibliotheken-die-ein-skript-schreibt) sagt, welches Skript die Bibliothek schreibt.

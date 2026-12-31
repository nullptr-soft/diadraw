# Die Bibliothek cmmn

`import "cmmn"` gibt dir die Arten für die Fallmodelle von CMMN 1.1. Was CMMN als Dekorator zeichnet, ist ein Fakt, den das Planelement angibt: `required true`, `manual true`. Version 1.0.0 hat 16 Arten, 3 Beziehungsarten und ein Fragment.

```diadraw example
import "cmmn"

model {
  claim = cmmn:caseplan "Claim" {
    review = cmmn:humantask "Review claim"
    call = cmmn:humantask "Call the customer" discretionary true blocking false
    pay = cmmn:processtask "Pay claim" required true manual true
    closed = cmmn:milestone "Claim closed"
    form = cmmn:casefileitem "Claim form"
  }
  claim.review -[cmmn:planning]-> claim.call
}

view case {
  include *
  layout direction right
}
```

## Alle Arten

[Alle Arten der Bibliothek cmmn](../../assets/builtin/cmmn/diadraw-library.json)

### Alle Arten von Linien

[Alle Arten von Linien der Bibliothek cmmn](../../assets/builtin/cmmn/diadraw-library.json#relationships)

## Arten

| Art                               | Gezeichnet als                                              |
| --------------------------------- | ----------------------------------------------------------- |
| `caseplan`                        | Ein Kasten mit dem Namen des Falls auf einem Reiter darüber |
| `stage`                           | Ein Kasten mit abgeschnittenen Ecken                        |
| `planfragment`                    | Ein gestrichelter abgerundeter Kasten                       |
| `task`                            | Ein abgerundeter Kasten                                     |
| `milestone`                       | Ein Kasten mit runden Enden                                 |
| `eventlistener`                   | Ein doppelter Kreis                                         |
| `casefileitem`                    | Ein Blatt mit umgeknickter Ecke                             |
| `entrycriterion`, `exitcriterion` | Eine leere Raute und eine gefüllte Raute                    |
| `annotation`                      | Sein Text neben einer offenen Klammer                       |

Sechs weitere Arten bauen auf `task` oder auf `eventlistener` auf, jede mit einem eigenen Zeichen:

| Art                  | Gezeichnet als                                                          |
| -------------------- | ----------------------------------------------------------------------- |
| `humantask`          | Eine Aufgabe mit einer Figur oder, bei `blocking false`, mit einer Hand |
| `processtask`        | Eine Aufgabe mit einem Chevron                                          |
| `casetask`           | Eine Aufgabe mit einem Ordner                                           |
| `decisiontask`       | Eine Aufgabe mit einer Tabelle                                          |
| `timereventlistener` | Ein Ereignis-Listener mit einer Uhr                                     |
| `usereventlistener`  | Ein Ereignis-Listener mit einer Figur                                   |

Ein Kriterium wird mit `on` und dem Planelement geschrieben, das es bewacht. Das sagt, wozu es gehört, aber den Platz bestimmt weiterhin die Ansicht ([Angehängte Elemente](../dsl/attached-elements.md)).

## Fakten

| Fakt            | Angegeben von                                     | Gezeichnet als             |
| --------------- | ------------------------------------------------- | -------------------------- |
| `discretionary` | Einer Aufgabe oder einer Phase                    | Ein gestrichelter Umriss   |
| `required`      | Einer Aufgabe, einer Phase oder einem Meilenstein | `!`                        |
| `repetition`    | Einer Aufgabe, einer Phase oder einem Meilenstein | `#`                        |
| `manual`        | Einer Aufgabe oder einer Phase                    | Ein Wiedergabedreieck      |
| `autocomplete`  | Einer Phase oder dem Fallplan                     | Noch nicht gezeichnet      |
| `blocking`      | Einer menschlichen Aufgabe                        | `false` zeichnet eine Hand |
| `condition "…"` | Einem Kriterium                                   | Nicht gezeichnet           |

Eine Aufgabe ist hier `task` oder eine darauf aufbauende Art. Eine Aufgabe und ein Meilenstein zeichnen ihre Dekoratoren. Eine Phase und der Fallplan zeichnen ihre noch nicht, daher zeigen `required`, `repetition` und `manual` an einer Phase nichts.

## Linien

| Art           | Gezeichnet als  | Von wo nach wo                                                                         |
| ------------- | --------------- | -------------------------------------------------------------------------------------- |
| `onpart`      | Strichpunktiert | Von einem Planelement oder einem Element der Fallakte zu dem Kriterium, das es auslöst |
| `planning`    | Gestrichelt     | Von einer menschlichen Aufgabe zu einem diskretionären Element, das sie anbietet       |
| `association` | Gepunktet       | Von einer Anmerkung zu dem, worum es darin geht                                        |

Keine davon hat eine Pfeilspitze. Ein `onpart` gibt in `event` das Ereignis an, auf das es wartet. Hier beginnt das Bezahlen, sobald die Prüfung abgeschlossen ist:

```
reviewed = cmmn:entrycriterion on pay
review -[cmmn:onpart]-> reviewed event complete
```

`event` nimmt die Standardereignisse von CMMN an: `complete`, `occur`, `start`, `terminate` und 19 weitere.

## Das Fragment

„Task started by another“ fügt zwei menschliche Aufgaben hinzu. Die zweite hat ein Eintrittskriterium, das die erste auslöst, wenn sie abgeschlossen ist.

## Import

Der CMMN-Import schreibt diese Arten, mit der ID jedes Elements als `prop "cmmn.id"`:

- Ein Dekorator wird als sein Fakt geschrieben, zum Beispiel `blocking false`.
- Das Kriterium eines Wächters (Sentry) wird mit `on` und seinem Planelement geschrieben und jeder seiner „on“-Teile als Linie `onpart` mit ihrem `event`.

DiaDraw hat keinen CMMN-Export.

[Der Code von DiaDraw](../guide/code.md#bibliotheken-die-ein-skript-schreibt) sagt, welches Skript die Bibliothek schreibt.

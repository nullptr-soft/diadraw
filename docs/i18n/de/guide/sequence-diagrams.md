# Sequenzdiagramme

Ein Sequenzdiagramm zeigt, wer wem in welcher Reihenfolge welche Nachricht schickt. In DiaDraw ist es ein `scenario`, also eine Liste von Schritten im Modell, und eine Ansicht, die es zeichnet.

```diadraw example
model {
  user = person "Shopper"
  web = container "Web shop"
  pay = system "Payments"

  checkout = scenario "Check out" {
    user -> web "Pay now"
    activate web
    web -> pay "charge(card)"
    alt "accepted" {
      pay --> web "paid"
      web --> user "Thank you"
    } else "declined" {
      pay --> web "declined"
      web --> user "Try another card"
    }
    deactivate web
  }
}

view checkout of checkout {
  autonumber
}
```

Die Kästen gehören zum Modell. Dasselbe `web` kann also in einer C4-Ansicht und in vielen Szenarien stehen.

## Die Schritte

| Was du zeichnest                                 | Schreibe                                             |
| ------------------------------------------------ | ---------------------------------------------------- |
| Ein Aufruf                                       | `user -> web "Pay now"`                              |
| Eine Nachricht, auf deren Antwort niemand wartet | `web ->> mail "receipt"`                             |
| Eine Antwort                                     | `web --> user "Thank you"`                           |
| Ein Balken, solange jemand beschäftigt ist       | `activate web` und später `deactivate web`           |
| Eine Entscheidung                                | `alt "accepted" { … } else "declined" { … }`         |
| Etwas, das geschehen kann                        | `opt "has a coupon" { … }`                           |
| Eine Wiederholung                                | `loop "for each line" { … }`                         |
| Gleichzeitiges                                   | `par "stock" { … } else "mail" { … }`                |
| Eine Notiz                                       | `note "sent within a minute" right of web`           |
| Eine Linie quer durch das Diagramm               | `divider "Later"`                                    |
| Ein Teilnehmer, der später dazukommt             | `web -> new session "open"`, mit `session` im Modell |

Alle Schritte, auch die, die nur UML verwendet, stehen unter [Szenarien](../dsl/scenarios.md).

## Die Ansicht

| Ziel                                                    | Schreibe in die Ansicht |
| ------------------------------------------------------- | ----------------------- |
| Die Nachrichten nummerieren                             | `autonumber`            |
| Die Reihenfolge der Lebenslinien wählen                 | `order user web pay`    |
| Einen Teilnehmer weglassen                              | `exclude pay`           |
| Stattdessen nummerierte Linien zwischen Kästen zeichnen | `layout layered`        |

## Auf der Zeichenfläche

| Ziel                             | So geht es                                                                                       |
| -------------------------------- | ------------------------------------------------------------------------------------------------ |
| Ein neues beginnen               | Wähle **New sequence diagram…** in der Liste der Ansichten                                       |
| Eine Nachricht hinzufügen        | Zieh von einer Lebenslinie zu einer anderen                                                      |
| Einen anderen Schritt hinzufügen | **Add…** im Bereich **Steps** unter Properties                                                   |
| Einen Schritt verschieben        | Zieh ihn nach oben oder unten                                                                    |
| Eine Nachricht ändern            | Tippe in ihrer Zeile im Bereich Steps                                                            |
| Die Nachrichten nummerieren      | Klicke auf eine leere Stelle der Zeichenfläche und setze das Häkchen bei **Number the messages** |

[Die Schritte eines Sequenzdiagramms bearbeiten](scenario-steps.md) beschreibt den Bereich.

## Weiter

- **File ▸ Examples… ▸ UML ▸ Sequence checkout** ist [ein größeres](examples.md#uml).
- [Import und Export](import-export.md) liest die Sequenzdiagramme von Mermaid und PlantUML.

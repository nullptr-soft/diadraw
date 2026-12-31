# Diagramy sekwencji

Diagram sekwencji pokazuje, kto komu wysyła jaki komunikat i w jakiej kolejności. W DiaDraw to `scenario`, czyli lista kroków w modelu, i widok, który ją rysuje.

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

Prostokąty należą do modelu, więc to samo `web` może stać w widoku C4 i w wielu scenariuszach.

## Kroki

| Co narysować                                 | Napisz                                            |
| -------------------------------------------- | ------------------------------------------------- |
| Wywołanie                                    | `user -> web "Pay now"`                           |
| Komunikat, na którego obsługę nikt nie czeka | `web ->> mail "receipt"`                          |
| Odpowiedź                                    | `web --> user "Thank you"`                        |
| Pasek na czas, gdy ktoś jest zajęty          | `activate web`, a później `deactivate web`        |
| Wybór                                        | `alt "accepted" { … } else "declined" { … }`      |
| Coś, co może się zdarzyć                     | `opt "has a coupon" { … }`                        |
| Powtórzenie                                  | `loop "for each line" { … }`                      |
| Rzeczy dziejące się równocześnie             | `par "stock" { … } else "mail" { … }`             |
| Notatka                                      | `note "sent within a minute" right of web`        |
| Linia w poprzek diagramu                     | `divider "Later"`                                 |
| Uczestnik, który dołącza później             | `web -> new session "open"`, z `session` w modelu |

Wszystkie kroki, także te, których używa tylko UML, są w rozdziale [Scenariusze](../dsl/scenarios.md).

## Widok

| Aby                                                           | Napisz w widoku      |
| ------------------------------------------------------------- | -------------------- |
| Ponumerować komunikaty                                        | `autonumber`         |
| Wybrać kolejność linii życia                                  | `order user web pay` |
| Pominąć uczestnika                                            | `exclude pay`        |
| Narysować zamiast tego ponumerowane linie między prostokątami | `layout layered`     |

## Na płótnie

| Aby                    | Zrób to                                                            |
| ---------------------- | ------------------------------------------------------------------ |
| Zacząć nowy            | Wybierz **New sequence diagram…** z listy widoków                  |
| Dodać komunikat        | Przeciągnij od jednej linii życia do drugiej                       |
| Dodać inny krok        | **Add…** na panelu **Steps** w Properties                          |
| Przenieść krok         | Przeciągnij go w górę lub w dół                                    |
| Zmienić komunikat      | Pisz w jego wierszu na panelu Steps                                |
| Ponumerować komunikaty | Kliknij puste miejsce na płótnie i zaznacz **Number the messages** |

Panel opisuje strona [Edycja kroków diagramu sekwencji](scenario-steps.md).

## Co dalej

- **File ▸ Examples… ▸ UML ▸ Sequence checkout** to [większy przykład](examples.md#uml).
- [Import i eksport](import-export.md) odczytuje diagramy sekwencji z Mermaid i PlantUML.

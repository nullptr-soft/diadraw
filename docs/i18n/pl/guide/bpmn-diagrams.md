# Diagramy BPMN

Diagram BPMN pokazuje krok po kroku, kto co robi w procesie. Jego symbole pochodzą z biblioteki `bpmn`, po jednym rodzaju na symbol.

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

## Symbole

| Co narysować                   | Napisz                                                                                            |
| ------------------------------ | ------------------------------------------------------------------------------------------------- |
| Początek i koniec              | `bpmn:start "Order received"`, `bpmn:end "Done"`                                                  |
| Zadanie                        | `bpmn:task "Pack"`, zadanie dla człowieka `bpmn:usertask`, dla programu `bpmn:servicetask` i inne |
| Wybór jednej drogi             | `bpmn:exclusive "In stock?"`                                                                      |
| Drogi, które biegną równolegle | `bpmn:parallel ""`, jeden rozdziela, drugi łączy                                                  |
| Proces wewnątrz procesu        | `bpmn:subprocess "Pay" { … }`                                                                     |
| Dokument, magazyn danych       | `bpmn:dataobject "Invoice"`, `bpmn:datastore "Orders"`                                            |
| Uwaga                          | `bpmn:annotation "Within a day"`                                                                  |

To, co BPMN rysuje wewnątrz symbolu, jest słowem po jego nazwie: `trigger message` przy zdarzeniu to koperta, `trigger timer` to zegar, a `loop parallel` przy zadaniu to trzy kreski.

[Biblioteka bpmn](../libraries/bpmn.md) opisuje resztę z 41 rodzajów i wszystkie takie słowa.

## Linie

| Co narysować                               | Napisz                                   |
| ------------------------------------------ | ---------------------------------------- |
| Kolejność kroków                           | `check -> ok`                            |
| Droga wybierana, gdy żadna inna nie pasuje | `ok -> sorry "no" default true`          |
| Komunikat do innej puli                    | `order -[bpmn:messageflow]-> seller`     |
| Dokument kroku                             | `invoice -[bpmn:dataassociation]-> bill` |

## Pule, tory i zdarzenia brzegowe

| Co narysować                  | Napisz                                                |
| ----------------------------- | ----------------------------------------------------- |
| Pula ze swoimi krokami        | `shop = bpmn:pool "Web shop" { … }`                   |
| Tor                           | `sales = bpmn:lane "Sales"`, w puli                   |
| Tor, w którym jest krok       | `in sales` na końcu wiersza kroku                     |
| Zdarzenie na krawędzi zadania | `late = bpmn:boundary "2 days" on ship trigger timer` |

Z `layout direction right` tory leżą jeden nad drugim, tak jak rysują je narzędzia BPMN.

DiaDraw sam nie umieszcza zdarzenia na krawędzi zadania. Jeśli tego potrzebujesz, narysuj proces ręcznie w [widoku o stałym układzie](fixed-views.md).

## Na płótnie

| Aby                          | Zrób to                                                                                 |
| ---------------------------- | --------------------------------------------------------------------------------------- |
| Dodać symbol                 | **Add shape**, a potem **BPMN**. Rodzaje są w grupach, takich jak Activities i Gateways |
| Zmienić to, czym jest symbol | Zaznacz go i wybierz inny **Kind** w panelu Properties                                  |
| Ustawić wyzwalacz lub pętlę  | Zaznacz element i wpisz `trigger timer` w polu **Facts** panelu Properties              |
| Połączyć dwa kroki           | Przeciągnij okrągły uchwyt jednego na drugi                                             |

## Co dalej

- W **File ▸ Examples… ▸ BPMN** są [dwa procesy](examples.md#bpmn) z pulami i torami.
- [Import i eksport](import-export.md#bpmn-dmn-i-cmmn) odczytuje plik `.bpmn` i zapisuje go z powrotem.

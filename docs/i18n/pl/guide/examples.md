# Przykłady

Każda aplikacja zawiera przykładowe diagramy, które możesz otworzyć, przeanalizować i zmienić. Na macOS, Linuksie i Windows znajdziesz je w menu **File › Examples**, a w aplikacji internetowej — w pozycji **Examples** na karcie **Help** wstążki. Wybrany przykład otwiera się jako nowy dokument bez nazwy, więc zmiany nie naruszają oryginału. Aby je zachować, zapisz dokument pod własną nazwą.

| Przykład                      | Co przedstawia                                                                                                                                                                                                           |
| ----------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `bpmn-01-order-process`       | Proces BPMN w jednej puli z dwoma torami: zdarzenie początkowe wywołane komunikatem, zadania użytkownika, wysyłania, ręczne i usługowe, bramki wykluczające i równoległe, brzegowe zdarzenie czasowe oraz dane wyjściowe |
| `bpmn-02-claim-collaboration` | Współpraca dwóch pul w BPMN z przepływami komunikatów, bramką opartą na zdarzeniach, zadaniem reguły biznesowej, magazynem danych i adnotacją tekstową                                                                   |
| `c4-01` … `c4-04`             | Diagramy systemów i kontenerów w notacji C4, grupy oraz swobodnie umieszczona notatka                                                                                                                                    |
| `er-01-company`               | Model ER firmy narysowany na cztery sposoby: kurze stopki, Chen (`notation er:chen`), IDEF1X i Barker                                                                                                                    |
| `flow-01` … `flow-04`         | Schematy blokowe z decyzjami i pętlami                                                                                                                                                                                   |
| `uml-01-class-library`        | Diagram klas UML: atrybuty i operacje, interfejs, klasa abstrakcyjna, dziedziczenie, realizacja, kompozycja, agregacja i liczności                                                                                       |
| `uml-02-sequence-checkout`    | Diagram sekwencji UML: aktywacje, ramki `loop` i `alt`, odpowiedzi, komunikat asynchroniczny i notatka                                                                                                                   |
| `uml-03-activity-order`       | Diagram czynności UML: węzły początkowe i końcowe, węzeł decyzji i odpowiadający mu węzeł scalenia, rozwidlenie i synchronizacja                                                                                         |
| `uml-04-state-order`          | Maszyna stanów UML: przejścia ze zdarzeniami, warunkami dozoru i akcjami oraz stan złożony                                                                                                                               |
| `uml-05-use-case-shop`        | Diagram przypadków użycia UML: aktorzy, granica systemu, relacje «include» i «extend» oraz uogólnienie aktorów                                                                                                           |
| `uml-06-component-shop`       | Diagram komponentów UML: komponenty, interfejsy dostarczane w postaci kółek na końcach linii oraz interfejsy wymagane                                                                                                    |

Przykłady to pliki `.draw` w katalogu `corpus/` repozytorium. Służą również do testów i pomiarów wydajności: każdy z nich musi dać się wczytać bez ostrzeżeń, a każdy widok musi dać się rozmieścić z uwzględnieniem wszystkich wskazówek.

## Jak narysowano przykłady UML i BPMN

DiaDraw nie ma osobnych typów diagramów UML ani BPMN. Przykłady korzystają ze zwykłych konstrukcji języka DSL:

- **Diagramy klas** korzystają z rodzaju `uml:class` biblioteki uml (`use "uml@^1"`) z wierszem `attribute "…"` lub `method "…"` w jego przegródkach dla każdego składnika oraz `classifier "…"` dla stereotypu. Końce asocjacji to klauzule pod linią, `source "owner" multiplicity "1"` i `target multiplicity "0..*" navigable`. Rodzaje linii to rodzaje relacji biblioteki, takie jak `-[uml:inherits]->`, `-[uml:associates]->` i `-[uml:composes]->`, które wnoszą swoją notację.
- **Diagramy sekwencji** to scenariusze w modelu, każdy rysowany przez widok `of` niego (zobacz [dokumentację DSL](../dsl/views-and-scenarios.md#scenariusze)).
- **Diagramy czynności i stanów** korzystają z węzłów `uml:initial` i `uml:final`, belek `uml:fork` i `uml:join` oraz prostokątów `uml:state` biblioteki uml, a z `decision` dla decyzji i scaleń.
- **Diagramy przypadków użycia** korzystają z `uml:actor` i `uml:usecase` wewnątrz elementu `system`, którego obrys wyznacza granicę systemu.
- **BPMN** korzysta z wbudowanej biblioteki `bpmn` (`use "bpmn@^1" as bpmn`): jeden rodzaj na element BPMN (`bpmn:usertask "Sprawdź"`), a to, co BPMN rysuje jako znacznik, jest faktem (`bpmn:start "Zamówienie" trigger message`), a jej rodzaje `bpmn:pool` i `bpmn:lane` są rysowane jako swimlane w [widoku o stałym układzie](fixed-views.md) — tak narzędzia BPMN rozmieszczają elementy procesu. Zdarzenie brzegowe (`bpmn:boundary`) jest przypięte do krawędzi zadania i jest zapisane `on` swoim zadaniem, dzięki czemu przy eksporcie do BPMN zostaje z nim powiązane. Węzły przepływu należą do puli i po swoich faktach mówią, który tor je wymienia (`check = bpmn:usertask "Sprawdź zamówienie" in sales`).

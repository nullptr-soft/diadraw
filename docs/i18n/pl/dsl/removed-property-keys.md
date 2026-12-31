# Usunięte klucze właściwości

Część tego, co mówi model, zapisywano kiedyś jako właściwości, na przykład `prop "uml.attributes" "…"`. Teraz jest to klauzula, rodzaj lub fakt, a stary klucz to błąd, który pokazuje, co napisać.

## Klucze, które są teraz klauzulami

| Usunięty klucz                          | Napisz                                            |
| --------------------------------------- | ------------------------------------------------- |
| `uml.attributes`                        | [`attribute "…"`](compartments-and-ends.md)       |
| `uml.methods`                           | `method "…"`                                      |
| `uml.sourceMultiplicity`                | [`source multiplicity "…"`](relationship-ends.md) |
| `uml.targetMultiplicity`                | `target multiplicity "…"`                         |
| `bpmn.attachedTo`, `bpmn.attachedToRef` | [`on`](attached-elements.md) i nazwę elementu     |

## Klucze BPMN, które są teraz rodzajami i faktami

Zamiast tych kluczy są teraz rodzaje i [fakty](kind-facts.md) z biblioteki bpmn.

`bpmn.type` to rodzaj elementu, na przykład `bpmn:usertask`. Podproces z `bpmn.triggeredByEvent` to `bpmn:eventsubprocess`. `bpmn.initiatingParticipantRef` to fakt `initiator` z nazwą uczestnika.

Pozostałe klucze elementu to te fakty:

| Usunięty klucz                               | Napisz                                    |
| -------------------------------------------- | ----------------------------------------- |
| `bpmn.loop`, `bpmn.loopType`                 | `loop parallel`                           |
| `bpmn.eventDefinitions`                      | `trigger timer`                           |
| `bpmn.parallelMultiple`                      | `trigger parallelmultiple`                |
| `bpmn.isInterrupting`, `bpmn.cancelActivity` | `interrupting false`                      |
| `bpmn.isForCompensation`                     | `compensation true`                       |
| `bpmn.instantiate`                           | `instantiate true`                        |
| `bpmn.eventGatewayType`                      | `parallel true`                           |
| `bpmn.isCollection`                          | `collection true`                         |
| `bpmn.default`                               | `default true` przy linii, którą wskazuje |

Klucze linii to te fakty:

| Usunięty klucz              | Napisz                 |
| --------------------------- | ---------------------- |
| `bpmn.isDefault`            | `default true`         |
| `bpmn.condition`            | `condition "approved"` |
| `bpmn.associationDirection` | `towards target`       |

`bpmn.condition` zdarzenia warunkowego pozostaje właściwością: jest tym, co wskazuje wyzwalacz zdarzenia.

Przy rodzaju bpmn, który nie ma takiego faktu, błąd mówi, żeby usunąć klucz. Wyjątkiem jest `bpmn.triggeredByEvent "true"` przy podprocesie ad hoc lub transakcji. To atrybut BPMN, którego nie przechowuje żaden fakt, więc zostaje jako `prop "bpmn.attr.triggeredByEvent"`, tak jak zachowuje go import z BPMN.

## Jak zapisuje się atrybut BPMN

Atrybut BPMN, którego nie przechowuje żaden rodzaj ani fakt, zostaje jako właściwość w postaci `bpmn.<name>` lub `bpmn.attr.<name>`:

| Atrybut                                                                                                        | Jego zapis                                                                                      |
| -------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------- |
| Taki, który dla typu BPMN danego elementu lub linii podaje fakt ich rodzaju                                    | Fakt. `bpmn.attr.<name>` to ten sam błąd co usunięty klucz                                      |
| Taki, który eksport sam zapisuje z właściwości                                                                 | `prop "bpmn.<name>"`, co pokazuje błąd przy `bpmn.attr.<name>`                                  |
| Taki, który eksport sam zapisuje na podstawie elementu lub linii                                               | Żaden. Oba zapisy są błędami                                                                    |
| Taki ze schematu BPMN, który eksport zapisuje z powrotem z `prop "bpmn.<name>"`                                | `prop "bpmn.<name>"`, tak jak zapisuje go import. `bpmn.attr.<name>` to błąd, który to pokazuje |
| Atrybut producenta narzędzia, atrybut z wycofanym kluczem oraz taki, który eksport odczytuje w innym znaczeniu | `bpmn.attr.<name>`, tak jak zachowuje je import                                                 |

Wiersze tabeli oznaczają te atrybuty:

- Fakt podaje `isInterrupting` zdarzenia początkowego, `default` bramki i `associationDirection` asocjacji, żeby fakt miał jeden zapis.
- Z właściwości eksport zapisuje `id` każdego elementu i każdej linii, `processRef` puli, `calledElement` aktywności wywołania i `dataObjectRef` odwołania do obiektu danych.
- Z właściwości zapisuje też `messageRef` przepływu komunikatu, chyba że podaje go fakt `message`. `prop "bpmn.messageRef"` obok tego faktu także jest błędem.
- Na podstawie elementu lub linii eksport zapisuje `name`, `sourceRef` i `targetRef` linii oraz `categoryValueRef` grupy. Błąd pokazuje `name` jako nazwę elementu lub etykietę linii.
- Atrybuty ze schematu to między innymi `implementation`, `messageRef` i `startQuantity`, na przykład `prop "bpmn.messageRef"` zadania wysyłania.
- W innym znaczeniu eksport odczytuje `messageRef` zdarzenia, które należy do jego definicji komunikatu, oraz `isExecutable`, które należy do procesu puli.

### Te same reguły w innych miejscach

- Te reguły, poza dotyczącymi faktów, obowiązują też przy elementach rodzajów spoza bibliotek, zgodnie z typem BPMN, który nadaje im eksport.
- `group` i rodzaj zadeklarowany na jej podstawie to grupa.
- Typ zwykłej linii wynika przy eksporcie z jej końców, więc jej `name`, w obu zapisach, trzeba po prostu usunąć.
- Asocjacja danych nie ma w BPMN nazwy, więc jej etykieta nie jest zapisywana.

### Dwa klucze czytane tylko w jednym miejscu

| Właściwość                 | Błąd                                     |
| -------------------------- | ---------------------------------------- |
| `prop "bpmn.isExecutable"` | poza pulą                                |
| `prop "bpmn.messageRef"`   | przy zdarzeniu bez wyzwalacza komunikatu |

Błąd pokazuje zapis, który zostaje, `bpmn.attr.<name>`, albo `trigger message` przy zdarzeniu rodzaju bpmn, które nie podaje wyzwalacza.

Wyzwalacz komunikatu to `trigger message`. Jest nim też `trigger multiple` lub `parallelmultiple`, gdy `bpmn.triggers`, czyli lista rozdzielona przecinkami, zawiera message albo jest pusta.

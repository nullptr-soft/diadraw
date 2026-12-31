# Biblioteka bpmn

`import "bpmn"` daje elementy BPMN 2.0, po jednym rodzaju na każdy. To, co BPMN rysuje jako symbol, jest faktem, który podaje element: `trigger timer`, `loop parallel`. Wersja 1.1.0 ma 41 rodzajów, 4 rodzaje relacji i 2 fragmenty.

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

## Wszystkie rodzaje

[Wszystkie rodzaje biblioteki bpmn](../../assets/builtin/bpmn/diadraw-library.json)

### Wszystkie rodzaje linii

[Wszystkie rodzaje linii biblioteki bpmn](../../assets/builtin/bpmn/diadraw-library.json#relationships)

## Rodzaje

| Grupa           | Rodzaje                                                                      |
| --------------- | ---------------------------------------------------------------------------- |
| Aktywności      | `task`, siedem zbudowanych na nim zadań określonego typu oraz `callactivity` |
| Podprocesy      | `subprocess` i trzy zbudowane na nim rodzaje, na przykład `transaction`      |
| Zdarzenia       | `start`, `catch`, `throw`, `boundary` i `end`, zbudowane na `event`          |
| Bramki          | Pięć, na przykład `exclusive` i `parallel`, zbudowanych na `gateway`         |
| Dane            | Cztery zbudowane na `data`, na przykład `dataobject`, oraz `message`         |
| Artefakty       | `annotation` i `group`                                                       |
| Pasy (swimlane) | `pool` i `lane`                                                              |
| Choreografie    | `choreographytask`, `subchoreography` i `callchoreography`                   |
| Konwersacje     | `conversation` i dwa zbudowane na nim rodzaje                                |

To grupy, pod którymi aplikacje wymieniają te rodzaje. Dokumentacja języka wymienia każdą nazwę, z podprocesami przy aktywnościach ([Rodzaje z wbudowanych bibliotek](../dsl/built-in-library-kinds.md#bpmn)), i mówi, co jest rysowane na podstawie którego faktu ([Co rysują wbudowane biblioteki](../dsl/library-drawings.md#bpmn)).

Rodzaj zbudowany na innym przejmuje jego fakty, więc `usertask` ma `loop` zadania. Notacja to oryginalne rysunki, złożone z 65 części biblioteki.

`event`, `gateway` i `data` mają `abstract: true`. Żaden element nie jest jednym z nich:

```text
"bpmn:event" is what other kinds are built on; write one of them: bpmn:start, bpmn:catch,
bpmn:throw, bpmn:boundary or bpmn:end
```

## Fakty aktywności

| Fakt           | Wartości                                     | Rysowane u dołu prostokąta                        |
| -------------- | -------------------------------------------- | ------------------------------------------------- |
| `loop`         | `none`, `standard`, `parallel`, `sequential` | Strzałka pętli, kreski pionowe lub kreski poziome |
| `compensation` | `true` lub `false`                           | Znak przewijania wstecz                           |

`task`, `subprocess`, `callactivity` i zbudowane na nich rodzaje przyjmują oba fakty. Trzy rodzaje choreografii przyjmują `loop`.

W rodzajach wywołujących `calls` mówi, co jest wywoływane. Pierwsza wartość to ta, którą rodzaj ma bez tego faktu:

| Rodzaj             | Wartości `calls`                                                              |
| ------------------ | ----------------------------------------------------------------------------- |
| `callactivity`     | `process`, `task`, `usertask`, `manualtask`, `scripttask`, `businessruletask` |
| `callchoreography` | `choreography`, `choreographytask`                                            |
| `callconversation` | `conversation`, `collaboration`                                               |

`process`, `choreography` i `collaboration` są rysowane z plusem.

## Fakty zdarzenia

`trigger` to symbol w pierścieniu zdarzenia. Każdy rodzaj zdarzenia ma własne wartości, a pierwsza to ta, którą ma on bez tego faktu:

| Rodzaj     | Wartości `trigger`                                                                                                           |
| ---------- | ---------------------------------------------------------------------------------------------------------------------------- |
| `start`    | `none`, `message`, `timer`, `conditional`, `signal`, `multiple`, `parallelmultiple`, `error`, `escalation`, `compensation`   |
| `catch`    | `message`, `timer`, `conditional`, `link`, `signal`, `multiple`, `parallelmultiple`                                          |
| `throw`    | `none`, `message`, `escalation`, `compensation`, `link`, `signal`, `multiple`                                                |
| `boundary` | `message`, `timer`, `escalation`, `error`, `cancel`, `compensation`, `conditional`, `signal`, `multiple`, `parallelmultiple` |
| `end`      | `none`, `message`, `escalation`, `error`, `cancel`, `compensation`, `signal`, `terminate`, `multiple`                        |

`start` i `boundary` przyjmują też `interrupting`. Z `interrupting false` pierścień jest kreskowany.

`boundary` zapisuje się z `on` i swoją aktywnością. To mówi, do czego ono należy, ale i tak umieszcza je widok ([Przyłączone elementy](../dsl/attached-elements.md)).

## Pozostałe fakty

| Fakt                 | Rodzaje                                 | Co mówi                                                     |
| -------------------- | --------------------------------------- | ----------------------------------------------------------- |
| `instantiate`        | `receivetask`, `eventbased`             | Uruchamia nową instancję procesu                            |
| `parallel`           | `eventbased`                            | Bramka początkowa czeka na wszystkie swoje zdarzenia        |
| `collection`         | `dataobject`, `datainput`, `dataoutput` | Jest kolekcją: trzy kreski                                  |
| `state`              | `dataobject`, `datainput`, `dataoutput` | Jego stan, rysowany pod nazwą: `[paid]`                     |
| `multiple`           | `pool`                                  | Wielu uczestników tego samego rodzaju: trzy kreski          |
| `party`, `initiator` | Trzy rodzaje choreografii               | Pule na jego paskach i ta, której pasek nie jest zacieniony |

`party` zapisuje się raz dla każdej puli: `party buyer party seller` ([Fakty rodzajów](../dsl/kind-facts.md)).

## Linie

Zwykłe `->` między węzłami przepływu to przepływ sekwencji. Biblioteka daje mu dwa fakty ([Zwykłe linie](relationships.md#zwykłe-linie)):

| Fakt            | Jak jest rysowany                                            |
| --------------- | ------------------------------------------------------------ |
| `condition "…"` | Mały romb na początku przepływu, który wychodzi z aktywności |
| `default true`  | Ukośna kreska w poprzek początku przepływu                   |

Cztery rodzaje relacji:

| Rodzaj             | Jak jest rysowana                              |
| ------------------ | ---------------------------------------------- |
| `messageflow`      | Kreskowana, od pustego okręgu do pustego grotu |
| `association`      | Kropkowana                                     |
| `dataassociation`  | Kropkowana, z otwartym grotem                  |
| `conversationlink` | Gruba linia                                    |

Dwa z nich przyjmują fakt:

- `messageflow` wskazuje `message`, czyli `bpmn:message`, który niesie.
- `association` mówi `towards none`, `towards target` lub `towards both`, i od tego zależą jej groty. Rodzaj podaje `twoWay: "towards both"` ([Fakty](relationships.md#fakty)).

## Fragmenty

| Fragment            | Co dodaje                                                                                       |
| ------------------- | ----------------------------------------------------------------------------------------------- |
| Approval loop       | Początek z komunikatem, zadanie sprawdzenia i bramkę wykluczającą, od której przepływ wraca     |
| Task with a timeout | Zadanie użytkownika ze zdarzeniem brzegowym z czasomierzem, które prowadzi do zadania eskalacji |

## Import i eksport

| Co                  | Co robi                                                                                     |
| ------------------- | ------------------------------------------------------------------------------------------- |
| Import BPMN         | Zapisuje te rodzaje i ich fakty, a każdy identyfikator zachowuje jako `prop "bpmn.id"`      |
| Eksport BPMN        | Zapisuje rodzaje i fakty z powrotem jako elementy i atrybuty BPMN                           |
| Import z draw.io    | Odczytuje paletę BPMN z draw.io jako te rodzaje: jej symbole jako fakty, jej tory jako `in` |
| Odwzorowanie `bpmn` | Zapisuje rodzaj dla każdego z 39 typów elementów BPMN, na przykład `userTask`               |

## Nazwy sprzed wersji 1.1

Przed wersją 1.1 biblioteka miała kształt dla każdego symbolu, na przykład `user_task` i `start_event_timer`, oraz linię `message`. Jej `renamed` wymienia 140 takich rodzajów i 2 rodzaje relacji, więc dawna nazwa to błąd, który mówi, co napisać ([Rodzaje o zmienionej nazwie](manifest.md#rodzaje-o-zmienionej-nazwie)):

```text
"bpmn:user_task" was renamed: write bpmn:usertask
```

[Kod DiaDraw](../guide/code.md#biblioteki-które-zapisuje-skrypt) mówi, który skrypt zapisuje tę bibliotekę.

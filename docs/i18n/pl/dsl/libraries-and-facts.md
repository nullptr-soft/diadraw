# Właściwości, które czyta DiaDraw

`prop "key" "value"` przechowuje dowolny klucz. Klucze z tej strony DiaDraw czyta.

## Klucze z draw.io

Import z draw.io zapisuje klucze zaczynające się od `drawio.`. Należą do nich:

| Klucz                                 | Co zachowuje                                                               |
| ------------------------------------- | -------------------------------------------------------------------------- |
| `drawio.id`                           | Identyfikator komórki draw.io, z której zaimportowano element              |
| `drawio.style`                        | Niezmieniony ciąg stylu draw.io, na potrzeby eksportu                      |
| `drawio.key`                          | Tekst z kolumny klucza w wierszu tabeli, gdy mówi więcej niż fakty wiersza |
| `drawio.keyWidth`, `drawio.nameWidth` | Szerokości komórek klucza i nazwy w wierszu tabeli                         |
| `drawio.derived`                      | `"1"` przy elemencie, który dodał sam import z draw.io                     |

Eksport do draw.io oddaje elementowi `drawio.id`. Ten klucz nie zmienia sposobu rysowania elementu (robi to motyw `drawio`, zobacz [Diagramy zaimportowane z draw.io](drawio-diagrams.md#motyw-drawio)).

`drawio.key`, `drawio.keyWidth` i `drawio.nameWidth` stoją przy wierszu zaimportowanym z tabeli Entity Relation z draw.io. Zachowują wygląd wiersza z draw.io. To, czym wiersz jest (`key true`, `alternate "AK1"`), zapisane jest jako jego fakty.

Numerowane `FK1` to klucz, który mówi więcej niż fakty wiersza. Eksport do draw.io odtwarza komórki wiersza z tych kluczy:

| Komórka wiersza        | Co zapisuje eksport                                                                                                                            |
| ---------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------- |
| Klucz                  | `drawio.key`, dopóki mówi to samo co fakty wiersza, a w przeciwnym razie oznaczenia faktów wiersza, `PK,FK`                                    |
| Typ dodany po imporcie | Część wiersza obok klucza: połowa, gdy zachowana szerokość nazwy nie zostawia miejsca na typ, a w innych przypadkach co najmniej jedna czwarta |

W zaimportowanym kształcie er zachowany `drawio.style` dostosowuje się przy eksporcie do elementu: podkreślenie, kreski, podwójna elipsa i podwójny romb mówią to, co podaje element.

Import z draw.io dodaje własny element tam, gdzie draw.io rysuje coś jako część innego kształtu: to zdarzenie początkowe podprocesu zdarzeniowego, które draw.io rysuje jako znacznik w jego rogu. Eksport do draw.io pomija element oznaczony `drawio.derived "1"`, chyba że prowadzi do niego linia.

## Klucze z BPMN

Klucze zaczynające się od `bpmn.` przechowują szczegóły BPMN, żeby przetrwały import i ponowny eksport do BPMN. Należą do nich:

| Klucz                                     | Co zachowuje                                                                     |
| ----------------------------------------- | -------------------------------------------------------------------------------- |
| `bpmn.triggers`                           | Co łączy zdarzenie z `trigger multiple`, na przykład `"message,timer"`           |
| `bpmn.definitionIds`                      | Identyfikatory definicji zdarzenia                                               |
| `bpmn.timer`, `bpmn.messageRef` i podobne | Co wskazuje każda definicja zdarzenia                                            |
| `bpmn.element`                            | Jakiego typu BPMN był element, gdy jego rodzaj odpowiada kilku typom             |
| `bpmn.multiplicity`                       | Granice liczności puli z `multiple true` jako `"min..max"`, gdy są inne niż 2..2 |
| `bpmn.attr.<name>`                        | Każdy inny atrybut, zapisywany z powrotem bez zmian                              |

`bpmn.triggers`, `bpmn.definitionIds` oraz `bpmn.timer`, `bpmn.messageRef` i podobne przechowują szczegóły wyzwalacza, dopóki te szczegóły nie staną się faktami. Przepływ komunikatu wskazuje przenoszony komunikat faktem `message`, gdy diagram ten komunikat rysuje, a gdy nie rysuje, zachowuje `bpmn.messageRef`.

Granice liczności puli mają postać `"0..10"`, a brak granic to `".."`. O nazwie w `bpmn.attr.<name>` mówi [zapis atrybutu BPMN](removed-property-keys.md#jak-zapisuje-się-atrybut-bpmn).

`bpmn.element` przyjmuje na przykład takie wartości:

| Wartość                | Przy                                                                      |
| ---------------------- | ------------------------------------------------------------------------- |
| `"implicitThrowEvent"` | `bpmn:throw`                                                              |
| `"dataStore"`          | `bpmn:datastore`                                                          |
| `"property"`           | `bpmn:dataobject`, który jest właściwością procesu, a tej BPMN nie rysuje |

Typ, którym rodzaj nie może być, wywołuje ostrzeżenie. Tak samo ten klucz przy rodzaju spoza biblioteki bpmn. Zapisywany jest wtedy własny typ rodzaju.

## Powiązane rozdziały

### Modele w kilku plikach

`import "people.draw"` czyta inny plik `.draw` i dodaje do tego pliku to, co tamten deklaruje. Zobacz [Modele w kilku plikach](models-in-several-files.md).

### Rodzaje elementów z bibliotek

Biblioteka może dodawać rodzaje elementów, które dokument wskazuje przez jej alias, na przykład `acme:topic`. Zobacz [Rodzaje elementów z bibliotek](library-element-kinds.md).

### Notacje

Widok może rysować rodzaje z biblioteki inaczej, za pomocą `notation`, na przykład `notation er:chen`. Zobacz [Notacje](notations.md).

### Fakty rodzajów

Rodzaj z biblioteki może deklarować fakty, czyli klauzule, które jego elementy lub linie podają o sobie, na przykład `trigger timer`. Zobacz [Fakty rodzajów](kind-facts.md).

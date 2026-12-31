# Co rysują wbudowane biblioteki

Rodzaje z wbudowanych bibliotek mają własny rysunek:

```
import "uml"

model {
  begin = uml:initial
  open = uml:state "Open"
  done = uml:final
  begin -> open
  open -> done
}
```

`begin` to kropka, `open` zaokrąglony prostokąt, a `done` pierścień. Rodzaje wymienia strona [Rodzaje z wbudowanych bibliotek](built-in-library-kinds.md).

## UML

| Rodzaj                                                   | Jak jest rysowany                                                                                                                     |
| -------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------- |
| Klasa lub obiekt                                         | Prostokąt z przegródkami, które deklaruje jego rodzaj (zobacz [Przegródki](compartments-and-ends.md)). Nazwa obiektu jest podkreślona |
| Typ danych, wyliczenie, sygnał i stereotyp               | Taki sam prostokąt, ze słowem kluczowym na górze («dataType»)                                                                         |
| `uml:initial` i `uml:junction`                           | Kropki wypełnione kolorem tekstu z motywu                                                                                             |
| `uml:fork` i `uml:join`                                  | Belki wypełnione kolorem tekstu z motywu                                                                                              |
| `uml:final`                                              | Pierścień                                                                                                                             |
| `uml:interface`                                          | Kula, gniazdo lub kula w gnieździe ze zwykłą nazwą (zobacz [Interfejsy udostępniane i wymagane](provided-and-required-interfaces.md)) |
| Stany historii                                           | Okręgi z H lub H\*                                                                                                                    |
| Punkt wyjścia i koniec przepływu                         | Przekreślone okręgi                                                                                                                   |
| `uml:terminate`                                          | Krzyżyk                                                                                                                               |
| Zdarzenie czasowe                                        | Klepsydra                                                                                                                             |
| Piny wejściowe i wyjściowe oraz punkty wejścia i wyjścia | [Porty](ports-and-groups.md) akcji lub stanu, do którego należą                                                                       |
| Partycja czynności                                       | Pas (swimlane) z nazwą u góry                                                                                                         |

| Rodzaj                                                     | Rysowany z             |
| ---------------------------------------------------------- | ---------------------- |
| Akcja wysłania sygnału                                     | Ostrzem                |
| Akcja odbioru zdarzenia                                    | Wcięciem               |
| Akcja wywołania zachowania                                 | Symbolem grabi         |
| Komponent i artefakt                                       | Swoją ikoną            |
| Urządzenia, środowiska wykonawcze i specyfikacje wdrożenia | Swoim słowem kluczowym |
| Asocjacja n-arna                                           | Nazwą pod spodem       |

`uml:comment` to notatka, która należy do modelu i jest połączona z tym, co objaśnia, przez `-[uml:annotates]->`. `note` w widoku to uwaga do jednego obrazu.

### Rodzaje UML, które zawierają inne

Element rodzaju UML, który zawiera inne, jest rysowany rysunkiem swojego rodzaju:

| Rodzaj                                     | Jak jest rysowany                       |
| ------------------------------------------ | --------------------------------------- |
| Pakiet                                     | Teczka z nazwą w zakładce               |
| Węzeł                                      | Trójwymiarowy prostopadłościan          |
| Stan                                       | Zaokrąglony prostokąt z linią pod nazwą |
| Czynność                                   | Zaokrąglony prostokąt                   |
| Region przerywalny lub region rozszerzenia | Kreskowany zaokrąglony prostokąt        |

Taki rysunek każdego rodzaju UML, który zawiera inne, nie ma wypełnienia, żeby było widać jego zawartość:

- Zakładka pakietu przyjmuje `fill`. Jego `bodyFill` koloruje resztę pod zakładką, tak jak wnętrze ramki.
- Rysunek bez zakładki (prostopadłościan węzła, zaokrąglony prostokąt stanu razem z nazwą) jest w całości wnętrzem, więc `bodyFill` koloruje go całego.
- Pole [przegródki w rogu](compartments-and-ends.md#z-dziećmi-w-widoku) też przyjmuje `fill`.

Element, który niczego nie zawiera, jest rysowany z wypełnieniem `fill`, a jego `bodyFill` nic nie robi, dopóki czegoś nie zawiera.

## Schematy blokowe

Każdy rodzaj schematu blokowego rysuje swój symbol:

| Rodzaj        | Jak jest rysowany                                                  |
| ------------- | ------------------------------------------------------------------ |
| `fc:tape`     | Szpula taśmy                                                       |
| `fc:parallel` | Dwie belki bez nazwy                                               |
| `fc:comment`  | Jego tekst obok nawiasu                                            |
| `fc:loop`     | Pętla wokół kroków, które powtarza, z granicą początkową i końcową |

Dzieci `fc:predefined` są jego definicją, rysowaną tylko w jego widoku. Linia narysowana na płótnie do `fc:comment` jest zapisywana jako `-[fc:annotates]->` od niego.

Rodzaj linii schematu blokowego rysuje swój znak: `-[fc:link]->` zygzak, a `-[fc:transport]->` podwójny grot.

## ER

Encja z biblioteki `er` to tabela jej atrybutów. Rodzaje linii tej biblioteki (`-[er:relates]->`, `-[er:participates]->`, `-[er:subtype]->`) rysują liczność końca jako kurzą stopkę zamiast tekstu (zobacz [Biblioteka er](../libraries/er.md)).

## BPMN

Notacja BPMN jest rysowana na podstawie rodzaju elementu i faktów, które on podaje (fakty wymienia strona [Biblioteka bpmn](../libraries/bpmn.md)):

| Co jest rysowane          | Co o tym decyduje                                                |
| ------------------------- | ---------------------------------------------------------------- |
| Pierścień zdarzenia       | Jego rodzaj i `interrupting`                                     |
| Symbol w zdarzeniu        | `trigger`. Jest wypełniony przy zdarzeniu wysyłającym i końcowym |
| Ikona zadania             | Jego rodzaj                                                      |
| Symbole u dołu aktywności | `loop` i `compensation`                                          |
| Paski choreografii        | Jej fakty `party` i `initiator`                                  |

Pasek pierwszej strony jest u góry, a drugiej u dołu, i tak czyta je i zapisuje import oraz eksport BPMN.

Pula to pas (swimlane) z nazwą po lewej stronie. Tak samo tor w widoku, który biegnie w prawo. W widoku, który biegnie w dół, nazwa toru jest u góry.

Bramka wykluczająca rysuje swój X, chyba że jej styl mówi `gatewayMarker false`.

```
import "bpmn"

model {
  review = bpmn:usertask "Review" loop parallel
  late = bpmn:boundary "2 days" on review trigger timer interrupting false
  ok = bpmn:exclusive "Approved?"
  review -> ok
}
```

## Rodzaje o własnym rozmiarze

Niektóre rodzaje mają też własny rozmiar, który zastępuje wiersz `size` w widoku:

| Rodzaj                       | Rozmiar                                   |
| ---------------------------- | ----------------------------------------- |
| Lizak                        | 24 × 24                                   |
| Aktor                        | 48 × 64                                   |
| Węzeł końcowy                | 32 × 32                                   |
| Węzeł początkowy             | Kropka 28 × 28, jak każdy okrąg bez nazwy |
| Stany historii               | 28 × 28                                   |
| `uml:decision` i `uml:merge` | 40 × 40                                   |
| Pin                          | 12 × 12                                   |
| Punkt wejścia lub wyjścia    | 16 × 16                                   |

## Rodzaje, które nie rysują nazwy

Te rodzaje nie rysują nazwy, dopóki jej nie dostaną: węzeł początkowy, węzeł końcowy, rozwidlenie, złączenie, węzeł połączenia, `uml:decision`, `uml:merge`, stan historii, zakończenie, koniec przepływu i węzeł rozszerzenia.

`begin = uml:initial` to kropka, a `begin = uml:initial "Start"` to kropka o nazwie Start.

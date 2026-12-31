# Porty

Port to punkt na krawędzi elementu, w którym kończą się linie. Jest dzieckiem wbudowanego rodzaju `port`, zadeklarowanym w treści elementu, na którym leży:

```
model {
  api = component "API" {
    http = port
    admin = port "Admin"
  }
  client = container
  client -> api.http "calls"
}
style api.http { side north }
```

Ciąg dalszy jest w dwóch rozdziałach. [Interfejsy udostępniane i wymagane](provided-and-required-interfaces.md) opisuje kule i gniazda z UML, a [Należenie do grup](belonging-to-groups.md) klauzulę `in` dla torów i innych grup.

## Port jest elementem

- `api.http` wskazuje port tak samo jak każde dziecko: jako koniec linii, w selektorze, bloku stylu lub wskazówce.
- Jako element port ma klauzule elementu: `classifier` dla swojego typu, znaczniki, opis.
- Port poza elementem albo z własnymi dziećmi to błąd.
- Jego właściciel pozostaje prostokątem: porty nie czynią z niego [kontenera](containers.md).

## Jak jest rysowany

Port jest rysowany jako mały kwadrat na krawędzi właściciela, z nazwą na zewnątrz, obok niego.

| Zapis                               | Co jest rysowane                                                      |
| ----------------------------------- | --------------------------------------------------------------------- |
| `style api.http { labelAt inside }` | Nazwa wewnątrz właściciela, obok portu. Wartość domyślna to `outside` |
| Port z etykietą `""`                | Bez tekstu obok, bo UML dopuszcza port bez nazwy                      |

Gdy nazwa jest wewnątrz, właściciel, którego rozmiaru nie zapisano, rośnie, aby ją pomieścić; mierzy się ją w domyślnym rozmiarze pisma motywu.

## W widoku

| Widok                                                        | Co rysuje                                                                                                  |
| ------------------------------------------------------------ | ---------------------------------------------------------------------------------------------------------- |
| Rysuje właściciela                                           | Także jego porty, chyba że je wyklucza: `exclude api.http` albo `exclude port` dla wszystkich              |
| Wymienia port: `include api.http`, `include port`            | Razem z nim właściciela portu                                                                              |
| Wyklucza właściciela albo rysuje go tylko jako obrys sąsiada | Portu nie rysuje. Linia do niego prowadzi do elementu, który widok rysuje, jak w przypadku każdego dziecka |

W sekwencji port jest linią życia tylko wtedy, gdy wymienia go krok. Wymieniony tylko w widoku zastępuje linię życia właściciela.

## Gdzie leży port

Miejsce portu to kwestia prezentacji, więc jest kluczem stylu. `side` (`north`, `south`, `east` lub `west`) umieszcza port po tej stronie, i tam linie do niego wychodzą i wchodzą. Inne słowo daje ostrzeżenie.

Bez `side` port leży po tej stronie, po której jego pierwsza linia dochodzi do właściciela, a gdy nie ma linii, po stronie zachodniej.

- Porty po jednej stronie zachowują kolejność deklaracji: na górze i na dole pierwszy jest skrajnie lewy, a po lewej i po prawej stronie najwyższy.
- Między portami po jednej stronie zostaje odstęp.
- `order` wymienia prostokąty, a nie porty.
- Port, który ma więcej linii, niż mieści się na nim co 2 px, rośnie wzdłuż swojej strony, chyba że zapisano jego rozmiar: `size` albo `pin … at … size` ([Trasy](routes.md#wiązka-za-szeroka-dla-boku)).

### Porty a układ

Kierunek przepływu to `direction` widoku albo kontenera, w którym rozmieszczany jest właściciel portu.

| Linia                                                                                                          | Co robi układ warstwowy                                                                        |
| -------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------- |
| Wychodzi z portu po stronie, którą wychodzi przepływ, albo wchodzi do niego po stronie, którą przepływ wchodzi | Ustawia elementy, do których prowadzą takie linie, w tej samej kolejności co porty, gdy się da |
| Jest przy porcie po innej stronie                                                                              | Prowadzi linię później. Linia nie wpływa na kolejność elementów, do których prowadzi           |

W widoku fixed porty zachowują kolejność nawet wtedy, gdy dwie linie się przez to krzyżują, a zmienia ją `pin` portu.

### Przypinanie portu

`pin api.http at X, Y` przesuwa port, a przeciągnięcie na płótnie taki wiersz zapisuje. Punkt liczy się od lewego górnego rogu `api`.

- Z kluczem `side` port przesuwa się wzdłuż tej strony do jej najbliższego punktu.
- Bez niego przesuwa się do najbliższego punktu na krawędzi właściciela.
- Pozostałe porty zachowują wokół niego swoją kolejność.

## Rodzaje portów

Rodzaj zbudowany na `port` też tworzy porty: `kind socket = port { … }`, którego wygląd może mówić `labelAt inside` dla wszystkich jego portów, albo zbudowany na nim rodzaj z biblioteki. Takimi rodzajami są piny z biblioteki `uml` (`uml:inputpin`, `uml:outputpin`) oraz `uml:entrypoint` i `uml:exitpoint`, więc akcja z pinami pozostaje prostokątem, którym jest:

```
import "uml"

model {
  ship = uml:action "Ship order" {
    order = uml:inputpin "order"
    parcel = uml:outputpin "parcel"
  }
}
```

Każdy zachowuje symbol, który nadaje mu rodzaj (kwadrat pinu, okrąg punktu wejścia), z nazwą tam, gdzie ma ją port.

### Inny kształt i rozmiar

Port, któremu dokument nadaje inny `shape`, w bloku stylu lub w rodzaju zbudowanym na `port`, jest rysowany jako ten kształt w rozmiarze portu lub swojego rodzaju, także z nazwą tam, gdzie ma ją port.

- Kształt zmienia wygląd portu, a nie jego wielkość. Większy port daje `size api.http 20, 20` w widoku.
- Rodzaj z biblioteki zbudowany na `port`, bez podanego rozmiaru, mieści w sobie swoją nazwę, jak mówi sekcja [Jak rysowany jest rodzaj](../libraries/kind-looks.md#rozmiar).

Klucze, które umieszczają etykietę kształtu (`labelPosition`, `verticalAlign`, `spacingLeft`, …), nie przesuwają nazwy portu. W wyglądzie, który wymienia port lub rodzaj portu, dają ostrzeżenie.

## Usunięta klauzula

Klauzula `port http north`, którą zastępuje port jako dziecko, to błąd. Pokazuje on dziecko do zapisania, `http = port`, oraz blok stylu dla jego strony.

## Co zapisują importy

| W pliku                                                                                                           | Co zapisuje import                                                                            |
| ----------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------- |
| PlantUML: `port`, `portin` i `portout` wewnątrz komponentu                                                        | Porty komponentu                                                                              |
| draw.io: pin albo punkt wejścia lub wyjścia na krawędzi kształtu                                                  | Port tego kształtu                                                                            |
| draw.io: pin albo punkt wejścia lub wyjścia, który nie leży na krawędzi żadnego kształtu albo sam zawiera kształt | Zwykły kształt, z informacją w raporcie z importu                                             |
| draw.io: mały pusty kwadrat (najwyżej 20 × 20) na krawędzi kształtu                                               | Port tego kształtu, na stronie UML, która ma komponent i nie jest stroną stanów ani czynności |
| draw.io: kwadrat z nazwą w środku, na takiej stronie                                                              | Port tylko na krawędzi komponentu lub prostokąta z nagłówkiem «component»                     |
| draw.io: każdy inny kwadrat                                                                                       | Zwykły kształt, bez informacji w raporcie                                                     |

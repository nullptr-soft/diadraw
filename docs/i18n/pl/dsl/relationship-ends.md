# Końce relacji

`source` i `target` mówią, co linia podaje o każdym ze swoich końców, tak jak UML mówi o końcach asocjacji. Po słowie kluczowym może stać rola, a potem fakty o końcu, w dowolnej kolejności, wszystko w wierszu słowa kluczowego:

```
import "uml"

model {
  order = uml:class "Order"
  line = uml:class "OrderLine"
  order -[uml:associates]-> line
    source "order" multiplicity "1" composite qualifier "id: UUID"
    target "lines" multiplicity "1..*" navigable
}
```

## Fakty

| Fakt               | Co mówi i jak jest rysowany                                                                                                      |
| ------------------ | -------------------------------------------------------------------------------------------------------------------------------- |
| `"role"`           | rola, którą pełni element na tym końcu, zaraz po słowie kluczowym; rysowana obok końca                                           |
| `multiplicity "…"` | ile ich jest na tym końcu: `1`, `0..1`, `1..*`; rysowane obok końca, po drugiej stronie linii, a na linii `er` jako kurza stopka |
| `navigable`        | drugi koniec dociera do tego; otwarty grot                                                                                       |
| `not navigable`    | nie dociera; krzyżyk                                                                                                             |
| `composite`        | element na tym końcu jest całością i jest właścicielem części na drugim końcu; wypełniony romb                                   |
| `shared`           | element na tym końcu zawiera drugi, który istnieje samodzielnie; pusty romb                                                      |
| `owned`            | właścicielem końca jest element na drugim końcu; kropka                                                                          |
| `qualifier "…"`    | klucz, który wybiera element na drugim końcu; można powtarzać; prostokąt przy elemencie na tym końcu                             |

### Przy którym końcu stoi fakt

`composite` i `shared` stoją przy końcu całości, tam, gdzie rysowany jest romb, a kwalifikator przy tym końcu, przy którym rysowany jest jego prostokąt. Tekst mówi to, co widzi czytający. Import lub eksport dla narzędzia UML, którego metamodel trzyma agregację na drugim końcu, zamienia końce.

### Nawigowalność

`navigable` ma dwa zapisy, bo koniec może być w trzech stanach:

| Koniec mówi     | Rysunek                          |
| --------------- | -------------------------------- |
| nic             | to, o czym decyduje wygląd linii |
| `navigable`     | grot                             |
| `not navigable` | krzyżyk                          |

`not navigable` to określenie samego UML dla trzeciego stanu, a `not` nie przyjmuje niczego innego.

`<->` rysuje grot na każdym końcu i nic nie mówi o końcach. W asocjacji podaj przez `navigable`, do którego końca dociera drugi.

## Zapisywanie końca

- Koniec zapisuje się raz, ze wszystkimi jego faktami.
- Fakty [kończą się z wierszem słowa kluczowego](line-ends.md), więc następny wiersz zawsze zaczyna osobną klauzulę lub instrukcję.
- DiaDraw zapisuje każdy koniec, który coś mówi, w osobnym wierszu pod nagłówkiem linii, z faktami w kolejności z tabeli.

Gdzie indziej `source` i `target` to nazwy. Wiersz, który zaczyna się od jednej z nich i nie jest wcięty pod linią, zaczyna osobną deklarację lub linię (`source = queue "In"`, `target -> db`).

### Ostrzeżenia i błędy

| Zapis                                                                 | Co się dzieje                                                                                    |
| --------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------ |
| Fakt podany dwa razy                                                  | Ostrzeżenie, a wygrywa ostatni zapis                                                             |
| Koniec, który nic nie mówi, albo pusty tekst (`multiplicity ""`)      | Ostrzeżenie                                                                                      |
| Koniec zapisany dwa razy                                              | Ostrzeżenie. Fakty drugiej klauzuli są dodawane, a fakt podany w obu przyjmuje wartość z drugiej |
| `composite` razem z `shared` albo `navigable` razem z `not navigable` | Błąd, a wygrywa ostatni zapis                                                                    |
| Niepełny fakt: `multiplicity` bez tekstu, samo `not`                  | Błąd, który pokazuje, co napisać                                                                 |
| Fakt z literówką                                                      | Błąd, który pokazuje, co napisać                                                                 |
| Rola zapisana po faktach                                              | Błąd, który pokazuje, co napisać                                                                 |
| Fakt bez swojego końca (`a -> b composite`)                           | Błąd, który pokazuje, co napisać                                                                 |
| `source` lub `target` przy elemencie                                  | Błąd: element nie ma końców                                                                      |

Stary zapis `multiplicity "src" "tgt"` przy linii to błąd, który pokazuje końce do zapisania (`source multiplicity "1" target multiplicity "*"`). Jego wartości są nadal czytane, więc rysunek zostaje, dopóki nie poprawisz pliku. Zmiana końca w panelu Properties zapisuje w jego miejsce oba końce.

## Wygląd końca a wygląd linii

Romb, grot lub krzyżyk na końcu jest częścią wyglądu linii, tak jak rysunek jej rodzaju. Jest ważniejszy od wyglądu rodzaju i od motywu, ale mniej ważny niż bloki stylu, które podają nazwę linii, więc `style pay { startArrow none }` nadal go usuwa.

Koniec, który nic nie mówi o nawigowalności ani agregacji, zachowuje grot, który daje mu wygląd linii.

## Rodzaje, które z góry ustalają koniec

`uml:associates` z biblioteki uml to asocjacja, rysowana jako zwykła linia. `uml:composes` i `uml:aggregates` to asocjacje, których koniec źródłowy ma z góry ustalone `composite` lub `shared`. `a -[uml:composes]-> b` mówi to samo co `a -[uml:associates]-> b source composite`.

Fakty samej linii są ważniejsze od faktów jej rodzaju, a gdy któryś przeczy rodzajowi z wbudowanej biblioteki, pojawia się ostrzeżenie (`-[uml:composes]-> … source shared`). Końce, które z góry ustalają jej rodzaje, biblioteka deklaruje w `ends` swojego manifestu (zobacz [Rodzaje relacji w manifeście](../libraries/relationships.md#ustalone-końce)).

## Co odczytują importy i eksporty

### draw.io

Import odczytuje linię jako `uml:associates` z końcami, gdy ma ona:

- romb lub krzyżyk na końcu albo
- liczność w etykiecie na jednym z końców i żadnego grotu oprócz otwartego.

Numerowane kroki na strzałkach schematu blokowego pozostają etykietami.

| Na linii w draw.io | Koniec mówi                                             |
| ------------------ | ------------------------------------------------------- |
| Wypełniony romb    | `composite`                                             |
| Pusty romb         | `shared`                                                |
| Krzyżyk            | `not navigable`                                         |
| Otwarty grot       | `navigable`                                             |
| Etykieta na końcu  | liczność tego końca, a jeśli to nie liczność, jego rola |

Należy do nich także etykieta samej linii, gdy leży przy końcu, tak jak umieszczają ją szablony UML z draw.io.

O odczytanych grotach decydują odtąd końce, więc w blokach stylu linii zostają tylko te, których nie odczytał żaden koniec (na przykład klasyczny, zapisany wprost tam, gdzie draw.io rysuje go domyślnie).

Koniec, w którym później podasz nawigowalność lub agregację, daje ostrzeżenie, jeśli te bloki nadal ustawiają tam inny grot lub wypełnienie rombu, bo wygrywają bloki linii.

Eksport zapisuje końce z powrotem jako groty, które zastępują groty ze stylu draw.io zaimportowanej linii, i jako etykiety na końcach.

### PlantUML

Asocjacje na diagramie klas import odczytuje tak samo, jak import z draw.io odczytuje linie UML. `*--`, `o--` i `x--` to `uml:associates` z końcami, podobnie jak `-->` i `--` między prostokątami klas lub z licznością. Prostokąty klas to klasy, obiekty, typy danych, wyliczenia, sygnały i stereotypy.

### Paleta Entity Relation z draw.io

Na stronie z tą paletą import odczytuje kurze stopki i etykiety końców w notacji Chena jako liczności linii `er:relates` i `er:participates` (zobacz [Diagramy ER i draw.io](../libraries/er-drawio.md)):

- kurze stopki: `ERmandOne`, `ERone`, `ERzeroToOne`, `ERoneToMany`, `ERzeroToMany`, `ERmany`;
- etykiety końców w notacji Chena: `1`, `N`, `M`, `(1,1)`.

Eksport nie zapisuje etykiety dla liczności, którą już rysuje kurza stopka, a po zmianie końca rysuje jego kurzą stopkę na nowo.

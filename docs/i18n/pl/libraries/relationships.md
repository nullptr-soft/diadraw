# Rodzaje relacji w manifeście

Biblioteka dodaje rodzaje linii pod `relationships`. Dokument zapisuje taki rodzaj w strzałce, z aliasem biblioteki ([Rodzaje relacji](../dsl/relationship-kinds.md)):

```json
"relationships": {
  "calls": {
    "label": "Calls",
    "description": "A request that waits for its answer",
    "style": { "endArrow": "block" },
    "facts": { "cached": { "type": "bool", "default": false } },
    "factStyles": { "cached": { "dashed": "1" } }
  }
}
```

```
import "team-shapes@^0.1" as team

model {
  web = system "Web"
  api = system "API"
  web -[team:calls]-> api "orders" cached true
}
```

Linia ma wypełniony trójkątny grot i jest kreskowana, bo podaje `cached`.

## Klucze rodzaju relacji

| Klucze                            | Co mówią i gdzie są opisane                                                                                                                              |
| --------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `label`, `description`            | Jego nazwa tam, gdzie wymienia się rodzaje linii, i jedno zdanie o nim. Bez `label` identyfikator zapisany jak tytuł, wielkimi literami na początku słów |
| `style`                           | Jak rysowana jest linia: [Rysunek](#rysunek)                                                                                                             |
| `facts`, `factStyles`, `twoWay`   | Co linia może podać i co rysuje fakt: [Fakty](#fakty)                                                                                                    |
| `ends`                            | Co rodzaj mówi o swoich dwóch końcach: [Ustalone końce](#ustalone-końce)                                                                                 |
| `endArrows`, `sourceArrows`       | Co liczność rysuje na końcu: [Groty dla liczności](#groty-dla-liczności)                                                                                 |
| `row`                             | Przegródka, która może podać nazwę celu linii: [Linia, która jest też wierszem](#linia-która-jest-też-wierszem)                                          |
| `connects`                        | Rodzaje elementów, które łączy: [Linie rysowane na płótnie](#linie-rysowane-na-płótnie)                                                                  |
| `targetFacts`, `participationEnd` | Co notacja rysuje na podstawie linii: [Co odczytuje notacja](#co-odczytuje-notacja)                                                                      |

`lib build` nie zgłasza w rodzaju relacji klucza, którego nie zna, na przykład `styel` z literówką. Ostrzega przed takim kluczem w `style`, w `facts`, w `connects`, przy końcu linii i przy grocie końca.

## Rysunek

`style` zawiera [klucze stylu linii](../dsl/line-style-keys.md), każdy z ciągiem jako wartością: `"style": { "dashed": "1", "endArrow": "none" }`. Blok stylu dla tego rodzaju ma przed nim pierwszeństwo: `style relationship team:calls { … }`.

| W `style`                           | Co mówi `lib build`                               |
| ----------------------------------- | ------------------------------------------------- |
| Klucz, którego linia nie ma         | Ostrzeżenie                                       |
| `labelAt`, `align`, `verticalAlign` | Ostrzeżenie: o miejscu etykiety decyduje dokument |
| Wartość, która nie jest ciągiem     | Błąd                                              |

## Fakty

`facts` deklaruje, co może podać linia tego rodzaju, tak jak `facts` rodzaju robi to dla jego elementów ([Fakty w manifeście](facts.md)). Współpracują z nim dwa pozostałe klucze:

| Klucz        | Co mówi                                                                             |
| ------------ | ----------------------------------------------------------------------------------- |
| `factStyles` | Klucze stylu, które fakt dodaje do linii, gdy linia go podaje i nie jest on `false` |
| `twoWay`     | Klauzula faktu, która mówi, że linia wskazuje na oba końce                          |

`twoWay` jest dla rodzaju, którego kierunek jest faktem. Ma go `association` z biblioteki bpmn:

```json
"association": {
  "twoWay": "towards both",
  "facts": { "towards": { "values": ["none", "target", "both"], "default": "none" } }
}
```

Dokument zapisuje wtedy `-[bpmn:association]-> … towards both`, a `<-[bpmn:association]->` to ostrzeżenie, które pokazuje ten zapis. `lib build` sprawdza, czy `twoWay` podaje fakt tego rodzaju z listą `values` i jedną z tych wartości.

## Ustalone końce

`ends` mówi, co rodzaj podaje o swoich końcach `source` i `target`. `composes` z biblioteki uml to asocjacja, której źródło jest całością:

```json
"composes": { "ends": { "source": { "aggregation": "composite" } } }
```

| Klucz końca    | Zawartość                                           |
| -------------- | --------------------------------------------------- |
| `role`         | Rola elementu na tym końcu                          |
| `multiplicity` | Ile ich jest na tym końcu                           |
| `navigable`    | Czy drugi koniec dociera do tego                    |
| `aggregation`  | `shared` lub `composite`                            |
| `owned`        | Czy właścicielem końca jest element na drugim końcu |
| `qualifiers`   | Klucze, które wybierają element na drugim końcu     |

Własne `source …` i `target …` linii mają pierwszeństwo przed tym, co ustala jej rodzaj. Co znaczy każdy fakt i jak jest rysowany, mówi strona [Końce relacji](../dsl/relationship-ends.md).

## Groty dla liczności

`endArrows` mówi, co liczność rysuje na każdym z końców zamiast swojego tekstu. `relates` z biblioteki er rysuje dzięki niemu kurze stopki:

```json
"endArrows": {
  "1": { "arrow": "ERmandOne" },
  "0..*": { "arrow": "ERzeroToMany" }
}
```

Każdy wpis to liczność i obiekt z tymi kluczami:

| Klucz   | Co mówi                                                                         |
| ------- | ------------------------------------------------------------------------------- |
| `arrow` | [Grot](../dsl/line-style-keys.md#końce) do narysowania na końcu o tej liczności |
| `fill`  | `false` rysuje pusty grot                                                       |
| `text`  | Co zapisać zamiast liczności. `""` nie zapisuje niczego                         |

- Wpis z `arrow` i bez `text` nie zapisuje niczego: mówi to już grot.
- Liczność bez wpisu jest zapisywana jako tekst.
- Koniec z rombem lub własnym grotem zachowuje go, a jego liczność jest zapisywana jako tekst.
- `sourceArrows` zawiera to samo dla końca źródłowego i ma tam pierwszeństwo przed `endArrows`.

Panel Properties proponuje w polach końców linii liczności, które rysują grot.

## Linia, która jest też wierszem

`row` podaje przegródkę źródła linii, która też może podać nazwę celu. `provides` z biblioteki uml ma `"row": "provided"`: komponent może wymienić interfejs z nazwy i mieć do niego linię.

| Z `row`                                                            | Co się dzieje                                  |
| ------------------------------------------------------------------ | ---------------------------------------------- |
| Widok rysuje linię, a źródło wymienia nazwę celu                   | Wiersz jest pomijany, więc nazwa widnieje raz  |
| Źródło wymienia nazwę elementu, do którego nie prowadzi taka linia | Ostrzeżenie, które pokazuje linię do zapisania |
| Notacja rysuje rodzaj celu jako wiersze (`listed`)                 | Linia jest rysowana jako wiersz swojego źródła |

Ostrzeżenie dotyczy nazwy, którą zapisuje element rodzaju z tej biblioteki, a którą nosi element rodzaju z `listed`. `lib build` sprawdza, czy któryś rodzaj z biblioteki deklaruje tę przegródkę. `row` w działaniu pokazuje strona [Interfejsy udostępniane i wymagane](../dsl/provided-and-required-interfaces.md), a `listed` wyjaśnia strona [Co rysuje tylko notacja](notation-drawings.md#interfejsy-jako-listy).

## Linie rysowane na płótnie

`connects` mówi, jaką linię dostaje para elementów, gdy rysuje się ją na płótnie:

```json
"connects": [{ "source": ["entity", "associative"], "target": ["relationship"] }]
```

- Każda para ma `source`, `target` albo jedno i drugie, a każda strona wymienia rodzaje. Strona, którą pominięto, przyjmuje dowolny element.
- Nazwa to rodzaj z tej biblioteki, jeśli ma ona rodzaj o takiej nazwie. W innym razie to rodzaj wbudowany, na przykład `port`.
- Wygrywa pierwsza para, która przyjmuje oba końce, w kolejności bibliotek i kolejności w każdym manifeście.
- Para, która przyjmuje końce tylko odwrotnie, odwraca linię.

Linia między elementami, których nie przyjmuje żadna para, to zwykła linia.

## Co odczytuje notacja

Dwa klucze nic nie znaczą na własnym rysunku biblioteki. Rysuje według nich dopiero notacja tej biblioteki ([Co rysuje tylko notacja](notation-drawings.md)):

| Klucz              | Co mówi                                                                          |
| ------------------ | -------------------------------------------------------------------------------- |
| `targetFacts`      | Fakt, który linia nadaje swojemu celowi, gdy sama podaje inny                    |
| `participationEnd` | `source` albo `target`: koniec, który liczy, w ilu relacjach bierze udział encja |

Przy `"targetFacts": { "identifying": "weak" }` z biblioteki er cel linii identyfikującej jest rysowany jako `weak`. Jak, mówi `factStyles` notacji. `lib build` traktuje taki fakt jako fakt każdego rodzaju.

`participates` z biblioteki er ma `"participationEnd": "target"`. Notacja z `participation` rysuje na tym końcu udział w sposób Chena. Ten klucz czyta też eksport do draw.io, dla linii zachowanej z importu z draw.io ([Diagramy ER i draw.io](er-drawio.md#liczności)).

Wpis notacji dla rodzaju relacji może ustawiać `style`, `endArrows`, `sourceArrows` i `factStyles`. `participation`, `node` i `nest` należą tylko do notacji, a `lib build` zgłasza je przy rodzaju relacji.

## Zwykłe linie

`plainRelationship` deklaruje fakty zwykłej linii, `->` lub `<->`, której źródło to element rodzaju z tej biblioteki:

```json
"plainRelationship": {
  "facts": { "condition": { "type": "text" } }
}
```

Taką linią jest przepływ sekwencji BPMN: `a -> b condition "paid"`.

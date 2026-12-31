# Co mogą zawierać elementy rodzaju

Cztery klucze rodzaju mówią, co zawierają jego elementy i na czym leżą.

| Klucz               | Co mówi                                                            |
| ------------------- | ------------------------------------------------------------------ |
| `canContain: false` | Jego elementy nie mogą zawierać innych elementów                   |
| `owns`              | Jedyne rodzaje, które element tego rodzaju może mieć w środku      |
| `closed: true`      | Dzieci elementu są jego definicją, rysowaną w widoku tego elementu |
| `on: true`          | Jego elementy leżą na krawędzi innego elementu                     |

## Rodzaje, które nie mogą zawierać innych

`canContain: false` mówi, że jego elementy nie mogą zawierać innych elementów, tak jak aktor czy decyzja. Wynikają z tego trzy rzeczy:

- Zadeklarowanie elementu w środku takiego elementu to błąd.
- Importery zapisują kształt narysowany w środku takiego elementu obok niego.
- Płótno nie upuszcza niczego do takiego elementu.

| `canContain` | Co obowiązuje                                          |
| ------------ | ------------------------------------------------------ |
| Pominięte    | Decyduje rodzaj, na którym jest zbudowany              |
| `true`       | Rodzaj może zawierać inne, choć jego podstawa nie może |

`true` nic nie daje rodzajowi portu, który niczego nie zawiera: `lib build` przed tym ostrzega.

Port leży na krawędzi elementu i nie jest w nim zawarty. Dlatego element, który nie może zawierać innych, może mieć porty.

### W bibliotekach dostarczanych z DiaDraw

Z rodzajów wbudowanych innych elementów nie mogą zawierać `person`, `decision`, `start`, `end` i `port`. W bibliotekach nie mogą te:

| Biblioteka  | Rodzaje, które nie mogą zawierać innych                                                                                                                |
| ----------- | ------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `uml`       | `actor`, `usecase`, `interface` i 28 innych: zobacz pod tabelą                                                                                         |
| `bpmn`      | Zdarzenia, bramki, zadania, `callactivity`, dane, `message`, `annotation`, `choreographytask`, `callchoreography`, `conversation` i `callconversation` |
| `flowchart` | Każdy rodzaj oprócz `loop` i `predefined`                                                                                                              |
| `cmmn`      | Zadania, `milestone`, nasłuch zdarzeń, kryteria i `annotation`                                                                                         |
| `er`        | `category` i `arc`                                                                                                                                     |
| `dmn`       | Każdy rodzaj oprócz `decisionservice` i `group`                                                                                                        |

W bibliotece `uml` nie mogą: `actor`, `usecase`, `interface`, `action`, `sendsignal`, `acceptevent`, `accepttime`, `callbehavior`, `association`, `collaborationuse`, `objectnode`, `parameternode`, `expansionnode`, `generalizationset`, `comment` i `constraint`. Nie mogą też piny ani symbole, które sterują przepływem lub stanem: `initial`, `final`, `fork`, `decision`, `shallowhistory` i podobne.

Usługi z `aws` i `gcp` mogą, bo VPC zawiera podsieci, a wdrożenie działa w usłudze.

## Co posiada rodzaj

`owns` to lista rodzajów biblioteki. Tylko je element tego rodzaju może mieć w środku, a liczy się też rodzaj zbudowany na którymś z nich. Wszystko inne zadeklarowane w środku to błąd, który pokazuje, jakie `in` zapisać zamiast tego.

Tor z biblioteki `bpmn` ma `"owns": ["lane"]`. Tor posiada swoje tory podrzędne, a jego węzły przepływu zostają w puli i podają tor w `in`.

Element z taką grupą w `in` dostaje ostrzeżenie w trzech przypadkach:

- Nie jest zadeklarowany bezpośrednio we właścicielu grupy.
- Jest w dwóch grupach jednego właściciela.
- Jest w grupie i w grupie, która ją zawiera.

Język sprawdza `owns` tylko dla bibliotek wbudowanych.

## Zamknięte rodzaje

`closed: true` czyni dzieci elementu jego definicją.

| Widok                                                     | Co rysuje                    |
| --------------------------------------------------------- | ---------------------------- |
| Widok wszystkiego: `*`, a także rodzaj lub znacznik w nim | Sam element, bez jego dzieci |
| `view … of` z tym elementem                               | Jego dzieci                  |
| Widok, który wymienia jedno z dzieci                      | To dziecko                   |

Proces predefiniowany z biblioteki `flowchart` jest zamknięty: główny schemat rysuje wywołanie, a widok tego procesu podprogram.

## Rodzaje, które leżą na innym elemencie

`on: true` mówi, że jego elementy leżą na krawędzi innego elementu: `bpmn:boundary … on review`. Dwie rzeczy dostają ostrzeżenie:

- Element tego rodzaju bez `on`.
- Element z `on`, który ma inny rodzaj zbudowany na tym samym rodzaju. Ostrzeżenie każe zapisać rodzaj, którego elementy leżą na krawędzi.

# Widoki

Widok to obraz modelu. Ten rozdział mówi, co widok pokazuje, a pozostałe instrukcje widoku wymienia strona [Słowa kluczowe](keywords.md#instrukcje-widoku). Widok `of` scenariusz rysuje kroki tego scenariusza: zobacz [Scenariusze](scenarios.md).

## Widoki i selektory

`include` i `exclude` wybierają, co widok pokazuje, tymi samymi selektorami, których używają bloki stylu:

```
view services {
  include container component      // every container and component
  exclude tag "legacy"             // …but none tagged legacy
}
view people {
  include person tag "customer" shop.web
}
```

| Selektor                                     | Wybiera                                                        |
| -------------------------------------------- | -------------------------------------------------------------- |
| `*`                                          | Każdy element w zakresie widoku                                |
| `**`                                         | W `view … of x` to, co wybiera `*`, sam zakres i jego sąsiadów |
| Nazwa (`shop.web`)                           | Ten element                                                    |
| Rodzaj (`container`, `c4:browserapp`)        | Elementy tego rodzaju i rodzajów na nim zbudowanych            |
| Znacznik (`tag "legacy"`)                    | Elementy z tym znacznikiem                                     |
| Rodzaj i znacznik (`container tag "legacy"`) | Elementy tego rodzaju z tym znacznikiem                        |

W `include` rodzaj, znacznik lub oba razem wybierają spośród elementów, które wybiera `*`. `exclude` wybiera z tego, co zawiera widok: zobacz [Co usuwa `exclude`](#co-usuwa-exclude).

Widok może mieć kilka wierszy `include` i `exclude`, które się sumują. Widok bez `include` zawiera `*`.

### Co wybiera `*`

| Widok            | `*` to                                                           |
| ---------------- | ---------------------------------------------------------------- |
| `view … of x`    | Dzieci `x`, bez jego portów, które leżą na jego krawędzi         |
| Każdy inny widok | Każdy element oprócz tego, co jest wewnątrz elementu zamkniętego |

Element zamknięty to element rodzaju z biblioteki oznaczonego jako `closed`, tak jak `fc:predefined`. Jego dzieci są jego definicją, którą pokazuje jego `view … of`, więc widok wszystkiego rysuje go zamkniętego. Widok, który wymienia jedno z nich z nazwy, pokazuje je, i tylko te, które wymienia.

### Rodzaje i znaczniki

Rodzaj wybiera też rodzaje na nim zbudowane: `include bpmn:task` wybiera zadania użytkownika i zadania usługowe, a `include process` elementy rodzaju `kind phase = process`.

`c4:instance` jest wybierany tak, jak go zapisano: przez `c4:instance`, przez rodzaj na nim zadeklarowany i przez własne znaczniki. Nadal jest rysowany jak element, który podaje w `of`.

Nazwa tuż przed `tag "…"` to jego rodzaj. Dlatego sam znacznik po nazwie zapisuje się w osobnym wierszu: `include mail`, a potem `include tag "legacy"`.

### Nazwy

| Nazwa na liście                                                                                                                    | Jest odczytywana jako                                            |
| ---------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------- |
| Rozwiązuje się od zakresu widoku: `shop.web` albo `web` wewnątrz `view … of shop`                                                  | Ten element                                                      |
| Nie rozwiązuje się i jest rodzajem: wbudowanym, z aliasem użytej biblioteki, zadeklarowanym w pliku lub rodzajem któregoś elementu | Ten rodzaj                                                       |
| Jest rodzajem z biblioteki, której nie zaimportowano (`zz:thing`)                                                                  | Ten rodzaj, z ostrzeżeniem, które pokazuje `import` do zapisania |
| Cokolwiek innego                                                                                                                   | Błąd `Unknown element`                                           |

Żaden element nie nazywa się tak jak rodzaj, więc jedno z drugim się nie myli. Identyfikator elementu zapisany z dwukropkiem (`shop:web`) to błąd, który pokazuje zapis z kropką.

## Zakres i jego sąsiedzi

W `view … of x` selektor `**` dodaje do `*`:

| `**` dodaje   | Rysowane jako                                      |
| ------------- | -------------------------------------------------- |
| Sam zakres    | Obrys wokół jego dzieci                            |
| Jego sąsiadów | Każdy jako on sam, wewnątrz obrysu swojego rodzica |

Sąsiedzi to elementy spoza zakresu, które łączy linia z nim lub z czymś w jego wnętrzu, na dowolnej głębokości i w dowolnym kierunku.

- Sąsiad, który jest portem, jest rysowany jako jego właściciel, w całości i ze swoimi portami.
- Obrys rodzica sięga jeden poziom w górę, nie dalej. Sąsiad z najwyższego poziomu to zwykły prostokąt.
- Linie, które dochodzą tylko do takiego obrysu, nie są rysowane.
- Druga gwiazdka oznacza sąsiadów, a nie głębszy poziom: linie do tego, co jest wewnątrz dzieci zakresu, nadal prowadzą do samych dzieci.
- Bez zakresu `**` to `*`.

```
view containers of shop {
  include **          // the shop's containers, in an outline of the shop, and who they talk to
}
```

## Kontener i to, co w nim jest

`include shop` rysuje sam sklep; co jeszcze jest rysowane, mówią `*` i pozostałe nazwy. Aby narysować zawartość kontenera bez jego ramki, pomiń kontener w `include`: `include shop.web shop.db`.

## Co usuwa `exclude`

`exclude` usuwa z tego, co zawiera widok, także sąsiadów i ich rodziców: `include **` razem z `exclude person` pomija osoby wokół systemu. `exclude **` to `exclude *`, z ostrzeżeniem.

### Znika też to, co w środku

Element, który wybiera `exclude`, przez nazwę, rodzaj, znacznik lub `*`, zabiera ze sobą wszystko, co jest w jego środku, niezależnie od tego, czy widok by go narysował.

| Zapis            | Pomija                                 |
| ---------------- | -------------------------------------- |
| `exclude shop`   | Sklep, jego kontenery i ich komponenty |
| `exclude system` | Każdy system razem z zawartością       |

„W środku” znaczy: zapisane w bloku elementu. Element, który należy do grupy przez `in`, nie jest w jej środku.

### Wygrywa `exclude`

`exclude` wygrywa. `include shop.web` razem z `exclude shop` nie rysuje `shop.web`, o czym mówi ostrzeżenie. Rodzaj lub znacznik w `include` też je dostaje, gdy pominięto wszystko, co wybiera, a część tylko z powodu tego, wewnątrz czego leży.

To, co `exclude` wybiera wprost, ostrzeżenia nie dostaje: `include mail` razem z `exclude mail`.

### Zakres `view … of`

W `view … of x` element `x` i elementy, w których leży, są wykluczane same, bez zawartości, bo widok pokazuje właśnie ją.

| Widok                | Z `include **` i | Wynik                                                       |
| -------------------- | ---------------- | ----------------------------------------------------------- |
| `view … of shop`     | `exclude shop`   | Kontenery sklepu i sąsiedzi, bez jego obrysu                |
| `view … of shop.api` | `exclude system` | Żadnych innych systemów; pozostałe kontenery sklepu zostają |

## Gdy nic nie zostało wybrane

| Zapis                                                                                                           | Ostrzeżenie                |
| --------------------------------------------------------------------------------------------------------------- | -------------------------- |
| Rodzaj lub znacznik w `include`, który niczego w widoku nie wybiera                                             | Niczego nie dodaje         |
| Rodzaj lub znacznik w `exclude`, który niczego nie pomija                                                       | Niczego nie usuwa          |
| Widok z zakresem, którego element nie ma nic w środku albo ma same porty, bez `**` i bez wymienionych elementów | Widok niczego nie pokazuje |

## Linie między instancjami C4

Widok rysuje linię między dwoma `c4:instance` w jednym `c4:environment` dla każdej linii między elementami, które podają w `of`. Ma ona etykietę, klasyfikatory, rodzaj, znaczniki i wygląd tamtej linii, łącznie z blokami, które podają jej nazwę.

Podobnie jak linia przeniesiona do widocznego przodka, jest rysowana, a nie zapisana:

- zmiana nazwy lub usunięcie linii kontenera zmienia każdy diagram wdrożenia;
- linia zapisana między tymi dwoma prostokątami jest rysowana zamiast niej;
- narysowanej linii nie można jeszcze wskazać w `route` ani `connector`.

Linia między elementami leżącymi wewnątrz tego, co podaje `of`, albo widok, który rysuje tylko węzły, daje jedną linię między dwoma prostokątami, pierwszą, jak każda przeniesiona linia.

## Widok scenariusza

Widok `of` scenariusz rysuje kroki tego scenariusza jako diagram sekwencji lub jako numerowane linie między prostokątami. Oba sposoby opisuje strona [Scenariusze](scenarios.md#widok-scenariusza).

# Język DSL DiaDraw

Jedna gramatyka dla każdego rodzaju diagramu: blok `model` w stylu Structurizr, który definiuje wszystko raz, oraz bloki `view`, które wybierają z niego elementy, układają je i ograniczają. Pliki mają rozszerzenie `.draw` i są źródłem prawdy, więc różnice w diagramach dobrze widać i przegląda się w gicie.

To jest opis języka. Do czego służą poszczególne funkcje i kiedy z nich korzystać, mówi [przewodnik po edytorze](../guide/README.md). Zasady, według których język jest projektowany, są w pliku [dsl-principles.md](../dsl-principles.md).

## Przykład

```
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db  = database "Orders DB" classifier "Postgres"
  }
  customer -> shop.web "places order"
  shop.web -> shop.db "writes"
}

view checkout of shop {
  include *
  layout direction right
  pin shop.db below shop.web    // written by a canvas drag
}
```

### Strzałki

| Strzałka            | Czym jest                                                                                                     |
| ------------------- | ------------------------------------------------------------------------------------------------------------- |
| `->`                | Zwykła linia z grotem przy celu                                                                               |
| `<->`               | Linia z grotami na obu końcach                                                                                |
| `->>`               | Przepływ **asynchroniczny**, rysowany kreskami. To skrót od `-[async]->`                                      |
| `-[uml:inherits]->` | Dziedziczenie, rysowane pustym trójkątem z biblioteki uml                                                     |
| `-->`               | W modelu błąd, który wskazuje `->>` i `->`. W scenariuszu odpowiedź: zobacz [Scenariusze](scenarios.md#kroki) |

Relacja może mówić, jakiego jest rodzaju, tak jak `->>` i `book -[uml:inherits]-> item`, a rodzaj wnosi swój rysunek. Zobacz [Rodzaje relacji](relationship-kinds.md#zapisywanie-rodzaju).

## Słowa używane w tym opisie

| Słowo                      | Znaczenie                                                                                                                               | Przykład             |
| -------------------------- | --------------------------------------------------------------------------------------------------------------------------------------- | -------------------- |
| **Element**                | Rzecz w modelu. Płótno rysuje ją jako **prostokąt**                                                                                     | `web = container …`  |
| **Kontener**               | Każdy element, wewnątrz którego zadeklarowano elementy, jego **dzieci**. To nie rodzaj `container` z C4                                 | `shop`               |
| **Relacja**                | Łączy dwa elementy. Płótno rysuje ją jako **linię**                                                                                     | `web -> db`          |
| **Nazwa** elementu         | Identyfikator przed `=`                                                                                                                 | `web`                |
| **Etykieta** elementu      | Tekst w cudzysłowie po rodzaju, który pokazuje płótno                                                                                   | `"Web app"`          |
| **Identyfikator** elementu | Ścieżka nazw z kropkami, którą panel Properties pokazuje jako **Id**                                                                    | `shop.web`           |
| **Etykieta** relacji       | Jej tekst w cudzysłowie                                                                                                                 | `"writes"`           |
| **Nazwa** relacji          | Opcjonalny identyfikator przed `=`, który staje się identyfikatorem relacji                                                             | `writes = web -> db` |
| **Klasyfikator**           | Krótki wiersz obok etykiety elementu, który mówi, czym element jest albo z czego jest zbudowany. Zobacz [Klasyfikatory](#klasyfikatory) | `classifier "React"` |

Gdy widok rysuje dzieci kontenera, kontener rysuje się jako granica wokół nich. Zobacz [Kontenery i zagnieżdżanie](containers.md#jak-rysowany-jest-kontener).

### Element bez etykiety

| Element                                  | Płótno pokazuje         |
| ---------------------------------------- | ----------------------- |
| Ma etykietę: `web = container "Web app"` | Etykietę                |
| Nie ma etykiety: `web = container`       | Nazwę, `web`            |
| Ma pustą etykietę: `web = container ""`  | Ani etykiety, ani nazwy |

Trzy przypadki są inne, bez względu na to, czy etykiety brak, czy jest pusta:

| Element                                                                                                                        | Pokazuje                                              |
| ------------------------------------------------------------------------------------------------------------------------------ | ----------------------------------------------------- |
| Jest rodzaju z biblioteki, który rysuje etykietę rodzaju ([`kindLabel`](../libraries/kind-text.md#etykieta-rodzaju-pod-nazwą)) | Etykietę rodzaju: `gcp:cloudsql` pokazuje `Cloud SQL` |
| Jest `c4:instance`                                                                                                             | Etykietę tego, na co wskazuje jego `of`               |
| Jest rodzaju, który ukrywa swoją nazwę ([`hideName`](../libraries/kind-text.md#bez-nazwy)), na przykład `uml:initial`          | Żadnego tekstu                                        |

## Klasyfikatory

Klasyfikator to krótki wiersz obok etykiety elementu, który mówi, czym element jest (`entity`) albo z czego jest zbudowany (`Postgres`). Pisz `classifier "…"` tyle razy, ile trzeba.

To nie klasyfikator z UML, który oznacza sam typ elementu (klasę, interfejs). Tutaj to wiersz, który UML nazywa stereotypem, a C4 technologią.

Pokazuje go rysunek rodzaju:

| Co                                         | Klasyfikator jest rysowany                                                      | Wygląda tak           |
| ------------------------------------------ | ------------------------------------------------------------------------------- | --------------------- |
| Rodzaj z UML, na przykład klasa lub obiekt | Nad etykietą, w cudzysłowie ostrokątnym. Zobacz [Rodzaje z UML](#rodzaje-z-uml) | `«entity, Java»`      |
| Każdy inny rodzaj                          | Pod etykietą                                                                    | `[React, TypeScript]` |
| Granica każdego innego rodzaju             | Obok etykiety                                                                   | `Shop [Kubernetes]`   |
| Relacja                                    | Pod etykietą albo zamiast niej, gdy jej nie ma                                  | `[HTTPS]`             |

Niektóre rodzaje nie rysują klasyfikatora. Należą do nich zadanie i podproces BPMN, zadanie CMMN, decyzja DMN, `uml:actor` oraz `uml:interface` bez atrybutów i metod.

### Rodzaje, które piszą najpierw swój typ

Rodzaje C4 piszą najpierw swój typ, tak jak C4. Są to `person`, `system`, `container`, `component`, `database`, `queue` i rodzaje z [biblioteki c4](../libraries/c4.md).

| Zapis                                                                  | Rysunek                              |
| ---------------------------------------------------------------------- | ------------------------------------ |
| `web = container "Web app" classifier "React" classifier "TypeScript"` | `[Container: React, TypeScript]`     |
| `shop = system "Shop" classifier "Kubernetes" { … }`                   | `Shop [Software System: Kubernetes]` |
| `billing = system "Billing"`, bez klasyfikatora                        | `[Software System]`                  |
| `orders = gcp:cloudsql "Orders" classifier "PostgreSQL 15"`            | `[Cloud SQL: PostgreSQL 15]`         |

Ostatni wiersz tabeli to rodzaj z biblioteki, który tak samo pisze najpierw swoją etykietę (`kindLabel`). `kindText false` w bloku stylu pomija tekst rodzaju ([Tekst rodzaju](element-style-keys.md#tekst-rodzaju)).

### Rodzaje z UML

Rodzaj z UML rysuje swoje klasyfikatory w cudzysłowie ostrokątnym, po własnym słowie kluczowym rodzaju, jeśli je ma:

| Zapis                                         | Rysunek                                       |
| --------------------------------------------- | --------------------------------------------- |
| `phone = uml:device "Phone" classifier "iOS"` | `«device, iOS»` nad etykietą                  |
| `a -[uml:merges]-> b classifier "deep"`       | Kreskowana strzałka z napisem `«merge, deep»` |

Słowo kluczowe, któremu UML daje własny rodzaj, zapisuje się jako ten rodzaj, a nie jako klasyfikator:

| Napisz              | Nie                                       |
| ------------------- | ----------------------------------------- |
| `uml:enumeration`   | `uml:class … classifier "enumeration"`    |
| `-[uml:includes]->` | `-[uml:depends]-> … classifier "include"` |

Taki klasyfikator wychwytują dwa ostrzeżenia. Rodzaj zadeklarowany na rodzaju z UML jest sprawdzany tak jak on.

| Klasyfikator                                                                                                   | Ostrzeżenie                                               |
| -------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------- |
| Jest słowem kluczowym dowolnego rodzaju z UML, bez względu na wielkość liter: `uml:node … classifier "device"` | Pokazuje rodzaj, który trzeba napisać, tutaj `uml:device` |
| Powtarza słowo kluczowe własnego rodzaju: `uml:device … classifier "device"`                                   | Mówi, że rodzaj już je rysuje                             |

## Rozdziały

### Składnia i znaczenie

- [Reguły leksykalne i gramatyka](syntax.md): wiersze i instrukcje, odstępy, komentarze, identyfikatory, ciągi, liczby i słowa kluczowe oraz nieformalna gramatyka.
- [Wiersze i instrukcje](lines.md): gdzie kończy się instrukcja, jak ciągnąć ją przez kilka wierszy, bloki oraz błędy, gdy wiersz stoi w złym miejscu, z przykładami.
- [Co kończy się ze swoim wierszem](line-ends.md): listy nazw, fakty końca linii i kroki zakończone nazwą, z przykładami i ich błędami.
- [Słowa kluczowe](keywords.md): wszystkie słowa kluczowe, gdzie są tak czytane, co robią i który rozdział je objaśnia.
- [Odwołania](references-and-diagnostics.md): czym jest identyfikator relacji, jak trasa podaje swoją linię i jak nazwa odnajduje swój element.
- [Semantyka](semantics.md): co oznacza każda instrukcja, układ i co się dzieje, gdy klauzula jest zapisana dwa razy.

### Elementy

- [Rodzaje elementów](element-kinds.md): rodzaje wbudowane, jaka może być nazwa rodzaju oraz ostrzeżenia o rodzaju lub kształcie, który nie pasuje.
- [Własne rodzaje](your-own-kinds.md): rodzaj elementu deklarowany w dokumencie, z podstawą, kształtem, wyglądem i przegródkami.
- [Kontenery i zagnieżdżanie](containers.md): które elementy mogą zawierać inne, jak widok rysuje i układa kontener, co nim nie jest (porty i grupy) oraz zagnieżdżanie na płótnie.
- [Co może zawierać inne elementy](what-can-contain-other-elements.md): rodzaje, których elementy nie zawierają innych.
- [Granice](boundaries.md): jak rysuje się element z dziećmi, jego rozmiar i to, co ma w rogu.
- [Przegródki](compartments-and-ends.md): wiersze tekstu, które element wymienia w swoim prostokącie, na przykład atrybuty klasy, i jak rodzaj deklaruje swoje przegródki.

### Porty, przyłączone elementy i grupy

- [Porty](ports-and-groups.md): punkty na krawędzi elementu, w których kończą się linie, z ich stroną, kolejnością i rodzajami.
- [Przyłączone elementy i linie na liniach](attached-elements.md): `on`, które przyłącza element do innego elementu lub do linii, oraz linie, które kończą się na linii.
- [Należenie do grup](belonging-to-groups.md): `in` dla torów, regionów i innych grup, które biegną w poprzek drzewa elementów.
- [Zbiory kategorii i łuki wykluczające](category-sets-and-exclusive-arcs.md): dwa kształty rysowane z linii, które do nich należą.

### Relacje

- [Rodzaje relacji](relationship-kinds.md): co oznacza linia, rodzaje z bibliotek i Twoje własne.
- [Końce relacji](relationship-ends.md): co `source` i `target` mówią o każdym końcu: rola, liczność, nawigowalność, agregacja i kwalifikatory.
- [Interfejsy udostępniane i wymagane](provided-and-required-interfaces.md): kule i gniazda z UML, rysowane z linii do interfejsu, albo listy nazw w prostokącie komponentu.

### Widoki i scenariusze

- [Widoki](views-and-scenarios.md): widoki modelu i to, co obejmują.
- [Scenariusze](scenarios.md): scenariusze i ich kroki, rysowane jako diagramy sekwencji albo na prostokątach.
- [Notacje](notations.md): `notation er:chen`, co notacja zmienia w widoku i co rysują notacje bibliotek ER i UML.
- [Notatki i dekoracje](decorations-and-connectors.md): notatki, wolny tekst, ramki i legendy, które należą do jednego widoku i go objaśniają.
- [Strzałki do dekoracji i od nich](decoration-arrows.md): linia od notatki, tekstu, ramki lub legendy do elementu albo do innej dekoracji.

### Przypięcia, obrócone elementy, trasy i łączniki

- [Diagramy swobodne](freeform.md): diagramy rysowane ręcznie, które trzymają w tekście swoją geometrię i wygląd.
- [Przypięcia wewnątrz kontenera](pins-inside-a-container.md): skąd liczy się punkt w `pin … at`.
- [Obrócone elementy](turned-elements.md): co obraca `rotate` i których wskazówek wtedy nie stosuje.
- [Trasy](routes.md): zgięcia i końce linii w widoku stałym oraz linie na jednym torze.
- [Łączniki](connectors.md): rysowanie długiej linii jako pary podpisanych łączników albo jako łącznika do innej strony.

### Style, motywy i kształty

- [Style i motywy](styles-and-themes.md): motywy, bloki stylu, ich selektory i wartości oraz kolory.
- [Który styl wygrywa](which-style-wins.md): w jakiej kolejności działają motywy, rodzaje i bloki stylu.
- [Gotowe style](predefined-styles.md): znaczniki kolorów, które ma każdy motyw, i ich próbki.
- [Własne motywy](your-own-themes.md): motyw deklarowany w dokumencie, z kluczami i regułami.
- [Klucze stylu elementów](element-style-keys.md): klucze wyglądu elementu.
- [Klucze stylu linii](line-style-keys.md): klucze linii, jej zakończenia i miejsce etykiety.
- [Kształty podstawowe](base-shapes.md): co przyjmuje `shape`.

### Biblioteki i modele w kilku plikach

- [Rodzaje elementów z bibliotek](library-element-kinds.md): rodzaje, które dodaje biblioteka, na przykład `acme:topic`, jak rysowane są ich elementy i co jest zgłaszane.
- [Rodzaje z wbudowanych bibliotek](built-in-library-kinds.md): rodzaje C4, UML, BPMN, CMMN, DMN, ER, schematów blokowych, AWS i Google Cloud oraz jak pisze się nazwę biblioteki.
- [Co rysują wbudowane biblioteki](library-drawings.md): rysunek każdego rodzaju z biblioteki i rozmiary, które niektóre mają własne.
- [Fakty rodzajów](kind-facts.md): klauzule deklarowane przez rodzaj z biblioteki, na przykład `trigger timer`: ich typy, gdzie się je pisze i co jest zgłaszane.
- [Modele w kilku plikach](models-in-several-files.md): `import "people.draw"`, co wnosi import, nazwy wspólne dla plików i skąd aplikacje czytają importowane pliki.

### Właściwości i inne narzędzia

- [Właściwości, które czyta DiaDraw](libraries-and-facts.md): klucze `drawio.` i `bpmn.` w `prop`, które czyta DiaDraw, i co każdy z nich przechowuje.
- [Usunięte klucze właściwości](removed-property-keys.md): klucze właściwości `uml.` i `bpmn.`, które są teraz klauzulami, rodzajami i faktami, oraz jak zapisuje się atrybut BPMN.
- [Diagramy zaimportowane z draw.io](drawio-diagrams.md): motyw `drawio` i co zapisuje import.
- [Pułapki dla użytkowników Structurizr](gotchas-for-structurizr-users.md): co wygląda tak samo, a znaczy coś innego.

### Komunikaty i ponowny zapis

- [Komunikaty](diagnostics.md): jak zgłaszany jest błąd i jakie są błędy.
- [Ostrzeżenia](warnings.md): wiersze, które nie zrobiłyby nic albo zrobiłyby coś innego, niż mówią, oraz sprawdzanie notacji.
- [Zasady ponownego zapisu](round-trip-rules.md): jak zmiana na płótnie zmienia tekst.

[Gramatyka](../diadraw.grammar) jest zapisana jako materiał do wglądu. Jak czytany jest tekst, mówi [Kod DiaDraw](../guide/code.md#jak-czytany-jest-tekst), dla osób, które nad nim pracują.

<!-- repository-only -->

_Ten opis powstał z pomocą AI. Widzisz błąd? [Daj nam znać](https://github.com/nullptr-soft/diadraw/issues/new?template=feedback.yml)._

<!-- /repository-only -->

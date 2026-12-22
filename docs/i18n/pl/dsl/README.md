# Język DSL DiaDraw

Jedna gramatyka dla wszystkich typów diagramów: w bloku `model`, wzorowanym na Structurizr, definiujesz elementy i relacje tylko raz, a w blokach `view` wybierasz je, rozmieszczasz i określasz ograniczenia. Pliki z rozszerzeniem `.draw` są źródłem prawdy, dzięki czemu w Git łatwo porównywać wersje diagramów i przeglądać zmiany.

Gramatykę opisuje plik [`diadraw.grammar`](../diadraw.grammar). Zapis w notacji Lezer służy jako specyfikacja; żaden program go nie kompiluje. Parser rdzenia (`src/dsl/src/syntax.cpp`) to napisany ręcznie, odporny na błędy parser z rekurencyjnym zstępowaniem. Buduje drzewo opisane przez gramatykę, z takimi samymi nazwami węzłów. Funkcja `parse(source)` (`src/dsl/src/lower.cpp`) przekształca drzewo składniowe w operacje na modelu i zwraca model, komunikaty diagnostyczne z numerami wierszy i kolumn oraz mapę źródła. Funkcja `print(model)` zapisuje tekst w postaci kanonicznej; dla każdego pliku z korpusu zapis i ponowne parsowanie dają niezmieniony model.

Ten dokument opisuje język. Do czego służą poszczególne funkcje i kiedy ich używać, wyjaśnia [podręcznik użytkownika](../guide/README.md). Zasady, według których projektowany jest język, opisuje [dsl-principles.md](../dsl-principles.md) (po angielsku).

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
  layout layered direction right
  pin shop.db below shop.web    // written by a canvas drag
}
```

`->` rysuje zwykłą linię, a `<->` linię z grotami na obu końcach. Relacja może też mówić, jakiego jest rodzaju, a rodzaj wnosi swój rysunek: `->>` to przepływ **asynchroniczny** (skrót od `-[async]->`, rysowany kreskami), a `book -[uml:inherits]-> item` to dziedziczenie, rysowane pustym trójkątem z biblioteki uml (zob. [Rodzaje relacji](styles-and-themes.md#rodzaje-relacji)). W modelu `-->` jest błędem, który wskazuje `->>` i `->`; w scenariuszu `-->` oznacza odpowiedź (zob. [Scenariusze](views-and-scenarios.md#scenariusze)).

Słowa używane w tej dokumentacji:

- **Element** to coś w modelu (`web = container …`); płótno rysuje go jako **prostokąt**.
- **Relacja** łączy dwa elementy (`web -> db`); płótno rysuje ją jako **linię**.
- **Nazwa** elementu to identyfikator przed `=` (`web`), a jego **etykieta** to tekst w cudzysłowie po rodzaju (`"Web app"`), który pokazuje płótno. Bez etykiety pokazywana jest nazwa, a w przypadku rodzaju z biblioteki, który rysuje własną etykietę ([`kindLabel`](../libraries.md#rodzaje-elementów)), etykieta rodzaju. Jego **identyfikator** to ścieżka nazw z kropkami (`shop.web`), w inspektorze jako Id. Model i JSON przechowują etykietę w polu `name`.
- **Etykieta** relacji to jej tekst w cudzysłowie (`"writes"`), a jej **nazwa** to opcjonalny identyfikator przed `=` (`writes = web -> db`), który staje się jej identyfikatorem.
- **Klasyfikator** (`classifier "…"`, dowolnie wiele razy) to krótki wiersz obok etykiety elementu: czym element jest (`entity`) albo z czego jest zbudowany (`Postgres`). To nie klasyfikator z UML, który oznacza sam typ elementu (klasę, interfejs); tutaj to wiersz, który UML nazywa stereotypem, a C4 technologią. Pokazuje go rysunek rodzaju: klasa lub obiekt umieszcza `«entity, Java»` nad nazwą, każdy inny rodzaj `[React, TypeScript]` pod nią, ramka `Shop [Kubernetes]` obok, a relacja `[HTTPS]` pod etykietą albo zamiast niej, gdy jej nie ma. Rodzaje C4 (`person`, `system`, `container`, `component`, `database`, `queue` i rodzaje [biblioteki c4](../libraries.md#biblioteki-wbudowane)) piszą najpierw swój typ, tak jak C4: `[Container: React, TypeScript]`, `Shop [Software System: Kubernetes]`, a bez klasyfikatora `[Software System]`. Rodzaj z biblioteki może tak samo pisać najpierw swoją etykietę (`kindLabel`): `gcp:cloudsql "Orders" classifier "PostgreSQL 15"` pokazuje `[Cloud SQL: PostgreSQL 15]`. Każdy rodzaj z UML ujmuje go w cudzysłów ostrokątny, po własnym słowie kluczowym rodzaju, jeśli je ma: `uml:device "Phone" classifier "iOS"` pokazuje `«device, iOS»` nad nazwą, a `a -[uml:merges]-> b classifier "deep"` to przerywana strzałka z napisem `«merge, deep»`. Słowo kluczowe, któremu UML daje własny rodzaj, zapisuje się jako ten rodzaj, nie jako klasyfikator: `uml:enumeration`, nie `uml:class … classifier "enumeration"`, oraz `-[uml:includes]->`, nie `-[uml:depends]-> … classifier "include"`. Klasyfikator, który jest słowem kluczowym dowolnego rodzaju z UML, bez względu na wielkość liter, daje ostrzeżenie podające rodzaj do zapisania (`uml:node … classifier "device"` to `uml:device`), a taki, który powtarza słowo kluczowe własnego rodzaju (`uml:device … classifier "device"`), ostrzeżenie, że rodzaj już je rysuje. Rodzaj zadeklarowany na rodzaju z UML jest sprawdzany jak on.

## Rozdziały

- [Diagramy swobodne](freeform.md): diagramy rysowane ręcznie lub zaimportowane z draw.io, które trzymają w tekście swoją geometrię i wygląd.
- [Style i motywy](styles-and-themes.md): bloki stylów, style predefiniowane, własne motywy i rodzaje oraz rodzaje relacji.
- [Widoki i scenariusze](views-and-scenarios.md): widoki modelu i to, co obejmują, oraz scenariusze rysowane jako diagramy sekwencji.
- [Notatki, dekoracje i łączniki](decorations-and-connectors.md): notatki, legendy i inne dekoracje oraz rysowanie długiej linii jako pary łączników.
- [Reguły leksykalne i gramatyka](syntax.md): odstępy, komentarze, identyfikatory, napisy, liczby i słowa kluczowe oraz nieformalna gramatyka.
- [Semantyka](semantics.md): co oznacza każda instrukcja i co się dzieje, gdy klauzula jest zapisana dwa razy.
- [Przegródki, końce i `on`](compartments-and-ends.md): przegródki, `on`, linie na liniach i końce linii.
- [Porty i grupy](ports-and-groups.md): porty, interfejsy dostarczane i wymagane oraz grupy, zbiory kategorii i łuki wykluczające.
- [Właściwości, rodzaje z bibliotek i fakty rodzajów](libraries-and-facts.md): właściwości odczytywane przez DiaDraw, rodzaje z bibliotek, notacje i fakty rodzajów.
- [Odwołania, diagnostyka i ponowny zapis](references-and-diagnostics.md): jak odwołuje się do linii, diagnostyka, zasady ponownego zapisu i pułapki dla użytkowników Structurizr.

## Otwarte kwestie

Otwarte zadania dotyczące języka DSL i jego edycji z płótna są śledzone na [liście zadań](../backlog.md#dsl).

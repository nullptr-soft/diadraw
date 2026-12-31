# Formatowanie tekstu

**Format source** porządkuje tekst otwartego diagramu. Wcina każdy wiersz zgodnie z głębokością bloków `{ … }`, w których stoi, i wyrównuje odstępy między słowami, więc tekst wpisany ręcznie lub wklejony wygląda jak reszta.

```
model {
    customer=person "Customer"
  shop = system "Shop" {
  web = container "Web app"   classifier "React"
      }
customer->shop.web "places order"   // the main flow
}
```

staje się

```
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
  }
  customer -> shop.web "places order" // the main flow
}
```

Formatowanie to jedna zmiana, więc cofa ją jedno **Undo** (⌘Z lub Ctrl+Z).

## Gdzie to znaleźć

| Gdzie                                              | Wybierz                                                                                                                      |
| -------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------- |
| W aplikacji internetowej i w aplikacji na komputer | **Edit ▸ Format source** albo **Format source** w menu **⋯** obok nagłówka **Source** lub w menu prawego przycisku w tekście |
| W VS Code                                          | **Format Document**, które działa też na plikach `.draw`                                                                     |
| Wszędzie                                           | Skrót ⇧⌥F (Shift+Alt+F). W VS Code w Linuksie to Ctrl+Shift+I                                                                |

Trzy ustawienia formatowania są w menu **⋯** obok nagłówka **Source**, a aplikacja pamięta je dla wszystkich diagramów. W VS Code otwórz **Settings** i wyszukaj `diadraw.format`.

| Ustawienie           | Możliwości                                 | Domyślnie | W VS Code                                                     |
| -------------------- | ------------------------------------------ | --------- | ------------------------------------------------------------- |
| **Indentation**      | 2, 3, 4 lub 8 spacji                       | 2 spacje  | Rozmiar tabulatora z edytora, do 8 spacji                     |
| **Wrap properties**  | Never, Longer Than 80, 100 lub 120, Always | Never     | **Wrap Properties**: `never`, `80`, `100`, `120` lub `always` |
| **Group statements** | Włączone lub wyłączone                     | Wyłączone | **Group Statements**                                          |

## Co zmienia

Formatowanie zmienia tylko odstępy.

| Co                                  | Po formatowaniu                                                                                                   |
| ----------------------------------- | ----------------------------------------------------------------------------------------------------------------- |
| Wiersz                              | Wcięty o rozmiar wcięcia za każdą `{`, w której się znajduje                                                      |
| Wiersz, który kontynuuje instrukcję | O jeden stopień głębiej niż wiersz, w którym zaczyna się instrukcja                                               |
| Komentarz we własnym wierszu        | Wcięty tak jak wiersz pod nim, a przed `}` tak jak instrukcje bloku                                               |
| `{` na początku wiersza             | Wcięta tak jak jej instrukcja                                                                                     |
| Słowa                               | Jedna spacja odstępu: jedna wokół `=` i strzałek, po przecinku i przed komentarzem `//`, żadnej przed przecinkiem |
| Koniec wiersza                      | Spacje znikają, z wyjątkiem tych po tekście, którego cudzysłów nie jest jeszcze zamknięty                         |
| Puste wiersze                       | Z dwóch lub więcej zostaje jeden, a te zaraz po `{` lub tuż przed `}` znikają                                     |

To, które wiersze kontynuują instrukcję, wynika z tekstu w takiej postaci, w jakiej jest zapisany, według [reguł wierszy](../dsl/lines.md). Wiersz wcięty głębiej niż początek instrukcji zostaje o stopień głębiej, więc formatowanie nigdy nie przenosi wiersza z jednej instrukcji do drugiej.

Nic innego się nie zmienia:

- Instrukcje zostają w zapisanej kolejności, chyba że włączysz [Group statements](#grupowanie-instrukcji).
- Komentarze zostają tam, gdzie są.
- Wiersze nie są łączone ani dzielone, chyba że włączysz [Wrap properties](#zawijanie-właściwości).
- Wiersze wewnątrz ciągu blokowego `"""` przesuwają się razem z wierszem, w którym się on zaczyna, więc opis brzmi potem tak samo.

Formatowany jest też tekst z błędami. Tam, gdzie wcięcie zmieniłoby jego znaczenie, każdy wiersz zachowuje swoje dotychczasowe wcięcie.

## Rozmiar wcięcia

Rozmiar wcięcia to liczba spacji na każdy poziom wcięcia. Używa go też klawisz **Tab** w tekście:

| Klawisz                                    | W tekście                                                                                 |
| ------------------------------------------ | ----------------------------------------------------------------------------------------- |
| **Tab**                                    | Wpisuje spacje do następnego miejsca wcięcia albo wcina zaznaczone wiersze o jeden poziom |
| **Shift+Tab**                              | Zdejmuje jeden poziom                                                                     |
| **Tab**, gdy otwarta jest lista uzupełnień | Przyjmuje wybraną pozycję                                                                 |
| **Esc**, potem **Tab**                     | Przenosi fokus poza tekst                                                                 |

## Zawijanie właściwości

Element lub relacja z wieloma właściwościami, na przykład z importu z draw.io, daje długi wiersz tekstu. **Wrap properties** umieszcza każdą właściwość w osobnym wierszu, wyrównaną pod rodzajem po `=` albo o jedno wcięcie głębiej w relacji bez nazwy:

```
n1_0 = process "1.0"
       tag "blue ellipse"
       prop "drawio.id" "4"
```

| Wybór                                                        | Kiedy każda właściwość ma osobny wiersz                                                          |
| ------------------------------------------------------------ | ------------------------------------------------------------------------------------------------ |
| **Never**, domyślnie                                         | Nigdy: podziały wierszy zostają tam, gdzie są                                                    |
| **Longer Than 80**, **Longer Than 100**, **Longer Than 120** | Gdy instrukcja w jednym wierszu byłaby dłuższa niż tyle znaków. Krótsza wraca do jednego wiersza |
| **Always**                                                   | Gdy instrukcja ma dwie lub więcej właściwości. Z jedną zostaje w jednym wierszu                  |

Zawijane są tylko deklaracje elementów i relacje w bloku `model`. Ich właściwości to `classifier`, `tag`, `description`, `prop`, `in`, `on` oraz fakty ich rodzaju, na przykład `trigger` lub `condition`.

Wiersze przegródek klasy (`attribute …`, `method …`) i końce relacji (`source …`, `target …`) zawsze mają osobne wiersze, gdy zawijanie jest włączone. Stoją o jedno wcięcie głębiej, tak jak zapisuje je `diadraw format`, albo równo z pozostałymi właściwościami, gdy i te są zawinięte.

Niektóre instrukcje nie są zawijane tak, jak można by się spodziewać:

- Instrukcja zachowuje własne podziały wierszy, gdy wśród jej właściwości stoi komentarz lub ciąg blokowy `"""` oraz gdy przeniesienie wierszy zmieniłoby to, jak odczytuje ją DiaDraw.
- W tekście z błędami błąd może wstrzymać zawijanie w całym bloku `model { … }`, którego dotyczy, aż do poprawienia.
- Komentarz `//` na końcu instrukcji nie liczy się do jej długości.
- **Never** zachowuje wiersze, ale wcina każdą zawiniętą właściwość o jeden stopień, jak każdy wiersz, który kontynuuje instrukcję.

## Grupowanie instrukcji

**Group statements** układa w grupy instrukcje każdego bloku `model { … }` i bloku `{ … }` każdego elementu w nim: najpierw elementy (razem z blokami `group`), potem relacje, a potem scenariusze. Między dwiema grupami stoi jeden pusty wiersz.

```
model {
  customer = person "Customer"
  customer -> shop "places order"
  shop = system "Shop"
}
```

staje się

```
model {
  customer = person "Customer"
  shop = system "Shop"

  customer -> shop "places order"
}
```

W obrębie grupy instrukcje zachowują zapisaną kolejność i puste wiersze między nimi. Reszta trzyma się tych reguł:

- Instrukcja zabiera ze sobą komentarze: te między nią a poprzednią instrukcją oraz komentarz na końcu jej ostatniego wiersza.
- Komentarze po ostatniej instrukcji bloku zostają na jego końcu.
- Widoki, style i motywy nie są grupowane, a kolejność bloków w pliku się nie zmienia.

Diagram zostaje taki sam, więc blok zachowuje kolejność, gdy grupowanie zmieniłoby rysunek. Tak jest, gdy relacja miałaby minąć element, którego własny blok `{ … }` zawiera relacje: DiaDraw rysuje relacje w kolejności tekstu, więc późniejsza leży na wierzchu.

Własny blok elementu i tak jest grupowany. Kolejność zachowuje też blok, którego nie da się odczytać, który ma dwie instrukcje w jednym wierszu albo którego `}` stoi w wierszu za instrukcją.

## W wierszu poleceń

`diadraw format` to inne narzędzie. Zapisuje plik od nowa z samego diagramu, w jedynej kanonicznej postaci DiaDraw, więc układa instrukcje we własnej kolejności i pomija komentarze.

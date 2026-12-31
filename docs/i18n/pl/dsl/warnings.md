# Ostrzeżenia

Ostrzeżenie dotyczy wiersza, który inaczej nie zrobiłby nic albo zrobiłby coś innego, niż mówi. Diagram i tak jest rysowany. `diadraw check` wypisuje ostrzeżenie w takiej postaci:

```text
shop.draw:9:11: warning: Unknown style key "fil"; did you mean fill?
```

Rozdział [Komunikaty](diagnostics.md) opisuje błędy oraz to, jak komunikat podaje wiersz i kolumnę.

## Rodzaje i kształty

- Nieznany rodzaj elementu, z rodzajem, o który pewnie chodziło, albo z rodzajem rysującym kształt, którego użyto jak rodzaju.
- Rodzaj z biblioteki, której aliasu nie deklaruje żaden `import`.
- Rodzaj z wbudowanej biblioteki, którego ona nie ma. Ostrzeżenie pokazuje najbliższy albo mówi, co napisać zamiast rodzaju relacji lub kształtu z tej biblioteki.
- `shape`, który przeczy rodzajowi.

## Interfejsy

- Linia `uml:provides` lub `uml:requires`, która kończy się na czymś innym niż interfejs.
- Nazwa z listy `provided` lub `required` komponentu, którą nosi jakiś interfejs, gdy nie łączy ich żadna linia tego rodzaju. Ostrzeżenie pokazuje linię, którą trzeba napisać.

Reguły opisuje rozdział [Interfejsy udostępniane i wymagane](provided-and-required-interfaces.md).

## Klucze stylu i kolory

- Klucz stylu podobny do znanego.
- Kolor, który nie jest ani szesnastkowy, ani nazwany w sieci WWW. Ostrzeżenie pokazuje nazwę, o którą pewnie chodziło, `#`, którego wymaga zapis szesnastkowy, albo nazwę, przed którą stoi `#`.
- Nazwa koloru w bloku zapisana nie małymi literami.
- Słowo tam, gdzie klucz stylu przyjmuje liczbę.
- `1` lub `0` przy kluczu typu włącz/wyłącz w bloku.

## Bloki stylu

- Klucz, którego notatka, tekst, ramka lub strzałka nie rysuje.
- Blok stylu dla rodzaju, którego nie ma żaden element i który nie jest wbudowany, zadeklarowany w dokumencie ani nie pochodzi z używanej biblioteki.
- Blok stylu dla znacznika, którego nie ma żaden element.
- `side` portu inne niż `north`, `south`, `east` lub `west`.
- `side` w bloku dla elementu lub rodzaju, który nie jest portem.

## Klauzula zapisana dwa razy

Klauzula przyjmująca jedną wartość i zapisana dwa razy to ostrzeżenie, a wygrywa ostatnia poprawna (zobacz [Klauzula zapisana dwa razy](semantics.md#klauzula-zapisana-dwa-razy)):

| Gdzie                          | Co zapisano dwa razy                                                                           |
| ------------------------------ | ---------------------------------------------------------------------------------------------- |
| W jednej deklaracji            | `description`, `shape`, `style`, `on`, `in`, klucz `prop` albo fakt z jedną wartością          |
| W jednym bloku                 | Klucz                                                                                          |
| W jednym widoku                | `layout`, `theme`, `notation` lub `autonumber`                                                 |
| W widoku, dla jednego elementu | `pin … at`, `size`, `rotate`, `layout of` albo `pin … first` lub `last`                        |
| W widoku, dla jednej linii     | `route`                                                                                        |
| Dla modelu                     | Jego tytuł lub `description`, w tym samym pierwszym wierszu `model` albo w innym bloku `model` |

## Widoki

- `notation` widoku z aliasem, którego nie deklaruje żaden `import`, albo z notacją, której nie ma jego biblioteka.
- Widok z zakresem, który nie może nic pokazać.
- Element w `include`, który leży wewnątrz elementu pominiętego przez `exclude` widoku.
- Rodzaj lub znacznik w `include`, gdy wszystko, co wybiera, jest pominięte, a część tylko ze względu na to, w czym leży.

`layout of`, które niczego nie przesuwa, też jest ostrzeżeniem. Niczego nie przesuwa:

- W widoku, którego układ nie jest `layered`.
- Dla zakresu samego widoku. Ostrzeżenie pokazuje wiersz `layout`, który trzeba napisać zamiast tego.
- Dla elementu, którego widok nie rysuje albo w którym nic nie rysuje.
- Ze `spacing`, które należy do widoku.

`pin … first` lub `last` jest ostrzeżeniem w widoku, którego układ nie jest `layered`, bo nie ma on warstw, oraz gdy wskazuje element dwa razy. Gdy `tag "…"` w jednym z dwóch takich wierszy wybiera element, który przypina też drugi, mówi o tym późniejszy wiersz i to on wygrywa.

`tag "…"` w `align` albo w `pin … first` lub `last` jest ostrzeżeniem:

- Gdy widok nie rysuje niczego, co ten znacznik wybiera.
- Gdy stoi w wierszu dwa razy albo wiersz ma też jego znacznik bez rodzaju.
- Gdy wszystko, co wybiera, leży wewnątrz lub wokół pozostałych elementów `align`.
- Gdy zostawia w `align` jeden element.
- Gdy znaczniki w wierszach widoku wybierają razem ponad 100 000 elementów, przy czym element liczy się raz na każdy wiersz.

## Elementy zamknięte i pętle

- Zamknięty element z dziećmi (predefiniowany proces), do którego wnętrza nie zagląda żaden widok: nie ma `view … of` tego elementu ani widoku, który wymienia krok z jego wnętrza.
- Linia między `fc:loop` a krokiem w jego wnętrzu.

## Importy

- Plik importowany dwa razy przez jeden plik.
- Jedna biblioteka, której dwa pliki używają w dwóch zakresach wersji.

## Widoki sekwencji i scenariusze

- Uczestnik, którego widok sekwencji wyklucza albo którego jego `include` nie wybiera.
- `include` w takim widoku, który wymienia linie życia w innej kolejności, niż są rysowane. Ostrzeżenie pokazuje `order`, które trzeba napisać.
- `autonumber` w widoku, który nie rysuje żadnego scenariusza.

W widoku, który rysuje swój scenariusz na prostokątach, ostrzeżeniami są też:

- `autonumber`, bo tam komunikaty zawsze są numerowane.
- `connector` lub `route`.
- Każdy komunikat, którego końca widok nie rysuje.

## Łączniki

- Drugi `connector` dla jednej linii w widoku. Wygrywa ostatni.
- `route` dla linii, którą widok rysuje jako łączniki.
- Łącznik z pustą etykietą albo z etykietą, którą mają już linie do innych elementów.
- Łącznik, którego widok nie może narysować.
- Łącznik linii, która kończy się na innej linii.

Reguły opisuje rozdział [Łączniki](connectors.md).

## Strzałki

- Strzałka, która kończy się na elemencie, którego widok nie rysuje.
- Ta sama strzałka zapisana dwa razy albo w obie strony, co jeden raz wyraża `{ startArrow classic }`.
- Strzałka od notatki do elementu, obok którego notatka stoi, bo ta linia jest już rysowana.
- Strzałka między ramką a elementem, wokół którego jest ona narysowana, bo nie ma miejsca, żeby ją narysować.

Reguły opisuje rozdział [Strzałki](decoration-arrows.md).

## Relacje

`shape` lub `description` przy relacji jest pomijane z ostrzeżeniem.

## Sprawdzanie notacji

Sprawdzanie notacji, uruchamiane na życzenie, dodaje ostrzeżenia dla elementu, linii lub kształtu, które nie pochodzą z biblioteki, z której jest większość prostokątów widoku. Przy remisie rozstrzyga `notation` widoku.

| Gdzie                                         | Jak je uruchomić                   |
| --------------------------------------------- | ---------------------------------- |
| Wiersz poleceń                                | `diadraw check --lint`             |
| Aplikacja internetowa i aplikacja na komputer | **Edit ▸ Check notation**          |
| VS Code                                       | Ustawienie `diadraw.checkNotation` |

Domyślnie jest wyłączone i nie zmienia niczego na rysunku. Zobacz [Sprawdzanie notacji widoku](../guide/notation-check.md).

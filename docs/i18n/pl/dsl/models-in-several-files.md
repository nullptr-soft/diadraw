# Modele w kilku plikach

Model można podzielić na kilka plików. `import` czyta inny plik `.draw` i dodaje do tego pliku to, co tamten deklaruje. Dzięki temu wiele plików może rysować jeden model trzymany w jednym miejscu:

```
// people.draw
model {
  customer = person "Customer"
  bank = system "Bank" tag "external"
}
```

```
// checkout.draw
import "people.draw"

model {
  shop = system "Shop"
  customer -> shop "buys from"
  shop -> bank "takes payments"
}

view checkout { include * }
```

## Co wskazuje wiersz importu

`import` importuje też bibliotekę (`import "uml"`, zobacz [Importowanie biblioteki](../libraries/importing.md)). Ciąg, który kończy się na `.draw`, wskazuje plik, a każdy inny bibliotekę, więc ścieżka pliku zawsze kończy się na `.draw`.

Ciąg to ścieżka pliku liczona od folderu pliku, w którym jest zapisana, z `/` między folderami w każdym systemie: `"people.draw"`, `"shared/people.draw"`, `"../model/people.draw"`.

| Zapis                            | Wynik                                                                      |
| -------------------------------- | -------------------------------------------------------------------------- |
| `as` po pliku                    | Błąd: nazw z pliku używa się tak, jak są tam zapisane                      |
| Ścieżka bezwzględna, URL lub `\` | Błąd, dzięki czemu folder z plikami otwiera się wszędzie, gdzie go pobrano |

`import` czyta tu plik `.draw`. Przeniesienie do DiaDraw pliku w innym formacie (draw.io, PlantUML, Mermaid, …) to konwersja, którą robią importery (zobacz [Zasady ponownego zapisu](round-trip-rules.md)). Wiersz `import` ich nie uruchamia.

## Co przynosi import

| Z importowanego pliku                            | Przychodzi                           |
| ------------------------------------------------ | ------------------------------------ |
| Jego importy bibliotek                           | Tak                                  |
| Jego rodzaje, motywy i bloki stylu               | Tak                                  |
| Jego model: elementy, linie, grupy i scenariusze | Tak                                  |
| To, co ten plik sam importuje                    | Tak                                  |
| Jego widoki                                      | Nie: każdy plik rysuje własne widoki |
| `theme`, który wybiera                           | Nie                                  |

## Jedna przestrzeń nazw

Importowanych identyfikatorów używa się tak, jak są tam zapisane (`customer`, a nie `people.customer`): pliki mają wspólną przestrzeń nazw.

| Zadeklarowane w dwóch plikach                        | Wynik                                                                      |
| ---------------------------------------------------- | -------------------------------------------------------------------------- |
| Element, nazwana linia, scenariusz, rodzaj lub motyw | Błąd, który wskazuje drugi plik                                            |
| Linie bez nazwy między tymi samymi dwoma elementami  | Są numerowane, tak jak w jednym pliku                                      |
| `group "Backend"`                                    | Dwa prostokąty z etykietą Backend, tak jak dwie takie grupy w jednym pliku |

Grupy nie są nazwami. Element umieszcza się w grupie w pliku, który tę grupę deklaruje.

Nazwa z importu nie może być rodzajem z tego pliku ani z innego importu, i odwrotnie: błąd mówi, który plik co deklaruje.

## Biblioteki w kilku plikach

| Dwa pliki importują                      | Wynik                                              |
| ---------------------------------------- | -------------------------------------------------- |
| Tę samą bibliotekę pod tym samym aliasem | Dozwolone                                          |
| Dwie różne biblioteki pod jednym aliasem | Błąd przy `import`                                 |
| Dwa zakresy wersji jednej biblioteki     | Ostrzeżenie, które mówi, który zakres jest czytany |

## Bloki stylu

Bloki stylu z importu stoją przed własnymi blokami pliku, więc gdy oba ustawiają ten sam klucz, wygrywają własne.

Każdy plik sprawdza własne bloki stylu względem tego, co sam deklaruje i importuje. Aby trzymać wygląd w osobnym, wspólnym pliku, pisz bloki dla znaczników i rodzajów (`style tag "external" { … }`). Blok dla elementu, który deklarują dopiero pliki importujące, wywołuje ostrzeżenie po otwarciu pliku z tym blokiem, a nie w plikach, które go importują.

## Pliki czytane raz, cykle i błędy

| Przypadek                                                                  | Wynik                                       |
| -------------------------------------------------------------------------- | ------------------------------------------- |
| Plik importowany przez kilka plików, które importuje dokument              | Jest czytany raz                            |
| Plik importujący plik, który importuje go z powrotem, choćby okrężną drogą | Błąd, który wymienia cały łańcuch           |
| Plik importowany dwa razy przez ten sam plik                               | Ostrzeżenie                                 |
| Plik, którego nie da się odczytać                                          | Błąd przy jego ścieżce                      |
| Błąd w importowanym pliku                                                  | Błąd z nazwą tego pliku, wierszem i kolumną |
| Ostrzeżenie w importowanym pliku                                           | Widać je po otwarciu tamtego pliku          |
| Import w nowym dokumencie                                                  | Błąd, dopóki dokument nie zostanie zapisany |

Błąd importowanego pliku ma postać `people.draw:3:5: …`. Nowy dokument nie ma jeszcze folderu i dlatego jego importy są błędami.

## Na płótnie

Na płótnie możesz importowany element dodać do widoku, przypiąć, obrócić, połączyć, zmienić jego rozmiar i poprowadzić jego linie: te instrukcje zapisują się w tym pliku.

Zmiana tego, co deklaruje import, jest odrzucana z komunikatem, który mówi, jaki plik otworzyć, a DiaDraw nigdy nie zapisuje do tego pliku niczego z importu. Odrzucane są:

- zmiana nazwy i usunięcie importowanego elementu
- edycja takiego elementu w panelu Properties
- dodanie do niego dziecka
- umieszczenie elementu w importowanej grupie
- edycja bloku stylu, który przyniósł import

## Skąd czytane są importowane pliki

Aplikacja internetowa czyta importowane pliki z miejsca, z którego otwarto diagram:

| Skąd otwarto diagram                       | Skąd czytane są jego importy                                                     |
| ------------------------------------------ | -------------------------------------------------------------------------------- |
| Plik w aplikacji na komputer               | Folder tego pliku                                                                |
| Ta przeglądarka, Google Drive lub OneDrive | Inne diagramy w tym miejscu: `import "people.draw"` znajduje diagram `people`    |
| Pojedynczy plik otwarty w przeglądarce     | Znikąd: strona nie może czytać z jego folderu, więc importów nie da się odczytać |

Aplikacje czytają importowane pliki ponownie, gdy któryś zmieni się na dysku. Serwer języka czyta je przy każdej edycji.

Niektóre narzędzia dostają sam tekst, bez pliku, od którego można by czytać importy: formatowanie ciągu przez C ABI, biblioteka dla Pythona i `parse` z modułu WebAssembly. Takie narzędzie zgłasza importy z tekstu jako błędy, a wiersze `import` zapisuje bez zmian.

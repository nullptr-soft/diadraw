# Podręcznik użytkownika DiaDraw

Ten podręcznik jest dla osób rysujących diagramy w DiaDraw: w edytorze tekstu, na płótnie albo tu i tu. Wyjaśnia, do czego służą poszczególne funkcje i kiedy ich używać. Dokładna składnia jest w [dokumentacji DSL](../dsl/README.md); podręcznik odsyła do niej, zamiast ją powtarzać.

## Rozdziały

### Orientacja w aplikacji

- [Czym jest DiaDraw](what-is-diadraw.md): tekst i płótno, model i jego widoki, co można narysować i kiedy lepiej sprawdzi się inne narzędzie.
- [Instalacja DiaDraw](install.md): aplikacja internetowa, której nie trzeba instalować, aplikacja na komputer w każdym systemie, wiersz poleceń i to, co buduje się ze źródeł.
- [Co nowego](releases.md): co dodała każda wersja i co zmienić w diagramie zapisanym w starszej.
- [Przegląd aplikacji](tour.md): części okna ponumerowane na obrazku i gdzie znaleźć to, czego szuka się na początku.
- [Samouczek na płótnie](canvas-tutorial.md): rysowanie małego sklepu internetowego myszą, w sześciu krokach, każdy z obrazkiem.
- [Ściągawka](cheat-sheet.md): ta część języka, której potrzebuje większość diagramów, na jednej stronie.
- [Gdzie szukać pomocy](help.md): menu Help, lista czynności myszy i klawiszy oraz miejsce, w którym zmienia się klawisz.
- [Samouczki w aplikacji](tutorials.md): przegląd i pozostałe samouczki z **Help ▸ Tutorials**, czego uczy każdy z nich i co uznają jego kroki.
- [Ukrywanie tekstu i właściwości](panels.md): całe okno dla płótna, ponowne pokazanie tekstu i panelu oraz prezentacja na pełnym ekranie.
- [Czyszczenie płótna](clear-canvas.md): zaczynanie otwartego diagramu od nowa, kiedy aplikacja najpierw pyta i jak Undo go przywraca.

### Rozmieszczanie kształtów

- [Przesuwanie elementów](moving.md): przeciąganie prostokąta, ustawianie go względem sąsiadów, przeciąganie do kontenera i z kontenera oraz przesuwanie kilku naraz.
- [Zmiana rozmiaru i obracanie](resize-and-rotate.md): powiększanie, zmniejszanie i obracanie prostokąta oraz wiersze `size` i `rotate`, które to zapisują.
- [Układy](layouts.md): algorytmy układu, który wybrać oraz jak działają z nimi wskazówki i kontenery.
- [Rysowanie ręczne w widokach o stałym układzie](fixed-views.md): przesuwanie prostokątów, zmiana ich rozmiaru i zginanie linii na płótnie oraz wiersze `pin` i `route`, które to zapisują.
- [Grupowanie kształtów](grouping.md): umieszczanie kształtów w ramce z tytułem, czym różni się ona od kontenera i jak rozgrupować kształty.
- [Siatka](grid.md): pokazywanie siatki na płótnie i wyrównywanie do niej przy przesuwaniu, zmianie rozmiaru i zginaniu.
- [Prowadnice wyrównania](alignment-guides.md): jak przeciągany prostokąt przyciąga się do linii sąsiednich prostokątów i jak to wyłączyć.

### Linie

- [Relacje](relationships.md): łączenie elementów, strzałki i etykiety, porty i interfejsy oraz rysowanie linii jako łączników.
- [Przełączanie linii](reconnecting-lines.md): przenoszenie końca linii do innego elementu, portu lub innej linii i co zapisuje wtedy płótno.
- [Zakończenia i style linii](line-styles.md): strzałki, romby, kurze stopki i inne zakończenia oraz linie kropkowane, podwójne, krzywe i zaokrąglone.
- [Właściwości relacji na płótnie](relationship-properties.md): panel linii, jej końce, rodzaj i nazwa oraz nazwy, które aplikacja odrzuca.
- [Identyfikatory i nazwy relacji](relationship-ids.md): identyfikator, który ma każda linia, kiedy nadać linii nazwę i co dzieje się z jednym i drugim po przełączeniu.

### Widoki

- [Co pokazuje widok](what-a-view-shows.md): wybór tego, czego dotyczy widok i co pokazuje, usuwanie kształtu z jednego widoku i kolejność widoków.
- [Adnotacje w widoku](annotating-a-view.md): dodawanie notatek, tekstu, ramek i legend do jednego widoku, ich edycja i przyłączanie oraz strzałki, które od nich prowadzą.
- [Edycja kroków diagramu sekwencji](scenario-steps.md): panel Steps, dodawanie i wpisywanie kroków, przenoszenie ich do ramek i z ramek, usuwanie, tytuł scenariusza i usuwanie scenariusza razem z jego widokami.
- [Sprawdzanie notacji widoku](notation-check.md): ostrzeżenia o kształtach i liniach spoza notacji widoku i to, jak DiaDraw rozpoznaje tę notację.

### Właściwości i wygląd

- [Edycja właściwości na płótnie](element-properties.md): panel Properties dla elementu, co zapisuje każde pole, oraz opisy.
- [Zmiana nazwy elementu](renaming.md): w panelu Properties, na płótnie albo w tekście, i co zmienia się razem z nazwą.
- [Wygląd jednego elementu](element-look.md): jego kształt, ustawienia w sekcji Appearance, paleta i próbnik kolorów oraz blok stylu, który zapisują.
- [Style i motywy na płótnie](styles-and-themes.md): bloki stylu dla rodzajów, znaczników i relacji oraz gotowe kolory.
- [Motywy na płótnie](themes.md): wybór wbudowanego motywu dla dokumentu albo jednego widoku i tworzenie własnego z kluczami i regułami.

### Praca w tekście

- [Uzupełnianie podczas pisania](completion.md): lista tego, co pasuje w miejscu kursora, kiedy się otwiera, jakich używa klawiszy i co gdzie proponuje.
- [Formatowanie tekstu](formatting.md): co zmienia Format source, czego nie rusza i jakie ma ustawienia.
- [Zwijanie bloków w tekście](folding.md): ukrywanie bloku `model`, `view` albo kontenera za strzałką na marginesie i ponowne pokazywanie go.
- [Usuwanie właściwości z importu](import-properties.md): usuwanie tego, co import zachował dla draw.io lub Structurizr, z diagramu, który tam nie wróci.

### Pliki i udostępnianie

- [Eksport diagramu](exporting.md): formaty, nazwa pliku i wybór jednego widoku albo wszystkich.
- [Google Drive i OneDrive](cloud-storage.md): otwieranie i zapisywanie diagramów w obu usługach, co DiaDraw tam widzi i jak zarejestrować własną kompilację.

### Rodzaje diagramów

- [Przykłady](examples.md): siedemnaście przykładowych diagramów dostępnych w aplikacjach, co pokazuje każdy z nich i jak go otworzyć.
- [Diagramy C4](c4-diagrams.md): osoby, systemy, kontenery i komponenty jako jeden model z widokiem dla każdego poziomu.
- [Rysowanie schematów blokowych na płótnie](flowcharts.md): dodawanie symboli, zmiana rodzaju kroku lub linii, praca wewnątrz pętli i dołączanie komentarzy.
- [Diagramy sekwencji](sequence-diagrams.md): komunikaty, odpowiedzi, wybory i pętle jako kroki scenariusza.
- [Rysowanie diagramów UML na płótnie](uml.md): dodawanie rodzajów UML, elementy wewnątrz innych i na ich krawędzi, przegródki oraz linie do interfejsu.
- [Rysowanie diagramów ER na płótnie](er-diagrams.md): dodawanie encji, atrybutów i związków, klucze, liczność każdego końca, zbiory kategorii i łuki wykluczające.
- [Diagramy BPMN](bpmn-diagrams.md): zdarzenia, zadania, bramki, pule i tory.
- [Diagramy AWS i Google Cloud](cloud-diagrams.md): usługi podawane z nazwy, z ikonami i ramkami każdego dostawcy.
- [Diagramy swobodne](freeform-diagrams.md): prostokąty tam, gdzie je położysz, z wyglądem, jaki im nadasz.

### Agenci, dokumenty i kod

- [Import i eksport](import-export.md): narzędzia, których pliki DiaDraw odczytuje i zapisuje, i co przenosi każdy import.
- [Wiersz poleceń](command-line.md): sprawdzanie, rysowanie, formatowanie i konwertowanie diagramów w terminalu, skrypcie lub CI.
- [DiaDraw w VS Code](vscode.md): polecenia rozszerzenia, co dodaje ono do tekstu i płótna oraz jego ustawienia.
- [Rysowanie z agentami AI](agents.md): serwer MCP (`diadraw mcp`) i umiejętność dla Claude Code, dzięki którym agent pisze, sprawdza, rysuje i poprawia diagramy.
- [Diagramy w Markdownie](markdown.md): zapisywanie diagramu jako bloku ` ```diadraw ` i rysowanie go w witrynach z dokumentacją lub w przeglądarce.
- [Diagramy w Confluence](confluence.md): makro DiaDraw dla Confluence Cloud, jego edytor i publikowanie plików `.draw` z repozytorium na stronach.
- [DiaDraw w Pythonie](python.md): pakiet `diadraw`, który sprawdza, formatuje, rysuje i importuje diagramy ze skryptu.

### Kontakt z nami

- [Zgłaszanie błędów i przekazywanie opinii](feedback.md): dwa formularze, co aplikacja wypełnia za Ciebie i czego nigdy nie wysyła.
- [Kod DiaDraw](code.md): dla osób, które zmieniają DiaDraw albo wywołują go z programu: jak jest zbudowany, jak czyta tekst i jakie nazwy ma model.

<!-- repository-only -->

_Ten podręcznik powstał z pomocą AI. Widzisz błąd? [Napisz do nas](https://github.com/nullptr-soft/diadraw/issues/new?template=feedback.yml)._

<!-- /repository-only -->

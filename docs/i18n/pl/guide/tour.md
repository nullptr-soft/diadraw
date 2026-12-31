# Przegląd aplikacji

Aplikacja internetowa i aplikacja na komputer mają takie samo okno. Ta strona nazywa jego części i mówi, gdzie jest to, czego szuka się najpierw.

![Okno aplikacji z dwunastoma ponumerowanymi częściami: menu, przełącznik Source, Split i Canvas, trzy przyciski, tekst, wiersz stanu, cofanie, Add shape, widoki, płótno, powiększenie, siatka i Properties](images/window.png)

## Części okna

| Część                                       | Do czego służy                                                                                                   |
| ------------------------------------------- | ---------------------------------------------------------------------------------------------------------------- |
| 1 · Menu                                    | Wszystkie polecenia. W aplikacji na komputer są na pasku menu systemu albo u góry okna                           |
| 2 · **Source**, **Split**, **Canvas**       | Pokazują tekst, oba edytory albo samo płótno. Zobacz [Ukrywanie tekstu i właściwości](panels.md)                 |
| 3 · **Present**, **Share link**, **Export** | Pokazują diagram na pełnym ekranie, kopiują link, który go zawiera, albo zapisują go jako obraz lub plik         |
| 4 · Tekst                                   | Diagram jako tekst. To właśnie zapisuje DiaDraw                                                                  |
| 5 · Wiersz stanu                            | Ile problemów ma tekst i gdzie jest kursor. Kliknij liczbę problemów, aby przejść do pierwszego                  |
| 6 · Cofanie i ponawianie                    | Jedna historia dla tekstu i płótna                                                                               |
| 7 · **Add shape**                           | Wszystkie kształty tak, jak wyglądają, z wyszukiwaniem. Zobacz [Dodawanie kształtu](#dodawanie-kształtu)         |
| 8 · Widok                                   | Który widok rysuje płótno. Lista służy też do dodawania, zmiany nazwy i usuwania [widoków](what-a-view-shows.md) |
| 9 · Płótno                                  | Narysowany widok. To, co tu zmienisz, zapisuje się w tekście                                                     |
| 10 · Powiększenie                           | Mniej, z powrotem do 100%, więcej oraz **Fit view**                                                              |
| 11 · Siatka                                 | Pokazuje lub ukrywa [siatkę](grid.md)                                                                            |
| 12 · **Properties**                         | Nazwa, rodzaj i wygląd tego, co zaznaczono. Przycisk nad panelem otwiera go i zamyka                             |

Ciemny pasek przy zaznaczonym prostokącie zawiera to, co robi się z nim najczęściej: **Rename**, **Connect**, **Duplicate** i, pod trzema kropkami, więcej.

## Jeden diagram, dwie strony

Dokument ma jeden `model`, który mówi, co istnieje, i jeden lub więcej widoków `view`. Płótno rysuje jeden widok naraz.

- Zmień tekst, a płótno zmieni się już podczas pisania.
- Zmień coś na płótnie, a w tekście zmienią się tylko te wiersze, które muszą.
- Zaznacz prostokąt na płótnie, a tekst wskaże wiersz, który go deklaruje.

Błąd w tekście jest podkreślony, a wiersz nad płótnem mówi, co jest nie tak. Reszta diagramu nadal się rysuje.

## Dodawanie kształtu

Kliknij **Add shape** albo naciśnij Shift+A. Lista zaczyna się od kształtów podstawowych, potem idą biblioteki: schematy blokowe, UML, ER, BPMN, C4, chmury i inne.

![Add shape z wybraną biblioteką Flowchart: jej rodzaje w grupach, każdy z małym obrazkiem](images/add-shape.png)

## Gdzie co znaleźć

| Aby                                    | Użyj                                                                                                                       |
| -------------------------------------- | -------------------------------------------------------------------------------------------------------------------------- |
| Otwierać i zapisywać diagramy          | Menu **File**: pliki na komputerze, w tej przeglądarce albo na [Google Drive lub OneDrive](cloud-storage.md)               |
| Zacząć od przykładu                    | **File ▸ Examples…**, gdzie [przykłady](examples.md) są ułożone według notacji                                             |
| Przenieść diagram z innego narzędzia   | **File ▸ Import…**: Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN i CMMN. Zobacz [Import i eksport](import-export.md) |
| Zapisać obraz                          | **Export**: [SVG, PNG, PDF i inne](exporting.md)                                                                           |
| Pokazać komuś diagram                  | **Share link**: sam link zawiera dokument, więc nie pośredniczy żaden serwer                                               |
| Zmienić prostokąt lub linię            | Zaznacz ją i użyj [panelu Properties](element-properties.md)                                                               |
| Zmienić tekst na prostokącie lub linii | Kliknij go dwukrotnie                                                                                                      |
| Połączyć dwa prostokąty                | Zaznacz jeden i przeciągnij okrągły uchwyt z jego boku na drugi. Zobacz [Relacje](relationships.md)                        |
| Uporządkować tekst                     | **Edit ▸ Format source**. Ustawienia opisuje strona [Formatowanie tekstu](formatting.md)                                   |
| Zobaczyć gesty i klawisze              | **Help ▸ Mouse and keyboard** albo F1                                                                                      |

## Przegląd w samej aplikacji

**Help ▸ Tutorials ▸ Take the tour** uczy tego samego okna w praktyce: cztery kroki, około dwóch minut. Zobacz [Samouczki w aplikacji](tutorials.md).

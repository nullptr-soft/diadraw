# Import i eksport

DiaDraw odczytuje pliki siedmiu innych narzędzi i formatów i zapisuje pięć formatów.

| Format                         | Import                                          | Eksport                |
| ------------------------------ | ----------------------------------------------- | ---------------------- |
| [Mermaid](#mermaid)            | `.mmd`, `.mermaid`                              |                        |
| [PlantUML](#plantuml)          | `.puml`, `.plantuml`                            |                        |
| [Structurizr](#structurizr)    | `.dsl`, `.json`                                 |                        |
| [draw.io](#drawio)             | `.drawio`, `.xml`, `.drawio.svg`, `.drawio.png` | `.drawio`              |
| [BPMN](#bpmn-dmn-i-cmmn)       | `.bpmn`, `.xml`                                 | `.bpmn`                |
| [DMN i CMMN](#bpmn-dmn-i-cmmn) | `.dmn`, `.cmmn`, `.xml`                         |                        |
| Obrazy                         |                                                 | `.svg`, `.png`, `.pdf` |

## Jak importować

| Gdzie                                         | Jak                                                          |
| --------------------------------------------- | ------------------------------------------------------------ |
| Aplikacja internetowa i aplikacja na komputer | **File ▸ Import…**, wybierz format, a potem **Choose file…** |
| VS Code                                       | **DiaDraw: Import Diagram…**                                 |
| Wiersz poleceń                                | `diadraw import diagram.mmd -o diagram.draw`                 |

Powstaje nowy dokument. Importowany plik się nie zmienia.

To, na co w DiaDraw nie ma miejsca, zostaje pominięte, a Ty dostajesz listę takich rzeczy z numerami wierszy w pliku. Aplikacja pokazuje ją nad płótnem, VS Code na panelu Problems, a wiersz poleceń ją wypisuje.

## Jak eksportować

| Gdzie                                         | Jak                                                |
| --------------------------------------------- | -------------------------------------------------- |
| Aplikacja internetowa i aplikacja na komputer | **File ▸ Export…** albo **Export** na górnym pasku |
| VS Code                                       | **DiaDraw: Export Diagram…**                       |
| Wiersz poleceń                                | `diadraw render diagram.draw -o diagram.svg`       |

[Eksport diagramu](exporting.md) opisuje okno dialogowe, nazwy plików i zawartość PDF.

## Mermaid

| Importowane                                             | Nieimportowane                                 |
| ------------------------------------------------------- | ---------------------------------------------- |
| Schematy blokowe, diagramy sekwencji, klas, stanów i ER | Wykresy Gantta, kołowe i ćwiartkowe            |
| C4, mapy myśli, diagramy wymagań i architektury         | Ścieżki użytkownika, osie czasu i grafy Git    |
|                                                         | Tablice Kanban, diagramy bloków i kilka innych |

Style, ikony i linki są pomijane. Układ diagramu DiaDraw robi samodzielnie.

## PlantUML

| Importowane                                                         | Nieimportowane              |
| ------------------------------------------------------------------- | --------------------------- |
| Diagramy klas, obiektów, komponentów, wdrożenia i przypadków użycia | Wykresy Gantta              |
| Diagramy stanów, czynności i sekwencji                              | Diagramy czasowe i sieciowe |
| C4-PlantUML, mapy myśli i WBS                                       | JSON, YAML i kilka innych   |

`!include` z C4-PlantUML działa bez połączenia z internetem: DiaDraw ma jego kopię.

## Structurizr

Odczytywane są i DSL, i JSON przestrzeni roboczej, z każdym rodzajem widoku oprócz widoków obrazów. Widok dynamiczny staje się [scenariuszem](../dsl/scenarios.md), rysowanym jako ponumerowane linie między prostokątami.

JSON zawiera położenia, więc jego prostokąty zostają na swoich miejscach. Widoki z DSL rozmieszcza DiaDraw.

[Pułapki dla użytkowników Structurizr](../dsl/gotchas-for-structurizr-users.md) wymieniają słowa, które tutaj znaczą coś innego.

## draw.io

Prostokąty zachowują położenia i rozmiary, a linie swój przebieg. Każda strona staje się widokiem.

| Chcesz                             | Zrób to                                                             |
| ---------------------------------- | ------------------------------------------------------------------- |
| Odesłać później diagram do draw.io | Zostaw zaznaczone **Keep draw.io properties**                       |
| Mieć czysty tekst                  | Odznacz to albo później [usuń te właściwości](import-properties.md) |
| Powierzyć układ diagramu DiaDraw   | Zaimportuj diagram w wierszu poleceń z `--geometry drop`            |

Obraz, w którym draw.io zapisał też diagram, jest odczytywany, gdy jego nazwa kończy się na `.drawio.svg` lub `.drawio.png`. Jeśli kończy się inaczej, zmień ją.

Eksport zapisuje każdy widok jako stronę. Jak wygląda tekst po imporcie, mówi strona [Diagramy zaimportowane z draw.io](../dsl/drawio-diagrams.md).

## BPMN, DMN i CMMN

Kształty zachowują swoje położenia, a każdy diagram z pliku staje się widokiem. Kształty stają się rodzajami z bibliotek [bpmn](../libraries/bpmn.md#import-i-eksport), [dmn](../libraries/dmn.md) i [cmmn](../libraries/cmmn.md).

BPMN może wrócić: eksport zapisuje BPMN 2.0 razem z jego diagramami.

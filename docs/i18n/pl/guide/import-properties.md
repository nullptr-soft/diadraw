# Usuwanie właściwości z importu

Import zachowuje część danych drugiego narzędzia jako właściwości, które widać w tekście:

```
api = process "API" prop "drawio.id" "2" prop "drawio.style" "rounded=1;whiteSpace=wrap;html=1;"
```

Jeśli zamierzasz dalej pracować nad diagramem w DiaDraw i nigdy go nie odesłać, możesz je usunąć.

| Gdzie                                              | Jak                                                                                                               |
| -------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------- |
| W aplikacji internetowej i w aplikacji na komputer | Wybierz **Diagram ▸ Remove import properties**                                                                    |
| W wierszu poleceń                                  | `diadraw strip shop.draw --write` albo `-o out.draw`, aby dostać kopię i nie ruszać pliku; bez obu wypisuje wynik |
| W agencie AI                                       | [Narzędzie](agents.md#co-może-agent) `strip`, dla plików z `write: true`                                          |

W aplikacjach przywraca je jedno **Undo** (Ctrl+Z lub ⌘Z na Macu).

## Co znika, a co zostaje

| Znika                | Zapisał import z | Do czego służą                                                                                                                           |
| -------------------- | ---------------- | ---------------------------------------------------------------------------------------------------------------------------------------- |
| Wszystkie `drawio.*` | draw.io          | Większość z nich odczytuje eksport do draw.io: identyfikator, styl, etykietę HTML i zakotwiczenie każdej komórki. Warstwa to tylko zapis |
| `structurizr.style`  | Structurizr      | Zapis stylów elementu. Te, które import zna, stały się wyglądem; pozostałe są tylko tutaj                                                |

Wszystko inne zostaje w zapisanej postaci, razem z komentarzami: nazwy, notatki, wygląd, pozycje i właściwości z Twoimi własnymi danymi. Zostają też te właściwości z innych importów:

| Zostaje                           | Zapisał import z | Dlaczego                                               |
| --------------------------------- | ---------------- | ------------------------------------------------------ |
| `sprite`, `type`, `order`, `tags` | C4-PlantUML      | Nic nie odróżnia ich od Twoich                         |
| `bpmn.*`                          | BPMN             | Zapisuje je z powrotem [eksport do BPMN](exporting.md) |
| `dmn.id`, `cmmn.id`               | DMN, CMMN        | To identyfikatory z samego pliku                       |

Zmienia się tylko otwarty plik. Inne pliki, które on importuje, zachowują swoje właściwości.

## Co zmienia

Diagram jest rysowany tak samo, z wyjątkiem wiersza typu w kształcie z palety C4 draw.io, który nadal korzysta z `drawio.style`.

Późniejszy eksport do draw.io nadaje każdej komórce nowy identyfikator i tworzy jej styl z jej wyglądu. Znika to, co mówiły tylko własne dane draw.io:

- Kształt z szablonu wraca jako zaokrąglony prostokąt.
- Etykieta traci kolory i czcionki swoich części.
- Zakotwiczenie lub dorobione zdarzenie początkowe staje się zwykłą komórką.

W wierszu poleceń nie ma cofania, więc zachowaj plik `.drawio` albo kopię.

Plik ze [starszego importu](../dsl/drawio-diagrams.md#plik-ze-starszego-importu), który zgłasza błąd, napraw przed usunięciem właściwości. Bez `drawio.id` z tego błędu robi się po jednym na każdy wygląd, a żaden nie mówi, by napisać `theme drawio`.

Aby od razu pominąć właściwości draw.io, zobacz [Import bez właściwości draw.io](../dsl/drawio-diagrams.md#import-bez-właściwości-drawio).

# Czym jest DiaDraw

DiaDraw to darmowy program do rysowania diagramów jako tekst i na płótnie. Jedno i drugie pokazuje ten sam model: wpisz wiersz, a pojawi się prostokąt; przeciągnij prostokąt, a tekst się dostosuje.

```diadraw example title="Sklep internetowy"
model {
  customer = person "Customer"
  shop = container "Web shop"
  orders = database "Orders"
  bank = system "Bank"

  customer -> shop "buys"
  shop -> orders "stores"
  shop -> bank "charges the card"
}

view overview {
  include *
  layout direction right
}
```

## Tekst i płótno

| Gdzie pracujesz | Ty                                                                      | DiaDraw                                                                |
| --------------- | ----------------------------------------------------------------------- | ---------------------------------------------------------------------- |
| W tekście       | Mówisz, co istnieje i co jest z czym połączone                          | Rozmieszcza prostokąty i prowadzi linie                                |
| Na płótnie      | Dodajesz, łączysz, przeciągasz, podpisujesz i kolorujesz kształty myszą | Zapisuje to, co robisz, w kilku wierszach, a resztę zostawia bez zmian |

Możesz używać jednego i nigdy nie otworzyć drugiego. Zapisywany jest tekst, mały plik `.draw`. Prostokąt nie ma w nim współrzędnych, dopóki nie przeciągniesz go w wybrane miejsce, więc zmianę diagramu łatwo odczytać z różnic w Git.

## Jeden model, wiele diagramów

Większość programów do rysowania przechowuje stronę z kształtami. DiaDraw przechowuje **model**, czyli to, co istnieje i jak jest połączone, i rysuje jego **widoki**. Zmień etykietę usługi raz, a pokaże ją każdy widok.

Resztę wyjaśnia strona [DiaDraw w dziewięciu pojęciach](https://nullptr-soft.github.io/diadraw/pl/learn/concepts/).

## Co możesz narysować

- [Architektura oprogramowania w C4](c4-diagrams.md)
- [Schematy blokowe](flowcharts.md)
- [Diagramy sekwencji](sequence-diagrams.md)
- [UML](uml.md)
- [Diagramy ER bazy danych](er-diagrams.md)
- [Procesy biznesowe w BPMN](bpmn-diagrams.md)
- [Systemy w AWS i Google Cloud](cloud-diagrams.md)

Wszystko inne [rysuj swobodnie](freeform-diagrams.md): sam ustawiasz każdy kształt.

## Jeśli używasz innego narzędzia

| Rysujesz w                                 | Co się zmienia                                                                                                                                   | Twoje diagramy                                       |
| ------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------ | ---------------------------------------------------- |
| draw.io lub podobnym programie z płótnem   | Układ powstaje sam, a Ty nadal możesz przesuwać elementy. Plik to tekst, który da się czytać. Zaimportowana strona zachowuje położenie kształtów | [Importuj `.drawio`](import-export.md#drawio)        |
| Mermaid lub PlantUML                       | Jeden język dla wszystkich typów diagramów, które rysuje, i płótno do tego, co łatwiej przeciągnąć niż napisać                                   | [Importuj oba](import-export.md)                     |
| Structurizr                                | Ta sama idea modelu z widokami, więcej typów diagramów i płótno                                                                                  | [Importuj](import-export.md#structurizr)             |
| Narzędziu do modelowania, które czyta BPMN | Proces jest tekstem obok Twojego kodu                                                                                                            | [Importuj `.bpmn`](import-export.md#bpmn-dmn-i-cmmn) |

## Kiedy lepsze będzie inne narzędzie

| Potrzebujesz                     | W DiaDraw                                                                                       |
| -------------------------------- | ----------------------------------------------------------------------------------------------- |
| Kilku osób w jednym diagramie    | Dwie osoby nie mogą edytować go jednocześnie. Mogą udostępniać sobie pliki, linki i gałęzie Git |
| Odręcznych szkiców               | Nie ma pióra                                                                                    |
| Wykresów liczb lub harmonogramów | Nie ma wykresów kołowych, słupkowych ani Gantta                                                 |

## Gdzie działa i gdzie zostają Twoje diagramy

[Aplikacja internetowa](https://nullptr-soft.github.io/diadraw/app/) nie wymaga instalacji ani konta. Jest też aplikacja na komputer, narzędzie wiersza poleceń, rozszerzenie do VS Code i nie tylko: wymienia je strona [Instalacja DiaDraw](install.md).

Diagram zostaje tam, gdzie go zapiszesz: na dysku, w przeglądarce albo na [Twoim własnym Google Drive lub OneDrive](cloud-storage.md). DiaDraw nie ma serwera, który przechowywałby diagramy.

DiaDraw to otwarte oprogramowanie na licencji MIT. Ikony AWS i Google Cloud zachowują warunki swoich właścicieli: wymienia je strona [Credits](../credits.md).

## Co dalej

[Narysuj swój pierwszy diagram](https://nullptr-soft.github.io/diadraw/pl/start/first-diagram/). Zajmie to kilka minut i nie trzeba nic instalować.

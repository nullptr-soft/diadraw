# Biblioteki kształtów

Biblioteka to zestaw rzeczy, którymi dokument może rysować, z własną nazwą i wersją. To przez biblioteki rozszerza się DiaDraw: wtyczka jest biblioteką.

| Biblioteka zawiera   | Co to jest                                                                  |
| -------------------- | --------------------------------------------------------------------------- |
| **Kształty**         | Rysunki                                                                     |
| **Kształty złożone** | Kształty narysowane z innych kształtów                                      |
| **Rodzaje**          | Rodzaje elementów, których nie ma wbudowanych w DSL                         |
| **Rodzaje relacji**  | Rodzaje linii, każdy z własnym rysunkiem                                    |
| **Fragmenty**        | Kawałki tekstu DiaDraw do wstawienia                                        |
| **Motywy**           | Motywy, które dokument może wybrać                                          |
| **Notacje**          | Inne sposoby rysowania rodzajów z biblioteki                                |
| **Odwzorowania**     | Nazwy, których dla jej kształtów używają inne narzędzia; czytają je importy |

Dokument wymienia biblioteki, których używa, a aplikacja je znajduje. Rysowanie i importowanie nigdy nie korzystają z sieci.

```
import "c4"
import "cloud-icons@^2.1" as icons

style user { shape c4:person }
style fn { shape icons:function }

model {
  user = person "User"
  fn = component "Handler" classifier "Node"
  user -> fn
}
```

Dwa bloki stylu nadają elementom po jednym kształcie z każdej biblioteki. [Importowanie biblioteki](libraries/importing.md) wyjaśnia wiersz `import` i to, jak dokument zapisuje nazwy z biblioteki.

## Rozdziały

### Korzystanie z bibliotek

- [Importowanie biblioteki](libraries/importing.md): wiersz `import`, jego alias i zakres wersji oraz to, jak dokument zapisuje nazwy, które dodaje biblioteka.
- [Wyszukiwanie biblioteki](libraries/resolution.md): gdzie `import` znajduje swoją bibliotekę: wersja przypięta w pliku blokady, pamięć podręczna, a potem biblioteki wbudowane.
- [Polecenia diadraw lib](libraries/commands.md): tworzenie, budowanie, pakowanie, dodawanie, instalowanie i wypisywanie bibliotek w wierszu poleceń oraz plik blokady, który zapisuje `lib add`.
- [Gdzie widać biblioteki](libraries/where-libraries-show-up.md): co CLI, serwer języka, edytor internetowy i moduł rysujący robią z bibliotekami dokumentu.

### Biblioteki wbudowane

- [Biblioteki wbudowane](libraries/built-in-libraries.md): 21 bibliotek dostarczanych z DiaDraw, w tym zestawy ikon PlantUML, i jak są wbudowane w silnik.
- [Biblioteka c4](libraries/c4.md): rodzaje C4, które nie są wbudowane: aplikacje przeglądarkowe i mobilne, środowiska, węzły i infrastruktura wdrożenia oraz instancje.
- [Biblioteka uml](libraries/uml.md): rodzaje elementów UML według grup, 25 rodzajów relacji z rysunkami oraz notacja dla list interfejsów.
- [Biblioteka er](libraries/er.md): rodzaje encja-związek i ich fakty, linie z kurzymi stopkami, trzy notacje do wyboru w widoku i to, co zapisuje import z Mermaid.
- [Diagramy ER i draw.io](libraries/er-drawio.md): które strony draw.io są czytane jako diagramy ER, jako co czytany jest każdy kształt i każda linia oraz co zapisuje eksport.
- [Biblioteka flowchart](libraries/flowchart.md): symbole i rodzaje linii schematu blokowego, rodzaje, które zawierają kroki, i co robią z nimi eksport do draw.io i import.

### Procesy, decyzje i sprawy

- [Biblioteka bpmn](libraries/bpmn.md): rodzaje BPMN, fakty, które rysują jego oznaczenia, linie i fragmenty, import i eksport oraz nazwy z wcześniejszych wersji.
- [Biblioteka dmn](libraries/dmn.md): rodzaje i wymagania diagramów wymagań decyzyjnych DMN, fakty decyzji i to, co zapisuje import.
- [Biblioteka cmmn](libraries/cmmn.md): rodzaje modeli spraw CMMN, fakty, które rysują jego oznaczenia, linie i to, co zapisuje import.

### Ikony chmurowe i szablony draw.io

- [Biblioteka aws](libraries/aws.md): usługi, zasoby i grupy AWS jako rodzaje, jej motyw i to, jak zapisują je importy z PlantUML, Structurizr i draw.io.
- [Biblioteka gcp](libraries/gcp.md): produkty i granice Google Cloud jako rodzaje, jej motyw i to, jak zapisują je importy z PlantUML, Structurizr i draw.io.
- [Szablony draw.io](libraries/drawio-stencils.md): zestawy szablonów draw.io jako biblioteki, na co pozwala ich licencja i dwa sposoby użycia własnej kopii.

### Tworzenie biblioteki

- [Manifest](libraries/manifest.md): `diadraw-library.json` z przykładem, tabelą pól oraz motywami, fragmentami, odwzorowaniami, przemianowanymi rodzajami i zależnościami.
- [Kształty i kształty złożone](libraries/shapes.md): klucze kształtu, trzy sposoby podania jego SVG, biblioteka przyjmująca dowolną nazwę kształtu oraz kształty narysowane z innych kształtów.
- [Paczki i oczyszczanie](libraries/bundles.md): co `lib build` umieszcza w paczce i jak rysunek jest oczyszczany, wtedy i przy każdym rysowaniu.
- [Licencje](libraries/licences.md): licencja, którą ma każda biblioteka, cztery wyniki sprawdzania i dwa wyjątki dla dostawców.

### Rodzaje elementów

- [Rodzaje w manifeście](libraries/kinds.md): czym jest rodzaj z biblioteki, klucze rodzaju i miejsca, w których je opisano, oraz rodzaj zbudowany na innym.
- [Jak rysowany jest rodzaj](libraries/kind-looks.md): kształt, kolory, klucze stylu i rozmiar rodzaju oraz rysunek składany z części według faktów elementu.
- [Nazwa, etykieta i przegródki rodzaju](libraries/kind-text.md): rodzaje, które ukrywają nazwę lub rysują pod nią swoją etykietę, stereotypy oraz przegródki, które deklaruje rodzaj.
- [Co mogą zawierać elementy rodzaju](libraries/kind-contents.md): rodzaje, które nie mogą zawierać innych, co rodzaj posiada, rodzaje zamknięte i rodzaje, które leżą na innym elemencie.
- [Tabele, wiersze, zbiory kategorii i łuki](libraries/kind-tables.md): cztery kształty podstawowe, które rysują element na podstawie jego dzieci lub linii, oraz oznaczenia wiersza.

### Rodzaje relacji, fakty i notacje

- [Rodzaje relacji w manifeście](libraries/relationships.md): rysunek, fakty i ustalone końce rodzaju linii, co rysuje liczność i jakie elementy taka linia łączy na płótnie.
- [Fakty w manifeście](libraries/facts.md): fakty, które deklaruje rodzaj elementu lub relacji, ich typy, wartości i wartości domyślne oraz to, co zgłasza `lib build`.
- [Notacje w manifeście](libraries/notations.md): inne sposoby rysowania rodzajów z biblioteki, które wybiera widok, oraz co notacja może zmieniać, a czego nie.
- [Co rysuje tylko notacja](libraries/notation-drawings.md): siedem kluczy, które przyjmuje tylko notacja, z owalami i rombami Chena, podtypami Barkera, obszarem klucza IDEF1X i listami interfejsów.

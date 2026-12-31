# Sprawdzanie notacji widoku

Diagram czyta się najlepiej, gdy wszystko na nim mówi jedną notacją: osoby, systemy i kontenery C4, klasy UML i ich linie albo kroki schematu blokowego. Czasem kształt z innej notacji jest dokładnie tym, czego chcesz, a czasem trafia tam przypadkiem.

Sprawdzanie notacji znajduje takie kształty, a decyzja należy do Ciebie. Jest wyłączone, dopóki go nie włączysz.

```diadraw example
import "uml"

model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
  }
  order = uml:class "Order"
}

view context {
  include *
}
```

Tutaj ostrzega ono o `order`, klasie UML w widoku z rodzajami C4:

```text
"order" is of kind uml:class, but view "context" draws mostly c4 kinds (3 of 4 counted elements)
```

## Włączanie

| Gdzie                                                               | Jak                                                              |
| ------------------------------------------------------------------- | ---------------------------------------------------------------- |
| W aplikacji internetowej i w aplikacji na komputer, raz             | Wybierz **Edit ▸ Check notation**                                |
| W aplikacji internetowej i w aplikacji na komputer, podczas pisania | Zaznacz **Check notation** w menu **⋯** obok nagłówka **Source** |
| W VS Code                                                           | Włącz ustawienie `diadraw.checkNotation`                         |
| W wierszu poleceń                                                   | Uruchom `diadraw check --lint file.draw`                         |
| W agencie AI                                                        | Przekaż `lint: true` narzędziu `check` [serwera MCP](agents.md)  |

**Edit ▸ Check notation** sprawdza diagram raz. Komunikat na dole płótna wymienia problemy diagramu, w tym te z notacją, albo mówi **No problems**.

Zaznaczone pole utrzymuje sprawdzanie podczas pisania, a aplikacja pamięta je dla wszystkich diagramów.

## Gdzie widać ostrzeżenia

| Gdzie                                                 | Co widać                                                                         |
| ----------------------------------------------------- | -------------------------------------------------------------------------------- |
| W tekście, w aplikacji z zaznaczonym polem            | Falowane podkreślenie. Wskaż je, aby przeczytać ostrzeżenie                      |
| W [wierszu stanu](panels.md#wiersz-stanu-pod-tekstem) | Licznik, na przykład `1 warning`. Kliknij go, aby przejść do pierwszego problemu |
| W VS Code                                             | Ostrzeżenie obok innych problemów tekstu                                         |
| W wierszu poleceń                                     | `file.draw:8:11: warning:` i komunikat, po jednym wierszu na każde               |

Ostrzeżenie to tylko rada. Diagram jest rysowany tak samo, a `diadraw check --lint` i tak kończy się powodzeniem.

## O czym ostrzega

Dla każdego widoku sprawdzanie ustala jego notację: bibliotekę, z której pochodzi większość prostokątów. Potem ostrzega o tym, co jest z innej biblioteki.

| Ostrzega o                                          | Na przykład                                          | Podkreślony jest     |
| --------------------------------------------------- | ---------------------------------------------------- | -------------------- |
| Elemencie rodzaju z innej biblioteki                | `uml:class` w widoku kontenerów                      | Rodzaj elementu      |
| Linii rodzaju z innej biblioteki                    | `web -[uml:inherits]-> api` między dwoma kontenerami | Zapis strzałki linii |
| Elemencie narysowanym jako kształt innej biblioteki | `style order { shape c4:person }` na klasie UML      | Wpis `shape`         |

Linia jest sprawdzana tam, gdzie rysuje ją widok: między jej końcami albo między prostokątami, które je zawierają. Kształt podany w zadeklarowanym rodzaju jest sprawdzany tak samo jak kształt z bloku stylu.

Każde ostrzeżenie wymienia wszystkie widoki, do których element lub linia nie pasuje:

```text
"order" is of kind uml:class, but views "context" and "containers" draw mostly c4 kinds
```

## Jak ustalana jest notacja widoku

Sprawdzanie liczy prostokąty, które rysuje widok, według bibliotek ich rodzajów i bierze bibliotekę, która ma ich najwięcej.

| Rodzaj prostokąta                                                           | Liczy się jako                                     |
| --------------------------------------------------------------------------- | -------------------------------------------------- |
| Z biblioteki, na przykład `uml:class`, `er:entity` lub `bpmn:task`          | Ta biblioteka, bez względu na alias w jej `import` |
| `person`, `system`, `container` lub `component`                             | `c4`                                               |
| Zadeklarowany, na przykład `kind service = container { }`                   | To, na czym jest oparty, tutaj `c4`                |
| `process`, `decision`, `start`, `end`, `group`, `port`, `database`, `queue` | Nic                                                |
| Oparty na `note`                                                            | Nic                                                |

Prostokąt, który nie liczy się jako nic, jest pomijany w liczeniu, a jego rodzaj nigdy nie dostaje ostrzeżenia.

Notacja zależy od tego, co rysuje widok, więc dodanie lub usunięcie prostokąta może ją zmienić. Widok z trzema kontenerami i dwiema klasami ostrzega o klasach. Jeszcze jedna klasa daje remis, a przy remisie nie ma ostrzeżeń.

Instrukcja [`notation`](../dsl/notations.md) widoku rozstrzyga remis na korzyść swojej biblioteki. Dwie encje i dwie klasy w widoku z `notation er:chen` dają ostrzeżenia o klasach, a ostrzeżenie mówi, że remis rozstrzygnęła instrukcja.

## Co nie jest sprawdzane

| Nie jest sprawdzane                                  | Dlaczego                                                     |
| ---------------------------------------------------- | ------------------------------------------------------------ |
| Diagram sekwencji                                    | Jego linie życia to wszystko, co bierze udział w scenariuszu |
| Obrys, który `include **` rysuje wokół sąsiada       | Pokazuje tylko, gdzie sąsiad się znajduje                    |
| Kształty w dokumencie z `theme drawio`               | Import z draw.io zachowuje wygląd z draw.io                  |
| Kształt bez aliasu biblioteki, na przykład `ellipse` | Nie należy do żadnej notacji                                 |

Sam sąsiad jest liczony, a w dokumencie z `theme drawio` nadal liczone są rodzaje.

Dokument bez widoku jest sprawdzany jako widok, który dostaje domyślnie. Ostrzeżenie nazywa go `default`.

## Gdy to celowe

Gdy chcesz mieć kształt z innej notacji, zostaw go. Wyłącz sprawdzanie, gdy nie jest już potrzebne: odznacz pole albo ustawienie w VS Code.

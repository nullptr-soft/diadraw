# Rysowanie diagramów UML na płótnie

Biblioteka uml ma rodzaje elementów UML, od klas i komponentów po stany, czynności i węzły wdrożenia, razem 55, oraz rodzaje linii UML. W aplikacji internetowej i w aplikacji na komputer dodajesz je, wypełniasz ich przegródki i wybierasz znaczenie każdej linii w Add shape i Properties.

```diadraw example
import "uml"

model {
  order = uml:class "Order"
    attribute "id: UUID"
    attribute "total: Money"
    method "place()"
  line = uml:class "OrderLine"
  payable = uml:interface "Payable"
  remark = uml:comment "Totals are in euro"
  order -[uml:composes]-> line
  order -[uml:provides]-> payable
  remark -[uml:annotates]-> order
}

view main {
  include *
}
```

| Aby                                 | Zrób to                                                           |
| ----------------------------------- | ----------------------------------------------------------------- |
| Dodać element                       | Wybierz go w **Add shape**, w grupie **UML**                      |
| Umieścić pin lub punkt na krawędzi  | Zaznacz element, a potem wybierz pin lub punkt                    |
| Umieścić element w innym            | Otwórz właściciela przez **Diagram ▸ Open inside** i dodaj go tam |
| Wypełnić przegródki klasy           | Wpisz je w polu **Compartments** w panelu Properties              |
| Wybrać, co znaczy linia             | Wybierz jej **Kind** w panelu Properties                          |
| Dołączyć komentarz lub ograniczenie | Narysuj od niego linię i ustaw jej rodzaj na `uml:annotates`      |

[Rodzaje z bibliotek wbudowanych](../dsl/built-in-library-kinds.md#uml) wymieniają te rodzaje, a [Co rysują biblioteki wbudowane](../dsl/library-drawings.md#uml) mówi, co rysuje każdy z nich.

## Dodawanie elementu UML

**Add shape** pokazuje bibliotekę pod **UML**, w ośmiu grupach. Samą listę opisuje [Dodawanie symbolu](flowcharts.md#dodawanie-symbolu).

| Grupa         | Rodzaje                                                                                                                                                                                                                                                                         |
| ------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Classifiers   | Klasa, obiekt, interfejs, typ danych, wyliczenie, sygnał, komponent, część, asocjacja n-arna, kolaboracja i jej użycie                                                                                                                                                          |
| Use cases     | Przypadek użycia, aktor                                                                                                                                                                                                                                                         |
| States        | Stan, region, historia płytka i głęboka, punkty wejścia i wyjścia, węzeł połączenia, zakończenie                                                                                                                                                                                |
| Control nodes | Węzły początkowy i końcowy, rozwidlenie, złączenie, decyzja, scalenie, koniec przepływu                                                                                                                                                                                         |
| Packages      | Pakiet, model, profil, stereotyp                                                                                                                                                                                                                                                |
| Annotation    | Komentarz, ograniczenie, zbiór generalizacji                                                                                                                                                                                                                                    |
| Deployment    | Węzeł, urządzenie, środowisko wykonawcze, artefakt, specyfikacja wdrożenia                                                                                                                                                                                                      |
| Activities    | Czynność, akcja, wywołanie zachowania, akcje wysłania sygnału, odbioru zdarzenia i zdarzenia czasowego, węzły obiektu i parametru czynności, piny wejściowe i wyjściowe, partycja czynności, region przerywalny, strukturalny węzeł czynności, region rozszerzenia i jego węzeł |

Kliknij rodzaj, aby go dodać. Pierwszy dodaje też `import "uml"`, a Undo usuwa jedno i drugie w dwóch krokach:

```
import "uml"

model {
  enumeration1 = uml:enumeration "New enumeration"
}
```

| Rodzaj                                                                                  | Jak nazywa się nowy element                                   |
| --------------------------------------------------------------------------------------- | ------------------------------------------------------------- |
| Większość rodzajów                                                                      | Tak jak rodzaj: „New accept event action”                     |
| Rodzaj, który nie rysuje nazwy: węzeł początkowy lub końcowy, rozwidlenie lub złączenie | Bez nazwy: `initial1 = uml:initial` rysuje tylko swoją kropkę |

Dokument, który importuje bibliotekę pod własną nazwą, zachowuje ją: przy `import "uml" as u` nowa klasa to `u:class`.

## Piny, punkty wejścia i punkty wyjścia

Pin oraz punkt wejścia lub wyjścia leżą na krawędzi elementu. Dlatego najpierw zaznacz akcję lub stan, a potem wybierz pin lub punkt. Trafi na zaznaczony element:

```
pay = uml:action "Pay" {
  inputpin1 = uml:inputpin "New input pin"
}
```

Gdy nic nie jest zaznaczone, nic się nie dodaje, a aplikacja prosi o zaznaczenie elementu.

## Elementy wewnątrz innych

Aby umieścić element w innym, na przykład stan w regionie lub akcję w czynności:

1. Zaznacz właściciela.
2. Wybierz **Diagram ▸ Open inside**. Płótno pokazuje widok właściciela.
3. Dodaj tam element przez **Add shape**.

Więcej o tym widoku mówi część [Kroki wewnątrz pętli](flowcharts.md#kroki-wewnątrz-pętli-lub-procesu-predefiniowanego). Punkty wejścia i wyjścia samego stanu leżą na krawędzi, wewnątrz której jesteś, więc widok tego stanu ich nie rysuje.

## Rodzaje i przegródki

Wszystkie trzy to pola panelu [Properties](panels.md#panel-properties):

| Co zmienić              | Zaznacz | Pole                                    |
| ----------------------- | ------- | --------------------------------------- |
| Rodzaj elementu         | Element | **Kind**, w sekcji **General**          |
| Atrybuty i metody klasy | Klasę   | **Compartments**, w sekcji **Advanced** |
| Rodzaj linii            | Linię   | **Kind**, w sekcji **Advanced**         |

W polu **Compartments** każdy wiersz to jeden wiersz przegródki, zaczynający się słowem tej przegródki:

| W polu Compartments  | Co zostaje zapisane    |
| -------------------- | ---------------------- |
| `attribute id: UUID` | `attribute "id: UUID"` |
| `method place()`     | `method "place()"`     |
| `provided IOrders`   | `provided "IOrders"`   |

Komponent przyjmuje `provided` i `required`, nazwy interfejsów, które dostarcza i których wymaga. [Przegródki](../dsl/compartments-and-ends.md#przegródki-które-ma-rodzaj) wymieniają słowa każdego rodzaju. Nazwa, którą podaje też linia do interfejsu, jest rysowana raz, jako kula lub gniazdo, i zmienia się razem z nazwą interfejsu.

**Kind** linii proponuje 25 rodzajów linii z biblioteki, a wśród nich `uml:inherits`, `uml:includes` i `uml:transition`.

## Linie do interfejsu

Linia narysowana między interfejsem a klasą, komponentem lub innym elementem, który może go dostarczać, zapisuje się tak, że to ten element go dostarcza:

```
order -[uml:provides]-> payable
```

**Diagram ▸ Add provided interface** i **Add required interface** dodają interfejs i jego linię w jednym kroku. Resztę opisują [Końce i porty](relationships.md#końce-i-porty).

Aby pokazać interfejsy komponentu jako listy w jego prostokącie, a nie jako kule i gniazda, ustaw [**This view's notation**](themes.md#notacja-tego-widoku) na `uml:interfacelists`. Interfejs, który ma coś więcej niż nazwę, na przykład operacje, albo dostarczany przez port, [pozostaje narysowany](../dsl/provided-and-required-interfaces.md#interfejs-który-nadal-jest-rysowany).

## Dołączanie komentarza lub ograniczenia

Narysuj linię od komentarza lub ograniczenia do tego, czego dotyczy. Potem ustaw **Kind** linii na `uml:annotates`, który rysuje ją kreskowaną i bez grotu:

```
remark -[uml:annotates]-> order
```

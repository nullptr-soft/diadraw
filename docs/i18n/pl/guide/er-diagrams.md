# Rysowanie diagramów ER na płótnie

Biblioteka er daje diagramowi związków encji jego rodzaje: encje z atrybutami, związki, encje asocjacyjne, zbiory kategorii i łuki wykluczające. W aplikacji internetowej i w aplikacji na komputer dodajesz je, umieszczasz atrybuty w encji, rysujesz między dwiema encjami właściwą linię i wybierasz liczność każdego końca, a wszystko to bez pisania.

```diadraw example
import "er"

model {
  customer = er:entity "Customer" {
    id = er:attribute "id" key true
    name = er:attribute "name"
  }
  purchase = er:entity "Order" {
    number = er:attribute "number" key true
    customer_id = er:attribute "customer_id" foreign true
  }
  product = er:entity "Product"
  item = er:associative "Order line" {
    quantity = er:attribute "quantity"
  }
  customer -[er:relates]-> purchase "places"
    source multiplicity "1"
    target multiplicity "0..*"
  purchase -[er:participates]-> item
    source multiplicity "1"
    target multiplicity "1..*"
  product -[er:participates]-> item
}

view main {
  include *
}
```

| Aby                    | Zrób to                                                  | Co zostaje zapisane                         |
| ---------------------- | -------------------------------------------------------- | ------------------------------------------- |
| Dodać encję            | Wybierz **Entity** w **Add shape**, w grupie **ER**      | `entity1 = er:entity "New entity"`          |
| Dodać atrybut          | Zaznacz encję, a potem wybierz tam **Attribute**         | `attribute1 = er:attribute "New attribute"` |
| Powiązać dwie encje    | Narysuj między nimi linię                                | `customer -[er:relates]-> purchase`         |
| Ustawić liczność końca | Wybierz ją w sekcji **Ends** panelu Properties tej linii | `target multiplicity "0..*"`                |
| Oznaczyć klucz         | Wpisz `key true` w polu **Facts** atrybutu               | `id = er:attribute "id" key true`           |

[Biblioteka er](../libraries/er.md) mówi, co znaczy i co rysuje każdy rodzaj.

## Dodawanie encji i atrybutów

**Add shape** pokazuje bibliotekę pod **ER**, w trzech grupach. Samą listę opisuje [Dodawanie symbolu](flowcharts.md#dodawanie-symbolu).

| Grupa                      | Jej rodzaje                              |
| -------------------------- | ---------------------------------------- |
| Entities and relationships | Entity, Relationship, Associative entity |
| Attributes                 | Attribute                                |
| Subtypes                   | Category set, Exclusive arc              |

Kliknij rodzaj, aby go dodać. Pierwszy dodaje też `import "er"`, a Undo usuwa jedno i drugie w dwóch krokach.

### Gdzie trafia atrybut

Atrybut jest wierszem swojej encji, więc **Attribute** dodaje go tam, gdzie jego miejsce:

| Co jest zaznaczone                   | Gdzie trafia nowy atrybut        |
| ------------------------------------ | -------------------------------- |
| Encja, związek lub encja asocjacyjna | Do środka                        |
| Atrybut                              | Obok niego, w tej samej encji    |
| Nic albo cokolwiek innego            | Do modelu, jak każdy inny rodzaj |

Nowy atrybut jest zaznaczony. Wybierając Attribute raz za razem, wypełniasz więc kolejne wiersze encji:

```
customer = er:entity "Customer" {
  attribute1 = er:attribute "New attribute"
  attribute2 = er:attribute "New attribute"
}
```

Aby zmienić kolejność wierszy, zaznacz jeden i naciśnij Alt+↑ lub Alt+↓ (⌥↑ i ⌥↓ na Macu) albo wybierz **Move up** lub **Move down** w **Edit › Order**.

### Atrybuty złożone

Atrybut złożony ma własne atrybuty, wcięte pod nim:

```
customer = er:entity "Customer" {
  id = er:attribute "id" key true
  address = er:attribute "address" {
    street = er:attribute "street"
    city = er:attribute "city"
  }
}
```

Umieść te atrybuty w wierszach pod nim, zaznacz pierwszy i wybierz **Edit › Order › Move into the row above**, a potem to samo dla następnego. **Move out of its row** przenosi atrybut z powrotem do tabeli, za wiersz, w którym był. Oba polecenia są też w menu płótna.

Identyfikator przenoszonego atrybutu zmienia się razem z nim, `customer.street` staje się `customer.address.street`, a z nim wszystko, co w dokumencie go wymienia.

### Klucze i inne fakty

To, czy atrybut jest kluczem lub kluczem obcym, jest jego faktem. Zaznacz atrybut i wpisz fakt w polu **Facts**, w sekcji **Advanced** panelu [Properties](panels.md#panel-properties), po jednym w wierszu:

| W polu Facts      | Co zostaje zapisane                                     | Jak wygląda wiersz     |
| ----------------- | ------------------------------------------------------- | ---------------------- |
| `key true`        | `id = er:attribute "id" key true`                       | Podkreślony, po **PK** |
| `foreign true`    | `customer_id = er:attribute "customer_id" foreign true` | Po **FK**              |
| `alternate "AK1"` | `email = er:attribute "email" alternate "AK1"`          | Po **AK1**             |

Pole podaje fakty, które ma dany rodzaj. Dla atrybutu są to `key`, `partial`, `alternate`, `foreign`, `multivalued`, `derived` i `optional`.

## Linie między encjami

Narysuj linię między dwoma elementami, a dostanie ona rodzaj, którym biblioteka łączy ich rodzaje:

| Między                                 | Linia staje się                                               |
| -------------------------------------- | ------------------------------------------------------------- |
| Dwie encje albo dwie encje asocjacyjne | `er:relates`, związek binarny                                 |
| Dwa atrybuty                           | Też `er:relates`, klucz obcy narysowany od wiersza do wiersza |
| Encja i związek lub encja asocjacyjna  | `er:participates`                                             |
| Cokolwiek innego                       | Zwykła linia (`->`)                                           |

```
customer -[er:relates]-> purchase
purchase.customer_id -[er:relates]-> customer.id
student -[er:participates]-> enrolment
```

Linia `er:participates` jest zapisywana od encji, bez względu na to, w którą stronę ją rysujesz.

Aby narysować podtyp, zaznacz linię i wpisz lub wybierz `er:subtype` w polu **Kind**, w sekcji **Advanced** jej panelu Properties.

Biblioteka mówi, które rodzaje łączy każdy z jej rodzajów linii, w `connects` swojego manifestu, więc Twoja własna biblioteka może robić to samo ([Rodzaje relacji w manifeście](../libraries/relationships.md#linie-rysowane-na-płótnie)).

## Liczność na każdym końcu

Zaznacz linię i otwórz sekcję **Ends** w panelu Properties. **Source multiplicity** i **Target multiplicity** proponują to, co rysuje rodzaj linii. Dla `er:relates` i `er:participates` są to:

| Liczność      | Znaczenie        |
| ------------- | ---------------- |
| `1`           | Dokładnie jeden  |
| `0..1`        | Zero lub jeden   |
| `1..*`        | Jeden lub więcej |
| `0..*`        | Zero lub więcej  |
| `*`, `N`, `M` | Wiele            |

Każda jest rysowana swoją kurzą stopką:

```
customer -[er:relates]-> purchase
  source multiplicity "1"
  target multiplicity "0..*"
```

Możesz wpisać każdą inną liczność, na przykład `2..5`. Na końcu linii stoi wtedy jako tekst. Linia innego rodzaju nie proponuje listy, a jej liczności się wpisuje.

## Zbiory kategorii i łuki wykluczające

**Category set** i **Exclusive arc** w Add shape dodają zbiór lub łuk. To, co rysuje, wynika z linii, które do niego należą: linii podtypów dla zbioru, linii związków dla łuku.

Aby włączyć linię, zaznacz ją i wpisz nazwę zbioru lub łuku w polu **In groups**, w sekcji **Advanced** jej panelu Properties:

```
byKind = er:category "kind"
individual -[er:subtype]-> customer in byKind
company -[er:subtype]-> customer in byKind
```

[Zbiory kategorii i łuki wykluczające](../dsl/category-sets-and-exclusive-arcs.md) mówią, jak każdy z nich jest rysowany.

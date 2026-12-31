# Rysowanie schematów blokowych na płótnie

Biblioteka flowchart daje schematowi blokowemu jego symbole: dokumenty, taśmy, operacje ręczne, pętle, procesy predefiniowane i komentarze, razem 27 rodzajów. W aplikacji internetowej i w aplikacji na komputer dodajesz je, wypełniasz krokami pętlę lub proces predefiniowany i dołączasz komentarze, a wszystko to bez pisania.

```diadraw example
import "flowchart" as fc

model {
  order = fc:document "Order"
  check = decision "In stock?"
  each = fc:loop "For each line" {
    pick = process "Pick"
    pack = fc:manual "Pack"
    pick -> pack
  }
  bill = fc:predefined "Bill"
  remark = fc:comment "Ask the warehouse"
  order -> check
  check -> each "yes"
  each -> bill
  remark -[fc:annotates]-> check
}

view main {
  include *
}
```

| Aby                                               | Zrób to                                             | Co zostaje zapisane                     |
| ------------------------------------------------- | --------------------------------------------------- | --------------------------------------- |
| Dodać symbol                                      | Wybierz go w **Add shape**                          | `loop1 = fc:loop "New loop"`            |
| Zmienić to, czym jest krok                        | Wybierz inny **Kind** w panelu Properties           | `ship = fc:document "Ship"`             |
| Dodać kroki do pętli lub procesu predefiniowanego | Zaznacz element i wybierz **Diagram ▸ Open inside** | `view each of each`, za pierwszym razem |
| Dołączyć komentarz do kroku                       | Narysuj linię między nimi                           | `remark -[fc:annotates]-> check`        |

[Biblioteka flowchart](../libraries/flowchart.md) wymienia swoje rodzaje i to, co rysuje każdy z nich.

## Dodawanie symbolu

**Add shape** na pasku nad płótnem otwiera listę tego, co możesz dodać. Z płótna otwiera ją ⇧A.

![Add shape w aplikacji internetowej z wybraną biblioteką Flowchart: jej rodzaje w grupach, każdy z małym obrazkiem](images/add-shape.png)

| Część listy            | Zawartość                                                                                         |
| ---------------------- | ------------------------------------------------------------------------------------------------- |
| Nazwy po lewej stronie | **Common shapes**, a potem każda wbudowana biblioteka: **Flowchart**, **UML**, **ER**, **BPMN**…  |
| **Common shapes**      | Rodzaje wbudowane, a wśród nich `process`, `decision`, `start` i `end`                            |
| **Flowchart**          | Rodzaje biblioteki w czterech grupach: Operations, Data and media, Flow control i Annotation      |
| Pole wyszukiwania      | Szuka we wszystkich bibliotekach naraz: po nazwie, rodzaju, bibliotece, grupie i słowie kluczowym |

Kliknij rodzaj, aby go dodać: lista się zamyka, a nowy symbol jest zaznaczony na płótnie. **Enter** w polu wyszukiwania dodaje pierwszy pasujący. Lista otwiera się potem na bibliotece użytej ostatnio.

### Co zapisuje dodawanie

Nowy element trafia do modelu, a także do widoku, jeśli widok wymienia swoje elementy. Pierwszy symbol schematu blokowego dodaje też `import` biblioteki:

```
import "flowchart" as fc

model {
  loop1 = fc:loop "New loop"
}
```

Undo usuwa jedno i drugie w dwóch krokach. Nazwa, pod którą biblioteka trafia do dokumentu, zależy od tego, co już w nim jest:

| Dokument                           | Nowa pętla to                             |
| ---------------------------------- | ----------------------------------------- |
| Nie importuje biblioteki flowchart | `fc:loop`, z `import "flowchart" as fc`   |
| To samo, ale `fc` już coś nazywa   | `fc2:loop`, z `import "flowchart" as fc2` |
| Ma `import "flowchart" as f`       | `f:loop`                                  |
| Ma `import "flowchart"`            | `flowchart:loop`                          |

`fc` coś nazywa, gdy taką nazwę ma element, nazwana linia, scenariusz, zadeklarowany rodzaj lub inna biblioteka.

## Zmiana rodzaju

Zaznacz krok i wpisz lub wybierz inny rodzaj w polu **Kind**, w sekcji **General** panelu [Properties](panels.md#panel-properties). Pole proponuje rodzaje wbudowane oraz rodzaje z bibliotek, które dokument importuje.

Linia też ma rodzaj. Jej pole **Kind** jest w sekcji **Advanced** panelu Properties tej linii:

| Rodzaj linii   | Jak linia jest narysowana      |
| -------------- | ------------------------------ |
| `fc:transport` | Z podwójnym grotem             |
| `fc:link`      | Z zygzakiem                    |
| `fc:deferred`  | Kropkowana                     |
| `fc:jump`      | Z kreską w poprzek na początku |

Wyczyść pole, a linia znów będzie zwykłą linią przepływu.

## Kroki wewnątrz pętli lub procesu predefiniowanego

Pętla (`fc:loop`) zawiera kroki, które powtarza, a proces predefiniowany (`fc:predefined`) kroki swojego podprogramu. Schemat rysuje je różnie:

| Symbol                | W widoku całego schematu                                   |
| --------------------- | ---------------------------------------------------------- |
| Pętla                 | Jej ograniczniki początku i końca, a między nimi jej kroki |
| Proces predefiniowany | Tylko sam proces. Jego kroki rysuje jego własny widok      |

Aby dodać kroki, zaznacz pętlę lub proces i wybierz **Diagram ▸ Open inside**. Płótno pokazuje widok tego elementu. Za pierwszym razem zapisuje nowy, nazwany tak jak element:

```
view each of each {
  include *
}
```

| W tym widoku                          | Co się dzieje                                                      |
| ------------------------------------- | ------------------------------------------------------------------ |
| **Add shape**                         | Dodaje krok wewnątrz elementu                                      |
| W środku nic jeszcze nie ma           | Wiersz stanu pokazuje ostrzeżenie: widok niczego nie pokazuje      |
| Nazwa widoku, po prawej stronie paska | Wyświetla listę widoków: wybierz główny, aby zobaczyć cały schemat |

W widoku głównym Add shape dodaje krok obok pętli, niezależnie od tego, czy pętla jest zaznaczona.

**Open inside** działa na każdym elemencie, który może zawierać inne, także na zwykłym `process` i na systemie. Jest wyszarzone dla elementu, który nie może, takiego jak decyzja, dokument lub komentarz.

## Dołączanie komentarza

Narysuj linię między komentarzem (`fc:comment` albo Twoim własnym rodzajem na nim opartym) a krokiem, z dowolnej strony:

- przeciągnij okrągły uchwyt z prawej strony zaznaczonego elementu na drugi;
- albo wybierz **Connect** na pasku przy zaznaczeniu i kliknij drugi element.

Linia staje się przyłączeniem komentarza, kreskowanym i bez grotów. Zapisywana jest od komentarza, bez względu na to, w którą stronę ją rysujesz:

```
remark -[fc:annotates]-> check
```

Każda inna linia narysowana między symbolami schematu to zwykła linia przepływu (`->`). Dwie biblioteki wybierają rodzaj linii w ten sam sposób: [diagramy ER](er-diagrams.md#linie-między-encjami) oraz UML dla [interfejsu i tego, co go dostarcza](relationships.md#końce-i-porty).

Biblioteka mówi, które rodzaje łączy każdy z jej rodzajów linii, w `connects` swojego manifestu ([Rodzaje relacji w manifeście](../libraries/relationships.md#linie-rysowane-na-płótnie)).

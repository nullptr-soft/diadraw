# Notacje

Niektóre diagramy można narysować na więcej niż jeden sposób: model ER z kurzymi stopkami, w notacji Chena albo w IDEF1X. Biblioteka, która oferuje kilka notacji, deklaruje je (w `notations` swojego manifestu, zobacz [Notacje w manifeście](../libraries/notations.md)) i domyślnie rysuje swoje rodzaje po swojemu. Widok wybiera inną przez `notation alias:name`:

```
import "er"

view lecture {
  include *
  notation er:chen
}
```

## Co zmienia notacja

Notacja zmienia to, jak w danym widoku rysowane są rodzaje elementów i relacji z biblioteki: kształt, rozmiar, klucze stylu oraz to, czy liczności linii są kurzymi stopkami, czy tekstem. Nigdy nie zmienia tego, co mówi model, więc dwa widoki jednego modelu mogą używać dwóch notacji.

Rodzaje z innych bibliotek i rodzaje wbudowane są rysowane jak zwykle. Bez `notation` widok rysuje w sposób samej biblioteki. Edytory pokazują notacje z bibliotek dokumentu na liście wyboru dla bieżącego widoku.

## Elementy rysowane w innych miejscach

Niektóre notacje rysują też elementy modelu w innych miejscach:

| Notacja              | Co rysuje w innym miejscu                                                                                                                                                           |
| -------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `er:chen`            | Atrybuty jako owale wokół encji, połączone z nią, a linię między dwiema encjami jako romb między nimi                                                                               |
| `er:idef1x`          | Najpierw atrybuty klucza encji, nad linią                                                                                                                                           |
| `er:barker`          | Podtyp wewnątrz nadtypu, który nie ma atrybutów, bez zbioru kategorii                                                                                                               |
| `uml:interfacelists` | Interfejsy, które komponent udostępnia i których wymaga, jako [dwie listy nazw w jego prostokącie](provided-and-required-interfaces.md#interfejsy-jako-listy), zamiast kul i gniazd |

Dokument, konspekt i panel Properties zachowują model tak, jak go zapisano. Płótno nie przesuwa prostokąta, który rysuje tylko notacja, takiego jak romb Chena.

Eksport do draw.io zapisuje te widoki tak, jak rysuje je sama biblioteka, bo jego komórki to elementy i linie modelu. Informuje o tym w komunikacie ([Co rysuje tylko notacja](../libraries/notation-drawings.md#eksport-do-drawio)).

### Podtypy w notacji Barkera, które pozostają liniami

W `er:barker` nadtyp z atrybutami zachowuje swoją tabelę. W tych przypadkach linia podtypu pozostaje linią, a jej zbiór jest wtedy rysowany ze wszystkimi liniami:

| Linia podtypu                                   | Czyli                                                                                                                                               |
| ----------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------- |
| Pokazuje coś własnego                           | Etykietę, klasyfikator, znacznik, własny styl, klauzulę końca, blok stylu, który podaje jej nazwę, element `on` niej albo linię do niej lub od niej |
| Nie może trafić do wnętrza nadtypu              | Jej podtyp leży w kontenerze, w którym nie ma nadtypu, już zawiera nadtyp, ma więcej niż jedną linię do nadtypu albo leży w cyklu linii podtypów    |
| Ma linię na jednym z końców                     | Zaczyna się od linii lub kończy na linii                                                                                                            |
| Należy do zbioru, którego potrzebuje coś innego | Zbiór ma element `on` nim lub w nim, linię do niego lub od niego albo inna z jego linii musi być rysowana                                           |

## Co jest zgłaszane

Notacja ma zawsze przed sobą alias biblioteki, tak jak jej rodzaje i motywy. W widoku stoi jedno `notation`.

| Zapis                                       | Zgłaszane jako                                                            |
| ------------------------------------------- | ------------------------------------------------------------------------- |
| Sama nazwa, jak w `notation chen`           | Błąd, który pokazuje poprawny zapis                                       |
| Alias, którego nie deklaruje żaden `import` | Ostrzeżenie                                                               |
| Notacja, której biblioteka nie ma           | Ostrzeżenie z `diadraw check`, `diadraw render`, serwera języka i edytora |
| Drugie `notation` w widoku                  | Ostrzeżenie, a wygrywa ostatni zapis                                      |

Widok, którego alias lub notacja nie jest znana, rysuje w sposób samej biblioteki. Przy drugim `notation` takie, którego biblioteka nie ma, nie liczy się jako ostatnie: po `notation er:chen` zapis `notation er:chan` zostawia widok w notacji Chena.

## Sprawdzanie notacji

[Sprawdzanie notacji](../guide/notation-check.md) czyta `notation` widoku tylko po to, aby rozstrzygnąć remis między bibliotekami, z których widok rysuje najwięcej prostokątów.

## Co zapisuje import z draw.io

| Strona narysowana z użyciem                        | Dostaje              |
| -------------------------------------------------- | -------------------- |
| Rombów i owali Chena lub okręgów specjalizacji EER | `notation er:chen`   |
| Zagnieżdżonych podtypów Barkera                    | `notation er:barker` |

Import zapisuje ten wiersz, gdy nic na stronie nie należy do innej notacji (zobacz [Diagramy ER i draw.io](../libraries/er-drawio.md)). Owal Chena zachowuje swoje miejsce z draw.io jako `pin`, a okrąg EER to zbiór kategorii (zobacz [Zbiory kategorii i łuki wykluczające](category-sets-and-exclusive-arcs.md)).

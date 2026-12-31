# Przełączanie linii

Aby skierować linię na coś innego, przeciągnij tam na płótnie jeden z jej końców, w aplikacji internetowej lub w aplikacji na komputer. Linia zachowuje etykietę, rodzaj i styl, a ta strona mówi, dokąd może trafić koniec i co jest zapisywane.

## Jak przełączyć linię

Aby skierować linię na inny element, port lub linię:

1. Kliknij linię, aby ją zaznaczyć. Na każdym jej końcu pojawia się małe kółko.
2. Przeciągnij jedno z kółek na inny element, port lub linię. To, co jest pod wskaźnikiem, podświetla się podczas przeciągania.
3. Puść.

Tekst zmienia się tylko tam, gdzie ten koniec jest zapisany:

```
web -> legacy "REST" classifier "HTTPS"  // being migrated
```

po przeciągnięciu grotu z Legacy API na API staje się

```
web -> api "REST" classifier "HTTPS"  // being migrated
```

Etykieta, klasyfikatory, znaczniki, komentarze i strzałka zostają bez zmian. Undo (⌘Z lub Ctrl+Z) przywraca koniec na miejsce, w tekście i na płótnie, jak każdą inną zmianę na płótnie.

## Dokąd może trafić koniec

| Upuszczasz koniec                                                      | Co się dzieje                                                                                   |
| ---------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------- |
| Na pustym miejscu albo z powrotem na tym, czego linia już dotyka       | Nic się nie zmienia                                                                             |
| Na porcie (`api.http`) lub kilka pikseli od niego                      | Linia łączy się z tym portem                                                                    |
| Gdzie indziej na `api`                                                 | Linia łączy się z samym `api`                                                                   |
| Z jednego portu na inny port tego samego elementu                      | Koniec przechodzi na tamten port                                                                |
| Z portu na element, do którego port należy                             | Koniec zachowuje port. Aby odłączyć linię od portu, zmień tekst                                 |
| Na ramce kontenera, z dala od elementów w środku                       | Linia łączy się z kontenerem                                                                    |
| Na elemencie, na którym jest drugi koniec, lub na jednym z jego portów | Nic: linia nie może wrócić do własnego elementu                                                 |
| Na innej linii                                                         | Koniec trafia na tę linię: zobacz [Kończenie linii na linii](#kończenie-linii-na-linii)         |
| Na własnym prostokącie, w widoku `layout fixed`                        | Zostaje [ustalony na brzegu albo zwolniony](fixed-views.md#gdzie-linia-dochodzi-do-prostokątów) |

## Jak zapisywany jest nowy koniec

Nowy koniec jest zapisywany najkrótszą nazwą, która wskazuje element z miejsca deklaracji linii: `api` wewnątrz `shop { … }`, `shop.api` poza nim. Gdy żadna taka nazwa stamtąd nie działa, jest zapisywany od najwyższego poziomu, `.db`. Dzieje się tak w `shop`, gdy `shop.db` zasłania `db` z najwyższego poziomu (zobacz [Odwołania](../dsl/references-and-diagnostics.md#od-najwyższego-poziomu)).

To, co dzieje się z identyfikatorem linii i ze wszystkim, co się do niego odwołuje, zależy od tego, czy linia ma nazwę. Zobacz [Co przełączenie robi z identyfikatorami](relationship-ids.md#co-przełączenie-robi-z-identyfikatorami).

## Linie, które widok rysuje za Ciebie

Gdy widok ukrywa element, rysuje jego linie do najbliższego widocznego kontenera wokół niego (relacja domniemana). Takich linii nie ma w tekście w tej postaci, więc nie mają uchwytów i nie da się ich przełączyć. Przełącz prawdziwą linię w widoku, który pokazuje oba końce, albo w tekście.

## Kończenie linii na linii

Zależność od asocjacji albo kontrola wywołania kończy się na linii, a nie na elemencie.

| Aby                                             | Zrób to                                                                             |
| ----------------------------------------------- | ----------------------------------------------------------------------------------- |
| Narysować nową linię, która kończy się na linii | Zaznacz element, od którego się zaczyna, i przeciągnij jego okrągły uchwyt na linię |
| Narysować ją bez przeciągania                   | Wybierz **Connect** na pasku obok zaznaczenia, a potem kliknij linię                |
| Przenieść koniec istniejącej linii              | Zaznacz tę linię i przeciągnij kółko z jej końca na drugą linię                     |

Puść, gdy linia pod wskaźnikiem jest podświetlona. Tekst podaje koniec po nazwie linii:

```
model {
  web = system "Web app"
  api = system "API"
  audit = system "Audit"
  calls = web -> api "calls"
  audit -> calls "records"
}
```

### Co robi upuszczenie

| Przypadek                                                                                               | Co się dzieje                                                                                           |
| ------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------- |
| Linia, na którą upuszczasz, nie ma nazwy                                                                | Dostaje ją w tej samej zmianie, a jedno cofnięcie usuwa razem nazwę i nowy koniec                       |
| Pod wskaźnikiem jest element lub port                                                                   | Koniec trafia na niego: element ma pierwszeństwo przed linią                                            |
| Pod wskaźnikiem jest linia wewnątrz kontenera                                                           | Koniec trafia na linię                                                                                  |
| Upuszczenie utworzyłoby pętlę                                                                           | Linia nie jest podświetlona. Linia nie może kończyć się na sobie ani na linii, która kończy się na niej |
| Drugi koniec jest już na tej linii                                                                      | Linia nie jest podświetlona: linia nie może być dwa razy na jednej linii                                |
| Ta linia pochodzi z `import` innego pliku DiaDraw                                                       | Stąd nie da się na niej kończyć, a płótno mówi, który plik ją deklaruje                                 |
| Linia, którą przenosisz, jest [rysowana jako łączniki](relationships.md#rysowanie-linii-jako-łączników) | Odtąd jest rysowana w całości, o czym mówi ostrzeżenie przy jej `connector`                             |
| Notacja rysuje linię, na którą upuszczasz, jako prostokąt                                               | Linia upuszczona na ten prostokąt, na przykład na romb Chena, kończy się na tej linii                   |

Powyżej wywołanie miało przed upuszczeniem postać `web -> api "calls"`, a potem dostało na początku `calls = `. Nazwa pochodzi z etykiety linii (najwyżej cztery słowa) albo z jej końców (`web_api`), tak jak dla [linii z trasą](relationship-ids.md#wskazywanie-linii-po-nazwie). Inną wybierzesz w polu **Name**, w sekcji **Advanced** panelu Properties.

Koniec jest rysowany pośrodku linii, na której jest, gdziekolwiek go upuścisz. Nie ma tam własnego miejsca, które można by ustalić w widoku o stałym układzie.

### Gdy tę nazwę ma też element

Wszędzie wewnątrz kontenera, który zawiera element `enrol`, ta nazwa oznacza element, a nie linię.

| Przypadek                                                                                         | Co się dzieje                                                                                                   |
| ------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------- |
| Koniec linii zadeklarowanej w kontenerze jest upuszczany na linię `enrol`                         | Nie może tam trafić. Płótno mówi o tym, a tekst zostaje bez zmian, dopóki jedno z nich nie dostanie innej nazwy |
| Płótno zapisuje w widoku kontenera `route` lub `connector` dla linii, która kończy się na `enrol` | Żadne z nich nie może wskazać tej linii po końcach, więc linia dostaje najpierw własną nazwę                    |
| To samo dla linii, którą wnosi `import`                                                           | Nie dostaje nazwy, a płótno mówi dlaczego                                                                       |

### Notatka lub klasa asocjacyjna

Notatka o linii albo klasa asocjacyjna UML nie jest linią na niej. Zapisz przy elemencie `on` i nazwę linii albo wypełnij **Attached to** w sekcji **Layout** jego właściwości. Zobacz [Linie na liniach](../dsl/attached-elements.md#linie-na-liniach).

## Zobacz też

- [Relacje](relationships.md) o strzałkach, portach i łącznikach.
- [Identyfikatory i nazwy relacji](relationship-ids.md) o tym, co z przełączoną linią robią `route` i eksportowany SVG.
- [Rysowanie ręczne w widokach o stałym układzie](fixed-views.md) o ustalaniu miejsca, w którym linia dochodzi do prostokąta.

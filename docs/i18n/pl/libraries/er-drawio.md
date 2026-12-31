# Diagramy ER i draw.io

Importer draw.io odczytuje kształty z palety Entity Relation w draw.io jako rodzaje [biblioteki er](er.md). [Eksport](#eksport) zapisuje większość zaimportowanych kształtów tak, jak były narysowane, z Twoimi zmianami.

## Które strony są stronami ER

Importer odczytuje kształty w ten sposób tylko na stronie ER. Stronę ER poznaje po jednym z tych znaków:

- Kurza stopka albo związek identyfikujący.
- Słaba lub asocjacyjna encja.
- Atrybut klucza lub atrybut wielowartościowy.
- Stosowy kształt Entity z palety, czyli lista z nagłówkiem.
- Tabela, której wiersze oznaczają klucz: `PK`, `FK` lub numerowane `AK1`.
- Jeden z [okręgów EER](#okręgi-eer), gdy strona nie ma nic z innej biblioteki.

Sama tabela nie wystarczy, bo tabelami są też tablice Kanban i diagramy T. Podkreślona lub podwójna elipsa liczy się tylko wtedy, gdy zwykłe linie wiążą ją z rombem lub opisanym prostokątem, bo podwójne elipsy rysuje się też w schematach blokowych.

| Strona ma też                                                     | Jest odczytywana jako      |
| ----------------------------------------------------------------- | -------------------------- |
| Kształty UML, prostokąt klasy ze składowymi lub «keyword»         | UML, a import o tym mówi   |
| Podwójny romb obok terminatora i żadnego innego znaku ER          | Schemat blokowy, z decyzją |
| Terminator obok jakiegokolwiek innego znaku ER oprócz okręgów EER | Strona ER                  |

Terminator oznacza tu każdy symbol, który rysuje się tylko w schematach blokowych. Inne kształty na stronie ER zachowują swoje rodzaje. Złożone kropki IDEF1X, strona z tabelami IDEF1X i łuki nie są odczytywane.

## Tabele i listy

| W draw.io                                            | Jest odczytywane jako                                                |
| ---------------------------------------------------- | -------------------------------------------------------------------- |
| Tabela z nagłówkiem                                  | `er:entity`                                                          |
| Jej wiersz                                           | `er:attribute`, którego nazwę podaje komórka nazwy                   |
| Kolumna klucza w wierszu                             | Fakty: `PK` to `key`, `FK1` to `foreign`, `AK1` to `alternate "AK1"` |
| Każda dalsza komórka                                 | Klasyfikator atrybutu                                                |
| Wiersz stosowego kształtu Entity                     | `er:attribute`                                                       |
| Element kształtu List albo komórka tekstowa w tabeli | `er:attribute`                                                       |

Wygląd nazwy też podaje fakt:

| Nazwa jest                                           | Fakt           |
| ---------------------------------------------------- | -------------- |
| Podkreślona                                          | `key true`     |
| Podkreślona linią kropkowaną                         | `partial true` |
| Kreskowana, w kształcie List lub w komórce tekstowej | `derived true` |

Wiersze komórki Entity, która zawiera kilka atrybutów, nie mają własnego wyglądu.

Wiersz zachowuje tekst swojej kolumny klucza jako `prop "drawio.key"`, gdy mówi on więcej niż fakty wiersza, tak jak `FK1`.

## Prostokąty, romby i elipsy

| W notacji Chena                                             | Jest odczytywane jako                                 |
| ----------------------------------------------------------- | ----------------------------------------------------- |
| Opisany prostokąt z liniami                                 | `er:entity`                                           |
| Romb                                                        | `er:relationship`, z `identifying`, gdy jest podwójny |
| Elipsa związana jedną zwykłą linią z encją lub związkiem    | `er:attribute` tej encji lub tego związku             |
| Elipsa związana z atrybutem                                 | Część tego atrybutu                                   |
| Podkreślona elipsa albo elipsa podkreślona linią kropkowaną | Atrybut z `key` albo z `partial`                      |
| Kreskowana albo podwójna elipsa                             | Atrybut z `derived` albo z `multivalued`              |

- Zwykła linia, która wiąże elipsę, mówi, czyj to atrybut, więc nie jest odczytywana jako linia.
- Podwójny prostokąt słabej encji zostaje taki, jak go narysowano, i nie podaje żadnego faktu, bo encja jest słaba przez swój związek identyfikujący.
- Romb zostaje elementem nawet wtedy, gdy biorą w nim udział tylko dwie encje, więc żadna jego nazwa ani atrybut nie ginie.

## Linie

| Linia                                                        | Jest odczytywana jako                    |
| ------------------------------------------------------------ | ---------------------------------------- |
| Między encją a związkiem                                     | `er:participates`, od encji do związku   |
| Między encjami lub atrybutami albo każda inna z kurzą stopką | `er:relates`, z licznością każdego końca |

Linia `er:relates` zostaje ciągła lub kreskowana, tak jak ją narysowano. `identifying` nigdy nie jest zgadywane, bo linie w draw.io są domyślnie ciągłe.

### Etykiety w notacji Chena

Liczność mówi, ile elementów z jej końca bierze udział na jeden element z drugiego. Dlatego każda etykieta Chena trafia na koniec, który liczy, niezależnie od tego, gdzie ją narysowano:

| Narysowane na linii                 | Jest odczytywane jako                                                     |
| ----------------------------------- | ------------------------------------------------------------------------- |
| Stosunek: `1`, `N` lub `M`          | Koniec przy encji, tak jak zapisano                                       |
| Para: `(1,1)` lub `(4,N)`           | Koniec przy związku, jako zakres: `1` lub `4..*`                          |
| Podwójna linia                      | Udział obowiązkowy: `1..*` na końcu przy związku, chyba że podaje go para |
| Pojedyncza linia                    | Nic o końcu przy związku                                                  |
| Zakres, na przykład `1..N`          | Koniec, przy którym go zapisano, jako `1..*`                              |
| Inna etykieta na końcu przy związku | Rola encji albo część etykiety linii. Import mówi, ile ich było           |

## Podtypy

### Okręgi EER

Mały okrąg z oznaczeniem `d`, `o`, `U` lub `∪` jest odczytywany jako `er:category`. Ma zwykłe lub podwójne linie do jednego opisanego prostokąta nad sobą i do innych poniżej, a przy unii do kilku powyżej i jednego poniżej.

| W draw.io                   | Jest odczytywane jako                                                            |
| --------------------------- | -------------------------------------------------------------------------------- |
| `o` w okręgu                | `overlap overlapping`                                                            |
| Podwójna linia do nadtypu   | `complete true`                                                                  |
| Etykieta linii do nadtypu   | Nazwa zbioru. Inne etykiety tej linii to opis zbioru                             |
| Linia do podtypu            | Linia `er:subtype` od niego do nadtypu, ze zbiorem w `in` i ze swoimi etykietami |
| Znak podzbioru, `⊂` lub `⊃` | Nic osobnego: mówi to rodzaj linii. Import o tym informuje                       |

W unii role się zamieniają. Linia do jedynego podtypu daje nazwę zbioru i `complete true`, a każda linia do nadtypu to linia `er:subtype`.

Identyfikator zbioru pochodzi od jego nadtypu, a w unii od podtypu, na przykład `EMPLOYEESet`.

### Zagnieżdżone prostokąty Barkera

Prostokąt bez etykiety, który zawiera opisany `mxgraph.er.anchor` i inne prostokąty, to nadtyp w notacji Barkera. Jest odczytywany jako encja o nazwie z tego kształtu. Każdy prostokąt w środku to encja obok niej, z linią `er:subtype` do niej.

## Notacja widoku

| Strona ma                                                              | Jej widok dostaje    |
| ---------------------------------------------------------------------- | -------------------- |
| Romby Chena, związane elipsy lub okręgi EER i nic z notacji z tabelami | `notation er:chen`   |
| Zagnieżdżone podtypy Barkera i żadnej tabeli ani kształtu Chena        | `notation er:barker` |

Tabela, kurza stopka i linia prosto między dwiema encjami należą do notacji z tabelami. Na stronie w notacji Chena każdy atrybut zachowuje swoje miejsce jako `pin`.

## Eksport

| Kształt                     | W draw.io                                                                                                                          |
| --------------------------- | ---------------------------------------------------------------------------------------------------------------------------------- |
| Zaimportowany z draw.io     | Tak, jak był narysowany, z Twoimi zmianami, oprócz [elips Chena](#zaimportowane-kształty-chena) i [podtypów](#podtypy-w-eksporcie) |
| Encja lub związek z DiaDraw | Prostokąt z wierszem tekstu dla każdego atrybutu                                                                                   |
| Linia z DiaDraw             | Kurze stopki na jej końcach albo etykieta, jak [poniżej](#liczności)                                                               |

Encja zapisana w DiaDraw traci w draw.io typy atrybutów i znaki kluczy. Po ponownym imporcie jest zwykłym prostokątem, a nie `er:entity`. Atrybut, który dodasz do zaimportowanej encji, też jest wierszem tekstu, bez typu i faktów.

Widok z `notation` jest zapisywany tak, jakby jej nie miał, a eksport [informuje o tym w komunikacie](notation-drawings.md#eksport-do-drawio). Zaimportowane kształty zachowują własny wygląd, więc prostokąty, romby i elipsy Chena wracają jako takie, oprócz okręgów EER.

### Wiersze zaimportowanej tabeli

| Część wiersza  | Co zostaje zapisane                                                                                 |
| -------------- | --------------------------------------------------------------------------------------------------- |
| Kolumna klucza | Tekst zachowany z draw.io, dopóki mówi to samo co fakty wiersza, a w innym razie ich znaki: `PK,FK` |
| Nazwa          | Pogrubiona i podkreślona przy kluczu, tak jak w palecie draw.io                                     |

Klucze obce zachowują swoje numery.

### Liczności

Linia narysowana w DiaDraw ma kurzą stopkę na każdym końcu z licznością, także na stronie w notacji Chena. Na zaimportowanej linii koniec narysowany z kurzą stopką dostaje nową, gdy zmienisz jego liczność. Liczność na każdym innym końcu to etykieta, tak samo jak liczność, której nie rysuje żadna kurza stopka.

- Na końcu przy związku etykieta to para `(min,max)`, żeby wróciła na ten sam koniec.
- Samo „wiele”, `*` lub `N`, zapisuje się tam jako `(0,N)` i wraca jako `0..*`.
- Podwójna linia staje się pojedyncza, gdy minimum tego końca nie wynosi już 1 lub więcej.

### Zaimportowane kształty Chena

Zaimportowany kształt Chena zachowuje swój wygląd, a wygląd podąża za faktami, które zmieniasz:

- Elipsa wraca jako wiersz wewnątrz swojego właściciela, bez swojej linii, miejsca i rozmiaru. Prostokąt właściciela rośnie, żeby ją zmieścić.
- Podkreślenie i kreskowanie elipsy pochodzą z jej własnego stylu albo z jej faktów.
- Drugi obrys podwójnej elipsy lub podwójnego rombu zależy tylko od jej lub jego faktu.

Elipsa wewnątrz swojego właściciela nie oznacza już strony ER. Po ponownym imporcie strona jest tak odczytywana tylko wtedy, gdy ma inny znak, na przykład podwójny romb.

### Podtypy w eksporcie

Okręgi EER i zagnieżdżone prostokąty Barkera nie są zapisywane tak, jak były narysowane:

- Zbiór to elipsa z jego nazwą i nie kończy się na niej żadna linia. Jego `complete` i `overlap` giną.
- Każdy podtyp to osobny prostokąt, ze zwykłą linią prosto do swojego nadtypu.

Po ponownym imporcie ani jedno, ani drugie nie jest odczytywane jako podtypy. Zbiór zapisany w DiaDraw jest eksportowany tak samo. Z `er:arc` zostaje tylko nazwa, jako tekst: jego łuk i kropki giną.

### Podkreślenia i kreskowanie

Podkreślenie klucza lub klucza częściowego i kreskowanie atrybutu pochodnego są zapisywane tylko w komórkach, które przyszły z draw.io:

- Jedno i drugie na elipsie, w komórce tekstowej, na elemencie kształtu List i w jednowierszowej komórce Entity.
- Samo podkreślenie w wierszu tabeli.

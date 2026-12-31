# Uzupełnianie podczas pisania

Gdy piszesz w panelu tekstu, lista pod kursorem proponuje to, co tam pasuje: instrukcje, które przyjmuje blok, rodzaje i klauzule elementu, nazwy elementów w zasięgu, wartości klucza stylu, biblioteki dla `import`. Wybierz pozycję, a DiaDraw ją wpisze.

## Wypróbuj

Ustaw kursor w pustym wierszu wewnątrz bloku `model { }`.

1. Wpisz `shop =`. Otwiera się lista z rodzajami, którymi może być element.
2. Wpisz spację i `sy`. Lista zawęża się do `system`. Naciśnij Enter, aby to wpisać.
3. Wpisz ` "Shop"` i spację. Lista pokazuje klauzule, które przyjmuje deklaracja.
4. Wpisz `de` i naciśnij Tab. Lista wpisuje `description`.

Wiersz brzmi teraz `shop = system "Shop" description` i czeka na opis w cudzysłowie.

## Kiedy lista się otwiera

Lista otwiera się sama tam, gdzie coś pasuje:

| Po wpisaniu            | Na przykład                     | Lista pokazuje                       |
| ---------------------- | ------------------------------- | ------------------------------------ |
| Pierwszej litery słowa | `v` na początku pliku           | `view`                               |
| Spacji                 | `shop = system "Shop"` i spacja | Klauzule, które przyjmuje deklaracja |
| `=`                    | `shop =`                        | Rodzaje                              |
| `:`                    | `uml:`                          | Rodzaje z biblioteki                 |
| `.`                    | `shop.`                         | To, co należy do elementu            |
| `[`                    | `-[`                            | Rodzaje linii                        |
| Otwierającego `"`      | `import "`                      | Biblioteki                           |

Aby otworzyć ją samodzielnie, naciśnij Ctrl+Spacja albo wybierz **Edit ▸ Show completions**. Na Macu otwiera ją też ⌥Esc.

Zaraz po zamykającym cudzysłowie lista jest zamknięta, więc Enter kończy tam wiersz. Wpisz spację, aby zobaczyć, co może być dalej.

Dalsze pisanie filtruje listę, z najlepszym dopasowaniem na początku. Lista zamyka się, gdy kursor opuszcza słowo, gdy nic już nie pasuje i po naciśnięciu Esc. Po Esc pozostaje zamknięta do końca słowa, a otwiera się znów przy następnym.

## Klawisze

| Klawisz             | Co robi                                                                               |
| ------------------- | ------------------------------------------------------------------------------------- |
| ↑ i ↓               | Wybierają pozycję wyżej lub niżej, a z końca listy przechodzą na początek i odwrotnie |
| Page Up i Page Down | Przenoszą wybór o stronę                                                              |
| Enter lub Tab       | Wpisuje wybraną pozycję                                                               |
| Esc                 | Zamyka listę                                                                          |

Kliknięcie pozycji też ją wpisuje. Pozycja zastępuje całe słowo, w którym jest kursor, także jego część za kursorem.

Gdy lista jest otwarta, Enter wpisuje wybraną pozycję i nie kończy wiersza. Aby zakończyć wiersz bez zmian, najpierw naciśnij Esc.

## Co gdzie proponuje

Obok pozycji lista mówi, czym ona jest: podaje rodzaj i etykietę elementu, co rysuje rodzaj z biblioteki, wersję biblioteki i jej zawartość.

### W modelu

| Gdzie jest kursor                                | Co proponuje lista                                                                                  |
| ------------------------------------------------ | --------------------------------------------------------------------------------------------------- |
| Na początku wiersza                              | Elementy, aby od jednego z nich zacząć linię, `group` oraz fragmenty z bibliotek                    |
| Po `=`                                           | Rodzaje wbudowane, Twoje własne oraz alias każdej importowanej biblioteki (`uml:`) dla jej rodzajów |
| Po rodzaju albo w wierszu wciętym pod deklaracją | Klauzule, których jeszcze nie ma, na przykład `description`, `tag` i `in`                           |
| Po strzałce                                      | Elementy, do których może prowadzić linia, każdy pod najkrótszą nazwą, która stamtąd do niego sięga |
| Po `-[`                                          | Rodzaje linii: `async` i te z bibliotek                                                             |
| Po `.`, która zaczyna nazwę                      | Elementy najwyższego poziomu, nazwane od tego poziomu (`.db`)                                       |

Klasa dostaje wśród klauzul także słowa swoich przegródek: `attribute`, `method` i `parameter`.

Fragment to gotowy kawałek diagramu z biblioteki, na przykład `c4:context`. Wpisuje kilka wierszy i zaznacza w nich pierwszą nazwę, aby można było od razu wpisać własną. Fragmenty mają biblioteki `bpmn`, `c4`, `cmmn` i `dmn`.

### W widoku

| Gdzie jest kursor          | Co proponuje lista                                                           |
| -------------------------- | ---------------------------------------------------------------------------- |
| Na początku wiersza        | Instrukcje widoku, na przykład `include`, `layout` i `theme`                 |
| Po `include` lub `exclude` | Elementy, rodzaje, `*` i `tag`; po `include` także `**`                      |
| Po `align` lub `pin`       | Elementy, rodzaje, `tag` oraz słowa, które kończą wiersz, na przykład `last` |
| Po `layout`                | Układy i ich opcje, `direction` i `spacing`                                  |
| Po `direction`             | `down`, `left`, `right` i `up`                                               |
| Po `theme`                 | Motywy                                                                       |
| Po `notation`              | Notacje importowanych bibliotek, na przykład `er:chen`                       |

### W bloku stylu

| Gdzie jest kursor            | Co proponuje lista                                                                                    |
| ---------------------------- | ----------------------------------------------------------------------------------------------------- |
| Po `style`                   | To, czemu blok może nadać styl: elementy i linie z nazwą, rodzaje, `*`, `relationship`, `tag`, `port` |
| Na początku wiersza w środku | Klucze tego, czemu blok nadaje styl: prostokąta (`fill`, `shape`) lub linii (`endArrow`)              |
| Po kluczu                    | Jego wartości: kształty po `shape`, zakończenia linii po `endArrow`                                   |
| Po `labelAt`                 | `start`, `middle` i `end` dla linii; `inside` i `outside` dla portu                                   |

Dwa klucze są proponowane tylko tam, gdzie działają: `side` w bloku, który nadaje styl portom, a `labelAt` w takim, który nadaje styl liniom lub portom.

### W scenariuszu

| Gdzie jest kursor                         | Co proponuje lista                                                  |
| ----------------------------------------- | ------------------------------------------------------------------- |
| Na początku kroku                         | Uczestników, ramki (`alt`, `loop`), słowa kroków (`note`) i `found` |
| Po strzałce                               | Uczestników, `lost` i `new`                                         |
| Po `new`                                  | Uczestników, którzy jeszcze nie biorą udziału                       |
| Po `activate`, `deactivate` lub `destroy` | Uczestników                                                         |
| Po `over`, `left of` lub `right of`       | Uczestników                                                         |

### W cudzysłowie

| Gdzie jest kursor | Co proponuje lista                                                                  |
| ----------------- | ----------------------------------------------------------------------------------- |
| W `import "…"`    | Biblioteki, każdą z wersją i zawartością                                            |
| W `tag "…"`       | Znaczniki używane w reszcie dokumentu, a potem znaczniki kolorów (`grey`, `red`, …) |

Tam, gdzie DiaDraw nadaje bibliotece krótki alias, wybranie biblioteki wpisuje także alias: `import "flowchart" as fc`. Alias jest pomijany, gdy wiersz ma już `as`, oraz gdy dokument zapisuje rodzaje biblioteki z jej pełną nazwą (`flowchart:process`).

## Czego lista nie pokazuje

Lista trzyma się reguł języka. Pomija to, co tekst by odrzucił lub o czym by ostrzegł:

- wygląd w deklaracji, na przykład `shape`, bo należy do bloku stylu;
- rodzaj linii po `=`;
- po `new` uczestnika, który już wziął udział;
- pisownię usuniętą z języka;
- wszystko, co zaczyna instrukcję, w wierszu wciętym pod inną instrukcją.

Kilka reguł, które zależą od kolejności kroków scenariusza, sprawdzają dopiero komunikaty, na przykład podanie uczestnika, którego zniszczył krok wyżej.

## W innych edytorach

Lista pochodzi z jednego mechanizmu w silniku DiaDraw, więc aplikacja internetowa, aplikacja na komputer i edytor makra Confluence pokazują te same pozycje w tej samej kolejności. VS Code dostaje je przez serwer języka i pokazuje na własnej liście, z własnymi klawiszami. Projekt opisuje strona [jeden mechanizm uzupełniania dla wszystkich edytorów](../decisions/one-completion-engine-for-every-editor.md).

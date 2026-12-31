# Style i motywy na płótnie

Wygląd diagramu pochodzi z trzech miejsc: z **motywu**, z **bloków stylu** dla rodzajów i znaczników oraz z bloku, który wymienia jeden element lub linię. Wszystkie trzy możesz zmieniać na płótnie, a każda zmiana trafia do tekstu.

```diadraw example
theme brand extends dark {
  background "#101418"
  style person { fill "#08427b" stroke "#052e56" fontColor "#ffffff" }
}

theme brand

style container { fill "#438dd5" }
style tag "external" { fill "#999999" dashed true }
style relationship tag "legacy" { dashed true }
style shop.db { shape cylinder fill "#f5a623" }

model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db  = container "Orders DB"
    web -> db "writes" tag "legacy"
  }
  mail = system "Mail service" tag "external"
  customer -> shop.web "places order"
  shop.web -> mail "sends receipts"
}

view main {
  include customer shop.web shop.db mail
}
```

Kolor jest szesnastkowy, jak wyżej, albo jest jednym z nazwanych kolorów CSS: `fill aliceblue` i `stroke forestgreen` rysują to samo co `"#f0f8ff"` i `"#228b22"`.

O wyborze motywu i tworzeniu własnego mówi strona [Motywy na płótnie](themes.md), a wszystkie selektory i klucze zawiera [opis języka DSL](../dsl/styles-and-themes.md).

## Czego kiedy użyć

| Wygląd dotyczy                                               | Użyj                                                                                        | W tekście              |
| ------------------------------------------------------------ | ------------------------------------------------------------------------------------------- | ---------------------- |
| Rodzaju lub znacznika: „każda baza danych jest pomarańczowa” | [Bloku stylu](#bloki-stylu), także w polu [Shared styles](#wspólne-style-elementu) elementu | `style database { … }` |
| Jednego elementu lub linii, które się różnią                 | Ich [własnego bloku](#wygląd-jednego-elementu)                                              | `style shop.db { … }`  |
| Elementu, który potrzebuje tylko koloru                      | [Gotowego stylu](#gotowe-style)                                                             | `tag "blue"`           |
| Całego diagramu: tła, czcionek, kolorów                      | [Motywu](themes.md)                                                                         | `theme ocean`          |

Nowe elementy tego rodzaju lub z tym znacznikiem same przejmują blok stylu.

Gdy dotyczy ich kilka, wygrywa bardziej szczegółowy: motyw, potem bloki `*`, bloki rodzajów, [gotowe style](#gotowe-style) motywu, bloki znaczników, bloki rodzaju ze znacznikiem, a na końcu własny blok elementu.

## Gotowe style

Najszybciej pokolorujesz coś **gotowym stylem**. Zaznacz element lub linię i otwórz sekcję **Advanced** w panelu Properties. Zaczyna się ona rzędem próbek: szara, czerwona, pomarańczowa, żółta, zielona, morska, niebieska, fioletowa i różowa.

| Klikasz          | Co się dzieje                                                               |
| ---------------- | --------------------------------------------------------------------------- |
| Próbkę           | Element dostaje jej znacznik, w tekście `tag "blue"`, i przyjmuje jej kolor |
| Inną próbkę      | Jej znacznik zastępuje pierwszy                                             |
| Wciśniętą próbkę | Znacznik jest usuwany                                                       |

Pozostałe znaczniki, na przykład `external`, zostają bez zmian. Element zaimportowany z draw.io zachowuje własny wygląd i nie pokazuje próbek.

```diadraw example
model {
  api = container "API" tag "blue"
  db  = database "Orders DB" tag "green"
  jobs = queue "Jobs" tag "orange"
  api -> db "writes" tag "red"
  api -> jobs "queues"
}
```

Kolory pochodzą z motywu. Niebieski prostokąt jest jasnoniebieski z ciemnym tekstem w jasnym motywie, a ciemnoniebieski z jasnym tekstem w ciemnym.

Gotowy styl liczy się jak blok znacznika. Wygrywa z kolorami samego rodzaju, więc działa także na kształtach z bibliotek, oraz z Twoimi blokami `*` i blokami rodzajów. Twoje własne bloki znaczników i bloki, które wymieniają dany element, nadal z nim wygrywają.

### Własne gotowe style

Własny motyw może dodać kolejne, z dowolnymi kluczami, gdy nada znacznikowi regułę:

```
theme brand extends default {
  style tag "critical" { fill "#fee2e2" stroke "#b91c1c" strokeWidth 3 }
}
```

Jego próbka pojawia się po dziewięciu kolorach. Styl, który mówi więcej niż kolor, na przykład `critical`, zostaje, gdy klikniesz kolor. Jeśli ustawia te same kolory, kliknięcie jest odrzucane, a wiersz stanu prosi, by najpierw go zdjąć.

## Wygląd jednego elementu

Zaznacz jeden element. **Shape** w sekcji **General** i ustawienia w sekcji **Appearance** zapisują blok, który go wymienia, na przykład `style shop.web { fill "#15803d" }`. Ustawienia, próbnik kolorów i napisy, które mówią, skąd pochodzi każda wartość, opisuje [Wygląd jednego elementu](element-look.md).

Własny wygląd linii jest w sekcji **Connection style**; zobacz [Zakończenia i style linii](line-styles.md#wybieranie-ich-w-aplikacji).

## Wspólne style elementu

Zaznacz jeden element i otwórz sekcję **Advanced**. Pole **Shared styles** wymienia bloki stylu, które dotyczą tego elementu, po jednym w wierszu, w kolejności zapisu:

```
container: fill=#438dd5
tag "external": fill=#999999;dashed=1
```

Każdy wiersz to selektor, dwukropek i klucze w postaci `key=value`, rozdzielone znakiem `;`. Zmiana w polu zmienia bloki:

| Ty                                                | Tekst                                       |
| ------------------------------------------------- | ------------------------------------------- |
| zmieniasz wartość                                 | ten wiersz bloku jest zapisywany na nowo    |
| dodajesz klucz do wiersza                         | klucz trafia na koniec bloku                |
| usuwasz klucz                                     | jego wiersz w bloku znika                   |
| dodajesz wiersz, na przykład `database: fill=red` | nowy blok `style`, po pokazanych blokach    |
| usuwasz wiersz                                    | jego blok znika                             |
| zmieniasz selektor wiersza                        | zmienia się selektor bloku, a treść zostaje |

Zmiana w tym miejscu nadaje styl **każdemu** elementowi, którego dotyczy blok, nie tylko zaznaczonemu; o to właśnie chodzi. Aby zmienić tylko ten element, użyj [jego własnego wyglądu](#wygląd-jednego-elementu).

### Jakie selektory przyjmuje pole

Pole przyjmuje tylko selektory, które dotyczą zaznaczonego elementu:

| Selektor                                                | Przykład                   |
| ------------------------------------------------------- | -------------------------- |
| Jego rodzaj                                             | `container`                |
| Jeden z jego znaczników                                 | `tag "external"`           |
| Jego rodzaj lub identyfikator i jeden z jego znaczników | `container tag "external"` |
| Każdy element                                           | `*`                        |
| Jego identyfikator                                      | `shop.db`                  |

Wiersz z jego identyfikatorem, na przykład `shop.db: fill=#fee2e2`, nadaje styl tylko temu elementowi, jak blok w tekście. Klucz `shape` podaje jego obrys, tak jak klauzula `shape`. Pole nie wymienia tego bloku: to własny wygląd elementu.

Wiersz dla innego rodzaju lub dla relacji jest odrzucany, a wiersz stanu mówi dlaczego: `style person does not apply to shop.db; edit it with nothing selected`.

## Motyw i style dokumentu

Kliknij puste miejsce płótna. Gdy nic nie jest zaznaczone, panel Properties pokazuje dokument w sześciu sekcjach:

| Sekcja         | Zawartość                                                                                                       |
| -------------- | --------------------------------------------------------------------------------------------------------------- |
| **View**       | Co pokazuje bieżący widok i jaki ma [układ](layouts.md#ustawianie-układu-z-płótna)                              |
| **General**    | [Tytuł i opis](element-properties.md#tytuł-i-opis-modelu) modelu oraz [motyw](themes.md#wybór-motywu) dokumentu |
| **Appearance** | [Wygląd płótna](themes.md#wygląd-płótna): jego tło, **Show kind text** i **Preview export**                     |
| **Styles**     | Wszystkie [bloki stylu](#bloki-stylu) dokumentu                                                                 |
| **Kinds**      | Każdy [zadeklarowany przez Ciebie rodzaj](#własne-rodzaje)                                                      |
| **Advanced**   | Motyw i notacja tego widoku oraz [zadeklarowany motyw](themes.md#własny-motyw)                                  |

**Styles**, **Kinds** i **Advanced** są na początku zwinięte, a aplikacja pamięta, które sekcje zostały otwarte.

### Bloki stylu

**Styles** ma po jednym wierszu na każdy blok stylu dokumentu, także na bloki relacji. Wiersz pokazuje selektor bloku i jednowierszowy skrót jego kluczy, na przykład `fill=#438dd5`.

| Aby                             | Zrób to                                                                          |
| ------------------------------- | -------------------------------------------------------------------------------- |
| Zmienić, czemu blok nadaje styl | Wybierz lub wpisz jego selektor                                                  |
| Zmienić jego klucze             | Otwórz wiersz znakiem **▸** i użyj jego ustawień, takich samych jak dla elementu |
| Usunąć blok                     | Kliknij **−**                                                                    |
| Dodać blok                      | Kliknij **Add style block**, podaj selektor nowego wiersza, a potem ustaw klucz  |

Selektor to `*`, `relationship`, rodzaj, rodzaj relacji, na przykład `relationship async`, albo znacznik, na przykład `tag "external"` lub `relationship tag "legacy"`. Nowy wiersz trafia do tekstu, gdy ma pierwszy klucz.

### Własne rodzaje

**Kinds** ma po jednym wierszu na każdy [rodzaj zadeklarowany w dokumencie](../dsl/your-own-kinds.md), także na rodzaje relacji. Wiersz pokazuje nazwę rodzaju i krótkie podsumowanie: na czym jest oparty, jaki ma kształt i wygląd.

| Aby                   | Zrób to                                                                                    |
| --------------------- | ------------------------------------------------------------------------------------------ |
| Dodać rodzaj          | Kliknij **Add kind**, wybierz, na czym ma być oparty, i wpisz jego nazwę                   |
| Zmienić nazwę rodzaju | Wpisz nową w miejsce starej. Wszystko, co jest tego rodzaju, zmieni się razem z nią        |
| Zmienić jego treść    | Otwórz wiersz znakiem **▸**: na czym jest oparty, jego kształt, przegródki i wygląd        |
| Dodać przegródkę      | Kliknij **Add compartment** w otwartym wierszu i nadaj jej nazwę. Potem może dostać tytuł  |
| Usunąć rodzaj         | Kliknij **−**. To, co jest tego rodzaju, dostaje jego podstawę, a jego bloki stylu znikają |

Nowy rodzaj trafia do tekstu, gdy ma nazwę, i wtedy można go wybrać w **Add shape** oraz w polu **Kind** elementu. Rodzaj relacji jest oparty na `relationship`, `async` lub innym rodzaju relacji i nie ma kształtu ani przegródek.

Gdy zmiany nie da się wprowadzić, aplikacja mówi dlaczego i nie rusza tekstu:

- Nazwę ma już inny rodzaj (także wbudowany), element, relacja lub scenariusz, albo tekst używa jej już jako rodzaju, choć jej nie deklaruje.
- Jakiś element lub relacja ma ten rodzaj, a jego nowa podstawa do tego elementu lub relacji nie pasuje.
- Według usuwanego rodzaju jakiś widok wybiera elementy albo mają go elementy, a on nie jest oparty na niczym lub jest oparty na `note`.
- Elementy mają wiersze w przegródce, która miałaby zniknąć albo dostać inną nazwę.

Rodzaj z [importowanego pliku](../dsl/models-in-several-files.md) też jest na liście, a zmienia się go w tamtym pliku.

## Wbudowane motywy

Osiemnaście wbudowanych motywów, od `default` do `terminal`, i sposób ich wyboru opisuje strona [Motywy na płótnie](themes.md#wbudowane-motywy).

## Zatwierdzanie zmian

Pole tekstowe działa, gdy naciśniesz Enter albo opuścisz je po zmianie, a Escape przywraca poprzednią wartość. **Shared styles**, które ma kilka wierszy, działa, gdy je opuścisz albo naciśniesz Ctrl+Enter (⌘Enter na Macu). Kolor, wybór i pole wyboru działają od razu.

Każda zmiana to jeden krok cofania, wspólny z edytorem tekstu: Ctrl+Z (⌘Z na Macu) po każdej ze stron ją cofa.

## Co dzieje się z tekstem

Źródłem prawdy pozostaje tekst, a panel zmienia go tak mało, jak się da:

| Zmiana                    | W tekście                                                                                    |
| ------------------------- | -------------------------------------------------------------------------------------------- |
| Zmieniona wartość         | Zapisywana na nowo tam, gdzie stoi, więc komentarze i wyrównanie w tym wierszu zostają       |
| Usunięty klucz            | Jego wiersz znika. Blok zapisany w jednym wierszu zostaje w jednym wierszu                   |
| Nowy klucz                | Trafia na koniec swojego bloku                                                               |
| Nowy blok                 | Trafia za pozostałe bloki stylu albo nad `model`, gdy ich nie ma                             |
| Nowa instrukcja motywu    | Trafia za deklaracje motywów                                                                 |
| Motyw ze zmienioną nazwą  | Jego nazwa zmienia się wszędzie, gdzie podaje ją tekst                                       |
| Usunięty motyw            | Znikają jego wiersze, a to, co podawało jego nazwę, podaje nazwę motywu, który on rozszerza  |
| Nowy rodzaj               | Trafia za pozostałe rodzaje albo nad bloki stylu                                             |
| Rodzaj ze zmienioną nazwą | Jego nazwa zmienia się wszędzie, gdzie podaje ją tekst                                       |
| Usunięty rodzaj           | Znikają jego wiersze i bloki stylu, a to, co podawało jego nazwę, podaje nazwę jego podstawy |

Zapisana kolejność zostaje, bez względu na kolejność wpisywania w polu. Zmiana wypełnienia kontenera w panelu zamienia

```
style container {
  fill "#438dd5"   // brand blue
  stroke "#3c7fc0"
}
```

na

```
style container {
  fill "#1168bd"   // brand blue
  stroke "#3c7fc0"
}
```

## Warto wiedzieć

| O czym                              | Co wiedzieć                                                                                                                                            |
| ----------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `true` i `false`                    | W polach widać je jako `1` i `0`, tak jak zapisuje je draw.io: `dashed true` to `dashed=1`. Niezmieniony wpis zachowuje swoje słowo                    |
| Znak `;` w wartości                 | Niemożliwy w **Shared styles** i **Other**, gdzie `;` rozdziela klucze                                                                                 |
| Nazwa rodzaju                       | Nie ma jej żaden element: `database = component "…"` to błąd, więc `style database { … }` zawsze oznacza rodzaj                                        |
| Rodzaje oparte na innym rodzaju     | Blok dla rodzaju dociera także do nich: `style container` nadaje styl również `kind store = container`, a `style bpmn:task` także zadaniom użytkownika |
| Kilka bloków z tym samym selektorem | Widać je jako kilka wierszy. Gdy ustawiają ten sam klucz, wygrywa późniejszy                                                                           |
| Gdzie to działa                     | Aplikacja internetowa i aplikacja na komputer                                                                                                          |

### Pule i tory

Pule i tory są rysowane jako pasy (swimlanes) dzięki swojemu rodzajowi. `bpmn:pool` lub `bpmn:lane` ma nazwę wzdłuż lewego boku, tak jak rysują ją narzędzia BPMN, a `style bpmn:pool { horizontal true }` umieszcza ją u góry.

Tor umieszczony przez układ automatyczny jest pasem w poprzek przepływu, więc jego nazwa stoi tam, gdzie przepływ zostawia miejsce: z boku, gdy przepływ biegnie w prawo, a u góry, gdy biegnie w dół.

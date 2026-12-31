# Edycja właściwości na płótnie

Element to więcej niż prostokąt z nazwą. Jego rodzaj decyduje, jak jest rysowany, `classifier` i `description` dodają szczegóły, `shape` wybiera obrys, znaczniki grupują go na potrzeby stylów, `style` zmienia jego wygląd, a `prop` przechowuje wszystko inne, co chcesz przy nim mieć:

```diadraw example
model {
  web = container "Web app" classifier "React"
  db = database "Orders DB" classifier "Postgres" tag "pii" prop "owner" "Ann" description "Orders and their lines."
  web -> db "writes"
}
```

Wszystko to możesz napisać w tekście, ale nie musisz. Zaznacz na płótnie jeden element, a [panel Properties](panels.md#panel-properties) obok płótna pokaże jego pola.

## Co pokazuje panel

| Zaznaczenie     | Panel pokazuje                                                                                                                       |
| --------------- | ------------------------------------------------------------------------------------------------------------------------------------ |
| Nic             | Dokument: jego [widok, motyw i style](styles-and-themes.md#motyw-i-style-dokumentu) oraz [tytuł i opis](#tytuł-i-opis-modelu) modelu |
| Jeden element   | [Pola elementu](#pola-elementu), pod jego etykietą, rodzajem i identyfikatorem                                                       |
| Jedna linia     | [Pola relacji](relationship-properties.md)                                                                                           |
| Jedna adnotacja | [Jej własne pola](annotating-a-view.md#edycja)                                                                                       |
| Kilka rzeczy    | Ile ich zaznaczono, bez pól do edycji                                                                                                |

Panel zostaje obok płótna bez względu na zaznaczenie, więc zaznaczanie nigdy nie przesuwa diagramu.

## Pola elementu

Pola są w czterech sekcjach. **General** i **Appearance** są na początku otwarte, a **Layout** i **Advanced** zwinięte.

Kliknij tytuł sekcji, aby ją otworzyć lub zwinąć. Aplikacja pamięta otwarte sekcje w tej przeglądarce, dla wszystkich dokumentów. Wskaż tytuł pola, aby zobaczyć, jak nazywa je tekst.

### Sekcja General

| Pole      | Co zapisuje                  | Jak je wypełnić                                                                                                                    |
| --------- | ---------------------------- | ---------------------------------------------------------------------------------------------------------------------------------- |
| **Label** | Etykietę w cudzysłowie       | Dowolny tekst. Gdy pole jest puste, etykieta to `""`, a prostokąt nie ma własnego tekstu; wpisz identyfikator, aby go znów pokazać |
| **Kind**  | Rodzaj po `=`                | `container`, `database`, `person`, … albo `alias:kind` z biblioteki                                                                |
| **Shape** | `shape …` w `style ID { … }` | Podstawowy kształt, na przykład `cylinder` lub `hexagon`, albo kształt z biblioteki. Zobacz [jego własny wygląd](element-look.md)  |

**Kind** to lista do wyboru, w której można też wpisać wartość. Zawiera rodzaje wbudowane i rodzaje z bibliotek dokumentu.

### Sekcja Appearance

**Appearance** to własny wygląd elementu: kolory, linia, tekst, a dla portu także strona. Jej ustawienia i próbnik kolorów opisuje [Wygląd jednego elementu](element-look.md).

### Sekcja Layout

| Pole                         | Co zapisuje                        | Jak je wypełnić                                                                                             |
| ---------------------------- | ---------------------------------- | ----------------------------------------------------------------------------------------------------------- |
| **Direction**, dla kontenera | `layout of … direction …` w widoku | W którą stronę układa się to, co jest w środku; zobacz [Kontenery](layouts.md#kontenery)                    |
| **Attached to**              | `on …`                             | Pełny identyfikator elementu, do którego ten jest przyłączony, na przykład zadania dla zdarzenia brzegowego |
| **In groups**                | `in …`                             | Pełne identyfikatory grup, do których należy, rozdzielone przecinkami: `finance, europe`                    |

### Sekcja Advanced

**Advanced** zaczyna się od próbek [gotowych stylów](styles-and-themes.md#gotowe-style), a kończy na [Shared styles](styles-and-themes.md#wspólne-style-elementu), blokach stylu, które dotyczą elementu.

| Pole             | Co zapisuje                                       | Jak je wypełnić                                                                                          |
| ---------------- | ------------------------------------------------- | -------------------------------------------------------------------------------------------------------- |
| **Id**           | Identyfikator przed `=`                           | Nazwa, na przykład `orders`. Idą za nią wszystkie odwołania: zobacz [Zmiana nazwy elementu](renaming.md) |
| **Classifiers**  | Po jednym `classifier "…"` na każdy wpis          | [Plakietki](#plakietki-i-wiersze), na przykład `entity` i `Java`                                         |
| **Description**  | `description "…"`                                 | Dowolny tekst. Zobacz [niżej](#opisy)                                                                    |
| **Tags**         | Po jednym `tag "…"` na znacznik                   | Plakietki, na przykład `external` i `legacy`                                                             |
| **Facts**        | Po jednej klauzuli `name value`                   | Po jednym w wierszu, fakty, które deklaruje jego rodzaj, na przykład `trigger message`                   |
| **Compartments** | Po jednym wierszu pod nagłówkiem na każdą pozycję | Po jednej w wierszu, najpierw słowo jej części prostokąta: `attribute + id: UUID`, `method + pay()`      |
| **Properties**   | Po jednym `prop "…" "…"` na klucz                 | Wiersz dla każdego klucza                                                                                |

Podpowiedź pod **Facts** wymienia fakty rodzaju elementu.

### Plakietki i wiersze

**Classifiers** i **Tags** pokazują każdy wpis jako plakietkę, a **Properties** to tabela kluczy i wartości.

| Aby                             | Zrób to                                                                                    |
| ------------------------------- | ------------------------------------------------------------------------------------------ |
| Dodać klasyfikator lub znacznik | Wpisz go, a potem naciśnij Enter lub przecinek. Pole podpowiada te, których używa dokument |
| Usunąć wpis                     | Kliknij jego **×** albo naciśnij Backspace w pustym polu, aby usunąć ostatni               |
| Dodać właściwość                | Kliknij **+**, a potem wpisz jej klucz i wartość                                           |
| Zmienić właściwość              | Zmień jej klucz lub wartość i naciśnij Enter                                               |
| Usunąć właściwość               | Kliknij jej **−**                                                                          |

## Zatwierdzanie zmian

| Pole                                         | Kiedy zmiana obowiązuje                                                                  |
| -------------------------------------------- | ---------------------------------------------------------------------------------------- |
| Pole z jednym wierszem                       | Gdy naciśniesz Enter albo po zmianie przejdziesz do innego pola                          |
| **Label**                                    | Tak samo. Shift+Enter zaczyna nowy wiersz                                                |
| **Description**, **Facts**, **Compartments** | Gdy opuścisz pole albo naciśniesz Ctrl+Enter (⌘Enter na Macu). Enter zaczyna nowy wiersz |
| Lista, pole wyboru, kolor, plakietka         | Od razu                                                                                  |

Escape przywraca poprzednią wartość pola. Każda zmiana to jeden krok cofania, wspólny z edytorem tekstu: Ctrl+Z (⌘Z na Macu) po każdej ze stron ją cofa.

Etykieta może mieć kilka wierszy, zarówno w polu **Label** elementu lub relacji, jak i w polu, które na płótnie otwiera dwukrotne kliknięcie kształtu lub linii. W tekście podział wiersza to `\n`: `web -> db "reads\nand writes"`.

Wyczyszczenie **Shape**, **Description** lub **Attached to** usuwa tę właściwość. Opróżnienie **Compartments** albo usunięcie wszystkich plakietek lub wierszy usuwa je wszystkie.

### Wartości, które są odrzucane

Wartość, która zostałaby odrzucona, ma podczas pisania czerwoną obwódkę, a podpowiedź pola mówi dlaczego. Obwódka znika, gdy wartość jest poprawna.

| Pole                | Co jest odrzucane                                                                        |
| ------------------- | ---------------------------------------------------------------------------------------- |
| **Id**              | Wartość, która nie jest nazwą, albo nazwa już zajęta                                     |
| **Kind**, **Shape** | Wartość, która nie jest nazwą, na przykład ze spacjami lub innymi znakami przestankowymi |
| **Other**           | Klucz z `=` lub `;`. Wartość też nie może zawierać `;`, tak jak w tekście                |
| **Shared styles**   | Wiersz, którego nie da się odczytać albo który nie dotyczy elementu                      |
| **Compartments**    | Wiersz, którego pierwsze słowo nie jest żadną z przegródek rodzaju                       |

`uml:class` ma przegródki `parameter`, `attribute` i `method`, a `container` nie ma żadnej. Gdy odrzucony jest rodzaj lub kształt, wiersz stanu też mówi dlaczego i nic nie jest zapisywane.

Odrzucana jest też zmiana, która wprowadziłaby do tekstu błąd. Komunikat na dole płótna mówi dlaczego i nic nie jest zapisywane. Dwa przykłady:

- Fakt `abstract true`, bo tekst odczytuje `abstract` jako część wyglądu elementu.
- Nowy **Kind**, który nie przyjmuje przegródek elementu. Najpierw opróżnij **Compartments**.

## Opisy

W polu **Description** Enter zaczyna nowy wiersz. Opis z kilku wierszy jest zapisywany jako ciąg blokowy, każdy wiersz w osobnym wierszu, z wcięciem pod elementem:

```
model {
  db = container "Orders DB" classifier "Postgres" description """
    Orders and their lines.

    Archived after two years.
  """
}
```

Możesz go tak wpisać także w tekście. Otwiera go i zamyka `"""`, a wcięcie wspólne dla wszystkich wierszy nie należy do opisu (zobacz [opis języka DSL](../dsl/syntax.md#ciągi-blokowe)).

Płótno rysuje opis pod etykietą i klasyfikatorami, mniejszą czcionką. Prostokąt rośnie, aby go zmieścić, a dla długich wierszy także się poszerza: do 240 px, a dla rombu lub elipsy do 320 px. Dłuższe wiersze są zawijane, a podziały wierszy i puste wiersze zostają.

Tylko etykietę pokazują:

- okręgi;
- elementy z etykietą rysowaną poza kształtem: aktorzy, `labelPosition` i `verticalLabelPosition`;
- rysunki, które mają etykietę w środku;
- importy z draw.io z własnym `style`;
- elementy rysowane jako granice wokół swoich dzieci.

## Tytuł i opis modelu

Model może mówić, jak się nazywa i o czym jest. Jedno i drugie stoi w nagłówku bloku `model`, zapisane tak jak etykieta i opis elementu:

```
model "Order system" description """
  How an order goes from the shop to the warehouse.

  Owned by the checkout team.
""" {
  shop = system "Shop"
}
```

Kliknij puste miejsce płótna, a panel Properties pokaże je jako dwa pierwsze pola w sekcji **General**:

| Pole            | Co zapisuje                 | Jak je wypełnić                                                 |
| --------------- | --------------------------- | --------------------------------------------------------------- |
| **Title**       | Etykietę po `model`         | Dowolny tekst w jednym wierszu. Puste pole ją usuwa             |
| **Description** | `description "…"` po tytule | Dowolny tekst. Enter zaczyna nowy wiersz, puste pole usuwa opis |

Tytuł zmienia się, gdy naciśniesz Enter lub opuścisz pole, a opis, gdy je opuścisz. Escape przywraca pole. Opis dłuższy niż jeden wiersz jest zapisywany jako ciąg blokowy.

Tytuł i opis należą do modelu, nie do widoku. Nie mówią nic o tym, jak diagram jest rysowany, i żaden widok ich nie rysuje: nagłówkiem widoku jest dekoracja [`text`](../dsl/decorations-and-connectors.md).

## Relacje

Zaznacz jedną linię, a panel pokaże relację. Zobacz [Właściwości relacji na płótnie](relationship-properties.md).

## Co dzieje się z tekstem

Źródłem prawdy pozostaje tekst, więc każda zmiana w panelu staje się zmianą w pliku, a panel zapisuje tak mało, jak się da:

| Zmiana                    | W tekście                                                                                  |
| ------------------------- | ------------------------------------------------------------------------------------------ |
| Zmieniona wartość         | Zastępowana tam, gdzie jest zapisana: nowy rodzaj zastępuje tylko rodzaj, także w strzałce |
| Wyczyszczona właściwość   | Usuwana razem ze spacją przed nią                                                          |
| Nowa właściwość           | Dodawana za ostatnią w wierszu, przed treścią `{ … }` lub komentarzem                      |
| Nowa etykieta linii       | Trafia zaraz za cel, tam gdzie pisze się etykiety                                          |
| Znaczniki i klasyfikatory | Te, które zostawiasz, stoją tam, gdzie były, a nowe trafiają na koniec                     |

Komentarze, wyrównanie, treść elementu i cała reszta pliku zostają bez zmian. Jeśli zmienisz etykietę w panelu,

```
    web = container "Web app" classifier "React" tag "edge"  // storefront
```

staje się

```
    web = container "Storefront" classifier "React" tag "edge"  // storefront
```

## Warto wiedzieć

| O czym                | Co wiedzieć                                                                                                                                 |
| --------------------- | ------------------------------------------------------------------------------------------------------------------------------------------- |
| Jedna rzecz naraz     | Aby edytować element lub linię, zaznacz tylko ten element lub tę linię. Gdy zaznaczonych jest kilka, panel mówi tylko ile                   |
| Usunięcie elementu    | Znika też jego własny blok stylu, tak jak idzie on za elementem, gdy [zmieniasz jego nazwę](renaming.md)                                    |
| Wygląd całego rodzaju | Jego miejsce jest w bloku `style`, a nie w sekcji **Appearance** każdego elementu. Bloki, które dotyczą elementu, zmienia **Shared styles** |
| Port                  | Dodaj go poleceniem [**Diagram ▸ Add port**](relationships.md#dodawanie-portów-i-interfejsów-na-płótnie)                                    |
| Gdzie to działa       | Aplikacja internetowa i aplikacja na komputer                                                                                               |

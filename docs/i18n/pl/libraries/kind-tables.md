# Tabele, wiersze, zbiory kategorii i łuki

Cztery kształty podstawowe rysują elementy rodzaju z tego, co jest w środku, albo z ich linii. Biblioteka `er` używa wszystkich czterech.

| Rodzaj na kształcie podstawowym | Jest rysowany jako                                                           | W bibliotece `er`                       |
| ------------------------------- | ---------------------------------------------------------------------------- | --------------------------------------- |
| `table`                         | Tabela: jej nazwa w nagłówku, a jej dzieci jako wiersze                      | `entity`, `relationship`, `associative` |
| `row`                           | Wiersz tabeli                                                                | `attribute`                             |
| `category`                      | Okrąg między elementem, który jego linie mają wspólny, a ich drugimi końcami | `category`                              |
| `arc`                           | Łuk w poprzek jego linii, blisko elementu, który mają wspólny                | `arc`                                   |

## Tabele

Rodzaj na `table` rysuje element jako tabelę, gdy wszystkie jego dzieci rysują się jako `row`. Nazwa trafia do nagłówka, a każde dziecko pod nią jako wiersz. Układ nie rozmieszcza wiersza jako osobnego prostokąta.

| Co zawiera tabela                         | Jak jest rysowana                    |
| ----------------------------------------- | ------------------------------------ |
| Wiersze i porty na samej tabeli           | Jako tabela: taki port się nie liczy |
| Dowolne inne dziecko albo port na wierszu | Jako zwykły kontener                 |

## Wiersze

Rodzaj na `row` to taki wiersz: jego nazwa w jednej linijce, klasyfikatory po prawej i kolumna na jego znaki.

- Dzieci samego wiersza to wiersze tej samej tabeli, wcięte.
- Linia zapisana do wiersza wychodzi z tabeli z boku na wysokości tego wiersza, także wtedy, gdy rysuje się ją jako łączniki.

### Znaki

`marks` mówi, co wiersz pokazuje dla faktu, który podaje.

| Znak                               | Wiersz, który podaje | Pokazuje             |
| ---------------------------------- | -------------------- | -------------------- |
| `"key": { "text": "PK" }`          | `key`                | `PK`                 |
| `"alternate": {}`, znak bez `text` | `alternate "AK1"`    | Wartość faktu, `AK1` |

Notacja może postawić wiersze klucza tabeli na początku, nad linią: zobacz `keyArea` na stronie [Co rysuje tylko notacja](notation-drawings.md#obszar-klucza-w-idef1x).

### Bez przegródek

Ani tabela, ani wiersz nie przyjmują wierszy przegródek. Wiersze tabeli i wiersze wcięte pod innym wierszem to elementy w jej środku. Dlatego przegródka przy takim rodzaju to ostrzeżenie, a wiersz w niej to błąd.

## Zbiory kategorii

Rodzaj na `category` rysuje się z linii, które mają jego element w `in`, jako okrąg między elementem, który mają wspólny, a ich drugimi końcami: zobacz [Zbiory kategorii i łuki wykluczające](../dsl/category-sets-and-exclusive-arcs.md).

Okrąg bierze swoje znaki z faktów, które deklaruje rodzaj, zapisanych albo domyślnych:

| Fakt                               | Co pokazuje okrąg |
| ---------------------------------- | ----------------- |
| `overlap` ma wartość `overlapping` | `o`               |
| `overlap` ma inną wartość          | `d`               |
| `complete` ma wartość `true`       | Podwójny trzon    |

Rodzaj, który nie deklaruje żadnego z tych faktów, rysuje `d` i pojedynczy trzon.

## Łuki wykluczające

Rodzaj na `arc` rysuje się w poprzek jego linii, blisko elementu, który mają wspólny, i nie zajmuje miejsca w układzie.

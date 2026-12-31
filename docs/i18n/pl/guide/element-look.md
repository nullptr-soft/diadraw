# Wygląd jednego elementu

Element bierze wygląd z motywu oraz z bloków stylu dla swojego rodzaju i znaczników. Jego własny wygląd stoi w bloku stylu, który go wymienia, a panel Properties pisze ten blok za Ciebie.

```diadraw example
style shop.db {
  shape cylinder
  fill "#f5a623"
  strokeWidth 3
}

model {
  shop = system "Shop" {
    web = container "Web app"
    db = container "Orders DB"
    web -> db "writes"
  }
}

view main {
  include shop.web shop.db
}
```

Zaznacz jeden element. **Shape** jest w sekcji **General** [panelu Properties](element-properties.md), a reszta wyglądu w sekcji **Appearance**. [Style i motywy na płótnie](styles-and-themes.md#czego-kiedy-użyć) mówi, kiedy lepszym miejscem jest blok stylu dla rodzaju lub znacznika, a [Zakończenia i style linii](line-styles.md) opisuje wygląd linii.

## Kształt

**Shape** przyjmuje podstawowy kształt, na przykład `cylinder` lub `hexagon`, albo kształt z biblioteki i zapisuje `shape …` w bloku elementu. To lista do wyboru, w której można też wpisać nazwę: kształty podstawowe i kształty z bibliotek dokumentu. Puste pole oznacza kształt rodzaju.

## Sekcja Appearance

Każde ustawienie zapisuje jeden klucz bloku elementu i zostawia pozostałe bez zmian.

| Grupa               | Ustawienia                                                                                                                                                 |
| ------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Prostokąt           | **Fill**, **Line**, **Line width**, **Line style**, **Rounded**, **Opacity**                                                                               |
| **Text**            | **Text colour**, **Size**, **Style** (pogrubienie, kursywa, podkreślenie), **Kind text**, **Align**, **Vertical**, **Label beside**, **Label above/below** |
| **Port**, dla portu | **Side**, jego strona, oraz czy jego **Name** jest wewnątrz, czy na zewnątrz właściciela                                                                   |

Wskaż tytuł ustawienia, aby zobaczyć jego klucz w tekście, na przykład `strokeWidth`.

| Aby                              | Zrób to                                                                                       |
| -------------------------------- | --------------------------------------------------------------------------------------------- |
| Ukryć rodzaj obok nazwy          | Odznacz **Kind text**: `[Container: Java]` pokazuje `[Java]`, a blok dostaje `kindText false` |
| Ustawić klucz, który nie ma pola | Wpisz go w **Other** jako `key=value;…`                                                       |
| Usunąć własny blok elementu      | Kliknij **Clear style**                                                                       |

### Skąd pochodzi wartość

Każdy klucz ma napis, który mówi, skąd pochodzi jego wartość:

| Napis        | Wartość pochodzi z                                          |
| ------------ | ----------------------------------------------------------- |
| **Override** | Własnego bloku elementu                                     |
| **Kind**     | Bloku stylu dla jego rodzaju albo z wyglądu samego rodzaju  |
| **Tag**      | Bloku stylu dla jednego z jego znaczników                   |
| **Shared**   | Innego bloku stylu, który go dotyczy, na przykład `style *` |
| **View**     | Motywu, który wybiera ten widok                             |
| **Theme**    | Motywu dokumentu                                            |

Przycisk obok ustawienia zmienia się razem z napisem:

| Przycisk | Co robi                                                                                  |
| -------- | ---------------------------------------------------------------------------------------- |
| **+**    | Nadpisuje klucz dla tego elementu: otwiera ustawienie, a wybrana wartość jest zapisywana |
| **↶**    | Usuwa nadpisanie. Najpierw wskaż go, aby zobaczyć wartość, do której wróci klucz         |

Przywrócenie ustawieniu wartości domyślnej też usuwa jego klucz.

## Kolory

Kolor, którego element nie ustawia, pokazuje kolor używany przez płótno, z napisem **Inherited**: pochodzi z motywu lub z bloku stylu. Przycisk koloru otwiera paletę.

| W palecie     | Co robi                                                                                           |
| ------------- | ------------------------------------------------------------------------------------------------- |
| Próbka        | Ustawia kolor: szarości od bieli do czerni, a potem jasne, żywe i ciemne odcienie dziesięciu barw |
| **Custom…**   | Zmienia paletę w próbnik dowolnego innego koloru                                                  |
| **Inherited** | Usuwa klucz, więc kolor znów pochodzi z motywu lub bloku stylu                                    |

Wybieranie tych samych próbek utrzymuje spójne kolory elementów i diagramów.

### Dowolny inny kolor

| W próbniku        | Co robi                                                                       |
| ----------------- | ----------------------------------------------------------------------------- |
| Kwadrat           | Wybiera nasycenie i jasność. Można go też przesuwać klawiszami strzałek       |
| Suwak             | Wybiera barwę                                                                 |
| Pole              | Przyjmuje kolor szesnastkowy albo nazwę koloru CSS, na przykład `forestgreen` |
| **Use** lub Enter | Zapisuje kolor                                                                |
| **Back**          | Wraca do próbek                                                               |

Nazwa wpisana w polu jest zapisywana jako nazwa, a przycisk koloru pokazuje ją w jej kolorze.

## Co zapisuje panel

| Kiedy                                  | W tekście                                             |
| -------------------------------------- | ----------------------------------------------------- |
| Pierwsza zmiana wyglądu elementu       | Jego blok jest zapisywany nad modelem                 |
| Ustawienie wraca do wartości domyślnej | Jego klucz znika, a wraz z ostatnim kluczem cały blok |
| Element zmienia nazwę                  | Blok idzie za nową nazwą                              |
| Element jest usuwany                   | Blok też jest usuwany                                 |

W diagramie zaimportowanym z draw.io import zapisał każdy wygląd raz, razem z kształtem, w bloku znacznika takiego jak `style tag "blue ellipse" { … }`. Zmiana w panelu trafia do własnego bloku elementu, ponad nim.

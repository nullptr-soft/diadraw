# Zmiana nazwy elementu

Nazwa elementu to identyfikator przed `=`, na przykład `db` w `db = database "Orders DB"`. Zmiana nazwy zmienia ją i wszystkie odwołania do niej, więc nic, co wskazuje element, się nie psuje.

## Jak zmienić nazwę

| Gdzie                                 | Jak                                                                              |
| ------------------------------------- | -------------------------------------------------------------------------------- |
| W panelu Properties                   | Zaznacz element i wpisz nową nazwę w polu **Id** w sekcji **Advanced**           |
| Na płótnie, dla zaznaczonego elementu | Wybierz **Edit ▸ Rename** (F2) i wpisz ją w polu **Identifier** okna dialogowego |
| W tekście, dla nazwy pod kursorem     | Także **Edit ▸ Rename** (F2)                                                     |
| W VS Code                             | Rename Symbol (F2)                                                               |

Zmiana nazwy `db` na `orders` w tekście

```
model {
  shop = system "Shop" {
    web = container "Web app"
    db = database "Orders DB"
    web -> db "writes"
  }
}

view main {
  include shop.web shop.db
  pin shop.db below shop.web
}
```

zmienia cztery wiersze:

```
    orders = database "Orders DB"
    web -> orders "writes"
  …
  include shop.web shop.orders
  pin shop.orders below shop.web
```

## Co idzie za nową nazwą

| Co                     | W jaki sposób                                                                                                                 |
| ---------------------- | ----------------------------------------------------------------------------------------------------------------------------- |
| Odwołania              | Relacje, widoki, `pin`, `route`, notatki i sekwencje są przepisywane tam, gdzie stoją, więc komentarze i układ tekstu zostają |
| Jego dzieci            | Przechodzą razem z nim                                                                                                        |
| Jego własny blok stylu | Blok dostaje nową nazwę                                                                                                       |
| Jego etykieta          | Zostaje. Element bez etykiety nadal pokazuje swój identyfikator                                                               |
| Zaznaczenie            | Element zostaje zaznaczony pod nową nazwą                                                                                     |

Odwołanie, które nowa nazwa by zasłoniła, jest zapisywane od najwyższego poziomu. W `shop` element `db` z najwyższego poziomu jest zapisywany jako `.db`, gdy dziecko `shop` dostaje nazwę `db`.

Zmiana nazwy to jeden krok cofania.

## Nazwy, których nie można nadać

Nazwa, którą ma już inny element, albo słowo kluczowe w miejscu, gdzie stoi nazwa, jest odrzucana, a wiersz stanu mówi dlaczego. Pole **Id** ma czerwoną obwódkę, dopóki zawiera taką nazwę, a jego podpowiedź mówi dlaczego.

## Zobacz też

- Aby zmienić tekst na prostokącie i zachować nazwę, zmień **Label** w [panelu Properties](element-properties.md#sekcja-general).
- Aby przenieść element do innego rodzica, przeciągnij go tam na płótnie: zobacz [Przesuwanie elementów](moving.md#przenoszenie-prostokąta-do-kontenera).
- Aby nazwać linię, zobacz [Nazywanie relacji](relationship-properties.md#nadawanie-relacji-nazwy).

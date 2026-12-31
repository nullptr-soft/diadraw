# Ein Element umbenennen

Der Name eines Elements ist der Bezeichner vor `=`, etwa `db` in `db = database "Orders DB"`. Beim Umbenennen ändern sich der Name und jeder Verweis darauf, sodass nichts kaputtgeht, was das Element nennt.

## So benennst du um

| Wo                                                 | Wie                                                                               |
| -------------------------------------------------- | --------------------------------------------------------------------------------- |
| Im Bereich Properties                              | Wähle das Element aus und tippe den neuen Namen bei **Id** unter **Advanced** ein |
| Auf der Zeichenfläche, für das ausgewählte Element | Wähle **Edit ▸ Rename** (F2) und tippe ihn in das Feld **Identifier** des Dialogs |
| Im Text, für den Namen an der Schreibmarke         | Auch **Edit ▸ Rename** (F2)                                                       |
| In VS Code                                         | Rename Symbol (F2)                                                                |

`db` in `orders` umzubenennen ändert in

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

vier Zeilen:

```
    orders = database "Orders DB"
    web -> orders "writes"
  …
  include shop.web shop.orders
  pin shop.orders below shop.web
```

## Was dem neuen Namen folgt

| Was                    | Wie es folgt                                                                                                                                    |
| ---------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------- |
| Verweise               | Beziehungen, Ansichten, `pin`, `route`, Notizen und Sequenzen werden an Ort und Stelle umgeschrieben, Kommentare und Textanordnung bleiben also |
| Seine Kinder           | Sie wandern mit ihm                                                                                                                             |
| Sein eigener Stilblock | Der Block bekommt den neuen Namen                                                                                                               |
| Seine Beschriftung     | Sie bleibt. Ein Element ohne Beschriftung zeigt weiterhin seine ID                                                                              |
| Die Auswahl            | Das Element bleibt unter seinem neuen Namen ausgewählt                                                                                          |

Ein Verweis, den der neue Name verdecken würde, wird von der obersten Ebene aus geschrieben. In `shop` wird ein `db` der obersten Ebene zu `.db`, sobald ein Kind von `shop` in `db` umbenannt ist.

Das Umbenennen ist ein einziger Rückgängig-Schritt.

## Namen, die abgelehnt werden

Ein Name, den schon ein anderes Element hat, oder ein Schlüsselwort an der Stelle des Namens wird abgelehnt, und die Statuszeile sagt, warum. Das Feld **Id** ist rot umrandet, solange ein solcher Name darin steht, und sein Tooltip sagt, warum.

## Siehe auch

- Um den Text auf dem Kasten zu ändern und seinen Namen zu behalten, bearbeite sein **Label** unter [Properties](element-properties.md#die-rubrik-general).
- Um ein Element in ein anderes Elternelement zu verschieben, zieh es auf der Zeichenfläche dorthin: siehe [Kästen verschieben](moving.md#einen-kasten-in-einen-container-verschieben).
- Um eine Linie zu benennen, siehe [Eine Beziehung benennen](relationship-properties.md#eine-beziehung-benennen).

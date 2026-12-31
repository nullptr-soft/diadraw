# Verweise

Eine Linie wird durch ihre Enden oder durch einen eigenen Namen bezeichnet. Ein Element wird durch einen Pfad mit Punkten bezeichnet, der von der Stelle aus, an der er steht, nach außen gesucht wird oder, mit einem `.` davor, von der obersten Ebene aus:

```
model {
  db = database "Top DB"
  shop = system "Shop" {
    web = container "Web"
    db = database "Shop DB"
    web -> db "inner"          // shop.db, the nearest db
    web -> .db "top"           // the top-level db
    pay = web -> .shop.db      // a named relationship
  }
}
```

Was das Werkzeug meldet, steht unter [Diagnosen](diagnostics.md) und [Warnungen](warnings.md), und wie eine Änderung auf der Zeichenfläche den Text ändert, unter [Regeln für das Zurückschreiben](round-trip-rules.md).

## Die ID einer Beziehung

Die ID einer Beziehung ergibt sich aus ihren Enden, sofern sie keinen Namen hat. Abgeleitete IDs folgen der Beziehung: Ein verschobenes Ende ändert die ID, und wenn du die erste von zwei parallelen löschst, wird aus `a->b#2` `a->b`.

### Eine durch ihre Enden bezeichnete Linie

Eine Route bezeichnet eine Linie ohne Namen durch ihre Enden, `route a -> b`, nie durch ihre abgeleitete ID, und nur dann, wenn keine andere Linie diese Enden verbindet. Die Enden folgen den Elementen:

- Wenn du ein Element umbenennst, werden auch dort die Enden umbenannt.
- Wenn du ein Element in einen anderen Container verschiebst, ändern sie sich so, wie sich seine ID ändert.
- Wenn du eine Linie auf der Zeichenfläche neu verbindest, werden die Enden ihrer Route neu geschrieben.

Auf eine von mehreren Linien zwischen denselben Enden wird nur mit ihrem Namen verwiesen. So verschiebt das Löschen oder Umordnen der anderen nie eine Route oder einen Konnektor auf eine andere Linie.

Ein `route` mit den Enden einer solchen Linie ist ein Fehler, der nach dem Namen der Linie fragt, ebenso eine Zahl nach den Enden (`route a -> b #2`). Eine abgeleitete ID in Anführungszeichen (`route "a->b#2"`) ist ein Fehler, der die richtige Route zeigt.

### Eine benannte Beziehung

Ein Name für die Beziehung, `pay = a -> b`, gibt ihr dauerhaft die ID `pay`: Sie übersteht geänderte Enden und eine neue Reihenfolge, und `route pay …` gilt weiter. Wann du einer Beziehung einen Namen gibst, sagt [IDs von Beziehungen](../guide/relationships.md#ids-von-beziehungen) im Editor-Handbuch.

- Der Name wird verwendet, wie er ist, egal wo die Beziehung deklariert ist. Der Pfad des umgebenden Elements wird ihm nicht vorangestellt.
- Er muss unter den Beziehungen eindeutig sein.
- Er darf weder die ID eines Elements noch den Namen einer Art wiederholen, denn ein Stilblock bezeichnet die Linie damit.
- Ein Name für eine Beziehung verschiebt die abgeleiteten IDs der anderen nicht.
- `print` schreibt eine ID, die ein Name ist, als `name = …`. IDs, die keine Namen sind (etwa aus JSON), lassen sich nicht schreiben und kommen als abgeleitete IDs zurück.

### Eine Linie, die für dich benannt wird

Wo eine Route oder ein Konnektor eine Linie bräuchte, die keinen Namen hat, geben `print` (und damit ein Import) und Änderungen auf der Zeichenfläche ihr einen. Der Bereich Properties benennt eine Linie ohne Namen auf dieselbe Weise, wenn er ihr einen Stil gibt.

| Der Name                                                                                                                                                                           | Zum Beispiel                          |
| ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------- |
| Besteht aus bis zu vier Wörtern der Beschriftung der Linie, ohne Akzente                                                                                                           | `authenticate`, `Prufen` für „Prüfen“ |
| Entsteht aus den Enden der Linie, wenn ihre Beschriftung keinen Namen ergibt                                                                                                       | `a_b`                                 |
| Bekommt `_` angehängt, wenn er ein Schlüsselwort ist                                                                                                                               | `via_`                                |
| Bekommt `2`, `3`, … angehängt, wenn eine Linie, ein Element, eine Art oder ein Stilblock schon so heißt oder wenn er als Wort einer Anweisung oder als Wert (`true`) gelesen würde | `true2`                               |

Den Namen einer solchen Linie kannst du im Bereich Properties nicht leeren; der Versuch wird abgelehnt.

## Ein Element bezeichnen

Ein Verweis mit Punkten wird vom innersten Umfang nach außen aufgelöst: In `shop { … }` bedeutet `web` `shop.web`, und `shop.web` funktioniert überall, wo kein näheres Element diesen Pfad belegt.

Ein Port ist ein Kind, also bezeichnet `api.http` den Port `http` von `api` wie jedes andere Kind.

### Von der obersten Ebene aus

Ein Verweis, der mit einem `.` beginnt, ist die ganze ID eines Elements, gelesen von der obersten Ebene aus, egal wo er steht. In `shop { … }`, wo `db` `shop.db` bedeutet, ist `.db` das `db` der obersten Ebene, und `.shop.db` ist von überall aus `shop.db`.

- Der `.` steht direkt am Namen, und direkt davor steht kein Name: `g.db` ist ein Name, `g .db` sind zwei, wie in `in g .db`.
- Eine Anweisung beginnt nur am Anfang einer Zeile oder direkt nach dem `{` eines Blocks mit einem solchen Verweis: `web -> g .db` ist ein Fehler, der `g.db` zeigt.

Er funktioniert überall, wo ein Element bezeichnet wird: an den Enden einer Linie, in `on` und `in`, als Element eines Fakts, in den Schritten eines Szenarios und in den Selektoren, Hinweisen, Routen und Dekorationen einer Ansicht.

### Von den Werkzeugen geschrieben

`print`, Importe und Änderungen auf der Zeichenfläche schreiben einen Verweis nur dort von der obersten Ebene aus, wo kein kürzerer Name das Element erreicht.

Eine Änderung auf der Zeichenfläche, nach der ein Verweis ein anderes Element meinen würde, schreibt diesen Verweis an Ort und Stelle so um, statt die Datei neu auszugeben. Solche Änderungen sind das Neuverbinden, das Umbenennen, das Verschieben in einen Container und ein neues Element, das den Namen belegt.

### In einer Ansicht

Selektoren und Hinweise einer Ansicht werden auf dieselbe Weise gegenüber dem Umfang der Ansicht aufgelöst, also ist beides gültig:

```
model {
  shop = system "Shop" {
    web = container "Web"
    db = database "DB"
    web -> db
  }
}
view checkout of shop {
  pin db below web
}
view routed of shop {
  layout fixed
  route web -> db via 10, 10
}
```

# IDs und Namen von Beziehungen

Jede Beziehung hat eine ID. Im Diagramm siehst du sie nie, aber andere Teile von DiaDraw zeigen damit auf eine bestimmte Linie. Eine Linie, die du benennst, behält ihre ID, wenn sich ihre Enden ändern, und diese Seite sagt, wann das wichtig ist.

| Was die ID verwendet                | Wie                                                                                                                                          |
| ----------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------- |
| Von Hand geführte Linien            | Ein `route` in der Ansicht speichert die Form der Linie und nennt die Linie                                                                  |
| Bearbeitungen auf der Zeichenfläche | Auswählen, Umbeschriften und Löschen einer Linie laufen über ihre ID, ebenso die Textänderungen, die die Zeichenfläche schreibt              |
| Exportiertes SVG                    | Jede Linie wird als Gruppe gezeichnet, die ihre ID trägt                                                                                     |
| Reviews                             | Mit einer stabilen ID zeigt ein Vergleich, dass eine Linie jetzt woandershin führt, und nicht, dass eine entfernt und eine hinzugefügt wurde |

Ein `route` wird geschrieben, wenn du auf der Zeichenfläche [die Knickpunkte einer Linie ziehst](fixed-views.md#linien-knicken) oder ein draw.io-Diagramm importierst. Es nennt die Linie bei ihrem Namen (`route calls via …`) oder sonst über ihre Enden (`route web -> db via …`), so wie `pin` Elemente nennt: siehe [Linien beim Namen führen](#linien-beim-namen-führen).

In exportiertem SVG kann eine Webseite, ein Test oder ein Stylesheet die Linie über ihre ID finden, zum Beispiel um `[data-id="checkout"]` hervorzuheben:

```html
<g class="dd-edge" data-id="checkout">…</g>
```

## Abgeleitete IDs

Wenn du sie nicht benennst, kommt die ID einer Beziehung aus ihren Endpunkten:

| Du schreibst                              | Ihre ID                              |
| ----------------------------------------- | ------------------------------------ |
| `web -> db`                               | `web->db`                            |
| `web -> api.http`                         | `web->api.http`                      |
| `web -> db` in `shop { … }`               | `shop.web->shop.db`                  |
| Eine zweite Linie zwischen denselben zwei | `web->db#2`, dann `#3` und so weiter |

Das ist bequem, aber die ID folgt den Endpunkten. Sie ändert sich, wenn du:

- **die Linie neu verbindest**: Aus `web -> legacy` wird `web -> api`, ihre ID wechselt also von `web->legacy` zu `web->api`;
- **eine frühere parallele Linie löschst**: Bei zwei Linien `order -> billing` bekommt die zweite, wenn du die erste löschst, statt `order->billing#2` die ID `order->billing`.

Ein `route` nennt eine unbenannte Linie über ihre Enden, nie über diese ID, und nur wenn keine andere Linie dieselben Enden verbindet. Eine von mehreren parallelen Linien wird über ihren Namen geführt (siehe [Linien beim Namen führen](#linien-beim-namen-führen)). Den Text zu bearbeiten verschiebt eine Route also nie auf eine andere Linie.

Was die Linie von außerhalb der Datei über ihre ID findet, etwa in exportiertem SVG, sieht die neue ID.

## Benannte Beziehungen

Setze einen Namen und `=` vor eine Beziehung, um ihr eine eigene ID zu geben:

```
model {
  web    = container "Web"
  api    = container "API"
  legacy = container "Legacy API"

  calls = web -> legacy "REST" classifier "HTTPS"
}

view main {
  route calls via 200, 80
}
```

Jetzt ist die ID auf Dauer `calls`. Ändere die Linie in `calls = web -> api`, und die Route gilt weiterhin.

Du kannst eine Linie auch auf der Zeichenfläche benennen. Wähle sie aus und tippe den Namen bei **Name** unter **Advanced** in Properties ein, dann werden auch ihre Routen angepasst. Siehe [eine Beziehung unter Properties benennen](relationship-properties.md#eine-beziehung-benennen).

Benannte und unbenannte Linien können nebeneinanderstehen:

```
order -> billing "charge"
refund = order ->> billing "refund"
order -> billing "audit"
```

Diese haben die IDs `order->billing`, `refund` und `order->billing#2`. Eine Linie zu benennen nummeriert die anderen nicht um.

### Regeln für Namen

| Regel                                              | In der Praxis                                                                        |
| -------------------------------------------------- | ------------------------------------------------------------------------------------ |
| Ein Name ist ein Bezeichner                        | Buchstaben, Ziffern und `_`, nicht mit einer Ziffer beginnend                        |
| Er wird genau so verwendet, wie er geschrieben ist | `writes = web -> db` in `shop { … }` hat die ID `writes`, nicht `shop.writes`        |
| Er ist unter den Beziehungen eindeutig             | Ein zweites `x = …` ist ein Fehler                                                   |
| Er ist nicht die ID eines Elements                 | `web = …` ist ein Fehler, wo ein Element der obersten Ebene `web` heißt              |
| Er ist nicht der Name einer Art                    | `port`, `queue` oder `group` kann keine Linie benennen                               |
| Andere Wörter der Sprache sind erlaubt             | `layout` oder `view` geht: Der Pfeil sagt DiaDraw, dass die Zeile eine Beziehung ist |

Ein Name darf den Namen eines Elements in einem Container wiederholen, etwa `enrol` neben `shop.enrol`. In diesem Container meint der Name dann das Element: siehe [Wo ein Element diesen Namen hat](reconnecting-lines.md#wo-ein-element-diesen-namen-hat).

## Linien beim Namen führen

Ein `route` kann seine Linie auf zwei Arten nennen:

```
model {
  shop = system {
    web = container
    db  = database
    api = container
    web -> db "reads"
    web -> api "authenticate"
    submit = web -> api "submit"
  }
}

view main of shop {
  layout fixed
  route web -> db via 200, 80        // the one line from web to db
  route submit via 240, 160          // one of the lines from web to api, by its name
}
```

Die Enden werden im Umfang der Ansicht aufgelöst, wie bei jedem anderen Hinweis: `web` in `view … of shop` ist also `shop.web`. Enden nennen eine Linie nur, wenn keine andere sie verbindet. Jede Linie von `web` nach `db` zählt, benannt oder nicht, und eine `<->`-Linie zählt in beide Richtungen.

| Du schreibst                                       | Was du bekommst                                                                                |
| -------------------------------------------------- | ---------------------------------------------------------------------------------------------- |
| `route web -> api`, wenn zwei Linien sie verbinden | Ein Fehler, der dich bittet, die gemeinte Linie zu benennen und sie mit diesem Namen zu führen |
| `route web -> api #2`                              | Auch ein Fehler: Linien haben Namen, keine Nummern                                             |
| `route "web->db"`, die ID in Anführungszeichen     | Ein Fehler, der zeigt, was zu schreiben ist. Das war die alte Schreibweise                     |
| Eine Route, deren Linie sich nicht finden lässt    | Ein Fehler, der das sagt oder darauf hinweist, dass die Linie in die andere Richtung läuft     |

Eine Nummer bliebe nicht bei ihrer Linie. Die zweite Linie würde zu einer anderen, sobald eine vor ihr gelöscht wird, und die Route ginge stillschweigend auf sie über. Linien, auf die sich nichts bezieht, brauchen keinen Namen.

Ein Element umzubenennen benennt auch seine Enden in der Route um, und Knickpunkte auf der Zeichenfläche zu ziehen lässt den Anfang der Route so, wie du ihn geschrieben hast.

### Was die Zeichenfläche und die Importe schreiben

Die Zeichenfläche, `format` und die Importe schreiben den Namen einer Linie, wenn sie einen hat, und sonst ihre Enden.

Ziehst du die Knickpunkte einer unbenannten Linie, die ihre Enden mit einer anderen teilt, benennt die Zeichenfläche sie zuerst. Der Name kommt aus ihrer Beschriftung (`authenticate = web -> api "authenticate"`) oder sonst aus ihren Enden (`web_api`), und die Zeichenfläche schreibt `route authenticate`.

Ein Import tut dasselbe für die parallelen Linien, die er führt. Ein `connector` nennt seine Linie auf dieselbe Weise.

## Wann du eine Beziehung benennst

Benenne eine Beziehung, wenn etwas außerhalb der Linie selbst von ihr abhängt:

- Sie ist eine von mehreren Linien zwischen denselben zwei Elementen, und ein `route` oder ein `connector` bezieht sich auf sie (DiaDraw verlangt dann den Namen).
- Eine andere Linie endet an ihr, oder ein Element hängt mit `on` an ihr (auch dann ist der Name nötig).
- Du hast sie von Hand geführt oder hast es vor.
- Du rechnest damit, sie neu zu verbinden, wenn sich der Entwurf ändert, zum Beispiel beim Umstieg von einem Dienst auf einen anderen.
- Eine Seite, ein Test oder ein Stylesheet bezieht sich über das exportierte SVG auf sie.

Trifft nichts davon zu, lass sie unbenannt: Die abgeleitete ID reicht, und der Text bleibt kürzer.

## Was neues Verbinden mit IDs macht

Wenn du auf der Zeichenfläche [eine Linie neu verbindest](reconnecting-lines.md):

| Die Linie                                                     | Was geschieht                                                                |
| ------------------------------------------------------------- | ---------------------------------------------------------------------------- |
| Hat einen Namen                                               | Sie behält ihn: Aus `calls = web -> legacy` wird `calls = web -> api`        |
| Hat keinen Namen                                              | Sie nimmt die ID ihrer neuen Endpunkte an: Aus `web->legacy` wird `web->api` |
| Wird über ihre Enden geführt und bekommt eine parallele Linie | Sie bekommt einen Namen, und ihre Route wird auf diesen Namen umgeschrieben  |
| In jedem Fall                                                 | Sie bleibt ausgewählt, unter ihrer neuen ID                                  |

Das `route calls …` einer benannten Linie gilt weiterhin. Das `route web -> legacy …` einer unbenannten wird in `route web -> api …` umgeschrieben, die Knickpunkte bleiben also bei der Linie.

Eine Linie bekommt eine parallele, wenn eine andere Linie auf ihre Enden gelegt wird. Wurde sie über ihre Enden geführt, wie in `route order -> billing`, würde diese Route dann keine der beiden nennen.

Deshalb wird die geführte Linie benannt, `charge = order -> billing "charge"`, und ihre Route wird zu `route charge`. Die Route landet nie auf der anderen Linie.

### Was bleibt und was verschwindet

Eine Route behält ihre Knickpunkte, wenn ihre Linie neu verbunden wird. Sie wurden für die alten Enden gezeichnet, die Linie macht jetzt also vielleicht einen Umweg. Zieh die Knickpunkte noch einmal, oder lösche die `route`-Zeile aus der Ansicht, damit das Layout die Linie führt.

Sagt eine Route in einer [festen Ansicht](fixed-views.md) auch, wo das verschobene Ende auf seinen Kasten trifft (`from` oder `to`), verschwindet dieser Teil: Es war eine Stelle an dem Kasten, den das Ende verlassen hat.

Routen sind die einzige Stelle, an der dein Text eine unbenannte Linie nennt, also wird nur dort etwas umgeschrieben. Eine Seite, ein Test oder ein Stylesheet, das die Linie in exportiertem SVG über `data-id` findet, liegt außerhalb der Datei und wird nicht angepasst. Benenne die Linie, wenn so etwas von ihr abhängt.

## IDs, die sich nicht als Namen schreiben lassen

Ein Modell kann auch aus JSON geladen oder von einem Programm gebaut werden, und die IDs seiner Beziehungen sind dann vielleicht keine gültigen Namen (`edge-1` zum Beispiel). Wird ein solches Modell als Text geschrieben, stehen diese Linien ohne Namen darin. Liest man den Text wieder ein, bekommen sie also abgeleitete IDs.

## Siehe auch

- [Beziehungen](relationships.md) für Pfeile, Ports und Konnektoren.
- [Linien neu verbinden](reconnecting-lines.md) für das Verschieben eines Linienendes auf der Zeichenfläche.
- [DSL-Referenz: Semantik](../dsl/semantics.md) für die genauen Regeln.
- [Routen](../dsl/routes.md) für `route` und [Freie Diagramme](../dsl/freeform.md) für die anderen Layouthinweise.
- [Von Hand in festen Ansichten zeichnen](fixed-views.md) für das Knicken von Linien auf der Zeichenfläche.

# Eigenschaften einer Beziehung auf der Zeichenfläche

Eine Beziehung ist mehr als ein Pfeil mit einer Beschriftung. Ihre Art wählt eine Notation, jedes Ende kann eine Rolle und eine Multiplizität haben, und Tags, Klassifikatoren und Eigenschaften sagen noch mehr über sie:

```diadraw example
import "uml"

model {
  order = uml:class "Order"
  line = uml:class "OrderLine"
  order -[uml:associates]-> line
    source "order" multiplicity "1"
    target "lines" multiplicity "1..*" navigable
}

view main {
  include order line
  layout layered direction right spacing 150
}
```

All das kannst du im Text schreiben, oder du wählst die Linie auf der Zeichenfläche aus und füllst die Felder aus. Der [Bereich Properties](panels.md#der-bereich-properties) zeigt dann die Beziehung. Sein Titel ist die Beschriftung der Linie oder, wenn sie keine hat, die Linie so, wie du sie schreiben würdest, etwa `web -> db`.

[Eigenschaften auf der Zeichenfläche bearbeiten](element-properties.md) behandelt die Felder eines Elements und wie ein Feld [übernommen wird](element-properties.md#eine-änderung-übernehmen) und [in deinen Text kommt](element-properties.md#was-mit-deinem-text-passiert).

## Die vier Rubriken

| Rubrik               | Inhalt                                                                      | Anfangs     |
| -------------------- | --------------------------------------------------------------------------- | ----------- |
| **General**          | Die beiden Enden, die Beschriftung und der Pfeil                            | Offen       |
| **Connection style** | Das eigene Aussehen der Linie                                               | Offen       |
| **Ends**             | Rolle, Multiplizität und Zeichen jedes Endes                                | Eingeklappt |
| **Advanced**         | Die Art, der Name, Gruppen, Klassifikatoren, Tags, Fakten und Eigenschaften | Eingeklappt |

## Die Rubrik General

| Feld             | Was es schreibt                       | Wie du es ausfüllst                                                                                                                    |
| ---------------- | ------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------- |
| **From**, **To** | Nichts                                | Sie zeigen die beiden Enden. Um eines zu ändern, [zieh das Ende](reconnecting-lines.md#eine-linie-neu-verbinden) auf der Zeichenfläche |
| **Label**        | Die Beschriftung in Anführungszeichen | Beliebiger Text. Umschalt+Eingabe beginnt eine neue Zeile. Bleibt es leer, hat die Linie keine Beschriftung                            |
| **Arrow**        | `->` oder `<->`                       | **One way** oder **Both ways** mit einer Pfeilspitze an jedem Ende                                                                     |

Die Wahl des Pfeils gilt sofort. Sie behält die Art der Linie, aus `->>` wird also `<-[async]->`, und alles andere an der Linie.

Der eigene Stil der Linie kann die Pfeilspitze an der Quelle ausblenden, mit `startArrow none`. Ein Vermerk unter **Arrow** sagt das dann, und seine Schaltfläche **Use automatic marker** nimmt diesen Schlüssel heraus.

## Die Rubrik Connection style

Die Felder hier schreiben den Stilblock, der die Linie nennt. [Linienenden und Linienstile](line-styles.md#in-der-app-auswählen) zählt sie auf.

Eine Linie braucht einen Namen, bevor sie einen Stilblock haben kann. Eine Linie ohne Namen zu gestalten benennt sie zuerst, so wie DiaDraw eine Linie benennt, die eine Route braucht:

| Was die Linie hat                   | Ihr Name                                        |
| ----------------------------------- | ----------------------------------------------- |
| Eine Beschriftung                   | Höchstens vier Wörter davon: `writes_orders_to` |
| Keine Beschriftung                  | Ihre Enden: `a_b`                               |
| Einen Namen, der schon vergeben ist | Derselbe Name mit `2`, `3`, … dahinter          |

Das `route` der Linie folgt dem neuen Namen. Um ihn selbst zu wählen, tippe vorher einen eigenen bei **Name** ein. Solange ein Stilblock die Linie nennt, wird das Leeren von **Name** abgelehnt, und die Statuszeile sagt, warum.

## Die Rubrik Ends

Jedes Ende hat sechs Felder. Das sind die der Quelle; die des Ziels schreiben dasselbe an `target`.

| Feld                    | Was es schreibt                  | Wie du es ausfüllst                                                                    |
| ----------------------- | -------------------------------- | -------------------------------------------------------------------------------------- |
| **Source role**         | `source "…"`                     | Die Rolle, die die Quelle spielt, etwa `owner`                                         |
| **Source multiplicity** | `source multiplicity "…"`        | Der Text an diesem Ende, etwa `1` oder `0..*`                                          |
| **Source navigable**    | `navigable` oder `not navigable` | Wähle eines: eine offene Pfeilspitze, ein Kreuz oder **unspecified**                   |
| **Source aggregation**  | `shared` oder `composite`        | Wähle eines: eine leere oder eine gefüllte Raute an diesem Ende oder **unspecified**   |
| **Source owned**        | `owned`                          | **owned (dot)** zeichnet den Punkt für den Besitz, und **unspecified** schreibt nichts |
| **Source qualifiers**   | Ein `qualifier "…"` pro Zeile    | Einer pro Zeile, etwa `id: UUID`                                                       |

Eine Auswahl aus einer Liste gilt sofort, und die übrigen Felder werden übernommen wie die eines Elements. Bleibt eine Rolle oder Multiplizität leer, steht an diesem Ende nichts.

Die Listen zeigen nur, was die Linie selbst schreibt, nicht, was ihre Art vorgibt. `uml:composes` gibt an der Quelle eine Komposition vor, und ihre **Source aggregation** steht trotzdem auf **unspecified**. Die Vorgabe einer Art kann auch den Besitz eines Endes festlegen, das auf **unspecified** steht.

## Die Rubrik Advanced

**Advanced** beginnt mit den [vordefinierten Stilen](styles-and-themes.md#vordefinierte-stile), wie bei einem Element.

| Feld                   | Was es schreibt                  | Wie du es ausfüllst                                                                           |
| ---------------------- | -------------------------------- | --------------------------------------------------------------------------------------------- |
| **Kind**               | Die Art im Pfeil                 | `async`, `uml:inherits`, …, aus der Liste des Feldes. Bleibt es leer, hat die Linie keine Art |
| **Name (optional id)** | `name =` vor der Linie           | Ein Bezeichner wie `checkout`. Bleibt es leer, zeigt es ausgegraut die abgeleitete ID         |
| **In groups**          | `in …`                           | Die vollständigen IDs der Gruppen, zu denen die Linie gehört, durch Kommas getrennt           |
| **Classifiers**        | Je ein `classifier "…"`          | [Chips](element-properties.md#chips-und-zeilen), etwa `HTTPS` und `JSON`                      |
| **Tags**               | Je ein `tag "…"`                 | Chips, etwa `async` und `legacy`                                                              |
| **Facts**              | Je eine Angabe `name value`      | Einer pro Zeile, die Fakten, die die Art der Linie deklariert, etwa `identifying true`        |
| **Properties**         | Ein `prop "…" "…"` pro Schlüssel | Eine Zeile für jeden Schlüssel                                                                |

Der Hinweis unter **Facts** zählt die Fakten der Linienart auf. Eine `bpmn:association` nennt dort ihre Richtung: `towards both`.

## Eine Beziehung benennen

**Name** ist die ID der Beziehung, wenn du ihr eine gegeben hast, und leer, wenn die ID aus den Enden abgeleitet ist (siehe [Benannte Beziehungen](relationship-ids.md#benannte-beziehungen)).

| Du                     | Text                          |
| ---------------------- | ----------------------------- |
| Tippst einen Namen ein | `name = ` kommt vor die Linie |
| Leerst den Namen       | Das wird wieder gelöscht      |

Die Linie bleibt unter ihrer neuen ID ausgewählt. Ihr `route` nimmt den neuen Namen an oder, wenn du den Namen leerst, die Enden der Linie. Von Hand gesetzte Knickpunkte bleiben also erhalten. Benennst du die Linie in

```
model {
  …
  web -> db "writes"
}

view main {
  route web -> db via 200, 80
}
```

`calls`, ändern sich zwei Stellen:

```
  calls = web -> db "writes"
  …
  route calls via 200, 80
```

Eine Linie zu benennen oder ihr den Namen zu nehmen kann die abgeleiteten IDs anderer Linien zwischen denselben zwei Elementen ändern, denn deren `#2`, `#3` zählen die unbenannten Linien davor. Keine Route verwendet diese IDs, nichts von Hand Geführtes verliert also seine Route.

### Namen, die abgelehnt werden

Das Feld ist rot umrandet, solange ein Name darin steht, den es nicht annehmen kann, und die Statuszeile sagt, warum.

| Abgelehnt                                                                                                                                                                      | Warum                                                           |
| ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | --------------------------------------------------------------- |
| Ein Name, der kein Bezeichner ist oder den schon eine andere Beziehung hat                                                                                                     | Ein Name ist ein einziges Wort, und er nennt eine einzige Linie |
| Den Namen einer Linie leeren, die eine Ansicht führt oder als Konnektoren zeichnet, wenn andere Linien dieselben Enden verbinden                                               | Ihre Route könnte nicht sagen, welche Linie sie meint           |
| Den Namen einer solchen Linie leeren, die an einer Linie endet, die so heißt wie [ein Element im Container der Ansicht](reconnecting-lines.md#wo-ein-element-diesen-namen-hat) | Derselbe Grund                                                  |
| Einer Linie einen solchen Namen geben, während die Ansicht eine unbenannte Linie, die an ihr endet, führt oder als Konnektoren zeichnet                                        | Benenne zuerst jene andere Linie                                |
| Den Namen leeren, während ein Stilblock die Linie nennt                                                                                                                        | Die Linie behält einen Namen, solange sie einen Stil hat        |

## Gut zu wissen

| Worum es geht                      | Was du wissen solltest                                                                                                                                  |
| ---------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Eine Linie auf einmal              | Sind mehrere Dinge ausgewählt, sagt der Bereich nur, wie viele. Ein Doppelklick auf eine Linie bearbeitet ihre Beschriftung weiterhin an Ort und Stelle |
| `shape` und `description`          | Beziehungen ignorieren sie. Der Bereich bietet sie nicht an, und der Text meldet sie mit einer Warnung                                                  |
| Eine Linie umbenennen oder löschen | Ihr eigener Stilblock geht mit                                                                                                                          |
| Wo es das gibt                     | Web-App und Desktop-App                                                                                                                                 |

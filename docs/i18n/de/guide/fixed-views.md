# Von Hand in festen Ansichten zeichnen

Die meisten Ansichten werden für dich angeordnet: Du sagst, was darin ist, und kannst das Layout mit Hinweisen wie `pin db below web` steuern. Eine Ansicht mit `layout fixed` ist das Gegenteil. Jeder Kasten bleibt, wo du ihn hinsetzt, in der Größe, die du gewählt hast, und Linien knicken dort, wo du es sagst.

Aus draw.io importierte Diagramme verwenden es, und jede Ansicht, die du schreibst, kann es auch:

```diadraw example
model {
  web = container "Web app"
  db = database "Orders"
  writes = web -> db "writes"
}

view checkout {
  include *
  layout fixed
  pin web at 40, 40 size 160, 70
  pin db at 320, 200
  route writes via 380, 90
}
```

| Die Zeile                  | Wirkung                                                                                       |
| -------------------------- | --------------------------------------------------------------------------------------------- |
| `pin web at 40, 40`        | Setzt die linke obere Ecke des Kastens an diesen Punkt                                        |
| `size 160, 70` dahinter    | Gibt dem Kasten Breite und Höhe. Ohne das behält er die Größe, die seine Beschriftung braucht |
| `route writes via 380, 90` | Zählt die Punkte auf, an denen die Linie knickt                                               |

Ein `route` nennt seine Linie beim Namen oder über ihre Enden, wie `route web -> db` (siehe [Linien beim Namen führen](relationship-ids.md#linien-beim-namen-führen)). Elemente ohne `pin` stehen in einer Reihe unter den angehefteten.

## Kästen in einem Container

Der Punkt eines Kastens in einem Container zählt ab der linken oberen Ecke des Containers:

```
view checkout {
  include *
  layout fixed
  pin shop at 200, 100
  pin shop.web at 40, 60
}
```

Hier steht `web` auf der Seite bei 240, 160.

- Ein Container ohne Größe ist so groß, wie sein Inhalt es verlangt.
- Was kein `pin` hat, reiht sich unter den angehefteten Kästen seines eigenen Containers auf. Ein Container ohne eines reiht sich ein wie jeder andere Kasten, samt seinem Inhalt.
- Die Knickpunkte eines `route` zählen immer ab der Seite.

## Auf der Zeichenfläche zeichnen

All das kannst du auf der Zeichenfläche zeichnen:

| Ziel                                          | So geht es                                          | Was sich im Text ändert      |
| --------------------------------------------- | --------------------------------------------------- | ---------------------------- |
| Einen Kasten verschieben                      | Zieh ihn                                            | Sein `pin … at`              |
| Die Größe eines Kastens ändern                | Zieh an einem seiner Eckgriffe                      | Sein `pin … at … size`       |
| Eine Linie knicken                            | Zieh an einem Griff auf der Linie                   | Ihr `route … via`            |
| Wählen, wo eine Linie auf einen Kasten trifft | Zieh das Ende der Linie am Rand des Kastens entlang | Ihr `route … from` oder `to` |

Die Griffe erscheinen, wenn genau ein Kasten oder eine Linie ausgewählt ist, in der Web-App und in der Desktop-App.

Sie funktionieren auch in einem [gedrehten Container](resize-and-rotate.md#einen-container-drehen). Die Zeilen `pin` und `route` für dessen Inhalt [sagen, wo er vor der Drehung liegt](resize-and-rotate.md#hinweise-in-einem-gedrehten-container).

## Verschieben

Zieh einen Kasten, und er landet dort, wo du ihn ablegst, mit oder ohne Option (Alt). Seine Zeile `pin … at` bekommt die neue Position, und eine Größe, die er hatte, bleibt. Ein Container nimmt alles mit, was in ihm steckt, auch die Knicke der Linien dazwischen.

Ist das [Raster](grid.md) eingeblendet, landet der Kasten auf einem Rasterpunkt. [Kästen verschieben](moving.md) sagt, was das Ziehen in den anderen Layouts tut.

## Die Größe ändern

Zieh an einem Eckgriff eines ausgewählten Kastens, [wie in jeder Ansicht](resize-and-rotate.md#die-größe-ändern). Beim Loslassen bekommt das `pin` des Kastens die neue Position und Größe:

| Vorher                              | Nachher                                          |
| ----------------------------------- | ------------------------------------------------ |
| `pin web at 40, 40   // storefront` | `pin web at 40, 40 size 180, 80   // storefront` |

Ein Kasten ohne `pin` bekommt eines an der Stelle, an der er lag. Um eine Größe wieder zu entfernen, siehe [Einen Kasten an seinen Inhalt anpassen](resize-and-rotate.md#einen-kasten-an-seinen-inhalt-anpassen).

Was in einem Container angeheftet ist, bleibt auf der Seite, wo es ist: Bewegt sich die linke oder obere Seite des Containers, werden die `pin`-Zeilen darin umgeschrieben. Der Rest reiht sich ab der neuen Ecke auf.

Ein gedrehter Container dreht sich um seine Mitte. Verschiebst du eine Seite von ihm oder von einem Container darin, kann das deshalb die Knicke der Linien im Inneren umschreiben und die Positionen dort um einen Bruchteil ändern.

## Linien knicken

Wähle eine Linie aus, und es erscheinen Griffe darauf:

| Was du ziehst                                               | Wirkung                   |
| ----------------------------------------------------------- | ------------------------- |
| Den runden Griff an einem Knickpunkt                        | Verschiebt diesen Knick   |
| Den kleineren, helleren Griff in der Mitte eines Abschnitts | Fügt dort einen Knick ein |
| Einen Knick auf die gerade Linie zwischen seinen Nachbarn   | Entfernt diesen Knick     |

Beim Loslassen zählt das `route` der Linie alle ihre Knickpunkte der Reihe nach auf:

```
  route writes via 380, 90 380, 150
```

### Was in einer Route bleibt

- Ein `from` oder `to`, das schon in der Route steht und sagt, [wo die Linie auf ihre Kästen trifft](#wo-eine-linie-auf-ihre-kästen-trifft), bleibt erhalten.
- Eine Route ohne Knickpunkte und ohne `from` oder `to` wird entfernt, und die Linie wird wieder gerade gezeichnet.

Wo Linien aufeinanderliegen würden, zeichnet DiaDraw sie ein paar Pixel auseinander. Die Griffe bleiben auf den Knicken, wie sie geschrieben sind, und nur diese werden zurückgeschrieben.

### Linien, die ihre Form behalten

Die Form einer Linie ist ihr [Verbindungsstil](line-styles.md). Zwei davon behalten sie, während du knickst:

| Die Form                                         | Was sie behält                                                                                                      |
| ------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------- |
| Rechte Winkel (`orthogonalEdgeStyle`)            | Ihre rechten Winkel: Nachdem du einen Knick verschoben hast, bekommt sie die nötigen Ecken                          |
| Straight+, rechtwinklige Enden (`perpendicular`) | Ihre kurzen Stücke an den Enden: Die Griffe sitzen auf den Knicken dazwischen, und die Stücke wandern mit den Enden |

### Welchen Namen die Route verwendet

| Die Zeile                                                           | Was das Knicken schreibt                    |
| ------------------------------------------------------------------- | ------------------------------------------- |
| Hat einen Namen                                                     | `route writes via …`                        |
| Hat keinen Namen und ist die einzige Linie zwischen ihren Enden     | `route web -> db via …`                     |
| Hat keinen Namen und ist eine von mehreren zwischen denselben Enden | Zuerst einen Namen für sie, dann ihre Route |

Die Zeichenfläche nimmt den Namen aus der Beschriftung der Linie oder aus ihren Enden: Aus `web -> cache "reads"` wird `reads = web -> cache "reads"`, mit `route reads via …`.

Wenn du eine Linie neu verbindest oder sie einseitig oder zweiseitig machst, kann sie neben einer geführten Linie zwischen denselben Enden landen. Die Zeichenfläche benennt die geführte Linie dann auf dieselbe Weise.

Änderst du die Enden einer Linie im Text, gilt eine Route über ihre Enden vielleicht nicht mehr. [Benenne die Beziehung](relationship-ids.md#wann-du-eine-beziehung-benennst) also, wenn du ihre Linie von Hand formst: `writes = web -> db`.

## Wo eine Linie auf ihre Kästen trifft

Eine Linie verlässt und erreicht ihre Kästen dort, wo sie auf sie zeigt. Um die Stelle selbst zu wählen, wähle die Linie aus und zieh den runden Griff an ihrem Ende am Rand des Kastens entlang, an dem es sitzt.

Eine gestrichelte Linie und die Position der Stelle zeigen, wohin es kommt. Lass los, und das Ende ist dort **fest**:

```
  route writes from 1, 0.25 to 0, 0.5
```

`from` ist die Stelle, an der die Linie ihre Quelle verlässt, und `to` die, an der sie ihr Ziel erreicht, als Bruchteile des Kastens. `0, 0` ist dessen linke obere und `1, 1` dessen rechte untere Ecke, `1, 0.25` liegt also auf der rechten Seite, ein Viertel der Höhe von oben.

Das Ende behält seinen Platz am Kasten, wenn der Kasten verschoben, in der Größe geändert oder gedreht wird, und die Knickpunkte der Linie bleiben, wie sie sind.

| Wo du das Ende loslässt                                                  | Was geschieht                                                                                                   |
| ------------------------------------------------------------------------ | --------------------------------------------------------------------------------------------------------------- |
| Nahe am Rand seines Kastens                                              | Es ist dort fest                                                                                                |
| Deutlich im Inneren seines Kastens                                       | Es wird gelöst: Die Linie zeigt wie vorher auf den Kasten                                                       |
| Dort, wo du es gegriffen hast                                            | Nichts                                                                                                          |
| Auf einem anderen Element, Port oder einer anderen Linie, wie sonst auch | Die Linie wird [neu verbunden](reconnecting-lines.md#eine-linie-neu-verbinden), und ein festes Ende wird gelöst |

Das Ende rastet in der Mitte einer Seite ein und am [Raster](grid.md), wenn es eingeblendet ist. Bei einer Raute, einer Ellipse oder einem Kreis folgt es der Form und rastet an deren vier äußersten Punkten ein.

### Enden, die ihren Platz behalten

| Das Ende                                                                                      | Wo es bleibt              |
| --------------------------------------------------------------------------------------------- | ------------------------- |
| An einem Port                                                                                 | Am Port                   |
| Einer Linie von oder zu einer Tabellenzeile                                                   | An der Seite der Zeile    |
| Das gemeinsame der Linien einer [Kategorienmenge](../dsl/category-sets-and-exclusive-arcs.md) | Am Kreis der Menge        |
| Einer Linie, die an einer anderen Linie endet                                                 | Wo das Layout es zeichnet |

### Rechtwinklige Linien mit einem festen Ende

Eine Linie ohne Knickpunkte führt von der Seite aus, an der ihr Ende fest ist, um die anderen Kästen herum. Eine mit Knickpunkten trifft senkrecht auf diese Seite: Würde ihr letzter Knick sie an der Seite entlangführen, etwa nachdem der Kasten verschoben wurde, biegt sie 20 Pixel vor der Seite ab und kommt gerade an.

Manche bleiben so, wie die Route sie führt, und können einen Kasten kreuzen. Gib ihnen also Knickpunkte:

- eine Linie mit einem Ende, das an einem gedrehten Kasten fest ist;
- eine Linie mit einem Ende, das an einer Ecke eines Containers oder in dessen Innerem fest ist und deren anderes Ende in diesem Container liegt;
- unter dem Design `drawio` eine Linie mit eigenem draw.io-Aussehen, wie importierte Linien es haben. Sie wird so geknickt, wie draw.io sie knickt.

## Was mit deinem Text passiert

Jede Änderung ist eine kleine Bearbeitung deiner Datei und ein Schritt zum Rückgängigmachen, gemeinsam mit dem Texteditor.

| Die Bearbeitung                          | Was geschrieben wird                                                                                                          |
| ---------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------- |
| Ein `pin` oder `route`, das schon da ist | Wird an Ort und Stelle umgeschrieben. Ein Kommentar dahinter bleibt                                                           |
| Dasselbe in der Ansicht eines Systems    | Der Name bleibt, wie du ihn geschrieben hast: `pin web`, nicht `pin shop.web`                                                 |
| Ein neues `pin` oder `route`             | Kommt hinter die anderen Zeilen der Ansicht                                                                                   |
| Koordinaten                              | Werden auf ganze Zahlen gerundet, außer wenn der Inhalt eines in der Größe geänderten Containers an seinem Platz bleiben soll |
| Die Bruchteile eines `from` oder `to`    | Werden auf vier Stellen gerundet                                                                                              |

## In den anderen Layouts

Griffe zum Knicken gibt es nur in festen Ansichten. In den anderen verbindet das Ziehen am Ende einer Linie sie nur neu, und die Linien kommen vom Layout: Füge `layout fixed` hinzu, um eine Ansicht von Hand zu zeichnen, oder steuere das Layout mit Hinweisen ([Layouts](layouts.md)).

Die Größe lässt sich in jeder Ansicht ändern, und drehen kannst du in jeder außer einem Sequenzdiagramm: siehe [Größe ändern und drehen](resize-and-rotate.md).

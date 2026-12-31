# Routen

In einer Ansicht mit `layout fixed` legt ein `route` die Knickpunkte einer Linie fest und wo die Linie ihre Quelle verlässt und ihr Ziel erreicht:

```
model {
  a = process "Billing"
  b = decision "Paid?"
  check = a -> b "check"
}

view page1 {
  layout fixed
  pin a at 40, 40 size 120, 60
  pin b at 240, 30 size 100, 80
  route check via 200, 70 200, 70 from 1, 0.5 to 0, 0.5
}
```

`route a -> b via X, Y … from EX, EY to NX, NY` hat drei Teile:

| Teil   | Was er einstellt                                           |
| ------ | ---------------------------------------------------------- |
| `via`  | Die Knickpunkte der Linie                                  |
| `from` | Wo die Linie ihre Quelle verlässt, relativ zum Kasten, 0–1 |
| `to`   | Wo die Linie ihr Ziel erreicht, relativ zum Kasten, 0–1    |

`from` ist das Ende, das die Beziehung zuerst nennt, auch in einem `route b -> a` für `a <-> b`.

Wo die Linie sich eine Spur mit anderen Linien teilt, wird sie ein paar Pixel daneben gezeichnet (siehe [Linien auf einer Spur](#linien-auf-einer-spur)).

## Die Linie benennen

Die Linie wird so genannt, wie andere Hinweise Elemente nennen:

| Die Linie wird genannt über                 | Geschrieben    | Wann                                          |
| ------------------------------------------- | -------------- | --------------------------------------------- |
| Ihre Enden, im Umfang der Ansicht aufgelöst | `route a -> b` | Wenn keine andere Linie diese Enden verbindet |
| Den Namen der Beziehung                     | `route pay`    | Wenn die Beziehung einen Namen hat            |

Bei den Enden zählt jede Linie von `a` nach `b`, mit oder ohne Namen, und eine `<->`-Linie in beide Richtungen.

- Enden, die mehr als eine Linie verbindet, sind ein Fehler, der nach dem Namen der Linie fragt.
- Ein Fehler ist auch eine Zahl nach den Enden (`route a -> b #2`): Welche Linie sie auswählt, würde sich ändern, wenn eine Linie davor wegfällt.
- Früher schrieb man die ID in Anführungszeichen (`route "a->b#2"`); das ist jetzt ein Fehler, der die richtige Route zeigt.

`print`, Importe und Änderungen auf der Zeichenfläche schreiben den Namen, wenn die Linie einen hat, sonst ihre Enden. Wenn die Enden nicht genau diese Linie bestimmen, bekommt sie zuerst einen Namen (siehe [Verweise](references-and-diagnostics.md#eine-linie-die-für-dich-benannt-wird)).

In einer Liste wie `include api route db` ist `route` der Name eines Elements, wie jedes Wort einer Liste in deren Zeile (siehe [Zeilen und Anweisungen](syntax.md#zeilen-und-anweisungen)). Ein `route` als Route beginnt eine eigene Zeile.

## Wo die Linie austritt und ankommt

Ohne `from` und `to` geht die Linie in Richtung ihres ersten Knickpunkts los.

Eine rechtwinklige Linie, deren `from` oder `to` an einer Seite eines nicht gedrehten Kastens liegt, trifft senkrecht auf diese Seite. Würde ihr letzter Knick sie an der Seite entlangführen, biegt sie vorher 20 Pixel vor der Seite ab.

Ohne `via` führt die Linie von dort um die anderen Kästen herum. Von einer Ecke oder einer Stelle im Inneren des Kastens (auf der Schräge einer Raute) geht sie zuerst gerade aus dem Kasten heraus, außer wenn der Kasten ihr anderes Ende enthält.

### Beim Design drawio

Beim Design `drawio` führt eine Linie, die ihren `edgeStyle` aus dem Block eines Tags hat, wie importierte ihn haben, von einem `from` oder `to` aus nicht um die Kästen herum.

Ohne `via` knickt eine solche Linie auf halbem Weg zwischen den beiden Kästen, wie in draw.io. Das tut sie, wenn ihr `to` an der Seite liegt, die der Quelle zugewandt ist, und ihr `from`, falls vorhanden, an der Seite, die dem Ziel zugewandt ist.

## Linien auf einer Spur

Linien, deren gerade Stücke ein Stück weit aufeinanderliegen würden, werden nebeneinander gezeichnet, im Abstand von 4 Pixeln und mittig zu der Spur, auf der sie geführt wurden. Das gilt für jedes Layout außer `sequence` und `tree` und auch für die Spur eines `route`.

| Ein Ende                                                                                              | Was damit passiert                                                                                |
| ----------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------- |
| An einem Port                                                                                         | Es rückt entlang der Außenseite des Rechtecks, das den Port umgibt, egal welche Form der Port hat |
| An einem rautenförmigen oder runden Port, neben der Mitte                                             | Es hört ein wenig vor dem gezeichneten Umriss auf                                                 |
| An einer Tabellenzeile oder an einem runden, rautenförmigen oder gedrehten Element, das kein Port ist | Es bleibt, wo es ist                                                                              |
| An jedem anderen Kasten                                                                               | Es rückt an der Seite seines Kastens entlang                                                      |

Auf der Zeichenfläche bearbeitest du ein `route` so, wie es geschrieben ist, nicht so, wie es gezeichnet ist (siehe [Linien auf einer Spur werden nebeneinander gezeichnet](../decisions/lines-on-one-track-are-drawn-side-by-side.md)).

### Ein Bündel, das für die Seite zu breit ist

Ein Bündel, das für die Seite zu breit ist, wird enger gezeichnet, bis hinunter zu 2 Pixeln Abstand. Ein Port von 14 px fasst so vier Linien mit 4 Pixeln Abstand und enger bis zu sieben.

Ein Port mit mehr Linien wächst an seiner Seite entlang, um sie aufzunehmen, außer wenn seine Größe geschrieben steht, durch `size` oder durch sein `pin … at … size`.

### Linien, die in dieselbe Richtung abbiegen

Linien, die von einem Port ausgehen, oder von einem Punkt, wenn eine `perpendicular`-Linie darunter ist, und in dieselbe Richtung abbiegen, tun das in der Reihenfolge ihrer Reichweite: die am weitesten reichende zuerst. So kreuzen sie sich nicht: Eine rechtwinklige Linie biegt vor oder nach dem Ende des kurzen Stücks einer `perpendicular`-Linie ab.

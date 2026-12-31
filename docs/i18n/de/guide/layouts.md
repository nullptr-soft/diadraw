# Layouts

Die `layout`-Zeile einer Ansicht wählt den Algorithmus, der ihre Elemente platziert und ihre Linien zeichnet. Für die automatischen gibst du nie Koordinaten an: Du wählst den Algorithmus, der zum Bild passt, gibst ihm eine Richtung und hilfst mit Hinweisen nach, wenn er falsch rät.

```
view checkout of shop {
  include *
  layout tree direction right spacing 40
}
```

`direction` (`down`, `right`, `up`, `left`) und `spacing` (Pixel zwischen den Kästen) sind optional, ebenso der Algorithmus: `layout direction right` ist eine geschichtete Ansicht, die nach rechts läuft. Ohne `layout`-Zeile verwendet eine Ansicht `layered` und läuft nach unten (die Ansicht eines Szenarios verwendet `sequence`). DiaDraw schreibt keinen dieser Standardwerte, wenn es eine Datei ändert.

## Das Layout auf der Zeichenfläche einstellen

Klicke auf eine leere Stelle der Zeichenfläche. Der Bereich Properties beginnt mit **View**, also mit der Ansicht, die du gerade siehst. Unter dem, [was sie zeigt](what-a-view-shows.md#wählen-was-sie-zeigt), stehen die Teile ihrer `layout`-Zeile:

| Feld          | Was es einstellt                                                                           | Verfügbar für                                                      |
| ------------- | ------------------------------------------------------------------------------------------ | ------------------------------------------------------------------ |
| **Layout**    | Der Algorithmus, mit einer Zeile dazu, was er tut                                          | Jede Ansicht. **Sequence** gibt es für die Ansicht eines Szenarios |
| **Direction** | In welche Richtung die Ansicht läuft                                                       | Layered, Tree und Grid                                             |
| **Spacing**   | Die Pixel zwischen den Kästen. Leer bedeutet **Automatic**: der eigene Abstand des Layouts | Jedes Layout außer Fixed und Sequence                              |

Probierst du ein anderes Layout aus, bleiben Richtung und Abstand für das nächste erhalten, außer bei einer Sequenz, die beides nicht annimmt.

**Fixed** platziert nur, was ein `pin … at` hat: Kästen ohne eines stehen in einer Reihe. Wähle es für eine Ansicht, die du [von Hand zeichnen](fixed-views.md) willst. Undo bringt das vorige Layout zurück.

Die eigene Richtung eines Containers steht in seinen Eigenschaften: siehe [Container](#container).

## Einen Algorithmus wählen

| Algorithmus | Platziert Elemente                                             | Linien             | Gut für                                                    |
| ----------- | -------------------------------------------------------------- | ------------------ | ---------------------------------------------------------- |
| `layered`   | in Ebenen entlang der Flussrichtung, mit wenigen Kreuzungen    | rechtwinklig       | Architektur, Flussdiagramme, alles mit einer Richtung      |
| `tree`      | als ordentlicher Baum, Eltern mittig über den Kindern          | wie im Organigramm | Organigramme, Hierarchien, Entscheidungsbäume, Menüs       |
| `grid`      | in Reihen oder Spalten, in der Reihenfolge des Modells         | rechtwinklig       | Kataloge, Bestandslisten, Seiten wie „alle unsere Dienste“ |
| `radial`    | auf Ringen um das am stärksten verbundene Element              | gerade             | Nabe und Speichen, ein System und seine Nachbarn           |
| `force`     | so, dass sich verbundene Elemente anziehen und andere abstoßen | gerade             | Netze und Karten ohne Hauptrichtung                        |
| `fixed`     | genau dort, wo `pin … at` sie hinsetzt                         | wie geführt        | von Hand gezeichnete und importierte Diagramme             |
| `sequence`  | als Lebenslinien, mit den Schritten eines Szenarios            | Nachrichten        | Abläufe über die Zeit (siehe die DSL-Referenz)             |

Im Zweifel fang mit `layered` an: Es kommt mit jedem Graphen zurecht und hält sich an die Richtung deiner Pfeile. Wechsle, wenn das gewünschte Bild eine eigene Form hat.

### layered

Das voreingestellte Layout. Die Elemente liegen in Ebenen, sodass die meisten Linien in die Richtung der Ansicht zeigen, und die Reihenfolge in jeder Ebene ist so gewählt, dass Kreuzungen vermieden werden. Linien führen rechtwinklig um Kästen herum.

Eine Ebene ist eine Reihe, wenn die Ansicht nach unten oder oben läuft, und eine Spalte, wenn sie nach rechts oder links läuft. Die Linien entscheiden über die Ebenen, und ein Element teilt eine nur mit anderen aus seinem eigenen Container.

#### Die Ebenen steuern

Ein paar Zeilen in der Ansicht steuern sie:

```
view orders {
  layout layered direction down
  pin start first                 // in the top row
  pin done failed last            // both in the bottom row
  align review approve reject     // one row, whichever way the view flows
  order approve review reject     // their order within it
  pin archive below done          // a later row than done's
}
```

| Die Zeile                  | Wirkung                                                                                                   |
| -------------------------- | --------------------------------------------------------------------------------------------------------- |
| `pin a b first`            | Setzt sie in die erste Ebene. Andere Elemente können auch darin liegen                                    |
| `pin a b last`             | Setzt sie in die letzte Ebene                                                                             |
| `align a b c`              | Setzt sie in eine Ebene: in dieser Ansicht eine Reihe, bei einer nach rechts laufenden eine Spalte        |
| `align a b c horizontally` | Stellt sie nebeneinander, egal in welche Richtung die Ansicht läuft. `vertically` stellt sie übereinander |
| `order a b c`              | Ihre Reihenfolge innerhalb einer Ebene                                                                    |

- Eine Linie zu einem ersten Element oder von einem letzten weg läuft gegen die Flussrichtung.
- In einem Container sind die erste und die letzte Ebene die des Containers. In einem Raster aus Lanes sind es die der Reihe, in der das Element liegt.
- Ausgerichtete Elemente aus zwei Containern liegen in einer Linie, aber jedes wird mit seinem eigenen Container angeordnet.
- **Diagram › Layer** schreibt diese Zeilen für die ausgewählten Kästen und nimmt sie zurück: siehe [Eine Ebene über das Menü wählen](moving.md#eine-ebene-über-das-menü-wählen).

Eine Nummer für eine Ebene kannst du nicht angeben. Die Ebenen werden neu berechnet, wenn sich die Linien ändern, eine Nummer würde also nach einer Änderung an ganz anderer Stelle auf eine andere Reihe zeigen. Diese Zeilen behalten ihre Bedeutung.

#### Alle Elemente mit einem Tag steuern

`tag "db"` in einem `align` oder in `pin … first` oder `last` steht für jedes gezeichnete Element mit diesem Tag. `database tag "db"` steht für die Datenbanken, die ihn haben. `pin tag "db" last` hält sie also alle in der letzten Ebene, auch die, die du später hinzufügst. Ziehst du eine davon, werden stattdessen die Namen der übrigen geschrieben.

### tree

Jedes Element hängt unter dem, dessen Linie es zuerst erreicht: `a -> b` macht `b` also zu einem Kind von `a`. Elemente, auf die nichts zeigt, sind die Wurzeln, nebeneinander in der Reihenfolge, in der das Modell sie deklariert. Kinder folgen der Reihenfolge ihrer Linien.

Eine Linie, die nicht zum Baum gehört, etwa von einem zweiten Elternteil oder zurück nach oben, wird trotzdem gezeichnet und um die Kästen herumgeführt.

Baumlinien laufen vom Elternteil zu einem Querbalken gleich hinter dessen Reihe, daran entlang und weiter zum Kind, wie in einem Organigramm. Die Beschriftung einer Linie steht an ihrem letzten Stück, neben dem Kind, und der Abstand zwischen den Reihen wächst, damit sie hineinpasst. `direction right` legt den Baum auf die Seite; `up` und `left` spiegeln ihn.

### grid

Die Elemente füllen ein Raster in der Reihenfolge, in der das Modell sie deklariert, mit ungefähr so vielen Reihen wie Spalten. Neun Elemente ergeben drei Dreierreihen; zehn ergeben Reihen mit vier, vier und zwei. Um eines vor ein anderes zu setzen, [verschiebe es im Text nach oben oder unten](moving.md#die-reihenfolge-im-text-ändern).

Jede Spalte ist so breit wie ihr breitester Kasten und jede Reihe so hoch wie ihr höchster, und die Kästen stehen mittig in ihren Zellen.

| `direction`          | Wie sich das Raster füllt                   |
| -------------------- | ------------------------------------------- |
| `down`, der Standard | Reihe für Reihe, von oben nach unten        |
| `right`              | Spalte für Spalte, von links nach rechts    |
| `up`, `left`         | Dieselben beiden, von der anderen Seite her |

Linien laufen zwischen den Zellen hindurch, ein Raster passt also zu Ansichten mit wenigen Linien. Für viele Linien nimm `layered`.

### radial

Das Element mit den meisten Linien kommt in die Mitte. Die Elemente, mit denen es verbunden ist, liegen auf einem Ring darum, deren Nachbarn auf dem nächsten und so weiter.

- Jeder Zweig bekommt ein Stück des Kreises, je nachdem, wie viele Elemente daran hängen.
- Die Ringe haben so viel Abstand, dass Kästen und Beschriftungen passen.
- Teile der Ansicht, die nicht miteinander verbunden sind, liegen nebeneinander.
- Eine Richtung gibt es nicht.

### force

Jedes Paar von Elementen stößt sich ab, und jede Linie zieht ihre Enden zusammen, bis die Bewegung zur Ruhe kommt. Eng verbundene Elemente landen nah beieinander. So siehst du Häufungen, die in einer geschichteten Ansicht vielleicht nicht auffallen. Eine Richtung gibt es nicht.

Dieselbe Ansicht ergibt immer dasselbe Bild, aber ein einziges hinzugefügtes oder entferntes Element kann die anderen merklich verschieben. Soll das Bild so bleiben, nimm Hinweise, oder wechsle zu `fixed`, sobald es dir gefällt.

## Container

Alle automatischen Algorithmen ordnen zuerst das Innere jedes [Containers](../dsl/containers.md) an (die Container eines Systems, die Mitglieder einer Gruppe), mit demselben Algorithmus, und setzen den Container dann wie einen einzigen Kasten zwischen seine Nachbarn. Linien zwischen Elementen in verschiedenen Containern führen um die Kästen dazwischen herum.

In einer `layered`-Ansicht kann ein Container in seine eigene Richtung laufen: `layout of` nennt ihn und gibt seine Richtung an, und die Container darin laufen ebenso, sofern sie nichts anderes sagen.

```
view pipeline {
  layout of build direction right     // build's steps in a row, the rest of the view top to bottom
}
```

Wähle auf der Zeichenfläche den Container aus und stelle **Direction** in der Rubrik **Layout** seiner Eigenschaften ein. **Inherited** nimmt die Zeile wieder heraus und nennt die Richtung, der der Container dann folgt: die des Containers ringsum, sonst die der Ansicht.

`layout of` nimmt nur `direction` an: Algorithmus und Abstand gehören zur Ansicht. Mermaids `direction` in einem `subgraph` wird als diese Zeile importiert. In diesen Fällen gibt es eine Warnung:

- In einer Ansicht mit einem anderen Algorithmus, denn nur `layered` liest die Zeile.
- Für den eigenen Umfang der Ansicht. Dessen Kinder sind die oberste Ebene der Ansicht, stelle also das `direction` der Ansicht ein.
- Für ein Element, das die Ansicht nicht zeichnet oder von dem sie kein Kind zeichnet.

## Hinweise gelten weiter

Die Zeilen, die einen Kasten platzieren, funktionieren in jedem automatischen Layout, mit einer Ausnahme:

| Hinweis                     | In den automatischen Layouts                                                                            |
| --------------------------- | ------------------------------------------------------------------------------------------------------- |
| `pin a below b`             | Funktioniert in allen                                                                                   |
| `order a b c`               | Funktioniert in allen                                                                                   |
| `align a b` ohne Achse      | Richtet sie quer zur Richtung der Ansicht aus. In `radial` und `force`, die keine haben, in einer Reihe |
| `pin a at X, Y`             | Setzt den Kasten an diesen Punkt                                                                        |
| `pin a first`, `pin a last` | Funktionieren nur in `layered`, weil sie Ebenen brauchen. Andere warnen an der Zeile                    |

Wo die Anordnung des Algorithmus einen Hinweis nicht erfüllt, verschiebt DiaDraw die Elemente danach und führt die betroffenen Linien neu. `diadraw render` warnt vor jedem Hinweis, der sich trotzdem nicht erfüllen ließ.

Der Punkt eines `pin … at` zählt ab der linken oberen Ecke des Containers, in dem das Element steckt. `pin shop.web at 40, 60` hält `web` also dort in `shop`, egal wohin das Layout `shop` setzt: siehe [Pins in einem Container](../dsl/pins-inside-a-container.md).

Ein Element auf der Zeichenfläche zu ziehen schreibt `pin … at`. Mit gedrückter Option- oder Alt-Taste schreibt es stattdessen eine der anderen Zeilen: siehe [Kästen verschieben](moving.md).

## Namen, die DiaDraw nicht kennt

Ein falsch geschriebener oder nicht unterstützter Name wie `layout circular` oder `layout layred` zeichnet die Ansicht mit `layered` und zeigt an der `layout`-Zeile eine Warnung mit den bekannten Namen. Der Name bleibt in deiner Datei, es geht also nichts verloren, falls eine spätere Version ihn einführt.

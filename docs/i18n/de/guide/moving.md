# Kästen verschieben

Zieh einen Kasten, um ihn zu verschieben. Er bleibt in jeder Ansicht dort, wo du ihn loslässt, ganz gleich, welches Layout sie hat. Das Loslassen schreibt eine Zeile in die Ansicht:

```
view main {
  include *
  pin db at 262, 246
}
```

Die Zeile gehört nur zu dieser Ansicht, wie ein `size` oder ein `rotate`. Dasselbe Element kann also in verschiedenen Ansichten an verschiedenen Stellen liegen. Zieh den Kasten noch einmal, und seine Zeile ändert sich.

Was das Ziehen schreibt, hängt davon ab, was du ziehst und wohin:

| Du ziehst                                                            | Das schreibt es                                                                                                     |
| -------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------- |
| Einen Kasten                                                         | `pin … at`, dort, wo du loslässt                                                                                    |
| Einen Kasten mit gedrückter Option-Taste (Alt)                       | `order`, `align` oder `pin`, [nach seinen Nachbarn](#nach-den-nachbarn-ausrichten)                                  |
| Mehrere ausgewählte Kästen                                           | Ein `pin … at` [für jeden von ihnen](#mehrere-kästen-auswählen-und-verschieben)                                     |
| Einen Kasten auf einen anderen oder aus dem heraus, in dem er steckt | Nichts in der Ansicht: Der Kasten [wechselt den Container](#einen-kasten-in-einen-container-verschieben) in `model` |

Während du ziehst, sagt ein Schildchen über dem Kasten, was das Loslassen schreiben würde, etwa `at 262, 246`. Der Kasten rastet auch in einer Linie mit den Kästen ringsum ein, und [Hilfslinien](alignment-guides.md) zeigen, woran er ausgerichtet ist.

In einem automatischen Layout ordnet der Algorithmus die anderen Kästen weiterhin an. Jeder Kasten, auf dem der verschobene landet, wird beiseitegeschoben, und die Linien daran werden neu geführt. Ein Kasten mit eigenem `pin … at` wird nie weggeschoben, zwei angeheftete Kästen können also übereinanderliegen.

In einem Container zählt der Punkt ab dessen linker oberer Ecke:

```
view main {
  include *
  pin shop at 200, 100
  pin shop.web at 40, 60
}
```

Hier liegt `web` 40 rechts von der linken Seite von `shop` und 60 unter dessen Oberkante. Verschiebst du `shop`, kommt `web` mit, und nur die Zeile von `shop` ändert sich.

Auch in einem [gedrehten Container](resize-and-rotate.md#einen-container-drehen) folgt der Kasten dem Zeiger. Sein `pin` sagt, wo er vor der Drehung liegt.

## Nach den Nachbarn ausrichten

Halte beim Ziehen Option (Alt unter Windows und Linux) gedrückt, um den Kasten stattdessen im Verhältnis zu den anderen zu platzieren. Wo er landet, entscheidet über die Zeile:

| Wo der Kasten landet                                                                                          | Die Zeile, die er schreibt                                                              | Das Schildchen beim Ziehen          |
| ------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------- | ----------------------------------- |
| An einer anderen Stelle der eigenen Reihe                                                                     | `order` mit den Kästen, an denen er vorbeikam, und dem, neben dem er jetzt liegt        | `order API, Cache, Orders, Web app` |
| Hinter allen Kästen seines Containers, in Flussrichtung, in einer `layered`-Ansicht                           | `pin db first` oder `pin db last`                                                       | `first layer`, `last layer`         |
| In einer Linie mit einem anderen Kasten, auf 14 Pixel genau, in seiner Reihe und seinem Container             | `align api db`                                                                          | `align with layer of API`           |
| In einer Linie mit einem anderen Kasten, auf 14 Pixel genau, in Flussrichtung oder in einem anderen Container | `align api db horizontally` oder `vertically`                                           | `align with row of API`             |
| Irgendwo sonst                                                                                                | `pin db right of api` oder `left of`, `above`, `below`, bezogen auf den nächsten Kasten | `right of API`                      |

Ziehst du `cache` aus `api db web cache` zwischen `api` und `db`, wird `order api cache db web` geschrieben.

Lässt du `db` über der obersten Reihe einer nach unten laufenden Ansicht los, wird `pin db first` geschrieben. Ziehst du ihn später anderswohin, nimmt ihn das aus dieser Zeile heraus, und die übrigen darin genannten bleiben angeheftet.

Wählt die Zeile den Kasten über einen Tag aus (`pin tag "db" last`), schreibt das Ziehen statt des Tags die Namen der übrigen.

Diese Zeilen behalten ihre Bedeutung, wenn sich das Layout ändert, und passen deshalb zu Diagrammen, die weiter wachsen. Stimmt die Zeile schon, zum Beispiel weil zwei Kästen bereits in einer Reihe liegen, bleibt der Kasten dort, wo ihn das Layout hatte.

In einer [`layout fixed`-Ansicht](fixed-views.md) schreibt das Ablegen immer `pin … at`, mit oder ohne Option.

### Was als Reihe zählt

- Die Reihe ist das Band, das der Kasten vor dem Ziehen eingenommen hat. In einer Ansicht, die zur Seite läuft, ist es eine Spalte.
- Dazu gehören die anderen Kästen, die das Layout mit ihm zusammen anordnet: die im selben Container oder in derselben Gruppe und in denselben Lanes.
- Die Layouts radial und force haben keine Reihen, dort schreibt das Ziehen also `align` oder `pin`.

### Was das Ziehen mit `order` an den anderen Zeilen ändert

Ein Ziehen, das `order` schreibt, behält die Zeilen, die noch gelten, und nimmt den Kasten aus denen heraus, die sagten, wo er lag:

| Eine Zeile, die den Kasten nennt                                            | Nach dem Ziehen     |
| --------------------------------------------------------------------------- | ------------------- |
| Ein `pin` darüber oder darunter (daneben, wenn die Ansicht zur Seite läuft) | Bleibt              |
| Ein `align` entlang der Reihe                                               | Bleibt              |
| Ein `align` quer zur Reihe                                                  | Verliert den Kasten |
| Ein früher geschriebenes `order`                                            | Verliert den Kasten |

Eine Zeile, in der nur noch ein Name steht, verschwindet.

Der Kasten kommt zurück in die letzte dieser `order`-Zeilen statt in eine neue, wenn seine neuen Nachbarn dort noch nebeneinanderstehen. Ziehst du `db` zwischen `api` und `web`, wird aus `order api web cache db` die Zeile `order api db web cache`.

Das Schildchen beim Ziehen zeigt die Zeile für sich, bevor sie in eine andere eingeht.

### Wenn eine Verschiebung einer anderen Zeile widerspricht

Jede andere Verschiebung, die ein älteres `align`, `order` oder `pin` neben einem Kasten nicht zulässt, nimmt den Kasten in derselben Änderung aus dieser Zeile. Ziehst du `b` weit an den anderen vorbei, wird aus `order a b c` die Zeile `order a c`. Eine ältere Zeile, die noch gelten kann, bleibt, wie sie ist.

## Eine Ebene über das Menü wählen

In einer [`layered`](layouts.md#layered)-Ansicht legt **Diagram › Layer** fest, wohin die ausgewählten Kästen kommen, ganz ohne Ziehen. Ein Rechtsklick auf einen Kasten zeigt dasselbe Menü, und in VS Code heißt es **Layer…**.

| Befehl                               | Die Zeile, die er schreibt | Wirkung                                                                       |
| ------------------------------------ | -------------------------- | ----------------------------------------------------------------------------- |
| **First layer**                      | `pin a b first`            | Setzt die Kästen in die erste Reihe oder Spalte ihres Containers              |
| **Last layer**                       | `pin a b last`             | Setzt sie in die letzte                                                       |
| **Same layer**                       | `align a b`                | Setzt zwei oder mehr Kästen in eine Reihe oder Spalte                         |
| **Every “db” in the first layer**, … | `pin tag "db" first`, …    | Dasselbe für jeden Kasten mit einem Tag, den die ausgewählten gemeinsam haben |

- Ein Häkchen zeigt, was die Ansicht schon festlegt. Wählst du es noch einmal, wird es zurückgenommen.
- Eine ältere Zeile, die etwas anderes sagt, etwa ein `pin … at` oder das andere Ende, verliert diese Kästen in derselben Änderung, und ein einziges Undo stellt sie wieder her.
- Kann das Layout das mit den verbleibenden Zeilen nicht, sagt der Befehl es und ändert nichts.
- Kästen in verschiedenen Containern haben keine gemeinsame Ebene, deshalb ist **Same layer** für sie abgeschaltet.

**Diagram › Let the layout place it** macht das Gegenteil: Der Befehl nimmt die ausgewählten Kästen aus jedem `pin`, `align` und `order` der Ansicht heraus, sodass das Layout sie dorthin setzt, wo es am besten passt. Er funktioniert in jedem Layout außer `fixed` und `sequence`. Kästen, die neben einem von ihnen angeheftet sind, bleiben neben ihm.

## Mehrere Kästen auswählen und verschieben

| Ziel                                                                  | So geht es                                                                                 |
| --------------------------------------------------------------------- | ------------------------------------------------------------------------------------------ |
| Einen Kasten auswählen                                                | Klicke ihn an                                                                              |
| Einen Kasten oder eine Linie zur Auswahl hinzufügen oder herausnehmen | Klicke mit gedrückter Umschalttaste oder mit Command (Ctrl unter Windows und Linux) darauf |
| Einen Bereich auswählen                                               | Drücke auf eine leere Stelle der Zeichenfläche und zieh einen Auswahlrahmen auf            |
| Einen Bereich zur Auswahl hinzufügen                                  | Halte die Umschalttaste oder Command (Ctrl) gedrückt, während du den Rahmen aufziehst      |
| Alles in der Ansicht auswählen                                        | Command-A (Ctrl-A unter Windows und Linux), auf der Zeichenfläche                          |
| Die Auswahl aufheben                                                  | Escape oder ein Klick auf die leere Zeichenfläche                                          |
| Nur einen von mehreren ausgewählten Kästen auswählen                  | Klicke ihn an, ohne zu ziehen                                                              |

Ein Auswahlrahmen erfasst alles, was ganz darin liegt, Kästen wie Linien. Drückst du in einem Container, wählt das den Container aus, statt einen Rahmen zu beginnen. Beginne den Rahmen also außerhalb, oder wähle die Kästen mit Umschalt-Klick aus.

Zieh einen beliebigen der ausgewählten Kästen, und alle bewegen sich zusammen. Der Umriss jedes Kastens zeigt, wo er landen wird.

Das Loslassen schreibt für jeden Kasten eine `pin … at`-Zeile, als eine einzige Änderung. Ein einziges Undo setzt also alle zurück. Ein Kasten in einem anderen ausgewählten wandert mit ihm und braucht keine Zeile:

```
view main {
  include *
  pin api at 262, 120
  pin db at 262, 246
}
```

- Mehrere Kästen landen immer dort, wo du loslässt: Option (Alt) richtet sie nicht nach ihren Nachbarn aus.
- In einer `layout fixed`-Ansicht behält eine Linie, deren beide Enden sich bewegen, ihre Form, weil ihre Knickpunkte mitwandern.
- Entf (oder die Rücktaste) entfernt alles Ausgewählte aus der Datei. [**Remove from this view**](what-a-view-shows.md#eine-form-aus-einer-einzelnen-ansicht-entfernen) lässt es nur in dieser Ansicht weg.
- ⌘G (Ctrl+G unter Windows und Linux) [fasst sie zu einer Gruppe zusammen](grouping.md).

## Einen Kasten in einen Container verschieben

Zieh einen Kasten über einen anderen und lass los, wenn der Zeiger in dessen Innerem ist: Der Kasten kommt hinein. Der andere kann schon Kästen enthalten oder noch keinen; dann wird er dadurch zum Container.

Zieh einen Kasten aus dem Container, in dem er gezeichnet ist, auf die leere Zeichenfläche, und er kommt heraus: in den Container ringsum oder auf die oberste Ebene. Der Rahmen einer [Gruppe](grouping.md#eine-form-hinein--oder-herausverschieben) funktioniert genauso.

Beim Ziehen ist der Kasten, in den er käme, umrandet, und das Schildchen sagt `into Shop` oder `out of Shop`. Stecken Kästen ineinander, zählt der kleinste unter dem Zeiger.

### Was sich im Text ändert

Die Deklaration wandert im Text ans Ende ihres neuen Containers. Der Kommentar am Ende ihrer Zeile und die Kommentare direkt darüber kommen mit, ebenso alles, was der Kasten enthält. Alles, was ihn nennt, folgt seiner neuen ID:

```diadraw example
model {
  shop = system "Shop" {
    db = database "Orders"
  }
  edge = system "Edge" {
    cdn = container "CDN"
    web = container "Web app"  // the storefront
  }
  edge.web -> shop.db "writes"
}
```

Hier wurde `web` aus `shop` in `edge` gezogen. Aus `shop.web` wurde `edge.web` in der Linie, im `route` jeder Ansicht und in jedem anderen Verweis. Undo macht das rückgängig.

Der Name des Kastens kann für eine Linie im neuen Container ein anderes Element verdecken: Ein `web` meinte dort das `web` der obersten Ebene. Diese Linie nennt das andere dann von der obersten Ebene aus, als `.web`.

### Wohin der Kasten kommt

Im neuen Container platziert das Layout den Kasten, mit oder ohne Option (Alt), es wird also kein `pin` geschrieben. Was ihn vorher platziert hat, verschwindet in jeder Ansicht, die den Kasten an der alten Stelle gezeichnet hat:

- sein eigenes `pin`; in einer `layout fixed`-Ansicht bleibt die Größe, die das `pin` hatte, als `size` erhalten
- ein `pin` zwischen ihm, oder etwas in ihm, und einem Kasten, den er zurückgelassen hat
- sein Name in einem `align` oder einem `order`
- in einer `layout fixed`-Ansicht die Knickpunkte der Linien zwischen dem, was in ihm steckt

Sein `size` und sein `rotate` bleiben, ebenso die Positionen der angehefteten Kästen in ihm, denn sie zählen ab seiner eigenen Ecke. Zieh ihn innerhalb des Containers noch einmal, um ihn dort zu platzieren.

Eine Sequenzansicht behält die Reihenfolge ihrer Lebenslinien. Die `layout fixed`-Ansicht, in der du den Kasten ablegst, heftet ihn dort an, wo du loslässt.

### Was nichts aufnimmt

| Du lässt los über                                                                                                                                            | Was geschieht                                       |
| ------------------------------------------------------------------------------------------------------------------------------------------------------------ | --------------------------------------------------- |
| Einer Person, einer Entscheidung, einem UML-Akteur oder einem anderen Element, [das keine anderen enthalten kann](../dsl/what-can-contain-other-elements.md) | Der Kasten kommt in den Container um dieses Element |
| Einem Port, einer Tabelle oder einer ihrer Zeilen, einem Zusatz oder einem Kasten, der am Rand eines anderen gezeichnet ist                                  | Nichts kommt hinein                                 |

Auf dem Rahmen einer Gruppe kommt der Kasten [in diese Gruppe](grouping.md#eine-form-hinein--oder-herausverschieben).

### Wann ein Kasten seinen Container behält

| Das Ziehen                                                                                                     | Was geschieht                                                                              |
| -------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------ |
| Ein Kasten in sich selbst oder in einen Kasten, den er enthält                                                 | Nicht möglich                                                                              |
| Ein Kasten in einen Container, der schon einen Kasten, eine benannte Linie oder ein Szenario dieses Namens hat | Abgelehnt: Ändere zuerst seine ID                                                          |
| Ein Kasten mit einem Szenario, das eine Ansicht nennt                                                          | Abgelehnt, weil sich der Text nicht an Ort und Stelle ändern lässt. Verschiebe ihn im Text |
| Ein Port, eine Tabellenzeile, ein Zusatz oder ein Kasten, der am Rand eines anderen gezeichnet ist             | Er wird nur verschoben                                                                     |
| Mehrere ausgewählte Kästen                                                                                     | Sie bewegen sich zusammen und behalten ihre Container                                      |
| Ein beliebiger Kasten in einer Sequenzansicht                                                                  | Er wechselt den Container nicht                                                            |

Wird eine Verschiebung abgelehnt, sagt die Statuszeile, warum.

## Die Reihenfolge im Text ändern

Wo die Hinweise der Ansicht und die Linien eine Wahl lassen, setzt ein Layout die Formen in der Reihenfolge, in der der Text sie deklariert. Das gilt auch für die Zeilen einer Tabelle, die Lanes eines Pools und die Ports auf einer Seite einer Form.

Um diese Reihenfolge zu ändern, wähle ein Element aus und tu eines davon:

- Wähle **Move up** oder **Move down** unter **Edit › Order** oder im Menü der Zeichenfläche.
- Drücke Alt+↑ oder Alt+↓ (⌥↑ und ⌥↓ auf dem Mac).

Die Zeilen des Elements rücken vor die des vorigen oder hinter die des nächsten, samt ihren Kommentaren und allem, was sein `{ … }` enthält:

```
model {
  // Takes the orders.
  api = container "API"
  db = database "Orders"
}
```

Nachdem `db` nach oben verschoben wurde:

```
model {
  db = database "Orders"
  // Takes the orders.
  api = container "API"
}
```

Es rückt am nächstgelegenen vorbei, das diese Ansicht neben ihm zeichnet: im selben Container, in derselben Gruppe und Lane, bei einem Port auf derselben Seite. Alles andere im Text bleibt, wo es ist.

Die eigenen Zeilen der Ansicht wie `pin`, `align` und `order` bleiben und sagen, wo eine Form liegt, ganz gleich, wie die Reihenfolge ist. Nur in einer `fixed`-Ansicht können sich beide widersprechen, denn dort stehen Formen ohne `pin` in der Reihenfolge des Textes nebeneinander. Eine Zeile, der die neue Reihenfolge widerspricht, wird dann entfernt.

Undo bringt alles zurück.

Was du siehst, hängt von der Ansicht ab:

| In                        | Die neue Reihenfolge zeigt sich als                                                 |
| ------------------------- | ----------------------------------------------------------------------------------- |
| Einer `layered`-Ansicht   | Platz in der Ebene, wenn das keine Kreuzungen hinzufügt                             |
| Einem `tree`              | Reihenfolge der Wurzeln. Kinder folgen der Reihenfolge ihrer Linien                 |
| Einem `grid`              | Nächste Zelle                                                                       |
| Einer `fixed`-Ansicht     | Vorrang beim Überlappen: Von zwei Formen liegt die spätere im Text oben             |
| Einer Tabelle, einem Pool | Reihenfolge der Zeilen und der Lanes                                                |
| Einem Sequenzdiagramm     | Nichts, die Befehle sind deshalb abgeschaltet. Die Schritte ordnen die Lebenslinien |

Wird die Form trotzdem an derselben Stelle gezeichnet, sagt das eine Meldung. Die Reihenfolge im Text hat sich dennoch geändert, auch für die anderen Ansichten.

Ein Attribut einer Tabelle kann auch [in die Zeile darüber](er-diagrams.md#zusammengesetzte-attribute) wandern.

## Einen Kasten zurücksetzen

Lösche seine Zeile mit `pin`, `align` oder `order` aus der Ansicht, und das Layout platziert ihn wieder.

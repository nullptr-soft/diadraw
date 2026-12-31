# Semantik

Was jede Anweisung bedeutet und welche Regeln überall gelten, wo eine Angabe steht.

| Thema                                                           | Siehe                                                            |
| --------------------------------------------------------------- | ---------------------------------------------------------------- |
| Die eingebauten Arten und wie eine Art heißen darf              | [Elementarten](element-kinds.md)                                 |
| Die Arten von C4, UML, BPMN und den anderen Bibliotheken        | [Arten der eingebauten Bibliotheken](built-in-library-kinds.md)  |
| Wie diese Arten gezeichnet werden                               | [Was die eingebauten Bibliotheken zeichnen](library-drawings.md) |
| Wie ein Element mit Kindern gezeichnet wird und wie groß es ist | [Grenzen](boundaries.md)                                         |
| Was `rotate` dreht                                              | [Gedrehte Elemente](turned-elements.md)                          |
| Von wo aus ein Punkt in einem Container gezählt wird            | [Pins in einem Container](pins-inside-a-container.md)            |

## Was jede Anweisung bedeutet

### Das Modell und seine Elemente

| Du schreibst                          | Bedeutung                                                                                        |
| ------------------------------------- | ------------------------------------------------------------------------------------------------ |
| `model "Shop" description "…"`        | Wie das Modell heißt und worum es darin geht                                                     |
| `web = container "Web app"` in `shop` | Ein Element mit der ID `shop.web`, der Art `container` und der Beschriftung `Web app`, in `shop` |
| Keine Beschriftung                    | Die Beschriftung ist der Name des Elements, `web`                                                |
| `description`                         | Ein längerer Text über das Element. An einer Beziehung wird er ignoriert, mit einer Warnung      |
| `classifier`, `tag`                   | Seine Klassifikatoren und seine Tags, in der geschriebenen Reihenfolge                           |
| `prop "k" "v"`                        | Eine Eigenschaft des Elements oder der Beziehung                                                 |
| `group "Build" { … }`                 | Eine Gruppe der Elemente darin                                                                   |
| `attribute "x"` unter einem Element   | Eine Zeile im Abschnitt `attribute` des Elements                                                 |

Der Name einer Art ist keine ID, also darf kein Element, keine Linie und kein Szenario wie eine Art heißen: siehe [Der Name einer Art ist keine ID](element-kinds.md#der-name-einer-art-ist-keine-id).

### Beziehungen und Szenarien

| Du schreibst                      | Bedeutung                                                                                                      |
| --------------------------------- | -------------------------------------------------------------------------------------------------------------- |
| `a -> b "label"`                  | Eine Beziehung mit der ID `a->b` (`a->b#2`, `#3`, … bei Wiederholungen)                                        |
| `pay = a -> b`                    | Eine Beziehung mit der ID `pay`                                                                                |
| `a.http -> b`                     | Mit `http = port` in `a`: Die Linie endet an diesem Port, am Rand von `a` (siehe [Ports](ports-and-groups.md)) |
| `login = scenario "Log in" { … }` | Ein Szenario mit der ID `login`. Im Element `shop` ist die ID `shop.login`                                     |

### Ansichten

| Du schreibst                | Bedeutung                                                                                               |
| --------------------------- | ------------------------------------------------------------------------------------------------------- |
| `view v of shop`            | Eine Ansicht der Kinder von `shop`                                                                      |
| `view v of login`           | Eine Ansicht des Szenarios `login`, als Sequenzdiagramm oder auf den Kästen gezeichnet                  |
| `include *`                 | Jedes Element im Umfang. Ohne `include` gilt dasselbe, in der Ansicht eines Szenarios jeder Teilnehmer  |
| `include **`                | In `view … of x`: `*`, `x` als Umriss und die Elemente mit einer Linie von oder zu `x` oder etwas darin |
| `include container tag "x"` | Die Elemente im Umfang, die von dieser Art sind und diesen Tag haben                                    |
| `notation er:chen`          | Die Notation, in der die Ansicht gezeichnet wird                                                        |

### Das Layout und die Hinweise

| Du schreibst                                   | Bedeutung                                                                                                                                                           |
| ---------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `layout …`                                     | Algorithmus, Richtung und Abstände der Ansicht: siehe [Das Layout](#das-layout)                                                                                     |
| `layout of api direction right`                | Die Kinder von `api` und deren Kinder laufen nach rechts (geschichtete Ansichten)                                                                                   |
| `pin a below b`                                | `a` ist unter `b`                                                                                                                                                   |
| `pin a b first`, `pin c last`                  | In der ersten (oder letzten) Ebene ihres Containers oder ihrer Reihe in einem Raster aus Lanes (geschichtete Ansichten)                                             |
| `pin a at 10, 20 size 120, 60`                 | Eine Position und, wenn du willst, eine Größe. In einem Container zählt sie [von seiner Ecke aus](pins-inside-a-container.md)                                       |
| `route a -> b via 1, 2 from … to …`            | Die Knicke der Linie und wo sie austritt und eintritt: ein Punkt jedes Kastens, 0 bis 1 in der Breite und 0 bis 1 nach unten                                        |
| `size a 200, 80`                               | Die Größe des Elements in dieser Ansicht, die jedes Layout beibehält. Bei einem Container [die kleinste, die er einnimmt](boundaries.md#die-größe-eines-containers) |
| `rotate a 30`                                  | Um 30° im Uhrzeigersinn um seine Mitte gedreht, [mit allem, was darin gezeichnet ist](turned-elements.md)                                                           |
| `connector "A" a -> b`                         | Die Linie, gezeichnet als Konnektorpaar oder an einem Ende mit einem Konnektor zu einer anderen Seite                                                               |
| `align a b`                                    | Auf einer Linie quer zum Fluss: eine Ebene in einer geschichteten Ansicht, egal in welche Richtung sie läuft                                                        |
| `align a b horizontally`                       | In einer Reihe (oder mit `vertically` in einer Spalte)                                                                                                              |
| `align tag "db"`, `pin database tag "db" last` | Ein `align` oder `pin` der Elemente mit diesem Tag oder von dieser Art mit diesem Tag: siehe [Hinweise, die nach Tag auswählen](#hinweise-die-nach-tag-auswählen)   |
| `order a b c`                                  | Die Reihenfolge der Elemente. In einer Sequenz die der Lebenslinien                                                                                                 |

#### Hinweise, die nach Tag auswählen

`align` und `pin … first` oder `last` nehmen unter ihren Namen auch `tag "db"` oder eine Art und einen Tag an (`database tag "db"`). Das wählt die Elemente mit diesem Tag aus, die die Ansicht zeichnet, in jeder Tiefe und in der Reihenfolge ihrer Deklaration:

- Ein Element, das später mit diesem Tag gezeichnet wird, kommt ohne eine Änderung auf die Linie.
- Ein Port oder der Umriss eines Nachbarn wird nicht ausgewählt.
- In einem `align` wird nichts ausgewählt, was in einem anderen Element der Linie liegt oder es umgibt, denn die beiden können nicht auf einer Linie stehen.
- Ein Name direkt vor `tag` wird als dessen Art gelesen, also steht ein Tag ohne Art vor den Namen: `pin tag "db" cache last`.
- Eine Art braucht hier einen Tag: `align database` ist ein Fehler. `include database` wählt jede Datenbank aus, aber eine Zeile, die Kästen platziert, sagt, welche.
- Ein Selektor, der seiner Zeile nichts hinzufügt, ergibt eine Warnung, ebenso ein `align`, dem nur ein Element bleibt.
- Die Tags in den Zeilen einer Ansicht wählen zusammen höchstens 100.000 Elemente aus. Ein Element zählt einmal für jede Zeile, die es auswählt, und eine Zeile über der Grenze platziert nichts, mit einer Warnung.

Wenn du ein Element ziehst, das ein Selektor auswählt, treten an die Stelle des Selektors die Namen der anderen, sodass die Zeile sagt, was gezeichnet ist.

### Designs, Arten und Stile

| Du schreibst                         | Bedeutung                                                        |
| ------------------------------------ | ---------------------------------------------------------------- |
| `theme dark`                         | Das Design des Dokuments oder, in einer Ansicht, das der Ansicht |
| `theme brand extends dark { … }`     | Ein eigenes Design auf der Grundlage von `dark`                  |
| `kind phase = process { … }`         | Eine eigene Art auf der Grundlage von `process`                  |
| `style container { fill "#438dd5" }` | Ein Aussehen für jedes Element der Art `container`               |

### Dekorationen

| Du schreibst                       | Bedeutung                                                          |
| ---------------------------------- | ------------------------------------------------------------------ |
| `note n "x" right of a`            | Eine Notiz mit dem Namen `n`, rechts von `a`                       |
| `note "x" right of a size 200, 80` | Dasselbe mit einer Größe. Ohne `size` ist sie so groß wie ihr Text |
| `box "x" around a b`               | Ein Rahmen um `a` und `b`                                          |
| `legend below a`                   | Eine Legende unter `a`                                             |
| `memo -> a`                        | Ein Pfeil von der Notiz `memo` zu `a`                              |

Was ein Programm unter jeder dieser Anweisungen findet, steht unter [Der Code von DiaDraw](../guide/code.md#namen-im-modell).

## Das Layout

Der Layoutalgorithmus ist einer von `layered` (der Standard), `tree`, `grid`, `radial`, `force`, `fixed` und `sequence` (was jeder bewirkt, steht im [Editor-Handbuch](../guide/layouts.md)). Jeder andere Name bleibt erhalten, es läuft aber der geschichtete Algorithmus, mit einer Warnung in der `layout`-Zeile.

Jeder Teil von `layout` ist optional, solange einer geschrieben ist:

| Teil            | Ohne ihn                                                   |
| --------------- | ---------------------------------------------------------- |
| Der Algorithmus | `sequence` in der Ansicht eines Szenarios, sonst `layered` |
| `direction`     | `down`                                                     |
| `spacing`       | Der Algorithmus wählt den Abstand                          |

`diadraw format`, die Zeichenfläche und die Importe lassen die Standardwerte weg, und eine Ansicht, die nur Standardwerte hat, bekommt keine `layout`-Zeile. Ein ausgeschriebener Standardwert bedeutet dasselbe.

`sequence` nimmt weder eine Richtung noch einen Abstand an. Beides ergibt dort eine Warnung, außer `direction down`.

## Eine zweimal geschriebene Angabe

Eine Angabe, die einen einzigen Wert enthält, bekommt beim zweiten Mal eine Warnung, und der letzte gültige Wert gewinnt. Die Regel ist überall dieselbe:

| Wo                                                                                   | Die Angaben mit einem einzigen Wert                                                               |
| ------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------- |
| Ein Element                                                                          | `description` und `on`                                                                            |
| Ein Element oder eine Linie                                                          | `in` sowie `prop` mit demselben Schlüssel                                                         |
| Ein Linienende                                                                       | Jeder Fakt, den das Ende nennt                                                                    |
| Ein Fakt einer Bibliotheksart                                                        | Ein Fakt, dem seine Art einen einzigen Wert gibt: alle außer `elements`                           |
| Ein `style`-Block, der Rumpf einer Art, ein Design und das Aussehen einer Dekoration | Ein zweimal gesetzter Schlüssel                                                                   |
| Das Modell                                                                           | Sein Titel und seine `description`, in einem `model`-Kopf oder über mehrere `model`-Blöcke        |
| Das Dokument                                                                         | Sein `theme`                                                                                      |
| Eine Ansicht                                                                         | `layout`, `theme`, `notation` und `autonumber` sowie `direction` oder `spacing` in einem `layout` |
| Eine Ansicht, für ein Element                                                        | `pin … at`, `size`, `rotate`, `layout of` oder `pin … first` oder `last`                          |
| Eine Ansicht, für eine Linie                                                         | `route` oder `connector`                                                                          |

Auch eine zweite `source`- oder `target`-Angabe ergibt eine Warnung und fügt ihre Fakten denen des Endes hinzu.

`size` und `pin … at … size` für dasselbe Element legen beide seine Größe fest, was ebenfalls eine Warnung ergibt. Dort entscheidet das Layout, nicht die Reihenfolge: Ein `fixed`-Layout zeichnet die Größe des Pins, die anderen die aus `size`.

### Ein Wert, den die Angabe nicht annimmt

Ein Wert, den seine Angabe nicht annimmt und der eine eigene Meldung hat, ersetzt keinen gültigen, der davor steht:

- Nach `trigger timer` und `trigger timr`, einem Wort, das die Art nicht aufführt, ist das Ereignis ein Timer.
- Nach `layout tree` und `layout treee` ist die Ansicht als Baum angeordnet.

Dasselbe gilt für:

- Ein unbekanntes `theme` sowie ein Design oder eine Notation, die die Bibliothek nicht hat.
- Eine `notation`, deren Alias kein `import` deklariert.
- Einen Stilwert, den sein Schlüssel nicht annimmt: `fontSize big`.
- Ein `on` oder `in`, das kein Element nennt, das es annehmen kann.
- Den Wert eines Fakts in Anführungszeichen, wo die Art ein Wort erwartet, oder umgekehrt.

Die Warnung an der zweiten Angabe sagt dann, dass du eine davon entfernen sollst. Wenn kein Wert gültig ist, bleibt der letzte erhalten, wie er es auch allein würde.

### Angaben, die hinzufügen

Angaben, die etwas hinzufügen, statt es festzulegen, darfst du beliebig wiederholen:

- `tag`, `classifier`, `qualifier` und ein `elements`-Fakt
- die Zeilen eines Abschnitts
- `include` und `exclude`
- die Hinweise, die relativ zu anderen Elementen platzieren: `pin … below`, `align` und `order`

Ein `pin … first` oder `last` nennt ein Element nur einmal. Wenn eine spätere Zeile es noch einmal als erstes oder letztes anheftet, bekommt sie eine Warnung, und die spätere Zeile gewinnt.

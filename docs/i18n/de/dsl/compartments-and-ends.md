# Abschnitte

Die Abschnitte eines Elements führen Textzeilen in seinem Kasten auf, so wie eine Klasse ihre Attribute und Methoden aufführt. Eine Zeile steht nach der Deklaration: der Name des Abschnitts, dann der Text.

```
import "uml"

model {
  order = uml:class "Order" classifier "entity"
    attribute "id: UUID"
    attribute "total: Money"
    method "place()"
    method "cancel()"
  first = uml:object "first: Order"
    slot "id = 42"
  paid = uml:state "Paid"
    behavior "entry / notify()"
}
```

Die Zeilen in den Abschnitten eines Elements, was eine Linie über ihre Enden sagt und woran ein Element angehängt ist, sind Angaben der Sprache. Der Editor prüft und vervollständigt sie also und benennt um, was sie nennen:

| Angabe                 | Was sie sagt                                                                                                                                   |
| ---------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------- |
| `<compartment> "…"`    | an einem Element: eine Zeile des Abschnitts, den dieses Wort nennt; wiederholbar                                                               |
| `source …`, `target …` | an einer Linie: [dieses Ende](relationship-ends.md), seine Rolle und seine Fakten                                                              |
| `on <element>`         | an einem Element: [das Element oder die Linie, an die es angehängt ist](attached-elements.md), etwa die Aufgabe eines angehefteten Ereignisses |
| `in <group> …`         | an beiden: [die Gruppen, zu denen es gehört](belonging-to-groups.md), ohne in ihnen gezeichnet zu sein                                         |

## Die Abschnitte einer Art

Eine Art deklariert der Reihe nach die Abschnitte, die ihre Elemente zeichnen, und das Wort, das jedem eine Zeile hinzufügt, ist der Name des Abschnitts. Die Arten der Bibliothek `uml` deklarieren diese:

| Art               | Abschnitte, in der Reihenfolge der Zeichnung                                                                      |
| ----------------- | ----------------------------------------------------------------------------------------------------------------- |
| `uml:class`       | `parameter` (Template-Parameter, in einem gestrichelten Kasten in der rechten oberen Ecke), `attribute`, `method` |
| `uml:object`      | `slot`                                                                                                            |
| `uml:interface`   | `attribute`, `method`                                                                                             |
| `uml:datatype`    | `attribute`, `method`                                                                                             |
| `uml:enumeration` | `literal`, `attribute`, `method`                                                                                  |
| `uml:signal`      | `attribute`                                                                                                       |
| `uml:stereotype`  | `attribute`                                                                                                       |
| `uml:state`       | `behavior` (entry-, do-, exit- und interne Übergänge)                                                             |
| `uml:usecase`     | `extension`, mit der Überschrift „extension points“                                                               |
| `uml:component`   | `provided`, mit der Überschrift „provided interfaces“, und `required`, mit der Überschrift „required interfaces“  |

### Die Schnittstellen einer Komponente

Eine Komponente führt die Schnittstellen, die sie bereitstellt und benötigt, mit Namen auf:

```
import "uml"

model {
  shop = uml:component "Shop"
    provided "IOrders"
    provided "ICart"
    required "IPayment"
}
```

Diese Namen sind Text, der kurze Weg, eine Komponente zu skizzieren. Um zu zeigen, wer mit wem verbunden ist, schreibst du die Schnittstellen als Elemente und verbindest sie mit [`uml:provides`- und `uml:requires`-Linien](provided-and-required-interfaces.md). Sie werden als Kugeln und Buchsen gezeichnet, in einer Ansicht mit [`notation uml:interfacelists`](provided-and-required-interfaces.md#schnittstellen-als-listen) als solche Listen.

Ein Name in einer Liste ist die Schnittstelle dieses Namens, also [zeigt eine Komponente mit Name und Linie sie nur einmal](provided-and-required-interfaces.md#ein-name-der-auch-geschrieben-ist).

### Abschnitte deiner eigenen Arten

Die Art eines Dokuments deklariert eigene mit `compartment name`, nach denen der Art, auf der sie aufbaut (siehe [eigene Arten](your-own-kinds.md)):

```
kind requirement = process {
  compartment risk
  compartment verify
}

model {
  login = requirement "Log in" risk "high" verify "by test"
}
```

Die Art einer Bibliothek deklariert sie mit `compartments` in ihrem Manifest (siehe [Name, Beschriftung und Abschnitte einer Art](../libraries/kind-text.md#abschnitte)).

### Titel und Optionen eines Abschnitts

Eine Art kann mit einem Titel und einem Block mit Optionen sagen, wie jeder ihrer Abschnitte gezeichnet wird:

```
kind requirement = process {
  compartment risk "risks"
  compartment verify "verified by"
}

kind record = process {
  compartment field { keepEmpty true }
}

kind template = process {
  compartment input { placement corner }
  compartment step
}
```

| Geschrieben               | Was gezeichnet wird                                                                                                                                                       |
| ------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `"risks"`, nach dem Namen | Eine Überschrift über den Zeilen, klein, kursiv und zentriert, wie geschrieben                                                                                            |
| `{ keepEmpty true }`      | Der Abschnitt auch dann, wenn das Element keine Zeile darin hat, sodass das Element immer ein Kasten ist, außer [mit Kindern in der Ansicht](#mit-kindern-in-der-ansicht) |
| `{ placement corner }`    | Die Zeilen in einem gestrichelten Kasten in der rechten oberen Ecke, wie die Template-Parameter einer Klasse                                                              |

Eine Art kann einen Abschnitt der Art nennen, auf der sie aufbaut, um ihn zu ändern. Der Abschnitt behält seinen Platz, und was die Art nicht sagt, bleibt, wie es war. `""` nimmt einen Titel weg, und `keepEmpty false` blendet den Abschnitt aus, wenn er leer ist:

```
import "uml"

kind entity = uml:class {
  compartment attribute "columns" { keepEmpty false }
  compartment method "triggers"
}
```

Höchstens ein Abschnitt einer Art steht in der Ecke, die der Arten mitgezählt, auf denen sie aufbaut. Ein Abschnitt, der in der Grundlage in der Ecke steht, bleibt dort.

Diese Schreibweisen bekommen dort, wo die Art deklariert ist, eine Warnung oder einen Fehler:

| Geschrieben                                                          | Was geschieht                                 |
| -------------------------------------------------------------------- | --------------------------------------------- |
| Ein zweiter Abschnitt in der Ecke                                    | Ein Fehler                                    |
| Ein Titel oder `keepEmpty true` in der Ecke, geschrieben oder geerbt | Eine Warnung: Die Ecke zeigt nur die Zeilen   |
| `title "risks"`                                                      | Ein Fehler, der zeigt, wohin der Titel gehört |
| `keepEmpty` oder `placement` außerhalb des Blocks                    | Ein Fehler, der den Block zeigt               |
| Ein Abschnitt, der in einer Art zweimal steht                        | Eine Warnung, und der letzte gewinnt          |
| Ein Abschnitt der Grundlage, noch einmal ohne Option genannt         | Eine Warnung                                  |

## Die Zeilen schreiben

- Die Zeilen eines Abschnitts sind freier Text, den DiaDraw zeichnet, aber nicht auswertet.
- Auf eine solche Zeile kann keine andere Beziehung zeigen: Ein Teil oder ein verschachtelter Zustand, mit dem anderes verbunden ist, ist ein Kindelement.
- Angaben dürfen in eigenen Zeilen stehen, eingerückt unter dem Kopf der Deklaration, wie im ersten Beispiel.
- Die Zeilen jedes Abschnitts behalten die Reihenfolge, in der sie geschrieben sind, und die Reihenfolge der Abschnitte in der Zeichnung bestimmt die Art.

## Wie das Element gezeichnet wird

Ein Element wird als Kasten mit Abschnitten gezeichnet, wenn es in einem davon eine Zeile hat oder wenn seine Art einen auch leer zeichnet:

| Art                                                         | Zeigt immer                    |
| ----------------------------------------------------------- | ------------------------------ |
| `uml:class`, `uml:datatype`, `uml:signal`, `uml:stereotype` | ihren Abschnitt mit Attributen |
| `uml:enumeration`                                           | ihre Literale                  |
| `uml:object`                                                | seine Slots                    |

- Die Art eines Dokuments zeichnet einen auch leer mit [`keepEmpty true`](#titel-und-optionen-eines-abschnitts).
- Auch die [Notation](provided-and-required-interfaces.md#schnittstellen-als-listen) einer Ansicht kann Zeilen hinzufügen.
- Ein `uml:state` behält seine abgerundeten Ecken.
- Ein `uml:interface` mit Operationen ist ein Kasten, ohne sie ein Lollipop.

### Mit Kindern in der Ansicht

Stehen auch Kinder in der Ansicht, ist ein Element, das in einem Abschnitt eine Zeile hat, ein Rahmen mit eigenem Aussehen: sein Name, seine Abschnitte und darunter seine Kinder. Eine Klasse zeigt ihre Member über ihren verschachtelten Klassen, ein Zustand sein Verhalten über seinen Unterzuständen.

- Der Rahmen ist so breit wie seine längste Zeile und hat hinter seinen Kindern die Farbe `bodyFill`.
- Wie bei einem Kasten mit Abschnitten stehen seine Klassifikatoren über seinem Namen (`«Go»`).
- Er zeigt keinen Typ (`[Container]`) und kein Symbol seiner Art, außer dem einer `uml:component`.
- Ein Kind, das über den Abschnitten angeheftet ist, verdeckt sie. Sein `pin` zählt von der Ecke des Rahmens aus.
- Eine UML-Art mit einer eigenen Containerzeichnung (ein Paket, ein Knoten, ein Zustand) behält sie, mit ihren anderen Abschnitten unter dem Namen.
- Ein Abschnitt in der Ecke bleibt dort, über dem Namen. Der eines Pakets steht in der Ecke seines Körpers, unter dem Reiter.
- Eine Form ohne rechtwinklige Ecke, etwa die Ellipse einer `uml:collaboration`, hat diesen Abschnitt unter dem Namen.

Ein Element mit Kindern und ohne eigene Zeilen wird als Grenze gezeichnet, ohne seine leeren Abschnitte.

Sobald es Kinder hat, zeigt ein Element seine Abschnitte nicht, wenn es so gezeichnet wird:

- als `frame`, `swimlane`, `lifeline`, `looplimit` oder `table`;
- als `octagon` oder `folder`, den ihm eine andere als eine UML-Art gibt;
- mit eigenem Aussehen im Design `drawio`.

## Fehler

| Geschrieben                                                 | Was geschieht                                                                                                                                                    |
| ----------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Ein Wort, für das die Art des Elements keinen Abschnitt hat | Ein Fehler, der sagt, welche Abschnitte die Art hat oder welche Angabe gemeint war (`tech "Go"` an einem Container: Meintest du classifier?). Die Zeile entfällt |
| Eine Abschnittszeile an einer unbekannten Art               | Die Zeilen bleiben erhalten, nach der Warnung zur unbekannten Art                                                                                                |
| Das Wort eines Abschnitts an einer Linie zwischen Elementen | Ein Fehler: Eine Linie hat keine Abschnitte                                                                                                                      |
| `compartment` mit einem Namen aus der Tabelle unten         | Ein Fehler                                                                                                                                                       |

Titel und Optionen eines Abschnitts haben [eigene Warnungen und Fehler](#titel-und-optionen-eines-abschnitts).

Der Kern kennt die eingebauten Arten, die im Dokument deklarierten und die der eingebauten Bibliotheken. Eine Bibliothek auf der Festplatte prüfen die Apps und `diadraw check`, die die Zeilen ihrer Arten ebenfalls als Fehler melden.

### Namen, die ein Abschnitt nicht haben kann

Jedes dieser Wörter steht in einer eigenen Zeile für sich selbst, also kann keines einen Abschnitt benennen:

| Worttyp                              | Wörter                                                                                                                                                                                    |
| ------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Eine andere Angabe                   | `classifier`, `shape`, `tag`, `description`, `style`, `prop`, `multiplicity`, `on`, `in`, `source`, `target`                                                                              |
| Ein Fakt eines Endes                 | `navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`                                                                                                                           |
| Ein Wort, das eine Anweisung beginnt | `group`, `use`, `import`, `model`, `view`, `theme`, `kind`                                                                                                                                |
| Das eigene Wort des Artblocks        | `compartment`                                                                                                                                                                             |
| Ein Stilschlüssel für Elemente       | `fill`, …, die Schlüssel, die [Stilschlüssel für Elemente](element-style-keys.md) aufführt, sowie `abstract`, `interface`, `aspect`, `horizontal`, `whiteSpace`, `iconBackground`, `side` |

## Was die Importe und Exporte schreiben

| Import oder Export | Was er schreibt                                                                                                                                                                                                      |
| ------------------ | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| PlantUML-Import    | Die Member einer Klasse als `attribute`- und `method`-Zeilen, die eines Objekts als `slot`, die Werte einer Aufzählung als `literal`                                                                                 |
| PlantUML-Import    | Multiplizitäten als [Enden](relationship-ends.md) und Stereotype als Klassifikatoren                                                                                                                                 |
| draw.io-Import     | Die Zeilen eines Klassenkastens genauso. Ein Klassenkasten ist die gestapelte Liste von draw.io mit einem UML-Member, einer Trennlinie oder einer Überschrift «keyword»                                              |
| draw.io-Export     | Die Abschnittszeilen zurück als Zeilen des Kastens                                                                                                                                                                   |
| draw.io-Export     | Die Namen aus `provided` und `required` einer Komponente als Klassenkasten mit der Überschrift «component», jede Liste unter einer Zeile mit ihrer Überschrift. Der Import liest sie aus einem solchen Kasten zurück |

Member einer Art, die keine Abschnitte dafür hat, entfallen mit einer Meldung. Das betrifft `class Dev <<device>> { … }` oder eine Art, deren einzige Abschnitte eine Überschrift haben, wie die eines Anwendungsfalls.

Der draw.io-Export hat Grenzen:

- Eine Komponente, die andere Elemente enthält, wird ohne ihre Schnittstellenlisten exportiert, mit einer Meldung.
- Auch eine Komponente, die aus einer anderen draw.io-Form importiert wurde, wird zum Klassenkasten, sobald sie Schnittstellen aufführt. Von ihrem `drawio.style` behält der Export dann nur die Farben.
- Der Klassenkasten von draw.io hat zwei Teile, also lässt der Export die anderen Abschnitte einer Art weg: `parameter` einer Klasse, `attribute` einer Aufzählung, `behavior` eines Zustands.

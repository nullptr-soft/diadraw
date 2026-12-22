# Bereiche, Enden und `on`

Die Zeilen in den Bereichen eines Elements, was eine Linie über ihre Enden sagt und das Element, an das ein angeheftetes Ereignis angeheftet ist, sind Klauseln der Sprache: Der Editor prüft und vervollständigt sie und benennt mit um, was sie nennen:

| Klausel         | An        | Was sie sagt                                                                                               |
| --------------- | --------- | ---------------------------------------------------------------------------------------------------------- |
| `<Bereich> "…"` | Element   | eine Zeile des Bereichs, den dieses Wort nennt; wiederholbar                                               |
| `source …`      | Beziehung | ihr Quellende: eine Rolle und die Fakten des Endes (siehe [Die Enden einer Linie](#die-enden-einer-linie)) |
| `target …`      | Beziehung | ihr Zielende, ebenso                                                                                       |
| `on <Element>`  | Element   | das Element oder die Linie, an das dieses angeheftet ist, etwa die Aufgabe eines angehefteten Ereignisses  |
| `in <Gruppe> …` | beide     | die Gruppen, zu denen dieses gehört, ohne in ihnen gezeichnet zu werden                                    |

```
use "uml@^1"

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
  line = uml:class "OrderLine"
  order -[uml:associates]-> line
    source "order" multiplicity "1" composite qualifier "id: UUID"
    target "lines" multiplicity "1..*" navigable
}
```

## Bereiche

Eine Art erklärt die Bereiche (Compartments), die ihre Elemente zeichnen, in ihrer Reihenfolge, und das Wort, das jedem eine Zeile hinzufügt, ist der Name des Bereichs. Die Arten der Bibliothek `uml` erklären diese:

| Art               | Bereiche, in Zeichenreihenfolge                                                                                  |
| ----------------- | ---------------------------------------------------------------------------------------------------------------- |
| `uml:class`       | `parameter` (Vorlagenparameter, in einem gestrichelten Kasten in der oberen rechten Ecke), `attribute`, `method` |
| `uml:object`      | `slot`                                                                                                           |
| `uml:interface`   | `attribute`, `method`                                                                                            |
| `uml:datatype`    | `attribute`, `method`                                                                                            |
| `uml:enumeration` | `literal`, `attribute`, `method`                                                                                 |
| `uml:signal`      | `attribute`                                                                                                      |
| `uml:stereotype`  | `attribute`                                                                                                      |
| `uml:state`       | `behavior` (entry, do, exit und interne Übergänge)                                                               |
| `uml:usecase`     | `extension`, überschrieben mit „extension points“                                                                |

Eine Art des Dokuments erklärt ihre eigenen mit `compartment name` (siehe [eigene Arten](styles-and-themes.md#eigene-arten)), nach denen der Art, auf der sie aufbaut, und eine Art einer Bibliothek mit `compartments` in ihrem Manifest (siehe [libraries.md](../libraries.md#elementarten)):

```
kind requirement = process {
  compartment risk
  compartment verify
}

model {
  login = requirement "Log in" risk "high" verify "by test"
}
```

- Die Zeilen eines Bereichs sind freier Text, den DiaDraw zeichnet und nicht liest. Eine Zeile ist nichts, worauf eine Beziehung zeigen kann: Ein Teil oder ein verschachtelter Zustand, mit dem andere verbunden sind, ist ein Kindelement.
- Klauseln dürfen nach dem Kopf der Deklaration auf eigenen Zeilen stehen, wie oben. Die Zeilen jedes Bereichs behalten die Reihenfolge, in der sie geschrieben sind, und die Reihenfolge der Art ist die der Zeichnung.
- Ein Element erscheint als Kasten mit Bereichen, wenn es eine Zeile in einem hat oder seine Art einen auch leer zeichnet: Eine `uml:class`, ein `uml:datatype`, ein `uml:signal` und ein `uml:stereotype` zeigen immer ihren Attributbereich, eine `uml:enumeration` ihre Literale und ein `uml:object` seine Slots. Ein `uml:state` behält seine runden Ecken; eine `uml:interface` mit Operationen ist ein Kasten, ohne sie ein Lollipop.
- Ein Wort, für das die Art keinen Bereich hat, ist ein Fehler, der sagt, welche sie hat oder welche Klausel gemeint war (`tech "Go"` an einem Container: classifier?), und die Zeile entfällt. Der Kern kennt die eingebauten Arten, die im Dokument erklärten und die der eingebauten Bibliotheken; eine Bibliothek auf der Festplatte prüfen die Apps und `diadraw check`, die die Zeilen ihrer Arten ebenso als Fehler melden. Die Zeilen einer Art, die niemand kennt, bleiben erhalten, nach der Warnung zur unbekannten Art.
- Ein Bereich kann nicht nach einer anderen Klausel (`classifier`, `shape`, `tag`, `description`, `style`, `prop`, `multiplicity`, `on`, `source`, `target`) oder einem Fakt eines Endes (`navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`), nach einem Wort, das eine Anweisung beginnt (`group`, `use`, `model`, `view`, `theme`, `kind`), nach `compartment` oder nach einem Stilschlüssel für Elemente (`fill`, …, die unter [Freiformdiagramme](freeform.md) aufgeführten Schlüssel sowie `abstract`, `interface`, `aspect`, `horizontal`, `whiteSpace`, `iconBackground`, `side`) heißen, denn jedes liest sich auf einer eigenen Zeile als es selbst. Eine Art, die einen Bereich ihrer Basis erneut erklärt, erhält eine Warnung.
- Eine Linie hat keine Bereiche: das Wort eines Bereichs an einer Linie ist ein Fehler.

## `on`

- `on` nennt ein Element wie ein Linienende: vom innersten Bereich nach außen, vorher oder später deklariert, auf derselben Zeile wie `on`. Es sagt, wozu das Element gehört, nicht, wo es gezeichnet wird: Das tut eine Ansicht. Es kann nicht das Element selbst nennen, nicht, was es enthält, und kein Element, das seinerseits an ihm angeheftet ist. Wird das Element entfernt, geht mit, was an ihm angeheftet ist, und eine Umbenennung schreibt das `on` um. Die Zeilen der Bereiche und `on` gehören zu Elementen, `source` und `target` zu Linien; am jeweils anderen ist jedes ein Fehler.
- Der PlantUML-Import schreibt Klassenmitglieder als `attribute`- und `method`-Zeilen (die eines Objekts als `slot`, die Werte einer Aufzählung als `literal`), Multiplizitäten als Enden und Stereotypen als Klassifikatoren. Der draw.io-Import schreibt die Zeilen eines Klassenkastens (draw.io’s gestapelte Liste mit einem UML-Mitglied, einer Trennlinie oder einem «Schlüsselwort» im Kopf) ebenso, und sein Export schreibt sie als Zeilen zurück. Mitglieder einer Art ohne Bereiche (`class Dev <<device>> { … }`) werden mit einem Hinweis verworfen. Der Klassenkasten von draw.io hat zwei Abschnitte, daher lässt der Export die übrigen Bereiche einer Art weg (`parameter` einer Klasse, `attribute` einer Aufzählung, `behavior` eines Zustands). Der BPMN-Import schreibt das `attachedToRef` eines angehefteten Ereignisses als `on`, und der BPMN-Export schreibt `on` als `attachedToRef` zurück.
- `in` beschreibt [Zugehörigkeit zu Gruppen: `in`](ports-and-groups.md#zugehörigkeit-zu-gruppen-in).
- Die Eigenschaftsschlüssel, die sie ersetzen (`uml.attributes`, `uml.methods`, `uml.sourceMultiplicity`, `uml.targetMultiplicity`, `bpmn.attachedTo` und `bpmn.attachedToRef`), sind Fehler, die die zu schreibende Klausel zeigen.
- Ebenso die BPMN-Schlüssel, die die Arten und Fakten der Bibliothek bpmn ersetzen (`bpmn.type`, `bpmn.loop`, `bpmn.loopType`, `bpmn.eventDefinitions`, `bpmn.parallelMultiple`, `bpmn.isInterrupting`, `bpmn.cancelActivity`, `bpmn.isForCompensation`, `bpmn.triggeredByEvent`, `bpmn.instantiate`, `bpmn.eventGatewayType`, `bpmn.isCollection`, `bpmn.initiatingParticipantRef`, `bpmn.default` sowie an einer Linie `bpmn.isDefault`, `bpmn.condition`, `bpmn.associationDirection`); jeder Fehler zeigt, was zu schreiben ist (`loop parallel`, `trigger timer`, `default true`, `condition "approved"`). Das `bpmn.condition` eines bedingten Ereignisses bleibt eine Eigenschaft: Es ist das, was der Auslöser des Ereignisses benennt. An einer Art der Bibliothek bpmn, die keinen solchen Fakt hat, sagt der Fehler, den Schlüssel zu entfernen, außer bei `bpmn.triggeredByEvent "true"` eines Ad-hoc-Teilprozesses oder einer Transaktion, einem BPMN-Attribut, das kein Fakt hält: Es wird als `prop "bpmn.attr.triggeredByEvent"` behalten, wie es der BPMN-Import tut. Ein behaltenes `bpmn.attr.<name>` ist derselbe Fehler, wo ein Fakt der Art dieses Attribut an ihrem BPMN-Typ sagt (`isInterrupting` eines Startereignisses, `default` eines Gateways, `associationDirection` einer Assoziation), damit ein Fakt nur eine Schreibweise hat, und ein Fehler, wo der Export das Attribut selbst schreibt: aus der Eigenschaft, die der Fehler zeigt (`id` an jedem Element, `processRef` eines Pools, `calledElement` einer Aufrufaktivität, `dataObjectRef` einer Datenobjektreferenz, `messageRef` eines Nachrichtenflusses, außer sein Fakt `message` sagt es), oder aus dem Element selbst (`name`, den der Fehler als Namen oder als Beschriftung der Linie zeigt, `sourceRef` und `targetRef` einer Linie, `categoryValueRef` einer Gruppe, auch als `prop "bpmn.<name>"`). Ein `prop "bpmn.messageRef"` eines Nachrichtenflusses neben seinem Fakt `message` ist ebenfalls ein Fehler. Ein Attribut des BPMN-Schemas (`implementation`, `messageRef`, `startQuantity`…), das der Export aus `prop "bpmn.<name>"` zurückschreibt, hat nur diese Schreibweise, wie der Import sie schreibt (`prop "bpmn.messageRef"` einer Sendeaufgabe), und sein `bpmn.attr.<name>` ist ein Fehler, der sie zeigt. Das Attribut eines Herstellers, eines, dessen Schlüssel ersetzt ist, und eines, das der Export für etwas anderes liest (`messageRef` eines Ereignisses, das seiner Nachrichtendefinition; `isExecutable`, das des Prozesses eines Pools), bleiben `bpmn.attr.<name>`, wie der Import sie behält. Eine Datenassoziation hat in BPMN keinen Namen, daher wird ihre Beschriftung nicht geschrieben. Diese Regeln gelten auch für Elemente von Arten, die aus keiner Bibliothek stammen, nach dem BPMN-Typ, den der Export ihnen gibt (eine `group` und eine darauf deklarierte Art sind eine Gruppe), ohne die Faktenregeln. Der Typ einer einfachen Linie ergibt sich beim Export aus ihren Enden, daher wird ihr `name` in beiden Schreibweisen nur entfernt. Das unpräfixierte `prop "bpmn.isExecutable"` außerhalb eines Pools und das `prop "bpmn.messageRef"` eines Ereignisses ohne Nachrichtenauslöser sind Fehler, die die behaltene Schreibweise zeigen (ein Nachrichtenauslöser ist `trigger message` oder ein `trigger multiple` bzw. `parallelmultiple`, dessen `bpmn.triggers` message oder nichts nennt), oder `trigger message` für ein Ereignis einer bpmn-Art, das keinen Auslöser schreibt.

## Linien an Linien

Eine Linie mit Namen lässt sich nennen, wo ein Element genannt wird: im `on` eines Elements und als Ende einer anderen Linie. Eine UML-Assoziationsklasse und eine Notiz zu einer Linie sitzen `on` ihr, und eine Abhängigkeit kann an ihr enden:

```
use "uml@^1"

model {
  student = uml:class "Student"
  course = uml:class "Course"
  enrol = student -[uml:associates]-> course "enrols in"
  enrolment = uml:class "Enrolment" on enrol
    attribute "grade: Grade"
  rule = note "Closes at week 3" on enrol
  audit = uml:class "Audit"
  audit -[uml:depends]-> enrol
}
```

- Nur eine mit Namen deklarierte Linie (`enrol = …`) lässt sich nennen, und nur mit diesem Namen: Eine im Block eines Elements deklarierte Linie heißt trotzdem `enrol`, nicht nach dem Pfad des Blocks. Eine Linie ohne Namen hat keinen, der sich schreiben ließe; gib ihr zuerst einen. Der Name eines Elements geht dem gleichnamigen einer Linie vor. Die Linie darf vor oder nach dem deklariert sein, was sie nennt.
- Was `on` einer Linie sitzt, wird mit einer gestrichelten Verbindung von seinem Rand zur Mitte der Linie gezeichnet, wie UML eine Assoziationsklasse und den Anker einer Notiz zeichnet. Eine Linie, die an einer Linie endet, wird als eigene Linie mit ihrer Pfeilspitze zu deren Mitte gezogen. Eine Notiz zu einer Linie wird also `on` ihr geschrieben.
- Eine Linie kann nicht an sich selbst enden und nicht an einer Linie, die ihrerseits an ihr endet.
- Eine Ansicht zeichnet die Verbindung oder die Linie an der Linie, wenn sie die Linie und das andere Ende zeigt.
- Wird eine Linie entfernt, gehen die Linien mit, die an ihr enden, wie beim Entfernen eines Elements die Linien, die es berühren. Ein Element an ihr bleibt und hängt an nichts mehr. Ein Element `on` einem Element (ein angeheftetes Ereignis) gehört zu ihm und geht mit, aber eine Klasse oder Notiz an einer Linie hat eigene Mitglieder und eigenen Text, die das Entfernen einer Linie nicht mitnehmen soll. Eine Umbenennung schreibt um, was die Linie nennt, und eine Linie, die etwas nennt, behält einen Namen.
- Der draw.io-Import liest die erste gestrichelte, pfeillose, unbeschriftete Kante von einer Form zu einer Kante als `on` und jede andere Kante, deren Ende eine Kante ist, als Linie an dieser Linie. Der Export schreibt beides als Kanten zurück.

## Die Enden einer Linie

`source` und `target` sagen, was eine Linie über jedes ihrer Enden sagt, so wie UML es über die Enden einer Assoziation sagt. Auf das Schlüsselwort folgt eine optionale Rolle, dann die Fakten des Endes in beliebiger Reihenfolge, alle auf der Zeile des Schlüsselworts:

| Fakt               | Sagt                                                                     | Gezeichnet                                                    |
| ------------------ | ------------------------------------------------------------------------ | ------------------------------------------------------------- |
| `"Rolle"`          | die Rolle, die das Element am Ende spielt, direkt nach dem Schlüsselwort | neben dem Ende                                                |
| `multiplicity "…"` | wie viele es am Ende gibt: `1`, `0..1`, `1..*`                           | neben dem Ende, gegenüber; ein Krähenfuß auf einer `er`-Linie |
| `navigable`        | das andere Ende erreicht dieses                                          | eine offene Pfeilspitze                                       |
| `not navigable`    | es erreicht es nicht                                                     | ein Kreuz                                                     |
| `composite`        | das Element am Ende ist das Ganze und besitzt die Teile am anderen Ende  | eine gefüllte Raute                                           |
| `shared`           | das Element am Ende hält das andere, das für sich lebt                   | eine leere Raute                                              |
| `owned`            | das Ende gehört dem Element am anderen Ende                              | ein Punkt                                                     |
| `qualifier "…"`    | ein Schlüssel, der das Element am anderen Ende auswählt; wiederholbar    | ein Kasten am Element des Endes                               |

- `composite` und `shared` stehen am Ende des Ganzen, wo die Raute gezeichnet wird, und ein Qualifier an dem Ende, an dessen Element sein Kasten gezeichnet wird. Der Text sagt, was der Leser sieht; ein Import oder Export für ein UML-Werkzeug, dessen Metamodell die Aggregation am anderen Ende führt, übersetzt.
- Die Raute, Pfeilspitze oder das Kreuz eines Endes gehört zum Aussehen der Linie, wie die Zeichnung ihrer Art: Sie liegt über dem Aussehen der Art und dem Theme und unter den Stilblöcken, die die Linie nennen, sodass `style pay { startArrow none }` sie weiterhin entfernt. Ein Ende, das nichts über Navigierbarkeit oder Aggregation sagt, behält die Pfeilspitze aus dem Aussehen der Linie.
- Ein Ende wird einmal geschrieben, mit all seinen Fakten. Ein doppelt genannter Fakt ist eine Warnung, ebenso ein Ende, das nichts sagt, oder ein leerer Text (`multiplicity ""`); `composite` mit `shared` oder `navigable` mit `not navigable` ist ein Fehler. Jeweils gilt das Letzte.
- Ein abgebrochener Fakt (`multiplicity` ohne Text, `not` ohne `navigable`), ein falsch geschriebener, eine Rolle nach den Fakten oder ein Fakt ohne sein Ende (`a -> b composite`) ist ein Fehler, der zeigt, was zu schreiben ist.
- `navigable` hat zwei Schreibweisen, weil ein Ende drei Zustände hat: Es sagt nichts (das Aussehen der Linie entscheidet), es ist navigierbar (eine Pfeilspitze) oder nicht (ein Kreuz). `not navigable` ist UMLs eigenes Wort für den dritten, und `not` nimmt nichts anderes.
- Die Fakten enden mit der Zeile des Schlüsselworts, sodass die nächste Zeile immer eine eigene Klausel oder Anweisung beginnt. `source` und `target` sind anderswo Namen: Auf einer eigenen Zeile, gefolgt von `=`, `.` oder einem Pfeil, beginnen sie eine Deklaration oder eine Linie (`source = queue "In"`, `target -> db`).
- `uml:associates` aus der Bibliothek uml ist eine Assoziation, als einfache Linie gezeichnet. `uml:composes` und `uml:aggregates` sind Assoziationen, deren Quellende auf `composite` bzw. `shared` voreingestellt ist: `a -[uml:composes]-> b` sagt dasselbe wie `a -[uml:associates]-> b source composite`. Die eigenen Fakten einer Linie gehen denen ihrer Art vor, mit einer Warnung, wenn einer der Art einer eingebauten Bibliothek widerspricht (`-[uml:composes]-> … source shared`), und eine Bibliothek gibt die voreingestellten Enden ihrer Arten im `ends` ihres Manifests an (siehe [Bibliotheken](../libraries.md#the-manifest)).
- `<->` zeichnet an jedem Ende eine Pfeilspitze und sagt nichts über die Enden; an einer Assoziation sagt `navigable`, welches Ende das andere erreicht.
- `print` schreibt jedes Ende, das etwas sagt, auf eine eigene Zeile unter den Kopf der Linie, seine Fakten in der Reihenfolge der Tabelle.
- Das alte `multiplicity "src" "tgt"` an einer Linie ist ein Fehler, der die zu schreibenden Enden zeigt (`source multiplicity "1" target multiplicity "*"`); seine Werte werden weiter gelesen, sodass die Zeichnung bleibt, bis die Datei korrigiert ist. Ein im Inspektor geändertes Ende schreibt beide Enden an seine Stelle.
- Der draw.io-Import liest eine Linie als `uml:associates` mit Enden, wenn sie eine Raute oder ein Kreuz an einem Ende hat, oder eine Multiplizität in einer Beschriftung an einem ihrer Enden und keine Pfeilspitze außer einer offenen (nummerierte Schritte an den Pfeilen eines Flussdiagramms bleiben Beschriftungen). Eine gefüllte Raute ist `composite`, eine leere `shared`, ein Kreuz `not navigable`, eine offene Pfeilspitze `navigable`, und eine Beschriftung am Ende, auch die eigene der Linie, wie draw.ios UML-Vorlagen sie setzen, ist seine Multiplizität oder sonst seine Rolle. Die Pfeilspitzen, die die Enden lesen, sagen dann die Enden, sodass der eigene Stil der Linie nur die behält, die kein Ende liest (etwa eine klassische, ausgeschrieben, wo draw.io sie standardmäßig zeichnet). Sagt ein Ende später seine Navigierbarkeit oder Aggregation, wo dieser Stil noch eine andere Pfeilspitze oder Füllung setzt, gibt es eine Warnung, denn der eigene Stil der Linie gewinnt. Der draw.io-Export schreibt die Enden als Pfeilspitzen, über den draw.io-Stil einer importierten Linie, und als Beschriftungen an den Enden zurück.
- Der PlantUML-Import liest die Assoziationen eines Klassendiagramms ebenso: `*--`, `o--`, `x--` sowie `-->` und `--` zwischen Klassenkästen (Klassen, Objekten, Datentypen, Aufzählungen, Signalen und Stereotypen) oder mit einer Multiplizität sind `uml:associates` mit Enden.
- Auf einer Seite mit der Entity-Relation-Palette von draw.io liest der Import stattdessen Krähenfüße (`ERmandOne`, `ERone`, `ERzeroToOne`, `ERoneToMany`, `ERzeroToMany`, `ERmany`) und Chens Beschriftungen an den Enden (`1`, `N`, `M`, `(1,1)`) als Multiplizitäten von `er:relates`- und `er:participates`-Linien (siehe [Bibliotheken](../libraries.md#eingebaute-bibliotheken)); der Export schreibt keine Beschriftung für eine Multiplizität, die ihr Krähenfuß bereits zeichnet, und zeichnet den Krähenfuß eines seither bearbeiteten Endes neu.

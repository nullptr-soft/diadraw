# Die DSL von DiaDraw

Eine Grammatik für alle Diagrammtypen: Ein `model`-Block im Stil von Structurizr definiert die Elemente einmalig; `view`-Blöcke wählen sie aus, ordnen sie an und geben Bedingungen für ihre Platzierung vor. Dateien haben die Endung `.draw` und sind die maßgebliche Quelle. So lassen sich Änderungen an Diagrammen in Git leicht vergleichen und begutachten.

Die Grammatik ist in [`diadraw.grammar`](diadraw.grammar) in Lezer-Notation als Referenz festgehalten; sie wird nicht kompiliert. Der Parser des Kerns (`src/dsl/src/syntax.cpp`) ist ein handgeschriebener, fehlertoleranter Parser mit rekursivem Abstieg. Er erzeugt den von der Grammatik beschriebenen Baum mit denselben Knotennamen. `parse(source)` (`src/dsl/src/lower.cpp`) übersetzt den Syntaxbaum in Modelloperationen und liefert das Modell, Diagnosen mit Zeile und Spalte sowie eine Zuordnung zu den Quelltextstellen. `print(model)` schreibt kanonischen Text. Bei jeder Datei des Korpus ergibt die Ausgabe mit anschließendem erneuten Parsen dasselbe Modell.

Dies ist die Referenz. Wozu die Funktionen dienen und wann du sie einsetzt, erklärt das [Benutzerhandbuch](guide/README.md). Die Prinzipien, nach denen die Sprache entworfen ist, stehen in [dsl-principles.md](dsl-principles.md) (Englisch).

## Beispiel

```
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db  = database "Orders DB" classifier "Postgres"
  }
  customer -> shop.web "places order"
  shop.web -> shop.db "writes"
}

view checkout of shop {
  include *
  layout layered direction right
  pin shop.db below shop.web    // written by a canvas drag
}
```

`->` zeichnet eine einfache Linie, `<->` eine mit Pfeilspitzen an beiden Enden. Eine Beziehung kann außerdem sagen, welcher Art sie ist, und die Art bringt ihre Zeichnung mit: `->>` ist ein **asynchroner** Fluss (kurz für `-[async]->`, gestrichelt gezeichnet), `book -[uml:inherits]-> item` eine Vererbung mit dem hohlen Dreieck der uml-Bibliothek (siehe [Beziehungsarten](#beziehungsarten)). Im Modell ist `-->` ein Fehler, der `->>` und `->` nennt; in einem Szenario ist `-->` eine Antwort (siehe [Szenarien](#szenarien)).

Die Begriffe dieser Referenz:

- Ein **Element** ist ein Ding im Modell (`web = container …`); die Zeichenfläche zeigt es als **Kasten**.
- Eine **Beziehung** verbindet zwei Elemente (`web -> db`); die Zeichenfläche zeigt sie als **Linie**.
- Der **Name** eines Elements ist der Bezeichner vor `=` (`web`), seine **Beschriftung** der Text in Anführungszeichen nach der Art (`"Web app"`), den die Zeichenfläche zeigt. Ohne Beschriftung wird der Name gezeigt, bei einer Bibliotheksart, die ihre eigene Beschriftung zeichnet ([`kindLabel`](libraries.md#elementarten)), die Beschriftung der Art. Seine **ID** ist der Punktpfad der Namen (`shop.web`), im Inspektor als Id. Modell und JSON speichern die Beschriftung im Feld `name`.
- Die **Beschriftung** einer Beziehung ist ihr Text in Anführungszeichen (`"writes"`), ihr **Name** der optionale Bezeichner vor `=` (`writes = web -> db`), der zu ihrer ID wird.
- Ein **Klassifikator** (`classifier "…"`, beliebig oft) ist eine kurze Zeile neben der Beschriftung eines Elements: was es ist (`entity`) oder womit es gebaut ist (`Postgres`). Das ist nicht der Klassifikator der UML, der den Elementtyp selbst meint (eine Klasse, eine Schnittstelle); hier ist es die Zeile, die UML Stereotyp und C4 Technologie nennt. Die Zeichnung der Art zeigt sie: Klasse und Objekt setzen `«entity, Java»` über den Namen, jede andere Art `[React, TypeScript]` darunter, eine Begrenzung `Shop [Kubernetes]` daneben und eine Beziehung `[HTTPS]` unter ihre Beschriftung oder, wenn sie keine hat, an ihre Stelle. Die C4-Arten (`person`, `system`, `container`, `component`, `database`, `queue` und die der [c4-Bibliothek](libraries.md#eingebaute-bibliotheken)) schreiben, wie C4, zuerst ihren Typ: `[Container: React, TypeScript]`, `Shop [Software System: Kubernetes]` und ohne Klassifikator `[Software System]`. Eine Bibliotheksart kann ihre Beschriftung ebenso voranstellen (`kindLabel`): `gcp:cloudsql "Orders" classifier "PostgreSQL 15"` zeigt `[Cloud SQL: PostgreSQL 15]`. Jede UML-Art setzt ihn in spitze Anführungszeichen, nach dem eigenen Schlüsselwort der Art, wenn sie eines hat: `uml:device "Phone" classifier "iOS"` zeigt `«device, iOS»` über dem Namen, und `a -[uml:merges]-> b classifier "deep"` ist ein gestrichelter Pfeil mit `«merge, deep»`. Ein Schlüsselwort, für das UML eine eigene Art hat, wird als diese Art geschrieben, nicht als Klassifikator: `uml:enumeration` statt `uml:class … classifier "enumeration"` und `-[uml:includes]->` statt `-[uml:depends]-> … classifier "include"`. Ein Klassifikator, der das Schlüsselwort irgendeiner UML-Art ist, in beliebiger Schreibung, erzeugt eine Warnung, die die zu schreibende Art nennt (`uml:node … classifier "device"` ist ein `uml:device`), und einer, der das Schlüsselwort seiner eigenen Art wiederholt (`uml:device … classifier "device"`), eine Warnung, dass die Art es schon zeichnet. Eine auf einer UML-Art deklarierte Art wird wie diese geprüft.

## Freiformdiagramme

Bei von Hand gezeichneten oder aus draw.io importierten Diagrammen steht die Geometrie im Text, und das Aussehen jedes Objekts ist ein `style`-Block, der es benennt:

```
style a { fill "#dae8fc" stroke "#6c8ebf" rounded true }
style b { shape rhombus }
style check { endArrow open dashed true edgeStyle orthogonalEdgeStyle }

model {
  a = process "Billing" prop "owner" "Ann"
  b = decision "Paid?"
  check = a -> b "check"
}

view page1 {
  include *
  layout fixed
  pin a at 40, 40 size 120, 60
  pin b at 240, 30 size 100, 80
  route check via 200, 70 200, 70 from 1, 0.5 to 0, 0.5
}
```

- Das Aussehen gehört in einen Stilblock, nie an die Deklaration: `shape …` oder `style "…"` an einem Element oder einer Linie ist ein Fehler, der den zu schreibenden Block zeigt, gebildet aus den Teilen `key=value` oder `key: value` der Zeichenkette (`fillColor` von draw.io als `fill`; Schlüssel, die DiaDraw nicht zeichnet, fallen weg). Ein Block benennt ein Element über seine ID (`style shop.db { shape cylinder }`) und eine Linie über ihren Namen; eine Linie braucht also einen Namen (`check = a -> b`), bevor sie ein eigenes Aussehen haben kann. Umbenennen oder Löschen nimmt den Block mit. Einzige Ausnahme sind aus draw.io importierte Diagramme: Ihre Objekte tragen `prop "drawio.id" "…"`, und der Import schreibt jedes Aussehen einmal als Block für einen Tag, benannt nach Farbe und Form (`style tag "blue ellipse" { … }`), und versieht die Objekte mit diesem Tag; für ein importiertes Objekt sind diese Blöcke, seine Art-und-Tag-Blöcke und die Blöcke, die es nennen, sein eigener draw.io-Stil. Nur was allein zum Objekt gehört, bleibt in `style "…"` an der Deklaration. Ein Tag-Block, den kein Objekt hat, ist eine Warnung. Früher importierte Dateien behalten ihre Inline-Strings; ein erneuter Import schreibt die Blöcke. Ein Import schreibt seine Stilblöcke zuletzt, nach dem Modell und seinen Ansichten, damit das Diagramm vorn steht. „Dokument formatieren“ lässt sie dort; ein Neuschreiben der ganzen Datei in kanonischer Reihenfolge (`diadraw format` oder eine Änderung auf der Zeichenfläche, die die Datei neu formatiert) stellt sie wieder an den Anfang. Ein Import ohne draw.io-Eigenschaften (`--drawio-properties drop` oder „Import Without draw.io Properties“ in den Apps) lässt `drawio.style` und die anderen `drawio.*`-Eigenschaften weg und behält nur `drawio.id`: Das Objekt sieht weiter aus wie in draw.io, aber der Export schreibt einen Stil, der aus seinem Aussehen gebildet ist.
- Die Schlüssel eines Blocks legen das Aussehen fest (`key value` im Block, `k=v;k=v` im `style "…"` eines importierten Objekts). Elementschlüssel: `fill`, `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded`, `double` (doppelte Umrandung), `opacity` (0–100), `fontColor`, `fontSize`, `fontStyle` (fett 1, kursiv 2, unterstrichen 4), `align`, `verticalAlign`, `labelPosition`, `verticalLabelPosition`. Beziehungsschlüssel: `stroke`, `strokeWidth`, `dashed`, `dashPattern` (mit `dashed=1`: `1 3` gepunktet, `8 3 1 3` Strich-Punkt, …), `double` (zwei Linien), `curved`, `rounded` (abgerundete Ecken), `edgeStyle`, `startArrow`, `endArrow`, `startFill`, `endFill`. Die Enden verwenden die Namen von draw.io: `classic`, `block`, `open`, `async`, `openAsync`, `doubleBlock`, `diamond`, `oval`, `box`, `circlePlus`, `halfCircle`, `baseDash`, `dash`, `cross`, `none` sowie die Krähenfußenden `ERone`, `ERmandOne`, `ERzeroToOne`, `ERmany`, `ERoneToMany`, `ERzeroToMany`. `startFill=0`/`endFill=0` lässt eine Form ungefüllt. Ein draw.io-Import mit eigenem Stil wird wie in draw.io gezeichnet (standardmäßig weiße Füllung, schwarze Kontur), ein solcher Container als eigene Form statt als gestrichelte Begrenzung. `true` und `false` werden wie in einem Stilblock als `1` und `0` gelesen (`dashed=true`). Unbekannte Schlüssel bleiben erhalten, sodass Stile aus draw.io unverändert durchgereicht werden. Ein Schlüssel, der sich nur um ein oder zwei Buchstaben von einem bekannten unterscheidet (`fontcolor`, `colour`), erzeugt eine Warnung, ebenso ein Wort, wo ein Schlüssel eine Zahl erwartet (`fontStyle=bold`, `dashed=yes`).
- `prop "key" "value"` speichert eine beliebige Eigenschaft (wiederholbar). Zeilen in Bereichen und die Enden einer Linie sind eigene Klauseln (siehe [Bereiche, Enden und `on`](#bereiche-enden-und-on)).
- `shape` akzeptiert eine Grundform: `rect rounded ellipse circle rhombus triangle hexagon octagon cylinder
parallelogram trapezoid document cloud actor person note card step arrow process stadium cube
swimlane folder queue interface text image invisible bar frame module lifeline port delay display
stored internal tape drum documents papertape manualinput manual merge extract collate sort
offline parallel bracket cardfile looplimit table row category arc`. `bar` ist ein gefüllter Balken, eine Gabelung oder Vereinigung in Aktivitätsdiagrammen. `category` (der Kreis einer Kategoriemenge) und `arc` (Barkers exklusiver Bogen) werden aus den Linien gezeichnet, die `in` ihnen sind (siehe [Kategoriemengen und exklusive Bögen](#kategoriemengen-und-exklusive-bögen)). `table` zeichnet seinen Namen in einer Kopfzeile und seine Kinder als Zeilen darunter, `row` ist eine solche Zeile (eine ER-Entität und ihre Attribute). `delay` bis `cardfile` sind die Flussdiagramm-Umrisse, die die Arten der flowchart-Bibliothek zeichnen, jeder benannt wie die Art, die ihn zeichnet (`tape` ist die Bandspule von `fc:tape`, `papertape` der Streifen von `fc:papertape`), außer `bracket`, der Klammer, die `fc:comment` neben seinen Text zeichnet. `merge` ist das Dreieck von `fc:merge`; der UML-Zusammenführungsknoten (`uml:merge`) ist eine Raute, `rhombus`. `looplimit` ist die Schleifenbegrenzung eines Flussdiagramms, ein Kasten mit abgeschnittenen oberen Ecken; mit Kindelementen wird er als Schleife um sie gezeichnet, die Anfangsbegrenzung darüber und die Endbegrenzung, mit abgeschnittenen unteren Ecken, darunter, mit einer Flusslinie von der Anfangsbegrenzung zu jedem Kindelement, das keine Linie in der Schleife erreicht, und von jedem Kindelement, das keine Linie in der Schleife verlässt, zur Endbegrenzung. Linien in die Schleife enden an ihrer Anfangsbegrenzung, Linien aus ihr beginnen an ihrer Endbegrenzung. Eine Linie zwischen einer `fc:loop` und einem Schritt in ihr ist eine Warnung, da dieser Fluss schon gezeichnet ist.
- `layout fixed` übernimmt jedes `pin … at X, Y size W, H` exakt (nicht fixierte Knoten reihen sich darunter auf; der Name eines Containers weicht einem darüber fixierten Kind aus, entlang seiner Kopfzeile oder unter seine Kinder). `route a -> b via X, Y … from EX, EY to NX, NY` legt die Knickpunkte einer Kante fest sowie Austritts- und Eintrittspunkt an Quelle und Ziel (relativ zum Kasten, 0–1). Eine rechtwinklige Linie, deren `from` oder `to` auf einer Seite eines ungedrehten Kastens liegt, trifft diese Seite senkrecht: Würde ihr letzter Knick sie an der Seite entlang hineinführen, knickt sie zuerst 20 Pixel vor der Seite ab. Eine importierte draw.io-Linie (`prop "drawio.id"`) ohne `via`, deren `to` auf der ihrer Quelle zugewandten Seite liegt, knickt stattdessen auf halbem Weg zwischen den beiden Kästen ab, wie draw.io es tut. Die Linie wird so angegeben, wie andere Hinweise Elemente angeben: über ihre Enden, aufgelöst im Geltungsbereich der Ansicht (`route a -> b #2` ist die zweite Linie von `a` nach `b` in Deklarationsreihenfolge, wobei eine `<->`-Linie in beide Richtungen zählt), oder über den Namen der Beziehung (`route pay`); `print` und Änderungen auf der Zeichenfläche schreiben den Namen, wenn die Linie einen hat, sonst ihre Enden. Die ID in Anführungszeichen (`route "a->b#2"`) war die frühere Schreibweise und ist ein Fehler, der die zu schreibende Route zeigt. Ohne `from`/`to` verlässt die Kante die Quelle in Richtung ihres ersten Knickpunkts. Verschiebst oder skalierst du einen Knoten auf der Zeichenfläche einer festen Ansicht, wird sein `pin … at … size` angepasst; beim Ziehen von Knickpunkten wird seine `route` angepasst (siehe [Von Hand in festen Ansichten zeichnen](guide/fixed-views.md)).

## Stile und Designs

`theme` wählt die Farben des Dokuments. `style`-Blöcke geben allen Elementen einer Art, allen Objekten mit einem Tag oder allen Beziehungen ein gemeinsames Aussehen:

```
theme dark

style container {
  fill "#438dd5"
  stroke "#3c7fc0"
}
style tag "external" { fill "#999999" dashed true }
style relationship async { endArrow open }   // every asynchronous flow

model { … }

view checkout of shop {
  include *
  theme default        // this view only
}
```

- Designs: `default`, `dark` (dunkler Hintergrund) und `mono` (Schwarz auf Weiß mit grauen Füllungen für den Druck), die hellen `ocean`, `forest`, `sunset`, `lavender`, `sand`, `graphite`, `pastel`, `vivid`, `contrast` (Schwarz auf Weiß mit größerer Schrift, für Barrierefreiheit) und die dunklen `blueprint`, `midnight`, `aurora`, `ember` und `terminal`. Das `theme` einer Ansicht hat Vorrang vor dem des Dokuments. Bei unbekanntem Namen erscheint eine Warnung und die Ansicht wird mit `default` gezeichnet. Ohne `theme`-Anweisung verwendet jede Ansicht wie bisher `default`.
- Selektoren: `*` (alle Elemente), eine Art (`container`), die ID eines Elements (`shop.db`), `tag "…"`, Art oder Element und Tag (`container tag "legacy"`), `relationship`, eine Beziehungsart danach (`relationship async`, `relationship uml:inherits`) sowie `relationship` oder eine Beziehungsart mit Tag (`relationship async tag "legacy"`). Im Selektor sind `relationship` und `tag` Schlüsselwörter. Keine Art, kein Element, keine Linie, kein Szenario und kein Bibliotheksalias darf deshalb einen dieser Namen tragen, und `include` und `exclude` lesen `tag` ebenso. Ein Wort bedeutet eine Sache, denn der Name einer Art ist keine ID (siehe [Semantik](#semantik)): Der Name einer Art wählt diese Art und jede Art, die auf ihr aufbaut (`style container` erreicht `kind store = container`, `style bpmn:task` die Benutzeraufgaben), und jeder andere Name wählt das eine Element, die eine Linie oder das eine Szenario mit diesem Namen. Wird das Element umbenannt, ändert sich der Selektor mit. Eine Umbenennung, die sich nicht rückgängig machen ließe, wird abgelehnt: auf den Namen eines Blocks, den kein Element als Art verwendet, oder auf eine verwendete Art, während ein Block das Element nennt. `include` und `exclude` einer Ansicht akzeptieren dieselben Elementselektoren (siehe [Ansichten und Selektoren](#ansichten-und-selektoren)). Eine Art, die weder eingebaut ist noch aus einer verwendeten Bibliothek stammt und an keinem Element vorkommt, erzeugt eine Warnung, da der Block auf nichts wirkt.
- Jede Blockzeile hat die Form `key value`. Die Schlüssel entsprechen denen des Inline-Stils `style "…"` (siehe oben; unbekannte Schlüssel bleiben erhalten). Ein Wert ist eine Zeichenkette, eine Zahl, ein Wort oder ein punktgetrennter Name. `true` und `false` werden wie bei draw.io als `1` und `0` gespeichert.
- `shape` in einem Elementblock gibt die Umrissform wie eine `shape`-Klausel an: eine Grundform oder `alias:shape` (`style container { shape cylinder }`). Das eigene `shape` des Elements hat Vorrang, die Form seiner Art nicht. In einem `relationship`-Block wird es mit einer Warnung ignoriert.
- Rangfolge, beginnend mit der niedrigsten Priorität: Design, Aussehen einer deklarierten Art, `*`-Blöcke, Art-Blöcke, Tag-Blöcke, kombinierte Art-und-Tag-Blöcke, Blöcke, die das Element nennen, und solche mit zusätzlichem Tag (innerhalb einer Stufe gewinnt der spätere Block), schließlich das eigene `style "…"` eines draw.io-Imports. Für ein aus draw.io importiertes Objekt sind die Stufen ab den Tag-Blöcken sein eigener draw.io-Stil. Die `notation` einer Ansicht ändert in dieser Ansicht das Aussehen einer Bibliotheksart auf der Stufe des Aussehens einer Art: über dem Design, unter jedem Stilblock. Eine `c4:instance`, die als ein anderes Element gezeichnet wird, wird wie dieses Element gestaltet und dann ab der Stufe der Art von ihren eigenen Blöcken (zuerst eine an ihr deklarierte Art, also über den `*`-Blöcken). Für eine Beziehung: Design, `relationship`-Blöcke, die Zeichnung ihrer Art, in der Notation der Ansicht, wenn sie eine hat (ein Block für alle Linien lässt das Dreieck einer Vererbung also stehen), Art-Blöcke, Tag-Blöcke, Art-und-Tag-Blöcke, Blöcke, die die Linie nennen, dann das eigene `style "…"` eines draw.io-Imports.
- Ein `style`-Block ändert nur das, was er setzt: Das Element behält die übrigen Designfarben und seine fette Beschriftung. Der eigene Stil eines importierten Objekts (seine Tag-Blöcke, Art-und-Tag-Blöcke, die Blöcke, die es nennen, und sein `style "…"`) verwendet für ausgelassene Angaben weiterhin das Aussehen von draw.io (weiße Füllung, schwarze Kontur). Blöcke für eine Art mit Kindelementen gestalten deren Begrenzung (`fill`, `stroke`, `strokeWidth`, `dashed`, `rounded`, `fontColor`); die Ecken eines Rahmens sind abgerundet, außer `rounded` ist `false`, oder die Art zeichnet ein Symbol in die Ecke und `rounded` ist nicht gesetzt.
- `style` und `theme` sind Anweisungen der obersten Ebene; `theme` darf auch in einer Ansicht stehen. In `model { … }` bleiben sie gewöhnliche Namen. `style "…"` an einem aus draw.io importierten Objekt ist sein eigener Stil.
- `print` schreibt zuerst die Designdeklarationen, dann das gewählte Design und schließlich die Blöcke in ihrer Reihenfolge, mit einem `key value` pro Zeile.

### Eigene Designs

Ein Dokument deklariert ein Design mit einem Block und wählt es wie ein eingebautes Design aus:

```
theme brand extends dark {
  background "#101418"
  fontFamily "IBM Plex Sans, sans-serif"
  style * { fill "#1e293b" }
  style person { fill "#08427b" stroke "#052e56" fontColor "#ffffff" }
  style tag "external" { fill "#444444" }
  style relationship { stroke "#9aa5b1" fontColor "#cbd5e1" }
}

theme brand
```

- `extends` nennt ein eingebautes, ein anderes deklariertes oder ein Bibliotheksdesign. Ohne diese Angabe geht das Design von `default` aus. Jedes Design ändert nur die von ihm gesetzten Werte.
- Designschlüssel: `background`, `fontFamily`, `fontSize`, `smallFontSize`, `boundary` und `boundaryText` (Container- und Gruppenrahmen), `surface` (Aktivierungen, ungefüllte Pfeilspitzen), `dividerFill`, `labelText` (Beschriftungen außerhalb einer Form). `fontSize` ist die Größe, wo keine Regel eine setzt; das `fontSize` einer Regel gilt für das, was sie erreicht.
- Alles Übrige sind `style`-Regeln, geschrieben wie die des Dokuments: `style *` für jedes Element, `style person` für eine Art (auch die einer Bibliothek, `style uml:class`), `style tag "external"`, `style relationship` für jede Linie und `style relationship uml:inherits` für eine Beziehungsart, jeweils optional mit einem Tag. `style note` färbt auch die Notizdekorationen. Ein Design dient jedem Dokument, daher nennen seine Regeln Arten und Tags, nie ein Element oder eine Linie (ein Fehler), und setzen kein `shape` (ein Fehler: ein Design färbt, was das Dokument zeichnet). Eine Art, die kein Element, keine Deklaration, keine Bibliothek und keine eingebaute Art kennt, ist eine Warnung, wie im Dokument. Die Regeln eines Designs sind eingerückt: Ein `style` am Zeilenanfang beendet ein Design, dem die `}` fehlt, wie beim Dokument.
- Ein Design ist die unterste Ebene des Aussehens: unter dem Aussehen einer Art (dem einer deklarierten Art oder den Farben einer Bibliotheksart) und den eigenen `style`-Blöcken des Dokuments. Innerhalb des Designs gelten die Regeln in derselben Reihenfolge wie im Dokument (`*`, Art, Tag, Art und Tag; die nähere Art zuerst), und die Regeln eines Designs folgen denen des erweiterten Designs, sodass bei gleicher Spezifität die eigenen gewinnen. `fill`, `stroke` und `fontColor` eines Designs sind die Farben des Elements, die jeder `style`-Block und das Aussehen einer Art überschreiben; eine Beschriftung außerhalb ihrer Form, auf der Zeichenfläche (die eines Strichmännchens, eines Akteurs oder unter einem Symbol), steht in `labelText`, sofern das Dokument kein `fontColor` setzt.
- `node kind { … }`, `edge` und `edgeText` waren die Schreibweise vor den Regeln und sind Fehler, die nennen, welche Regel zu schreiben ist: `node default` ist `style *`, `node external` ist `style tag "external"`, `edge` ist `style relationship { stroke … }` und `edgeText` dessen `fontColor`.
- Auch Bibliotheken liefern Designs (siehe [Bibliotheken](libraries.md#das-manifest)): Mit `use "acme-brand@^1" as acme` wählt `theme acme:corporate` eines davon, und `theme mine extends acme:corporate { … }` baut darauf auf.
- Unbekannte Schlüssel und `extends`-Ziele, doppelte Namen, Namen eingebauter Designs und `extends`-Zyklen werden gemeldet. Ein nicht auflösbares Design wird als `default` gezeichnet.

### Eigene Arten

Ein Dokument deklariert eine Art mit einer Basis, einer Form und einem Aussehen und deklariert Elemente dieser Art wie bei jeder anderen Art:

```
kind phase = process {
  shape ellipse
  fill "#fef3c7"
  strokeWidth 2
}

model {
  draft = phase "Draft"
  review = phase "In review"
}
```

- `= base` nennt die Art, von der sie eine Art ist: eine eingebaute, eine aus einer Bibliothek (`acme:service`) oder eine andere deklarierte Art. Ihre Elemente werden wie die der Basis gezeichnet, in deren Designfarben, solange die Deklaration nichts anderes sagt. Ohne Basis erscheint eine Art als Kasten in den Standardfarben.
- `shape` ist die Form ihrer Elemente, wenn diese kein eigenes `shape` setzen: eine Grundform oder `alias:shape` einer Bibliothek.
- `compartment name` erklärt einen Bereich, den ihre Elemente zeichnen, in der geschriebenen Reihenfolge, nach denen ihrer Basis (siehe [Bereiche](#bereiche)). Ihre Elemente fügen ihm mit seinem Namen Zeilen hinzu: `compartment risk` erlaubt `req = requirement "Login" risk "high"`. Ein Element mit Bereichszeilen nennt seine Klassifikatoren über seinem Namen, wie eine Klasse; bei einer Bibliotheksart, die ihre Beschriftung unter den Namen zeichnet ([`kindLabel`](libraries.md#elementarten)), zeichnet es diese Beschriftung daher nicht mehr. Eine als `table` oder `row` gezeichnete Art nimmt keine Bereichszeilen auf (ihre Zeilen sind Elemente in ihr): Ein Bereich an ihr ist eine Warnung, eine Zeile darin ein Fehler.
- Die übrigen Schlüssel sind die eines Stilblocks. Sie werden über das Design gezeichnet (einschließlich `style phase { … }` eines Designs), und die Stilblöcke des Dokuments über sie. Die Schlüssel einer Art haben Vorrang vor denen ihrer Basis.
- Eine Art baut auf ihrer Basis auf, daher wählt ein Stilblock oder Selektor für eine Art auch die Arten, die auf ihr aufbauen: `style process { … }` und `include process` erreichen die Phasen. Von zwei Blöcken für Arten einer Kette gewinnt der für die nähere Art: `style phase` vor `style process`.
- `print` schreibt Deklarationen nach den Designs und vor den Stilblöcken. Eingebaute und doppelte Namen, Basen, die keine Arten sind, und Arten, die eine Art von sich selbst sind, werden gemeldet.

### Beziehungsarten

Die Art einer Beziehung sagt, was die Linie bedeutet, und zeichnet sie mit der Zeichnung dieser Art. Sie steht im Pfeil:

```
use "uml@^1" as uml

kind weak = relationship { dashed true dashPattern "2 3" }
kind ping = async { stroke "#7c3aed" }

model {
  book -[uml:inherits]-> item
  library -[uml:composes]-> item "catalogue"
  orders ->> billing "order placed"      // -[async]->
  cache -[weak]-> store
  a <-[ping]-> b                         // both ends
}

style relationship uml:inherits { stroke "#999999" }
```

- `->>` ist die eingebaute Art `async`, gestrichelt gezeichnet. `-[art]->` nennt eine beliebige Art: `async`, eine deklarierte oder `alias:art` einer Bibliothek; `<-[art]->` hat Pfeilspitzen an beiden Enden, außer bei einer Art, deren Richtung ein Fakt ist: eine Assoziation zu beiden Enden ist `-[bpmn:association]-> … towards both`, und `<-[bpmn:association]->` warnt.
- Die uml-Bibliothek hat `associates`, `connects`, `inherits`, `realizes`, `substitutes`, `binds`, `composes`, `aggregates`, `depends`, `requires`, `provides`, `imports`, `merges`, `applies`, `deploys`, `manifests`, `flows`, `extension`, `extends`, `includes`, `annotates`, `transition`, `controlflow`, `objectflow` und `interrupts`, die bpmn-Bibliothek `messageflow`, `association`, `dataassociation` und `conversationlink`, die flowchart-Bibliothek `transport`, `link`, `deferred`, `jump` und `annotates`. Bibliotheken deklarieren eigene unter `relationships` in ihrem Manifest (siehe [Bibliotheken](libraries.md#das-manifest)).
- Die Schlüsselwort-Abhängigkeiten der uml-Bibliothek schreiben ihr Schlüsselwort an die Linie: `-[uml:imports]->` zeichnet «import», wie `-[uml:includes]->` «include» und `-[uml:deploys]->` «deploy» zeichnen. Ein `classifier` an der Linie folgt dem Schlüsselwort (`-[uml:merges]-> classifier "deep"` zeichnet «merge, deep»); ein anderes Schlüsselwort schreibt man als `uml:depends` mit diesem Klassifikator, ein privater Import ist also `-[uml:depends]-> classifier "access"`. Eine unterbrechende Kante (`uml:interrupts`) hat einen Blitz in ihrer Mitte.
- `kind name = relationship { … }` deklariert eine eigene Beziehungsart; `kind name = async`, `= uml:depends` oder `= weak` baut auf einer anderen auf. Die Schlüssel sind die eines `relationship`-Stilblocks und werden über die Zeichnung der Basis gezeichnet. Eine Beziehungsart hat kein `shape`.
- Ein Stilblock für eine Beziehungsart beginnt mit `relationship` (`style relationship uml:inherits { … }`), und der Block einer Art erreicht die Arten, die auf ihr aufbauen: `style relationship async` gestaltet auch `ping`, unter dem eigenen Block von `ping`. Das bloße `style async` ist ein Fehler, der diese Schreibweise zeigt, und eine Beziehungsart einer Bibliothek, die diese Bibliothek nicht hat, ist eine Warnung mit der nächstliegenden. Der Name einer Linie bleibt ein bloßer Selektor (`style calls { … }`).
- Eine unbekannte Art erzeugt eine Warnung, ebenso eine Elementart in einem Pfeil oder eine Beziehungsart an einem Element. Eine Bibliotheksart, die ihre Bibliothek nicht hat, ist eine Warnung, sobald die Bibliothek aufgelöst ist.
- Tags bleiben freie Bezeichnungen: Sie stehen nicht mehr für die Bedeutung einer Linie.
- `print` schreibt `->>` für `async`, `-[art]->` für andere Arten und `->` ohne Art.

## Ansichten und Selektoren

`include` und `exclude` wählen mit denselben Selektoren wie Stilblöcke aus, was eine Ansicht zeigt:

```
view services {
  include container component      // every container and component
  exclude tag "legacy"             // …but none tagged legacy
}
view people {
  include person tag "customer" shop.web
}
```

- `*` steht für jedes Element im Geltungsbereich der Ansicht: in `view … of x` die Kindelemente des Geltungsbereichs, sonst alle Elemente außer denen in einem geschlossenen Element (eine Bibliotheksart mit `closed`, wie `fc:predefined`): Seine Kindelemente sind seine Definition, die eine `view … of` es zeigt, sodass eine Ansicht von allem es geschlossen zeichnet. Eine Ansicht, die eines davon nennt, zeigt es. Eine Art (`container`, `c4:browserapp`), ein Tag (`tag "legacy"`) oder beides (`container tag "legacy"`) wählen aus denselben Elementen aus. Eine Art wählt auch die Arten, die auf ihr aufbauen: `include bpmn:task` wählt die Benutzer- und Serviceaufgaben, `include process` die Elemente von `kind phase = process`. Eine `c4:instance` wird so ausgewählt, wie sie geschrieben ist: über `c4:instance`, eine an ihr deklarierte Art und ihre eigenen Tags, obwohl sie als das Element gezeichnet wird, das ihr `of` nennt.
- Ein Name ist ein Element, wenn er sich vom Geltungsbereich der Ansicht aus auflösen lässt (`shop.web` oder `web` in `view … of shop`). Andernfalls ist er eine Art, sofern sie eingebaut ist, aus einer verwendeten Bibliothek stammt oder an einem Element vorkommt. Kein Element trägt den Namen einer Art, daher treffen sich beide nie. Alles andere ist ein Fehler `Unknown element`.
- `**` in einer `view … of x` ergänzt `*` um den Geltungsbereich selbst, als Umriss um seine Kindelemente gezeichnet, und um seine Nachbarn: die Elemente außerhalb, die eine Linie zu oder von irgendetwas darin haben, in jeder Tiefe und in beide Richtungen. Jeder Nachbar wird als er selbst gezeichnet, in einem Umriss seines Elternelements (eine Ebene höher, nicht weiter); ein Nachbar auf oberster Ebene ist ein einfacher Kasten. Linien, die nur einen solchen Umriss erreichen, werden nicht gezeichnet. Ohne Geltungsbereich ist `**` gleich `*`. Der zweite Stern bedeutet die Nachbarn, keine tiefere Ebene: Was in den Kindelementen liegt, wird weiterhin zu ihnen hochgezogen.
- `exclude` entfernt aus allem, was die Ansicht enthält, auch aus den Nachbarn und ihren Elternelementen, und ein entferntes Elternelement wird für seinen Nachbarn nicht hinzugefügt: `include **` mit `exclude person` lässt die Personen um ein System weg. `exclude **` ist `exclude *`, mit einer Warnung.
- Eine Art oder ein Tag in `include` oder `exclude`, die in der Ansicht nichts auswählen, erzeugen eine Warnung.
- Eine Ansicht ohne `include` nimmt `*` auf. Eine Ansicht mit Geltungsbereich, deren Element keine Kindelemente hat und die selbst kein Element nennt, erzeugt eine Warnung: Sie zeigt nichts.
- Eine Ansicht zeichnet zwischen zwei `c4:instance`s in einer `c4:environment` eine Linie für jede Linie zwischen dem, wovon sie `of` sind, mit deren Beschriftung, Klassifikatoren, Art, Tags und Aussehen (auch den Blöcken, die die Linie nennen). Wie eine zu einem sichtbaren Vorfahren angehobene Linie wird sie gezeichnet, nicht geschrieben: Umbenennen oder Entfernen der Linie des Containers ändert jedes Verteilungsdiagramm, und eine zwischen den beiden Kästen geschriebene Linie wird stattdessen gezeichnet. Eine Linie zwischen Elementen innerhalb dessen, wovon sie `of` sind, oder eine Ansicht, die nur die Knoten zeichnet, ergibt eine Linie zwischen zwei Kästen, die erste, wie bei jeder angehobenen Linie. Eine gezeichnete Linie kann noch nicht von `route` oder `connector` genannt werden.

```
view containers of shop {
  include **          // die Container des Shops, in einem Umriss des Shops, und wer mit ihnen spricht
}
```

## Szenarien

Ein Szenario sind die Schritte einer Interaktion, etwa einer Anmeldung: wer welche Nachricht an wen sendet, der Reihe nach. Es steht im Modell neben den Elementen, als `name = scenario "Label" { … }`, und eine Ansicht `of` dem Szenario zeichnet die Schritte als Sequenzdiagramm oder als nummerierte Linien zwischen Kästen (ein dynamisches C4-Diagramm). Dieselben Teilnehmer können an vielen Szenarien beteiligt sein, und die Beziehungen des Modells bleiben eine Zusammenfassung dessen, wer mit wem spricht.

```
model {
  user = person "User"
  web = container "Web"
  api = container "API"

  login = scenario "Log in" {
    user -> web "Log in"          // ->  call, ->> async, --> reply
    activate web
    alt "valid" {
      web --> user "Welcome"
      note "token issued" over web api
    } else "invalid" {
      web --> user "Error"
      note "logged" right of web
    }
    deactivate web
    divider "Later"
    delay "5 minutes"
    ref "Logout" over user web
    loop "every 30 s" { web ->> api "heartbeat" }
  }
}

view login of login {
  include user web api
  autonumber
}
```

- Schritte sind Nachrichten, Aktivierungen, Notizen, `ref`s, Trenner, Verzögerungen und Rahmen. Rahmen sind `alt`, `opt`, `loop`, `par`, `critical`, `break`, `group` und UMLs `seq`, `strict`, `neg`, `assert`, `ignore` und `consider`, jeweils mit optionalen `else "label" { … }`-Abschnitten. Notizen und `ref`s nennen ihren Text zuerst: `note "text" over a b`, `note "text" left of a`, `ref "text" over a b`. Eine Notiz oder ein `ref` in der alten Reihenfolge, `note over a b "text"` oder `ref over a b "text"`, ist ein Fehler, der den zu schreibenden Schritt zeigt.
- Weitere Schritte für UML-Sequenzdiagramme:

  ```
  sent = user -> web "Log in"          // a named message, for the constraints below
  web -> new session "open"            // creates session: its head is drawn at the message
  destroy session                      // ends session's lifeline with a cross
  web -> lost "ping"                   // a lost message; found -> web "tick" is a found one
  [ -> web "call"                      // a gate: in through the frame's left side
  web -> ] "reply"                     // and out through its right side
  coregion over web { … }              // steps on one lifeline, in any order
  continuation "Logged in" over user web
  invariant "{balance >= 0}" over web  // a state invariant, on one lifeline
  time "{t..t+3}" at sent              // a time constraint on a named message
  duration "{0..13}" from sent to got  // a duration constraint between two messages
  sent before got                      // a general ordering
  ```

  Eine Nachricht hat an mindestens einem Ende einen Teilnehmer. `[` beginnt eine Nachricht und `]` beendet eine; `found` ist nur Quelle und `lost` nur Ziel, und heißt ein Element `lost` oder `found`, meint das Wort trotzdem das Ende, mit einer Warnung. `new` gilt nur als Schlüsselwort, wenn ihm auf derselben Zeile ein Name folgt. Nachrichtennamen sind in ihrem Szenario eindeutig, und `time`, `duration` und `before` nennen Nachrichten daraus; ein anderer Name ist ein Fehler. Eine Nachricht trägt nicht den Namen eines Elements oder Szenarios in ihrem Bereich, den eine Bedingung sonst so läse. Wird ein Teilnehmer entfernt, gehen seine Nachrichten und die Bedingungen, die sie nennen, mit. Die Schritte gelten in der Reihenfolge, in der sie geschrieben sind, auch in den Zweigen eines Rahmens, `par` eingeschlossen. Ein Teilnehmer, den `new` erzeugt, nimmt vor dieser Nachricht nicht teil, und einer, den `destroy` beendet, danach nicht mehr; so können zwei Zweige nicht beide denselben Teilnehmer erzeugen. Die Nachrichten einer Coregion beginnen oder enden auf ihrer Lebenslinie. `neg`, `assert`, `ignore` und `consider` haben einen Abschnitt, ohne `else`. Jeder Verstoß ist ein Fehler, der sagt, was zu verschieben ist. Eine Nachricht heißt nicht wie ein Wort, mit dem ein Schritt beginnt: `activate`, `deactivate`, `destroy`, `note`, `divider`, `delay`, `ref`, `coregion`, `continuation`, `invariant`, `time`, `duration`, `autonumber`, der Operator eines Rahmens, `else` oder `before`. Ein Schritt, der mit einem Namen endet (`activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to`, `before`), hat ihn auf derselben Zeile.

- Ein Szenario steht im Modellblock oder in einem Element. In einem Element ist seine ID die ID des Elements und sein Name (`shop.checkout`), und seine Schritte nennen Elemente von dort aus, wie die Beziehungen des Elements.
- Der Name des Szenarios gehört zu den Elementnamen: Kein Element darf ihn tragen, und wo ein Element erwartet wird (`include login`, `a -> login`), ist er ein Fehler, der sagt, dass es mit `view … of login` gezeichnet wird.
- Die Ansicht bestimmt, wie die Schritte gezeichnet werden: die Reihenfolge der Lebenslinien (zuerst die Elemente aus `include` in dieser Reihenfolge, danach jedes weitere Element, das die Schritte nennen), `exclude`, um einen Teilnehmer wegzulassen (in einer Sequenz werden seine Schritte dann mit einer Warnung nicht gezeichnet), und `autonumber`, um die Nachrichten zu nummerieren.
- Eine Ansicht eines Szenarios wird mit `layout sequence` gezeichnet; ohne `layout`-Anweisung erhält sie es. Der Printer schreibt das Layout jeder Ansicht eines Szenarios aus, auch `layout layered`.
- Mit einem Kasten-Layout (`layered`, `fixed`, `grid`, …) zeichnet die Ansicht das Szenario auf den Kästen, wie die dynamischen Diagramme von C4: Jedes Element, das die Schritte nennen, ist ein Kasten, gezeichnet wie in jeder Ansicht (mit seinen Ports, in seinem Elternelement, wenn die Ansicht dieses zeigt), und jede Nachricht ist eine Linie zwischen zwei Kästen, beschriftet mit ihrer Nummer und ihrem Text. Die Nachrichten werden der Reihe nach nummeriert, `1.`, `2.`; ein Rahmen oder eine Coregion nimmt eine Nummer und nummeriert die Nachrichten darin darunter, durch alle seine Abschnitte hindurch, `3.1`, `3.2`, und einen Rahmen darin `3.2.1`. Die Ansicht zeichnet nur diese Linien, nicht die Beziehungen des Modells; ein `connector` oder eine `route` darin zeichnet also nichts, mit einer Warnung. Eine asynchrone Nachricht (`->>`) wird als asynchrone Linie gezeichnet, ein Aufruf und eine Antwort als einfache Linien. Eine Nachricht an ein Element, das die Ansicht nicht zeichnet (`exclude bank.api.signin`), wird wie jede Linie zu seinem nächsten gezeichneten Vorfahren gezogen: So zoomt eine Ansicht heraus. Eine Nachricht ohne Linie behält ihre Nummer. Eine, deren Ende die Ansicht gar nicht zeichnet, erhält eine Warnung, die sie und dieses Ende nennt. Eine zwischen einem Kasten und sich selbst oder einem Kasten darin erhält weder Linie noch Warnung, wie eine dort geschriebene Linie. Eine verlorene, gefundene oder Gate-Nachricht hat an einem Ende keinen Kasten und wird daher nur von der Sequenz gezeichnet, wie die anderen Schritte: Notizen, Aktivierungen, Refs, Trenner, Verzögerungen, Bedingungen und die Beschriftungen von Rahmen. Auf den Kästen werden die Nachrichten immer nummeriert, `autonumber` erhält dort also eine Warnung. (Das `autonumber` einer Sequenz zählt die Nachrichten, die sie zeichnet, `1`, `2`, ohne Gliederung.)

  ```
  view signin of login {
    layout layered direction right
  }
  ```

- Ein Szenario, das keine Ansicht zeichnet, erhält trotzdem ein Diagramm: Der Host fügt eine nach ihm benannte Ansicht vor der Standardansicht mit allem hinzu.

## Notizen und Dekorationen

Notizen, freier Text, Rahmen und Legenden gehören zu einer Ansicht, nicht zum Modell. Sie erläutern ein Diagramm, ohne Elemente hinzuzufügen. Andere Ansichten desselben Modells bleiben dadurch aufgeräumt.

```
view checkout of shop {
  include *
  layout layered direction right
  text "Checkout, container level" { fontSize 18 bold true }
  note consistency "Orders are eventually consistent" below db
  note "Owned by team Web" left of web
  box pci "PCI scope" around api db
  legend below db
  note "Check the cache TTL"
  note "Draft" at 40, -80 size 160, 60
  note legacy "Legacy: remove in Q3" below db {
    fill "#fee2e2"
    stroke "#dc2626"
  }
}
```

| Objekt                                              | Darstellung und Platzierung                                                            |
| --------------------------------------------------- | -------------------------------------------------------------------------------------- |
| `note [name] "text" [anchor] [{ look }]`            | Haftnotiz; an ein Element angeheftet erhält sie eine gestrichelte Verbindungslinie     |
| `text [name] "text" [anchor] [{ look }]`            | freier Text, Titel oder Bildunterschrift                                               |
| `box [name] ["label"] around a b … [{ look }]`      | gestrichelter, abgerundeter Rahmen um die Kästen der Elemente, Beschriftung oben links |
| `box [name] ["label"] at X, Y size W, H [{ look }]` | Rahmen an festen Koordinaten                                                           |
| `legend [name] [anchor] [{ look }]`                 | ein Schlüssel zu dem, was die Ansicht zeichnet (siehe unten)                           |

Die Verankerung erfolgt `below`, `above`, `left of` oder `right of` relativ zu einem Element der Ansicht oder mit `at X, Y` und optionalem `size W, H`. Ohne Anker werden Texte über dem Diagramm gestapelt, Notizen und Legenden in einer Spalte rechts daneben. Dekorationen werden nach dem Layout platziert und verschieben daher nie Elemente. Würde eine Dekoration einen Knoten, eine Kantenbeschriftung oder eine andere Notiz verdecken, rückt sie weiter von ihrem Bezugselement ab. Notizen brechen bei 200 px um.

- Der Name ist optional und muss innerhalb der Ansicht eindeutig sein. Über ihn können Bearbeitungsvorgänge und Hosts das Objekt ansprechen (im SVG steht er als `data-name`; jede Dekoration hat `data-decoration="<index>"` und die Klasse `dd-decoration dd-note|dd-text|dd-box|dd-legend`).
- Das Aussehen ist ein Block aus `key value`-Einträgen wie in einem Stilblock, in der Zeile der Dekoration oder einer pro Zeile: `fill`, `stroke`, `strokeWidth`, `dashed` (Rahmen sind gestrichelt, außer bei `dashed false`), `dashPattern`, `rounded`, `opacity`, `fontColor`, `fontSize`, `bold`, `italic`, `align`, `verticalAlign`. Jeder andere Schlüssel ergibt eine Warnung und wird weggelassen, da eine Dekoration ihn nicht zeichnet; ein `fontStyle` mit fett oder kursiv ergibt eine Warnung, da eine Dekoration diese als `bold true` und `italic true` schreibt; fett und kursiv werden so gelesen, die übrigen Bits bleiben `fontStyle`. Der Drucker lässt das Aussehen in der Zeile der Dekoration, solange diese höchstens 100 Spalten lang ist, und schreibt ein längeres mit einem Schlüssel pro Zeile. Eine Dekoration ohne eigenes Aussehen bleibt eine Zeile. Das Aussehen aller Notizen zugleich kommt aus dem Design: aus seiner Regel `style note`. Der Block `style note` des Dokuments gestaltet Elemente der Art `note`, nicht diese Notizen.
- `style "…"` an einer Dekoration ist ein Fehler, der den stattdessen zu schreibenden Block zeigt (`text "Title" style "fontSize=18;fontStyle=1"` ergibt `{ fontSize 18 bold true }`), oder, wenn der Block ebenfalls dasteht, der sagt, den String zu löschen. Der gezeigte Block enthält nur die Schlüssel, die eine Dekoration zeichnet, ein `shape=…` im String wird also nicht übernommen; ein String ohne einen davon (`style "shape=hexagon"`) sagt, ihn zu löschen.
- Wird ein Element entfernt, entfallen auch Dekorationen, die daran befestigt sind oder es einrahmen.
- `note`, `text`, `box`, `legend` und `around` sind kontextabhängige Schlüsselwörter: Elemente dürfen weiterhin diese Namen tragen. In einer Liste von Namen ist `legend` immer ein Name (`include api legend db`), da eine Legende ihre eigene Zeile beginnt. Ist der Name einer Dekoration zugleich die ID eines Elements, gibt es eine Warnung: `note customer "VIP"` ist eine freie Notiz namens `customer`, und die Warnung zeigt `note "VIP" below customer`, das sie an das Element hängt. In einem Szenario sind `note "…" over …` und `note "…" left of …` Schritte, keine Dekorationen.

### Legende

Eine Legende ist ein Schlüssel zur Ansicht, gebildet aus dem, was die Ansicht zeichnet, und veraltet daher nie. Sie hat keinen eigenen Text: Unter der Überschrift „Legend“ listet sie, jeweils mit einem Muster, das so gezeichnet ist wie in der Ansicht, im Design der Ansicht und mit den Stilregeln des Dokuments (aber ohne C4-Typzeile, die die Beschriftung daneben nennt):

- jede Elementart, die die Ansicht als Kasten zeichnet (ein Element, das als Begrenzung um seine Kinder gezeichnet wird, zählt nicht), mit ihrer Bibliotheksbeschriftung (`User task`), dem C4-Typ einer eingebauten C4-Art (`Software System`) oder ihrem Namen (`Process`). Eine `c4:instance` wird als das aufgeführt, wovon sie eine Instanz ist, außer die Stilregeln ihrer eigenen Art oder eine an ihr deklarierte Art geben ihr ein eigenes Aussehen oder eine eigene Form: `Container instance`, oder `Container replica` für eine `kind replica = c4:instance`;
- jeden Tag, dem eine Stilregel ein eigenes Aussehen gibt, mit der Art, an der er steht: `Software System (external)`, `Container instance (hot)` (oder `Container (hot) instance`, wenn der Tag an dem steht, wovon sie eine Instanz ist, und `Container (hot) instance (hot)`, wenn an beiden). Ein Element mit einem solchen Tag steht dort und nicht unter seiner einfachen Art, und ein Tag, den keine Regel anders zeichnet, wird nicht aufgeführt;
- jede Linienart (`Inherits`, `Aggregates`) und jeden Linien-Tag mit einem Aussehen (`Relationship (async)`), mit einer einfachen Linie (`Relationship`) daneben, wenn die Ansicht auch eine zeichnet.

Innerhalb jeder dieser Gruppen kommen die Zeilen in der Reihenfolge, in der die Elemente und Linien der Ansicht geschrieben sind. In einer Ansicht eines Szenarios listet sie die Arten der Teilnehmer; die Nachrichten werden noch nicht aufgeführt.

Ihr Aussehen nimmt `fill` (der Hintergrund des Designs, wenn nichts anderes gesagt ist), `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded` und `opacity` für ihren Rahmen sowie `fontColor`, `fontSize` und `italic` für ihren Text; jeder andere Schlüssel ist eine Warnung, und ein `fontStyle` wird nur auf Kursiv gelesen. Ihre Zeilen wachsen mit `fontSize`. Eine `size`, die kleiner als ihre Zeilen ist, schneidet sie nicht ab: Sie laufen über den Rahmen hinaus. Eine an einem Element platzierte Legende hat keine gestrichelte Linie zu ihm und verschwindet mit dem Element, wenn es entfernt wird, wie eine Notiz; ein Name, der zugleich die ID eines Elements ist, erzeugt eine Warnung, die `legend below <element>` zeigt. Ein Wort, mit dem ein Anker (`below`, `above`, `left`, `right`, `at`) oder ein Aussehens-String (`style "…"`) beginnt, ist nie der Name einer Legende; `legend left` ist also ein Anker, dem `of` und Element fehlen.

```
view containers of shop {
  include **
  legend key below db { fontSize 12 }
}
```

## Konnektoren

Eine lange Linie oder eine Linie zu einem Schritt, den eine andere Ansicht zeigt, kann als Konnektoren gezeichnet werden: kleine beschriftete Symbole, die sagen „weiter beim Symbol mit derselben Beschriftung“. Im Modell bleibt die Linie eine Linie; nur diese Ansicht zeichnet sie in zwei Teilen.

```
view main {
  exclude archive
  connector "A" err -> read         // ein Paar Kreise mit der Beschriftung A
  connector "P2" post -> archive    // archive fehlt: ein Seitenverbinder bei post
}
```

- `connector "Beschriftung" Linie` nennt die Linie wie `route`: über ihre Enden, mit `#n` für die n-te Linie dazwischen, oder über den Namen der Beziehung. Die Beschriftung ist Pflicht; sie ist das, was die beiden Konnektoren eines Paares gemeinsam haben.
- Zeigt die Ansicht beide Enden, zeichnet sie ein Paar: eine kurze Linie von der Quelle in einen Kreis und aus einem zweiten Kreis ins Ziel; Beschriftung und Klassifizierer stehen am ersten Teil; jeder Teil zeichnet das Ende, das er berührt (Rolle, Multiplizität, Qualifizierer und Zeichen wie Raute, Pfeilspitze oder Kreuz, ob sie vom Ende, einem Stil oder der Art der Linie kommen), und nichts vom anderen Ende. Am Konnektor wiederholt ein Teil die Pfeilspitze, die die Linie am anderen Ende hat (eine klassische, offene oder gefüllte Block-Spitze), damit die Richtung auch dort zu sehen ist: Der Teil von `a -> b` an der Quelle läuft mit ihr in seinen Kreis, der Teil von `a <-> b` am Ziel verlässt seinen Kreis mit einer. Kein anderes Zeichen steht an einem Konnektor: keine Raute, kein Krähenfuß und nicht UMLs hohles Dreieck. Geprüft wird die Form: Eine Art, die ihre Richtung mit einem anderen Zeichen zeichnet (BPMNs `message` mit hohler Spitze, eine halbe `async`-Spitze), zeigt am Konnektor noch keine Richtung. Zeigt sie nur ein Ende, zeichnet sie dort einen Seitenverbinder: ein nach unten zeigendes Fünfeck, an das die kurze Linie so stößt wie ein Teil des Paars an seinen Kreis.
- Ein Klick auf einen Konnektor wählt die Linie. Wer die Linie entfernt, umbenennt oder neu verbindet, ändert ihre Konnektoren mit, wie ihre `route`.
- Jedes automatische Layout platziert die Konnektoren wie Knoten, jeden im Container und in den Bahnen seines Endes. Ein festes Layout lässt Container und Bahnen, wie sie gezeichnet sind, und setzt jeden Konnektor knapp neben eine Seite seines Endes, aus der Quelle in Richtung der Ansicht, ins Ziel gegen sie und bei einer Linie an einem Port aus dessen Seite; dort kann ein Konnektor außerhalb der Bahn seines Endes liegen.
- SVG gibt den Konnektoren die `data-id` der Linie und die Klasse `dd-edge dd-connector`. Der draw.io-Export schreibt sie als Verweise auf derselben bzw. einer anderen Seite, jeweils mit eigener kurzer Linie.
- Eine Linie zwischen ausgeblendeten Nachfahren wird wie jede Linie zwischen ihren sichtbaren Vorfahren gezeichnet, ebenso ihre Konnektoren.
- Ein Konnektor ist für seine Beschriftung in der Größe des Designs bemessen; ein größeres `fontSize` aus dem Aussehen der Linie wird im Konnektor nur so groß gezeichnet, wie es hineinpasst.
- Eine Beschriftung steht für eine Stelle, an der es weitergeht: Linien mit derselben Beschriftung müssen am selben Element enden, so wie die Ansicht es zeichnet.
- Warnungen: ein zweiter `connector` für dieselbe Linie (der letzte gilt), eine `route` für eine Linie, die als Konnektoren gezeichnet wird, eine leere Beschriftung, eine Beschriftung für Linien, die an verschiedenen Elementen enden, und ein Konnektor, den die Ansicht nicht zeichnen kann (kein Ende in der Ansicht; keine eigene Linie zwischen den Enden, weil beide in einem Element liegen, eines im anderen liegt oder schon eine andere Linie dieselben zwei Elemente verbindet; oder die Ansicht eines Szenarios).
- Eine Linie, die an einer Linie endet, hat kein eigenes Ende für einen Konnektor: Die Ansicht zeichnet sie ganz, mit einer Warnung. Eine Linie oder Verbindung (`on`) zu einer als Konnektoren gezeichneten Linie geht zur Mitte ihrer kurzen Linie an der Quelle, oder am Ziel, wenn nur dieses gezeichnet wird; der draw.io-Export lässt sie dort ebenfalls enden.
- Das ist nicht UMLs Konnektor zwischen Teilen oder Ports; der ist eine Linie der Art `uml:connects`.
- `connector` ist ein kontextabhängiges Schlüsselwort: in einer Liste wie `include api connector db` ist es der Name eines Elements, außer es folgt eine Beschriftung in Anführungszeichen.

## Lexikalische Regeln

- Leerraum ist nicht bedeutungstragend; Anweisungen benötigen keine Trennzeichen.
- Kommentare: `// to end of line` und `/* block */`. Beide bleiben im Syntaxbaum erhalten.
- Bezeichner: `[A-Za-z_][A-Za-z0-9_]*`. Verschachtelte Elemente werden mit Punkten angesprochen: `shop.web`.
- Zeichenketten: einzeilig, in doppelten Anführungszeichen, mit `\` als Escape-Zeichen (`\n` ist ein Zeilenumbruch). Ein **Blockstring** erstreckt sich über mehrere Zeilen: Er beginnt mit `"""` und endet beim nächsten `"""`, mit denselben Escapes. Der Rest der Zeile nach dem öffnenden `"""` und die Zeile des schließenden `"""` entfallen, wenn sie leer sind, ebenso die Einrückung, die alle übrigen Zeilen gemeinsam haben. So lässt sich der Text mit der umgebenden Anweisung einrücken. Leerzeilen darin bleiben erhalten:

  ```
  db = container "Orders DB" description """
    Orders and their lines.

    Archived after two years.
  """
  ```

  Blockstrings sind überall erlaubt, wo eine Zeichenkette steht. `format` schreibt eine mehrzeilige `description` als Blockstring und jede andere Zeichenkette mit `\n`.

- Zahlen: `-?digits(.digits)?`. `#` mit einer Zahl (`#2`) wählt in einer `route` oder einem `connector` eine von mehreren Linien aus.
- Schlüsselwörter sind kontextabhängig: `use as model view of group classifier shape tag
description style prop include exclude layout direction spacing right left down up pin below
above at size rotate route via from to align horizontally vertically order scenario activate
deactivate note over divider delay ref autonumber alt opt loop par critical break else theme notation relationship extends node
kind text box around compartment multiplicity on source target navigable not composite shared owned
qualifier in new lost found destroy coregion continuation invariant time duration before seq
strict neg assert ignore consider connector` sind Schlüsselwörter, wo die Grammatik eines erwartet, und sonst gewöhnliche Namen (`layout = container "Layout"` ist gültig). Eine Liste von Namen (nach `include`, `exclude`, `align`, `order` oder `around`) endet mit ihrer Zeile; die nächste Zeile beginnt also immer eine eigene Anweisung. Sind in der Zeile beide Lesarten möglich, etwa in einer Selektorliste gefolgt von `layout …`, hat die Lesart als Schlüsselwort Vorrang, außer beim ersten Namen nach `include` oder `exclude`, der immer ein Name ist: `include layout web` nennt die Elemente `layout` und `web`.

## Grammatik (informell)

```
Document     := (Use | ThemeDef | Theme | KindDef | StyleBlock | ModelBlock | ViewBlock)*

Use          := "use" String ("as" Name)?          // see docs/libraries.md

Theme        := "theme" QName
ThemeDef     := "theme" Name ("extends" QName)? "{" (Name Value | "node" Name "{" (Name Value)* "}")* "}"
KindDef      := "kind" Name ("=" Kind)? "{" ("shape" QName | "compartment" Name | Name Value)* "}"
StyleBlock   := "style" StyleSelector Look
Look         := "{" (Name (String | Number | Ident | QName))* "}"
StyleSelector:= ("*" | "relationship" | Kind | QName) ("tag" String)? | "tag" String   // QName: an element

ModelBlock   := "model" ModelBody
ModelBody    := "{" ModelItem* "}"
ModelItem    := ElementDecl | Relationship | Scenario | Group

ElementDecl  := Name "=" Kind Label? Property* ModelBody?
Kind         := Ident | Alias ":" Ident               // built in, declared, or a library's kind
Relationship := (Name "=")? QName Arrow QName Label? Property*
Arrow        := "->" | "<->" (both ends) | "->>" (async) | "-[" Kind "]->" | "<-[" Kind "]->"
Scenario     := Name "=" "scenario" Label? SeqBody?
Group        := "group" Label ModelBody
Property     := "classifier" String               // repeats, as tag does
              | "shape" QName                      // a base shape, or alias:shape from a library
              | "tag" String
              | "description" String
              | "style" String                     // "key=value;key=value"
              | "prop" String String               // repeatable
              | Name String                        // eine Zeile des Bereichs Name, den die Art
                                                   // deklariert (attribute, method, slot …); wiederholbar
              | "on" QName                         // the element this one is attached to
              | "in" QName+                        // die Gruppen, zu denen es gehört; nach
                                                   // den Fakten, da es die Namen danach nimmt
              | End                                // on a line: what it says about one end
              | Name (String | QName)              // ein Fakt, den seine Bibliotheksart deklariert.
                                                   // Name String ist der Fakt der Art mit
                                                   // diesem Namen, sonst die Zeile ihres
                                                   // Bereichs, sonst ein Fakt
End          := ("source" | "target") String? EndFact*   // all on the keyword's line
EndFact      := "multiplicity" String | "navigable" | "not" "navigable" | "composite" | "shared"
              | "owned" | "qualifier" String          // qualifier repeats

ViewBlock    := "view" Name ("of" QName)? "{" ViewItem* "}"   // QName: an element or a scenario
ViewItem     := "include" Selector+
              | "exclude" Selector+
              | "layout" Algorithm ("direction" Dir | "spacing" Number)*
              | "pin" QName (Placement QName | "at" Coord ("size" Coord)?)
              | "route" Line ("via" Coord+)? ("from" Coord)? ("to" Coord)?
              | "size" QName Coord                 // width, height in this view
              | "rotate" QName Number              // degrees, clockwise
              | "connector" String Line            // the line drawn as connectors labelled so
              | "align" QName QName+ ("horizontally" | "vertically")?
              | "order" QName QName+
              | "autonumber"                       // in a scenario's view: number the messages
              | "theme" QName
              | "notation" QName                   // a library's notation, alias:name
              | "legend" Name? Anchor? Look?        // a key to what the view draws
              | ("note" | "text") Name? String Anchor? Look?
              | "box" Name? String? ("around" QName+ | "at" Coord "size" Coord) Look?
Selector     := "*" | "**" | QName | QName? "tag" String  // an element, or a kind and a tag
Line         := QName | QName Arrow QName ("#" Number)?  // name, or ends
Algorithm    := Name                               // layered (default), tree, grid, radial, force, fixed, sequence
Dir          := "right" | "left" | "down" | "up"
Placement    := "below" | "above" | "left" "of" | "right" "of"
Coord        := Number "," Number
Anchor       := Placement QName | "at" Coord ("size" Coord)?

SeqBody      := "{" SeqItem* "}"
SeqItem      := (Name "=")? End MessageArrow "new"? End Label?
              | ("activate" | "deactivate" | "destroy") QName
              | "note" Label ("over" QName+ | ("left" | "right") "of" QName)
              | "divider" Label?
              | "delay" Label?
              | "ref" Label "over" QName+
              | "continuation" Label "over" QName+
              | "invariant" Label "over" QName
              | "coregion" "over" QName SeqBody
              | "time" Label "at" Name
              | "duration" Label "from" Name "to" Name
              | Name "before" Name
              | FrameKind Label? SeqBody ("else" Label? SeqBody)*
End          := QName | "lost" | "found" | "[" | "]"
MessageArrow := "->" (call) | "->>" (async) | "-->" (reply)
FrameKind    := "alt" | "opt" | "loop" | "par" | "critical" | "break" | "group"
              | "seq" | "strict" | "neg" | "assert" | "ignore" | "consider"

Label        := String
QName        := Name ("." Name)* | Alias ":" Name    // an element's id, or a library's name
```

## Semantik

| Syntax                                | Modell                                                                                             |
| ------------------------------------- | -------------------------------------------------------------------------------------------------- |
| `web = container "Web app"` in `shop` | Element `shop.web`, Art `container`, Name `Web app`, Elternelement `shop`                          |
| keine Beschriftung                    | der Bezeichner dient als Name                                                                      |
| `shape`, `description`                | gleichnamige Felder des Elements bzw. der Beziehung                                                |
| `classifier`, `tag`                   | die Listen `classifiers` und `tags`, in der geschriebenen Reihenfolge                              |
| `style "k=v;…"`, `prop "k" "v"`       | Stil und Eigenschaften des Elements oder der Beziehung                                             |
| `a -> b "label"`                      | Beziehung mit ID `a->b` (`a->b#2`, `#3`, … bei Wiederholungen)                                     |
| `pay = a -> b`                        | Beziehung mit expliziter ID `pay`                                                                  |
| `a.http -> b`                         | `http = port` in `a`: die Linie endet an diesem Port, auf dem Rand von `a` (siehe [Ports](#ports)) |
| `group "Build" { … }`                 | eine Gruppe; bei den enthaltenen Elementen wird `group` gesetzt                                    |
| `view v of shop`                      | Ansicht mit den Kindelementen von `shop` als Geltungsbereich                                       |
| `include *`                           | jedes Element im Geltungsbereich; ohne `include` nimmt eine Ansicht `*` auf                        |
| `include **`                          | in `view … of x`: `*`, `x` als Umriss und die Elemente mit einer Linie in `x`                      |
| `include container tag "x"`           | die Elemente im Geltungsbereich dieser Art mit diesem Tag (`kind:container tag:x`)                 |
| `layout …`                            | Algorithmus, Richtung und Abstand der Ansicht (Standard `layered`)                                 |
| `pin a below b`                       | `PinHint` mit Platzierung `Below`                                                                  |
| `pin a at 10, 20 size 120, 60`        | `PinAtHint` mit Position und optionaler Größe (explizite Freiformplatzierung)                      |
| `route a -> b via 1, 2 from … to …`   | `RouteHint`: Knickpunkte, Austritt und Eintritt (0–1 relativ zum Kasten)                           |
| `size a 200, 80`                      | `SizeHint`: Größe des Elements in dieser Ansicht, von jedem Layout beibehalten                     |
| `rotate a 30`                         | `RotateHint`: Drehung um den Mittelpunkt um 30° im Uhrzeigersinn (nur Blattelemente)               |
| `connector "A" a -> b`                | `ConnectorHint`: die Linie als Konnektorpaar, oder als Seitenverbinder an einem Ende               |
| `align a b horizontally`              | `AlignHint` (standardmäßig horizontale Achse)                                                      |
| `order a b c`                         | `OrderHint`                                                                                        |
| `login = scenario "Log in" { … }`     | `model.scenarios[]`: `{ id, name, steps }`; in einem Element ist die ID `shop.login`               |
| `view v of login`                     | `view.scenario`: die Ansicht zeichnet das Szenario als Sequenzdiagramm oder auf den Kästen         |
| `theme dark`                          | `model.theme` (in einer Ansicht: `view.theme`)                                                     |
| `notation er:chen`                    | `view.notation`                                                                                    |
| `theme brand extends dark { … }`      | `model.themes[]`: `{ name, extends?, …keys, nodes? }`                                              |
| `kind phase = process { … }`          | `model.kinds[]`: `{ name, base?, shape?, style?, compartments? }`                                  |
| `attribute "x"` unter einem Element   | eine Zeile im Bereich `attribute` des Elements: `compartments[]`: `{ name, lines }`                |
| `style container { fill "#438dd5" }`  | `model.styles[]`: `{ target: 'elements', kind, tag?, style }`                                      |
| `note n "x" right of a`               | Dekoration `{ kind: 'note', name: 'n', placement: 'right-of' }`                                    |
| `box "x" around a b`                  | Dekoration `{ kind: 'box', around: [a, b] }`                                                       |
| `legend below a`                      | Dekoration `{ kind: 'legend', placement: 'below', reference: a }`                                  |

Der Name einer Art ist keine ID. Kein Element, keine Linie und kein Szenario darf nach einer Art heißen, auf keiner Verschachtelungsebene: nach einer eingebauten Art (`queue`, `decision`, …), `relationship`, `async`, `tag` (das im Selektor einen Tag beginnt), einer Art, die die Datei deklariert, einer Art, mit der ein Element oder eine Linie geschrieben ist, oder dem Alias einer Bibliothek, die die Datei verwendet (`uml`). Jeder solche Konflikt ist ein Fehler am Namen, ebenso eine Linie, die nach einem Element heißt. So bedeutet ein Wort in einem Selektor eine Sache. Die Importer geben einem solchen Element eine andere ID (`queue1`).

Elementarten sind frei wählbare Bezeichner. Jede nicht eingebaute Art wird mit einer Warnung akzeptiert; Bibliotheken ergänzen weitere (siehe unten). Die Art sagt, was ein Element ist: Stilblöcke und Designs wählen danach aus, und der BPMN-Export liest sie. Dreizehn Arten sind eingebaut, die Wörter, die keiner Notation gehören. Jede zeichnet eine eigene Form, die `shape` überschreibt:

| Art                                | Form       | Art            | Form      |
| ---------------------------------- | ---------- | -------------- | --------- |
| `person`                           | `person`   | `start`, `end` | `stadium` |
| `system`, `container`, `component` | `rounded`  | `note`         | `note`    |
| `database`                         | `cylinder` | `group`        | `rect`    |
| `queue`                            | `queue`    | `port`         | `port`    |
| `process`                          | `rounded`  |                |           |
| `decision`                         | `rhombus`  |                |           |

Ein Element mit Kindelementen erscheint unabhängig von seiner Form als Begrenzung um sie, außer es hat einen Inline-`style`, die Form `frame`, `lifeline` oder `looplimit` (eine Schleife, mit ihren Grenzsymbolen darüber und darunter), eine UML-Art, die ihre eigene Zeichnung hat (siehe unten), oder es ist eine `table`, deren Kindelemente alle `row`s sind (eine `er:entity` mit ihren `er:attribute`s): Sie zeichnet sie als Zeilen unter ihrem Namen. Eine Zeile wird von ihrer Tabelle platziert und bemessen; `pin`, `size` oder `rotate` auf einer Zeile und ein `route` für eine Linie zu ihr werden als ignoriert gemeldet, und das Ziehen einer Zeile auf der Zeichenfläche bewirkt nichts. Ein Port an der Tabelle zählt nicht als Kindelement; ein Port an einer Zeile macht die Tabelle zu einem gewöhnlichen Container, da eine Zeile keinen eigenen Rand für ihn hat.

Eine Bibliotheksart mit einer eigenen Zeichnung zeichnet sie in die obere linke Ecke der Begrenzung, mit dem Namen dahinter (die Flagge einer `aws:region`); siehe [libraries.md](libraries.md#elementarten).

Die weiteren Arten von C4 sowie die Arten von UML, BPMN, ER, Flussdiagrammen, AWS und Google Cloud gehören ihren Bibliotheken und werden, wie jede Bibliotheksart, mit dem Alias einer `use`-Zeile geschrieben:

| Bibliothek                 | Elementarten                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                         |
| -------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `use "uml@^1"`             | Classifier: `uml:class`, `uml:interface`, `uml:datatype`, `uml:enumeration`, `uml:signal`, `uml:component`, `uml:object`, `uml:part`, `uml:association`, `uml:collaboration`, `uml:collaborationuse`; Pakete: `uml:package`, `uml:model`, `uml:profile`, `uml:stereotype`; Anmerkungen: `uml:comment`, `uml:constraint`, `uml:generalizationset`; Verteilung: `uml:node`, `uml:device`, `uml:executionenvironment`, `uml:artifact`, `uml:deploymentspec`; Zustandsautomaten: `uml:state`, `uml:region`, `uml:initial`, `uml:final`, `uml:shallowhistory`, `uml:deephistory`, `uml:entrypoint`, `uml:exitpoint`, `uml:junction`, `uml:decision`, `uml:terminate`, `uml:fork`, `uml:join`; Aktivitäten: `uml:activity`, `uml:action`, `uml:callbehavior`, `uml:sendsignal`, `uml:acceptevent`, `uml:accepttime`, `uml:objectnode`, `uml:parameternode`, `uml:inputpin`, `uml:outputpin`, `uml:flowfinal`, `uml:merge`, `uml:partition`, `uml:interruptible`, `uml:structured`, `uml:expansionregion`, `uml:expansionnode`; Anwendungsfälle: `uml:usecase`, `uml:actor` |
| `use "aws@^1"`             | die 302 Dienste von AWS nach Kategorien (`aws:lambda`, `aws:s3`, `aws:dynamodb`, `aws:sqs`, `aws:eks`, …, auf `database`, `queue`, `container` oder `component` aufgebaut) und 445 Ressourcen (`aws:ec2instance`, `aws:s3bucket`, `aws:iamrole`, …, auf der Art ihres Dienstes aufgebaut); weitere Bilder als Formen (`aws:users`, `aws:internetalt1`, …); `aws:service` (Fakt `category`); Gruppen `aws:cloud`, `aws:region`, `aws:availabilityzone`, `aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`, `aws:autoscalinggroup`, … (auf `group` aufgebaut)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                |
| `use "bpmn@^1"`            | `bpmn:task`, `bpmn:usertask`, `bpmn:servicetask`, `bpmn:sendtask`, `bpmn:receivetask`, `bpmn:manualtask`, `bpmn:businessruletask`, `bpmn:scripttask`, `bpmn:subprocess`, `bpmn:transaction`, `bpmn:adhocsubprocess`, `bpmn:eventsubprocess`, `bpmn:callactivity`, `bpmn:start`, `bpmn:catch`, `bpmn:throw`, `bpmn:boundary`, `bpmn:end`, `bpmn:exclusive`, `bpmn:inclusive`, `bpmn:parallel`, `bpmn:complex`, `bpmn:eventbased`, `bpmn:dataobject`, `bpmn:datainput`, `bpmn:dataoutput`, `bpmn:datastore`, `bpmn:message`, `bpmn:annotation`, `bpmn:group`, `bpmn:pool`, `bpmn:lane`, `bpmn:choreographytask`, `bpmn:subchoreography`, `bpmn:callchoreography`, `bpmn:conversation`, `bpmn:subconversation`, `bpmn:callconversation`                                                                                                                                                                                                                                                                                                                                 |
| `use "c4@^1"`              | Container `c4:browserapp`, `c4:mobileapp` (auf `container` aufgebaut); Verteilung `c4:environment`, `c4:node` (Fakt `instances`), `c4:infrastructure`, `c4:instance` (Fakt `of`)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     |
| `use "er@^1"`              | `er:entity`, `er:attribute`, `er:relationship`, `er:associative`, `er:category`, `er:arc`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            |
| `use "gcp@^1"`             | die 205 Produkte von Google Cloud nach Kategorien (`gcp:cloudrun`, `gcp:cloudsql`, `gcp:bigquery`, `gcp:pubsub`, `gcp:gke`, …, auf `database`, `queue`, `container` oder `component` aufgebaut); `gcp:product` (Fakt `category`); Begrenzungen `gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`, `gcp:instancegroup`, `gcp:pod` (auf `group` aufgebaut)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            |
| `use "flowchart@^1" as fc` | `fc:predefined`, `fc:preparation`, `fc:manual`, `fc:auxiliary`, `fc:merge`, `fc:extract`, `fc:collate`, `fc:sort`, `fc:delay` (auf `process` aufgebaut); `fc:data` und, darauf aufgebaut, `fc:document`, `fc:documents`, `fc:manualinput`, `fc:card`, `fc:carddeck`, `fc:cardfile`, `fc:papertape`, `fc:tape`, `fc:drum`, `fc:disk`, `fc:internal`, `fc:stored`, `fc:offline`, `fc:display`; `fc:parallel`, `fc:loop`, `fc:comment`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  |

Die Art, Beziehungsart, Form, das Design oder die Notation einer Bibliothek wird `alias:name` geschrieben, ohne Leerzeichen um den Doppelpunkt (`uml:class`, `-[uml:inherits]->`, `shape c4:database`, `theme acme:corporate`, `notation er:chen`). Ein Punkt verbindet die ID eines Elements (`shop.web`), ein Name sagt also, was er ist. Die alte Schreibweise mit Punkt, `uml.class`, ist ein Fehler, der die neue zeigt, ebenso ein Doppelpunkt, wo ein Element steht (`a -> shop:web`), der den Punkt nennt.

Sie bringen ihre Zeichnung mit: Eine Klasse oder ein Objekt ist ein Kasten mit den Bereichen, die ihre Art erklärt (siehe [Bereiche](#bereiche); der Name eines Objekts unterstrichen), ebenso ein Datentyp, eine Aufzählung, ein Signal und ein Stereotyp, mit ihrem Schlüsselwort darüber («dataType»); `uml:initial` und `uml:junction` sind Punkte, `uml:fork` und `uml:join` sind Balken, gefüllt in der Textfarbe des Designs; `uml:final` ist ein Ring; ein `uml:interface` ist ein Lollipop mit seinem Namen in normaler Schrift darunter; History-Zustände sind Kreise mit H oder H*, ein Austrittspunkt und ein Flussende sind durchgestrichene Kreise, `uml:terminate` ist ein Kreuz; eine Signalsendeaktion hat eine Spitze, eine Ereignisannahmeaktion eine Kerbe, ein Zeitereignis ist eine Sanduhr und eine Verhaltensaufrufaktion hat einen Rechen; Komponente und Artefakt haben ihre Symbole, Geräte, Ausführungsumgebungen und Verteilungsspezifikationen ihre Schlüsselwörter; Pins, Ein- und Austrittspunkte und eine n-äre Assoziation haben ihren Namen darunter; Pools und Lanes sind Swimlanes mit ihrem Namen an der linken Seite, eine Aktivitätspartition eine Swimlane mit dem Namen oben. Ein `uml:comment` ist eine Notiz, die zum Modell gehört und mit `-[uml:annotates]->` mit dem verbunden ist, was sie erklärt; eine `note` einer Ansicht ist eine Bemerkung zu diesem einen Bild. Ein Element einer UML-Art, das andere enthält, wird mit der Zeichnung seiner Art gezeichnet: ein Paket als Ordner mit dem Namen im Reiter, ein Knoten als dreidimensionaler Kasten, ein Zustand als abgerundeter Kasten mit einer Linie unter dem Namen, eine Aktivität als abgerundeter Kasten und ein unterbrechbarer Bereich oder Expansionsbereich als gestrichelter. Jede Flussdiagramm-Art zeichnet ihr Symbol (`fc:tape` eine Bandspule, `fc:parallel` zwei Balken ohne Namen, `fc:comment` ihren Text neben einer Klammer, und eine auf der Zeichenfläche zu ihm gezogene Linie wird als `-[fc:annotates]->` von ihm aus geschrieben) und eine Flussdiagramm-Linienart ihr Zeichen (`-[fc:link]->` einen Zickzack, `-[fc:transport]->` eine doppelte Pfeilspitze). Die Entität der `er`-Bibliothek ist eine Tabelle ihrer Attribute, und ihre Linienarten (`-[er:relates]->`, `-[er:participates]->`, `-[er:subtype]->`) zeichnen die Multiplizität eines Endes als Krähenfuß statt als Text. Da die Operationen des Flussdiagramms auf `process` und seine Medien auf `fc:data` aufbauen, erreichen `style process { … }` und `include fc:data` sie alle. `fc:loop` wird mit seiner Anfangs- und Endbegrenzung um die Schritte gezeichnet, die es wiederholt, und `fc:predefined` ist ein Kasten mit einem Balken an jeder Seite, dessen Kindelemente seine Definition sind. Die Zeichnung richtet sich nach dem Namen der Bibliothek, daher zeichnet auch `u:class` nach `use "uml@^1" as u` eine Klasse. Ein kurzer Name wie `class` ist eine unbekannte Art, mit einer Warnung, die sagt, welche Bibliothek sie hat.

Die BPMN-Arten sind eine je BPMN-Element; was BPMN als Markierung zeichnet, ist ein Fakt, den das Element angibt: `late = bpmn:boundary "2 Tage" on review trigger timer interrupting false`, `review = bpmn:usertask "Prüfen" loop parallel`, `ok -> pay "ja" condition "genehmigt"`. Die Notation wird daraus gezeichnet. `bpmn:event`, `bpmn:gateway` und `bpmn:data` sind die Basen der übrigen, sodass `style bpmn:event { … }` jedes Ereignis erreicht; kein Element ist eine davon. Die Namen vor dieser Version (`bpmn:user_task`, `-[bpmn:message]->`, …) sind Fehler, die zeigen, was jetzt zu schreiben ist; in einer Stilregel, einer Art-Deklaration oder einem View-Selektor nennen sie die Art allein und sagen, wie ihre Elemente jetzt geschrieben werden. Die Pfeilspitzen einer Assoziation sind ihr Fakt `towards` (`none`, `target` oder `both`). `gatewayMarker false` zeichnet ein `bpmn:exclusive` ohne sein X.

Manche Arten haben auch eine eigene Größe, die eine `size`-Zeile der Ansicht überschreibt: Ein Lollipop ist 24 × 24, ein Akteur 48 × 64 und ein Endknoten 32 × 32 (ein Startknoten ist, wie jeder Kreis ohne Namen, ein Punkt von 28 × 28); History-Zustände sind 28 × 28, `uml:decision` und `uml:merge` 40 × 40, ein Pin 12 × 12 und ein Ein- oder Austrittspunkt 16 × 16. Start- und Endknoten, Fork, Join, Verbindungspunkt, `uml:decision`, `uml:merge`, History-Zustand, Terminate, Flussende und Expansionsknoten zeichnen keinen Namen, außer man gibt ihnen einen: `begin = uml:initial` ist ein Punkt, `begin = uml:initial "Start"` ein Punkt mit dem Namen Start.

- Eine als Form geschriebene Art (`a = cylinder "DB"`) oder eine Art in anderer Groß-/Kleinschreibung (`Person`) erzeugt eine Warnung, die die Art nennt, die diese Form zeichnet (`database`), bzw. die gemeinte Art.
- Bei Arten, deren Umriss ihre Bedeutung ist, erzeugt eine `shape` mit dem Umriss einer anderen solchen Art eine Warnung: `style check { shape person }` für `check = decision "In stock?"`. Die Familien sind die Person (`person`, `actor`), die Entscheidung (`rhombus`) sowie Start und Ende (`stadium`, `circle`, `ellipse`). Innerhalb einer Familie ist jede Form erlaubt (ein `start` mit `shape circle`). Eine Art einer eingebauten Bibliothek bringt ihre Zeichnung mit, daher ist ihr Umriss eine eigene Familie, sofern er keiner dieser ist: `style paid { shape person }` für einen `uml:state` erzeugt ebenfalls eine Warnung; eine von der Festplatte gelesene Bibliothek wird noch nicht geprüft. Jede andere Art akzeptiert jede Form.

Eine `person` erscheint als Strichmännchen mit Namen darunter. Da der Name auf der Zeichenfläche steht, verwendet er die Designfarbe `labelText` (`fontColor` eines Stils überschreibt sie; ein Inline-`style` behält das Schwarz von draw.io bei). Die Füllung färbt den Kopf. `style person { fontColor }` im Design färbt den Namen nur, wenn `shape` die Person als gefüllten Kasten zeichnet.

Der Layout-Algorithmus ist `layered` (Standard), `tree`, `grid`, `radial`, `force`, `fixed` oder `sequence` (Erklärungen im [Benutzerhandbuch](guide/layouts.md)). Andere Namen bleiben erhalten, führen aber das Schichtenlayout aus und erzeugen eine Warnung an der `layout`-Zeile.

## Bereiche, Enden und `on`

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

### Bereiche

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

Eine Art des Dokuments erklärt ihre eigenen mit `compartment name` (siehe [eigene Arten](#eigene-arten)), nach denen der Art, auf der sie aufbaut, und eine Art einer Bibliothek mit `compartments` in ihrem Manifest (siehe [libraries.md](libraries.md#elementarten)):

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
- Ein Bereich kann nicht nach einer anderen Klausel (`classifier`, `shape`, `tag`, `description`, `style`, `prop`, `multiplicity`, `on`, `source`, `target`) oder einem Fakt eines Endes (`navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`), nach einem Wort, das eine Anweisung beginnt (`group`, `use`, `model`, `view`, `theme`, `kind`), nach `compartment` oder nach einem Stilschlüssel für Elemente (`fill`, …, die unter [Freiformdiagramme](#freiformdiagramme) aufgeführten Schlüssel sowie `abstract`, `interface`, `aspect`, `horizontal`, `whiteSpace`, `iconBackground`, `side`) heißen, denn jedes liest sich auf einer eigenen Zeile als es selbst. Eine Art, die einen Bereich ihrer Basis erneut erklärt, erhält eine Warnung.
- Eine Linie hat keine Bereiche: das Wort eines Bereichs an einer Linie ist ein Fehler.

### `on`

- `on` nennt ein Element wie ein Linienende: vom innersten Bereich nach außen, vorher oder später deklariert, auf derselben Zeile wie `on`. Es sagt, wozu das Element gehört, nicht, wo es gezeichnet wird: Das tut eine Ansicht. Es kann nicht das Element selbst nennen, nicht, was es enthält, und kein Element, das seinerseits an ihm angeheftet ist. Wird das Element entfernt, geht mit, was an ihm angeheftet ist, und eine Umbenennung schreibt das `on` um. Die Zeilen der Bereiche und `on` gehören zu Elementen, `source` und `target` zu Linien; am jeweils anderen ist jedes ein Fehler.
- Der PlantUML-Import schreibt Klassenmitglieder als `attribute`- und `method`-Zeilen (die eines Objekts als `slot`, die Werte einer Aufzählung als `literal`), Multiplizitäten als Enden und Stereotypen als Klassifikatoren. Der draw.io-Import schreibt die Zeilen eines Klassenkastens (draw.io’s gestapelte Liste mit einem UML-Mitglied, einer Trennlinie oder einem «Schlüsselwort» im Kopf) ebenso, und sein Export schreibt sie als Zeilen zurück. Mitglieder einer Art ohne Bereiche (`class Dev <<device>> { … }`) werden mit einem Hinweis verworfen. Der Klassenkasten von draw.io hat zwei Abschnitte, daher lässt der Export die übrigen Bereiche einer Art weg (`parameter` einer Klasse, `attribute` einer Aufzählung, `behavior` eines Zustands). Der BPMN-Import schreibt das `attachedToRef` eines angehefteten Ereignisses als `on`, und der BPMN-Export schreibt `on` als `attachedToRef` zurück.
- `in` beschreibt [Zugehörigkeit zu Gruppen: `in`](#zugehörigkeit-zu-gruppen-in).
- Die Eigenschaftsschlüssel, die sie ersetzen (`uml.attributes`, `uml.methods`, `uml.sourceMultiplicity`, `uml.targetMultiplicity`, `bpmn.attachedTo` und `bpmn.attachedToRef`), sind Fehler, die die zu schreibende Klausel zeigen.
- Ebenso die BPMN-Schlüssel, die die Arten und Fakten der Bibliothek bpmn ersetzen (`bpmn.type`, `bpmn.loop`, `bpmn.loopType`, `bpmn.eventDefinitions`, `bpmn.parallelMultiple`, `bpmn.isInterrupting`, `bpmn.cancelActivity`, `bpmn.isForCompensation`, `bpmn.triggeredByEvent`, `bpmn.instantiate`, `bpmn.eventGatewayType`, `bpmn.isCollection`, `bpmn.initiatingParticipantRef`, `bpmn.default` sowie an einer Linie `bpmn.isDefault`, `bpmn.condition`, `bpmn.associationDirection`); jeder Fehler zeigt, was zu schreiben ist (`loop parallel`, `trigger timer`, `default true`, `condition "approved"`). Das `bpmn.condition` eines bedingten Ereignisses bleibt eine Eigenschaft: Es ist das, was der Auslöser des Ereignisses benennt. An einer Art der Bibliothek bpmn, die keinen solchen Fakt hat, sagt der Fehler, den Schlüssel zu entfernen, außer bei `bpmn.triggeredByEvent "true"` eines Ad-hoc-Teilprozesses oder einer Transaktion, einem BPMN-Attribut, das kein Fakt hält: Es wird als `prop "bpmn.attr.triggeredByEvent"` behalten, wie es der BPMN-Import tut. Ein behaltenes `bpmn.attr.<name>` ist derselbe Fehler, wo ein Fakt der Art dieses Attribut an ihrem BPMN-Typ sagt (`isInterrupting` eines Startereignisses, `default` eines Gateways, `associationDirection` einer Assoziation), damit ein Fakt nur eine Schreibweise hat, und ein Fehler, wo der Export das Attribut selbst schreibt: aus der Eigenschaft, die der Fehler zeigt (`id` an jedem Element, `processRef` eines Pools, `calledElement` einer Aufrufaktivität, `dataObjectRef` einer Datenobjektreferenz, `messageRef` eines Nachrichtenflusses, außer sein Fakt `message` sagt es), oder aus dem Element selbst (`name`, den der Fehler als Namen oder als Beschriftung der Linie zeigt, `sourceRef` und `targetRef` einer Linie, `categoryValueRef` einer Gruppe, auch als `prop "bpmn.<name>"`). Ein `prop "bpmn.messageRef"` eines Nachrichtenflusses neben seinem Fakt `message` ist ebenfalls ein Fehler. Ein Attribut des BPMN-Schemas (`implementation`, `messageRef`, `startQuantity`…), das der Export aus `prop "bpmn.<name>"` zurückschreibt, hat nur diese Schreibweise, wie der Import sie schreibt (`prop "bpmn.messageRef"` einer Sendeaufgabe), und sein `bpmn.attr.<name>` ist ein Fehler, der sie zeigt. Das Attribut eines Herstellers, eines, dessen Schlüssel ersetzt ist, und eines, das der Export für etwas anderes liest (`messageRef` eines Ereignisses, das seiner Nachrichtendefinition; `isExecutable`, das des Prozesses eines Pools), bleiben `bpmn.attr.<name>`, wie der Import sie behält. Eine Datenassoziation hat in BPMN keinen Namen, daher wird ihre Beschriftung nicht geschrieben. Diese Regeln gelten auch für Elemente von Arten, die aus keiner Bibliothek stammen, nach dem BPMN-Typ, den der Export ihnen gibt (eine `group` und eine darauf deklarierte Art sind eine Gruppe), ohne die Faktenregeln. Der Typ einer einfachen Linie ergibt sich beim Export aus ihren Enden, daher wird ihr `name` in beiden Schreibweisen nur entfernt. Das unpräfixierte `prop "bpmn.isExecutable"` außerhalb eines Pools und das `prop "bpmn.messageRef"` eines Ereignisses ohne Nachrichtenauslöser sind Fehler, die die behaltene Schreibweise zeigen (ein Nachrichtenauslöser ist `trigger message` oder ein `trigger multiple` bzw. `parallelmultiple`, dessen `bpmn.triggers` message oder nichts nennt), oder `trigger message` für ein Ereignis einer bpmn-Art, das keinen Auslöser schreibt.

### Linien an Linien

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

### Die Enden einer Linie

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
- `uml:associates` aus der Bibliothek uml ist eine Assoziation, als einfache Linie gezeichnet. `uml:composes` und `uml:aggregates` sind Assoziationen, deren Quellende auf `composite` bzw. `shared` voreingestellt ist: `a -[uml:composes]-> b` sagt dasselbe wie `a -[uml:associates]-> b source composite`. Die eigenen Fakten einer Linie gehen denen ihrer Art vor, mit einer Warnung, wenn einer der Art einer eingebauten Bibliothek widerspricht (`-[uml:composes]-> … source shared`), und eine Bibliothek gibt die voreingestellten Enden ihrer Arten im `ends` ihres Manifests an (siehe [Bibliotheken](libraries.md#the-manifest)).
- `<->` zeichnet an jedem Ende eine Pfeilspitze und sagt nichts über die Enden; an einer Assoziation sagt `navigable`, welches Ende das andere erreicht.
- `print` schreibt jedes Ende, das etwas sagt, auf eine eigene Zeile unter den Kopf der Linie, seine Fakten in der Reihenfolge der Tabelle.
- Das alte `multiplicity "src" "tgt"` an einer Linie ist ein Fehler, der die zu schreibenden Enden zeigt (`source multiplicity "1" target multiplicity "*"`); seine Werte werden weiter gelesen, sodass die Zeichnung bleibt, bis die Datei korrigiert ist. Ein im Inspektor geändertes Ende schreibt beide Enden an seine Stelle.
- Der draw.io-Import liest eine Linie als `uml:associates` mit Enden, wenn sie eine Raute oder ein Kreuz an einem Ende hat, oder eine Multiplizität in einer Beschriftung an einem ihrer Enden und keine Pfeilspitze außer einer offenen (nummerierte Schritte an den Pfeilen eines Flussdiagramms bleiben Beschriftungen). Eine gefüllte Raute ist `composite`, eine leere `shared`, ein Kreuz `not navigable`, eine offene Pfeilspitze `navigable`, und eine Beschriftung am Ende, auch die eigene der Linie, wie draw.ios UML-Vorlagen sie setzen, ist seine Multiplizität oder sonst seine Rolle. Die Pfeilspitzen, die die Enden lesen, sagen dann die Enden, sodass der eigene Stil der Linie nur die behält, die kein Ende liest (etwa eine klassische, ausgeschrieben, wo draw.io sie standardmäßig zeichnet). Sagt ein Ende später seine Navigierbarkeit oder Aggregation, wo dieser Stil noch eine andere Pfeilspitze oder Füllung setzt, gibt es eine Warnung, denn der eigene Stil der Linie gewinnt. Der draw.io-Export schreibt die Enden als Pfeilspitzen, über den draw.io-Stil einer importierten Linie, und als Beschriftungen an den Enden zurück.
- Der PlantUML-Import liest die Assoziationen eines Klassendiagramms ebenso: `*--`, `o--`, `x--` sowie `-->` und `--` zwischen Klassenkästen (Klassen, Objekten, Datentypen, Aufzählungen, Signalen und Stereotypen) oder mit einer Multiplizität sind `uml:associates` mit Enden.
- Auf einer Seite mit der Entity-Relation-Palette von draw.io liest der Import stattdessen Krähenfüße (`ERmandOne`, `ERone`, `ERzeroToOne`, `ERoneToMany`, `ERzeroToMany`, `ERmany`) und Chens Beschriftungen an den Enden (`1`, `N`, `M`, `(1,1)`) als Multiplizitäten von `er:relates`- und `er:participates`-Linien (siehe [Bibliotheken](libraries.md#eingebaute-bibliotheken)); der Export schreibt keine Beschriftung für eine Multiplizität, die ihr Krähenfuß bereits zeichnet, und zeichnet den Krähenfuß eines seither bearbeiteten Endes neu.

## Ports

Ein Port ist ein Punkt auf dem Rand eines Elements, an dem Linien enden. Er ist ein Kind der eingebauten Art `port` und wird im Rumpf des Elements deklariert, auf dem er sitzt:

```
model {
  api = component "API" {
    http = port
    admin = port "Admin"
  }
  client = container
  client -> api.http "calls"
}
style api.http { side north }
```

- `api.http` nennt den Port wie jedes Kind: als Ende einer Linie, in einem Selektor, einem Stilblock oder einem Hinweis. Als Element hat ein Port die Klauseln eines Elements (einen `classifier` für seinen Typ, Tags, eine Beschreibung). Ein Port außerhalb eines Elements oder mit eigenen Kindern ist ein Fehler.
- Er wird als kleines Quadrat über dem Rand seines Besitzers gezeichnet, mit seinem Namen außen daneben. Der Besitzer bleibt ein Kasten: Ports machen ihn nicht zum Container. Eine Ansicht, die den Besitzer zeichnet, zeichnet auch seine Ports, außer sie schließt sie aus (`exclude api.http`, oder `exclude port` für alle); eine Ansicht, die einen Port nennt (`include api.http`, `include port`), zeichnet seinen Besitzer mit. Ein Port, dessen Besitzer die Ansicht ausschließt oder nur als Umriss eines Nachbarn zeichnet, entfällt, und eine Linie zu ihm geht wie bei jedem Kind zu einem Element, das die Ansicht zeichnet. In einer Sequenz ist ein Port nur dann eine Lebenslinie, wenn ein Schritt ihn nennt; nur in der Ansicht genannt, steht er für die seines Besitzers.
- Wo er sitzt, ist Darstellung, also ein Stilschlüssel: `side` (`north`, `south`, `east` oder `west`) setzt den Port auf diese Seite, und Linien zu ihm verlassen und erreichen ihn dort; ein anderes Wort ist eine Warnung. Ohne `side` sitzt ein Port dort, wo seine erste Linie auf den Besitzer trifft, oder auf der Westseite, wenn er keine Linie hat. `pin api.http at X, Y` (ein Ziehen auf der Zeichenfläche schreibt eines) schiebt ihn entlang seiner `side` an den Punkt, der dort am nächsten liegt, oder ohne `side` an den nächsten Punkt des Rands. Ports auf einer Seite halten Abstand.
- Eine Art, die auf `port` aufbaut, ergibt ebenfalls Ports: `kind socket = port { … }` oder die Art einer Bibliothek, die darauf aufbaut.
- Die Klausel `port http north`, die er ersetzt, ist ein Fehler, der das zu schreibende Kind `http = port` und den Stilblock für seine Seite zeigt.
- Der PlantUML-Import schreibt `port`, `portin` und `portout` in einer Komponente als ihre Ports.

## Zugehörigkeit zu Gruppen: `in`

Manche Gruppen liegen quer zum Baum der Elemente: die Partitionen (Schwimmbahnen) einer Aktivität, ein unterbrechbarer Bereich, eine Generalisierungsmenge. Ein Element oder eine Linie nennt mit `in` die Gruppen, zu denen es gehört, und bleibt, wo es deklariert ist:

```
kind partition = group { shape swimlane }
kind region = group { dashed true }

model {
  finance = partition "Finance"
  logistics = partition "Logistics"
  europe = partition "Europe"
  cancellable = region "Cancellable"

  bill = process "Bill" in finance europe cancellable
  pack = process "Pack" in logistics europe
  bill -> pack in cancellable          // a line is in a group too
}
```

- `in` nennt eine Gruppe oder mehrere, jede vom innersten Bereich nach außen, vorher oder später deklariert, auf derselben Zeile wie `in`. Elemente und Linien können es haben; es ist eine Klausel und wird einmal geschrieben. Auf einer Linie steht es im Kopf, vor den Zeilen `source` und `target` (auf der Zeile eines Endes geschrieben, beendet es dessen Angaben). Nach der ersten Gruppe beendet das Wort einer anderen Klausel oder eine Endangabe (`tag`, `source`, `shared` …), die Zeile eines Bereichs oder ein Text-Fakt die Liste; ein Fakt mit einem Wort oder Namen tut das nicht, daher stehen Fakten vor `in` ([Fakten von Arten](#fakten-von-arten)). Also steht eine so benannte Gruppe der obersten Ebene zuerst, und eine verschachtelte wird mit einem Pfad mit `.` geschrieben (`p.source`) oder steht zuerst, wenn ein Element dort jeden solchen Pfad belegt.
- Eine Gruppe ist ein beliebiges Element außer einem Port, und eine Linie ist nie eine. Die Gruppe kann nicht das Element selbst sein, nicht, was es enthält, und nicht, was es umschließt; eine Gruppe zweimal zu nennen ist eine Warnung. Ein Port ist auch in keiner Gruppe: Er sitzt am Rand seines Besitzers, also gehört `in` an den Besitzer. Wird eine Gruppe entfernt, verlieren ihre Mitglieder sie, und eine Umbenennung schreibt ihr `in` um.
- Wie eine Ansicht eine Gruppe zeichnet, folgt aus ihrer Form. In einer `layered`-Ansicht ist eine als `swimlane` gezeichnete Gruppe eine Bahn: Ihre Mitglieder liegen in ihrem Streifen, und Bahnen liegen quer zum Fluss nebeneinander. Teilen zwei Bahnen ein Mitglied, kreuzen sie sich und bilden ein Raster: Die einen laufen quer zum Fluss, die anderen entlang, wie zweidimensionale Partitionen einer Aktivität. Teilen drei Bahnen je ein Mitglied mit den beiden anderen, können sie kein Raster bilden: Von zwei sich kreuzenden Bahnen, die in dieselbe Richtung liefen, wird die später deklarierte als Kasten um ihre Mitglieder gezeichnet. Eine Gruppe anderer Form wird als Kasten um ihre Mitglieder gezeichnet, wie ein unterbrechbarer Bereich, außer einer Kategoriemenge oder einem exklusiven Bogen, die Linien enthalten (siehe unten). In den Layouts `tree`, `grid`, `radial` und `force` ist jede Gruppe ein Kasten um ihre Mitglieder, in einer `fixed`-Ansicht ebenso jede nicht angeheftete Gruppe; eine Linie zu einer Gruppe endet an ihrem Kasten. Eine Gruppe in einem Container bleibt in ihm.
- `in` ist nicht `group "Build" { … }`, das die darin geschriebenen Deklarationen gruppiert.

Die Lanes und Gruppen von BPMN sind solche Gruppen. Ein Flussknoten gehört zu seinem Pool und sagt, welche Lane ihn aufführt; ein Wechsel in eine andere Lane ändert also eine Klausel, nicht seine ID:

```
use "bpmn@^1" as bpmn

model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales"
    billing = bpmn:lane "Billing"
    review = bpmn:usertask "Review order" loop parallel in sales
    charge = bpmn:servicetask "Charge card" in billing audited
    review -> charge
  }
  audited = bpmn:group "Audited"    // eine Gruppe (ein Kategoriewert) fasst über Lanes und Pools hinweg zusammen
}
```

- Eine `bpmn:lane` besitzt nur ihre untergeordneten Lanes (eine verschachtelte Lane wird in ihrer Lane deklariert). Alles andere, was in einer Lane deklariert ist, ist ein Fehler, der das zu schreibende `in` zeigt.
- BPMN-Import und -Export lesen und schreiben die Mitglieder einer Lane als ihre `flowNodeRef`s und die einer Gruppe als `categoryValueRef` jedes Flusselements darin.
- Eine Mitgliedschaft, die BPMN nicht ausdrücken kann, erhält eine Warnung: eine Lane eines anderen Prozesses als dem, in dem das Element direkt deklariert ist (ein anderer Pool, der Pool um seinen Unterprozess oder eine Lane auf oberster Ebene), zwei Lanes desselben Lane-Sets (`in sales billing`) oder eine Lane und die Lane, die sie enthält.
- Ein automatisches Layout ordnet verschachtelte Lanes noch nicht an: Die äußere Lane wird nicht als Band ihrer untergeordneten Lanes gezeichnet. Eine feste Ansicht und jede importierte Datei zeichnen sie dort, wo sie fixiert sind.

### Kategoriemengen und exklusive Bögen

Zwei Formen werden aus den Linien gezeichnet, die `in` ihnen sind, statt um Elemente herum: eine Kategoriemenge und ein exklusiver Bogen. `er:category` und `er:arc` der er-Bibliothek werden so gezeichnet, und eigene Arten eines Dokuments ebenso:

```
kind specialization = group { shape category }
kind exclusive = group { shape arc }

model {
  customer = system "Customer"
  individual = system "Person"
  company = system "Company"
  byKind = specialization "kind"
  individual -> customer "P" in byKind
  company -> customer "C" in byKind

  account = system "Account"
  owner = exclusive "owner"
  account -> individual "held by" in owner
  account -> company "held by" in owner
}
```

- Eine **Kategoriemenge** (`category`) ist ein Kreis zwischen dem Element, das ihre Linien teilen, und deren anderen Enden. Teilen die Linien ihr Ziel (eine Spezialisierung: `individual -> customer`), ist es der Obertyp, über dem Kreis gezeichnet, die Untertypen darunter. Teilen sie ihre Quelle (eine Vereinigung, die Kategorie des EER: `vehicleOwner -> individual` und `vehicleOwner -> company`), stehen die Obertypen über dem Kreis, der eine Untertyp darunter, und der Kreis zeigt `∪`. Jede Linie verläuft zwischen dem Kreis und ihrem anderen Ende, und eine Linie, der Stiel, verbindet den Kreis mit dem geteilten Element. Das geteilte Element ist dasjenige, auf dem die meisten Linien der Menge enden, ein Ziel vor einer Quelle; eine Linie der Menge, die nicht darauf endet, wird für sich gezeichnet, mit einer Warnung, und eine Menge ohne Linien wird allein gezeichnet, mit einer Warnung. In einer Ansicht, die das geteilte Element weglässt, hat die Menge keinen Stiel, und ihre Linien verlaufen wie geschrieben.
- Der Kreis zeigt `d` für eine disjunkte und `o` für eine überlappende Menge, und der Stiel ist doppelt, wenn die Menge vollständig ist: die Fakten `overlap` und `complete`, die die Art der Menge deklariert, wie `er:category` es tut (`byKind = er:category "kind" complete true overlap overlapping` zeichnet `o` und einen doppelten Stiel). Ein nicht geschriebener Fakt nimmt den Vorgabewert der Art, disjunkt und partiell bei `er:category`. Eine Art, die keinen von beiden deklariert, wie die eigene Art eines Dokuments auf `group` mit `shape category`, zeichnet `d` und einen einfachen Stiel, was die Menge auch angibt (mit einer Warnung, dass sie keinen solchen Fakt hat); für die Zeichen baut man die Art des Dokuments auf `er:category` auf. Der Name der Menge, ihr Diskriminator, steht neben dem Kreis, und die Beschriftung einer Linie ist der Wert des Diskriminators für ihren Untertyp.
- Ein **exklusiver Bogen** (`arc`) wird über seine Linien gezeichnet, nahe dem Element, auf dem sie alle enden, mit einem Punkt auf jeder: Für jede Instanz gilt eine der Linien. Er nimmt im Layout keinen Platz ein, und sein Name wird nicht gezeichnet. Ein Bogen, dessen Linien kein Element teilen oder der nur eine Linie hat, wird nicht gezeichnet, mit einer Warnung.
- Beide enthalten Linien: Ein Element `in` einem von ihnen, eine Linie, die auf einem Bogen endet, und eine Linie `in` der Menge, auf der sie endet, erhalten eine Warnung. Eine Menge oder ein Bogen mit Elementen darin wird als deren Container gezeichnet, mit einer Warnung.
- Eine Linie einer Menge kann an einer Zeile oder einem Port enden: Der Stiel endet dann an der Seite dieser Zeile in ihrer Tabelle oder am Port. Eine Linie einer Menge, die mit `connector` gezeichnet wird, erreicht den Kreis über ihren Konnektor an dem Ende, das die Linien der Menge teilen.
- In einer `fixed`-Ansicht wird eine Linie einer Menge zum Kreis oder von ihm weg geführt, sodass das `to NX, NY` eines `route` auf ihr (in einer Vereinigung, deren Linien am Kreis beginnen, sein `from EX, EY`) relativ zum Kasten des Kreises ist, und der Stiel wird gerade gezeichnet.

## Eigenschaften, die DiaDraw liest

`prop "key" "value"` speichert jeden Schlüssel. `drawio.id` kennzeichnet ein aus draw.io importiertes Element, dessen Aussehen seine Tag-Blöcke, Art-und-Tag-Blöcke, die Blöcke, die es nennen, und sein eigenes `style "…"` sind, und Schlüssel, die mit `bpmn.` beginnen, bewahren BPMN-Details für Import und Export. Darunter, solange die Details eines Auslösers keine Fakten sind: `bpmn.triggers` listet, was ein Ereignis mit `trigger multiple` kombiniert (`"message,timer"`), `bpmn.definitionIds` die IDs seiner Ereignisdefinitionen, und `bpmn.timer`, `bpmn.messageRef` und ähnliche, was jede benennt. Ein Nachrichtenfluss nennt die Nachricht, die er trägt, mit seinem Fakt `message`, wenn das Diagramm die Nachricht zeichnet, und behält sonst `bpmn.messageRef`. `bpmn.element` sagt, welcher BPMN-Typ ein Element war, wenn seine Art für mehrere steht (`"implicitThrowEvent"` für ein `bpmn:throw`, `"dataStore"` für ein `bpmn:datastore`); ein Typ, der die Art nicht sein kann, oder der Schlüssel an einer Art, die nicht aus der Bibliothek bpmn stammt, ist eine Warnung, und der eigene Typ der Art wird geschrieben. `bpmn.multiplicity` bewahrt die Grenzen eines Pools mit `multiple true` als `"min..max"`, wenn sie nicht 2..2 sind (`"0..10"`, `".."` für keine), und `bpmn.attr.<name>` jedes andere Attribut, das so zurückgeschrieben wird, wie es war. Auf einer Zeile aus einer Entity-Relation-Tabelle von draw.io ist `drawio.key` der Text ihrer Schlüsselspalte, wo er mehr sagt als die Fakten der Zeile (ein nummeriertes `FK1`; der Export schreibt ihn, solange er dieselben Fakten wie die Zeile sagt, sonst die Markierungen der Fakten der Zeile, `PK,FK`), `drawio.keyWidth` und `drawio.nameWidth` sind die Breiten ihrer Schlüssel- und Namenszelle; der draw.io-Export schreibt die Zellen der Zeile daraus zurück und gibt einem seit dem Import hinzugefügten Typ die Hälfte der Zeile neben dem Schlüssel, wenn die bewahrte Namensbreite ihm keinen Platz lässt, und sonst mindestens ein Viertel davon. Sie bewahren das draw.io-Aussehen der Zeile; was die Zeile ist (`key true`, `alternate "AK1"`), wird als ihre Fakten geschrieben. Auf einer importierten er-Form folgt ein bewahrter `drawio.style` beim Export dem Element: Unterstreichung, Striche, doppelte Ellipse und doppelte Raute sagen, was das Element angibt. `drawio.derived "1"` kennzeichnet ein Element, das der draw.io-Import für etwas erzeugt hat, das draw.io als Teil einer anderen Form zeichnet (das Startereignis eines Ereignis-Unterprozesses); der draw.io-Export lässt es aus, außer eine Linie führt zu ihm.

## Elementarten aus Bibliotheken

Eine Bibliothek kann Elementarten hinzufügen (`kinds` im Manifest, siehe [libraries.md](libraries.md#elementarten)). Wie bei Formen verwendet ein Dokument dazu den Alias der Bibliothek:

```
use "acme-platform@^1" as acme

model {
  orders = acme:service "Orders" classifier "Go"
  events = acme:topic "Order events"
  jobs = acme:queue "Jobs" {
    worker = component "Worker"
  }
  orders -> events "publishes"
}
```

- Ein Element einer Bibliotheksart wird mit deren Form (Bibliothekszeichnung oder Grundform) und Farben gezeichnet, sofern es kein eigenes `shape` oder `style` setzt. Mit Kindelementen erscheint es wie bei C4-Arten als Begrenzung mit seinen Klassifikatoren in der Beschriftung, ohne solche mit dem Stereotyp der Art (`Jobs [queue]`), und mit der Zeichnung der Art, falls sie eine hat, in der Ecke. Eine als `looplimit` gezeichnete Art erscheint als Schleife um sie, und die Kindelemente einer geschlossenen Art sind ihre Definition, die nur eine Ansicht von ihr zeichnet (siehe `*` unter [Ansichten und Selektoren](#views-and-selectors)).
- Die Art wird wie geschrieben als `acme:topic` gespeichert und bleibt so im Modell und im ausgegebenen Text erhalten.
- Eine Art, deren Alias kein `use` deklariert, erzeugt eine Warnung beim Parsen. Fehlt die Art in der Bibliothek, warnen `diadraw check`, `diadraw render` und der Editor wie bei einer unbekannten Form; das Element erscheint als Kasten in den Standardfarben. In beiden Fällen wird der Text weiterhin in ein Modell übersetzt.
- Bibliotheksarten sind immer qualifiziert und kollidieren daher weder mit eingebauten Arten noch untereinander.
- Bietet eine Bibliothek mehrere Notationen an (`notations` im Manifest), zeichnet eine Ansicht ihre Arten mit `notation alias:name` auf eine andere Weise, etwa `notation er:chen`. Die Notation ändert nur, wie die Arten der Bibliothek in dieser Ansicht gezeichnet werden (Form, Größe, Stilschlüssel und ob die Multiplizitäten einer Linie als Krähenfüße oder als Text erscheinen), nie das Modell; andere Arten bleiben, wie sie sind. Ein Name ohne Alias (`notation chen`) ist ein Fehler, eine Notation, die die Bibliothek nicht hat, eine Warnung. Ohne `notation` zeichnet die Ansicht die Arten so, wie die Bibliothek sie selbst zeichnet. Die `er`-Bibliothek bietet `er:chen` (Attribute als Ovale um ihre Entität, eine binäre Beziehung als Raute), `er:idef1x` (Schlüsselbereich, Punkte mit P und Z, abhängige Entitäten abgerundet) und `er:barker` (Subtypen in einem Supertyp ohne eigene Attribute). Eine solche Notation zeichnet andere Kästen und Linien als das Modell; der draw.io-Export schreibt diese Seiten in der eigenen Zeichnung der Bibliothek. Der draw.io-Import schreibt `notation er:chen` auf eine Seite mit Chens Rauten und Ovalen oder den Spezialisierungskreisen von EER und `notation er:barker` auf eine Seite mit Barkers verschachtelten Subtypen, wenn nichts auf der Seite zu einer anderen Notation gehört; ein Chen-Oval behält seinen Platz aus draw.io als `pin`, und ein EER-Kreis wird eine Kategoriemenge (siehe [Kategoriemengen und exklusive Bögen](#kategoriemengen-und-exklusive-bögen)).
- Eine Bibliotheksform, die angibt, welche Art von Element sie zeichnet (ihr `kind` im Manifest), ist ebenfalls eine Art: `db = team:store "Orders"` zeichnet die Form wie `db = database "Orders"` mit `style db { shape team:store }`. Die Formen der c4-Bibliothek geben keine an: Sie sind Aussehen (`style db { shape c4:database }`), und die Elemente von C4 sind die eingebauten Arten und die eigenen der Bibliothek.
- Eine Bibliotheksart, die die Bibliothek umbenannt hat, ist ein Fehler, der die neue Schreibweise zeigt, und eine, auf der andere nur aufbauen (`bpmn:event`), ein Fehler, der die darauf aufbauenden Arten nennt.

## Fakten von Arten

Eine Bibliotheksart kann Fakten deklarieren: Klauseln, mit denen ihre Elemente (oder Linien) etwas über sich aussagen, etwa was ein Ereignis auslöst oder ob ein Fluss der Standardfluss ist. Ein Fakt wird wie die anderen Klauseln nach der Deklaration geschrieben, als Name und genau ein Wert:

```
use "team-flows@^1" as flow

model {
  buyer = person
  seller = person
  paid = flow:event "Paid" trigger message
  review = flow:task "Review" loop standard
  late = flow:event "2 days" on review trigger timer interrupting false
  done = flow:end "Done"
  deal = flow:exchange "Deal" party buyer party seller initiator buyer
  review -> paid "rework" condition "missing items"
  review -> done default true
}
```

`team-flows` ist das Manifestbeispiel in [libraries.md](libraries.md#fakten).

| Typ des Fakts | Geschrieben als                                      | Beispiel                    |
| ------------- | ---------------------------------------------------- | --------------------------- |
| Werte         | eines der Wörter, die die Art aufzählt               | `trigger message`           |
| `bool`        | `true` oder `false`                                  | `interrupting false`        |
| `text`        | ein Text in Anführungszeichen                        | `condition "missing items"` |
| `element`     | ein Element, benannt wie das Ende einer Linie        | `initiator buyer`           |
| `elements`    | ein Element pro Klausel; die Klausel wird wiederholt | `party buyer party seller`  |

- Das Manifest der Art legt fest, welche Fakten sie hat und welchen Typ sie haben. Ein Element einer Art, die auf einer Bibliotheksart aufbaut (eine deklarierte Art oder eine Bibliotheksform, die eine Art zeichnet), hat auch deren Fakten.
- Eine Linie ohne Art (`->` oder `<->`) hat die Linienfakten der Bibliothek, aus der die Art ihres Quellelements stammt (`plainRelationship` im Manifest). Eine Linie einer Bibliotheksart (`-[flow:message]->`) hat die Fakten dieser Art.
- Ein Fakt, den die Art nicht deklariert, ein Wert, den sie nicht annimmt, ein Wort statt eines Texts (oder umgekehrt) und ein einwertiger Fakt, der zweimal geschrieben ist, sind Warnungen, die aufzählen, was die Art annimmt; das Element wird weiterhin übersetzt, und der erste Wert zählt. Ein Element, das ein Fakt nennt und das im Modell fehlt, ist ein Fehler, ebenso der Name eines Fakts ohne Wert am Zeilenende. Die Fakten einer Bibliothek auf der Festplatte prüfen der Editor, `diadraw check` und `render`.
- Ein nicht gesetzter Fakt hat den Standardwert der Art, falls das Manifest einen angibt.
- Klauseln dürfen auf eigenen Zeilen unter dem Kopf der Deklaration stehen, auch mehrere in einer Zeile (`party buyer party seller`). Eine Zeile, die sich wie eine Anweisung liest, ist eine: `b person "B"` ist eine Deklaration, der das `=` fehlt, ebenso `b person`, wenn die Fakten der Art bekannt sind und keiner `b` ähnelt. Ein Fakt behält beim Bearbeiten seinen Platz, und die Textausgabe schreibt Fakten nach `on` und vor den Tags und `in`.
- Ein Fakt mit einem Wort oder Namen als Wert steht vor einem `in` derselben Zeile, dessen Liste von Gruppen seine Wörter sonst als Gruppen läse: `a = er:attribute "a" key true in g`. Ein Text-Fakt beendet die Liste, wie die Zeile eines Bereichs. Dahinter geschrieben ist er ein Fehler, der das sagt (`` `key` is a fact of er:attribute: write it before `in` ``). Auf einer Linie steht ein Fakt im Kopf oder auf einer eigenen Zeile, nicht nach `source` oder `target`, deren Angaben bis zum Zeilenende reichen (`` `identifying` is a fact of the line: write it before `source`, or on a line of its own ``). Eine Bearbeitung, die einen Fakt hinzufügt, setzt ihn vor das `in`, und die Vervollständigung bietet nach `in` keine Fakten an.
- Ein Text-Fakt liest sich wie die Zeile eines Bereichs (`alternate "AK1"`). An einem Element ist er der Fakt, wenn die Art einen Fakt dieses Namens deklariert; sonst die Zeile des Bereichs, wenn die Art diesen Bereich hat, einen eigenen oder den einer Bibliothek, die der Host übergab; sonst ein Fakt, wenn die Art Fakten deklariert. So ist ein vertipptes `alternat "AK1"` eine Warnung, die `did you mean alternate?` fragt und auch die Bereiche der Art nennt. Die Art einer Bibliothek, die der Parser nicht bekam (eine Anbindung, die ohne die Bibliotheken ihres Hosts parst), behält die Zeile des Bereichs. Eine Linie hat keine Bereiche, dort ist er also ein Fakt, außer das Wort ist das eines Bereichs und kein Fakt der Linie: Das ist der Fehler, der sagt, dass Bereiche zu Elementen gehören. Eine Bibliothek gibt einer Art nie einen Fakt und einen Bereich desselben Namens, die Arten mitgezählt, auf denen sie aufbaut, und eine Art des Dokuments, die einen Bereich mit dem Namen eines Fakts ihrer Basis deklariert, ist eine Warnung.
- Fakten sind kein Aussehen: Kein Fakt darf den Namen eines Stilschlüssels tragen, ob für Elemente oder für Linien, und ein Stilschlüssel als Klausel (`fill "#fde68a"` oder `fill` allein) ist der Fehler, der zu einer Stilregel rät.
- Ein Fakt wird als Klausel geschrieben, nicht als Eigenschaft: `prop "trigger" "timer"` bei einer Art einer eingebauten Bibliothek, die `trigger` deklariert, ist eine Warnung, die die Klausel zeigt.
- Ein Elementfakt nennt ein Element vom innersten Bereich nach außen, wie `on`. Umbenennen schreibt den Fakt um, Entfernen nimmt das Element aus dem Fakt. Das gilt auch für eine Bibliothek auf der Festplatte, wenn der Host dem Parser seine Bibliotheken übergibt, wie es die Editoren, der Sprachserver, MCP und die CLI tun.
- Der Inspektor zeigt die Fakten im Feld _Facts_, eine Klausel `name value` pro Zeile, darunter was die Art deklariert, und unter dem Feld _Facts_ eines Elements ein Auswahlmenü für jeden Fakt seiner Art, der ein Element nennt, das die Zeile dieses Fakts setzt: die anderen Elemente, oder für das `of` einer `c4:instance` die Systeme, Container, Datenbanken und Warteschlangen (die Arten, von denen sie eine Instanz sein kann). Die Vervollständigung nach `of` (oder dem Namen eines anderen solchen Fakts) bietet dieselben Elemente an.
- Im Modell-JSON ist `facts` eines Elements oder einer Linie eine Liste von `{ "name", "values", "valueKind" }`; `valueKind` ist `text` oder `element` und fehlt bei einem Wort.

## Verweise

Die ID einer Beziehung ergibt sich aus ihren Endpunkten, sofern sie keinen Namen hat. Abgeleitete IDs folgen der Kante: Wird ein Endpunkt verschoben, ändert sich die ID; beim Löschen der ersten von zwei parallelen Kanten wird aus `a->b#2` die ID `a->b`. Eine Route nennt eine Linie über ihre Enden, `route a -> b #2`, nie über ihre abgeleitete ID: Benennst du ein Element um, werden die Enden auch dort umbenannt, und beim Neuverbinden einer Linie auf der Zeichenfläche werden die Enden ihrer Route umgeschrieben. Gibst du der Kante einen Namen, etwa `pay = a -> b`, behält sie die ID `pay` dauerhaft, auch bei geänderten Endpunkten oder neuer Reihenfolge. `route pay …` gilt weiterhin (wann du eine Kante benennen solltest, erklärt der Abschnitt [Beziehungs-IDs](guide/relationships.md#beziehungs-ids) im Benutzerhandbuch). Der Name gilt unverändert, unabhängig vom Deklarationsort der Beziehung; der Pfad des umgebenden Elements wird nicht vorangestellt. Unter Beziehungen muss er eindeutig sein, darf aber dem Namen eines Elements entsprechen. Das Benennen einer Kante verschiebt die abgeleiteten IDs der anderen nicht. `print` schreibt eine als Name zulässige ID als `name = …`. Nicht als Name zulässige IDs (etwa aus JSON) lassen sich nicht schreiben und werden beim Einlesen erneut abgeleitet.

Ein punktgetrennter Verweis wird vom innersten Geltungsbereich nach außen aufgelöst: Innerhalb von `shop { … }` bedeutet `web` also `shop.web`; `shop.web` funktioniert überall. Ansichtsselektoren und Hinweise werden auf dieselbe Weise relativ zum Geltungsbereich der Ansicht aufgelöst. `view checkout of shop { pin db below web }` und `view checkout of shop { route web -> db … }` sind deshalb gültig. Ein Port ist ein Kind, also nennt `api.http` den Port `http` von `api` wie jedes Kind.

## Diagnosen

Beim Parsen werden keine Ausnahmen ausgelöst. Der Parser erholt sich selbstständig von Syntaxfehlern: Eine nicht lesbare Anweisung wird markiert. Die Eingabe wird bis zum Ende ihres Blocks oder bis zur nächsten Zeile übersprungen, die dort eine gültige Anweisung beginnt. Der Rest der Datei kann somit weiterhin in ein Modell übersetzt werden. Eine Zeile, die innerhalb eines Blocks eine Anweisung der obersten Ebene beginnt (`view v {`, `style …`), beendet diesen Block. Eine fehlende `}` kostet so nur eine Meldung, und der nächste Block wird weiterhin gelesen.

Jeder Syntaxfehler nennt, was der Parser erwartet und was er gefunden hat (`Expected an element kind after =, such as container, found "}"`). Übersprungene Eingabe wird einmal und vollständig zitiert (`Unexpected text "Handles orders"`). Eine Zeile erhält einen Syntaxfehler, für ihren ersten Fehler. Gewohnheiten aus anderen Sprachen bekommen einen Hinweis: ein Doppelpunkt vor einer Beschriftung, `#`-Kommentare, `fill #fff` und `fill:` in Stilblöcken, Kommas in Listen, `person a "A"` statt `a = person "A"`, `classifier` oder `technology` statt `classifier`, ein Bindestrich in einem Namen, die Pfeile `<-` und `--`, `a -> b -> c`, `a -> b` außerhalb von `model`, ein Ansichtstitel, `layout layered right` und mit `end` abgeschlossene Rahmen.

Modellfehler stammen aus den Kernoperationen und der Auflösung von Verweisen. Sie werden an der betroffenen Textstelle gemeldet: unbekannte Elemente (mit dem Element, das ein Name vermutlich falsch schreibt, oder mit der Angabe, wie es zu deklarieren ist), unbekannte Beziehungen in `route` und `connector`, doppelte IDs, ein Port außerhalb eines Elements oder mit eigenen Kindern, die entfernte Klausel `port http north` (der Fehler zeigt das zu schreibende Kind und seinen Stilblock) sowie ungültige `use`-Namen, wiederholte Aliase oder ein Alias `tag` oder `relationship`.

Warnungen gibt es für Zeilen, die sonst nichts oder etwas anderes bewirken würden, als sie besagen:

- eine unbekannte Elementart (mit der vermutlich gemeinten Art oder der Art, die eine als Art verwendete Form zeichnet), eine Bibliotheksart ohne zugehörige `use`-Aliasdeklaration und eine `shape`, die ihrer Art widerspricht;
- ein Stilschlüssel nahe an einem bekannten, ein Wort, wo ein Stilschlüssel eine Zahl erwartet, ein Stilblock für eine Art, die kein Element hat, eine `side` eines Ports, die nicht `north`, `south`, `east` oder `west` ist, und eine `side` in einem Block für ein Element oder eine Art, die kein Port ist;
- `classifier`, `description`, `shape` oder `style` zweimal an einer Deklaration sowie `layout`, `theme` oder `notation` zweimal in einer Ansicht (der letzte Eintrag gilt);
- eine `notation` einer Ansicht, deren Alias kein `use` deklariert, oder eine Notation, die ihre Bibliothek nicht hat;
- ein Teilnehmer, den eine Sequenzansicht ausschließt, `autonumber` in einer Ansicht, die kein Szenario zeichnet, und in einer Ansicht, die ihr Szenario auf den Kästen zeichnet, `autonumber` (dort wird immer nummeriert), ein `connector` oder eine `route` sowie jede Nachricht mit einem Ende, das die Ansicht nicht zeichnet;
- eine Ansicht mit Geltungsbereich, die nichts zeigen kann;
- ein geschlossenes Element mit Kindelementen (ein vordefinierter Prozess), in das keine Ansicht hineinzeichnet (keine `view … of` es und keine Ansicht, die einen Schritt darin nennt), und eine Linie zwischen einer `fc:loop` und einem Schritt in ihr;
- ein zweiter `connector` für eine Linie in einer Ansicht (der letzte gilt), eine `route` für eine Linie, die die Ansicht als Konnektoren zeichnet, ein Konnektor mit leerer Beschriftung oder mit einer Beschriftung, die schon Linien zu anderen Elementen tragen, ein Konnektor, den die Ansicht nicht zeichnen kann, und einer an einer Linie, die an einer Linie endet (siehe [Konnektoren](#konnektoren));
- `shape` oder `description` an einer Beziehung (ignoriert).

Zeilen und Spalten beginnen bei 1. Spalten zählen wie in Editoren UTF-16-Codeeinheiten. `diadraw check file.draw` gibt Diagnosen als `file:line:column: error|warning: message` aus.

## Regeln für den Wechsel zwischen Modell und Text

1. **Verlustfreies Parsen.** Der Baum behält Kommentare und Leerraum bei.
2. **Semantische Änderungen werden zu gezielten Textänderungen.** Hinzufügen, Umbenennen oder Neuverbinden auf der Zeichenfläche ändert den kleinstmöglichen Textabschnitt an der richtigen Stelle. Beim Neuverbinden wird nur der verschobene Endpunkt ersetzt, und zwar durch den kürzesten Verweis, der vom Deklarationsort der Beziehung aus das neue Element erreicht. Außerdem wird jede `route` der Linie mit ihren neuen Enden geschrieben (eine benannte Beziehung behält ihre ID und ihre `route name`; abgeleitete IDs werden neu bestimmt, weshalb parallele Kanten neu nummeriert werden können; siehe [Benutzerhandbuch](guide/relationships.md#eine-linie-neu-verbinden)). Änderst du im Inspektor die Eigenschaften eines Elements (Art, Name, `classifier`, `shape`, `tag`, `description`, `style`, `prop`), werden nur geänderte Klauseln angepasst: Ein geänderter Wert wird an Ort und Stelle ersetzt, ein geleerter gelöscht und ein neuer nach der letzten Klausel der Deklaration angehängt. Kommentare, Klauselreihenfolge und Elementinhalt bleiben erhalten (siehe [Benutzerhandbuch](guide/element-properties.md)). Beschriftung, `classifier`, Pfeil, `tag`, `style` und `prop` einer Beziehung werden genauso bearbeitet. Ein neuer Name steht als `name = ` vor der Linie (oder wird samt diesem Präfix entfernt). Jede `route` der Linie folgt: Ein neuer Name wird in die Route geschrieben, und eine Route über einen entfernten Namen wird über die Enden der Linie geschrieben. Auf der Zeichenfläche bearbeitete Stilblöcke und Designs funktionieren ebenso, Eintrag für Eintrag: Geänderte Werte werden an Ort und Stelle ersetzt, Einträge entfernter Schlüssel gelöscht und neue Schlüssel am Blockende angehängt. Neue Blöcke und Designanweisungen stehen neben den anderen ihrer Art (siehe [Handbuch](guide/styles-and-themes.md)). Im Schritte-Panel bearbeitete Schritte eines Szenarios ändern nur die Zeilen der betroffenen Schritte: Ein geänderter Schritt wird in seiner Zeile neu geschrieben, Einrückung und ein Kommentar am Zeilenende bleiben; ein neuer Schritt steht in einer eigenen Zeile, und ein verschobener Schritt nimmt die Kommentare über ihm mit. Steht nicht jeder Schritt des Blocks in einer eigenen Zeile (etwa ein einzeiliger Rahmen oder ein Blockkommentar), wird der Block ohne die Kommentare darin neu geschrieben, und die App sagt das (siehe [Handbuch](../../guide/scenario-steps.md)).
3. **Geometrische Änderungen werden zu Hinweisen statt zu Koordinaten.** Ziehen schreibt `pin`, `align` oder `order`.
4. **Auch Freiformobjekte stehen im Text.** Notizen, Texte, Rahmen und Legenden sind Objekte der Ansicht (`note`, `text`, `box`, `legend`; siehe [Notizen und Dekorationen](#notizen-und-dekorationen)).
5. **Import statt Syntaxkompatibilität.** PlantUML, Mermaid, Structurizr und draw.io werden in das Modell importiert; ihre Syntax wird nicht nativ geparst.

## Stolperfallen für Structurizr-Nutzer

- **`*` und `**`.** In einer `view … of shop` ist `include *` nur die Kindelemente des Shops. `include **` fügt den Shop als Umriss um sie hinzu und die Elemente außerhalb, die eine Linie zu oder von irgendetwas darin haben. Der zweite Stern bedeutet die Nachbarn, keine tiefere Ebene.
- **Ein benachbartes System ist kein einzelner Kasten.** Structurizr zeichnet ein System neben einer Container-Ansicht als einen Kasten. DiaDraw zeichnet den Nachbarn, den die Linie erreicht, etwa einen Container, in einem Umriss seines Systems.
- **`softwareSystem` ist `system`.** Die eingebauten Arten sind `person`, `system`, `container` und `component`, daneben `database` und `queue`; die [c4-Bibliothek](libraries.md) ergänzt weitere.
- **`technology` ist ein Classifier.** `container "API" classifier "Go"` schreibt, was Structurizr Technologie nennt, an Elementen wie an Linien, und ein Element kann mehrere haben.
- **Formen sind Arten.** Die Structurizr-Stile `cylinder` und `pipe` sind die Arten `database` und `queue`: `db = database "Orders"` statt eines Stils an einem getaggten Container.
- **Instanzen erben ihre Linien in der Ansicht.** Eine `c4:instance` übernimmt die Linien dessen, wovon sie `of` ist, gezeichnet zwischen den Instanzen in einer `c4:environment`; es gibt nichts zu kopieren, und eine zwischen zwei Instanzen geschriebene Linie wird anstelle der übernommenen gezeichnet.

Der Structurizr-Import (siehe [Architektur](architecture.md#integrations)) schreibt all das für dich, mit `include *` und den einzeln genannten Nachbarn.

## Offene Punkte

Offene Arbeiten an der DSL und ihrer Bearbeitung über die Zeichenfläche stehen im [Backlog](backlog.md#dsl).

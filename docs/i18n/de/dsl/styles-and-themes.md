# Stile und Designs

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
- Selektoren: `*` (alle Elemente), eine Art (`container`), die ID eines Elements (`shop.db`), `tag "…"`, Art oder Element und Tag (`container tag "legacy"`), `relationship`, eine Beziehungsart danach (`relationship async`, `relationship uml:inherits`) sowie `relationship` oder eine Beziehungsart mit Tag (`relationship async tag "legacy"`). Im Selektor sind `relationship` und `tag` Schlüsselwörter. Keine Art, kein Element, keine Linie, kein Szenario und kein Bibliotheksalias darf deshalb einen dieser Namen tragen, und `include` und `exclude` lesen `tag` ebenso. Ein Wort bedeutet eine Sache, denn der Name einer Art ist keine ID (siehe [Semantik](semantics.md)): Der Name einer Art wählt diese Art und jede Art, die auf ihr aufbaut (`style container` erreicht `kind store = container`, `style bpmn:task` die Benutzeraufgaben), und jeder andere Name wählt das eine Element, die eine Linie oder das eine Szenario mit diesem Namen. Wird das Element umbenannt, ändert sich der Selektor mit. Eine Umbenennung, die sich nicht rückgängig machen ließe, wird abgelehnt: auf den Namen eines Blocks, den kein Element als Art verwendet, oder auf eine verwendete Art, während ein Block das Element nennt. `include` und `exclude` einer Ansicht akzeptieren dieselben Elementselektoren (siehe [Ansichten und Selektoren](views-and-scenarios.md#ansichten-und-selektoren)). Eine Art, die weder eingebaut ist noch aus einer verwendeten Bibliothek stammt und an keinem Element vorkommt, erzeugt eine Warnung, da der Block auf nichts wirkt.
- Jede Blockzeile hat die Form `key value`. Die Schlüssel entsprechen denen des Inline-Stils `style "…"` (siehe oben; unbekannte Schlüssel bleiben erhalten). Ein Wert ist eine Zeichenkette, eine Zahl, ein Wort oder ein punktgetrennter Name. `true` und `false` werden wie bei draw.io als `1` und `0` gespeichert.
- `shape` in einem Elementblock gibt die Umrissform wie eine `shape`-Klausel an: eine Grundform oder `alias:shape` (`style container { shape cylinder }`). Das eigene `shape` des Elements hat Vorrang, die Form seiner Art nicht. In einem `relationship`-Block wird es mit einer Warnung ignoriert.
- Rangfolge, beginnend mit der niedrigsten Priorität: Design, Aussehen einer deklarierten Art, `*`-Blöcke, Art-Blöcke, Tag-Blöcke, kombinierte Art-und-Tag-Blöcke, Blöcke, die das Element nennen, und solche mit zusätzlichem Tag (innerhalb einer Stufe gewinnt der spätere Block), schließlich das eigene `style "…"` eines draw.io-Imports. Für ein aus draw.io importiertes Objekt sind die Stufen ab den Tag-Blöcken sein eigener draw.io-Stil. Die `notation` einer Ansicht ändert in dieser Ansicht das Aussehen einer Bibliotheksart auf der Stufe des Aussehens einer Art: über dem Design, unter jedem Stilblock. Eine `c4:instance`, die als ein anderes Element gezeichnet wird, wird wie dieses Element gestaltet und dann ab der Stufe der Art von ihren eigenen Blöcken (zuerst eine an ihr deklarierte Art, also über den `*`-Blöcken). Für eine Beziehung: Design, `relationship`-Blöcke, die Zeichnung ihrer Art, in der Notation der Ansicht, wenn sie eine hat (ein Block für alle Linien lässt das Dreieck einer Vererbung also stehen), Art-Blöcke, Tag-Blöcke, Art-und-Tag-Blöcke, Blöcke, die die Linie nennen, dann das eigene `style "…"` eines draw.io-Imports.
- Ein `style`-Block ändert nur das, was er setzt: Das Element behält die übrigen Designfarben und seine fette Beschriftung. Der eigene Stil eines importierten Objekts (seine Tag-Blöcke, Art-und-Tag-Blöcke, die Blöcke, die es nennen, und sein `style "…"`) verwendet für ausgelassene Angaben weiterhin das Aussehen von draw.io (weiße Füllung, schwarze Kontur). Blöcke für eine Art mit Kindelementen gestalten deren Begrenzung (`fill`, `stroke`, `strokeWidth`, `dashed`, `rounded`, `fontColor`); die Ecken eines Rahmens sind abgerundet, außer `rounded` ist `false`, oder die Art zeichnet ein Symbol in die Ecke und `rounded` ist nicht gesetzt.
- `style` und `theme` sind Anweisungen der obersten Ebene; `theme` darf auch in einer Ansicht stehen. In `model { … }` bleiben sie gewöhnliche Namen. `style "…"` an einem aus draw.io importierten Objekt ist sein eigener Stil.
- `print` schreibt zuerst die Designdeklarationen, dann das gewählte Design und schließlich die Blöcke in ihrer Reihenfolge, mit einem `key value` pro Zeile.

## Eigene Designs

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
- Auch Bibliotheken liefern Designs (siehe [Bibliotheken](../libraries.md#das-manifest)): Mit `use "acme-brand@^1" as acme` wählt `theme acme:corporate` eines davon, und `theme mine extends acme:corporate { … }` baut darauf auf.
- Unbekannte Schlüssel und `extends`-Ziele, doppelte Namen, Namen eingebauter Designs und `extends`-Zyklen werden gemeldet. Ein nicht auflösbares Design wird als `default` gezeichnet.

## Eigene Arten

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
- `compartment name` erklärt einen Bereich, den ihre Elemente zeichnen, in der geschriebenen Reihenfolge, nach denen ihrer Basis (siehe [Bereiche](compartments-and-ends.md#bereiche)). Ihre Elemente fügen ihm mit seinem Namen Zeilen hinzu: `compartment risk` erlaubt `req = requirement "Login" risk "high"`. Ein Element mit Bereichszeilen nennt seine Klassifikatoren über seinem Namen, wie eine Klasse; bei einer Bibliotheksart, die ihre Beschriftung unter den Namen zeichnet ([`kindLabel`](../libraries.md#elementarten)), zeichnet es diese Beschriftung daher nicht mehr. Eine als `table` oder `row` gezeichnete Art nimmt keine Bereichszeilen auf (ihre Zeilen sind Elemente in ihr): Ein Bereich an ihr ist eine Warnung, eine Zeile darin ein Fehler.
- Die übrigen Schlüssel sind die eines Stilblocks. Sie werden über das Design gezeichnet (einschließlich `style phase { … }` eines Designs), und die Stilblöcke des Dokuments über sie. Die Schlüssel einer Art haben Vorrang vor denen ihrer Basis.
- Eine Art baut auf ihrer Basis auf, daher wählt ein Stilblock oder Selektor für eine Art auch die Arten, die auf ihr aufbauen: `style process { … }` und `include process` erreichen die Phasen. Von zwei Blöcken für Arten einer Kette gewinnt der für die nähere Art: `style phase` vor `style process`.
- `print` schreibt Deklarationen nach den Designs und vor den Stilblöcken. Eingebaute und doppelte Namen, Basen, die keine Arten sind, und Arten, die eine Art von sich selbst sind, werden gemeldet.

## Beziehungsarten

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
- Die uml-Bibliothek hat `associates`, `connects`, `inherits`, `realizes`, `substitutes`, `binds`, `composes`, `aggregates`, `depends`, `requires`, `provides`, `imports`, `merges`, `applies`, `deploys`, `manifests`, `flows`, `extension`, `extends`, `includes`, `annotates`, `transition`, `controlflow`, `objectflow` und `interrupts`, die bpmn-Bibliothek `messageflow`, `association`, `dataassociation` und `conversationlink`, die flowchart-Bibliothek `transport`, `link`, `deferred`, `jump` und `annotates`. Bibliotheken deklarieren eigene unter `relationships` in ihrem Manifest (siehe [Bibliotheken](../libraries.md#das-manifest)).
- Die Schlüsselwort-Abhängigkeiten der uml-Bibliothek schreiben ihr Schlüsselwort an die Linie: `-[uml:imports]->` zeichnet «import», wie `-[uml:includes]->` «include» und `-[uml:deploys]->` «deploy» zeichnen. Ein `classifier` an der Linie folgt dem Schlüsselwort (`-[uml:merges]-> classifier "deep"` zeichnet «merge, deep»); ein anderes Schlüsselwort schreibt man als `uml:depends` mit diesem Klassifikator, ein privater Import ist also `-[uml:depends]-> classifier "access"`. Eine unterbrechende Kante (`uml:interrupts`) hat einen Blitz in ihrer Mitte.
- `kind name = relationship { … }` deklariert eine eigene Beziehungsart; `kind name = async`, `= uml:depends` oder `= weak` baut auf einer anderen auf. Die Schlüssel sind die eines `relationship`-Stilblocks und werden über die Zeichnung der Basis gezeichnet. Eine Beziehungsart hat kein `shape`.
- Ein Stilblock für eine Beziehungsart beginnt mit `relationship` (`style relationship uml:inherits { … }`), und der Block einer Art erreicht die Arten, die auf ihr aufbauen: `style relationship async` gestaltet auch `ping`, unter dem eigenen Block von `ping`. Das bloße `style async` ist ein Fehler, der diese Schreibweise zeigt, und eine Beziehungsart einer Bibliothek, die diese Bibliothek nicht hat, ist eine Warnung mit der nächstliegenden. Der Name einer Linie bleibt ein bloßer Selektor (`style calls { … }`).
- Eine unbekannte Art erzeugt eine Warnung, ebenso eine Elementart in einem Pfeil oder eine Beziehungsart an einem Element. Eine Bibliotheksart, die ihre Bibliothek nicht hat, ist eine Warnung, sobald die Bibliothek aufgelöst ist.
- Tags bleiben freie Bezeichnungen: Sie stehen nicht mehr für die Bedeutung einer Linie.
- `print` schreibt `->>` für `async`, `-[art]->` für andere Arten und `->` ohne Art.

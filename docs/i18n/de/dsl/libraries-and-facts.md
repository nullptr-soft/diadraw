# Eigenschaften, Arten aus Bibliotheken und Fakten von Arten

## Eigenschaften, die DiaDraw liest

`prop "key" "value"` speichert jeden Schlüssel. `drawio.id` kennzeichnet ein aus draw.io importiertes Element, dessen Aussehen seine Tag-Blöcke, Art-und-Tag-Blöcke, die Blöcke, die es nennen, und sein eigenes `style "…"` sind, und Schlüssel, die mit `bpmn.` beginnen, bewahren BPMN-Details für Import und Export. Darunter, solange die Details eines Auslösers keine Fakten sind: `bpmn.triggers` listet, was ein Ereignis mit `trigger multiple` kombiniert (`"message,timer"`), `bpmn.definitionIds` die IDs seiner Ereignisdefinitionen, und `bpmn.timer`, `bpmn.messageRef` und ähnliche, was jede benennt. Ein Nachrichtenfluss nennt die Nachricht, die er trägt, mit seinem Fakt `message`, wenn das Diagramm die Nachricht zeichnet, und behält sonst `bpmn.messageRef`. `bpmn.element` sagt, welcher BPMN-Typ ein Element war, wenn seine Art für mehrere steht (`"implicitThrowEvent"` für ein `bpmn:throw`, `"dataStore"` für ein `bpmn:datastore`); ein Typ, der die Art nicht sein kann, oder der Schlüssel an einer Art, die nicht aus der Bibliothek bpmn stammt, ist eine Warnung, und der eigene Typ der Art wird geschrieben. `bpmn.multiplicity` bewahrt die Grenzen eines Pools mit `multiple true` als `"min..max"`, wenn sie nicht 2..2 sind (`"0..10"`, `".."` für keine), und `bpmn.attr.<name>` jedes andere Attribut, das so zurückgeschrieben wird, wie es war. Auf einer Zeile aus einer Entity-Relation-Tabelle von draw.io ist `drawio.key` der Text ihrer Schlüsselspalte, wo er mehr sagt als die Fakten der Zeile (ein nummeriertes `FK1`; der Export schreibt ihn, solange er dieselben Fakten wie die Zeile sagt, sonst die Markierungen der Fakten der Zeile, `PK,FK`), `drawio.keyWidth` und `drawio.nameWidth` sind die Breiten ihrer Schlüssel- und Namenszelle; der draw.io-Export schreibt die Zellen der Zeile daraus zurück und gibt einem seit dem Import hinzugefügten Typ die Hälfte der Zeile neben dem Schlüssel, wenn die bewahrte Namensbreite ihm keinen Platz lässt, und sonst mindestens ein Viertel davon. Sie bewahren das draw.io-Aussehen der Zeile; was die Zeile ist (`key true`, `alternate "AK1"`), wird als ihre Fakten geschrieben. Auf einer importierten er-Form folgt ein bewahrter `drawio.style` beim Export dem Element: Unterstreichung, Striche, doppelte Ellipse und doppelte Raute sagen, was das Element angibt. `drawio.derived "1"` kennzeichnet ein Element, das der draw.io-Import für etwas erzeugt hat, das draw.io als Teil einer anderen Form zeichnet (das Startereignis eines Ereignis-Unterprozesses); der draw.io-Export lässt es aus, außer eine Linie führt zu ihm.

## Elementarten aus Bibliotheken

Eine Bibliothek kann Elementarten hinzufügen (`kinds` im Manifest, siehe [libraries.md](../libraries.md#elementarten)). Wie bei Formen verwendet ein Dokument dazu den Alias der Bibliothek:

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

- Ein Element einer Bibliotheksart wird mit deren Form (Bibliothekszeichnung oder Grundform) und Farben gezeichnet, sofern es kein eigenes `shape` oder `style` setzt. Mit Kindelementen erscheint es wie bei C4-Arten als Begrenzung mit seinen Klassifikatoren in der Beschriftung, ohne solche mit dem Stereotyp der Art (`Jobs [queue]`), und mit der Zeichnung der Art, falls sie eine hat, in der Ecke. Eine als `looplimit` gezeichnete Art erscheint als Schleife um sie, und die Kindelemente einer geschlossenen Art sind ihre Definition, die nur eine Ansicht von ihr zeichnet (siehe `*` unter [Ansichten und Selektoren](views-and-scenarios.md#ansichten-und-selektoren)).
- Die Art wird wie geschrieben als `acme:topic` gespeichert und bleibt so im Modell und im ausgegebenen Text erhalten.
- Eine Art, deren Alias kein `use` deklariert, erzeugt eine Warnung beim Parsen. Fehlt die Art in der Bibliothek, warnen `diadraw check`, `diadraw render` und der Editor wie bei einer unbekannten Form; das Element erscheint als Kasten in den Standardfarben. In beiden Fällen wird der Text weiterhin in ein Modell übersetzt.
- Bibliotheksarten sind immer qualifiziert und kollidieren daher weder mit eingebauten Arten noch untereinander.
- Bietet eine Bibliothek mehrere Notationen an (`notations` im Manifest), zeichnet eine Ansicht ihre Arten mit `notation alias:name` auf eine andere Weise, etwa `notation er:chen`. Die Notation ändert nur, wie die Arten der Bibliothek in dieser Ansicht gezeichnet werden (Form, Größe, Stilschlüssel und ob die Multiplizitäten einer Linie als Krähenfüße oder als Text erscheinen), nie das Modell; andere Arten bleiben, wie sie sind. Ein Name ohne Alias (`notation chen`) ist ein Fehler, eine Notation, die die Bibliothek nicht hat, eine Warnung. Ohne `notation` zeichnet die Ansicht die Arten so, wie die Bibliothek sie selbst zeichnet. Die `er`-Bibliothek bietet `er:chen` (Attribute als Ovale um ihre Entität, eine binäre Beziehung als Raute), `er:idef1x` (Schlüsselbereich, Punkte mit P und Z, abhängige Entitäten abgerundet) und `er:barker` (Subtypen in einem Supertyp ohne eigene Attribute). Eine solche Notation zeichnet andere Kästen und Linien als das Modell; der draw.io-Export schreibt diese Seiten in der eigenen Zeichnung der Bibliothek. Der draw.io-Import schreibt `notation er:chen` auf eine Seite mit Chens Rauten und Ovalen oder den Spezialisierungskreisen von EER und `notation er:barker` auf eine Seite mit Barkers verschachtelten Subtypen, wenn nichts auf der Seite zu einer anderen Notation gehört; ein Chen-Oval behält seinen Platz aus draw.io als `pin`, und ein EER-Kreis wird eine Kategoriemenge (siehe [Kategoriemengen und exklusive Bögen](ports-and-groups.md#kategoriemengen-und-exklusive-bögen)).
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

`team-flows` ist das Manifestbeispiel in [libraries.md](../libraries.md#fakten).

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

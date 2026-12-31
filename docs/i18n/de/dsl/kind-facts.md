# Fakten einer Art

Eine Art aus einer Bibliothek kann Fakten deklarieren: Angaben, die ihre Elemente (oder Linien) über sich selbst machen, etwa was ein Ereignis auslöst oder ob ein Fluss der Standardfluss ist. Ein Fakt steht wie die anderen Angaben nach der Deklaration, mit seinem Namen und einem Wert:

```
import "team-flows@^1" as flow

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

`team-flows` ist das Beispielmanifest aus [Fakten im Manifest](../libraries/facts.md).

## Der Typ eines Fakts

| Der Typ eines Fakts | Geschrieben als                                    | Beispiel                    |
| ------------------- | -------------------------------------------------- | --------------------------- |
| Werte               | eines der Wörter, die die Art aufzählt             | `trigger message`           |
| `bool`              | `true` oder `false`                                | `interrupting false`        |
| `text`              | ein Text in Anführungszeichen                      | `condition "missing items"` |
| `element`           | ein Element, so genannt wie am Ende einer Linie    | `initiator buyer`           |
| `elements`          | ein Element pro Angabe; die Angabe wird wiederholt | `party buyer party seller`  |

Das Manifest der Art sagt, welche Fakten sie hat und von welchem Typ ([Fakten im Manifest](../libraries/facts.md)). Ein Fakt, der nicht gesetzt ist, hat den Standardwert der Art, falls das Manifest einen angibt.

## Welche Fakten ein Element oder eine Linie hat

| Was deklariert ist                                          | Die Fakten                                                                 |
| ----------------------------------------------------------- | -------------------------------------------------------------------------- |
| Ein Element einer Bibliotheksart                            | Die der Art                                                                |
| Ein Element einer Art, die auf einer Bibliotheksart aufbaut | Auch die dieser Bibliotheksart                                             |
| Eine Linie einer Bibliotheksart, `-[flow:message]->`        | Die der Art                                                                |
| Eine Linie ohne Art, `->` oder `<->`                        | Die Linienfakten der Bibliothek, aus der die Art ihres Quellelements kommt |

Eine Art, die auf einer Bibliotheksart aufbaut, ist eine deklarierte Art oder eine Bibliotheksform, die eine Art zeichnet. Eine Linie ohne Art nimmt die Fakten unter `plainRelationship` im Manifest an. Deshalb sagt `review -> done default true`, dass dieser Fluss der Standardfluss ist.

## Wo ein Fakt steht

Angaben dürfen in eigenen Zeilen stehen, eingerückt unter der ersten Zeile der Deklaration, auch mehrere in einer Zeile (`party buyer party seller`). Ein Fakt behält beim Bearbeiten seinen Platz, und DiaDraw schreibt Fakten nach `on` und vor Tags und `in`.

Eine Zeile ohne Einrückung ist eine eigene Anweisung: `b person` ist dort eine Deklaration, der ihr `=` fehlt, und das sagt der Fehler. Eingerückt ist `b person` ein Fakt. Wenn die Fakten der Art bekannt sind und keiner `b` ähnelt, wird auch das als Deklaration gemeldet, der ihr `=` fehlt.

### Vor `in` und vor den Enden einer Linie

Ein Fakt, dessen Wert ein Wort oder ein Name ist, steht vor einem `in` in derselben Zeile, weil die Liste der Gruppen danach seine Wörter für Gruppen hielte: `a = er:attribute "a" key true in g`. Ein Textfakt beendet diese Liste, ebenso wie eine Abschnittszeile.

Bei einer Linie steht ein Fakt in ihrer ersten Zeile oder in einer Zeile, die darunter eingerückt ist. Er steht nicht nach `source` oder `target`, denn deren Fakten reichen bis zum Ende ihrer Zeile.

| Geschrieben                                    | Der Fehler                                                                                                       |
| ---------------------------------------------- | ---------------------------------------------------------------------------------------------------------------- |
| Ein Fakt mit einem Wort oder Namen nach `in`   | `` `key` is a fact of er:attribute: write it before `in` ``                                                      |
| Ein Fakt der Linie nach `source` oder `target` | `` `identifying` is a fact of the line: write it before `source`, or on a line indented under the line's head `` |

Eine Bearbeitung, die einen Fakt hinzufügt, setzt ihn vor das `in`, und nach `in` schlägt die Vervollständigung keinen Fakt vor.

## Ein Textfakt oder eine Abschnittszeile

Ein Textfakt liest sich wie eine Abschnittszeile (`alternate "AK1"`). Bei einem Element sagt die erste Tabellenzeile, die passt, was von beidem er ist:

| Die Art des Elements                                                                         | Die Angabe ist      |
| -------------------------------------------------------------------------------------------- | ------------------- |
| Deklariert einen Fakt dieses Namens                                                          | Der Fakt            |
| Hat diesen Abschnitt, als eigenen oder aus einer Bibliothek, die die Anwendung übergeben hat | Die Abschnittszeile |
| Deklariert Fakten                                                                            | Ein Fakt            |

Nach der letzten Zeile ist ein falsch geschriebenes `alternat "AK1"` eine Warnung, die `did you mean alternate?` fragt und auch die Abschnitte der Art aufzählt. Bei einer Art aus einer Bibliothek, die der Parser nicht bekommen hat (eine Sprachanbindung, die ohne die Bibliotheken ihrer Anwendung liest), bleibt es bei der Abschnittszeile.

Eine Linie hat keine Abschnitte, dort ist die Angabe also ein Fakt. Die Ausnahme ist ein Wort, das zu einem Abschnitt gehört und kein Fakt der Linie ist: Das ist der Fehler, der sagt, dass Abschnitte zu Elementen gehören.

Eine Bibliothek gibt einer Art nie einen Fakt und einen Abschnitt desselben Namens, die Arten mitgezählt, auf denen sie aufbaut. Eine Art des Dokuments, die einen Abschnitt mit dem Namen eines Fakts ihrer Grundlage deklariert, führt zu einer Warnung.

## Was gemeldet wird

| Geschrieben                                                 | Was gemeldet wird                                               |
| ----------------------------------------------------------- | --------------------------------------------------------------- |
| Ein Fakt, den die Art nicht deklariert                      | Eine Warnung, die die Fakten der Art aufzählt                   |
| Ein Wert, den der Fakt nicht annimmt                        | Eine Warnung, die die erlaubten Werte aufzählt                  |
| Ein Wort, wo der Fakt einen Text erwartet                   | Eine Warnung, die den Text in Anführungszeichen zeigt           |
| Ein Text, wo der Fakt ein Wort erwartet                     | Eine Warnung, die die erlaubten Wörter aufzählt                 |
| Ein Fakt mit einem einzigen Wert, zweimal geschrieben       | Eine Warnung, und es zählt der letzte Wert, den die Art annimmt |
| Ein Element, das ein Fakt nennt und das nicht im Modell ist | Ein Fehler                                                      |
| Der Name eines Fakts am Ende seiner Zeile, ohne Wert        | Ein Fehler                                                      |

Bei einer Warnung kommt das Element trotzdem ins Modell. Zu einem zweimal geschriebenen Fakt siehe [Eine zweimal geschriebene Angabe](semantics.md#eine-zweimal-geschriebene-angabe). Die Fakten einer Bibliothek von der Festplatte prüfen der Editor, `diadraw check` und `render`, ebenso wie ihre Arten.

## Fakten sind weder Aussehen noch Eigenschaften

Fakten beschreiben kein Aussehen: Kein Fakt darf heißen wie ein Stilschlüssel eines Elements oder einer Linie. Ein Stilschlüssel als Angabe (`fill "#fde68a"` oder nur `fill`) ist der Fehler, der sagt, dass du eine Stilregel schreiben sollst.

Ein Fakt wird als Angabe geschrieben, nicht als Eigenschaft. `prop "trigger" "timer"` bei einer Art aus einer eingebauten Bibliothek, die `trigger` deklariert, ist eine Warnung, die die Angabe zeigt.

## Ein Fakt, der ein Element nennt

Ein Fakt, der ein Element erwartet, nennt es vom innersten Umfang nach außen, wie `on`. Das Umbenennen des Elements ändert auch den Fakt, und das Entfernen nimmt es aus dem Fakt heraus.

Das gilt auch für eine Bibliothek von der Festplatte, wenn die Anwendung ihre Bibliotheken an den Parser übergibt. Das tun die Editoren, der Language Server, MCP und die CLI.

## Im Bereich Properties und im JSON-Modell

Der Bereich Properties zeigt die Fakten in einem Feld Facts, eine Angabe `name value` pro Zeile, und darunter, was die Art deklariert. Unter dem Feld Facts eines Elements steht eine Auswahlliste für jeden Fakt seiner Art, der ein einzelnes Element nennt. Sie setzt die Zeile dieses Fakts.

| Der Fakt                     | Was in der Liste steht                                                                                  |
| ---------------------------- | ------------------------------------------------------------------------------------------------------- |
| Das `of` einer `c4:instance` | Die Systeme, Container, Datenbanken und Warteschlangen: die Arten, von denen sie eine Instanz sein kann |
| Jeder andere                 | Die anderen Elemente                                                                                    |

Die Vervollständigung nach `of` (oder nach dem Namen eines anderen solchen Fakts) bietet dieselben Elemente an.

Im JSON-Modell ist `facts` eines Elements oder einer Linie eine Liste von `{ "name", "values", "valueKind" }`. `valueKind` ist `text` oder `element` und fehlt bei einem Wort.

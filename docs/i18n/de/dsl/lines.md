# Zeilen und Anweisungen

DiaDraw liest den Text zeilenweise. Wo eine Anweisung endet, sagen die Zeilen und ihre Einrückung, nie die Wörter, die folgen. Eine Zeile bedeutet also dasselbe, was auch immer um sie herum steht und ob ein Mensch sie geschrieben hat oder die Zeichenfläche, und ein Fehler bleibt bei der Zeile, in der er steckt.

Diese Seite erklärt jede Regel mit Beispielen. Die Kurzfassung steht unter [Lexikalische Regeln und Grammatik](syntax.md#zeilen-und-anweisungen).

Auf dieser Seite ist eine _Zeile_ immer eine Textzeile. Eine Beziehung, wie sie die Zeichenfläche zeichnet, heißt in der Dokumentation Linie.

| Regel | Kurz gesagt                                                                                                                                                                                                                 |
| ----- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 1     | [Eine Anweisung endet mit ihrer Zeile.](#1-eine-anweisung-endet-mit-ihrer-zeile) Leere Zeilen und Zeilen, die nur Kommentare enthalten, beenden sie nicht                                                                   |
| 2     | [Eine tiefer eingerückte Zeile setzt die Anweisung fort.](#2-eine-tiefer-eingerückte-zeile-setzt-die-anweisung-fort) Jede andere Zeile beginnt eine neue Anweisung. Ein Tabulator und ein Leerzeichen zählen je eine Spalte |
| 3     | [Eine `{` öffnet einen Block, und jede Zeile darin ist eine eigene Anweisung.](#3-blöcke) Eine Zeile, die mit `{` beginnt, setzt die Anweisung darüber fort, bei jeder Einrückung                                           |
| 4     | [Eine Zeile enthält eine Anweisung.](#4-eine-anweisung-pro-zeile) Die Ausnahme sind die Einträge `key value` eines Aussehens                                                                                                |
| 5     | [Ein Blockstring ist eine einzige Zeichenkette.](#5-ein-blockstring-ist-eine-einzige-zeichenkette)                                                                                                                          |
| 6     | [Listen, die Fakten eines Linienendes und Schritte, die mit einem Namen enden, enden mit ihrer Zeile.](#6-was-mit-seiner-zeile-endet) Jedes Wort nach `include` oder `exclude` in derselben Zeile ist ein Name              |

## 1. Eine Anweisung endet mit ihrer Zeile

Jede Anweisung beginnt in einer eigenen Zeile, und das Ende dieser Zeile beendet sie:

```
model {
  customer = person "Customer"
  shop = system "Shop"
  customer -> shop "places orders"
}
```

Im `model`-Block stehen drei Anweisungen, eine pro Zeile. Mehr braucht es dazwischen nicht: kein `;`, kein Komma, kein Schlüsselwort.

Weil die Zeile die Anweisung beendet, gehört eine Angabe, die mit derselben Einrückung in der nächsten Zeile steht, nicht dazu. Sie wird als eigene Anweisung gelesen, und der Fehler sagt, wie du sie berichtigst:

```
model {
  api = container "API"
  db = database "Orders"
  api -> db "reads"
  classifier "SQL"          // error: a clause goes on a line indented under its statement
}
```

Eine leere Zeile oder eine Zeile nur mit einem Kommentar ist keine Anweisung und beendet auch keine, egal wie der Kommentar eingerückt ist. Die Anweisung geht in der nächsten Zeile weiter, in der Wörter stehen, wenn diese tiefer eingerückt ist (Regel 2):

```
model {
  api = container "API"
    // what it does

    description "Takes orders"
}
```

## 2. Eine tiefer eingerückte Zeile setzt die Anweisung fort

Eine Zeile, die tiefer eingerückt ist als die Zeile, in der ihre Anweisung beginnt, setzt diese Anweisung fort. So schreibst du eine Anweisung mit vielen Angaben über mehrere Zeilen:

```
model {
  web = container "Web app"
    classifier "React"
    description "Serves the shop's pages"
    tag "public"
  db = database "Orders"
}
```

`classifier`, `description` und `tag` sind unter `web = …` eingerückt, sie sind also Angaben von `web`. `db = …` steht wieder auf der Einrückung der Anweisung und beginnt deshalb eine neue.

Verglichen wird die Tiefe mit der Zeile, in der die Anweisung _beginnt_, nicht mit der Zeile darüber. Jede Fortsetzungszeile muss nur tiefer stehen als die erste Zeile, du kannst diese Zeilen also ausrichten, wie du willst:

```
import "uml"

model {
  order = uml:class "Order"
     attribute "id: UUID"
       attribute "total: Money"
    method "pay()"
}
```

Die Kehrseite dieser Regel: Eine Zeile, die unter einer Anweisung eingerückt ist, setzt sie immer fort. Eine Zeile, die eine eigene Anweisung sein sollte, aber versehentlich eingerückt ist, wird als Teil der Anweisung darüber gelesen. Das ist dann ein Fehler, der sagt, dass du sie mit der Einrückung der Anweisung schreiben sollst:

```
model {
  api = container "API"
    db = database "Orders"  // error: a line indented under a statement goes on with it
}
```

### Tabulatoren und Leerzeichen

Ein Tabulator zählt als eine Spalte, ein Leerzeichen ebenso. Ein Editor kann einen Tabulator so breit wie vier Leerzeichen zeichnen, die Regeln zählen trotzdem nur eine Spalte dafür.

In diesem Text ist die erste Zeile im Block mit einem Tabulator eingerückt und die zweite mit zwei Leerzeichen, die zweite ist also die tiefere. `→` steht für einen Tabulator und `·` für ein Leerzeichen:

```
model {
→api = container "API"
··db = database "Orders"  // error: … goes on with it … (a tab counts as one column, as a space does)
}
```

Rücke mit Tabulatoren oder mit Leerzeichen ein, nicht mit beidem. Mischen die Zeilen, die ein Fehler vergleicht, beides, sagt der Fehler es: „a tab counts as one column, as a space does“. [Format source](../guide/formatting.md) rückt alle Zeilen auf dieselbe Weise ein.

## 3. Blöcke

Eine `{` öffnet einen Block, der bis zur passenden `}` geht. Jede Zeile in einem Block ist eine eigene Anweisung, egal wie sie im Vergleich zur Zeile der `{` eingerückt ist:

```
model {
  shop = system "Shop" {
    web = container "Web app"
    db = database "Orders"
  }
}
```

`web` und `db` sind unter `shop = …` eingerückt, stehen aber in dessen Block, sie sind also eigene Anweisungen und keine Angaben von `shop`.

Blöcke lassen sich höchstens 500 Ebenen tief verschachteln, der `model`-Block mitgezählt.

Im Block gelten die Regeln 1 und 2 wieder. Jede Anweisung darin kann über Zeilen weitergehen, die tiefer eingerückt sind als ihre eigene erste Zeile:

```
model {
  shop = system "Shop" {
    web = container "Web app"
      classifier "React"
    db = database "Orders"
  }
}
```

`classifier "React"` ist eine Angabe von `web`, und `db` beginnt die nächste Anweisung im Block.

### Angaben stehen vor dem Block

Die Angaben einer Anweisung kommen vor ihrer `{`. Sie können über mehrere Zeilen gehen, die unter der Anweisung eingerückt sind, und die `{` kann dann eine eigene Zeile beginnen:

```
model {
  shop = system "Shop"
    description "Sells things"
  {
    web = container "Web app"
  }
}
```

Nach der `}` des Blocks ist die Anweisung zu Ende: Eine darunter eingerückte Zeile ist ein Fehler.

### Eine `{` in einer eigenen Zeile

Die `{` steht meist am Ende der Zeile ihrer Anweisung. Sie kann auch eine eigene Zeile beginnen, die dann bei jeder Einrückung die Anweisung darüber fortsetzt. Die Zeichenfläche schreibt einen Block so, wenn ein Kommentar die Zeile der Anweisung beendet:

```
model {
  shop = system "Shop"   // the store
  {
    web = container "Web app"
  }
}
```

Eine Zeile, die mit `{` beginnt, ist die einzige, die eine Anweisung fortsetzt, ohne tiefer eingerückt zu sein.

### Eine Anweisung in der Zeile der `{`

Ein kurzer Block darf in einer Zeile stehen. Die Anweisung nach der `{` endet mit dieser Zeile:

```
model {
  shop = system "Shop" { web = container "Web app" }
}
```

Beginnt die nächste Zeile nicht mit `{` (die den eigenen Block dieser Anweisung öffnet), ist eine darunter eingerückte Zeile eine eigene Anweisung im selben Block und keine ihrer Angaben. Um der Anweisung Angaben in weiteren Zeilen zu geben, beginne sie in einer eigenen Zeile. Eine Angabe darunter ist ein Fehler:

```
model {
  shop = system "Shop" { web = container "Web app"
    description "Serves pages" }   // error: a statement after a { on its line ends with that line
}
```

## 4. Eine Anweisung pro Zeile

Eine Zeile enthält eine Anweisung. Eine zweite Anweisung in derselben Zeile ist ein Fehler:

```
model {
  api = container "API" db = database "Orders"   // error: a line holds one statement
}
```

Die einzige Ausnahme ist ein Aussehen: ein `style`-Block, ein `kind`-Block, das `{ … }` einer Dekoration und die Einträge eines `theme`-Blocks. Ihre Einträge sind Paare `key value` und keine Anweisungen, mehrere dürfen sich also eine Zeile teilen:

```
style tag "draft" { fill "#ffffff" dashed true }
```

Die `style`-Regeln eines Designs sind allerdings Anweisungen, jede steht im Design also in einer eigenen Zeile:

```
theme paper {
  background "#fdfdf8"
  style * { fill "#ffffff" stroke "#333333" }
  style tag "external" { fill "#eeeeee" }
}
```

Eine `style`-Regel nach einem Eintrag des Designs oder einer anderen Stilregel in derselben Zeile ist ein Fehler: „a style rule goes on a line of its own“.

## 5. Ein Blockstring ist eine einzige Zeichenkette

Ein Blockstring zwischen `"""` und `"""` ist eine einzige Zeichenkette. Seine Zeilen gehören zur Zeichenkette und sind keine Zeilen der Anweisung, ihre Einrückung spielt für die Zeilenregeln also keine Rolle. Die Anweisung geht nach dem schließenden `"""` weiter:

```
model {
  api = container "API" description """
Takes orders
  and payments
"""
    tag "core"
}
```

`tag "core"` ist unter `api = …` eingerückt, es ist also eine Angabe von `api`.

Die gemeinsame Einrückung der Zeilen des Blockstrings entfällt im Text, der Rest bleibt: siehe [Blockstrings](syntax.md#blockstrings). Ein Blockstring ohne schließendes `"""` ist ein Fehler: `Unclosed block string: end it with """`.

## 6. Was mit seiner Zeile endet

Innerhalb einer Anweisung enden mit ihrer Zeile: eine Liste von Namen, die Fakten eines Linienendes, ein Schritt, der mit einem Namen endet, und der Name nach `on`.

[Was mit seiner Zeile endet](line-ends.md) behandelt jedes davon, mit Beispielen und den Fehlern. Dort steht auch die Regel für [Wörter nach `include` oder `exclude`](line-ends.md#jedes-wort-nach-include-oder-exclude-ist-ein-name).

## Formatieren

[Format source](../guide/formatting.md), in VS Code Format Document, folgt diesen Regeln und verschiebt nie eine Zeile von einer Anweisung in eine andere. Wie der Befehl eine Zeile einrückt, die eine Anweisung fortsetzt, eine Zeile, die mit `{` beginnt, und einen Kommentar, sagt [Den Text formatieren](syntax.md#formatieren).

Auch Text mit Fehlern wird formatiert. Wo das Einrücken seine Bedeutung ändern würde, behält jede Zeile die Einrückung, die du ihr gegeben hast.

## Die Fehler in Kürze

| Was da steht                                                                                                           | Was der Fehler sagt                                   |
| ---------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------- |
| Eine Angabe mit der Einrückung der Anweisung                                                                           | a clause goes on a line indented under its statement  |
| Eine Anweisung, die unter einer anderen eingerückt ist, oder eine Zeile, die unter der `}` eines Blocks eingerückt ist | a line indented under a statement goes on with it     |
| Zwei Anweisungen in einer Zeile                                                                                        | a line holds one statement                            |
| Eine `style`-Regel nach einem Eintrag des Designs oder einer anderen Stilregel in ihrer Zeile                          | a style rule goes on a line of its own                |
| Eine Angabe unter einer Anweisung, die nach `{` in deren Zeile steht                                                   | a statement after a { on its line ends with that line |
| Ein Block, der mehr als 500 Ebenen tief verschachtelt ist                                                              | Blocks can be nested at most 500 levels deep          |
| Ein Blockstring ohne schließendes `"""`                                                                                | Unclosed block string: end it with """                |
| Eine Einrückung, die Tabulatoren und Leerzeichen mischt (zusammen mit einem der obigen Fehler)                         | a tab counts as one column, as a space does           |

Die Fehler zu Regel 6 stehen in [Was mit seiner Zeile endet](line-ends.md#die-fehler-in-kürze).

Mehr über die Meldungen steht unter [Diagnosen](diagnostics.md).

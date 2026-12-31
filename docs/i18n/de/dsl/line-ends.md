# Was mit seiner Zeile endet

Das ist die sechste der [Zeilenregeln](lines.md). Innerhalb einer Anweisung enden diese Teile mit ihrer Zeile:

| Was mit seiner Zeile endet             | Welche                                                                                    |
| -------------------------------------- | ----------------------------------------------------------------------------------------- |
| Eine Liste von Namen                   | Die nach `include`, `exclude`, `align`, `order`, `around`, `over` und `in`                |
| Die Fakten eines Linienendes           | Die nach `source` oder `target`                                                           |
| Ein Schritt, der mit einem Namen endet | `activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to` und `… before …` |
| Ein Name                               | Der nach `on`                                                                             |

Eine Liste und die Fakten eines Linienendes nehmen beliebig viele Wörter an, deshalb beendet sie das Zeilenende: Die Wörter der nächsten Zeile werden nicht als Fortsetzung gelesen. Der Name in einem Schritt und der Name nach `on` stehen in derselben Zeile wie das Schlüsselwort. [`over`](#over-ohne-namen-in-seiner-zeile) ist anders, wenn in seiner eigenen Zeile kein Name steht.

Deshalb sind `source`, `target`, `on`, `in` und die Fakten eines Linienendes in einer Zeile, die eine Anweisung fortsetzt, Angaben und in einer eigenen Zeile Namen. Ein Element darf also `source` oder `in` heißen, und eine Zeile, die mit diesem Namen beginnt, beginnt eine Anweisung zu diesem Element.

## Die nächste Zeile beginnt die nächste Angabe

Eine Zeile, die die Anweisung fortsetzt, beginnt ihre nächste Angabe. Hier endet die Liste nach `align` mit ihrer Zeile, und die eingerückte Zeile bringt die nächste Angabe von `align`, `horizontally`:

```
view v {
  include *
  align customer shop
    horizontally
}
```

Die Fakten eines Linienendes funktionieren genauso: Sie enden mit ihrer Zeile oder beim Wort der nächsten Angabe, auch beim `source` oder `target` des anderen Endes. Hier hat jedes Ende eine eigene Zeile, wie DiaDraw sie schreibt:

```
import "uml"

model {
  loan = uml:class "Loan"
  item = uml:class "Item"
  loan -[uml:associates]-> item "of"
    source multiplicity "0..*" qualifier "copy: Int"
    target navigable
}
```

## Eine Liste kann nicht über mehrere Zeilen gehen

Namen nach `include`, `exclude`, `align`, `order` oder `around`, die in der nächsten Zeile stehen, sind ein Fehler, der sagt, dass sie in die Zeile der Liste gehören:

```
view v {
  include api
    web                        // error: a list of names ends with its line
}
```

Schreibe eine lange Liste stattdessen als mehrere Anweisungen. `include` und `exclude` kannst du so oft schreiben wie nötig:

```
view v {
  include customer shop
  include payments warehouse
}
```

## Jedes Wort nach `include` oder `exclude` ist ein Name

Jedes Wort nach `include` oder `exclude` in derselben Zeile ist ein Name (oder ein Selektor `tag "…"`, der [sich mit dem Namen davor verbindet](views-and-scenarios.md#ansichten-und-selektoren)). `include api layout web` nennt also drei Elemente, von denen eines `layout` heißt. Trägt kein Element diesen Namen, sagt der Fehler, dass `layout` in einer eigenen Zeile beginnen soll:

```
view v {
  include api layout direction right   // error: start layout on a line of its own
}
```

Die anderen Listen enden auch an ihren eigenen Wörtern in derselben Zeile:

| Die Liste nach | Endet bei                                                                                                               |
| -------------- | ----------------------------------------------------------------------------------------------------------------------- |
| `align`        | `horizontally` oder `vertically`                                                                                        |
| `pin`          | `first` oder `last`                                                                                                     |
| `around`       | `style`, einer [entfernten Schreibweise](keywords.md#entfernte-schreibweisen), die nur wegen ihres Fehlers gelesen wird |
| `in`           | Dem Wort der nächsten Angabe                                                                                            |

In einem `align` und in einem `pin`, der mit `first` oder `last` endet, ist `tag "…"` ebenfalls ein Selektor und verbindet sich mit der Art davor.

## `over` ohne Namen in seiner Zeile

Ein Schritt mit `over` liest seine Namen aus der nächsten Zeile, wenn in der Zeile von `over` selbst keiner steht: `note "n" over` und darunter eingerückt `web api` wird gelesen wie `note "n" over web api`. Nur diese eine Zeile wird gelesen: Ein Name in einer Zeile nach der mit den Namen für `over` ist ein Fehler.

## Die Fehler in Kürze

| Was da steht                                                                                                                                         | Was der Fehler sagt, zum Beispiel                                                 |
| ---------------------------------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------- |
| Namen nach `include`, `exclude`, `align`, `order` oder `around` in der nächsten Zeile                                                                | a list of names ends with its line                                                |
| Eine Gruppe nach `in` oder ein Name nach `on` in der nächsten Zeile                                                                                  | "ops" is no clause of this declaration: a clause has a value on its line          |
| Ein Fakt eines Linienendes in der nächsten Zeile. `multiplicity` hat eine eigene Meldung                                                             | `` `navigable` says what a line says about one of its ends, on that end's line `` |
| Der Teilnehmer eines Schritts in der nächsten Zeile                                                                                                  | Expected a participant on the same line                                           |
| Die Nachricht, die ein Schritt `time … at`, `duration … from … to` oder `… before …` nennt, in der nächsten Zeile                                    | Expected a message's name on the same line                                        |
| Ein Name nach `over` in einer Notiz, einem ref, einer Fortsetzung oder einer Invariante, in einer Zeile nach der, in der die Namen für `over` stehen | a line indented under a statement goes on with it                                 |
| Ein nicht deklariertes Element, das wie ein Schlüsselwort einer Ansicht heißt, in einer Liste nach `include` oder `exclude`                          | start layout on a line of its own (nach „Unknown element“)                        |

Ein Wort in der nächsten Zeile, das die Liste nicht annehmen würde, etwa ein Name, den kein Element trägt, ergibt `a line indented under a statement goes on with it` statt der ersten dieser Meldungen.

Die Fehler der anderen Regeln stehen unter [Zeilen und Anweisungen](lines.md#die-fehler-in-kürze).

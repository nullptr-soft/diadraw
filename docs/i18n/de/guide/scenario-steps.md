# Die Schritte eines Sequenzdiagramms bearbeiten

Eine Ansicht eines Szenarios (`view login of login`) zeichnet aus den Schritten des Szenarios ein Sequenzdiagramm oder, mit einem Layout für Kästen, seine Nachrichten als nummerierte Linien zwischen Kästen:

```diadraw example
model {
  user = person "User"
  web = container "Web"
  api = container "API"

  login = scenario "Log in" {
    user -> web "Log in"
    alt "valid" {
      web -> api "Check"
      web --> user "Welcome"
    } else "invalid" {
      web --> user "Error"
    }
  }
}

view login of login {
}
```

Solange eine solche Ansicht auf der Zeichenfläche ist, zählt der Bereich **Steps** diese Schritte auf. Er liegt im Bereich Properties, unter den Eigenschaften. Du bearbeitest die Schritte dort, im Diagramm oder im Text.

## Ein Sequenzdiagramm beginnen

Öffne die Ansichtsauswahl über der Zeichenfläche oder **Diagram ▸ Views** und wähle **New sequence diagram…**. Gib dem Szenario einen Namen und wähle **Create**.

- Das Szenario wird ans Ende des Modellblocks geschrieben: `checkout = scenario { web -> db "message" }`.
- Seine erste Nachricht läuft zwischen zwei Elementen der Ansicht, in der du warst, ihre Lebenslinien sind also gleich zu sehen.
- Die Zeichenfläche wechselt zu der Ansicht, die das Szenario zeichnet und seinen Namen bekommt.
- Eine Ansicht mit weniger als zwei Kästen ergibt ein Szenario ohne Schritte: Füge sie im Bereich Steps hinzu. Ports und die Zeilen einer Tabelle zählen nicht als Kästen.
- In einem Diagramm, das noch keine Elemente hat, bietet der Dialog an, eine Person und ein System mit einer ersten Nachricht hinzuzufügen.

## Der Titel des Szenarios

Das Feld **Scenario title** über den Schritten enthält den Titel des Szenarios: den Text in Anführungszeichen nach dem Wort `scenario`. Tippe hinein und drücke dann Return (Eingabe) oder verlasse das Feld. Escape setzt den Titel zurück.

- Der Titel ist ein Name für Menschen. **View of** in der Rubrik **View** der Eigenschaften führt das Szenario unter ihm auf. Das Diagramm zeichnet ihn nicht.
- `login = scenario "Log in"` hat den Titel `Log in`. Die Ansicht und alles andere im Text nennen es weiterhin `login`.
- Leere das Feld, um zu einem Szenario ohne Titel zurückzukehren, `login = scenario { … }`. Dann steht sein eigener Name dafür, `login`.
- Ein Szenario aus einer [importierten Datei](../dsl/models-in-several-files.md) behält den Titel, den es dort hat.

## Der Bereich Steps

Jede Zeile ist ein Schritt, geschrieben wie im Text: `user -> web "Log in"`, `activate web`, `note "retry" over web`.

Die Schritte eines Rahmens (`alt "card ok"`), jedes seiner weiteren Teile (`else "declined"`) und einer Coregion (`coregion over web`) stehen eingerückt unter seiner Zeile. Die geschweiften Klammern fehlen in den Zeilen: Die Einrückung zeigt, was worin steht.

| Ziel                      | So geht es                                                                                                     |
| ------------------------- | -------------------------------------------------------------------------------------------------------------- |
| Einen Schritt hinzufügen  | Wähle seine Art unter **Add…**. Er kommt unter die ausgewählte Zeile oder, wenn keine ausgewählt ist, ans Ende |
| Einen Schritt ändern      | Tippe in seine Zeile und drücke dann Return (Eingabe) oder verlasse die Zeile. Escape setzt die Zeile zurück   |
| Einen Schritt verschieben | Wähle seine Zeile aus und drücke **↑** oder **↓**. Er rückt um eine Zeile weiter, mit den Schritten darin      |
| Einen Schritt entfernen   | Wähle seine Zeile aus und drücke **Remove**. Die Schritte darin verschwinden auch                              |

Zwei Regeln halten die Liste in Form:

- Ein Rahmen bleibt ein Rahmen und ein Teil ein Teil: Ändere seinen Operator oder seine Beschriftung, nicht, was er ist.
- Ein Schritt kommt in einen Rahmen, wenn er dessen erste oder letzte Zeile überquert, und ebenso wieder heraus. Ein paar Tastendrücke bringen ihn also überallhin.

### Was Add anbietet

**Add…** hat einen Eintrag für jede Art von Schritt:

| Art          | Einträge                                                                                                                           |
| ------------ | ---------------------------------------------------------------------------------------------------------------------------------- |
| Nachrichten  | Message, Async message, Reply, Named message, Create, Lost message, Found message, Gate in, Gate out                               |
| Lebenslinien | Destroy, Activate, Deactivate, Coregion                                                                                            |
| Zeichen      | Note, Divider, Delay, Ref, Continuation, State invariant                                                                           |
| Bedingungen  | Time constraint, Duration constraint, General ordering                                                                             |
| Rahmen       | `alt`, `opt`, `loop`, `par`, `critical`, `break`, `group`, `seq`, `strict`, `neg`, `assert`, `ignore`, `consider` und else section |

- Der neue Schritt nennt Beteiligte des Szenarios. Ändere ihn so, wie du ihn brauchst.
- **Create** gibt es, solange ein Element noch nicht am Szenario beteiligt ist.
- Die Bedingungen gibt es, sobald das Szenario benannte Nachrichten hat, die sie nennen können.
- Eine **else section** kommt in einen Rahmen: Wähle die Zeile des Rahmens oder einen Schritt darin aus.
- Fügst du sie nach einem Schritt mitten in einem Teil hinzu, beginnt der neue else-Teil dort. Die Schritte darunter in jenem Teil wandern in den neuen.

### Die Nachrichten nummerieren

Klicke auf eine leere Stelle der Zeichenfläche und setze ein Häkchen bei **Number the messages** unter **View** im Bereich Properties. Das schreibt `autonumber` in die Ansicht, nicht ins Szenario. In einer anderen Ansicht desselben Szenarios bleiben die Nachrichten also, wie sie sind.

Dort wählen auch **Shows** und **Except**, [wessen Lebenslinien die Ansicht zeichnet](what-a-view-shows.md#wählen-was-sie-zeigt).

## Auf der Zeichenfläche

Die Schritte eines Sequenzdiagramms lassen sich auch im Diagramm bearbeiten:

| Ziel                                                        | So geht es                                                                                       |
| ----------------------------------------------------------- | ------------------------------------------------------------------------------------------------ |
| Einen Schritt auswählen                                     | Klicke ihn an                                                                                    |
| Einen Schritt verschieben                                   | Zieh ihn nach oben oder unten. Eine Linie zeigt, wohin er kommt                                  |
| Eine Nachricht hinzufügen                                   | Zieh von einer Lebenslinie zu einer anderen. Sie wird dort eingefügt, wo du gedrückt hast        |
| Einer Nachricht einen anderen Absender oder Empfänger geben | Wähle die Nachricht aus und zieh dann den Griff an einem ihrer Enden auf eine andere Lebenslinie |
| Einen Schritt entfernen                                     | Wähle ihn aus und drücke Entf (Rücktaste). Die Schritte darin verschwinden auch                  |
| Die Auswahl aufheben                                        | Drücke Escape                                                                                    |
| Einem Beteiligten einen anderen Platz geben                 | Zieh seinen Kopf zur Seite                                                                       |

- Ein im Diagramm ausgewählter Schritt ist auch im Bereich Steps ausgewählt, und eine dort ausgewählte Zeile ist im Diagramm umrandet.
- Eine durch Ziehen hinzugefügte Nachricht lautet `user -> web "message"`. Ändere ihren Text im Bereich Steps.
- Einen Kopf zu ziehen schreibt das `order` der Ansicht mit allen Lebenslinien in ihrer neuen Reihenfolge (siehe die [DSL-Referenz](../dsl/scenarios.md)).

### Wo du klickst und ziehst

Eine Nachricht, eine Notiz, eine Trennlinie, eine Verzögerung oder ein ref lässt sich an seiner eigenen Zeichnung anklicken und ziehen. Die übrigen Schritte haben diese Griffstellen:

| Du klickst oder ziehst                                        | Was es ist und was das Ziehen verschiebt                                                                                    |
| ------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------- |
| Die Oberkante eines Rahmens oder das Feld mit seinem Operator | Der Rahmen. Er wandert mit jedem Schritt darin und nie in sich selbst                                                       |
| Eine `else`-Linie                                             | Ein Teil. Die Linie wandert zwischen den Schritten ihres Rahmens, der Teil umfasst also mehr oder weniger davon             |
| Die Unterkante eines Rahmens                                  | Das Ende des Rahmens. Es wandert nach oben über die letzten Schritte des Rahmens oder nach unten über die Schritte darunter |
| Ein Ende eines Aktivierungsbalkens                            | Sein Schritt `activate` oder `deactivate`                                                                                   |
| Eine Klammer einer Coregion                                   | Ihre erste oder letzte Zeile                                                                                                |

Die Unterkante eines Rahmens geht nicht in einen anderen Rahmen hinein.

## Ein Szenario entfernen

Geh zu einer Ansicht des Szenarios, öffne die Ansichtsauswahl oder **Diagram ▸ Views** und wähle **Remove scenario “…”**. Eine Rückfrage nennt die Ansichten, die mit ihm verschwinden: alle Ansichten des Szenarios, denn ohne es hat keine etwas zu zeigen. Die Elemente und die Linien zwischen ihnen bleiben, ebenso Kommentare über dem Szenario oder einer Ansicht. Ein einziges **Undo** bringt das Szenario und seine Ansichten zurück.

Ein Szenario mit einem Fehler im Text lässt sich so nicht entfernen, denn es kann Zeilen enthalten, die das Diagramm nicht zeigt. Auch eines nicht, bei dem einer Ansicht das `}` fehlt. Behebe zuerst den Fehler, oder entferne es im Text. Eines aus einer importierten Datei entfernst du in jener Datei.

**Remove “…”** im selben Menü entfernt nur die Ansicht. Ein Szenario ohne Ansicht bekommt [eine eigene](../dsl/scenarios.md#ein-szenario-das-keine-ansicht-zeichnet), die nicht im Text steht, das Diagramm zeigt es also weiterhin.

## Was eine Bearbeitung im Text ändert

Jede Bearbeitung ist eine einzige Änderung am Text, die ein einziges **Undo** zurücknimmt. Sie ändert nur die Zeilen der Schritte, um die es geht:

- Ein geänderter Schritt behält seine Einrückung und einen Kommentar am Ende seiner Zeile.
- Ein verschobener Schritt nimmt die Kommentare über ihm mit.
- Die übrigen Schritte bleiben, wie sie geschrieben sind.
- Eine Zeile im Bereich kann keinen Kommentar enthalten. Schreib Kommentare im Text.

Im Block eines Szenarios steht vielleicht nicht jeder Schritt in einer eigenen Zeile, etwa wenn ein Rahmen in einer einzigen steht. Dann wird der Block neu geschrieben, ohne die Kommentare darin, und die App sagt, dass sie den Text neu formatiert hat. Undo bringt die Kommentare zurück.

## Wenn eine Bearbeitung nicht zustande kommt

| Was nicht stimmt                                                                                        | Was geschieht                                                               |
| ------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------- |
| Der Text ließe sich nicht wieder einlesen, etwa weil ein Schritt ein Element nennt, das im Modell fehlt | Die Zeile behält, was du getippt hast, und der Grund steht unter den Zeilen |
| Der Text des Szenarios hat einen Fehler                                                                 | Der Bereich bittet dich, ihn zuerst im Text zu beheben                      |

Die Syntax der Schritte steht in der [DSL-Referenz](../dsl/scenarios.md).

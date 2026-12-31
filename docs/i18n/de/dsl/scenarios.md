# Szenarien

Ein Szenario sind die Schritte einer Interaktion, etwa einer Anmeldung: wer wem welche Nachricht sendet, der Reihe nach. Es steht im Modell neben den Elementen, als `name = scenario "Title" { … }`. Der Titel ist optional: Ohne ihn steht der Name des Szenarios an seiner Stelle.

Eine Ansicht `of` dieses Szenario zeichnet die Schritte als Sequenzdiagramm oder als nummerierte Linien zwischen Kästen (ein dynamisches Diagramm in C4). Dieselben Teilnehmer können an vielen Szenarien teilnehmen, und die Beziehungen des Modells bleiben eine Zusammenfassung davon, wer mit wem spricht.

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
  autonumber
}
```

## Schritte

Die Schritte sind Nachrichten, Aktivierungen, Notizen, Refs, Trennlinien, Verzögerungen und Rahmen.

| Schritt          | Geschrieben                                                                                      |
| ---------------- | ------------------------------------------------------------------------------------------------ |
| Eine Nachricht   | `user -> web "Log in"`: `->` ist ein Aufruf, `->>` eine asynchrone Nachricht, `-->` eine Antwort |
| Eine Aktivierung | `activate web`, dann `deactivate web`                                                            |
| Eine Notiz       | `note "text" over a b`, `note "text" left of a` oder `note "text" right of a`                    |
| Ein Ref          | `ref "text" over a b`                                                                            |
| Eine Trennlinie  | `divider "Later"`                                                                                |
| Eine Verzögerung | `delay "5 minutes"`                                                                              |
| Ein Rahmen       | `alt "valid" { … } else "invalid" { … }`                                                         |

Notizen und Refs nennen zuerst ihren Text. Eine Notiz oder ein Ref in der alten Reihenfolge, `note over a b "text"` oder `ref over a b "text"`, ist ein Fehler, der den richtigen Schritt zeigt.

### Rahmen

| Rahmen                                                                                     | Teile                                |
| ------------------------------------------------------------------------------------------ | ------------------------------------ |
| `alt`, `opt`, `loop`, `par`, `critical`, `break`, `group` sowie `seq` und `strict` aus UML | Optionale `else "label" { … }`-Teile |
| `neg`, `assert`, `ignore` und `consider` aus UML                                           | Ein Teil: Ein `else` ist ein Fehler  |

## Weitere Schritte für UML-Sequenzdiagramme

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

### Die Enden einer Nachricht

Eine Nachricht hat an mindestens einem Ende einen Teilnehmer.

| Geschrieben | Regel                  |
| ----------- | ---------------------- |
| `[`         | Beginnt eine Nachricht |
| `]`         | Beendet eine Nachricht |
| `found`     | Ist nur eine Quelle    |
| `lost`      | Ist nur ein Ziel       |

Wo ein Element `lost` oder `found` heißt, bedeutet das Wort trotzdem das Ende, mit einer Warnung. `new` wird nur dann als Schlüsselwort gelesen, wenn in derselben Zeile ein Name folgt.

### Namen von Nachrichten

- Die Namen von Nachrichten sind in ihrem Szenario eindeutig.
- `time`, `duration` und `before` nennen Nachrichten daraus; ein anderer Name oder der eines Elements ist ein Fehler.
- Eine Nachricht nimmt nicht den Namen eines Elements oder Szenarios in ihrem Umfang an, denn eine Bedingung würde ihn als dieses lesen.
- Entfernst du einen Teilnehmer, verschwinden auch seine Nachrichten und die Bedingungen, die sie nennen.

Eine Nachricht darf nicht wie ein Wort heißen, das einen Schritt beginnt: `activate`, `deactivate`, `destroy`, `note`, `divider`, `delay`, `ref`, `coregion`, `continuation`, `invariant`, `time`, `duration`, `autonumber`, der Operator eines Rahmens, `else` oder `before`.

Ein Schritt, der mit einem Namen endet (`activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to`, `before`), hat ihn in derselben Zeile.

### Die Reihenfolge der Schritte

Die Schritte werden in der geschriebenen Reihenfolge gelesen, auch in den Zweigen eines Rahmens, selbst bei `par`:

- ein Teilnehmer, den `new` erzeugt, kommt vor dieser Nachricht nicht vor;
- einer, den `destroy` beendet, kommt danach nicht mehr vor;
- also können zwei Zweige nicht jeder für sich denselben Teilnehmer erzeugen.

Die Nachrichten einer Coregion beginnen oder enden an ihrer Lebenslinie.

Ein Verstoß gegen eine dieser Regeln ist ein Fehler, der sagt, was du verschieben musst.

## Wo ein Szenario deklariert wird

Ein Szenario wird im Modellblock oder in einem Element deklariert. In einem Element besteht seine ID aus der ID des Elements und seinem Namen (`shop.checkout`), und seine Schritte bezeichnen Elemente von dort aus, wie die Beziehungen des Elements.

Der Name des Szenarios gehört zu den Elementnamen, also darf kein Element ihn haben. Ihn dort zu nennen, wo ein Element erwartet wird (`include login`, `a -> login`), ist ein Fehler, der dazu rät, das Szenario mit `view … of login` zu zeichnen.

## Eine Ansicht eines Szenarios

Wie die Schritte gezeichnet werden, entscheidet die Ansicht.

### Teilnehmer

| Die Ansicht        | Zeichnet                                                                  |
| ------------------ | ------------------------------------------------------------------------- |
| Hat kein `include` | Jedes Element, das die Schritte nennen                                    |
| Hat ein `include`  | Genau das, was es aufführt, wie in jeder Ansicht (`include user web api`) |
| Hat ein `exclude`  | Nicht das genannte Element oder keines in einem genannten Container       |

In einer Sequenz werden die Schritte eines Teilnehmers, den die Ansicht nicht zeichnet, nicht gezeichnet, mit einer Warnung.

### Die Reihenfolge der Lebenslinien

Die Lebenslinien stehen in der Reihenfolge, in der die Schritte sie zum ersten Mal nennen. `order api web user` bringt sie in diese Reihenfolge: Jede wird nach vorn gezogen, direkt vor die erste, die auf sie folgen muss, und die anderen behalten ihre Reihenfolge.

Wie in einer geschichteten Ansicht ordnet `order` je zwei benachbarte Namen. Ein Name, den die Ansicht nicht zeichnet, unterbricht dort die Kette, und das `order` wird als nicht eingehalten gemeldet.

Ohne `order` bekommt ein `include`, dessen Namen die Lebenslinien in eine andere Reihenfolge gebracht hätten, eine Warnung, die das passende `order` zeigt. Das ist die Reihenfolge, die `include` früher ergab, auch bei Namen neben einem Platzhalter oder Selektor.

```
view authentication of login {
  include user web              // these two, and no other participant
  order web user
}
```

### Die Nachrichten nummerieren

`autonumber` nummeriert die Nachrichten. In einer Sequenz zählt `autonumber` die gezeichneten Nachrichten, `1`, `2`, ohne Gliederung. Auf den Kästen sind die Nachrichten immer nummeriert: siehe [Nummern](#nummern).

### Layout

Eine Ansicht eines Szenarios wird mit `layout sequence` gezeichnet. Das bekommt sie ohne `layout`-Anweisung oder mit einer, die keinen Algorithmus nennt. DiaDraw schreibt den Algorithmus einer Szenarioansicht, wenn es ein anderer ist, auch `layout layered`.

## Ein Szenario auf Kästen

Mit einem Kastenlayout (`layered`, `fixed`, `grid`, …) zeichnet die Ansicht das Szenario auf den Kästen, wie die dynamischen Diagramme von C4.

| Teil des Szenarios               | Wird gezeichnet als                                                                                           |
| -------------------------------- | ------------------------------------------------------------------------------------------------------------- |
| Element, das die Schritte nennen | Ein Kasten, wie in jeder Ansicht: mit seinen Ports und in seinem Elternelement, wenn die Ansicht dieses zeigt |
| Nachricht                        | Eine Linie zwischen zwei Kästen, beschriftet mit Nummer und Text                                              |

```
view signin of login {
  layout layered direction right
}
```

### Nummern

Die Nachrichten sind der Reihe nach nummeriert, `1.`, `2.`. Ein Rahmen oder eine Coregion bekommt eine Nummer und nummeriert die Nachrichten darin unter dieser, durch alle ihre Teile hindurch: `3.1`, `3.2`, und die Nachrichten eines Rahmens darin `3.2.1`.

Auf den Kästen sind die Nachrichten immer nummeriert, also ergibt `autonumber` dort eine Warnung.

### Welche Nachrichten eine Linie bekommen

Die Ansicht zeichnet nur diese Linien, nicht die Beziehungen des Modells. Ein `connector` oder `route` zeichnet darin also nichts, mit einer Warnung.

| Eine Nachricht                                                               | Auf den Kästen                                                            |
| ---------------------------------------------------------------------------- | ------------------------------------------------------------------------- |
| Eine asynchrone (`->>`)                                                      | Eine asynchrone Linie                                                     |
| Ein Aufruf oder eine Antwort                                                 | Eine einfache Linie                                                       |
| Zu einem Element, das die Ansicht nicht zeichnet (`exclude bank.api.signin`) | Eine Linie zu seinem nächsten gezeichneten Vorfahren, wie bei jeder Linie |
| Mit einem Ende, das die Ansicht gar nicht zeichnet                           | Keine Linie und eine Warnung, die die Nachricht und dieses Ende nennt     |
| Zwischen einem Kasten und sich selbst oder einem Kasten darin                | Keine Linie und keine Warnung, wie bei einer dort geschriebenen Linie     |
| Eine verlorene, gefundene oder Gate-Nachricht                                | Keine Linie: An einem Ende hat sie keinen Kasten                          |

Eine Nachricht bis zum nächsten gezeichneten Vorfahren zu zeichnen, ist die Art, wie eine Ansicht weniger Einzelheiten zeigt. Eine Nachricht ohne Linie behält ihre Nummer.

Eine verlorene, gefundene oder Gate-Nachricht zeichnet nur die Sequenz, ebenso die anderen Schritte: Notizen, Aktivierungen, Refs, Trennlinien, Verzögerungen, Bedingungen und die Beschriftungen der Rahmen.

## Ein Szenario, das keine Ansicht zeichnet

Auch ein Szenario, das keine Ansicht zeichnet, bekommt ein Diagramm: Die App fügt eine nach ihm benannte Ansicht davon hinzu, vor allen anderen Ansichten, auch vor der Standardansicht von allem.

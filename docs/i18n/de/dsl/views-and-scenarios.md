# Ansichten und Szenarien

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

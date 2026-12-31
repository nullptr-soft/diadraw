# Beziehungen

Eine Beziehung ist eine Linie zwischen zwei Elementen: ein Aufruf, ein Datenfluss, eine Abhängigkeit. Du deklarierst sie einmal im Block `model`, und jede Ansicht, die beide Enden zeigt, zeichnet sie.

```diadraw example
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db  = container "Orders DB"
    web -> db "writes" classifier "SQL"
  }
  customer -> shop.web "places order"
}

view main {
  include customer shop.web shop.db
}
```

Nach dem Ziel können eine Beschriftung und beliebige von `classifier`, `tag`, `style` und `prop` stehen, wie bei Elementen. Die Beschriftung und die Klassifikatoren zeigt das Diagramm an der Linie.

In der Web-App und in der Desktop-App schreibt die Zeichenfläche denselben Text für dich:

| Ziel                                     | So geht es                                                                               | Was geschrieben wird  |
| ---------------------------------------- | ---------------------------------------------------------------------------------------- | --------------------- |
| Eine Linie zeichnen                      | Zieh den runden Griff rechts an einem ausgewählten Element auf ein anderes               | `web -> db`           |
| Sie ohne Ziehen zeichnen                 | Wähle **Connect** in der Leiste neben der Auswahl und klicke dann auf das andere Element | `web -> db`           |
| Sie beschriften                          | Wähle die Linie aus und dann **Edit label** in der Leiste daneben                        | `web -> db "writes"`  |
| Sie umdrehen                             | Wähle **Reverse** in derselben Leiste                                                    | `db -> web "writes"`  |
| Sie auf etwas anderes zeigen lassen      | [Zieh den Kreis an einem ihrer Enden](reconnecting-lines.md)                             | `web -> api "writes"` |
| Ihr an jedem Ende eine Pfeilspitze geben | Wähle **Both ways** bei **Arrow** unter Properties                                       | `web <-> db "writes"` |

## Pfeile

| Pfeil       | Gezeichnet als                        | Üblicher Zweck                              |
| ----------- | ------------------------------------- | ------------------------------------------- |
| `->`        | Durchgezogene Linie, eine Pfeilspitze | Ein Aufruf, eine Anfrage, eine Abhängigkeit |
| `->>`       | Gestrichelte Linie (die Art `async`)  | Ein asynchroner Ablauf                      |
| `<->`       | Pfeilspitzen an beiden Enden          | Ein Austausch in beide Richtungen           |
| `-[kind]->` | In der Notation dieser Art            | Was die Linie in UML bedeutet               |

Die Art in `-[kind]->` sagt, was die Linie bedeutet, und bringt ihre Notation mit. Mit der Bibliothek uml zeichnet `-[uml:inherits]->` ein leeres Dreieck und `-[uml:composes]->` eine gefüllte Raute.

`->>` ist kurz für `-[async]->`, und `<-[kind]->` hat Pfeilspitzen an beiden Enden. Siehe [Beziehungsarten](../dsl/relationship-kinds.md).

Im Modell ist `-->` ein Fehler: Schreib `->>` für einen asynchronen Ablauf oder `->` für einen einfachen Pfeil. In einem Szenario ist `-->` eine Antwort (siehe [Szenarien](../dsl/scenarios.md)).

Unter Properties stellt das Feld **Arrow** einer ausgewählten Linie sie auf **One way** oder **Both ways**. Es schreibt den Pfeil in den Text, und der Rest der Linie bleibt (siehe [Eigenschaften einer Beziehung](relationship-properties.md#die-rubrik-general)).

## Linienenden und Linienstile

Der Pfeil gibt einer Linie ihr übliches Aussehen. Für alles andere, etwa einen offenen Pfeil, eine Raute, Krähenfüße, eine gepunktete, doppelte oder gebogene Linie, gib der Beziehung einen Stil. Siehe [Linienenden und Linienstile](line-styles.md).

## Endpunkte und Ports

Ein Endpunkt ist ein Element, so geschrieben, wie man es von der Stelle aus nennt, an der die Beziehung deklariert ist: `web` in `shop { … }`, `shop.web` überall.

Ein Port ist ein Kind der Art `port`, gezeichnet als kleines Quadrat am Rand seines Besitzers. Eine Linie zu `api.http` setzt an diesem Port an:

```diadraw example
model {
  web = container "Web app"
  api = container "API" {
    http = port "HTTP"
  }
  web -> api.http "calls"
}

view main {
  include *
}
```

Ein Stilblock setzt den Port auf eine Seite: `style api.http { side north }` (siehe [Ports](../dsl/ports-and-groups.md)).

### Ports und Schnittstellen auf der Zeichenfläche hinzufügen

Wähle ein Element aus und dann einen Befehl im Menü **Diagram**. Eine UML-Schnittstelle kommt ebenso an einen Port: Wähle zuerst den Port aus.

| Befehl                     | Was er ergänzt                | Was geschrieben wird                                                                |
| -------------------------- | ----------------------------- | ----------------------------------------------------------------------------------- |
| **Add port**               | Einen Port am Element         | `port1 = port "New port"`, im Rumpf des Elements                                    |
| **Add provided interface** | Eine Kugel neben dem Element  | `interface1 = uml:interface "New interface"` und `api -[uml:provides]-> interface1` |
| **Add required interface** | Eine Buchse neben dem Element | Dasselbe, mit `uml:requires`                                                        |

**Add port** steht auch im Rechtsklickmenü und unter **⋯** neben der Auswahl. Was du hinzugefügt hast, ist ausgewählt, du kannst es also unter Properties gleich umbenennen.

Für einen Port gilt:

- Leere seine Beschriftung auf der Zeichenfläche oder unter Properties, dann hat er keinen Namen (`port1 = port ""`).
- Ein Port enthält nichts, er kann also keine eigenen Ports bekommen.
- **Side** unter Properties ist die Seite seines Besitzers, an der er sitzt.
- **From its line**, die erste Auswahl bei **Side**, lässt seine erste Linie entscheiden. Ein Port ohne Linie sitzt auf der Westseite.

Für eine Schnittstelle gilt:

- Sie wird neben dem Element oder neben dem Besitzer eines Ports geschrieben, zusammen mit ihrer Linie.
- Das Dokument bekommt `import "uml"`, wenn es die Bibliothek uml noch nicht hatte.
- Um aus einer Kugel eine Buchse zu machen oder umgekehrt, wähle ihre Linie aus und dann **Diagram ▸ Switch interface**.

Wie eine Linie geschrieben wird, die du selbst zwischen einer Schnittstelle und einem anderen Element zeichnest, hängt von diesem Element ab:

| Das andere Ende                                                                                                                 | Die Linie wird geschrieben als                                                |
| ------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------- |
| Ein Port oder eine Klasse, eine Komponente, ein Teil, ein Knoten, ein Gerät, eine Ausführungsumgebung oder ein Artefakt aus uml | Bereitstellung der Schnittstelle durch dieses Element                         |
| Alles andere, etwa eine `component` aus C4 oder ein Kommentar                                                                   | Eine einfache Linie. Um ihm eine Schnittstelle zu geben, nimm die Menübefehle |

Siehe [Bereitgestellte und benötigte Schnittstellen](../dsl/provided-and-required-interfaces.md).

### Eine Buchse mit einer Kugel verbinden

Zieh die Schnittstelle der Buchse auf die der Kugel oder die Kugel auf die Buchse und lass los. Beim Ziehen ist das Ziel umrandet, mit **join** und seinem Namen. Danach werden beide als eine einzige Kugel in einer Buchse gezeichnet.

Im Text ist das eine einzige Änderung:

| Was                                                                        | Was damit passiert                                             |
| -------------------------------------------------------------------------- | -------------------------------------------------------------- |
| Die Linien, die die gezogene Schnittstelle bereitstellen oder benötigen    | Sie wechseln zur anderen Schnittstelle                         |
| Eine verschobene Linie, die eine schon vorhandene Wort für Wort wiederholt | Sie verschwindet, wenn sie keinen Namen und nichts an sich hat |
| Die gezogene Schnittstelle                                                 | Sie verschwindet auch, sofern nichts sie noch braucht          |

Eine Linie zählt auch dann als bereitstellend oder benötigend, wenn sie es über eine deklarierte Art ist, etwa `kind uses = uml:requires`.

In zwei Fällen bleibt die gezogene Schnittstelle im Text:

- Sie sagt mehr als ihren Namen: eine Beschreibung, Tags oder einen Stilblock.
- Etwas anderes nennt sie noch: eine Notiz oder ein Hinweis neben ihr, eine Linie anderer Art oder eine andere Ansicht, die sie beim Namen einschließt.

Eine Linie zwischen denselben zwei Elementen kann eine neue abgeleitete ID bekommen (`shop->pay#2`). Durch Ziehen lassen sich die beiden nicht wieder trennen, denn eine Schnittstelle ist ein einziges Symbol. Undo bringt sie zurück, und eine Linie kannst du an eine andere Schnittstelle hängen, indem du ihr Ende ziehst.

## Eine Linie neu verbinden

Um eine Linie auf ein anderes Element, einen anderen Port oder eine andere Linie zeigen zu lassen, wähle sie aus und zieh den kleinen Kreis an einem ihrer Enden dorthin. Der Text ändert sich nur dort, wo dieses Ende steht. [Linien neu verbinden](reconnecting-lines.md) beschreibt die Schritte, wohin ein Ende kann und wie das neue geschrieben wird.

## Eine Linie an einer Linie enden lassen

Eine Abhängigkeit von einer Assoziation oder eine Prüfung an einem Aufruf endet an einer Linie und nicht an einem Element. Leg das Ende auf dieser Linie ab, und der Text nennt es beim Namen der Linie: `audit -> calls`. Siehe [Eine Linie an einer Linie enden lassen](reconnecting-lines.md#eine-linie-an-einer-linie-enden-lassen).

## Eine Linie als Konnektoren zeichnen

Eine lange Linie oder eine, die quer durch das ganze Diagramm läuft, lässt sich stattdessen als Paar kleiner beschrifteter Kreise zeichnen. Einer sitzt an der Quelle, mit einer kurzen Linie hinein, und einer am Ziel, mit einer kurzen Linie heraus.

1. Wähle die Linie aus und dann **Diagram ▸ Draw connectors…**.
2. Tippe die gemeinsame Beschriftung der beiden Kreise ein, etwa `A`. Die App schlägt eine vor, die kein anderer Konnektor der Ansicht hat.

Die Ansicht bekommt `connector "A" a -> b`. Ein `route`, das die Linie dort hatte, verschwindet, denn Konnektoren haben keine Knickpunkte.

| Ziel                               | So geht es                                                        |
| ---------------------------------- | ----------------------------------------------------------------- |
| Die Beschriftung ändern            | Wähle noch einmal **Draw connectors…** und tippe eine andere ein  |
| Sie wieder als eine Linie zeichnen | Wähle noch einmal **Draw connectors…** und leere die Beschriftung |

Konnektoren gehören zur Ansicht: Im Modell und in jeder anderen Ansicht bleibt die Linie, wie sie ist. Eine Sequenzansicht zeichnet Schritte, keine Linien, und deshalb auch keine Konnektoren. Siehe [Konnektoren](../dsl/connectors.md).

## IDs von Beziehungen

Jede Beziehung hat eine ID. Im Diagramm siehst du sie nie, aber ein `route`, die Zeichenfläche und exportiertes SVG zeigen damit auf eine bestimmte Linie.

| Die Linie                | Ihre ID                                                |
| ------------------------ | ------------------------------------------------------ |
| `web -> api`, ohne Namen | `web->api`, aus ihren Enden. Sie ändert sich mit ihnen |
| `calls = web -> api`     | `calls`, auf Dauer                                     |

Alles Weitere steht unter [IDs und Namen von Beziehungen](relationship-ids.md): wann du eine Linie benennst, wie ein `route` sie nennt und was neues Verbinden mit beiden macht.

## Siehe auch

- [DSL-Referenz: Semantik](../dsl/semantics.md) für die genauen Regeln.
- [Routen](../dsl/routes.md) für `route` und [Freie Diagramme](../dsl/freeform.md) für die anderen Layouthinweise.
- [Von Hand in festen Ansichten zeichnen](fixed-views.md) für das Knicken von Linien auf der Zeichenfläche.
- [Linien neu verbinden](reconnecting-lines.md) für das Verschieben eines Linienendes auf der Zeichenfläche.

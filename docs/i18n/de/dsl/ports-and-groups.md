# Ports und Gruppen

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

- `in` nennt eine Gruppe oder mehrere, jede vom innersten Bereich nach außen, vorher oder später deklariert, auf derselben Zeile wie `in`. Elemente und Linien können es haben; es ist eine Klausel und wird einmal geschrieben. Auf einer Linie steht es im Kopf, vor den Zeilen `source` und `target` (auf der Zeile eines Endes geschrieben, beendet es dessen Angaben). Nach der ersten Gruppe beendet das Wort einer anderen Klausel oder eine Endangabe (`tag`, `source`, `shared` …), die Zeile eines Bereichs oder ein Text-Fakt die Liste; ein Fakt mit einem Wort oder Namen tut das nicht, daher stehen Fakten vor `in` ([Fakten von Arten](libraries-and-facts.md#fakten-von-arten)). Also steht eine so benannte Gruppe der obersten Ebene zuerst, und eine verschachtelte wird mit einem Pfad mit `.` geschrieben (`p.source`) oder steht zuerst, wenn ein Element dort jeden solchen Pfad belegt.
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

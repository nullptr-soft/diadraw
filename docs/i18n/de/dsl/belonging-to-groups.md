# Zugehörigkeit zu Gruppen

Manche Gruppen verlaufen quer zum Baum der Elemente: die Aktivitätsbereiche (Swimlanes) oder ein Unterbrechungsbereich. Eine Generalisierungsmenge gruppiert nur Linien. Ein Element oder eine Linie nennt mit `in` die Gruppen, zu denen es oder sie gehört, und bleibt, wo es oder sie deklariert ist:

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

`in` ist nicht `group "Build" { … }`, das die darin geschriebenen Deklarationen gruppiert.

## Die Angabe schreiben

- `in` nennt eine oder mehrere Gruppen, in derselben Zeile wie `in`.
- Jede Gruppe wird vom innersten Umfang nach außen gesucht, davor oder danach deklariert.
- Sowohl ein Element als auch eine Linie kann die Angabe haben. Es ist eine einzige Angabe, einmal geschrieben: Ein zweites `in` ergibt eine Warnung, und das letzte gewinnt.
- Bei einer Linie steht sie im Kopf, vor den Zeilen `source` und `target`. In der Zeile eines Endes beendet sie dessen Fakten.

### Wo die Liste endet

Nach der ersten Gruppe kann das nächste Wort die Liste beenden:

| Das nächste Wort                                                                     | Beendet es die Liste?                                                 |
| ------------------------------------------------------------------------------------ | --------------------------------------------------------------------- |
| Das Wort einer anderen Angabe oder ein Fakt eines Endes: `tag`, `source`, `shared` … | Ja                                                                    |
| Eine Abschnittszeile oder ein Textfakt                                               | Ja                                                                    |
| Ein Fakt mit einem Wort oder Namen                                                   | Nein, also stehen Fakten vor `in` ([Fakten einer Art](kind-facts.md)) |

Eine Gruppe, deren Name die Liste beenden würde, wird dort mit einem Pfad mit `.` geschrieben (`p.source`). Liegt sie auf der obersten Ebene oder belegt dort ein Element jeden solchen Pfad, wird sie von der obersten Ebene aus geschrieben: `.source` (siehe [Verweise](references-and-diagnostics.md#von-der-obersten-ebene-aus)).

## Was eine Gruppe sein kann

| Für         | Eine Gruppe ist                                                                |
| ----------- | ------------------------------------------------------------------------------ |
| Ein Element | Jedes Element, das [andere enthalten kann](what-can-contain-other-elements.md) |
| Eine Linie  | Jedes Element außer einem Port. Eine Linie ist nie eine Gruppe                 |

Eine Gruppe kann nicht das Element selbst sein, nicht, was es enthält, und nicht, worin es enthalten ist. Eine zweimal genannte Gruppe ergibt eine Warnung.

Auch ein Port gehört zu keiner Gruppe: Er sitzt am Rand seines Besitzers, also steht `in` beim Besitzer.

Wird eine Gruppe entfernt, verschwindet sie aus dem `in` ihrer Mitglieder; wird sie umbenannt, wird es angepasst.

## Wie eine Ansicht eine Gruppe zeichnet

Wie eine Ansicht eine Gruppe zeichnet, ergibt sich aus ihrer Form.

| In einer Ansicht                                   | Eine Gruppe wird gezeichnet als                                                                    |
| -------------------------------------------------- | -------------------------------------------------------------------------------------------------- |
| `layered`, wenn die Form der Gruppe `swimlane` ist | Eine Lane: Ihre Mitglieder stehen in ihrem Streifen, und Lanes liegen quer zum Fluss nebeneinander |
| `layered`, wenn sie eine andere Form hat           | Ein Rahmen um ihre Mitglieder, wie ein Unterbrechungsbereich                                       |
| `tree`, `grid`, `radial` oder `force`              | Ein Rahmen um ihre Mitglieder, auch bei einer `swimlane`-Gruppe                                    |
| `fixed`                                            | Ein Rahmen um ihre Mitglieder, wenn die Gruppe nicht angeheftet ist                                |

Eine Kategoriemenge oder ein exklusiver Bogen ist die Ausnahme: Sie enthalten Linien und werden aus ihnen gezeichnet (siehe [Kategoriemengen und exklusive Bögen](category-sets-and-exclusive-arcs.md)).

Eine Linie zu einer Gruppe endet an ihrem Rahmen. Eine Gruppe in einem Container bleibt darin.

### Lanes, die sich kreuzen

Wenn zwei Lanes ein gemeinsames Mitglied haben, kreuzen sie sich und bilden ein Raster. Die einen verlaufen quer zum Fluss, die anderen längs dazu, wie Aktivitätsbereiche in zwei Dimensionen.

Wenn drei Lanes jeweils ein Mitglied mit den beiden anderen teilen, können sie kein Raster bilden. Von zwei sich kreuzenden Lanes, die in dieselbe Richtung verlaufen würden, wird die später deklarierte als Rahmen um ihre Mitglieder gezeichnet.

## Lanes und Gruppen von BPMN

Lanes und Gruppen von BPMN sind solche Gruppen. Ein Flussknoten gehört zu seinem Pool und sagt, welche Lane ihn aufführt. Ihn in eine andere Lane zu verschieben, ändert also eine Angabe, nicht seine ID:

```
import "bpmn"

model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales"
    billing = bpmn:lane "Billing"
    review = bpmn:usertask "Review order" loop parallel in sales
    charge = bpmn:servicetask "Charge card" in billing audited
    review -> charge
  }
  audited = bpmn:group "Audited"    // a group (a category value) gathers across lanes and pools
}
```

Eine `bpmn:lane` besitzt nur ihre untergeordneten Lanes: Eine verschachtelte Lane wird in ihrer Lane deklariert. Alles andere, was in einer Lane deklariert ist, ist ein Fehler, der das richtige `in` zeigt.

Ein automatisches Layout ordnet verschachtelte Lanes noch nicht an: Die äußere Lane wird nicht als Streifen ihrer untergeordneten Lanes gezeichnet. Eine fixed-Ansicht und jede importierte Datei zeichnen sie dort, wo sie angeheftet sind.

### Zugehörigkeiten, die BPMN nicht ausdrücken kann

Jede davon ergibt eine Warnung:

- Eine Lane eines anderen Prozesses als dem, in dem das Element direkt deklariert ist: aus einem anderen Pool, dem Pool um seinen Teilprozess oder eine Lane auf der obersten Ebene des Modells.
- Zwei Lanes aus einer Lane-Menge: `in sales billing`.
- Eine Lane und die Lane, die sie enthält.

### Import und Export

BPMN-Import und -Export lesen und schreiben die Mitglieder einer Lane als ihre `flowNodeRef`s und die einer Gruppe als `categoryValueRef` jedes Flusselements darin.

Der DMN-Import schreibt die Entscheidungen eines Entscheidungsdienstes als `in` diesem Dienst, denn die Entscheidungen von DMN gehören zum Modell, und ein Dienst führt sie nur auf. Bei jeder, die keine Ausgabe des Dienstes ist, schreibt er `encapsulated true`.

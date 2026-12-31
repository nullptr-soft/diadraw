# Was die Elemente einer Art enthalten können

Vier Schlüssel einer Art sagen, was ihre Elemente enthalten und worauf sie sitzen.

| Schlüssel           | Was er sagt                                                                                         |
| ------------------- | --------------------------------------------------------------------------------------------------- |
| `canContain: false` | Ihre Elemente können keine anderen Elemente enthalten                                               |
| `owns`              | Die einzigen Arten, die ein Element der Art in sich haben darf                                      |
| `closed: true`      | Die Kinder eines Elements sind seine Definition und werden in einer Ansicht des Elements gezeichnet |
| `on: true`          | Ihre Elemente sitzen am Rand eines anderen Elements                                                 |

## Arten, die keine anderen enthalten können

`canContain: false` sagt, dass ihre Elemente keine anderen Elemente enthalten können, so wie ein Akteur oder eine Entscheidung. Daraus folgt dreierlei:

- Ein Element in einem solchen Element zu deklarieren, ist ein Fehler.
- Die Importer schreiben eine Form, die in einem solchen Element gezeichnet ist, daneben.
- Auf der Zeichenfläche lässt sich nichts in ein solches Element ziehen.

| `canContain` | Was gilt                                                              |
| ------------ | --------------------------------------------------------------------- |
| Weggelassen  | Die Art, auf der sie aufbaut, entscheidet                             |
| `true`       | Die Art kann andere enthalten, auch wenn ihre Grundlage es nicht kann |

`true` bewirkt nichts bei einer Portart, die nichts enthält: `lib build` warnt davor.

Ein Port sitzt am Rand eines Elements und ist nicht darin enthalten. Ein Element, das keine anderen enthalten kann, kann also Ports haben.

### In den mit DiaDraw gelieferten Bibliotheken

Von den eingebauten Arten können `person`, `decision`, `start`, `end` und `port` keine anderen enthalten. In den Bibliotheken sind es diese:

| Bibliothek  | Die Arten, die keine anderen enthalten können                                                                                                                 |
| ----------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `uml`       | `actor`, `usecase`, `interface` und 28 weitere: siehe unter der Tabelle                                                                                       |
| `bpmn`      | Ereignisse, Gateways, Aufgaben, `callactivity`, Daten, `message`, `annotation`, `choreographytask`, `callchoreography`, `conversation` und `callconversation` |
| `flowchart` | Jede Art außer `loop` und `predefined`                                                                                                                        |
| `cmmn`      | Aufgaben, `milestone`, Ereignis-Listener, Kriterien und `annotation`                                                                                          |
| `er`        | `category` und `arc`                                                                                                                                          |
| `dmn`       | Jede Art außer `decisionservice` und `group`                                                                                                                  |

In der Bibliothek `uml` können es diese nicht: `actor`, `usecase`, `interface`, `action`, `sendsignal`, `acceptevent`, `accepttime`, `callbehavior`, `association`, `collaborationuse`, `objectnode`, `parameternode`, `expansionnode`, `generalizationset`, `comment` und `constraint`. Auch die Pins nicht und nicht die Symbole, die einen Fluss oder einen Zustand steuern: `initial`, `final`, `fork`, `decision`, `shallowhistory` und ähnliche.

Die Dienste von `aws` und `gcp` können es, denn ein VPC enthält Subnetze, und ein Deployment läuft in einem Dienst.

## Was eine Art besitzt

`owns` ist eine Liste von Arten der Bibliothek. Nur sie darf ein Element der Art in sich haben; eine Art, die auf einer davon aufbaut, zählt mit. Alles andere, was darin deklariert wird, ist ein Fehler, der das `in` zeigt, das stattdessen zu schreiben ist.

Die Lane der Bibliothek `bpmn` hat `"owns": ["lane"]`. Eine Lane besitzt ihre untergeordneten Lanes; ihre Flussknoten bleiben im Pool und nennen die Lane mit `in`.

Ein Element, das mit `in` eine solche Gruppe nennt, bekommt in drei Fällen eine Warnung:

- Es ist nicht direkt im Besitzer der Gruppe deklariert.
- Es ist in zwei Gruppen eines Besitzers.
- Es ist in einer Gruppe und in der Gruppe, die diese enthält.

Die Sprache prüft `owns` nur bei den eingebauten Bibliotheken.

## Geschlossene Arten

`closed: true` macht die Kinder eines Elements zu seiner Definition.

| Die Ansicht                                                  | Was gezeichnet wird                   |
| ------------------------------------------------------------ | ------------------------------------- |
| Eine Ansicht von allem: `*`, und eine Art oder ein Tag darin | Das Element selbst, ohne seine Kinder |
| `view … of` mit dem Element                                  | Seine Kinder                          |
| Eine Ansicht, die eines der Kinder nennt                     | Dieses Kind                           |

Der vordefinierte Prozess der Bibliothek `flowchart` ist geschlossen: Das Hauptdiagramm zeichnet den Aufruf und eine Ansicht davon das Unterprogramm.

## Arten, die auf einem anderen Element sitzen

`on: true` sagt, dass ihre Elemente am Rand eines anderen Elements sitzen: `bpmn:boundary … on review`. Zweierlei bekommt eine Warnung:

- Ein Element der Art ohne `on`.
- Ein Element mit `on`, dessen Art eine andere ist, die auf derselben Art aufbaut. Die Warnung sagt, dass diese hier zu schreiben ist.

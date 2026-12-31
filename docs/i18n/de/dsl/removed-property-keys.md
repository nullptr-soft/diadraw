# Entfernte Eigenschaftsschlüssel

Einiges von dem, was ein Modell sagt, wurde früher als Eigenschaft geschrieben, etwa `prop "uml.attributes" "…"`. Heute ist es eine Angabe, eine Art oder ein Fakt, und der alte Schlüssel ist ein Fehler, der zeigt, was du schreiben sollst.

## Schlüssel, die jetzt Angaben sind

| Entfernter Schlüssel                    | Schreibe                                                |
| --------------------------------------- | ------------------------------------------------------- |
| `uml.attributes`                        | [`attribute "…"`](compartments-and-ends.md)             |
| `uml.methods`                           | `method "…"`                                            |
| `uml.sourceMultiplicity`                | [`source multiplicity "…"`](relationship-ends.md)       |
| `uml.targetMultiplicity`                | `target multiplicity "…"`                               |
| `bpmn.attachedTo`, `bpmn.attachedToRef` | [`on`](attached-elements.md) und den Namen des Elements |

## BPMN-Schlüssel, die jetzt Arten und Fakten sind

Die Arten und [Fakten](kind-facts.md) der Bibliothek bpmn haben diese Schlüssel ersetzt.

`bpmn.type` ist die Art des Elements, etwa `bpmn:usertask`. Ein Teilprozess mit `bpmn.triggeredByEvent` ist ein `bpmn:eventsubprocess`. `bpmn.initiatingParticipantRef` ist der Fakt `initiator` mit dem Namen des Teilnehmers.

Die übrigen Schlüssel eines Elements sind diese Fakten:

| Entfernter Schlüssel                         | Schreibe                                   |
| -------------------------------------------- | ------------------------------------------ |
| `bpmn.loop`, `bpmn.loopType`                 | `loop parallel`                            |
| `bpmn.eventDefinitions`                      | `trigger timer`                            |
| `bpmn.parallelMultiple`                      | `trigger parallelmultiple`                 |
| `bpmn.isInterrupting`, `bpmn.cancelActivity` | `interrupting false`                       |
| `bpmn.isForCompensation`                     | `compensation true`                        |
| `bpmn.instantiate`                           | `instantiate true`                         |
| `bpmn.eventGatewayType`                      | `parallel true`                            |
| `bpmn.isCollection`                          | `collection true`                          |
| `bpmn.default`                               | `default true` bei der Linie, die er nennt |

Die Schlüssel einer Linie sind diese Fakten:

| Entfernter Schlüssel        | Schreibe               |
| --------------------------- | ---------------------- |
| `bpmn.isDefault`            | `default true`         |
| `bpmn.condition`            | `condition "approved"` |
| `bpmn.associationDirection` | `towards target`       |

`bpmn.condition` eines Bedingungsereignisses bleibt eine Eigenschaft: Es ist das, was der Auslöser des Ereignisses nennt.

Bei einer bpmn-Art ohne diesen Fakt sagt der Fehler, dass du den Schlüssel entfernen sollst. Die Ausnahme ist `bpmn.triggeredByEvent "true"` bei einem Ad-hoc-Teilprozess oder einer Transaktion. Das ist ein BPMN-Attribut, das kein Fakt enthält. Es bleibt deshalb als `prop "bpmn.attr.triggeredByEvent"` erhalten, so wie es der BPMN-Import behält.

## Wie ein BPMN-Attribut geschrieben wird

Ein BPMN-Attribut, das keine Art und kein Fakt enthält, bleibt als Eigenschaft erhalten, geschrieben `bpmn.<name>` oder `bpmn.attr.<name>`:

| Das Attribut                                                                                            | Seine Schreibweise                                                                                |
| ------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------- |
| Eines, das ein Fakt der Art des Elements oder der Linie für deren BPMN-Typ sagt                         | Der Fakt. `bpmn.attr.<name>` ist derselbe Fehler wie der entfernte Schlüssel                      |
| Eines, das der Export selbst aus einer Eigenschaft schreibt                                             | `prop "bpmn.<name>"`, das der Fehler bei `bpmn.attr.<name>` zeigt                                 |
| Eines, das der Export selbst aus dem Element oder der Linie schreibt                                    | Keine. Beide Schreibweisen sind Fehler                                                            |
| Eines aus dem BPMN-Schema, das der Export aus `prop "bpmn.<name>"` zurückschreibt                       | `prop "bpmn.<name>"`, wie es der Import schreibt. `bpmn.attr.<name>` ist ein Fehler, der es zeigt |
| Das eines Herstellers, eines mit entferntem Schlüssel und eines, das der Export für etwas anderes liest | `bpmn.attr.<name>`, wie der Import sie behält                                                     |

Die Tabellenzeilen meinen diese Attribute:

- Ein Fakt nennt `isInterrupting` eines Starts, `default` eines Gateways und `associationDirection` einer Assoziation, damit ein Fakt nur eine Schreibweise hat.
- Aus einer Eigenschaft schreibt der Export `id` bei jedem Element und jeder Linie, `processRef` eines Pools, `calledElement` einer Aufrufaktivität und `dataObjectRef` eines Verweises auf ein Datenobjekt.
- Er schreibt auch `messageRef` eines Nachrichtenflusses aus einer Eigenschaft, außer wenn dessen Fakt `message` es nennt. `prop "bpmn.messageRef"` neben diesem Fakt ist ebenfalls ein Fehler.
- Aus dem Element oder der Linie schreibt der Export `name`, `sourceRef` und `targetRef` einer Linie und `categoryValueRef` einer Gruppe. Der Fehler zeigt `name` als den Namen des Elements oder die Beschriftung der Linie.
- Attribute des Schemas sind `implementation`, `messageRef`, `startQuantity` und andere, etwa `prop "bpmn.messageRef"` einer Sendeaufgabe.
- Für etwas anderes liest der Export `messageRef` eines Ereignisses, das zu dessen Nachrichtendefinition gehört, und `isExecutable`, das zum Prozess eines Pools gehört.

### Dieselben Regeln an anderen Stellen

- Diese Regeln gelten, ohne die über Fakten, auch bei Elementen von Arten aus keiner Bibliothek, nach dem BPMN-Typ, den der Export ihnen gibt.
- Ein `group` und eine darauf deklarierte Art sind eine Gruppe.
- Der Typ einer einfachen Linie ergibt sich beim Export aus ihren Enden, deshalb musst du ihren `name`, in beiden Schreibweisen, einfach entfernen.
- Eine Datenassoziation hat in BPMN keinen Namen, ihre Beschriftung wird also nicht geschrieben.

### Zwei Schlüssel, die nur an einer Stelle gelesen werden

| Eigenschaft                | Ein Fehler                                  |
| -------------------------- | ------------------------------------------- |
| `prop "bpmn.isExecutable"` | außerhalb eines Pools                       |
| `prop "bpmn.messageRef"`   | bei einem Ereignis ohne Nachrichtenauslöser |

Der Fehler zeigt die Schreibweise, die bleibt, `bpmn.attr.<name>`, oder `trigger message` bei einem Ereignis einer bpmn-Art, das keinen Auslöser angibt.

Ein Nachrichtenauslöser ist ein `trigger message`. Es ist auch ein `trigger multiple` oder `parallelmultiple`, dessen durch Kommas getrennte Liste `bpmn.triggers` message enthält oder leer ist.

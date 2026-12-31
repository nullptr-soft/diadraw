# Beziehungsarten

Die Art einer Beziehung sagt, was die Linie bedeutet, und bestimmt, wie sie gezeichnet wird. Sie steht im `-[kind]->`:

```
import "uml"

kind weak = relationship { dashed true dashPattern "2 3" }
kind ping = async { stroke "#7c3aed" }

model {
  book -[uml:inherits]-> item
  library -[uml:composes]-> item "catalogue"
  orders ->> billing "order placed"      // -[async]->
  cache -[weak]-> store
  a <-[ping]-> b                         // both ends
}

style relationship uml:inherits { stroke "#999999" }
```

## Die Art schreiben

| Geschrieben      | Was es ist                                                                 |
| ---------------- | -------------------------------------------------------------------------- |
| `a ->> b`        | Die eingebaute Art `async`, gestrichelt gezeichnet                         |
| `a -[kind]-> b`  | Jede Art: `async`, eine deklarierte oder `alias:kind` aus einer Bibliothek |
| `a <-[kind]-> b` | Die Art, mit Pfeilspitzen an beiden Enden                                  |

Eine Art, deren Richtung ein Fakt ist, nimmt kein `<-` an. Eine Assoziation zu beiden Enden schreibst du als `-[bpmn:association]-> … towards both`, und `<-[bpmn:association]->` ergibt eine Warnung.

`print` schreibt `->>` für `async`, `-[kind]->` für andere Arten und `->` ohne Art. Tags bleiben freie Etiketten: Sie stehen nicht mehr für die Bedeutung einer Linie.

## Arten aus Bibliotheken

| Bibliothek  | Beziehungsarten                                                                                                                                                                                                                                                                                                  |
| ----------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `uml`       | `associates`, `connects`, `inherits`, `realizes`, `substitutes`, `binds`, `composes`, `aggregates`, `depends`, `requires`, `provides`, `imports`, `merges`, `applies`, `deploys`, `manifests`, `flows`, `extension`, `extends`, `includes`, `annotates`, `transition`, `controlflow`, `objectflow`, `interrupts` |
| `bpmn`      | `messageflow`, `association`, `dataassociation`, `conversationlink`                                                                                                                                                                                                                                              |
| `flowchart` | `transport`, `link`, `deferred`, `jump`, `annotates`                                                                                                                                                                                                                                                             |

Bibliotheken deklarieren ihre eigenen unter `relationships` in ihrem Manifest (siehe [Beziehungsarten im Manifest](../libraries/relationships.md)).

### Schlüsselwörter an UML-Linien

Die Schlüsselwortabhängigkeiten der Bibliothek uml schreiben ihr Schlüsselwort an die Linie:

| Geschrieben                            | Was gezeichnet wird                                                      |
| -------------------------------------- | ------------------------------------------------------------------------ |
| `-[uml:imports]->`                     | «import»                                                                 |
| `-[uml:includes]->`                    | «include»                                                                |
| `-[uml:deploys]->`                     | «deploy»                                                                 |
| `-[uml:merges]-> classifier "deep"`    | «merge, deep»: Ein `classifier` an der Linie folgt auf das Schlüsselwort |
| `-[uml:depends]-> classifier "access"` | «access», ein privater Import                                            |

Ein Schlüsselwort einer anderen Art schreibst du als `uml:depends` mit diesem Klassifikator, wie den privaten Import. Eine unterbrechende Kante, `uml:interrupts`, hat in der Mitte einen Blitz.

## Eigene Arten

`kind name = relationship { … }` deklariert eine eigenständige Beziehungsart. `kind name = async`, `= uml:depends` oder `= weak` baut auf einer anderen auf.

- Die Schlüssel sind die eines Stilblocks für Beziehungen und werden über die Zeichnung der Grundlage gezeichnet.
- Eine Beziehungsart hat kein `shape`.

## Stilblöcke für eine Art

Ein Stilblock für eine Beziehungsart beginnt mit `relationship`: `style relationship uml:inherits { … }`.

- Der Block einer Art erreicht auch die Arten, die darauf aufbauen. `style relationship async` ändert auch das Aussehen von `ping`, aber der eigene Block von `ping` geht vor.
- Der Name einer Linie bleibt ein Selektor ohne Zusatz: `style calls { … }`.

## Warnungen und Fehler

| Geschrieben                                                                | Was geschieht                                                               |
| -------------------------------------------------------------------------- | --------------------------------------------------------------------------- |
| Das bloße `style async { … }`                                              | Ein Fehler, der die Schreibweise mit `relationship` zeigt                   |
| Ein Stilblock für eine Beziehungsart einer Bibliothek, die diese nicht hat | Eine Warnung, die die ähnlichste nennt                                      |
| Eine unbekannte Art in einem Pfeil                                         | Eine Warnung                                                                |
| Eine Elementart in einem Pfeil                                             | Eine Warnung                                                                |
| Eine Beziehungsart an einem Element                                        | Eine Warnung                                                                |
| Eine Beziehungsart aus einer Bibliothek, die sie nicht hat, in einem Pfeil | Eine Warnung                                                                |
| Eine Elementart aus einer Bibliothek, die sie nicht hat                    | Eine Warnung an der Stelle, mit der ähnlichsten Art, die die Bibliothek hat |

Mehr zur letzten Tabellenzeile steht unter [Elementarten aus Bibliotheken](library-element-kinds.md).

# Arten der eingebauten Bibliotheken

Die weiteren Arten von C4 und die von UML, BPMN, DMN, CMMN, ER, Flussdiagrammen, AWS und Google Cloud gehören zu ihren Bibliotheken. Jede wird mit dem Alias einer `import`-Zeile geschrieben, wie jede Bibliotheksart:

```
import "uml"
import "flowchart" as fc

model {
  order = uml:class "Order"
  ship = fc:predefined "Ship the order"
}
```

[Was die eingebauten Bibliotheken zeichnen](library-drawings.md) sagt, wie jede Art gezeichnet wird.

## Wie ein Name aus einer Bibliothek geschrieben wird

Eine Art, eine Beziehungsart, eine Form, ein Design oder eine Notation einer Bibliothek wird als `alias:name` geschrieben, ohne Leerzeichen um den Doppelpunkt:

| Was                | Geschrieben            |
| ------------------ | ---------------------- |
| Eine Art           | `uml:class`            |
| Eine Beziehungsart | `-[uml:inherits]->`    |
| Eine Form          | `shape c4:database`    |
| Ein Design         | `theme acme:corporate` |
| Eine Notation      | `notation er:chen`     |

Ein Punkt verbindet die Teile der ID eines Elements (`shop.web`); ein Name sagt also, was von beidem er ist.

- Die alte Schreibweise mit Punkt, `uml.class`, ist ein Fehler, der die neue zeigt.
- Ein Fehler ist auch ein Doppelpunkt, wo ein Element stehen soll (`a -> shop:web`); er nennt den Punkt.
- Ein kurzer Name wie `class` ist eine unbekannte Art, mit einer Warnung, die sagt, welche Bibliothek sie hat.

Die Zeichnung richtet sich nach dem Namen der Bibliothek; `import "uml" as u` mit `u:class` zeichnet also auch eine Klasse.

## C4

`import "c4"`, die weiteren Arten von C4:

| Arten                                | Namen                                                                                          |
| ------------------------------------ | ---------------------------------------------------------------------------------------------- |
| Container, aufbauend auf `container` | `c4:browserapp`, `c4:mobileapp`                                                                |
| Deployment                           | `c4:environment`, `c4:node` (Fakt `instances`), `c4:infrastructure`, `c4:instance` (Fakt `of`) |

## UML

`import "uml"`:

| Arten             | Namen                                                                                                                                                                                                                                                                                                             |
| ----------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Klassifikatoren   | `uml:class`, `uml:interface`, `uml:datatype`, `uml:enumeration`, `uml:signal`, `uml:component`, `uml:object`, `uml:part`, `uml:association`, `uml:collaboration`, `uml:collaborationuse`                                                                                                                          |
| Pakete            | `uml:package`, `uml:model`, `uml:profile`, `uml:stereotype`                                                                                                                                                                                                                                                       |
| Anmerkungen       | `uml:comment`, `uml:constraint`, `uml:generalizationset`                                                                                                                                                                                                                                                          |
| Deployment        | `uml:node`, `uml:device`, `uml:executionenvironment`, `uml:artifact`, `uml:deploymentspec`                                                                                                                                                                                                                        |
| Zustandsautomaten | `uml:state`, `uml:region`, `uml:initial`, `uml:final`, `uml:shallowhistory`, `uml:deephistory`, `uml:entrypoint`, `uml:exitpoint`, `uml:junction`, `uml:decision`, `uml:terminate`, `uml:fork`, `uml:join`                                                                                                        |
| Aktivitäten       | `uml:activity`, `uml:action`, `uml:callbehavior`, `uml:sendsignal`, `uml:acceptevent`, `uml:accepttime`, `uml:objectnode`, `uml:parameternode`, `uml:inputpin`, `uml:outputpin`, `uml:flowfinal`, `uml:merge`, `uml:partition`, `uml:interruptible`, `uml:structured`, `uml:expansionregion`, `uml:expansionnode` |
| Anwendungsfälle   | `uml:usecase`, `uml:actor`                                                                                                                                                                                                                                                                                        |

## BPMN

`import "bpmn"`:

| Arten              | Namen                                                                                                                                                                                                                                                            |
| ------------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Aktivitäten        | `bpmn:task`, `bpmn:usertask`, `bpmn:servicetask`, `bpmn:sendtask`, `bpmn:receivetask`, `bpmn:manualtask`, `bpmn:businessruletask`, `bpmn:scripttask`, `bpmn:subprocess`, `bpmn:transaction`, `bpmn:adhocsubprocess`, `bpmn:eventsubprocess`, `bpmn:callactivity` |
| Ereignisse         | `bpmn:start`, `bpmn:catch`, `bpmn:throw`, `bpmn:boundary`, `bpmn:end`                                                                                                                                                                                            |
| Gateways           | `bpmn:exclusive`, `bpmn:inclusive`, `bpmn:parallel`, `bpmn:complex`, `bpmn:eventbased`                                                                                                                                                                           |
| Daten              | `bpmn:dataobject`, `bpmn:datainput`, `bpmn:dataoutput`, `bpmn:datastore`, `bpmn:message`                                                                                                                                                                         |
| Artefakte          | `bpmn:annotation`, `bpmn:group`                                                                                                                                                                                                                                  |
| Bahnen (Swimlanes) | `bpmn:pool`, `bpmn:lane`                                                                                                                                                                                                                                         |
| Choreografien      | `bpmn:choreographytask`, `bpmn:subchoreography`, `bpmn:callchoreography`                                                                                                                                                                                         |
| Konversationen     | `bpmn:conversation`, `bpmn:subconversation`, `bpmn:callconversation`                                                                                                                                                                                             |

Bei BPMN gibt es für jedes BPMN-Element eine Art. Was BPMN als Zeichen darauf zeichnet, ist ein Fakt, den das Element angibt ([Die Bibliothek bpmn](../libraries/bpmn.md) führt die Fakten auf).

### Worauf die anderen aufbauen

Auf `bpmn:event`, `bpmn:gateway` und `bpmn:data` bauen die anderen auf, `style bpmn:event { … }` und `include bpmn:gateway` erreichen also jedes Ereignis oder Gateway. Kein Element ist eines davon, und eines zu deklarieren ist ein Fehler, der die richtigen Arten aufführt.

### Die Linien von BPMN

Ein einfaches `->` zwischen BPMN-Flussknoten ist ein Sequenzfluss. Die anderen Linien sind `-[bpmn:messageflow]->`, `-[bpmn:association]->`, `-[bpmn:dataassociation]->` und `-[bpmn:conversationlink]->`.

Die Pfeilspitzen einer Assoziation sind ihr Fakt `towards`: `none`, `target` oder `both`.

Eine Assoziation darf an einer Linie mit Namen enden: `note -[bpmn:association]-> pay` ist eine Notiz an einem Sequenzfluss. Eine andere bpmn-Linie, die an einer Linie endet, führt zu einer Warnung, denn BPMN kennt keine. Der Export schreibt jede Linie, die an einer Linie endet, als Assoziation.

### Namen vor dieser Version

Die Namen der Bibliothek vor dieser Version (`bpmn:user_task`, `bpmn:intermediate_catch_event_timer`, `-[bpmn:message]->`, …) sind Fehler, die zeigen, was jetzt zu schreiben ist: `bpmn:catch trigger timer, or bpmn:boundary trigger timer on the activity it is on`.

| Wo der alte Name steht                                              | Der Fehler                                                                                                   |
| ------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------ |
| Eine Stilregel, eine Artdeklaration oder ein Selektor einer Ansicht | Nennt nur die Art, denn hier sind keine Fakten möglich, und sagt, wie ihre Elemente jetzt geschrieben werden |
| Ein `shape`                                                         | Sagt, dass seine Elemente als die Art zu schreiben sind                                                      |

## CMMN

`import "cmmn"`:

| Arten                    | Namen                                                                                   |
| ------------------------ | --------------------------------------------------------------------------------------- |
| Der Fallplan             | `cmmn:caseplan`, `cmmn:stage`, `cmmn:planfragment`                                      |
| Aufgaben                 | `cmmn:task`, `cmmn:humantask`, `cmmn:processtask`, `cmmn:casetask`, `cmmn:decisiontask` |
| Ein Meilenstein          | `cmmn:milestone`                                                                        |
| Ereignis-Listener        | `cmmn:eventlistener`, `cmmn:timereventlistener`, `cmmn:usereventlistener`               |
| Ein Element der Fallakte | `cmmn:casefileitem`                                                                     |
| Kriterien (Sentry)       | `cmmn:entrycriterion`, `cmmn:exitcriterion`, jeweils `on` einem Planelement             |
| Eine Anmerkung           | `cmmn:annotation`                                                                       |

## DMN

`import "dmn"`: `dmn:decision`, `dmn:businessknowledgemodel`, `dmn:decisionservice`, `dmn:inputdata`, `dmn:knowledgesource`, `dmn:annotation`, `dmn:group`.

## ER

`import "er"`: `er:entity`, `er:attribute`, `er:relationship`, `er:associative`, `er:category`, `er:arc`.

## Flussdiagramme

`import "flowchart" as fc`:

| Arten                                                        | Namen                                                                                                                                                                                                        |
| ------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Operationen, aufbauend auf `process`                         | `fc:predefined`, `fc:preparation`, `fc:manual`, `fc:auxiliary`, `fc:merge`, `fc:extract`, `fc:collate`, `fc:sort`, `fc:delay`                                                                                |
| Daten und Medien: `fc:data` und die darauf aufbauenden Arten | `fc:data`, `fc:document`, `fc:documents`, `fc:manualinput`, `fc:card`, `fc:carddeck`, `fc:cardfile`, `fc:papertape`, `fc:tape`, `fc:drum`, `fc:disk`, `fc:internal`, `fc:stored`, `fc:offline`, `fc:display` |
| Ablaufsteuerung                                              | `fc:parallel`, `fc:loop`                                                                                                                                                                                     |
| Anmerkungen                                                  | `fc:comment`                                                                                                                                                                                                 |

Weil die Operationen des Flussdiagramms auf `process` aufbauen und seine Medien auf `fc:data`, erreichen `style process { … }` und `include fc:data` sie alle.

## AWS

`import "aws"`:

| Arten                                                                                                   | Namen                                                                                                                                                     |
| ------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Die 302 Dienste von AWS nach Kategorie, aufbauend auf `database`, `queue`, `container` oder `component` | `aws:lambda`, `aws:s3`, `aws:dynamodb`, `aws:sqs`, `aws:eks`, …                                                                                           |
| 445 Ressourcen, aufbauend auf der Art ihres Dienstes                                                    | `aws:ec2instance`, `aws:s3bucket`, `aws:iamrole`, …                                                                                                       |
| Weiteres Aussehen, als Formen                                                                           | `aws:users`, `aws:internetalt1`, …                                                                                                                        |
| Ein Dienst, den die Bibliothek nicht aufführt                                                           | `aws:service` (Fakt `category`)                                                                                                                           |
| Gruppen, aufbauend auf `group`                                                                          | `aws:cloud`, `aws:region`, `aws:availabilityzone`, `aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`, `aws:autoscalinggroup`, … |

## Google Cloud

`import "gcp"`:

| Arten                                                                                                             | Namen                                                                                              |
| ----------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------- |
| Die 205 Produkte von Google Cloud nach Kategorie, aufbauend auf `database`, `queue`, `container` oder `component` | `gcp:cloudrun`, `gcp:cloudsql`, `gcp:bigquery`, `gcp:pubsub`, `gcp:gke`, …                         |
| Ein Produkt, das die Bibliothek nicht aufführt                                                                    | `gcp:product` (Fakt `category`)                                                                    |
| Grenzen, aufbauend auf `group`                                                                                    | `gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`, `gcp:instancegroup`, `gcp:pod` |

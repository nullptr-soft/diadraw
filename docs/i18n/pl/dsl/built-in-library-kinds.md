# Rodzaje z wbudowanych bibliotek

Dalsze rodzaje C4 oraz rodzaje UML, BPMN, DMN, CMMN, ER, schematów blokowych, AWS i Google Cloud należą do swoich bibliotek. Każdy zapisuje się z aliasem z wiersza `import`, tak jak każdy rodzaj z biblioteki:

```
import "uml"
import "flowchart" as fc

model {
  order = uml:class "Order"
  ship = fc:predefined "Ship the order"
}
```

Jak rysowany jest każdy rodzaj, mówi strona [Co rysują wbudowane biblioteki](library-drawings.md).

## Jak zapisuje się nazwę z biblioteki

Rodzaj, rodzaj relacji, kształt, motyw lub notację z biblioteki zapisuje się jako `alias:name`, bez spacji wokół dwukropka:

| Co             | Zapis                  |
| -------------- | ---------------------- |
| Rodzaj         | `uml:class`            |
| Rodzaj relacji | `-[uml:inherits]->`    |
| Kształt        | `shape c4:database`    |
| Motyw          | `theme acme:corporate` |
| Notacja        | `notation er:chen`     |

Kropka łączy części identyfikatora elementu (`shop.web`), więc nazwa mówi, czym jest.

- Dawny zapis z kropką, `uml.class`, to błąd, który pokazuje nowy.
- Błędem jest też dwukropek tam, gdzie stoi element (`a -> shop:web`); komunikat wskazuje kropkę.
- Krótka nazwa, na przykład `class`, to nieznany rodzaj, z ostrzeżeniem, która biblioteka go ma.

O rysunku decyduje nazwa biblioteki, więc `import "uml" as u` z `u:class` też rysuje klasę.

## C4

`import "c4"`, dalsze rodzaje C4:

| Rodzaje                             | Nazwy                                                                                          |
| ----------------------------------- | ---------------------------------------------------------------------------------------------- |
| Kontenery, zbudowane na `container` | `c4:browserapp`, `c4:mobileapp`                                                                |
| Wdrożenie                           | `c4:environment`, `c4:node` (fakt `instances`), `c4:infrastructure`, `c4:instance` (fakt `of`) |

## UML

`import "uml"`:

| Rodzaje          | Nazwy                                                                                                                                                                                                                                                                                                             |
| ---------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Klasyfikatory    | `uml:class`, `uml:interface`, `uml:datatype`, `uml:enumeration`, `uml:signal`, `uml:component`, `uml:object`, `uml:part`, `uml:association`, `uml:collaboration`, `uml:collaborationuse`                                                                                                                          |
| Pakiety          | `uml:package`, `uml:model`, `uml:profile`, `uml:stereotype`                                                                                                                                                                                                                                                       |
| Adnotacje        | `uml:comment`, `uml:constraint`, `uml:generalizationset`                                                                                                                                                                                                                                                          |
| Wdrożenie        | `uml:node`, `uml:device`, `uml:executionenvironment`, `uml:artifact`, `uml:deploymentspec`                                                                                                                                                                                                                        |
| Maszyny stanów   | `uml:state`, `uml:region`, `uml:initial`, `uml:final`, `uml:shallowhistory`, `uml:deephistory`, `uml:entrypoint`, `uml:exitpoint`, `uml:junction`, `uml:decision`, `uml:terminate`, `uml:fork`, `uml:join`                                                                                                        |
| Czynności        | `uml:activity`, `uml:action`, `uml:callbehavior`, `uml:sendsignal`, `uml:acceptevent`, `uml:accepttime`, `uml:objectnode`, `uml:parameternode`, `uml:inputpin`, `uml:outputpin`, `uml:flowfinal`, `uml:merge`, `uml:partition`, `uml:interruptible`, `uml:structured`, `uml:expansionregion`, `uml:expansionnode` |
| Przypadki użycia | `uml:usecase`, `uml:actor`                                                                                                                                                                                                                                                                                        |

## BPMN

`import "bpmn"`:

| Rodzaje         | Nazwy                                                                                                                                                                                                                                                            |
| --------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Aktywności      | `bpmn:task`, `bpmn:usertask`, `bpmn:servicetask`, `bpmn:sendtask`, `bpmn:receivetask`, `bpmn:manualtask`, `bpmn:businessruletask`, `bpmn:scripttask`, `bpmn:subprocess`, `bpmn:transaction`, `bpmn:adhocsubprocess`, `bpmn:eventsubprocess`, `bpmn:callactivity` |
| Zdarzenia       | `bpmn:start`, `bpmn:catch`, `bpmn:throw`, `bpmn:boundary`, `bpmn:end`                                                                                                                                                                                            |
| Bramki          | `bpmn:exclusive`, `bpmn:inclusive`, `bpmn:parallel`, `bpmn:complex`, `bpmn:eventbased`                                                                                                                                                                           |
| Dane            | `bpmn:dataobject`, `bpmn:datainput`, `bpmn:dataoutput`, `bpmn:datastore`, `bpmn:message`                                                                                                                                                                         |
| Artefakty       | `bpmn:annotation`, `bpmn:group`                                                                                                                                                                                                                                  |
| Pasy (swimlane) | `bpmn:pool`, `bpmn:lane`                                                                                                                                                                                                                                         |
| Choreografie    | `bpmn:choreographytask`, `bpmn:subchoreography`, `bpmn:callchoreography`                                                                                                                                                                                         |
| Konwersacje     | `bpmn:conversation`, `bpmn:subconversation`, `bpmn:callconversation`                                                                                                                                                                                             |

W BPMN każdemu elementowi notacji odpowiada jeden rodzaj. To, co BPMN rysuje na nim jako znacznik graficzny, jest faktem, który podaje element (fakty wymienia strona [Biblioteka bpmn](../libraries/bpmn.md)).

### Na czym zbudowane są pozostałe

Na `bpmn:event`, `bpmn:gateway` i `bpmn:data` zbudowane są pozostałe, więc `style bpmn:event { … }` i `include bpmn:gateway` obejmują każde zdarzenie lub każdą bramkę. Żaden element nie jest jednym z nich, a zadeklarowanie takiego to błąd, który wymienia rodzaje do zapisania.

### Linie BPMN

Zwykłe `->` między węzłami przepływu BPMN to przepływ sekwencji. Pozostałe linie to `-[bpmn:messageflow]->`, `-[bpmn:association]->`, `-[bpmn:dataassociation]->` i `-[bpmn:conversationlink]->`.

Groty asocjacji to jej fakt `towards`: `none`, `target` lub `both`.

Asocjacja może kończyć się na nazwanej linii: `note -[bpmn:association]-> pay` to notatka przy przepływie sekwencji. Inna linia bpmn, która kończy się na linii, wywołuje ostrzeżenie, bo BPMN takich nie ma. Eksport zapisuje każdą linię, która kończy się na linii, jako asocjację.

### Nazwy sprzed tej wersji

Nazwy z biblioteki sprzed tej wersji (`bpmn:user_task`, `bpmn:intermediate_catch_event_timer`, `-[bpmn:message]->`, …) to błędy, które pokazują, co teraz napisać: `bpmn:catch trigger timer, or bpmn:boundary trigger timer on the activity it is on`.

| Gdzie stoi dawna nazwa                               | Błąd                                                                                               |
| ---------------------------------------------------- | -------------------------------------------------------------------------------------------------- |
| Reguła stylu, deklaracja rodzaju lub selektor widoku | Podaje sam rodzaj, bo te zapisy nie przyjmują faktów, i mówi, jak teraz zapisuje się jego elementy |
| `shape`                                              | Mówi, żeby zapisać jego elementy jako ten rodzaj                                                   |

## CMMN

`import "cmmn"`:

| Rodzaje            | Nazwy                                                                                   |
| ------------------ | --------------------------------------------------------------------------------------- |
| Plan sprawy        | `cmmn:caseplan`, `cmmn:stage`, `cmmn:planfragment`                                      |
| Zadania            | `cmmn:task`, `cmmn:humantask`, `cmmn:processtask`, `cmmn:casetask`, `cmmn:decisiontask` |
| Kamień milowy      | `cmmn:milestone`                                                                        |
| Nasłuch zdarzeń    | `cmmn:eventlistener`, `cmmn:timereventlistener`, `cmmn:usereventlistener`               |
| Element akt sprawy | `cmmn:casefileitem`                                                                     |
| Kryteria (sentry)  | `cmmn:entrycriterion`, `cmmn:exitcriterion`, każde `on` elementu planu                  |
| Adnotacja          | `cmmn:annotation`                                                                       |

## DMN

`import "dmn"`: `dmn:decision`, `dmn:businessknowledgemodel`, `dmn:decisionservice`, `dmn:inputdata`, `dmn:knowledgesource`, `dmn:annotation`, `dmn:group`.

## ER

`import "er"`: `er:entity`, `er:attribute`, `er:relationship`, `er:associative`, `er:category`, `er:arc`.

## Schematy blokowe

`import "flowchart" as fc`:

| Rodzaje                                              | Nazwy                                                                                                                                                                                                        |
| ---------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Operacje, zbudowane na `process`                     | `fc:predefined`, `fc:preparation`, `fc:manual`, `fc:auxiliary`, `fc:merge`, `fc:extract`, `fc:collate`, `fc:sort`, `fc:delay`                                                                                |
| Dane i nośniki: `fc:data` i rodzaje na nim zbudowane | `fc:data`, `fc:document`, `fc:documents`, `fc:manualinput`, `fc:card`, `fc:carddeck`, `fc:cardfile`, `fc:papertape`, `fc:tape`, `fc:drum`, `fc:disk`, `fc:internal`, `fc:stored`, `fc:offline`, `fc:display` |
| Sterowanie przepływem                                | `fc:parallel`, `fc:loop`                                                                                                                                                                                     |
| Adnotacje                                            | `fc:comment`                                                                                                                                                                                                 |

Operacje schematu blokowego są zbudowane na `process`, a nośniki na `fc:data`, więc `style process { … }` i `include fc:data` obejmują je wszystkie.

## AWS

`import "aws"`:

| Rodzaje                                                                                        | Nazwy                                                                                                                                                     |
| ---------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 302 usługi AWS według kategorii, zbudowane na `database`, `queue`, `container` lub `component` | `aws:lambda`, `aws:s3`, `aws:dynamodb`, `aws:sqs`, `aws:eks`, …                                                                                           |
| 445 zasobów, zbudowanych na rodzaju swojej usługi                                              | `aws:ec2instance`, `aws:s3bucket`, `aws:iamrole`, …                                                                                                       |
| Inne wyglądy, jako kształty                                                                    | `aws:users`, `aws:internetalt1`, …                                                                                                                        |
| Usługa, której biblioteka nie wymienia                                                         | `aws:service` (fakt `category`)                                                                                                                           |
| Grupy, zbudowane na `group`                                                                    | `aws:cloud`, `aws:region`, `aws:availabilityzone`, `aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`, `aws:autoscalinggroup`, … |

## Google Cloud

`import "gcp"`:

| Rodzaje                                                                                                      | Nazwy                                                                                              |
| ------------------------------------------------------------------------------------------------------------ | -------------------------------------------------------------------------------------------------- |
| 205 produktów Google Cloud według kategorii, zbudowanych na `database`, `queue`, `container` lub `component` | `gcp:cloudrun`, `gcp:cloudsql`, `gcp:bigquery`, `gcp:pubsub`, `gcp:gke`, …                         |
| Produkt, którego biblioteka nie wymienia                                                                     | `gcp:product` (fakt `category`)                                                                    |
| Granice, zbudowane na `group`                                                                                | `gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`, `gcp:instancegroup`, `gcp:pod` |

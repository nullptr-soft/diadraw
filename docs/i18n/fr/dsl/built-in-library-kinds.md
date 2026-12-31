# Types des bibliothèques intégrées

Les autres types de C4, et ceux d’UML, de BPMN, de DMN, de CMMN, d’ER, des organigrammes, d’AWS et de Google Cloud, appartiennent à leurs bibliothèques. Chacun s’écrit avec l’alias d’une ligne `import`, comme tout type de bibliothèque :

```
import "uml"
import "flowchart" as fc

model {
  order = uml:class "Order"
  ship = fc:predefined "Ship the order"
}
```

[Ce que dessinent les bibliothèques intégrées](library-drawings.md) dit comment chaque type est dessiné.

## Comment s’écrit un nom de bibliothèque

Un type, un type de relation, une forme, un thème ou une notation d’une bibliothèque s’écrit `alias:name`, sans espace autour des deux-points :

| Quoi                | Écrit                  |
| ------------------- | ---------------------- |
| Un type             | `uml:class`            |
| Un type de relation | `-[uml:inherits]->`    |
| Une forme           | `shape c4:database`    |
| Un thème            | `theme acme:corporate` |
| Une notation        | `notation er:chen`     |

Un point relie les parties de l’identifiant d’un élément (`shop.web`), un nom dit donc ce qu’il est.

- L’ancienne écriture avec un point, `uml.class`, est une erreur qui montre la nouvelle.
- Des deux-points là où va un élément (`a -> shop:web`) sont aussi une erreur, qui indique le point.
- Un nom court comme `class` est un type inconnu, avec un avertissement qui dit quelle bibliothèque l’a.

Le dessin suit le nom de la bibliothèque, `import "uml" as u` avec `u:class` dessine donc aussi une classe.

## C4

`import "c4"`, les autres types de C4 :

| Types                                  | Noms                                                                                           |
| -------------------------------------- | ---------------------------------------------------------------------------------------------- |
| Conteneurs, construits sur `container` | `c4:browserapp`, `c4:mobileapp`                                                                |
| Déploiement                            | `c4:environment`, `c4:node` (fait `instances`), `c4:infrastructure`, `c4:instance` (fait `of`) |

## UML

`import "uml"` :

| Types             | Noms                                                                                                                                                                                                                                                                                                              |
| ----------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Classificateurs   | `uml:class`, `uml:interface`, `uml:datatype`, `uml:enumeration`, `uml:signal`, `uml:component`, `uml:object`, `uml:part`, `uml:association`, `uml:collaboration`, `uml:collaborationuse`                                                                                                                          |
| Paquetages        | `uml:package`, `uml:model`, `uml:profile`, `uml:stereotype`                                                                                                                                                                                                                                                       |
| Annotations       | `uml:comment`, `uml:constraint`, `uml:generalizationset`                                                                                                                                                                                                                                                          |
| Déploiement       | `uml:node`, `uml:device`, `uml:executionenvironment`, `uml:artifact`, `uml:deploymentspec`                                                                                                                                                                                                                        |
| Machines à états  | `uml:state`, `uml:region`, `uml:initial`, `uml:final`, `uml:shallowhistory`, `uml:deephistory`, `uml:entrypoint`, `uml:exitpoint`, `uml:junction`, `uml:decision`, `uml:terminate`, `uml:fork`, `uml:join`                                                                                                        |
| Activités         | `uml:activity`, `uml:action`, `uml:callbehavior`, `uml:sendsignal`, `uml:acceptevent`, `uml:accepttime`, `uml:objectnode`, `uml:parameternode`, `uml:inputpin`, `uml:outputpin`, `uml:flowfinal`, `uml:merge`, `uml:partition`, `uml:interruptible`, `uml:structured`, `uml:expansionregion`, `uml:expansionnode` |
| Cas d’utilisation | `uml:usecase`, `uml:actor`                                                                                                                                                                                                                                                                                        |

## BPMN

`import "bpmn"` :

| Types              | Noms                                                                                                                                                                                                                                                             |
| ------------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Activités          | `bpmn:task`, `bpmn:usertask`, `bpmn:servicetask`, `bpmn:sendtask`, `bpmn:receivetask`, `bpmn:manualtask`, `bpmn:businessruletask`, `bpmn:scripttask`, `bpmn:subprocess`, `bpmn:transaction`, `bpmn:adhocsubprocess`, `bpmn:eventsubprocess`, `bpmn:callactivity` |
| Événements         | `bpmn:start`, `bpmn:catch`, `bpmn:throw`, `bpmn:boundary`, `bpmn:end`                                                                                                                                                                                            |
| Branchements       | `bpmn:exclusive`, `bpmn:inclusive`, `bpmn:parallel`, `bpmn:complex`, `bpmn:eventbased`                                                                                                                                                                           |
| Données            | `bpmn:dataobject`, `bpmn:datainput`, `bpmn:dataoutput`, `bpmn:datastore`, `bpmn:message`                                                                                                                                                                         |
| Artefacts          | `bpmn:annotation`, `bpmn:group`                                                                                                                                                                                                                                  |
| Bandes (swimlanes) | `bpmn:pool`, `bpmn:lane`                                                                                                                                                                                                                                         |
| Chorégraphies      | `bpmn:choreographytask`, `bpmn:subchoreography`, `bpmn:callchoreography`                                                                                                                                                                                         |
| Conversations      | `bpmn:conversation`, `bpmn:subconversation`, `bpmn:callconversation`                                                                                                                                                                                             |

Les types de BPMN correspondent un à un aux éléments de BPMN. Ce que BPMN dessine dessus comme une marque est un fait que l’élément énonce ([La bibliothèque bpmn](../libraries/bpmn.md) énumère les faits).

### Ce sur quoi les autres sont construits

`bpmn:event`, `bpmn:gateway` et `bpmn:data` sont les bases des autres, `style bpmn:event { … }` et `include bpmn:gateway` touchent donc tous les événements ou tous les branchements. Aucun élément n’est l’un d’eux, et en déclarer un est une erreur qui énumère les types à écrire.

### Les lignes de BPMN

Un simple `->` entre des nœuds de flux BPMN est un flux de séquence. Les autres lignes sont `-[bpmn:messageflow]->`, `-[bpmn:association]->`, `-[bpmn:dataassociation]->` et `-[bpmn:conversationlink]->`.

Les pointes d’une association sont son fait `towards` : `none`, `target` ou `both`.

Une association peut se terminer à une ligne nommée : `note -[bpmn:association]-> pay` est une note sur un flux de séquence. Une autre ligne bpmn qui se termine à une ligne provoque un avertissement, car BPMN n’en a pas. L’exportation écrit toute ligne qui se termine à une ligne comme une association.

### Les noms d’avant cette version

Les noms de la bibliothèque d’avant cette version (`bpmn:user_task`, `bpmn:intermediate_catch_event_timer`, `-[bpmn:message]->`, …) sont des erreurs qui montrent ce qu’il faut écrire maintenant : `bpmn:catch trigger timer, or bpmn:boundary trigger timer on the activity it is on`.

| Où se trouve l’ancien nom                                          | L’erreur                                                                                                      |
| ------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------- |
| Une règle de style, une déclaration de type ou un sélecteur de vue | Ne nomme que le type, car ceux-ci n’acceptent pas de faits, et dit comment s’écrivent maintenant ses éléments |
| Un `shape`                                                         | Dit d’écrire ses éléments avec ce type                                                                        |

## CMMN

`import "cmmn"` :

| Types                  | Noms                                                                                    |
| ---------------------- | --------------------------------------------------------------------------------------- |
| Le plan de cas         | `cmmn:caseplan`, `cmmn:stage`, `cmmn:planfragment`                                      |
| Tâches                 | `cmmn:task`, `cmmn:humantask`, `cmmn:processtask`, `cmmn:casetask`, `cmmn:decisiontask` |
| Un jalon               | `cmmn:milestone`                                                                        |
| Écouteurs d’événements | `cmmn:eventlistener`, `cmmn:timereventlistener`, `cmmn:usereventlistener`               |
| Un élément de dossier  | `cmmn:casefileitem`                                                                     |
| Critères (sentry)      | `cmmn:entrycriterion`, `cmmn:exitcriterion`, chacun `on` un élément de plan             |
| Une annotation         | `cmmn:annotation`                                                                       |

## DMN

`import "dmn"` : `dmn:decision`, `dmn:businessknowledgemodel`, `dmn:decisionservice`, `dmn:inputdata`, `dmn:knowledgesource`, `dmn:annotation`, `dmn:group`.

## ER

`import "er"` : `er:entity`, `er:attribute`, `er:relationship`, `er:associative`, `er:category`, `er:arc`.

## Logigrammes

`import "flowchart" as fc`:

| Types                                                           | Noms                                                                                                                                                                                                         |
| --------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Opérations, construites sur `process`                           | `fc:predefined`, `fc:preparation`, `fc:manual`, `fc:auxiliary`, `fc:merge`, `fc:extract`, `fc:collate`, `fc:sort`, `fc:delay`                                                                                |
| Données et supports : `fc:data` et les types construits sur lui | `fc:data`, `fc:document`, `fc:documents`, `fc:manualinput`, `fc:card`, `fc:carddeck`, `fc:cardfile`, `fc:papertape`, `fc:tape`, `fc:drum`, `fc:disk`, `fc:internal`, `fc:stored`, `fc:offline`, `fc:display` |
| Contrôle du flux                                                | `fc:parallel`, `fc:loop`                                                                                                                                                                                     |
| Annotations                                                     | `fc:comment`                                                                                                                                                                                                 |

Comme les opérations de l’organigramme sont construites sur `process` et ses supports sur `fc:data`, `style process { … }` et `include fc:data` les touchent tous.

## AWS

`import "aws"` :

| Types                                                                                                | Noms                                                                                                                                                      |
| ---------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Les 302 services d’AWS par catégorie, construits sur `database`, `queue`, `container` ou `component` | `aws:lambda`, `aws:s3`, `aws:dynamodb`, `aws:sqs`, `aws:eks`, …                                                                                           |
| 445 ressources, construites sur le type de leur service                                              | `aws:ec2instance`, `aws:s3bucket`, `aws:iamrole`, …                                                                                                       |
| D’autres apparences, comme formes                                                                    | `aws:users`, `aws:internetalt1`, …                                                                                                                        |
| Un service que la bibliothèque n’énumère pas                                                         | `aws:service` (fait `category`)                                                                                                                           |
| Groupes, construits sur `group`                                                                      | `aws:cloud`, `aws:region`, `aws:availabilityzone`, `aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`, `aws:autoscalinggroup`, … |

## Google Cloud

`import "gcp"` :

| Types                                                                                                          | Noms                                                                                               |
| -------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------- |
| Les 205 produits de Google Cloud par catégorie, construits sur `database`, `queue`, `container` ou `component` | `gcp:cloudrun`, `gcp:cloudsql`, `gcp:bigquery`, `gcp:pubsub`, `gcp:gke`, …                         |
| Un produit que la bibliothèque n’énumère pas                                                                   | `gcp:product` (fait `category`)                                                                    |
| Frontières, construites sur `group`                                                                            | `gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`, `gcp:instancegroup`, `gcp:pod` |

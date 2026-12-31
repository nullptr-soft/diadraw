# Clés de propriétés supprimées

Une partie de ce que dit un modèle s’écrivait autrefois comme une propriété, par exemple `prop "uml.attributes" "…"`. C’est maintenant une clause, un type ou un fait, et l’ancienne clé est une erreur qui montre quoi écrire.

## Les clés qui sont maintenant des clauses

| Clé supprimée                           | Écrivez                                             |
| --------------------------------------- | --------------------------------------------------- |
| `uml.attributes`                        | [`attribute "…"`](compartments-and-ends.md)         |
| `uml.methods`                           | `method "…"`                                        |
| `uml.sourceMultiplicity`                | [`source multiplicity "…"`](relationship-ends.md)   |
| `uml.targetMultiplicity`                | `target multiplicity "…"`                           |
| `bpmn.attachedTo`, `bpmn.attachedToRef` | [`on`](attached-elements.md) et le nom de l’élément |

## Les clés BPMN qui sont maintenant des types et des faits

Les types et les [faits](kind-facts.md) de la bibliothèque bpmn ont remplacé ces clés.

`bpmn.type` est le type de l’élément, comme `bpmn:usertask`. Un sous-processus avec `bpmn.triggeredByEvent` est un `bpmn:eventsubprocess`. `bpmn.initiatingParticipantRef` est le fait `initiator`, avec le nom du participant.

Les autres clés d’un élément sont ces faits :

| Clé supprimée                                | Écrivez                                     |
| -------------------------------------------- | ------------------------------------------- |
| `bpmn.loop`, `bpmn.loopType`                 | `loop parallel`                             |
| `bpmn.eventDefinitions`                      | `trigger timer`                             |
| `bpmn.parallelMultiple`                      | `trigger parallelmultiple`                  |
| `bpmn.isInterrupting`, `bpmn.cancelActivity` | `interrupting false`                        |
| `bpmn.isForCompensation`                     | `compensation true`                         |
| `bpmn.instantiate`                           | `instantiate true`                          |
| `bpmn.eventGatewayType`                      | `parallel true`                             |
| `bpmn.isCollection`                          | `collection true`                           |
| `bpmn.default`                               | `default true` sur la ligne qu’elle désigne |

Les clés d’une ligne sont ces faits :

| Clé supprimée               | Écrivez                |
| --------------------------- | ---------------------- |
| `bpmn.isDefault`            | `default true`         |
| `bpmn.condition`            | `condition "approved"` |
| `bpmn.associationDirection` | `towards target`       |

Le `bpmn.condition` d’un événement conditionnel reste une propriété : c’est ce que désigne le déclencheur de l’événement.

Sur un type bpmn qui n’a pas ce fait, l’erreur dit d’enlever la clé. L’exception est `bpmn.triggeredByEvent "true"` sur un sous-processus ad hoc ou une transaction. C’est un attribut BPMN qu’aucun fait ne porte, il est donc gardé comme `prop "bpmn.attr.triggeredByEvent"`, comme le garde l’importation BPMN.

## Comment s’écrit un attribut BPMN

Un attribut BPMN qu’aucun type ni aucun fait ne porte est gardé comme propriété, écrite `bpmn.<name>` ou `bpmn.attr.<name>` :

| L’attribut                                                                                                     | Son écriture                                                                                       |
| -------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------- |
| Un attribut qu’un fait du type de l’élément ou de la ligne énonce pour son type BPMN                           | Le fait. `bpmn.attr.<name>` est la même erreur que la clé supprimée                                |
| Un attribut que l’exportation écrit elle-même à partir d’une propriété                                         | `prop "bpmn.<name>"`, que montre l’erreur sur `bpmn.attr.<name>`                                   |
| Un attribut que l’exportation écrit elle-même à partir de l’élément ou de la ligne                             | Aucune. Les deux écritures sont des erreurs                                                        |
| Un attribut du schéma BPMN que l’exportation réécrit à partir de `prop "bpmn.<name>"`                          | `prop "bpmn.<name>"`, comme l’écrit l’importation. `bpmn.attr.<name>` est une erreur qui la montre |
| Celui d’un éditeur de logiciel, celui dont la clé est retirée, et celui que l’exportation lit pour autre chose | `bpmn.attr.<name>`, comme les garde l’importation                                                  |

Les rangées désignent ces attributs :

- Un fait énonce le `isInterrupting` d’un début, le `default` d’un branchement et le `associationDirection` d’une association, pour qu’un fait n’ait qu’une écriture.
- L’exportation écrit à partir d’une propriété le `id` de tout élément ou ligne, le `processRef` d’un pool, le `calledElement` d’une activité d’appel et le `dataObjectRef` d’une référence à un objet de données.
- Elle écrit aussi à partir d’une propriété le `messageRef` d’un flux de messages, sauf si son fait `message` l’énonce. `prop "bpmn.messageRef"` à côté de ce fait est aussi une erreur.
- L’exportation écrit à partir de l’élément ou de la ligne `name`, le `sourceRef` et le `targetRef` d’une ligne, et le `categoryValueRef` d’un groupe. L’erreur montre `name` comme le nom de l’élément ou le libellé de la ligne.
- Les attributs du schéma sont `implementation`, `messageRef`, `startQuantity` et d’autres, comme le `prop "bpmn.messageRef"` d’une tâche d’envoi.
- L’exportation lit pour autre chose le `messageRef` d’un événement, qui est celui de sa définition de message, et `isExecutable`, qui est celui du processus d’un pool.

### Les mêmes règles ailleurs

- Ces règles, sauf celles sur les faits, valent aussi pour les éléments dont le type ne vient d’aucune bibliothèque, selon le type BPMN que leur donne l’exportation.
- Un `group` et un type déclaré à partir de lui sont un groupe.
- Le type d’une ligne ordinaire vient de ses extrémités à l’exportation, il suffit donc d’enlever son `name`, dans les deux écritures.
- Une association de données n’a pas de nom en BPMN, son libellé n’est donc pas écrit.

### Deux clés lues à un seul endroit

| Propriété                  | Une erreur                                   |
| -------------------------- | -------------------------------------------- |
| `prop "bpmn.isExecutable"` | hors d’un pool                               |
| `prop "bpmn.messageRef"`   | sur un événement sans déclencheur de message |

L’erreur montre l’écriture gardée, `bpmn.attr.<name>`, ou `trigger message` pour un événement d’un type bpmn qui n’écrit aucun déclencheur.

Un déclencheur de message est un `trigger message`. C’est aussi un `trigger multiple` ou `parallelmultiple` dont le `bpmn.triggers`, une liste séparée par des virgules, contient message ou est vide.

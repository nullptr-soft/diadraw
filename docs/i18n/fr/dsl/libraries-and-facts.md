# Les propriétés que lit DiaDraw

`prop "key" "value"` enregistre n’importe quelle clé. DiaDraw lit les clés de cette page.

## Clés de draw.io

L’importation draw.io écrit les clés qui commencent par `drawio.`. Parmi elles :

| Clé                                   | Ce qu’elle garde                                                                                    |
| ------------------------------------- | --------------------------------------------------------------------------------------------------- |
| `drawio.id`                           | L’identifiant de la cellule draw.io d’où l’élément a été importé                                    |
| `drawio.style`                        | La chaîne de style de draw.io telle quelle, pour l’exportation                                      |
| `drawio.key`                          | Le texte de la colonne de clé d’une rangée de tableau, quand il dit plus que les faits de la rangée |
| `drawio.keyWidth`, `drawio.nameWidth` | Les largeurs des cellules de clé et de nom d’une rangée de tableau                                  |
| `drawio.derived`                      | `"1"` sur un élément que l’importation draw.io a ajouté d’elle-même                                 |

L’exportation draw.io rend `drawio.id` à l’élément. La clé ne change pas le dessin de l’élément (c’est le thème `drawio` qui le fait, voir [Diagrammes importés de draw.io](drawio-diagrams.md#le-thème-drawio)).

`drawio.key`, `drawio.keyWidth` et `drawio.nameWidth` se trouvent sur une rangée importée d’un tableau Entity Relation de draw.io. Elles gardent l’apparence de la rangée dans draw.io. Ce qu’est la rangée (`key true`, `alternate "AK1"`) s’écrit avec ses faits.

Un `FK1` numéroté est une clé qui dit plus que les faits de la rangée. L’exportation draw.io réécrit les cellules de la rangée à partir de ces clés :

| Cellule de la rangée                | Ce qu’écrit l’exportation                                                                                                              |
| ----------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------- |
| La clé                              | `drawio.key` tant qu’elle dit les mêmes faits que la rangée, et sinon les marques des faits de la rangée, `PK,FK`                      |
| Un type ajouté depuis l’importation | De la rangée à côté de la clé : la moitié quand la largeur de nom conservée ne laisse pas de place au type, et sinon au moins un quart |

Sur une forme er importée, un `drawio.style` conservé suit l’élément à l’exportation : son soulignement, ses tirets, sa double ellipse et son double losange disent ce qu’énonce l’élément.

L’importation draw.io ajoute un élément pour ce que draw.io dessine comme une partie d’une autre forme : l’événement de début d’un sous-processus événementiel, que draw.io dessine comme une marque dans son coin. L’exportation draw.io laisse de côté un élément marqué `drawio.derived "1"`, sauf si une ligne y mène.

## Clés de BPMN

Les clés qui commencent par `bpmn.` gardent des détails BPMN pour l’aller-retour entre l’importation et l’exportation BPMN. Parmi elles :

| Clé                                                    | Ce qu’elle garde                                                                              |
| ------------------------------------------------------ | --------------------------------------------------------------------------------------------- |
| `bpmn.triggers`                                        | Ce que combine un événement `trigger multiple`, comme dans `"message,timer"`                  |
| `bpmn.definitionIds`                                   | Les identifiants des définitions d’événement de l’événement                                   |
| `bpmn.timer`, `bpmn.messageRef` et les clés semblables | Ce que désigne chaque définition d’événement                                                  |
| `bpmn.element`                                         | De quel type BPMN était un élément, quand son type DiaDraw en représente plusieurs            |
| `bpmn.multiplicity`                                    | Les bornes d’un pool `multiple true` sous la forme `"min..max"`, quand elles ne sont pas 2..2 |
| `bpmn.attr.<name>`                                     | Tout autre attribut, réécrit tel quel                                                         |

`bpmn.triggers`, `bpmn.definitionIds`, ainsi que `bpmn.timer`, `bpmn.messageRef` et les clés semblables gardent les détails d’un déclencheur, jusqu’à ce que ces détails deviennent des faits. Un flux de messages nomme le message qu’il porte avec son fait `message` quand le diagramme dessine ce message, et garde `bpmn.messageRef` quand il ne le dessine pas.

Les bornes d’un pool se lisent `"0..10"`, ou `".."` quand il n’y en a pas. Pour le nom dans `bpmn.attr.<name>`, voir [comment s’écrit un attribut BPMN](removed-property-keys.md#comment-sécrit-un-attribut-bpmn).

`bpmn.element` prend des valeurs comme celles-ci :

| Valeur                 | Sur                                                                                |
| ---------------------- | ---------------------------------------------------------------------------------- |
| `"implicitThrowEvent"` | Un `bpmn:throw`                                                                    |
| `"dataStore"`          | Un `bpmn:datastore`                                                                |
| `"property"`           | Un `bpmn:dataobject` qui est une propriété d’un processus, que BPMN ne dessine pas |

Un type BPMN que le type de l’élément ne peut pas être provoque un avertissement, tout comme cette clé sur un type qui ne vient pas de la bibliothèque bpmn. C’est alors le type BPMN propre au type de l’élément qui est écrit.

## Chapitres liés

### Modèles en plusieurs fichiers

`import "people.draw"` lit un autre fichier `.draw` et ajoute à celui-ci ce qu’il déclare. Voir [Modèles en plusieurs fichiers](models-in-several-files.md).

### Types d’éléments des bibliothèques

Une bibliothèque peut ajouter des types d’éléments, qu’un document désigne par l’alias de la bibliothèque, comme dans `acme:topic`. Voir [Types d’éléments des bibliothèques](library-element-kinds.md).

### Notations

Une vue peut dessiner autrement les types d’une bibliothèque avec `notation`, comme dans `notation er:chen`. Voir [Notations](notations.md).

### Faits des types

Un type de bibliothèque peut déclarer des faits : des clauses que ses éléments ou ses lignes énoncent sur eux-mêmes, comme dans `trigger timer`. Voir [Faits des types](kind-facts.md).

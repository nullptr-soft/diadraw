# Ce que dessinent les bibliothèques intégrées

Les types des bibliothèques intégrées apportent leur dessin :

```
import "uml"

model {
  begin = uml:initial
  open = uml:state "Open"
  done = uml:final
  begin -> open
  open -> done
}
```

`begin` est un point, `open` un bloc arrondi et `done` un anneau. [Types des bibliothèques intégrées](built-in-library-kinds.md) énumère les types.

## UML

| Type                                                                   | Dessiné comme                                                                                                                                               |
| ---------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Une classe ou un objet                                                 | Un bloc avec les compartiments que déclare son type (voir [Compartiments](compartments-and-ends.md)). Le nom d’un objet est souligné                        |
| Un type de données, une énumération, un signal et un stéréotype        | Un bloc du même genre, surmonté de son mot-clé («dataType»)                                                                                                 |
| `uml:initial` et `uml:junction`                                        | Des points pleins, dans la couleur de texte du thème                                                                                                        |
| `uml:fork` et `uml:join`                                               | Des barres pleines, dans la couleur de texte du thème                                                                                                       |
| `uml:final`                                                            | Un anneau                                                                                                                                                   |
| `uml:interface`                                                        | Une boule, un réceptacle ou une boule dans un réceptacle, avec son nom simple (voir [Interfaces fournies et requises](provided-and-required-interfaces.md)) |
| Les états d’historique                                                 | Des cercles avec H ou H\*                                                                                                                                   |
| Un point de sortie et une fin de flux                                  | Des cercles barrés d’une croix                                                                                                                              |
| `uml:terminate`                                                        | Une croix                                                                                                                                                   |
| Un événement temporel                                                  | Un sablier                                                                                                                                                  |
| Les broches d’entrée et de sortie, et les points d’entrée et de sortie | [Des ports](ports-and-groups.md) de l’action ou de l’état auquel ils appartiennent                                                                          |
| Une partition d’activité                                               | Une bande (swimlane) avec son nom en haut                                                                                                                   |

| Type                                                                               | Dessiné avec    |
| ---------------------------------------------------------------------------------- | --------------- |
| Une action d’envoi de signal                                                       | Une pointe      |
| Une action de acceptation d’événement                                              | Une encoche     |
| Une action d’appel de comportement                                                 | Un râteau       |
| Un composant et un artefact                                                        | Leur icône      |
| Les appareils, les environnements d’exécution et les spécifications de déploiement | Leur mot-clé    |
| Une association n-aire                                                             | Son nom dessous |

Un `uml:comment` est une note qui fait partie du modèle, reliée à ce qu’elle explique par `-[uml:annotates]->`. Le `note` d’une vue est une remarque sur une seule image.

### Les types UML qui en contiennent d’autres

Un élément d’un type UML qui en contient d’autres est dessiné avec le dessin de son type :

| Type                                    | Dessiné comme                               |
| --------------------------------------- | ------------------------------------------- |
| Un paquetage                            | Un dossier avec son nom dans l’onglet       |
| Un nœud                                 | Un bloc en trois dimensions                 |
| Un état                                 | Un bloc arrondi avec une ligne sous son nom |
| Une activité                            | Un bloc arrondi                             |
| Une région interruptible ou d’expansion | Un bloc arrondi en tirets                   |

Un tel dessin, pour tout type UML qui en contient d’autres, n’est pas rempli, afin que son contenu se voie :

- L’onglet d’un paquetage prend le `fill`. Son `bodyFill` colore le reste, sous l’onglet, comme il colore le corps d’un cadre.
- Un dessin sans onglet (le bloc d’un nœud, le bloc arrondi d’un état, nom compris) n’est que corps, son `bodyFill` le colore donc en entier.
- La case d’[un compartiment dans le coin](compartments-and-ends.md#avec-des-enfants-dans-la-vue) prend aussi le `fill`.

Un élément qui ne contient rien est dessiné rempli de son `fill`, et son `bodyFill` ne fait rien tant qu’il ne contient rien.

## Logigrammes

Chaque type d’organigramme dessine son symbole :

| Type          | Dessiné comme                                                                    |
| ------------- | -------------------------------------------------------------------------------- |
| `fc:tape`     | Une bobine de bande                                                              |
| `fc:parallel` | Deux barres sans nom                                                             |
| `fc:comment`  | Son texte à côté d’un crochet                                                    |
| `fc:loop`     | Une boucle autour des étapes qu’elle répète, avec ses limites de début et de fin |

Les enfants d’un `fc:predefined` sont sa définition, dessinée seulement dans une vue de celui-ci. Une ligne dessinée sur le canevas vers un `fc:comment` s’écrit `-[fc:annotates]->` depuis celui-ci.

Un type de ligne d’organigramme dessine sa marque : `-[fc:link]->` un zigzag, et `-[fc:transport]->` une double pointe de flèche.

## ER

L’entité de la bibliothèque `er` est un tableau de ses attributs. Ses types de lignes (`-[er:relates]->`, `-[er:participates]->`, `-[er:subtype]->`) dessinent la multiplicité d’une extrémité comme une patte de corbeau à la place de son texte (voir [La bibliothèque er](../libraries/er.md)).

## BPMN

La notation de BPMN est dessinée à partir du type d’un élément et des faits qu’il énonce ([La bibliothèque bpmn](../libraries/bpmn.md) énumère les faits) :

| Ce qui est dessiné                 | Ce qui le détermine                                        |
| ---------------------------------- | ---------------------------------------------------------- |
| L’anneau d’un événement            | Son type et `interrupting`                                 |
| Le symbole d’un événement          | `trigger`. Il est plein sur un événement d’envoi ou de fin |
| L’icône d’une tâche                | Son type                                                   |
| Les symboles au bas d’une activité | `loop` et `compensation`                                   |
| Les bandeaux d’une chorégraphie    | Ses faits `party` et `initiator`                           |

Le bandeau du premier participant est en haut et celui du second en bas ; c’est ainsi que l’importation et l’exportation BPMN les lisent et les écrivent.

Un pool est une bande (swimlane) avec son nom le long du côté gauche. Un couloir aussi, dans une vue qui va vers la droite. Dans une vue qui descend, le nom d’un couloir est en haut.

Un branchement exclusif dessine son X, sauf si son style dit `gatewayMarker false`.

```
import "bpmn"

model {
  review = bpmn:usertask "Review" loop parallel
  late = bpmn:boundary "2 days" on review trigger timer interrupting false
  ok = bpmn:exclusive "Approved?"
  review -> ok
}
```

## Les types qui ont leur propre taille

Certains types ont aussi une taille à eux, que remplace une ligne `size` dans une vue :

| Type                           | Taille                                          |
| ------------------------------ | ----------------------------------------------- |
| Une sucette                    | 24 × 24                                         |
| Un acteur                      | 48 × 64                                         |
| Un nœud final                  | 32 × 32                                         |
| Un nœud initial                | Un point de 28 × 28, comme tout cercle sans nom |
| Les états d’historique         | 28 × 28                                         |
| `uml:decision` et `uml:merge`  | 40 × 40                                         |
| Une broche                     | 12 × 12                                         |
| Un point d’entrée ou de sortie | 16 × 16                                         |

## Les types qui ne dessinent pas de nom

Ceux-ci ne dessinent pas de nom, sauf si vous leur en donnez un : un nœud initial, un nœud final, une bifurcation, une union, une jonction, un `uml:decision`, un `uml:merge`, un état d’historique, une terminaison, une fin de flux et un nœud d’expansion.

`begin = uml:initial` est un point, et `begin = uml:initial "Start"` un point nommé Start.

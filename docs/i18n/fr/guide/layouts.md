# Dispositions

La ligne `layout` d’une vue choisit l’algorithme qui place ses éléments et trace ses lignes. Pour les dispositions automatiques, vous ne donnez jamais de coordonnées : vous choisissez l’algorithme qui convient à l’image, lui donnez une direction, et le corrigez avec des indications quand il devine mal.

```
view checkout of shop {
  include *
  layout tree direction right spacing 40
}
```

`direction` (`down`, `right`, `up`, `left`) et `spacing` (les pixels entre les blocs) sont facultatifs, tout comme l’algorithme : `layout direction right` est une vue en couches orientée vers la droite. Sans ligne `layout`, une vue utilise `layered` et descend (une vue de scénario utilise `sequence`). DiaDraw n’écrit aucune de ces valeurs par défaut quand il modifie un fichier.

## Régler la disposition depuis le canevas

Cliquez sur une partie vide du canevas. Le panneau Properties commence par **View**, au sujet de la vue que vous regardez. Au-dessous de [ce qu’elle montre](what-a-view-shows.md#choisir-ce-quelle-montre) se trouvent les parties de sa ligne `layout` :

| Champ         | Ce qu’il règle                                                                               | Proposé pour                                                       |
| ------------- | -------------------------------------------------------------------------------------------- | ------------------------------------------------------------------ |
| **Layout**    | L’algorithme, avec une ligne sur ce qu’il fait                                               | Toutes les vues. **Sequence** est proposé pour une vue de scénario |
| **Direction** | Dans quel sens va la vue                                                                     | Layered, Tree et Grid                                              |
| **Spacing**   | Les pixels entre les blocs. Vide, c’est **Automatic** : l’espacement propre à la disposition | Toutes les dispositions sauf Fixed et Sequence                     |

Essayer une autre disposition garde la direction et l’espacement pour la suivante, sauf pour une séquence, qui ne prend ni l’une ni l’autre.

**Fixed** ne place que ce qui a un `pin … at` : les blocs qui n’en ont pas se mettent en rangée. Choisissez-la pour une vue que vous voulez [dessiner à la main](fixed-views.md). Undo rétablit la disposition précédente.

La direction propre à un conteneur est dans ses propriétés : voir [Conteneurs](#conteneurs).

## Choisir un algorithme

| Algorithme | Place les éléments                                                          | Lignes                                  | Convient pour                                                                      |
| ---------- | --------------------------------------------------------------------------- | --------------------------------------- | ---------------------------------------------------------------------------------- |
| `layered`  | en couches dans le sens de la vue, avec peu de croisements                  | à angles droits                         | l’architecture, les organigrammes, tout ce qui a un sens                           |
| `tree`     | en arbre régulier, les parents centrés au-dessus des enfants                | comme dans un organigramme d’entreprise | les organigrammes d’entreprise, les hiérarchies, les arbres de décision, les menus |
| `grid`     | en rangées ou en colonnes, dans l’ordre du modèle                           | à angles droits                         | les catalogues, les inventaires, les pages « tous nos services »                   |
| `radial`   | sur des anneaux autour de l’élément le plus relié                           | droites                                 | une étoile, un système et ses voisins                                              |
| `force`    | de sorte que les éléments reliés s’attirent et que les autres se repoussent | droites                                 | les réseaux et les cartes sans direction principale                                |
| `fixed`    | exactement là où les met `pin … at`                                         | selon leur tracé                        | les diagrammes dessinés à la main ou importés                                      |
| `sequence` | en lignes de vie, avec les étapes d’un scénario                             | des messages                            | les interactions dans le temps (voir la référence du DSL)                          |

En cas de doute, commencez par `layered` : elle traite n’importe quel graphe et respecte le sens de vos flèches. Changez quand l’image que vous voulez a une forme à elle.

### layered

La disposition par défaut. Les éléments sont en couches, de sorte que la plupart des lignes vont dans le sens de la vue, et l’ordre dans chaque couche est choisi pour éviter les croisements. Les lignes contournent les blocs à angle droit.

Une couche est une rangée quand la vue descend ou monte, une colonne quand elle va à droite ou à gauche. Les lignes décident des couches, et un élément n’en partage une qu’avec d’autres éléments de son propre conteneur.

#### Diriger les couches

Quelques lignes dans la vue les dirigent :

```
view orders {
  layout layered direction down
  pin start first                 // in the top row
  pin done failed last            // both in the bottom row
  align review approve reject     // one row, whichever way the view flows
  order approve review reject     // their order within it
  pin archive below done          // a later row than done's
}
```

| La ligne                   | Rôle                                                                                          |
| -------------------------- | --------------------------------------------------------------------------------------------- |
| `pin a b first`            | Les met dans la première couche. D’autres éléments peuvent s’y trouver aussi                  |
| `pin a b last`             | Les met dans la dernière couche                                                               |
| `align a b c`              | Les met dans une même couche : une rangée dans cette vue, une colonne si elle allait à droite |
| `align a b c horizontally` | Les aligne côte à côte, quel que soit le sens de la vue. `vertically` les empile              |
| `order a b c`              | Leur ordre dans une couche                                                                    |

- Une ligne vers un premier élément, ou depuis un dernier, va à contresens.
- Dans un conteneur, la première et la dernière couche sont celles du conteneur. Dans une grille de couloirs, ce sont celles de la rangée de l’élément.
- Des éléments alignés de deux conteneurs s’alignent, mais chacun est disposé avec son propre conteneur.
- **Diagram › Layer** écrit ces lignes pour les blocs que vous sélectionnez, et les retire : voir [Choisir une couche depuis le menu](moving.md#choisir-une-couche-depuis-le-menu).

On ne peut pas donner de numéro de couche. Les couches sont recalculées quand les lignes changent : après une modification sans rapport, un numéro désignerait donc une autre rangée. Ces lignes, elles, gardent leur sens.

#### Diriger tous les éléments qui portent une étiquette

`tag "db"` dans un `align`, ou dans un `pin … first` ou `last`, désigne chaque élément dessiné qui porte cette étiquette. `database tag "db"` désigne les bases de données qui la portent. `pin tag "db" last` les garde donc toutes dans la dernière couche, y compris celles que vous ajouterez plus tard. Faire glisser l’une d’elles écrit les noms des autres à la place.

### tree

Chaque élément pend sous celui dont la ligne l’atteint en premier : `a -> b` fait donc de `b` un enfant de `a`. Les éléments vers lesquels rien ne pointe sont les racines, côte à côte dans l’ordre où le modèle les déclare. Les enfants suivent l’ordre de leurs lignes.

Une ligne qui ne fait pas partie de l’arbre, comme celle d’un second parent ou une ligne qui remonte, est quand même dessinée, en contournant les blocs.

Les lignes de l’arbre vont du parent à une barre juste après sa rangée, la longent, puis rejoignent l’enfant, comme dans un organigramme d’entreprise. Le libellé d’une ligne est sur son dernier segment, à côté de l’enfant, et l’écart entre les rangées grandit pour lui faire place. `direction right` couche l’arbre sur le côté ; `up` et `left` le retournent.

### grid

Les éléments remplissent une grille dans l’ordre où le modèle les déclare, avec à peu près autant de rangées que de colonnes. Neuf éléments font trois rangées de trois ; dix font des rangées de quatre, quatre et deux. Pour en mettre un avant un autre, [montez-le ou descendez-le](moving.md#changer-lordre-dans-le-texte) dans le texte.

Chaque colonne est aussi large que son bloc le plus large et chaque rangée aussi haute que le plus haut, et les blocs sont centrés dans leurs cases.

| `direction`                  | Comment la grille se remplit               |
| ---------------------------- | ------------------------------------------ |
| `down`, la valeur par défaut | Rangée par rangée, de haut en bas          |
| `right`                      | Colonne par colonne, de gauche à droite    |
| `up`, `left`                 | Les deux mêmes, en partant de l’autre côté |

Les lignes passent entre les cases : une grille convient donc aux vues qui en ont peu. Pour beaucoup de lignes, choisissez `layered`.

### radial

L’élément qui a le plus de lignes va au milieu. Les éléments auxquels il est relié sont sur un anneau autour de lui, les leurs sur l’anneau suivant, et ainsi de suite.

- Chaque branche reçoit une part du cercle proportionnelle au nombre d’éléments qui en dépendent.
- Les anneaux sont espacés pour que les blocs et les libellés tiennent.
- Les parties de la vue qui ne sont pas reliées entre elles sont côte à côte.
- La direction ne s’applique pas.

### force

Chaque paire d’éléments se repousse et chaque ligne rapproche ses extrémités, jusqu’à ce que le mouvement cesse. Les éléments étroitement reliés se retrouvent proches, ce qui montre des groupes que l’on pourrait manquer dans une vue en couches. La direction ne s’applique pas.

La même vue donne toujours le même résultat, mais ajouter ou retirer un seul élément peut déplacer nettement les autres. Si l’image doit rester en place, utilisez des indications, ou passez à `fixed` une fois qu’elle vous plaît.

## Conteneurs

Tous les algorithmes automatiques disposent d’abord l’intérieur de chaque [conteneur](../dsl/containers.md) (les conteneurs d’un système, les membres d’un groupe), avec le même algorithme, puis placent le conteneur comme un seul bloc parmi ses voisins. Les lignes entre éléments de conteneurs différents contournent les blocs qui les séparent.

Dans une vue `layered`, un conteneur peut aller dans son propre sens : `layout of` le nomme et donne sa direction, et les conteneurs qu’il contient vont dans ce sens aussi, sauf s’ils disent autre chose.

```
view pipeline {
  layout of build direction right     // build's steps in a row, the rest of the view top to bottom
}
```

Sur le canevas, sélectionnez le conteneur et choisissez **Direction** dans la section **Layout** de ses propriétés. **Inherited** retire la ligne et nomme la direction que suit alors le conteneur : celle du conteneur qui l’entoure, ou à défaut celle de la vue.

`layout of` ne prend que `direction` : l’algorithme et l’espacement sont ceux de la vue. Le `direction` de Mermaid dans un `subgraph` est importé sous cette forme. C’est un avertissement dans ces cas :

- Dans une vue avec un autre algorithme, car seul `layered` la lit.
- Pour la portée même de la vue. Ses enfants sont le niveau supérieur de la vue : réglez donc le `direction` de la vue.
- Pour un élément que la vue ne dessine pas, ou dont elle ne dessine aucun enfant.

## Les indications restent valables

Les lignes qui placent un bloc fonctionnent dans toutes les dispositions automatiques, à une exception près :

| Indication                  | Dans les dispositions automatiques                                                                                 |
| --------------------------- | ------------------------------------------------------------------------------------------------------------------ |
| `pin a below b`             | Fonctionne dans toutes                                                                                             |
| `order a b c`               | Fonctionne dans toutes                                                                                             |
| `align a b`, sans axe       | Les aligne perpendiculairement au sens de la vue. Dans `radial` et `force`, qui n’en ont pas, en rangée            |
| `pin a at X, Y`             | Met le bloc à ce point                                                                                             |
| `pin a first`, `pin a last` | Ne fonctionne que dans `layered`, car il leur faut des couches. Les autres affichent un avertissement sur la ligne |

Quand le placement de l’algorithme ne respecte pas une indication, DiaDraw déplace ensuite les éléments et retrace les lignes concernées. `diadraw render` avertit de toute indication qui n’a malgré tout pas pu être respectée.

Le point d’un `pin … at` se compte à partir du coin supérieur gauche du conteneur de l’élément. `pin shop.web at 40, 60` garde donc `web` à cet endroit dans `shop`, où que la disposition mette `shop` : voir [Les épingles dans un conteneur](../dsl/pins-inside-a-container.md).

Faire glisser un élément sur le canevas écrit `pin … at`. Avec Option ou Alt enfoncée, cela écrit l’une des autres : voir [Déplacer des blocs](moving.md).

## Les noms que DiaDraw ne connaît pas

Un nom mal écrit ou non pris en charge, comme `layout circular` ou `layout layred`, dessine la vue avec `layered` et affiche sur la ligne `layout` un avertissement qui énumère les noms connus. Le nom reste dans votre fichier : rien n’est donc perdu si une version ultérieure l’ajoute.

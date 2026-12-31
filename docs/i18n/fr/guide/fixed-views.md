# Dessiner à la main dans les vues fixes

La plupart des vues sont disposées pour vous : vous dites ce qu’elles contiennent, et pouvez orienter la disposition avec des indications comme `pin db below web`. Une vue avec `layout fixed` est l’inverse. Chaque bloc reste où vous le mettez, à la taille que vous avez choisie, et les lignes se plient où vous le dites.

Les diagrammes importés de draw.io l’utilisent, et toute vue que vous écrivez le peut aussi :

```diadraw example
model {
  web = container "Web app"
  db = database "Orders"
  writes = web -> db "writes"
}

view checkout {
  include *
  layout fixed
  pin web at 40, 40 size 160, 70
  pin db at 320, 200
  route writes via 380, 90
}
```

| La ligne                   | Rôle                                                                                            |
| -------------------------- | ----------------------------------------------------------------------------------------------- |
| `pin web at 40, 40`        | Met le coin supérieur gauche du bloc à ce point                                                 |
| `size 160, 70` à la suite  | Donne au bloc une largeur et une hauteur. Sans cela, il garde la taille que demande son libellé |
| `route writes via 380, 90` | Énumère les points où la ligne se plie                                                          |

Un `route` désigne sa ligne par son nom, ou par ses extrémités, comme `route web -> db` (voir [Les tracés par nom](relationship-ids.md#les-tracés-par-nom)). Les éléments sans `pin` se mettent en rangée sous les éléments épinglés.

## Les blocs dans un conteneur

Le point d’un bloc dans un conteneur se compte à partir du coin supérieur gauche du conteneur :

```
view checkout {
  include *
  layout fixed
  pin shop at 200, 100
  pin shop.web at 40, 60
}
```

Ici, `web` se trouve à 240, 160 sur la page.

- Un conteneur sans taille est aussi grand que le demande ce qu’il contient.
- Ce qui n’a pas de `pin` se range sous les blocs épinglés de son propre conteneur. Un conteneur qui n’en a pas se range comme tout autre bloc, avec ce qu’il contient.
- Les points de pli d’un `route` se comptent toujours à partir de la page.

## Dessiner sur le canevas

Sur le canevas, vous pouvez dessiner tout cela :

| Pour                                | Faites ceci                                                    | Ce qui change dans le texte |
| ----------------------------------- | -------------------------------------------------------------- | --------------------------- |
| Déplacer un bloc                    | Faites-le glisser                                              | Son `pin … at`              |
| Redimensionner un bloc              | Faites glisser l’une des poignées de ses coins                 | Son `pin … at … size`       |
| Plier une ligne                     | Faites glisser une poignée sur la ligne                        | Son `route … via`           |
| Choisir où une ligne touche un bloc | Faites glisser l’extrémité de la ligne le long du bord du bloc | Son `route … from` ou `to`  |

Les poignées apparaissent quand un seul bloc ou une seule ligne est sélectionné, dans l’application web et dans l’application de bureau.

Elles fonctionnent aussi dans un [conteneur pivoté](resize-and-rotate.md#faire-pivoter-un-conteneur). Les lignes `pin` et `route` de ce qu’il contient [disent où cela se trouve avant la rotation](resize-and-rotate.md#les-indications-dans-un-conteneur-pivoté).

## Déplacer

Faites glisser un bloc et il arrive là où vous le relâchez, avec ou sans Option (Alt). Sa ligne `pin … at` prend la nouvelle position, et la taille qu’il avait reste. Un conteneur emmène tout ce qu’il contient, et les plis des lignes entre ces éléments.

Quand la [grille](grid.md) est affichée, le bloc arrive sur un de ses points. [Déplacer des blocs](moving.md) dit ce que fait un glissement dans les autres dispositions.

## Redimensionner

Faites glisser la poignée d’un coin du bloc sélectionné, [comme dans toutes les vues](resize-and-rotate.md#redimensionner). Quand vous relâchez, le `pin` du bloc prend la nouvelle position et la nouvelle taille :

| Avant                               | Après                                            |
| ----------------------------------- | ------------------------------------------------ |
| `pin web at 40, 40   // storefront` | `pin web at 40, 40 size 180, 80   // storefront` |

Un bloc sans `pin` en reçoit un, à la place qu’il avait. Pour retirer une taille, voir [Ajuster un bloc à son contenu](resize-and-rotate.md#ajuster-un-bloc-à-son-contenu).

Ce qui est épinglé dans un conteneur reste où il est sur la page : quand le côté gauche ou le haut du conteneur se déplace, les lignes `pin` à l’intérieur sont réécrites. Le reste se range à partir du nouveau coin.

Un conteneur pivoté tourne autour de son milieu. Déplacer un côté, le sien ou celui d’un conteneur qu’il contient, peut donc réécrire les plis des lignes à l’intérieur et y changer les positions épinglées d’une fraction.

## Plier des lignes

Sélectionnez une ligne et des poignées y apparaissent :

| Ce que vous faites glisser                                   | Rôle            |
| ------------------------------------------------------------ | --------------- |
| La poignée ronde sur un point de pli                         | Déplace ce pli  |
| La poignée plus petite et plus claire au milieu d’un segment | Y ajoute un pli |
| Un pli, jusque sur la droite entre ses voisins               | Retire ce pli   |

Quand vous relâchez, le `route` de la ligne énumère tous ses points de pli, dans l’ordre :

```
  route writes via 380, 90 380, 150
```

### Ce qui reste dans un tracé

- Un `from` ou un `to` déjà présent dans le tracé, qui dit [où la ligne touche ses blocs](#où-une-ligne-touche-ses-blocs), est gardé.
- Un tracé sans points de pli et sans `from` ni `to` est retiré, et la ligne est de nouveau droite.

Là où des lignes se superposeraient, DiaDraw les dessine à quelques pixels l’une de l’autre. Les poignées restent sur les plis tels qu’ils sont écrits, et eux seuls sont réécrits.

### Les lignes qui gardent leur forme

La forme d’une ligne est son [style de connexion](line-styles.md). Deux d’entre eux la gardent pendant que vous la pliez :

| La forme                                                 | Ce qu’elle garde                                                                                                      |
| -------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------- |
| Angles droits (`orthogonalEdgeStyle`)                    | Ses angles droits : après le déplacement d’un pli, elle reçoit les coins qu’il lui faut                               |
| Straight+, extrémités perpendiculaires (`perpendicular`) | Ses courts segments aux extrémités : les poignées sont sur les plis entre eux, et ces segments suivent les extrémités |

### Quel nom utilise le tracé

| La ligne                                                             | Ce qu’écrit le pli                       |
| -------------------------------------------------------------------- | ---------------------------------------- |
| A un nom                                                             | `route writes via …`                     |
| N’a pas de nom, et est la seule ligne entre ses extrémités           | `route web -> db via …`                  |
| N’a pas de nom, et est l’une de plusieurs entre les mêmes extrémités | D’abord un nom pour elle, puis son tracé |

Le canevas prend le nom dans le libellé de la ligne, ou dans ses extrémités : `web -> cache "reads"` devient `reads = web -> cache "reads"`, avec `route reads via …`.

Rebrancher une ligne, ou la rendre à sens unique ou à double sens, peut la mettre à côté d’une ligne tracée entre les mêmes extrémités. Le canevas nomme alors cette dernière de la même façon.

Si vous changez les extrémités d’une ligne dans le texte, un tracé désigné par ses extrémités peut cesser de s’appliquer. [Nommez donc la relation](relationship-ids.md#quand-nommer-une-relation) quand vous façonnez sa ligne à la main : `writes = web -> db`.

## Où une ligne touche ses blocs

Une ligne quitte ses blocs et y entre là où elle pointe vers eux. Pour choisir l’endroit vous-même, sélectionnez la ligne et faites glisser la poignée ronde de son extrémité le long du bord du bloc où elle se trouve.

Une ligne en tirets et la position de l’endroit montrent où elle va. Relâchez, et l’extrémité y est **fixée** :

```
  route writes from 1, 0.25 to 0, 0.5
```

`from` est l’endroit où la ligne quitte sa source et `to` celui où elle entre dans sa cible, en fractions du bloc. `0, 0` est son coin supérieur gauche et `1, 1` son coin inférieur droit : `1, 0.25` est donc au quart de la hauteur sur le côté droit, en partant du haut.

L’extrémité garde sa place sur le bloc quand le bloc est déplacé, redimensionné ou pivoté, et les points de pli de la ligne restent tels quels.

| Où vous relâchez l’extrémité                               | Ce qui se passe                                                                                                     |
| ---------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------- |
| Près du bord de son bloc                                   | Elle y est fixée                                                                                                    |
| Bien à l’intérieur de son bloc                             | Elle est libérée : la ligne pointe vers le bloc comme avant                                                         |
| Là où vous l’avez prise                                    | Rien                                                                                                                |
| Sur un autre élément, un port ou une ligne, comme ailleurs | La ligne est [rebranchée](reconnecting-lines.md#rebrancher-une-ligne), et une extrémité qui était fixée est libérée |

L’extrémité s’aligne sur le milieu d’un côté, et sur la [grille](grid.md) quand elle est affichée. Sur un losange, une ellipse ou un cercle, elle suit la forme et s’aligne sur ses quatre points extrêmes.

### Les extrémités qui gardent leur place

| L’extrémité                                                                                              | Où elle reste                         |
| -------------------------------------------------------------------------------------------------------- | ------------------------------------- |
| Sur un port                                                                                              | Au port                               |
| D’une ligne qui part d’une ligne de tableau ou y arrive                                                  | Sur le côté de cette ligne de tableau |
| Celle que partagent les lignes d’un [ensemble de catégories](../dsl/category-sets-and-exclusive-arcs.md) | Au cercle de l’ensemble               |
| D’une ligne qui se termine sur une autre ligne                                                           | Là où la disposition la dessine       |

### Les lignes à angles droits dont une extrémité est fixée

Une ligne sans points de pli contourne les autres blocs depuis le côté où son extrémité est fixée. Une ligne qui a des points de pli rejoint ce côté à angle droit : quand son dernier pli la ferait arriver le long du côté, par exemple après le déplacement du bloc, elle tourne à 20 pixels du côté et entre tout droit.

Certaines restent telles que les met le tracé et peuvent croiser un bloc : donnez-leur donc des points de pli :

- une ligne dont une extrémité est fixée sur un bloc pivoté ;
- une ligne dont une extrémité est fixée à un coin d’un conteneur, ou à l’intérieur, et dont l’autre extrémité est dans ce conteneur ;
- avec le thème `drawio`, une ligne qui a sa propre apparence draw.io, comme les lignes importées, et qui se plie comme draw.io la plie.

## Ce qui arrive à votre texte

Chaque modification est une petite édition de votre fichier et une étape d’annulation, partagée avec l’éditeur de texte.

| La modification                          | Ce qui est écrit                                                                                      |
| ---------------------------------------- | ----------------------------------------------------------------------------------------------------- |
| Un `pin` ou un `route` déjà présent      | Réécrit sur place. Le commentaire qui le suit reste                                                   |
| La même chose, dans une vue d’un système | Le nom reste tel que vous l’avez écrit : `pin web`, et non `pin shop.web`                             |
| Un nouveau `pin` ou `route`              | Ajouté après les autres lignes de la vue                                                              |
| Coordonnées                              | Arrondies à des nombres entiers, sauf pour garder en place ce que contient un conteneur redimensionné |
| Les fractions d’un `from` ou d’un `to`   | Arrondies à quatre chiffres                                                                           |

## Dans les autres dispositions

Les poignées de pli n’apparaissent que dans les vues fixes, et faire glisser l’extrémité d’une ligne ailleurs ne fait que la rebrancher. Dans les autres vues, les lignes viennent de la disposition : ajoutez `layout fixed` pour dessiner une vue à la main, ou orientez la disposition avec des indications ([Dispositions](layouts.md)).

Le redimensionnement fonctionne dans toutes les vues, et la rotation dans toutes sauf un diagramme de séquence : voir [Redimensionner et faire pivoter](resize-and-rotate.md).

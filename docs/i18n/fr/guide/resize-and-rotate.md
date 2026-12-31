# Redimensionner et faire pivoter

Un bloc du canevas peut être agrandi ou réduit dans toutes les vues, et pivoté dans toutes sauf un diagramme de séquence. Chaque modification est une ligne dans la vue et ne concerne donc qu’elle : le même élément peut être grand dans une vue de détail et petit dans une vue d’ensemble.

```diadraw example
model {
  web = container "Web app"
  db = database "Orders"
  web -> db "writes"
}

view checkout {
  include *
  size web 220, 90
  rotate db -15
}
```

| Pour                              | Faites ceci                                                           | La vue reçoit         |
| --------------------------------- | --------------------------------------------------------------------- | --------------------- |
| Redimensionner un bloc            | Faites glisser l’une des poignées de ses coins                        | `size web 220, 90`    |
| Rendre à un bloc sa propre taille | Double-cliquez sur une poignée de coin, ou choisissez **Size to fit** | aucun `size` pour lui |
| Faire pivoter un bloc             | Faites glisser la poignée ronde près de son coin supérieur droit      | `rotate db -15`       |

Les poignées apparaissent quand un seul bloc est sélectionné, dans l’application web et dans l’application de bureau.

## Redimensionner

Sélectionnez un bloc et une petite poignée carrée apparaît à chaque coin. Faites-en glisser une : le coin opposé reste en place, et la nouvelle taille s’affiche au-dessus du bloc pendant le glissement.

| Pendant le glissement | Ce qui se passe                                                                                             |
| --------------------- | ----------------------------------------------------------------------------------------------------------- |
| Aucune touche         | Le coin suit le pointeur. Quand la [grille](grid.md) est affichée, il s’y pose                              |
| **Maj** enfoncée      | Le bloc garde ses proportions : largeur et hauteur changent ensemble, sans suivre la grille                 |
| Le bloc devient petit | Il s’arrête à 10 × 10, ou à un pas entier de la grille quand elle est affichée et que ce pas est plus grand |

Un redimensionnement avec Maj suit celle des deux dimensions où le pointeur demande le plus. Les tailles sont des nombres entiers : les proportions sont donc gardées à une unité près.

### Où la taille est écrite

| La vue                                                                  | Ce qu’écrit le relâchement                                                                        |
| ----------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------- |
| Disposée automatiquement (`layered`, `tree`, `grid`, `radial`, `force`) | `size web 220, 90`. La disposition arrange le reste autour de lui : le bloc peut donc se déplacer |
| Un diagramme de séquence                                                | `size web 220, 90`, la taille de l’en-tête du participant                                         |
| Une [vue fixe](fixed-views.md)                                          | La taille va dans la ligne propre au bloc : `pin web at 40, 60 size 220, 90`                      |

### Redimensionner un conteneur

Un conteneur, c’est-à-dire un bloc qui en contient d’autres, peut être redimensionné dans toutes les vues. Son `size` est la taille minimale qu’il prend :

- Il n’est jamais plus petit que ses enfants et leurs marges.
- La place qu’il gagne s’ajoute à droite et en bas : les enfants gardent donc leur place sous son nom.
- Une taille qui ne dépasse les enfants dans aucun des deux sens ne fait rien.

Le canevas ne laisse jamais une telle taille. Réduire un conteneur au-dessous de ses enfants n’en écrit aucune, et retire celle qu’il avait.

Une modification peut aussi faire que les enfants demandent plus de place que n’en donne `size` dans les deux sens, par exemple l’ajout ou l’agrandissement d’un bloc. Elle retire alors le `size` de la vue où vous êtes, et une seule annulation le rétablit.

Une taille que vous avez saisie et qui ne fait rien est nommée au-dessus du canevas, parmi les indications de disposition qui n’ont pas pu être respectées. Cliquez dessus pour aller à sa ligne.

Un conteneur avec un `pin` dans une vue fixe fait exception : il prend exactement la taille donnée, même plus petite que ses enfants.

## Ajuster un bloc à son contenu

Pour annuler un redimensionnement et rendre à un bloc la taille que demandent son libellé et sa forme, ajustez-le :

| Où                                                     | Que faire                                                    |
| ------------------------------------------------------ | ------------------------------------------------------------ |
| Sur le bloc                                            | Double-cliquez sur l’une des poignées de ses coins           |
| La barre de menus                                      | **Diagram ▸ Size to fit** (⌥⌘= sur Mac, Ctrl+Alt+= ailleurs) |
| Le menu du clic droit, ou **⋯** à côté de la sélection | **Size to fit**                                              |
| La barre à côté de plusieurs blocs sélectionnés        | **Size to fit**                                              |

La commande agit sur tous les blocs sélectionnés à la fois et s’annule en une étape.

L’ajustement retire la taille du texte et n’en écrit pas de nouvelle : le bloc suit donc désormais son contenu. Renommez-le et il grandit ou rétrécit d’autant.

| Le bloc                                                                 | Ce qui change dans le texte                                                                 |
| ----------------------------------------------------------------------- | ------------------------------------------------------------------------------------------- |
| Dans une vue disposée automatiquement, ou dans un diagramme de séquence | Sa ligne `size` disparaît                                                                   |
| Dans une vue fixe                                                       | Il garde sa place : `pin web at 40, 60 size 220, 90` devient `pin web at 40, 60`            |
| Un conteneur dans une vue fixe                                          | Il garde sa place de la même façon, et devient aussi grand que le demande ce qu’il contient |
| Un conteneur dans une autre vue                                         | Sa ligne `size` disparaît, et il entoure de nouveau ses enfants                             |
| Un bloc sans taille à lui                                               | Rien : il est déjà ajusté                                                                   |

## Faire pivoter

Un bloc sélectionné a une poignée ronde tout près de son coin supérieur droit. Faites-la glisser autour du bloc : le bloc tourne d’autant que le pointeur tourne autour de son centre, et l’angle s’affiche au-dessus du bloc pendant le glissement.

| Quoi           | Comment cela fonctionne                                                                                                     |
| -------------- | --------------------------------------------------------------------------------------------------------------------------- |
| L’angle        | S’aligne sur un multiple de 15° quand il en est à moins de 5°, et sur des degrés entiers sinon                              |
| Le relâchement | Écrit `rotate db -15` : des degrés dans le sens des aiguilles d’une montre ; un angle négatif tourne donc dans l’autre sens |
| Redressé       | Ramener le bloc à 0° retire la ligne                                                                                        |

Le libellé tourne avec la forme. Les lignes rejoignent le contour pivoté, et les dispositions automatiques laissent de la place à la forme pivotée : un bloc long mis debout prend donc la place d’un bloc haut.

### Faire pivoter un conteneur

Un conteneur a la même poignée, et tourne d’une seule pièce autour du milieu de son bloc. Voici ce que lui fait `rotate shop 30` :

| Partie                                                        | Ce qui lui arrive                                                              |
| ------------------------------------------------------------- | ------------------------------------------------------------------------------ |
| Son titre, ses enfants, leurs ports et les lignes entre eux   | Tournent avec lui. L’arrangement à l’intérieur reste celui d’avant la rotation |
| Une ligne vers quelque chose à l’extérieur                    | Est tracée jusqu’à l’endroit où se retrouve l’enfant                           |
| Le texte des lignes, et les notes, textes et cadres de la vue | Restent droits                                                                 |
| Un enfant qui a son propre `rotate`                           | Sa rotation s’ajoute à celle du conteneur                                      |

Un enfant à 30° dans un conteneur à 45° est dessiné à 75°, et c’est l’angle que montre sa poignée.

Vous pouvez continuer d’arranger ce qui est à l’intérieur. Un bloc suit le pointeur quand vous le faites glisser ou le redimensionnez, y compris pour entrer dans le conteneur ou en sortir, et il en va de même des plis d’une ligne.

Le texte garde les positions d’avant la rotation : ses nombres peuvent donc changer dans une autre direction que celle du pointeur. Avec Option (Alt) enfoncée, un bloc est placé par rapport aux côtés du conteneur : dans un conteneur pivoté de 90°, un bloc relâché à droite d’un autre est `above` lui.

### Les indications dans un conteneur pivoté

| L’indication                                                                                                  | Ce qui lui arrive                                  |
| ------------------------------------------------------------------------------------------------------------- | -------------------------------------------------- |
| Le `pin … at` d’un enfant                                                                                     | Dit où est l’enfant avant la rotation              |
| Le `via` d’une ligne dont les deux extrémités sont à l’intérieur                                              | Dit où la ligne se plie avant la rotation          |
| Le `via` d’une ligne vers quelque chose à l’extérieur                                                         | Dit où la ligne se plie telle qu’elle est dessinée |
| Un `align`, un `order` ou un `pin … below …` entre quelque chose à l’intérieur et quelque chose à l’extérieur | Pas respecté                                       |

Une indication non respectée est nommée au-dessus du canevas, comme une taille de conteneur qui ne fait rien.

### Ce qui ne pivote pas

Ces éléments n’ont pas de poignée ronde, et un `rotate` sur l’un d’eux est nommé de la même façon au-dessus du canevas :

- un participant d’un diagramme de séquence ;
- un couloir, un autre groupe dessiné autour de ce qui est `in` lui, ou un arc dessiné en travers de lignes ;
- un port ou une ligne de tableau pris isolément ;
- un élément qui en contient d’autres, à l’intérieur de huit éléments pivotés.

Les exportations vers draw.io et BPMN dessinent chaque élément droit.

## Ce qui arrive à votre texte

| La modification                       | Ce qui est écrit                                                                                   |
| ------------------------------------- | -------------------------------------------------------------------------------------------------- |
| Un `size` ou un `rotate` déjà présent | Réécrit sur place, en gardant le commentaire qui le suit et le nom tel que vous l’avez écrit       |
| Un nouveau `size` ou `rotate`         | Ajouté après les autres lignes de la vue, avec le nom complet de l’élément, comme `shop.web`       |
| Déplacer un bloc                      | Ne change jamais son `size` ni son `rotate`                                                        |
| Les nombres                           | Les tailles sont des nombres entiers. Les rotations ont au plus un dixième de degré, de -180 à 180 |

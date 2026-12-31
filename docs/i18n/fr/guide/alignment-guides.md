# Les guides d’alignement

Pendant que vous faites glisser un bloc, il s’aligne sur les blocs qui l’entourent. Il se cale sur une ligne d’un autre bloc quand il en est à 6 pixels ou moins :

| Pour le bloc que l’on fait glisser | Se cale, sur un autre bloc, sur   |
| ---------------------------------- | --------------------------------- |
| Bord gauche, centre ou bord droit  | Bord gauche, centre ou bord droit |
| Haut, milieu ou bas                | Haut, milieu ou bas               |

Une fine ligne rose relie alors les blocs alignés, en dépassant un peu à chaque bout. Une petite croix marque l’endroit où chaque bloc touche la ligne : vous voyez ainsi sur quels blocs il s’est aligné.

- Plusieurs lignes peuvent apparaître à la fois : un bloc aussi large que celui du dessus s’aligne à gauche, au centre et à droite.
- La portée est la même à l’écran à tous les niveaux de zoom.
- Relâcher écrit la position alignée, comme tout déplacement (`pin db at 300, 80`). Voir [Déplacer des blocs](moving.md).

## Ce qui s’aligne sur quoi

| Vous faites glisser                                         | Comment il s’aligne                                                          |
| ----------------------------------------------------------- | ---------------------------------------------------------------------------- |
| Un seul bloc                                                | Par son propre contour, ou par celui de sa forme pivotée quand il est pivoté |
| Plusieurs blocs sélectionnés, ou un groupe                  | Par le rectangle qui les entoure tous                                        |
| Une note, un texte, une légende ou un cadre placé avec `at` | Sur les blocs et les autres décorations                                      |
| Un bloc dans son conteneur                                  | Sur les bords du conteneur aussi                                             |

- Des blocs qui se déplacent ensemble ne s’alignent jamais les uns sur les autres.
- Aligner un bloc sur les bords de son conteneur est la façon de lui donner la même marge que ses voisins.
- Un bloc ne s’aligne jamais sur ce qu’il contient.
- On ne s’aligne pas sur les ports, les lignes de tableaux ni les blocs dessinés sur le bord d’un autre bloc ou sur une ligne. Ils se déplacent avec ce à quoi ils appartiennent.

## Quand il n’y a pas de guides

Les guides fonctionnent pour tout glissement simple dans toutes les vues, sauf ceux-ci :

| Le glissement                                                  | Ce qui place le bloc à la place                                       |
| -------------------------------------------------------------- | --------------------------------------------------------------------- |
| Une ligne de vie d’une vue de séquence                         | L’ordre des lignes de vie                                             |
| Un bloc qui entre dans un conteneur ou en sort                 | La disposition. Une vue `layout fixed` affiche des guides dans ce cas |
| Un glissement avec Option enfoncée (Alt sous Windows et Linux) | La disposition, qui place le bloc par rapport à ses voisins           |

## Avec la grille

Quand la grille est affichée, un guide l’emporte sur l’axe où il aligne, et la grille s’applique toujours sur l’autre. S’aligner sur un bloc hors de la grille met aussi le vôtre hors de la grille sur cet axe. Voir [La grille](grid.md).

## Désactiver les guides

Maintenez Command (Ctrl sous Windows et Linux) pendant le glissement pour poser un bloc exactement là où vous le relâchez, sans l’aligner sur les guides ni sur la grille.

Pour désactiver durablement les guides, choisissez **View ▸ Snap to guides**. Comme la grille, c’est un réglage de l’application, pas du dessin : il n’écrit rien dans votre texte, et DiaDraw le retient après un redémarrage. Les guides sont actifs jusqu’à ce que vous les désactiviez.

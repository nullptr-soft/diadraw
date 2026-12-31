# La grille

La grille vous aide à aligner des blocs à la main. Elle est dessinée derrière le diagramme en points pâles, avec un point plus marqué tous les cinq pas. Quand on s’éloigne beaucoup, les points les plus clairs s’effacent d’abord.

| Pour                          | Faites ceci                                                                                                                          |
| ----------------------------- | ------------------------------------------------------------------------------------------------------------------------------------ |
| Afficher ou masquer la grille | Choisissez **View ▸ Show grid**, appuyez sur ⌘' (Ctrl+'), ou utilisez le bouton de la grille dans le coin inférieur droit du canevas |
| Changer son pas               | Choisissez 5, 10, 20 ou 40 dans **View ▸ Grid spacing**. Cela affiche aussi la grille                                                |

La première fois que vous ouvrez DiaDraw, la grille est affichée avec un pas de 20. Ensuite, l’application retient votre choix, même après un redémarrage. Masquez la grille pour un glissement libre, et affichez-la de nouveau pour retrouver le même pas.

La grille est un réglage de l’application, pas du dessin. La changer ne touche ni au texte de votre diagramme ni aux positions qu’il contient.

## Ce qui se pose sur la grille

Quand la grille est affichée, ce que vous faites sur le canevas s’y pose :

| Ce que vous faites                                                | Où cela se pose                                                  |
| ----------------------------------------------------------------- | ---------------------------------------------------------------- |
| Déplacer un bloc                                                  | Son coin supérieur gauche va au point de grille le plus proche   |
| Redimensionner un bloc dans une vue `layout fixed`                | Le coin que vous faites glisser va à un point de grille          |
| Redimensionner un bloc dans une autre vue, ou un bloc pivoté      | Sa largeur et sa hauteur deviennent des pas entiers de la grille |
| Plier une ligne dans une vue `layout fixed`                       | Le point de pli va à un point de grille                          |
| Faire glisser l’extrémité d’une ligne le long du côté de son bloc | Elle s’arrête là où une ligne de la grille croise le côté        |

Un bloc déplacé reçoit des nombres de la grille dans sa ligne : `pin db at 260, 240` avec un pas de 20. Dans un conteneur, le point [se compte à partir du coin du conteneur](moving.md) : les nombres n’y sont donc ceux de la grille que si le conteneur y est posé aussi.

Dans les vues à disposition automatique, c’est la disposition qui décide où va un bloc redimensionné, et seul son `size` est écrit. C’est pourquoi, là, c’est la taille qui se pose sur la grille.

Voir [Déplacer des blocs](moving.md) et [Redimensionner et faire pivoter](resize-and-rotate.md).

## Ce qui ne s’y pose pas

| Ce que vous faites                                               | Ce qui se passe                                                               |
| ---------------------------------------------------------------- | ----------------------------------------------------------------------------- |
| Aligner un bloc sur un autre en le déplaçant                     | Le [guide d’alignement](alignment-guides.md) l’emporte sur cet axe            |
| Déplacer un bloc dans un autre conteneur                         | La disposition le place, sauf dans une vue `layout fixed`                     |
| Redimensionner avec Maj enfoncée, ce qui garde les proportions   | La taille ne s’aligne pas sur la grille                                       |
| Faire pivoter un bloc                                            | Il garde ses propres pas de 15°                                               |
| Faire glisser avec Option enfoncée (Alt sous Windows et Linux)   | Le bloc est placé par rapport à ses voisins, comme la disposition le juge bon |
| Faire glisser avec Command enfoncée (Ctrl sous Windows et Linux) | Le bloc se pose exactement là où vous le relâchez                             |

Dans une vue `layout fixed`, un glissement avec Option enfoncée écrit toujours `pin … at`. Il pose le bloc exactement là où vous le relâchez, hors de la grille.

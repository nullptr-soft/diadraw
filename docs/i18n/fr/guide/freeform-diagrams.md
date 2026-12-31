# Diagrammes libres

Un dessin n’a pas toujours de notation. Pour un croquis, le plan d’une pièce ou une diapositive, mettez des blocs où vous voulez et donnez-leur l’apparence qui vous plaît. La vue dit `layout fixed`, et rien ne bouge tout seul.

```diadraw example
style idea {
  fill "#fff2cc"
  stroke "#d6b656"
  rounded true
}

style plan {
  shape cloud
}

style ship {
  shape hexagon
  fill "#d5e8d4"
  stroke "#82b366"
}

model {
  idea = process "An idea"
  plan = process "Talk it over"
  ship = process "Do it"

  idea -> plan
  plan -> ship
}

view sketch {
  include *
  layout fixed
  pin idea at 20, 90 size 130, 60
  pin plan at 220, 20 size 170, 110
  pin ship at 460, 90 size 130, 70
  note "Still open: when?" at 230, 180
}
```

## En dessiner un

1. Cliquez sur une partie vide du canevas. Dans Properties, sous **View**, réglez la disposition sur **Fixed**.
2. Ajoutez des blocs avec **Add shape**, et faites-les glisser à leur place.
3. Faites glisser un coin pour changer la taille d’un bloc, et la poignée ronde près de son coin supérieur droit pour le tourner.
4. Faites glisser la poignée ronde sur le côté d’un bloc jusqu’à un autre bloc pour les relier.
5. Faites glisser une poignée sur une ligne pour la plier.

Tout ce que vous faites s’écrit dans le texte, mais vous pouvez l’ignorer.

## Ce que vous pouvez utiliser

| Pour                                                              | Voir                                                                   |
| ----------------------------------------------------------------- | ---------------------------------------------------------------------- |
| Déplacer, redimensionner et plier avec précision                  | [Dessiner à la main dans les vues fixes](fixed-views.md)               |
| Aligner des blocs                                                 | [La grille](grid.md) et [Les guides d’alignement](alignment-guides.md) |
| Donner à un bloc une couleur ou une autre forme                   | [L’apparence d’un élément](element-look.md)                            |
| Choisir une forme par son nom                                     | [Les formes de base](../dsl/base-shapes.md)                            |
| Donner à une ligne des points, des courbes ou d’autres extrémités | [Extrémités et styles de trait](line-styles.md)                        |
| Écrire du texte, des notes et des cadres sur le canevas           | [Annoter une vue](annotating-a-view.md)                                |
| Mettre des formes dans un cadre avec un titre                     | [Grouper des formes](grouping.md)                                      |

## Quand laisser DiaDraw faire la disposition

Un dessin qui change sans cesse est plus facile à tenir sans `layout fixed` : un nouveau bloc trouve alors sa place tout seul, et les autres s’écartent. Vous pouvez toujours dire où va tel ou tel bloc. Voir [Déplacer des blocs](moving.md).

## Ensuite

- **File ▸ Examples… ▸ C4 ▸ Freeform notes** met une note à une place choisie.
- [Importer et exporter](import-export.md#drawio) lit les fichiers de draw.io, dont les formes gardent leur place.

# Éléments pivotés

Le `rotate` d’une vue fait pivoter un élément avec tout ce qui est dessiné dedans, d’un seul tenant autour du milieu de son bloc :

```
model {
  shop = system "Shop" {
    web = container "Web app"
    orders = database "Orders"
    web -> orders
  }
}

view main {
  include *
  rotate shop 30
}
```

- Les enfants y gardent leur place, et le `rotate` de chaque enfant s’ajoute à celui de l’élément.
- Les lignes entre eux pivotent aussi. Une ligne vers quelque chose à l’extérieur va là où l’enfant se retrouve.
- Le texte sur les lignes, ainsi que les notes, les textes et les cadres de la vue, restent droits.

## Placé droit, puis pivoté

L’élément est placé comme s’il était droit, puis pivoté.

| Écrit                                                                               | Indique                                 |
| ----------------------------------------------------------------------------------- | --------------------------------------- |
| Un `pin` de quelque chose à l’intérieur                                             | Où cela se trouve avant la rotation     |
| Dans une vue fixe, le `via` d’une ligne dont les deux extrémités sont à l’intérieur | Où se trouve la ligne avant la rotation |
| Le `via` d’une ligne vers l’extérieur                                               | Où la ligne est dessinée                |

## Ce qui est signalé comme ignoré

| Indication                          | Quand                                                                                                                   |
| ----------------------------------- | ----------------------------------------------------------------------------------------------------------------------- |
| `align`, `order`, `pin a.b below c` | Elle lie un élément de l’intérieur à un élément de l’extérieur, ou à l’élément pivoté lui-même                          |
| `rotate`                            | Dans une vue de séquence                                                                                                |
| `rotate`                            | Sur une rangée ou un port : ils ne pivotent qu’avec leur propriétaire                                                   |
| `rotate`                            | Sur un groupe dessiné autour de ce qui lui appartient par `in` (un couloir), ou sur un arc dessiné en travers de lignes |
| `rotate`                            | Sur un élément qui en contient d’autres, déjà à l’intérieur de huit éléments pivotés                                    |

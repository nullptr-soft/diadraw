# Clés de style des lignes

L’apparence d’une ligne est un bloc de style qui la nomme, une ligne a donc besoin d’un nom avant d’avoir une apparence à elle :

```
style check {
  endArrow open
  dashed true
  dashPattern "1 3"
  edgeStyle orthogonalEdgeStyle
  labelAt end
}

model {
  a = process "Billing"
  b = decision "Paid?"
  check = a -> b "check"
}

view page1 {
  include *
  layout fixed
  pin a at 40, 40 size 120, 60
  pin b at 300, 160 size 100, 80
}
```

| Clé                      | Ce qu’elle règle                                                                                       |
| ------------------------ | ------------------------------------------------------------------------------------------------------ |
| `stroke`, `strokeWidth`  | La couleur et l’épaisseur de la ligne                                                                  |
| `dashed`, `dashPattern`  | Avec `dashed true`, les tirets : `"1 3"` pour des pointillés, `"8 3 1 3"` pour un tiret et un point, … |
| `double`                 | Deux lignes                                                                                            |
| `curved`                 | Une ligne courbe                                                                                       |
| `rounded`                | Des coins arrondis. `curved` l’emporte quand les deux sont activés                                     |
| `edgeStyle`              | [Le trajet de la ligne](#le-trajet-de-la-ligne)                                                        |
| `startArrow`, `endArrow` | [Les extrémités](#les-extrémités)                                                                      |
| `startFill`, `endFill`   | `false` vide la forme de l’extrémité                                                                   |
| `labelAt`, `labelOffset` | [La place du libellé](#la-place-du-libellé)                                                            |
| `align`, `verticalAlign` | De quel côté de sa place se trouve le libellé : voir [À côté de sa place](#à-côté-de-sa-place)         |

La façon d’écrire une valeur, et ce que devient une clé inconnue, sont expliquées dans [Clés de style des éléments](element-style-keys.md#comment-sécrit-une-valeur). `fontFamily` s’y trouve aussi.

## Le trajet de la ligne

| `edgeStyle`           | La ligne                                                                                 |
| --------------------- | ---------------------------------------------------------------------------------------- |
| `none`                | Est droite                                                                               |
| `perpendicular`       | Est droite entre des segments de 16 pixels, perpendiculaires au côté de chaque extrémité |
| `orthogonalEdgeStyle` | Suit des angles droits                                                                   |

Les lignes importées gardent les autres styles de draw.io :

| Style de draw.io                                                                                                                                           | Comment il est dessiné ici          |
| ---------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------- |
| `elbowEdgeStyle`, `isometricEdgeStyle`, `entityRelationEdgeStyle`, `segmentEdgeStyle`, `sideToSideEdgeStyle`, `topToBottomEdgeStyle`, `manhattanEdgeStyle` | À angles droits                     |
| `sequenceEdgeStyle`, `loopEdgeStyle`                                                                                                                       | Comme la disposition trace la ligne |

Toute autre valeur provoque un avertissement. Une ligne vers elle-même ou vers une rangée de tableau garde son propre tracé.

Là où le court segment d’une ligne `perpendicular` à un port couperait le propriétaire du port, la partie entre ses segments contourne ce propriétaire. Elle va jusqu’au côté du bloc de l’autre extrémité qu’atteint le détour le plus court, sauf si un `route` fixe cette extrémité ou si le bloc est pivoté.

## Les extrémités

Les extrémités acceptent les noms de draw.io :

| Extrémités                     | Noms                                                                                                                                                       |
| ------------------------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Pointes de flèche et marques   | `classic`, `block`, `open`, `async`, `openAsync`, `doubleBlock`, `diamond`, `oval`, `box`, `circlePlus`, `halfCircle`, `baseDash`, `dash`, `cross`, `none` |
| Extrémités en patte de corbeau | `ERone`, `ERmandOne`, `ERzeroToOne`, `ERmany`, `ERoneToMany`, `ERzeroToMany`                                                                               |

`startFill false` ou `endFill false` vide une forme.

## La place du libellé

### Par un mot

`labelAt` vaut `start`, `middle` ou `end` : l’endroit le long de la ligne où toute disposition, sauf une séquence, place le libellé. `start` et `end` sont au-delà de la pointe de flèche et des textes de l’extrémité. Sans `labelAt`, la disposition trouve au libellé une place libre.

Il est lu dans les blocs de style de la ligne. Dans l’apparence d’un type ou dans un thème, il provoque un avertissement.

### Par des nombres, dans une vue fixe

Une vue `layout fixed` place le libellé d’une ligne comme draw.io :

| Clé                   | Ce qu’elle règle                                                                                                                    |
| --------------------- | ----------------------------------------------------------------------------------------------------------------------------------- |
| `labelAt ALONG, AWAY` | `-1` est le début, `0` le milieu du parcours et `1` la fin. `AWAY` est l’écart à la ligne, en pixels. `ALONG` seul fonctionne aussi |
| `labelOffset DX, DY`  | Un décalage à partir de ce point, ou de la place donnée par un mot                                                                  |
| `align`               | `left` place le libellé à droite de ce point                                                                                        |
| `verticalAlign`       | `bottom` place le libellé au-dessus                                                                                                 |

Les nombres de `labelAt`, comme `labelOffset`, `anchor` et `anchorOffset`, concernent un seul élément ou une seule ligne. Ils ne sont donc lus que dans un bloc qui le nomme, quel que soit le thème. Dans tout autre bloc, ils provoquent un avertissement et ne font rien, et `labelAt` n’y accepte que ses mots.

### À côté de sa place

Tout bloc d’une ligne peut régler son `align` et son `verticalAlign`. L’apparence d’un type de ligne et un thème ne le peuvent pas, et provoquent un avertissement.

Ils placent un libellé à côté de sa place ; sur une ligne qui n’en a pas, ils ne font donc rien. Avec le thème `drawio`, une ligne qui a sa propre apparence a pour place son milieu, comme dans draw.io.

# Formes de base

`shape`, dans un bloc de style, accepte une forme de base :

```
style db { shape cylinder }
style gate { shape rhombus }

model {
  db = container "Orders"
  gate = process "Paid?"
}
```

| Formes                                | Noms                                                                                                                                                                                                                                                                                                                                                         |
| ------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Contours et symboles                  | `rect`, `rounded`, `ellipse`, `circle`, `rhombus`, `triangle`, `hexagon`, `octagon`, `cylinder`, `parallelogram`, `trapezoid`, `document`, `cloud`, `actor`, `person`, `note`, `card`, `step`, `arrow`, `process`, `stadium`, `cube`, `swimlane`, `folder`, `queue`, `interface`, `text`, `image`, `invisible`, `bar`, `frame`, `module`, `lifeline`, `port` |
| Contours d’organigramme               | `delay`, `display`, `stored`, `internal`, `tape`, `drum`, `documents`, `papertape`, `manualinput`, `manual`, `merge`, `extract`, `collate`, `sort`, `offline`, `parallel`, `bracket`, `cardfile`                                                                                                                                                             |
| La limite de boucle d’un organigramme | `looplimit`                                                                                                                                                                                                                                                                                                                                                  |
| Un tableau et ses rangées             | `table`, `row`                                                                                                                                                                                                                                                                                                                                               |
| Dessinées à partir de leurs lignes    | `category`, `arc`                                                                                                                                                                                                                                                                                                                                            |
| Une punaise                           | `pushpin`                                                                                                                                                                                                                                                                                                                                                    |

## Ce que dessinent certaines d’entre elles

| Forme             | Ce qu’elle dessine                                                                                                                             |
| ----------------- | ---------------------------------------------------------------------------------------------------------------------------------------------- |
| `bar`             | Une barre pleine : une bifurcation ou une union dans les diagrammes d’activité                                                                 |
| `pushpin`         | Une punaise à planter sur une fiche ou une carte : une tête de la couleur `fill` sur une aiguille de la couleur `stroke`, avec son nom dessous |
| `table`           | Son nom dans un en-tête, et ses enfants en rangées dessous                                                                                     |
| `row`             | Une rangée d’un `table`                                                                                                                        |
| `category`, `arc` | Le cercle d’un ensemble de catégories et l’arc exclusif de Barker, dessinés à partir des lignes qui y sont par `in`                            |

Une entité ER et ses attributs sont dessinés comme un `table` et ses `row` (voir [Tableaux, rangées, ensembles de catégories et arcs](../libraries/kind-tables.md)). `category` et `arc` sont décrits dans [Ensembles de catégories et arcs exclusifs](category-sets-and-exclusive-arcs.md).

## Contours d’organigramme

De `delay` à `cardfile`, ce sont les contours que dessinent les types de la bibliothèque d’organigrammes. Chacun porte le nom du type qui le dessine : `tape` est la bobine de `fc:tape`, et `papertape` le ruban de `fc:papertape`.

| Forme     | Ce que c’est                                                                               |
| --------- | ------------------------------------------------------------------------------------------ |
| `bracket` | L’exception à cette règle : le crochet que `fc:comment` dessine à côté de son texte        |
| `merge`   | Le triangle de `fc:merge`. Le nœud de fusion d’UML (`uml:merge`) est un losange, `rhombus` |

## Une limite de boucle

`looplimit` est la limite de boucle d’un organigramme, un bloc aux coins supérieurs coupés. Avec des enfants, elle est dessinée autour d’eux comme une boucle :

- La limite de début est au-dessus d’eux, et la limite de fin, aux coins inférieurs coupés, au-dessous.
- Une ligne de flux va de la limite de début à chaque enfant dans lequel n’entre aucune ligne de l’intérieur de la boucle.
- Une ligne de flux va à la limite de fin depuis chaque enfant dont ne sort aucune ligne à l’intérieur de la boucle.

Les lignes qui entrent dans la boucle se terminent à sa limite de début, et celles qui en sortent partent de sa limite de fin, sauf si le `route` de la ligne fait l’une de ces choses :

- Il fixe cette extrémité ailleurs sur la boucle. La ligne est alors dessinée comme n’importe quelle autre.
- Il a des points de pli.
- Il fixe l’autre extrémité là d’où la ligne ne contourne pas les blocs, par exemple sur un bloc pivoté (voir [Tracés](routes.md#où-la-ligne-sort-et-entre)).

Une ligne entre un `fc:loop` et une étape à l’intérieur provoque un avertissement, car ce flux est déjà dessiné.

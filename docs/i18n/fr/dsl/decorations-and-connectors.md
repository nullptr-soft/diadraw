# Notes et décorations

Les notes, le texte libre, les cadres, les légendes et les flèches entre eux appartiennent à une seule vue, pas au modèle : ils annotent un diagramme sans y ajouter d’éléments, et les autres vues du même modèle restent donc nettes.

```
view checkout of shop {
  include *
  layout direction right
  text "Checkout, container level" { fontSize 18 bold true }
  note consistency "Orders are eventually consistent" below db
  note "Owned by team Web" left of web
  box pci "PCI scope" around api db
  note "Check the cache TTL"
  note "Draft" at 40, -80 size 160, 60
  note "Two people review each change" right of web size 120, 90
  note legacy "Legacy: remove in Q3" below db {
    fill "#fee2e2"
    stroke "#dc2626"
  }
  legend below db
  consistency -> api
}
```

| Entrée                                              | Ce que c’est                                                                                         |
| --------------------------------------------------- | ---------------------------------------------------------------------------------------------------- |
| `note [name] "text" [anchor] [size] [{ look }]`     | une note ; attachée à un élément, elle reçoit une ligne en tirets                                    |
| `text [name] "text" [anchor] [size] [{ look }]`     | du texte libre, un titre ou un commentaire                                                           |
| `box [name] ["label"] around a b … [{ look }]`      | un cadre arrondi, en tirets, autour des blocs des éléments, avec le libellé en haut à gauche         |
| `box [name] ["label"] at X, Y size W, H [{ look }]` | un cadre à des coordonnées fixes                                                                     |
| `legend [name] [anchor] [size] [{ look }]`          | une légende de ce que dessine la vue ([ci-dessous](#légende))                                        |
| `[name =] end -> end [{ look }]`                    | une ligne d’une décoration vers un élément ou une autre décoration ([Flèches](decoration-arrows.md)) |

## Où se place une décoration

Une ancre est `below`, `above`, `left of` ou `right of` un élément de la vue, ou bien `at X, Y`. Sans ancre, les textes s’empilent au-dessus du diagramme, et les notes et les légendes dans une colonne à sa droite.

Les décorations sont placées après la disposition, elles ne déplacent donc jamais d’élément. Celle qui couvrirait un bloc, le libellé d’une relation ou une autre note s’écarte davantage de son élément.

## Quelle est sa taille

Une taille s’écrit `size W, H`, après l’ancre ou sans ancre. `note "Hi" right of api size 200, 80` reste à côté de son élément, à cette taille. Les deux nombres sont supérieurs à 0.

| Sans taille indiquée           | Quelle est sa taille                                              |
| ------------------------------ | ----------------------------------------------------------------- |
| Une note                       | Celle dont son texte a besoin, avec un retour à la ligne à 200 px |
| Un texte                       | Celle de son texte                                                |
| Une légende                    | Celle de ses rangées                                              |
| Un cadre `around` des éléments | Celle dont ils ont besoin : il ne prend pas de taille à lui       |

Un cadre `at X, Y` a toujours une taille.

## Noms

Le nom est facultatif et doit être unique dans la vue. Il permet aux modifications et aux programmes qui utilisent DiaDraw de désigner la décoration :

| Dans le SVG                 | Contenu                                                                                      |
| --------------------------- | -------------------------------------------------------------------------------------------- |
| `data-name`                 | le nom de la décoration                                                                      |
| `data-decoration="<index>"` | l’index de la décoration ; chacune en a un                                                   |
| `class`                     | `dd-decoration` et l’une des classes `dd-note`, `dd-text`, `dd-box`, `dd-legend`, `dd-arrow` |

Un nom de décoration qui est aussi l’identifiant d’un élément provoque un avertissement. `note customer "VIP"` est une note libre nommée `customer`, et l’avertissement montre `note "VIP" below customer`, qui l’attache.

### Des mots qui sont aussi des noms

`note`, `text`, `box`, `legend` et `around` sont des mots-clés contextuels : des éléments peuvent toujours s’appeler `text`, `box`, `legend` et `around`. Un élément ne peut pas s’appeler `note`, qui est aussi la base des types dessinés comme une note.

Dans une liste de noms, chacun d’eux est un nom (`include api legend db`), car une liste se termine avec sa ligne et une décoration commence la sienne.

Dans un scénario, `note "…" over …` et `note "…" left of …` sont des étapes, pas des décorations.

## L’apparence

L’apparence est un bloc d’entrées `key value`, comme en prend un bloc de style, sur la ligne de la décoration ou à raison d’une par ligne. Elle accepte `fill`, `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded`, `opacity`, `fontColor`, `fontSize`, `bold`, `italic`, `align` et `verticalAlign`.

- Les cadres sont en tirets, sauf avec `dashed false`.
- Toute autre clé provoque un avertissement et est laissée de côté, car une décoration ne la dessine pas.
- Un `fontStyle` qui contient le gras ou l’italique provoque un avertissement, car une décoration les écrit `bold true` et `italic true`.
- Le gras et l’italique d’un `fontStyle` sont lus comme ces clés, et ses autres bits restent dans `fontStyle`.
- DiaDraw écrit l’apparence sur la ligne de la décoration tant que cette ligne tient dans 100 colonnes, et une apparence plus longue à raison d’une clé par ligne.
- Une décoration sans apparence à elle reste sur une seule ligne.

### L’apparence de toutes les notes

L’apparence de toutes les notes à la fois vient du thème, de sa règle `style note`. Le bloc `style note` du document donne un style aux éléments des types que le document construit sur note (`kind remark = note { }`), pas à ces notes-ci, et avertit quand il n’y en a aucun.

### Une apparence écrite comme une chaîne

`style "…"` sur une décoration est une erreur :

| Écrit                                                                                | L’erreur                           |
| ------------------------------------------------------------------------------------ | ---------------------------------- |
| `text "Title" style "fontSize=18;fontStyle=1"`                                       | montre `{ fontSize 18 bold true }` |
| Une chaîne et un bloc                                                                | demande de supprimer la chaîne     |
| Une chaîne sans aucune des clés que dessine une décoration (`style "shape=hexagon"`) | demande de la supprimer            |

Le bloc que montre l’erreur ne contient que les clés que dessine une décoration, un `shape=…` de la chaîne n’y est donc pas repris.

## Sur le canevas

Une décoration se sélectionne d’un clic, comme un élément, et Suppr supprime sa ligne. Un cadre se sélectionne d’un clic à l’intérieur, là où il n’y a rien de plus petit.

| Geste                                                                                                     | Rôle                                                                                                                     |
| --------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------ |
| Faire glisser une note, un texte, une légende ou un cadre placé `at X, Y`                                 | Épingle la décoration là où elle est déposée : son ancre devient `at X, Y`, son coin supérieur gauche en nombres entiers |
| Déposer une note, un texte ou une légende sur un élément                                                  | L’y attache au lieu de l’épingler : son ancre devient le côté de l’élément vers lequel se trouve le pointeur             |
| Faire glisser un coin d’une note, d’un texte ou d’une légende sélectionnés, ou d’un cadre placé `at X, Y` | Écrit son `size W, H` en nombres entiers après son ancre                                                                 |
| Double-cliquer sur un coin                                                                                | Retire cette taille, sauf celle d’un cadre                                                                               |

- Une décoration que vous faites glisser ailleurs garde sa taille et son apparence.
- Une note épinglée à un point n’est plus attachée : elle n’a pas de ligne en tirets, et reste quand l’élément est supprimé.
- Sur un port, le côté retenu est le bord où se trouve le port, et sur une rangée d’un tableau, sa gauche ou sa droite.
- Sur un élément qui en contient d’autres, seul un dépôt sur sa bordure attache la décoration. Avec ⌘ (Ctrl sous Linux et Windows) maintenu au moment du dépôt, elle est toujours épinglée.
- Un cadre `around` des éléments les suit et ne se fait pas glisser, pas plus qu’une flèche.
- Faire glisser un coin garde l’ancre ; seule une décoration placée `at X, Y` reçoit son nouveau coin supérieur gauche.
- Supprimer un élément supprime les décorations qui y sont attachées ou qui l’encadrent, et les flèches qui se terminent à lui ou à l’une d’elles.

## Légende

Une légende explique la vue et se compose de ce que la vue dessine, elle n’est donc jamais périmée. Elle n’a pas de texte à elle : sous le titre « Legend », elle énumère des rangées, chacune avec un échantillon dessiné comme le dessine la vue.

```
view containers of shop {
  include **
  legend key below db { fontSize 12 }
}
```

Un échantillon suit le thème de la vue et les règles de style du document, mais sans la ligne du type C4, que dit le libellé à côté.

### Ce qu’elle énumère

| Une rangée pour                                                                                           | Libellé                                                                                                                        |
| --------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------ |
| Chaque type d’élément que la vue dessine comme un bloc                                                    | Son libellé dans la bibliothèque (`User task`), le type C4 pour un type C4 intégré (`Software System`), ou son nom (`Process`) |
| Chaque étiquette à laquelle une règle de style donne une apparence à elle                                 | Le type qui la porte, et l’étiquette : `Software System (external)`                                                            |
| Chaque type de ligne                                                                                      | `Inherits`, `Aggregates`                                                                                                       |
| Chaque étiquette de ligne qui a une apparence                                                             | `Relationship (async)`                                                                                                         |
| Une ligne simple, quand la vue en dessine une et que la légende énumère un type ou une étiquette de ligne | `Relationship`, à côté d’eux                                                                                                   |

- Un élément dessiné comme la frontière autour de ses enfants n’est pas un bloc.
- Un élément dont une étiquette a une apparence est énuméré là, et non sous son type simple.
- Une étiquette qu’aucune règle ne dessine autrement n’est pas énumérée.
- Dans chacun de ces groupes, les rangées suivent l’ordre dans lequel les éléments et les lignes de la vue sont écrits.
- Dans une vue de scénario, elle énumère les types des participants. Les messages n’y figurent pas encore.

### Instances

Un `c4:instance` est énuméré comme ce dont il est une instance : `Container`, ou `Container (hot)` quand lui ou cet élément a une étiquette avec une apparence.

Les règles de style de son propre type, ou un type déclaré à partir de lui, peuvent donner à une instance une apparence ou une forme à elle. Elle a alors sa propre rangée :

| L’instance                                              | Libellé                                                                           |
| ------------------------------------------------------- | --------------------------------------------------------------------------------- |
| N’a pas d’étiquette avec une apparence                  | `Container instance`, ou `Container replica` pour un `kind replica = c4:instance` |
| A une telle étiquette                                   | `Container instance (hot)`                                                        |
| Est une instance d’un élément qui a une telle étiquette | `Container (hot) instance`                                                        |
| Les deux                                                | `Container (hot) instance (hot)`                                                  |

### Son apparence, sa place et son nom

Son apparence accepte `fill` (l’arrière-plan du thème, sauf indication contraire), `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded` et `opacity` pour son cadre, et `fontColor`, `fontSize` et `italic` pour son texte.

- Toute autre clé provoque un avertissement, et seul l’italique d’un `fontStyle` est lu.
- Ses rangées grandissent avec `fontSize`. Un `size` plus petit que ses rangées ne les coupe pas : elles dépassent du cadre.
- Une légende placée près d’un élément n’a pas de ligne en tirets vers lui, et disparaît avec lui quand il est supprimé, comme une note.
- Un nom qui est aussi l’identifiant d’un élément provoque un avertissement, qui montre `legend below <element>`.

Un mot qui commence une ancre (`below`, `above`, `left`, `right`, `at`), une taille (`size`) ou une chaîne d’apparence (`style "…"`) n’est jamais le nom d’une légende. `legend left` est donc une ancre à laquelle il manque son `of` et son élément.

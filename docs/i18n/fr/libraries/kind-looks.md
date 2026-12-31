# Comment un type est dessiné

Les clés d’un type donnent à ses éléments leur apparence. Chaque section dit ce qu’un document peut mettre par-dessus.

| Clés                          | Ce qu’elles donnent                                            |
| ----------------------------- | -------------------------------------------------------------- |
| `shape`, `base`               | Un dessin de la bibliothèque, ou une forme de base             |
| `fill`, `stroke`, `fontColor` | Les couleurs du type                                           |
| `style`                       | Les clés de style d’élément avec lesquelles le type se dessine |
| `width`, `height`             | La taille de ses éléments                                      |
| `factStyles`                  | Les clés de style qu’ajoute un fait                            |
| `drawing`                     | Une notation composée des parties de la bibliothèque           |

## Forme et contour

| Clé     | Dessine les éléments du type avec                                                  |
| ------- | ---------------------------------------------------------------------------------- |
| `shape` | Un dessin de la bibliothèque, avec la taille et le libellé d’une référence `shape` |
| `base`  | Une forme de base du moteur de rendu, comme `hexagon` ou `cylinder`                |

Avec les deux, `base` est le contour : la disposition y coupe les lignes, et les exportations le dessinent.

Le `shape` d’un bloc de style l’emporte. Une forme de base y remplace le dessin et le contour.

Un dessin de bibliothèque remplace seulement le dessin : le contour reste celui du type. Une [forme qui est un type](kinds.md#formes-qui-sont-des-types-et-types-renommés) apporte le contour de ce type.

Un type sans aucun des deux se dessine comme le type sur lequel il est construit : voyez [Un type construit sur un autre](kinds.md#un-type-construit-sur-un-autre).

## Les couleurs

`fill`, `stroke` et `fontColor` sont les couleurs propres du type, comme celles d’un type déclaré. Trois choses colorent un élément, et chacune se dessine par-dessus la précédente :

1. Les règles du thème : sa règle pour le type, et aussi sa règle pour `tag "external"`.
2. Les couleurs du type.
3. Les blocs de style du document.

## Clés de style

`style` contient les clés de style d’élément avec lesquelles le type se dessine, sous les blocs de style du document.

| Le type                         | Son `style`     | Ce qu’il donne         |
| ------------------------------- | --------------- | ---------------------- |
| L’interface d’`uml`             | `fontStyle 0`   | Un nom simple          |
| Le nœud final d’`uml`           | `strokeWidth 4` | Son anneau             |
| Le pool et le couloir de `bpmn` | `horizontal 0`  | Le nom le long du côté |

Le moteur de rendu et les exportations dessinent le reste de la notation d’UML et de BPMN d’après le nom du type dans sa bibliothèque : les nœuds d’activité pleins, les types BPMN. Ils dessinent de même le zigzag du lien de la bibliothèque flowchart. Peu importe donc l’alias qu’un document donne à la bibliothèque.

## Taille

`width` et `height`, donnés ensemble, sont la taille à laquelle ses éléments se dessinent quand une vue n’en règle aucune : `size a 40, 40` l’emporte. La sucette de la bibliothèque `uml` mesure 24 × 24.

La taille dit aussi comment se dessine un type construit sur `port` (`"kind": "port"`) :

| Le type de port                                  | Ses éléments                                               |
| ------------------------------------------------ | ---------------------------------------------------------- |
| A une taille                                     | Un symbole sur le bord du propriétaire, avec le nom à côté |
| N’a pas de taille, et une autre forme que `port` | La forme contient le nom                                   |

Les broches de la bibliothèque `uml` se dessinent de la première façon.

## Apparences qu’ajoute un fait

`factStyles` donne les clés de style d’élément qu’un fait ajoute à l’apparence du type. Elles s’appliquent quand un élément indique le fait et que celui-ci n’est pas `false`, sous les blocs de style. `"factStyles": { "key": { "fontStyle": "4" } }` souligne le nom d’un attribut clé.

## Un dessin en parties

`drawing` compose la notation du type à partir des `parts` de la bibliothèque, d’après les faits qu’indiquent ses éléments.

| Clé de `drawing`  | Ce qu’elle dit                                                                                             |
| ----------------- | ---------------------------------------------------------------------------------------------------------- |
| `width`, `height` | Le cadre dans lequel les parties sont dessinées                                                            |
| `labelPosition`   | `inside` met le nom à l’intérieur. Sans lui, le nom va en dessous                                          |
| `row`             | `x`, `y` et `step` : où sont centrées les marques le long d’un bord, et à quelle distance l’une de l’autre |
| `layers`          | Les parties à dessiner, dans l’ordre                                                                       |

### Une couche

| Clé d’une couche | Ce qu’elle dit                                                                                      |
| ---------------- | --------------------------------------------------------------------------------------------------- |
| `part`           | La partie à dessiner. Avec `{fact}` dans le nom, la partie pour la valeur du fait                   |
| `if`             | Dessine la couche seulement pour ces valeurs : `{"interrupting": "false"}`, une valeur ou une liste |
| `unlessStyle`    | Ne la dessine pas quand le style de l’élément a cette valeur : `{"gatewayMarker": "0"}`             |
| `row: true`      | Place la couche dans la série de marques                                                            |

Avec `trigger timer`, `marker_{trigger}` est la partie `marker_timer`. Une valeur sans partie à elle ne dessine rien. Le nom d’une partie donne sa valeur jusqu’au `_` suivant ; `marker_timer_filled` ne correspond donc pas à `marker_{trigger}`.

Dans `unlessStyle`, une clé qui s’active ou se désactive prend `"1"` ou `"0"`, comme dans le `style` d’un type.

`lib build` vérifie que les faits que nomme une couche sont ceux du type, ou d’un type sur lequel il est construit.

### Un élément avec des enfants

Un élément du type qui a des enfants se dessine comme une frontière autour d’eux. Le dessin va dans le coin supérieur gauche de la frontière, en 24 × 24, suivi du nom : c’est le cas du drapeau d’une `aws:region` et de l’icône d’un `gcp:gke`. Un tel cadre a des coins carrés, sauf si son style dit `rounded`.

L’élément n’est pas dessiné ainsi dans l’un de ces cas :

- Le `labelPosition` du dessin est `inside`.
- Un bloc de style donne un `shape` à l’élément.
- L’élément a des lignes de compartiment.

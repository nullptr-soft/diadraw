# Sémantique

Ce que signifie chaque instruction, et les règles valables partout où s’écrit une clause.

| Sujet                                                          | Voir                                                                |
| -------------------------------------------------------------- | ------------------------------------------------------------------- |
| Les types intégrés, et ce que peut être le nom d’un type       | [Types d’éléments](element-kinds.md)                                |
| Les types de C4, UML, BPMN et des autres bibliothèques         | [Types des bibliothèques intégrées](built-in-library-kinds.md)      |
| Comment ces types sont dessinés                                | [Ce que dessinent les bibliothèques intégrées](library-drawings.md) |
| Comment un élément qui a des enfants est dessiné, et sa taille | [Frontières](boundaries.md)                                         |
| Ce que `rotate` fait pivoter                                   | [Éléments pivotés](turned-elements.md)                              |
| D’où se compte un point à l’intérieur d’un conteneur           | [Les épingles dans un conteneur](pins-inside-a-container.md)        |

## Ce que signifie chaque instruction

### Le modèle et ses éléments

| Vous écrivez                            | Signification                                                                                                      |
| --------------------------------------- | ------------------------------------------------------------------------------------------------------------------ |
| `model "Shop" description "…"`          | Comment s’appelle le modèle, et de quoi il parle                                                                   |
| `web = container "Web app"` dans `shop` | Un élément dont l’identifiant est `shop.web`, le type `container` et le libellé `Web app`, à l’intérieur de `shop` |
| Pas de libellé                          | Le libellé est le nom de l’élément, `web`                                                                          |
| `description`                           | Un texte plus long sur l’élément. Sur une relation, il est ignoré, avec un avertissement                           |
| `classifier`, `tag`                     | Ses classificateurs et ses étiquettes, dans l’ordre où ils sont écrits                                             |
| `prop "k" "v"`                          | Une propriété de l’élément ou de la relation                                                                       |
| `group "Build" { … }`                   | Un groupe des éléments qui sont à l’intérieur                                                                      |
| `attribute "x"` sous un élément         | Une ligne du compartiment `attribute` de l’élément                                                                 |

Le nom d’un type n’est pas un identifiant : aucun élément, aucune ligne ni aucun scénario ne peut donc porter le nom d’un type. Voir [Le nom d’un type n’est pas un identifiant](element-kinds.md#le-nom-dun-type-nest-pas-un-identifiant).

### Relations et scénarios

| Vous écrivez                      | Signification                                                                                                       |
| --------------------------------- | ------------------------------------------------------------------------------------------------------------------- |
| `a -> b "label"`                  | Une relation dont l’identifiant est `a->b` (`a->b#2`, `#3`, … pour les répétitions)                                 |
| `pay = a -> b`                    | Une relation dont l’identifiant est `pay`                                                                           |
| `a.http -> b`                     | Avec `http = port` dans `a` : la ligne se termine à ce port, sur le bord de `a` (voir [Ports](ports-and-groups.md)) |
| `login = scenario "Log in" { … }` | Un scénario dont l’identifiant est `login`. Dans l’élément `shop`, l’identifiant est `shop.login`                   |

### Vues

| Vous écrivez                | Signification                                                                                                                                |
| --------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------- |
| `view v of shop`            | Une vue des enfants de `shop`                                                                                                                |
| `view v of login`           | Une vue du scénario `login`, dessinée comme un diagramme de séquence, ou sur les blocs                                                       |
| `include *`                 | Tous les éléments de la portée. Sans `include`, c’est pareil, ou bien, dans la vue d’un scénario, tous les participants                      |
| `include **`                | Dans `view … of x` : `*`, `x` comme contour, et les éléments reliés par une ligne à `x` ou à ce qu’il contient, dans un sens ou dans l’autre |
| `include container tag "x"` | Les éléments de la portée qui sont de ce type et portent cette étiquette                                                                     |
| `notation er:chen`          | La notation dans laquelle la vue est dessinée                                                                                                |

### La disposition et les indications

| Vous écrivez                                   | Signification                                                                                                                                                                                        |
| ---------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `layout …`                                     | L’algorithme, la direction et l’espacement de la vue : voir [La disposition](#la-disposition)                                                                                                        |
| `layout of api direction right`                | Les enfants de `api`, et les leurs, vont vers la droite (vues en couches)                                                                                                                            |
| `pin a below b`                                | `a` est sous `b`                                                                                                                                                                                     |
| `pin a b first`, `pin c last`                  | Dans la première (ou la dernière) couche de leur conteneur ou de leur rangée d’une grille de couloirs (vues en couches)                                                                              |
| `pin a at 10, 20 size 120, 60`                 | Une position, et une taille si vous le voulez. Dans un conteneur, elle se compte [à partir de son coin](pins-inside-a-container.md)                                                                  |
| `route a -> b via 1, 2 from … to …`            | Les plis de la ligne, et l’endroit où elle sort et entre : un point de chaque bloc, de 0 à 1 en largeur et de 0 à 1 vers le bas                                                                      |
| `size a 200, 80`                               | La taille de l’élément dans cette vue, conservée par toutes les dispositions. Pour un conteneur, [la plus petite qu’il occupe](boundaries.md#la-taille-dun-conteneur)                                |
| `rotate a 30`                                  | Pivoté de 30° dans le sens horaire autour de son centre, [avec tout ce qui y est dessiné](turned-elements.md)                                                                                        |
| `connector "A" a -> b`                         | La ligne dessinée comme une paire de connecteurs, ou avec un renvoi vers une autre page à une extrémité                                                                                              |
| `align a b`                                    | Sur une même ligne en travers du flux : une seule couche dans une vue en couches, quel que soit le sens du flux                                                                                      |
| `align a b horizontally`                       | En rangée (ou, avec `vertically`, en colonne)                                                                                                                                                        |
| `align tag "db"`, `pin database tag "db" last` | Un `align` ou un `pin` des éléments qui portent cette étiquette, ou qui sont de ce type et la portent : voir [Indications qui choisissent par étiquette](#indications-qui-choisissent-par-étiquette) |
| `order a b c`                                  | L’ordre des éléments. Dans une séquence, l’ordre des lignes de vie                                                                                                                                   |

#### Indications qui choisissent par étiquette

`align` et `pin … first` ou `last` acceptent parmi leurs noms `tag "db"`, ou un type et une étiquette (`database tag "db"`). Cela choisit les éléments portant cette étiquette que dessine la vue, à n’importe quelle profondeur, dans l’ordre de leur déclaration :

- Un élément dessiné plus tard avec l’étiquette rejoint la ligne sans modification.
- Un port ou le contour d’un voisin n’est pas choisi.
- Dans un `align`, rien de ce qui est à l’intérieur ou autour d’un autre élément de la ligne n’est choisi, car les deux ne peuvent pas être sur une même ligne.
- Un nom placé juste avant `tag` se lit comme son type ; une étiquette seule se place donc avant les noms : `pin tag "db" cache last`.
- Ici, un type demande une étiquette : `align database` est une erreur. `include database` choisit toutes les bases de données, mais une ligne qui place des blocs dit lesquels.
- Un sélecteur qui n’ajoute rien à sa ligne donne un avertissement, tout comme un `align` auquel il ne reste qu’un élément.
- Les étiquettes des lignes d’une vue choisissent au plus 100 000 éléments en tout. Un élément compte une fois pour chaque ligne qui le choisit, et une ligne au-delà de la limite ne place rien, avec un avertissement.

Faire glisser un élément choisi par un sélecteur écrit à la place de celui-ci les noms des autres, si bien que la ligne dit ce qui est dessiné.

### Thèmes, types et styles

| Vous écrivez                         | Signification                                                    |
| ------------------------------------ | ---------------------------------------------------------------- |
| `theme dark`                         | Le thème du document, ou celui de la vue à l’intérieur d’une vue |
| `theme brand extends dark { … }`     | Votre propre thème, construit sur `dark`                         |
| `kind phase = process { … }`         | Votre propre type, construit sur `process`                       |
| `style container { fill "#438dd5" }` | Une apparence pour tous les éléments du type `container`         |

### Décorations

| Vous écrivez                       | Signification                                                             |
| ---------------------------------- | ------------------------------------------------------------------------- |
| `note n "x" right of a`            | Une note nommée `n`, à droite de `a`                                      |
| `note "x" right of a size 200, 80` | La même avec une taille. Sans `size`, elle est aussi grande que son texte |
| `box "x" around a b`               | Un cadre autour de `a` et `b`                                             |
| `legend below a`                   | Une légende sous `a`                                                      |
| `memo -> a`                        | Une flèche de la note `memo` vers `a`                                     |

Ce qu’un programme trouve sous chacune de ces instructions est dans [Le code de DiaDraw](../guide/code.md#les-noms-dans-le-modèle).

## La disposition

L’algorithme de disposition est l’un de `layered` (par défaut), `tree`, `grid`, `radial`, `force`, `fixed` et `sequence` (le [guide de l’éditeur](../guide/layouts.md) dit ce que fait chacun). Tout autre nom est conservé, mais c’est l’algorithme en couches qui s’exécute, avec un avertissement sur la ligne `layout`.

Chaque partie de `layout` est facultative, pourvu qu’il y en ait une :

| Partie       | Sans elle                                                        |
| ------------ | ---------------------------------------------------------------- |
| L’algorithme | `sequence` dans la vue d’un scénario, `layered` dans toute autre |
| `direction`  | `down`                                                           |
| `spacing`    | L’algorithme choisit l’espace                                    |

`diadraw format`, le canevas et les importations omettent les valeurs par défaut, et une vue qui n’a que des valeurs par défaut n’a pas de ligne `layout`. Écrire une valeur par défaut revient au même.

`sequence` ne prend ni direction ni espacement. L’un ou l’autre, sauf `direction down`, y donne un avertissement.

## Une clause écrite deux fois

Une clause qui contient une seule valeur, écrite deux fois, reçoit un avertissement à la seconde, et la dernière valeur valide l’emporte. La règle est partout la même :

| Où                                                                            | Les clauses qui contiennent une seule valeur                                                            |
| ----------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------- |
| Un élément                                                                    | `description` et `on`                                                                                   |
| Un élément ou une ligne                                                       | `in`, et `prop` d’une même clé                                                                          |
| Une extrémité de ligne                                                        | Chaque fait que dit l’extrémité                                                                         |
| Un fait d’un type de bibliothèque                                             | Un fait auquel son type donne une seule valeur : tous sauf `elements`                                   |
| Un bloc `style`, le corps d’un type, un thème et l’apparence d’une décoration | Une clé définie deux fois                                                                               |
| Le modèle                                                                     | Son titre et sa `description`, dans un seul en-tête `model` ou dans plusieurs blocs `model`             |
| Le document                                                                   | Son `theme`                                                                                             |
| Une vue                                                                       | `layout`, `theme`, `notation` et `autonumber`, ainsi que `direction` ou `spacing` dans un même `layout` |
| Une vue, pour un même élément                                                 | Un `pin … at`, `size`, `rotate`, `layout of`, ou `pin … first` ou `last`                                |
| Une vue, pour une même ligne                                                  | Un `route` ou `connector`                                                                               |

Une seconde clause `source` ou `target` donne aussi un avertissement, et ajoute ses faits à ceux de l’extrémité.

Un `size` et un `pin … at … size` pour un même élément fixent tous deux sa taille, ce qui donne aussi un avertissement. Là, c’est la disposition qui décide, pas l’ordre : une disposition `fixed` dessine la taille de l’épingle, les autres celle de `size`.

### Une valeur que la clause n’accepte pas

Une valeur que sa clause n’accepte pas, et qui a son propre message, ne remplace pas une valeur valide écrite avant elle :

- Après `trigger timer` et `trigger timr`, un mot absent de la liste du type, l’événement est un minuteur.
- Après `layout tree` et `layout treee`, la vue est disposée en arbre.

Il en va de même pour :

- Un `theme` inconnu, et un thème ou une notation que la bibliothèque n’a pas.
- Une `notation` dont aucun `import` ne déclare l’alias.
- Une valeur de style que sa clé n’accepte pas : `fontSize big`.
- Un `on` ou un `in` qui ne désigne aucun élément qu’il puisse accepter.
- La valeur d’un fait écrite entre guillemets là où le type attend un mot, ou l’inverse.

L’avertissement à la seconde clause dit alors d’en supprimer une. Quand aucune valeur n’est valide, la dernière est conservée, comme elle le serait seule.

### Les clauses qui ajoutent

Les clauses qui ajoutent, au lieu de définir, se répètent librement :

- `tag`, `classifier`, `qualifier` et un fait `elements`
- les lignes d’un compartiment
- `include` et `exclude`
- les indications qui placent par rapport à d’autres éléments : `pin … below`, `align` et `order`

Un `pin … first` ou `last` nomme un élément une seule fois. Si une ligne suivante l’épingle de nouveau en premier ou en dernier, elle reçoit un avertissement, et c’est elle qui l’emporte.

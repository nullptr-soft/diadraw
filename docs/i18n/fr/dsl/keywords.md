# Mots-clés

Chaque mot auquel le DSL donne un sens, ce qu’il fait et le chapitre qui l’explique. Le reste d’un document, ce sont des noms : les identifiants que vous choisissez, et les noms que définissent le DSL et ses bibliothèques, comme les types (`container`, `port`, `uml:class`), les algorithmes de disposition, les clés de style et leurs valeurs, et les thèmes. S’y ajoutent les chaînes entre guillemets et les nombres.

Les mots-clés dépendent du contexte : un mot est un mot-clé là où la grammaire en attend un, et un nom ordinaire ailleurs. `layout = container "Layout"` est donc correct (voir [Mots-clés contextuels](syntax.md#mots-clés-contextuels)).

Dans une liste de noms, chaque mot est un nom, sauf le mot qui termine la liste, et sauf `tag` là où la liste choisit des éléments (`include`, `exclude`, `align`, et `pin … first` ou `last`) : voir [Ce qui finit avec sa ligne](line-ends.md).

## Instructions du niveau supérieur

Chacun de ces mots commence une instruction au niveau supérieur, sauf si sa ligne du tableau dit où il se place.

| Mot-clé       | Rôle                                                                                                                                                                                                                     |
| ------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `import`      | apporte [une bibliothèque](library-element-kinds.md) (`import "uml"`) ou [un autre fichier `.draw`](models-in-several-files.md) (`import "people.draw"`)                                                                 |
| `as`          | dans `import` : l’[alias avec lequel s’écrivent les types d’une bibliothèque](library-element-kinds.md) (`import "flowchart" as fc`, puis `fc:decision`)                                                                 |
| `model`       | le bloc qui déclare les éléments, les lignes, les groupes et les scénarios ; peut avoir un titre et une `description` ([Sémantique](semantics.md))                                                                       |
| `view`        | [une image du modèle](views-and-scenarios.md#vues-et-sélecteurs) : ce qu’elle inclut, sa disposition et ses indications                                                                                                  |
| `style`       | [un bloc de clés d’apparence](styles-and-themes.md) pour les éléments ou les lignes que choisit son sélecteur ; aussi dans le bloc d’un thème                                                                            |
| `theme`       | choisit un thème (`theme dark`), au niveau supérieur ou dans une vue, ou déclare avec un bloc [votre propre thème](your-own-themes.md)                                                                                   |
| `extends`     | dans une déclaration `theme` : [le thème dont part un thème déclaré](your-own-themes.md#ce-quil-étend) (`theme brand extends dark { … }`)                                                                                |
| `kind`        | déclare [votre propre type d’élément](your-own-kinds.md), avec ou sans base (`kind phase = process { … }`)                                                                                                               |
| `compartment` | dans un bloc `kind` : déclare [un compartiment](compartments-and-ends.md#les-compartiments-de-vos-propres-types) que dessinent les éléments du type, avec un titre et des options ; son nom devient le mot de ses lignes |

## Dans le modèle

Chacun de ces mots est une clause après une déclaration, sauf si sa ligne du tableau dit où il se place.

| Mot-clé       | Rôle                                                                                                                                                                                 |
| ------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `classifier`  | [une courte ligne à côté du libellé](README.md#classificateurs) : ce qu’est l’élément ou avec quoi il est construit ; répétable                                                      |
| `tag`         | une étiquette libre que choisissent les [règles de style](styles-and-themes.md) et les [sélecteurs](views-and-scenarios.md#vues-et-sélecteurs) ; répétable ; aussi dans un sélecteur |
| `description` | un texte plus long sur l’élément ou le modèle ; aussi après `model`. La `description` d’une ligne est ignorée, avec un avertissement ([Sémantique](semantics.md))                    |
| `prop`        | [une propriété](libraries-and-facts.md), nom et valeur entre guillemets (`prop "owner" "team-a"`) ; répétable                                                                        |
| `group`       | dans le modèle : [un groupe nommé d’éléments](containers.md#parent-enfant-et-appartenance) (`group "Build" { … }`) ; dans un scénario, [un simple cadre](scenarios.md#cadres)        |
| `in`          | [les groupes auxquels appartient un élément ou une ligne](belonging-to-groups.md), en plus de son parent (`in build test`)                                                           |
| `on`          | [l’élément ou la ligne auxquels celui-ci est attaché](attached-elements.md#on) (un événement de bordure sur sa tâche)                                                                |
| `scenario`    | après `name =` : déclare [un scénario](scenarios.md), les étapes que dessine une vue de séquence (`login = scenario "Log in" { … }`)                                                 |

Les [lignes de compartiment](compartments-and-ends.md) d’un élément s’écrivent avec le nom du compartiment (`attribute`, `method`, `slot`, …), et les [faits](kind-facts.md) d’un type de bibliothèque avec le nom du fait. Ce sont des mots du type, pas du DSL.

[`port`](ports-and-groups.md) est un type (`http = port` à l’intérieur de son propriétaire), pas un mot-clé, et `north`, `south`, `east` et `west` sont des valeurs de la clé de style `side`.

### Mots-clés des extrémités de ligne

Ils suivent `source` ou `target`, sur la même ligne de texte que ce mot : celle de la déclaration de la ligne, ou une ligne de texte en dessous. [Les extrémités d’une relation](relationship-ends.md) les explique tous.

| Mot-clé        | Ce qu’il dit de cette extrémité                                                   |
| -------------- | --------------------------------------------------------------------------------- |
| `source`       | commence les faits sur la première extrémité de la ligne, et son nom de rôle      |
| `target`       | de même pour la seconde extrémité                                                 |
| `multiplicity` | combien, entre guillemets (`multiplicity "0..*"`)                                 |
| `navigable`    | l’autre extrémité atteint celle-ci (une pointe de flèche ouverte)                 |
| `not`          | avant `navigable` : elle ne l’atteint pas (une croix)                             |
| `composite`    | cette extrémité est le tout et possède les parties (un losange plein)             |
| `shared`       | cette extrémité contient l’autre, qui existe par elle-même (un losange vide)      |
| `owned`        | l’extrémité appartient à l’élément situé à l’autre extrémité (un point)           |
| `qualifier`    | une clé, entre guillemets, qui choisit l’élément de l’autre extrémité ; répétable |

`relationship` désigne toutes les lignes dans un sélecteur de style (`style relationship { … }`), et les [types de ligne](relationship-kinds.md) d’une bibliothèque s’écrivent entre `-[` et `]->` (`a -[uml:realizes]-> b`).

## Instructions de vue

Chacun de ces mots commence une instruction dans le bloc d’une vue, sauf si sa ligne du tableau dit ce qu’il suit. La [Sémantique](semantics.md) explique la disposition et les indications, c’est-à-dire les lignes de `layout` à `order`.

| Mot-clé      | Rôle                                                                                                                                                                                                                  |
| ------------ | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `of`         | après `view` : [l’élément ou le scénario auquel la vue est limitée](views-and-scenarios.md#vues-et-sélecteurs) ; dans `layout of`, `left of`, `right of`                                                              |
| `include`    | [les éléments à dessiner](views-and-scenarios.md#vues-et-sélecteurs) : des noms, `*`, `**`, ou un type et `tag`                                                                                                       |
| `exclude`    | [les éléments à laisser de côté](views-and-scenarios.md#ce-que-supprime-exclude), choisis de la même façon                                                                                                            |
| `layout`     | l’algorithme : `layered` (par défaut), `tree`, `grid`, `radial`, `force`, `fixed` ou `sequence`                                                                                                                       |
| `direction`  | après `layout` ou `layout of` : dans quel sens va la disposition, `right`, `left`, `down` ou `up`                                                                                                                     |
| `spacing`    | après `layout` : l’écart entre les blocs                                                                                                                                                                              |
| `pin`        | place un élément à côté d’un autre (`pin a below b`), en un point (`pin a at 10, 20`), ou dans la première ou la dernière couche (`pin a b first`, `pin tag "db" last`) ; voir aussi [Diagrammes libres](freeform.md) |
| `at`         | après `pin`, `box` ou une décoration : une position, `x, y` ; aussi `time … at` dans un scénario                                                                                                                      |
| `size`       | la largeur et la hauteur d’un élément dans cette vue (`size a 200, 80`) ; dans la ligne d’une épingle ou d’une décoration, les siennes                                                                                |
| `rotate`     | fait pivoter un élément, en degrés dans le sens horaire                                                                                                                                                               |
| `route`      | les plis d’une ligne (`via`) et l’endroit où elle quitte ses blocs et y entre (`from`, `to`) ; voir aussi [Tracés](routes.md)                                                                                         |
| `via`        | après `route` : les plis                                                                                                                                                                                              |
| `from`, `to` | après `route` : l’endroit où la ligne quitte ses blocs et y entre ; aussi `duration … from … to` dans un scénario                                                                                                     |
| `align`      | met des éléments, ou ce que choisit `tag "db"`, dans une même couche, en travers du flux (sans axe), ou sur une même ligne, `horizontally` ou `vertically`                                                            |
| `order`      | l’ordre des éléments dans une rangée ou une couche ; dans une vue de séquence, l’ordre des lignes de vie                                                                                                              |
| `connector`  | dessine une ligne comme [une paire de connecteurs portant un libellé](connectors.md), ou avec un renvoi vers une autre page à une extrémité                                                                           |
| `notation`   | dessine la vue dans [la notation d’une bibliothèque](notations.md) (`notation er:chen`)                                                                                                                               |
| `autonumber` | dans la vue d’un scénario : [numérote les messages](scenarios.md#numéroter-les-messages)                                                                                                                              |
| `note`       | [une note dans la vue](decorations-and-connectors.md), à côté d’un élément ou en un point ; dans un scénario, une note sur des lignes de vie                                                                          |
| `text`       | [du texte libre](decorations-and-connectors.md) dans la vue                                                                                                                                                           |
| `box`        | [un cadre dessiné autour d’éléments avec `around`](decorations-and-connectors.md), ou en un point                                                                                                                     |
| `around`     | après `box` : [les éléments qu’il encadre](decorations-and-connectors.md)                                                                                                                                             |
| `legend`     | [une légende de ce que dessine la vue](decorations-and-connectors.md#légende)                                                                                                                                         |

Mots de placement et de direction, après `pin`, une décoration ou `direction` :

| Mot-clé                      | Signification                                                                                     |
| ---------------------------- | ------------------------------------------------------------------------------------------------- |
| `below`, `above`             | sous l’élément nommé après ce mot, ou au-dessus                                                   |
| `left`, `right`              | avec `of`, à côté de lui (`left of b`) ; après `direction`, le sens dans lequel va la disposition |
| `up`, `down`                 | après `direction` : le sens dans lequel va la disposition                                         |
| `horizontally`, `vertically` | après `align` : l’axe                                                                             |
| `first`, `last`              | à la fin de la ligne d’un `pin` : la première ou la dernière couche, dans une vue `layered`       |

Dans un sélecteur, `*` désigne tous les éléments de la portée, et `**` ajoute le contour de l’élément auquel la vue est limitée et [ses voisins](views-and-scenarios.md#la-portée-et-ses-voisins).

## Dans un scénario

Chaque étape occupe sa propre ligne dans le bloc du scénario. Elles sont toutes dans [Scénarios](scenarios.md).

| Mot-clé                                                                                                           | Rôle                                                                                                |
| ----------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------- |
| `activate`, `deactivate`                                                                                          | commence ou termine la barre d’activation d’un participant                                          |
| `new`                                                                                                             | après la flèche d’un message : le message crée sa cible                                             |
| `destroy`                                                                                                         | termine la ligne de vie d’un participant par une croix                                              |
| `lost`, `found`                                                                                                   | l’extrémité d’un message qui est hors du diagramme (un message perdu ou trouvé)                     |
| `note … over`, `note … left of`, `right of`                                                                       | une note sur des lignes de vie, ou à côté de l’une d’elles                                          |
| `over`                                                                                                            | après une note, `ref`, `continuation`, `invariant` ou `coregion` : les lignes de vie qu’elle couvre |
| `divider`                                                                                                         | une ligne horizontale à travers le diagramme, avec un libellé facultatif                            |
| `delay`                                                                                                           | un intervalle qui marque le temps qui passe                                                         |
| `ref`                                                                                                             | un cadre qui renvoie à une autre interaction                                                        |
| `continuation`                                                                                                    | une continuation sur des lignes de vie                                                              |
| `invariant`                                                                                                       | un invariant d’état sur une ligne de vie                                                            |
| `coregion`                                                                                                        | des messages d’une même ligne de vie qui peuvent arriver dans n’importe quel ordre                  |
| `time … at`                                                                                                       | une contrainte de temps à un message                                                                |
| `duration … from … to`                                                                                            | une contrainte de durée entre deux messages                                                         |
| `before`                                                                                                          | un message arrive avant un autre (`m1 before m2`)                                                   |
| `alt`, `opt`, `loop`, `par`, `critical`, `break`, `group`, `seq`, `strict`, `neg`, `assert`, `ignore`, `consider` | des fragments combinés (cadres) autour d’étapes                                                     |
| `else`                                                                                                            | la section suivante d’un cadre (`alt`, `par`, …)                                                    |

Un message ne peut pas porter le nom d’un mot qui commence une étape.

## Écritures supprimées

Ces mots-clés et clauses supprimés ne sont lus que pour l’erreur qui montre ce qu’il faut écrire à la place. D’autres anciennes écritures, comme `note over a b "text"`, ont leurs propres erreurs, indiquées dans les chapitres. Les anciennes clés de propriétés sont dans [Clés de propriétés supprimées](removed-property-keys.md).

| Supprimé                                                                                              | À écrire à la place                                                                                                                                                |
| ----------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `use "uml" as u`                                                                                      | [`import "uml" as u`](library-element-kinds.md)                                                                                                                    |
| `shape …` ou `style "…"` dans une déclaration, `style "…"` dans une décoration ou la flèche d’une vue | un [bloc `style`](styles-and-themes.md) qui nomme l’élément, la ligne ou la décoration, ou son étiquette ; `shape` reste une clé d’un `kind` et d’un bloc de style |
| `node phase { … }` dans un thème                                                                      | `style phase { … }` dans [le bloc du thème](your-own-themes.md#écritures-supprimées) (`node default` devient `style *`)                                            |
| `edge`, `edgeText` dans un thème                                                                      | [`style relationship { stroke … }`](your-own-themes.md#écritures-supprimées), et son `fontColor`                                                                   |
| `port http north` dans un élément                                                                     | [`http = port`](ports-and-groups.md#la-clause-supprimée) à l’intérieur, et `style a.http { side north }`                                                           |

## Valeurs

`true` et `false` sont les valeurs d’une clé de style ou d’un fait activés ou désactivés (`style * { kindText false }`). Les autres valeurs (couleurs, nombres, noms de formes et de dispositions) sont données avec les clés auxquelles elles se rapportent, dans [Styles et thèmes](styles-and-themes.md).

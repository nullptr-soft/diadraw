# Vues

Une vue est une image du modèle. Ce chapitre dit ce que montre une vue, et [Mots-clés](keywords.md#instructions-de-vue) énumère les autres instructions d’une vue. Une vue `of` un scénario dessine les étapes du scénario : voir [Scénarios](scenarios.md).

## Vues et sélecteurs

`include` et `exclude` choisissent ce que montre une vue, avec les sélecteurs qu’utilisent les blocs de style :

```
view services {
  include container component      // every container and component
  exclude tag "legacy"             // …but none tagged legacy
}
view people {
  include person tag "customer" shop.web
}
```

| Sélecteur                                           | Choisit                                                                        |
| --------------------------------------------------- | ------------------------------------------------------------------------------ |
| `*`                                                 | Chaque élément de la portée de la vue                                          |
| `**`                                                | Dans une `view … of x`, ce que choisit `*`, la portée elle-même et ses voisins |
| Un nom (`shop.web`)                                 | Cet élément                                                                    |
| Un type (`container`, `c4:browserapp`)              | Les éléments de ce type et des types construits sur lui                        |
| Une étiquette (`tag "legacy"`)                      | Les éléments qui portent cette étiquette                                       |
| Un type et une étiquette (`container tag "legacy"`) | Les éléments de ce type qui portent cette étiquette                            |

Dans `include`, un type, une étiquette ou les deux choisissent parmi les éléments que choisit `*`. `exclude` choisit dans tout ce que contient la vue : voir [Ce que supprime `exclude`](#ce-que-supprime-exclude).

Une vue peut avoir plusieurs lignes `include` et `exclude`, qui s’additionnent. Une vue sans `include` inclut `*`.

### Ce que choisit `*`

| La vue            | `*` désigne                                                      |
| ----------------- | ---------------------------------------------------------------- |
| Une `view … of x` | Les enfants de `x`, mais pas ses ports, qui sont sur son bord    |
| Toute autre vue   | Chaque élément, sauf ce qui est à l’intérieur d’un élément fermé |

Un élément fermé est celui d’un type de bibliothèque marqué `closed`, comme `fc:predefined`. Ses enfants sont sa définition, que montre une `view … of` cet élément ; une vue de tout le dessine donc fermé. Une vue qui nomme l’un d’eux le montre, et seulement ceux qu’elle nomme.

### Types et étiquettes

Un type choisit aussi les types construits sur lui : `include bpmn:task` choisit les tâches utilisateur et les tâches de service, et `include process` les éléments de `kind phase = process`.

Une `c4:instance` est choisie telle qu’elle est écrite : par `c4:instance`, par un type déclaré sur lui et par ses propres étiquettes. Elle reste dessinée comme l’élément que nomme son `of`.

Un nom juste avant `tag "…"` est son type. Une étiquette seule après un nom se met donc sur sa propre ligne : `include mail`, puis `include tag "legacy"`.

### Noms

| Un nom dans la liste                                                                                                                   | Est lu comme                                                  |
| -------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------- |
| Se résout depuis la portée de la vue : `shop.web`, ou `web` dans `view … of shop`                                                      | Cet élément                                                   |
| Ne se résout pas, et c’est un type : intégré, sous l’alias d’une bibliothèque utilisée, déclaré dans le fichier, ou celui d’un élément | Ce type                                                       |
| Est un type d’une bibliothèque qui n’est pas importée (`zz:thing`)                                                                     | Ce type, avec un avertissement qui montre l’`import` à écrire |
| Tout le reste                                                                                                                          | Une erreur `Unknown element`                                  |

Aucun élément ne porte le nom d’un type : les deux ne se confondent donc jamais. L’identifiant d’un élément écrit avec un deux-points (`shop:web`) est une erreur qui montre le point à écrire.

## La portée et ses voisins

Dans une `view … of x`, `**` ajoute à `*` :

| `**` ajoute         | Dessiné comme                                                  |
| ------------------- | -------------------------------------------------------------- |
| La portée elle-même | Un contour autour de ses enfants                               |
| Ses voisins         | Chacun tel qu’il est, à l’intérieur d’un contour de son parent |

Les voisins sont les éléments hors de la portée reliés par une ligne à celle-ci ou à ce qu’elle contient, à n’importe quelle profondeur et dans un sens ou dans l’autre.

- Un voisin qui est un port est dessiné comme son propriétaire, entier et avec ses ports.
- Le contour d’un parent remonte d’un seul niveau. Un voisin du niveau supérieur est un bloc simple.
- Les lignes qui n’atteignent qu’un tel contour ne sont pas dessinées.
- La seconde étoile désigne les voisins, pas un niveau plus profond : les lignes vers ce qui est à l’intérieur des enfants de la portée mènent toujours à ces enfants.
- Sans portée, `**` équivaut à `*`.

```
view containers of shop {
  include **          // the shop's containers, in an outline of the shop, and who they talk to
}
```

## Un conteneur et ce qu’il contient

`include shop` dessine la boutique seule ; `*` et les autres noms disent ce qui est dessiné en plus. Pour dessiner ce que contient un conteneur sans son cadre, laissez le conteneur hors de `include` : `include shop.web shop.db`.

## Ce que supprime `exclude`

`exclude` supprime de tout ce que contient la vue, y compris les voisins et leurs parents : `include **` avec `exclude person` laisse de côté les personnes autour d’un système. `exclude **` équivaut à `exclude *`, avec un avertissement.

### Ce qui est à l’intérieur part aussi

Un élément que choisit `exclude`, par son nom, son type, une étiquette ou `*`, emporte tout ce qu’il contient, que la vue ait dû le dessiner ou non.

| Écrit            | Laisse de côté                                  |
| ---------------- | ----------------------------------------------- |
| `exclude shop`   | La boutique, ses conteneurs et leurs composants |
| `exclude system` | Chaque système avec ce qu’il contient           |

« À l’intérieur » veut dire écrit dans le bloc de l’élément ; un élément qui appartient à un groupe par `in` n’est pas à l’intérieur.

### `exclude` l’emporte

`exclude` l’emporte. `include shop.web` avec `exclude shop` ne dessine pas `shop.web`, et un avertissement le dit. Un type ou une étiquette dans `include` en reçoit un aussi quand tout ce qu’il choisit est laissé de côté, et qu’une partie ne l’est qu’à cause de ce qui la contient.

Ce que `exclude` choisit lui-même n’en reçoit pas : `include mail` avec `exclude mail`.

### La portée d’une `view … of`

Dans une `view … of x`, `x` et les éléments qui le contiennent sont exclus seuls, car la vue montre leur contenu.

| La vue               | Avec `include **` et | Résultat                                                                  |
| -------------------- | -------------------- | ------------------------------------------------------------------------- |
| `view … of shop`     | `exclude shop`       | Les conteneurs et les voisins de la boutique, sans son contour            |
| `view … of shop.api` | `exclude system`     | Aucun autre système ; les autres conteneurs de la boutique sont conservés |

## Quand rien n’est choisi

| Écrit                                                                                                            | Avertissement         |
| ---------------------------------------------------------------------------------------------------------------- | --------------------- |
| Un type ou une étiquette dans `include` qui ne choisit rien dans la vue                                          | Il n’ajoute rien      |
| Un type ou une étiquette dans `exclude` qui ne laisse rien de côté                                               | Il ne supprime rien   |
| Une vue avec une portée dont l’élément ne contient rien, ou seulement des ports, sans `**` et sans élément nommé | La vue ne montre rien |

## Les lignes entre les instances C4

Une vue dessine une ligne entre deux `c4:instance` d’un même `c4:environment` pour chaque ligne entre les éléments que nomment leurs `of`. Elle a le libellé, les classificateurs, le type, les étiquettes et l’apparence de cette ligne, y compris les blocs qui la nomment.

Comme une ligne remontée jusqu’à un ancêtre visible, elle est dessinée, pas écrite :

- renommer ou supprimer la ligne du conteneur change tous les diagrammes de déploiement ;
- une ligne écrite entre les deux blocs est dessinée à sa place ;
- une ligne dessinée ne peut pas encore être nommée par `route` ou `connector`.

Une ligne entre des éléments situés à l’intérieur de ce que nomme `of`, ou une vue qui ne dessine que les nœuds, donne une seule ligne entre deux blocs, la première, comme toute ligne remontée.

## Une vue d’un scénario

Une vue `of` un scénario dessine les étapes du scénario comme un diagramme de séquence ou comme des lignes numérotées entre des blocs. [Scénarios](scenarios.md#une-vue-dun-scénario) présente les deux.

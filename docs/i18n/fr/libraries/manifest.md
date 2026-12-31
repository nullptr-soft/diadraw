# Le manifeste

Le dossier source d’une bibliothèque contient `diadraw-library.json`, le manifeste. Il nomme la bibliothèque et énumère ce qu’elle contient. `diadraw lib init` en écrit un premier, et `diadraw lib build` le vérifie puis construit la bibliothèque à partir de lui ([Les commandes diadraw lib](commands.md)).

```json
{
  "name": "team-shapes",
  "version": "0.1.0",
  "description": "Shapes for our services",
  "license": "MIT",
  "source": { "kind": "original" },
  "shapes": {
    "gateway": {
      "label": "API gateway",
      "category": "Edge",
      "kind": "component",
      "svg": "shapes/gateway.svg",
      "width": 48,
      "height": 48,
      "keywords": ["api", "ingress"]
    },
    "queue": { "label": "Queue", "svg": "shapes/queue.svg", "kind": "queue" },
    "store": { "label": "Store", "base": "cylinder", "kind": "database" }
  },
  "kinds": {
    "edge": {
      "label": "Edge service",
      "description": "Anything that terminates client traffic",
      "shape": "gateway",
      "stereotype": "edge"
    },
    "topic": { "label": "Topic", "base": "hexagon", "fill": "#fde68a", "stroke": "#b45309" }
  },
  "composites": {
    "gateway_with_queue": {
      "width": 120,
      "height": 48,
      "parts": [
        { "shape": "gateway", "x": 0, "y": 0, "width": 48, "height": 48 },
        { "shape": "queue", "x": 72, "y": 0, "width": 48, "height": 48 }
      ]
    }
  },
  "fragments": {
    "edge": {
      "label": "Gateway in front of a service",
      "params": [{ "name": "service", "default": "api" }],
      "text": "fragments/edge.draw"
    }
  },
  "mappings": { "drawio": { "mxgraph.team.gateway": "gateway" } },
  "themes": {
    "corporate": {
      "extends": "default",
      "background": "#fafafa",
      "rules": [
        {
          "kind": "system",
          "style": { "fill": "#aa0000", "stroke": "#7a0000", "fontColor": "#ffffff" }
        },
        { "tag": "external", "style": { "fill": "#e5e5e5" } },
        { "target": "relationships", "style": { "stroke": "#4a4a4a" } }
      ]
    }
  },
  "dependencies": { "c4": "^1" }
}
```

## Les champs

| Champ                                | Contenu                                                                                                                                       |
| ------------------------------------ | --------------------------------------------------------------------------------------------------------------------------------------------- |
| `name`, `version`, `description`     | Le nom de la bibliothèque, sa version et une phrase à son sujet : [Nom et version](#nom-et-version)                                           |
| `license`, `licenseNotes`, `source`  | La licence des dessins et leur provenance : [Licence et source](#licence-et-source)                                                           |
| `shapes`                             | Les dessins que nomme `shape` dans un bloc de style : [Formes et formes composites](shapes.md)                                                |
| `open`                               | Le fait que tout nom de forme est accepté : [Une bibliothèque ouverte](shapes.md#une-bibliothèque-ouverte)                                    |
| `colors`                             | Les couleurs des dessins qui tiennent la place de celles de l’élément : [Archives et nettoyage](bundles.md#nettoyé-à-nouveau-à-chaque-dessin) |
| `composites`                         | Les formes dessinées à partir d’autres formes : [Formes composites](shapes.md#formes-composites)                                              |
| `kinds`                              | Les types d’éléments : [Les types dans le manifeste](kinds.md)                                                                                |
| `parts`                              | Les dessins dont se compose le `drawing` d’un type : [Un dessin en parties](kind-looks.md#un-dessin-en-parties)                               |
| `relationships`, `plainRelationship` | Les types de lignes, et les faits d’une ligne simple : [Les types de relations dans le manifeste](relationships.md)                           |
| `notations`                          | D’autres façons de dessiner les types de la bibliothèque : [Les notations dans le manifeste](notations.md)                                    |
| `themes`                             | Les thèmes qu’un document peut choisir : [Thèmes](#thèmes)                                                                                    |
| `fragments`                          | Des morceaux de texte DiaDraw à insérer : [Fragments](#fragments)                                                                             |
| `mappings`                           | Les noms que d’autres formats donnent à ce que contient la bibliothèque : [Correspondances](#correspondances)                                 |
| `renamed`                            | Les types qu’une version a renommés, et ce qu’il faut écrire maintenant : [Types renommés](#types-renommés)                                   |
| `dependencies`                       | Les bibliothèques dont celle-ci utilise les noms : [Dépendances](#dépendances)                                                                |

L’identifiant d’une forme, d’une forme composite, d’un type, d’un type de relation, d’une partie, d’un thème, d’une notation ou d’un fragment est une lettre ou `_`, puis des lettres, des chiffres et des `_`.

`lib build` copie toute autre clé telle quelle dans l’archive. Les bibliothèques fournies avec DiaDraw nomment ainsi leur auteur (`author`).

## Nom et version

| Champ         | Ce qu’il accepte                                                                                                                   |
| ------------- | ---------------------------------------------------------------------------------------------------------------------------------- |
| `name`        | Des lettres minuscules, des chiffres, `-`, `.` et `_`, comme le nom d’un paquet npm. Une portée npm peut le précéder : `@acme/kit` |
| `version`     | Une version semver, comme `1.0.0`                                                                                                  |
| `description` | Une phrase qui dit ce qu’est la bibliothèque                                                                                       |

Un nom commence par une lettre ou un chiffre, et sa portée npm aussi. Il compte au plus 214 caractères.

## Licence et source

`license` est une expression SPDX pour les dessins, et `licenseNotes` contient les conditions qui vont au-delà. Un manifeste sans `license` est une erreur. [Licences](licences.md) dit quelles licences `lib build` accepte.

`source` consigne d’où viennent les dessins :

| Clé    | Ce qu’elle dit                                                                                                   |
| ------ | ---------------------------------------------------------------------------------------------------------------- |
| `kind` | `original` pour le travail propre à la bibliothèque. Les bibliothèques intégrées écrivent aussi `other`          |
| `url`  | La page ou le dépôt d’où viennent les dessins                                                                    |
| `sets` | Les fichiers de gabarits, dans une bibliothèque faite par `lib build --drawio`. Son `kind` est `drawio-stencils` |

La vérification de la licence lit `kind` et `url`. Rien d’autre ne lit `source`.

## Thèmes

Un document choisit le thème d’une bibliothèque avec `theme team:corporate`, et s’appuie dessus avec `theme mine extends team:corporate { … }` ([Vos propres thèmes](../dsl/your-own-themes.md)). Le manifeste écrit un thème en JSON :

| Clé                        | Ce qu’elle dit                                                                                                |
| -------------------------- | ------------------------------------------------------------------------------------------------------------- |
| `extends`                  | Le thème dont il part : un thème intégré, un autre thème de cette bibliothèque ou `dep:theme`                 |
| `label`, `description`     | Un nom pour le thème et une phrase à son sujet                                                                |
| `background` et les autres | Les [clés de thème](../dsl/your-own-themes.md#les-clés-du-thème), telles que les règle le thème d’un document |
| `rules`                    | Une liste de règles, dont chacune est l’apparence des éléments ou des lignes qu’elle atteint                  |

Dans `extends`, un nom que la bibliothèque et DiaDraw ont tous deux désigne le thème de la bibliothèque. Un thème qui étend son propre nom étend le thème intégré.

### Les règles d’un thème

| Clé      | Ce qu’elle dit                                                                                          |
| -------- | ------------------------------------------------------------------------------------------------------- |
| `target` | `elements` ou `relationships`. Sans lui, la règle vaut pour les éléments                                |
| `kind`   | Le type qu’elle atteint : un type intégré, un type de cette bibliothèque ou `dep:kind`                  |
| `tag`    | L’étiquette qu’elle atteint                                                                             |
| `style`  | Les clés de style qu’elle règle, celles d’un élément ou d’une ligne. Une valeur de style est une chaîne |

Une règle sans `kind` ni `tag` atteint tous les éléments, ou toutes les lignes. Une règle pour les lignes nomme un type de relation de la bibliothèque, ou `async`.

| Dans un thème                                    | Ce que dit `lib build`                                  |
| ------------------------------------------------ | ------------------------------------------------------- |
| `shape` dans le `style` d’une règle              | Une erreur : un thème colore ce que dessine un document |
| Un `target` qui n’est aucun des deux             | Une erreur                                              |
| Un type que ni la bibliothèque ni DiaDraw n’a    | Un avertissement qui nomme le type le plus proche       |
| Une clé qu’un thème ou une règle n’a pas         | Un avertissement                                        |
| Les anciennes clés `nodes`, `edge` et `edgeText` | Une erreur qui montre la règle à écrire                 |

## Fragments

Un fragment est un morceau de texte DiaDraw qu’un éditeur insère dans un modèle.

| Clé                                | Ce qu’elle dit                                                                                             |
| ---------------------------------- | ---------------------------------------------------------------------------------------------------------- |
| `text`                             | Le texte lui-même, ou le chemin d’un fichier `.draw` dans le dossier de la bibliothèque                    |
| `params`                           | Une liste de paramètres, chacun avec un `name` et un `default`                                             |
| `label`, `description`, `category` | Son nom, une phrase à son sujet et son groupe dans une liste. Sans `category`, le groupe est **Fragments** |

Le texte va à l’intérieur de `model { … }`. Il peut contenir deux sortes de champs à remplir :

| Champ à remplir | Ce qui est écrit à sa place                                            |
| --------------- | ---------------------------------------------------------------------- |
| `${alias}`      | L’alias sous lequel le document importe la bibliothèque                |
| `${name}`       | La valeur du paramètre, sinon son `default`, sinon le nom du paramètre |

Le `fragments/edge.draw` de l’exemple pourrait contenir :

```
gw = ${alias}:edge "Gateway"
${service} = system "Service"
gw -> ${service}
```

`lib build` met les valeurs par défaut et analyse le résultat. Un fragment qui ne peut pas être lu est une erreur :

```text
team-shapes: error: fragments.edge: Fragment does not parse: Expected an element kind after =, such as container, found "=" (line 1)
```

[Où apparaissent les bibliothèques](where-libraries-show-up.md) dit où un éditeur propose un fragment.

## Correspondances

`mappings` consigne les noms que d’autres formats donnent à ce que contient la bibliothèque. Sous chaque format, un nom de ce format mène à l’identifiant d’une forme ou d’un type :

| Format                               | Ses noms                                                          |
| ------------------------------------ | ----------------------------------------------------------------- |
| `drawio`                             | Le nom de style d’une forme draw.io, comme `mxgraph.team.gateway` |
| `plantuml`                           | Une macro PlantUML, comme `Person_Ext`                            |
| `plantuml-include`, `plantuml-local` | Un motif pour le chemin d’un `!include`, chacun écrit avec `"*"`  |
| `structurizr`                        | Une forme Structurizr, comme `WebBrowser`                         |
| `bpmn`                               | Un type d’élément BPMN, comme `startEvent`                        |

Les importateurs connaissent les bibliothèques fournies avec DiaDraw et les jeux de gabarits de draw.io ([Gabarits de draw.io](drawio-stencils.md)). Ils ne lisent pas les `mappings` d’une bibliothèque que vous ajoutez. Une cellule draw.io avec le `mxgraph.team.gateway` de l’exemple s’importe donc toujours comme un simple bloc à icône.

## Types renommés

`renamed` garde les anciens identifiants des types et des types de relations qu’une version a renommés :

```json
"renamed": {
  "kinds": { "lb": "${alias}:edge" },
  "relationships": { "called": "${alias}:calls" }
}
```

Un document qui écrit encore un ancien identifiant reçoit une erreur avec ce qu’il faut écrire maintenant :

```text
"team:lb" was renamed: write team:edge
```

Pour une bibliothèque que vous ajoutez, trois endroits ne reçoivent pas cette erreur :

| Où est écrit l’ancien identifiant                                   | Ce qu’il reçoit                                                |
| ------------------------------------------------------------------- | -------------------------------------------------------------- |
| Un bloc `style relationship`                                        | Un avertissement : la bibliothèque n’a pas ce type de relation |
| Un type construit sur un type de relation : `kind r = team:invokes` | Un avertissement : la bibliothèque n’a pas ce type             |
| Le `include` ou le `exclude` d’une vue                              | Rien                                                           |

Pour une bibliothèque intégrée, ce sont aussi des erreurs ; la deuxième n’apparaît que lorsqu’une ligne utilise le type.

`${alias}` représente l’alias du document, comme dans un fragment. Le texte peut dire plus qu’un type, comme `"${alias}:start trigger timer"` dans bpmn. Là où seul un type a sa place, comme dans une règle de style, le message donne le type : le texte jusqu’à la première espace.

## Dépendances

`dependencies` nomme les bibliothèques dont celle-ci utilise les noms, chacune avec une plage de versions :

```json
"dependencies": { "c4": "^1" }
```

Un nom d’une dépendance s’écrit `dep:id` : `c4:person` est la forme `person` de `c4`. `dep` est l’alias qu’a la dépendance quand on l’importe sans `as` ([Importer une bibliothèque](importing.md)) ; `team-shapes` donne donc `team_shapes`.

| Où                               | Ce que `dep:id` y désigne        |
| -------------------------------- | -------------------------------- |
| Une partie d’une forme composite | Une forme                        |
| Le `shape` d’un type             | Une forme ou une forme composite |
| Le `extends` d’un thème          | Un thème                         |
| Le `kind` d’une règle de thème   | Un type                          |

Un document qui importe la bibliothèque doit aussi importer la dépendance. DiaDraw lit alors `c4:person` sous l’alias que le document donne à `c4`. Sans cette importation, la partie, la forme ou le thème est omis, et rien ne le signale.

`lib build` avertit quand la bibliothèque d’une partie ou du `shape` d’un type n’est pas parmi les dépendances. Il vérifie qu’une plage est écrite comme une plage. Rien ne lui compare la version qu’importe le document.

## Ce que signale lib build

`lib build` vérifie tout le manifeste avant de construire. Une erreur l’arrête, un avertissement non. Chaque message commence par le dossier de la bibliothèque, tel qu’il a été tapé, et par l’endroit dans le manifeste :

```text
team-shapes: error: version: version must be a semver version such as 1.0.0
team-shapes: warning: shapes.empty: Shape has neither svg nor base; it draws as a box
```

[Les faits dans le manifeste](facts.md#ce-que-signalent-lib-build-et-lib-add) dit ce que `lib add` signale pour une bibliothèque déjà construite.

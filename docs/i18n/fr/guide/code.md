# Le code de DiaDraw

Pour qui modifie DiaDraw ou l’appelle depuis son propre programme. Pour dessiner des diagrammes, vous n’avez besoin de rien sur cette page.

Le code est dans [le dépôt de DiaDraw](https://github.com/nullptr-soft/diadraw), sous [licence MIT](../../README.md#licensing).

## Par où commencer

| Vous voulez                                                          | Lisez                                                                                                                   |
| -------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------- |
| Vérifier ou dessiner des diagrammes depuis un programme              | Les paquets pour [Python](python.md), [Node.js](../../bindings/node/README.md) et [Rust](../../bindings/rust/README.md) |
| Dessiner des diagrammes dans une page web                            | [Diagrammes dans Markdown](markdown.md)                                                                                 |
| Comprendre comment les parties s’assemblent                          | [Architecture](../architecture.md)                                                                                      |
| Savoir pourquoi une chose est ainsi                                  | [Les décisions](../decisions/README.md), chacune sur une courte page                                                    |
| Changer le langage                                                   | [Les principes du DSL](../dsl-principles.md)                                                                            |
| Corriger une page de ce site                                         | Le lien **Modifier cette page** au bas de la page                                                                       |
| Proposer Google Drive et OneDrive dans votre propre version compilée | [Configurer Google Drive et OneDrive](../cloud-storage-setup.md)                                                        |
| Publier une version                                                  | [Publier une version](../releasing.md)                                                                                  |
| Signaler un bogue, ou suggérer quelque chose                         | [Signaler un bogue et donner son avis](feedback.md)                                                                     |

## Comment il est construit

Toutes les applications et tous les paquets exécutent un seul moteur, écrit en C++. L’application web, l’application de bureau et VS Code le chargent sous forme de WebAssembly.

```diadraw example title="Du texte à l’image, et retour"
model {
  text = process "The text"
  document = process "The model"
  geometry = process "A view, laid out"
  picture = process "The picture"

  text -> document "parse"
  document -> geometry "lay out"
  geometry -> picture "render"
  picture -> text "an edit on the canvas"
}

view main {
  include *
  layout direction right
}
```

| Dossier           | Contenu                                                                                     |
| ----------------- | ------------------------------------------------------------------------------------------- |
| `src/`            | Le moteur : [comment le compiler et le tester](../../src/README.md)                         |
| `src/apps/`       | L’application web, l’application de bureau, l’extension VS Code et l’application Confluence |
| `bindings/`       | Les paquets pour Python, Node.js et Rust                                                    |
| `assets/builtin/` | Les sources des bibliothèques intégrées                                                     |
| `corpus/`         | Des diagrammes que lisent les tests                                                         |
| `docs/`           | Le texte de ces pages                                                                       |
| `site/`           | [Le site](../../site/README.md)                                                             |

[Le README du dépôt](../../README.md#repository-map) présente tout le plan.

## Compiler et tester

Il faut CMake 3.25 ou plus récent, Ninja, un compilateur C++20 et Node 20 ou plus récent ; le site demande Node 22.23.4 ou plus récent. Les commandes marquées d’une étoile demandent aussi [Emscripten](../../src/README.md#build), pour compiler le moteur en WebAssembly.

| Pour                                                              | Lancez                                                    |
| ----------------------------------------------------------------- | --------------------------------------------------------- |
| Compiler le moteur et la ligne de commande, et lancer leurs tests | `cmake --workflow --preset core`                          |
| Installer ce dont le code JavaScript a besoin                     | `npm ci`                                                  |
| Compiler ce qui dessine les diagrammes du site                    | `npx turbo run build --filter=@diadraw/markdown` ★        |
| Lancer l’application web pendant que vous la modifiez             | `npm run dev:web` ★                                       |
| Lancer le site pendant que vous le modifiez                       | `npm ci --prefix site`, une fois, puis `npm run dev:site` |
| Vérifier la mise en forme et les règles                           | `npm run check`                                           |
| Tester le code JavaScript                                         | `npm test` ★                                              |

## Comment le texte est lu

| Partie                                   | Rôle                                                                                                                         |
| ---------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------- |
| [`diadraw.grammar`](../diadraw.grammar)  | Décrit la grammaire en notation Lezer, comme référence. Rien ne la compile                                                   |
| L’analyseur, `src/dsl/src/syntax.cpp`    | Est écrit à la main et continue après une erreur. Il construit l’arbre que décrit la grammaire, avec les mêmes noms de nœuds |
| `parse(source)`, `src/dsl/src/lower.cpp` | Transforme l’arbre en modèle. Il renvoie aussi les erreurs et les avertissements, et l’endroit de chaque chose dans le texte |
| `print(model)`                           | Écrit le modèle sous forme de texte. Chaque fichier du corpus, relu, reste le même                                           |

Le travail en cours sur le langage est dans la [liste des tâches](../backlog.md#dsl).

## Les noms dans le modèle

`parse` donne à un programme le document sous forme de modèle, un objet que l’on peut aussi écrire en JSON. [`src/wasm/src/types.ts`](../../src/wasm/src/types.ts) en décrit chaque partie. La plupart des noms sont les mots du langage. Les principaux qui n’en sont pas :

| Dans le texte                                             | Dans le modèle                                                                                     |
| --------------------------------------------------------- | -------------------------------------------------------------------------------------------------- |
| Le libellé d’un élément, d’un groupe ou d’un scénario     | `name`                                                                                             |
| `classifier`, `tag`                                       | `classifiers` et `tags`, deux listes                                                               |
| `model "Shop"`                                            | `title`                                                                                            |
| `attribute "x"` sous un élément                           | `compartments`, chacun avec un `name` et ses `lines`                                               |
| `scenario`, `theme … extends`, `kind`, `style`            | `scenarios`, `themes`, `kinds` et `styles`, des listes du modèle                                   |
| `extends` d’un thème, le type sur lequel repose un `kind` | `extends`, et `base`                                                                               |
| `view v of shop`, d’un élément                            | `scope` de la vue                                                                                  |
| `view v of login`, d’un scénario                          | `scenario` de la vue                                                                               |
| `include container tag "x"`, `align tag "db"`             | `kind:container tag:x` dans l’`include` de la vue, et `tag:db` dans les `elements` de l’indication |
| `prop "k" "v"`                                            | `properties`                                                                                       |
| `group "Build" { … }`                                     | `groups` du modèle, et `group` de chaque élément directement à l’intérieur                         |
| `a <-> b`                                                 | `bidirectional` de la relation                                                                     |
| `on` une ligne qui a un nom                               | `onRelationship` de l’élément                                                                      |
| `style container tag "x" { … }`                           | `target` (`elements` ou `relationships`), `kind`, `tag` et `style`                                 |
| `import "uml"`, une bibliothèque                          | `libraries` du modèle                                                                              |

Les indications de disposition d’une vue sont la liste `hints`. Chacune a un `kind` :

| Dans le texte                   | `kind`      | Ce qu’elle contient d’autre                                             |
| ------------------------------- | ----------- | ----------------------------------------------------------------------- |
| `pin a below b`                 | `pin`       | `element`, `placement`, `reference`                                     |
| `pin a b first`                 | `pinEnd`    | `elements`, et `end` : `first` ou `last`                                |
| `pin a at 10, 20 size 120, 60`  | `pinAt`     | `element`, `x`, `y`, ainsi que `width` et `height` si elle a une taille |
| `route a -> b via 1, 2`         | `route`     | `relationship`, `points`, `exit`, `entry`                               |
| `size a 200, 80`                | `size`      | `element`, `width`, `height`                                            |
| `rotate a 30`                   | `rotate`    | `element`, `degrees`                                                    |
| `connector "A" a -> b`          | `connector` | `relationship`, `label`                                                 |
| `align a b`                     | `align`     | `elements`, et `axis` : `across`, `horizontal` ou `vertical`            |
| `order a b`                     | `order`     | `elements`                                                              |
| `layout of api direction right` | `direction` | `element`, `direction`                                                  |

Les notes, textes, cadres, légendes et flèches d’une vue sont la liste `decorations`. Chaque entrée a un `kind`, comme `note`, et ce dont elle a besoin parmi ceci :

| Dans le texte        | Dans la décoration                                                                              |
| -------------------- | ----------------------------------------------------------------------------------------------- |
| Son nom et son texte | `name`, `text`                                                                                  |
| `right of a`         | `placement`, ici `right-of`, et `reference`                                                     |
| `around a b`         | `around`                                                                                        |
| `at 10, 20`          | `at`, un point                                                                                  |
| `size 200, 80`       | `width`, `height`                                                                               |
| `memo -> a`          | `from` et `to`, chacun avec un `id`, et `decoration: true` quand l’extrémité est une décoration |

## Les bibliothèques en C++

`LibrarySet` contient les bibliothèques qu’importe un document. Voici ses appels :

| Appel                | Ce qu’il donne                                                                                                                         |
| -------------------- | -------------------------------------------------------------------------------------------------------------------------------------- |
| `renderer()`         | Ce dont un dessin a besoin des bibliothèques : leurs formes, types, types de relations, thèmes et notations, dans un seul `LibraryArt` |
| `theme_resolver()`   | Les thèmes seuls                                                                                                                       |
| `notations()`        | Les notations de toutes les bibliothèques, pour une liste de choix                                                                     |
| `notation_problem()` | Pourquoi la `notation` d’une vue ne peut pas être dessinée                                                                             |

Deux fonctions du moteur de rendu prennent la suite. `notation_art()` donne le `LibraryArt` d’une vue, dessinée dans sa notation. `create_measure(theme, shapes, kinds)` donne des tailles d’éléments qui correspondent au dessin.

`RenderOptions` prend les parties d’un `LibraryArt` sous les mêmes noms, comme `shapes` et `kinds`. Il n’a pas de `notations` : une notation arrive dans le dessin par `notation_art()`.

## Comment sont construites les bibliothèques intégrées

Le dossier source de chaque bibliothèque est `assets/builtin/<name>/`. Après une modification, intégrez les bibliothèques au moteur, ce qui demande Emscripten :

```bash
npm run build -w @diadraw/wasm
node tools/gen/builtin_libraries.mjs
```

Deux sortes de fichiers sont écrites, que le moteur compile avec lui :

| Fichier, dans `src/library/src/` | Contenu                                                                                                              |
| -------------------------------- | -------------------------------------------------------------------------------------------------------------------- |
| `builtin/<name>.inc`             | Une bibliothèque construite, son JSON avec une valeur par ligne                                                      |
| `builtin_libraries.inc`          | La liste : la version et la description de chaque bibliothèque, et ses types avec leurs libellés et leurs catégories |

- Des modifications de bibliothèques différentes, ou de types différents d’une même bibliothèque, se fusionnent sans conflit.
- Le moteur ne lit une bibliothèque intégrée que lorsqu’un document ou un programme la demande pour la première fois.
- Pour énumérer les bibliothèques, ou les types que propose **Add shape**, il ne lit que la liste.

### Les bibliothèques qu’un script écrit

Cinq dossiers sources sont générés. Modifiez le script dans `tools/gen/`, pas le dossier, et lancez ensuite `builtin_libraries.mjs` :

| Script                                                    | Il écrit le dossier à partir de                                                         |
| --------------------------------------------------------- | --------------------------------------------------------------------------------------- |
| `bpmn_library.mjs`, `cmmn_library.mjs`, `dmn_library.mjs` | Le script lui-même                                                                      |
| `aws_library.mjs`                                         | Le paquet d’icônes d’AWS (`--package`) et `aws_catalog.json`                            |
| `gcp_library.mjs`                                         | Les deux archives ZIP d’icônes de Google (`--core`, `--category`) et `gcp_catalog.json` |

Deux autres écrivent les noms que lisent les importations, à partir de fichiers que vous téléchargez d’abord :

- `aws_import_names.mjs` lit la bibliothèque standard de PlantUML (`--plantuml`), aws-icons-for-plantuml (`--aws-icons`), les thèmes de Structurizr (`--structurizr`) et `aws_import_names.json`.
- `gcp_import_names.mjs` lit la bibliothèque standard de PlantUML (`--plantuml`), les thèmes de Structurizr (`--structurizr`) et `gcp_import_names.json`.

Un troisième, `drawio_aws_names.mjs`, écrit les noms des formes AWS de draw.io. Il ne télécharge rien. Lancez-le, ainsi que `aws_import_names.mjs`, après `aws_library.mjs`, car ils lisent cette bibliothèque.

### Les gabarits de draw.io

`assets/drawio/` contient les jeux de formes de draw.io, pour la compilation et les tests seulement ([gabarits de draw.io](../libraries/drawio-stencils.md)). Un script crée le dossier à partir de la version de draw.io qu’il nomme. La première commande demande aussi Emscripten :

```bash
npm run build -w @diadraw/wasm
node tools/gen/drawio_stencils.mjs                   # downloads draw.io's files
node tools/gen/drawio_stencils.mjs --from ../drawio  # or reads a copy at that version
```

`diadraw lib build --drawio` crée des bibliothèques séparées, et non un tel dossier.

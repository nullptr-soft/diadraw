# Diagnostics

L’analyse ne s’interrompt jamais. Une faute reçoit un message, et le reste du fichier est lu quand même. `diadraw check file.draw` affiche les messages sous la forme `file:line:column: error|warning: message` :

```text
shop.draw:4:8: error: Unknown element "biling"; did you mean billing?
shop.draw:9:11: warning: Unknown style key "fil"; did you mean fill?
```

Les lignes et les colonnes se comptent à partir de 1. Les colonnes comptent des unités de code UTF-16, comme les éditeurs.

Ce chapitre traite des erreurs. [Avertissements](warnings.md) traite des avertissements et de la vérification de la notation.

## Comment l’analyseur se rétablit

L’analyseur se rétablit seul après une erreur de syntaxe. Une instruction qu’il ne peut pas analyser est marquée, et le texte est sauté jusqu’à la fin de ses lignes (voir [Lignes et instructions](syntax.md#lignes-et-instructions)). Le reste du fichier entre quand même dans le modèle.

Une ligne de texte qui commence une instruction de niveau supérieur (`view v {`, `style …`) à l’intérieur d’un bloc termine ce bloc. Un `}` manquant ne coûte donc qu’un message, et le bloc suivant est bien analysé.

## Erreurs de syntaxe

Chaque erreur de syntaxe dit ce que l’analyseur attendait et ce qu’il a trouvé : `Expected an element kind after =, such as container, found "}"`. Le texte sauté est cité une fois et en entier : `Unexpected text "Handles orders"`. Une ligne de texte reçoit une seule erreur de syntaxe, pour sa première faute.

### Habitudes d’autres langages

Les habitudes d’autres langages reçoivent un conseil qui montre quoi écrire :

| Écrit                                                                                                       | Le conseil montre                                                     |
| ----------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------- |
| Un deux-points avant un libellé : `a -> b: "calls"`                                                         | `a -> b "label"`                                                      |
| Un commentaire `#`                                                                                          | `//` et `/*`                                                          |
| `fill #fff` dans un bloc de style                                                                           | La couleur entre guillemets : `fill "#438dd5"`                        |
| `fill: "#fff"` dans un bloc de style                                                                        | La clé et sa valeur sans deux-points                                  |
| Des virgules dans une liste : `include a, b`                                                                | `include a b`                                                         |
| `person a "A"`                                                                                              | `a = person "…"`                                                      |
| `tech` ou `technology`                                                                                      | `classifier`                                                          |
| Un trait d’union dans un nom : `my-app`                                                                     | `my_app`                                                              |
| `<-` ou `--` comme flèche                                                                                   | `b -> a` pour `a <- b`                                                |
| `a -> b -> c`                                                                                               | Chaque `->` sur sa propre ligne                                       |
| `a -> b` hors de `model`                                                                                    | Que les éléments et les relations vont à l’intérieur de `model { … }` |
| Un titre de vue : `view v "Title" {`                                                                        | `text "Title"` dans la vue                                            |
| `layout layered right`                                                                                      | `layout layered direction right`                                      |
| Un cadre qui se termine par `end`                                                                           | Des accolades : `alt "ok" { … } else "failed" { … }`                  |
| Une clause autre que le titre et `description` dans la première ligne de `model` : `model "Shop" tag "x" {` | Que cette ligne n’accepte qu’un titre et une description              |
| Une seconde chaîne dans la première ligne de `model` : `model "Shop" "About" {`                             | La `description` à écrire                                             |
| Une apparence écrite dans le corps d’un élément : `a = process { fill "#f00" }`                             | Une règle de style : `style a { fill "#f00" }`                        |

### Les règles sur les lignes

Une ligne de texte qui enfreint [les règles sur les lignes](syntax.md#lignes-et-instructions) dit laquelle :

| La ligne de texte                                                    | Le message dit                                                                                                                               |
| -------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------- |
| Contient une seconde instruction                                     | `a line holds one statement: start the next one on a line of its own`. Dans une liste, il nomme le mot : `start layout on a line of its own` |
| Est en retrait sous une instruction qui ne se poursuit pas avec elle | D’écrire la ligne avec le retrait de l’instruction                                                                                           |
| Est une clause écrite sous son instruction sans retrait              | `a clause goes on a line indented under its statement`                                                                                       |

### Une apparence dans une déclaration

Un `shape` ou un `style "…"` dans une déclaration est une erreur :

| Écrit sur                                                                              | L’erreur                                                                                                                                        |
| -------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------- |
| Un élément, ou une ligne avec un nom                                                   | Nomme le bloc à écrire à la place, `style ID { shape X k v … }`, en lisant dans la chaîne les parties `k=v` et celles à la façon de CSS, `k: v` |
| Une ligne sans nom                                                                     | Dit de nommer d’abord la ligne                                                                                                                  |
| Une note, un texte, un cadre ou une flèche                                             | Montre le bloc propre à la décoration : `{ fontSize 18 bold true }`                                                                             |
| Les déclarations d’un fichier importé de draw.io quand l’apparence s’y trouvait encore | Est signalée une seule fois, pour toutes                                                                                                        |

## Erreurs de modèle

Les erreurs de modèle viennent des opérations du moteur et de la résolution des références. Elles sont placées sur le passage en cause.

### Noms

- Un élément inconnu, avec l’élément que vous vouliez probablement nommer, ou la façon de le déclarer.
- Une relation inconnue dans `route` et `connector`.
- Un identifiant en double.
- Un élément, une ligne ou un scénario qui porte le nom d’un type.
- Une ligne qui porte le nom d’un élément.

### Ports et conteneurs

- Un port hors d’un élément, ou qui a ses propres enfants.
- Un élément à l’intérieur d’un élément [qui ne peut pas en contenir d’autres](what-can-contain-other-elements.md), ou qui en nomme un dans `in`.

### Écritures supprimées

| Écrit                                            | L’erreur montre                         |
| ------------------------------------------------ | --------------------------------------- |
| La clause supprimée `port http north`            | L’enfant à écrire, et son bloc de style |
| La ligne supprimée `use`                         | L’`import` à écrire                     |
| Un ancien nom d’un type de bibliothèque intégrée | Le nouveau                              |

### Importations

- Un mauvais nom de bibliothèque dans un `import`.
- Un alias répété, ou un alias `tag` ou `relationship`.
- Un `as` sur l’`import` d’un fichier.

Les erreurs suivantes sont placées sur le chemin de l’importation (voir [Modèles en plusieurs fichiers](models-in-several-files.md)) :

- L’`import` d’un fichier impossible à lire, ou qui revient au fichier de départ.
- Un nom déclaré dans deux fichiers.
- Une erreur dans un fichier importé.

Un nom que le fichier importateur déclare aussi est une erreur sur sa déclaration dans ce fichier. Un élément importé qui porte le nom d’un type du fichier importateur est une erreur sur le chemin de l’importation.

### Flèches dans une vue

Une flèche dans une vue (`memo -> api`) est une erreur :

- Quand elle est écrite avec autre chose que `->`. Pour `<->`, l’erreur montre `{ startArrow classic }`.
- Quand ses deux extrémités sont des éléments. L’erreur montre la relation à écrire.
- Quand elle relie une chose à elle-même.
- Quand une extrémité nomme une autre flèche, une ligne, ou ce qui n’est ni une décoration de la vue ni un élément.

Une extrémité qui est un élément que la vue ne dessine pas provoque un avertissement (voir [Les flèches](decoration-arrows.md)).

# La bibliothèque uml

`import "uml"` donne les types d’éléments et de relations d’UML, avec leur notation. La version 1.1.0 a 55 types d’éléments, 25 types de relations et une notation.

```diadraw example
import "uml"

model {
  item = uml:class "Item"
  book = uml:class "Book"
  library = uml:class "Library"
  loans = uml:interface "Loans"
  desk = uml:component "Desk"
  book -[uml:inherits]-> item
  library -[uml:composes]-> item "catalogue"
  library -[uml:provides]-> loans
  desk -[uml:requires]-> loans
  desk -[uml:imports]-> library
}

view classes {
  include *
}
```

## Tous les types

[Tous les types de la bibliothèque uml](../../assets/builtin/uml/diadraw-library.json)

### Tous les types de lignes

[Tous les types de lignes de la bibliothèque uml](../../assets/builtin/uml/diadraw-library.json#relationships)

## Types d’éléments

Les types sont répartis en huit groupes, sous lesquels les applications les énumèrent :

| Groupe            | Types | Par exemple                                      |
| ----------------- | ----- | ------------------------------------------------ |
| Classificateurs   | 11    | `class`, `interface`, `enumeration`, `component` |
| Cas d’utilisation | 2     | `usecase`, `actor`                               |
| États             | 8     | `state`, `region`, `deephistory`, `junction`     |
| Nœuds de contrôle | 7     | `initial`, `final`, `fork`, `decision`           |
| Paquetages        | 4     | `package`, `model`, `profile`, `stereotype`      |
| Annotations       | 3     | `comment`, `constraint`, `generalizationset`     |
| Déploiement       | 5     | `node`, `device`, `artifact`                     |
| Activités         | 15    | `action`, `acceptevent`, `inputpin`, `partition` |

La référence du langage énumère chaque nom, avec les nœuds de contrôle parmi les machines à états et les activités ([Types des bibliothèques intégrées](../dsl/built-in-library-kinds.md#uml)). Elle dit aussi comment chaque type se dessine ([Ce que dessinent les bibliothèques intégrées](../dsl/library-drawings.md#uml)).

## Ce qu’indiquent les types

Aucun type de cette bibliothèque n’a de fait. En plus de l’apparence, l’entrée d’un type indique :

| Clé            | Types | Ce qu’elle indique                                                                                     |
| -------------- | ----- | ------------------------------------------------------------------------------------------------------ |
| `compartments` | 10    | Les lignes de texte d’une classe, d’un objet, d’une énumération, d’un composant et de six autres types |
| `stereotype`   | 10    | Le mot-clé au-dessus du nom : «enumeration», «device», «artifact»                                      |
| `hideName`     | 12    | Pas de nom sur un petit symbole, comme `initial`, `fork` et `junction`                                 |
| `kind`         | 4     | `entrypoint`, `exitpoint`, `inputpin` et `outputpin` sont construits sur `port`                        |
| `canContain`   | 27    | `false` : une action, un commentaire ou un cas d’utilisation ne contient pas d’autre élément           |

Trois chapitres décrivent ces clés :

- [Les types dans le manifeste](kinds.md) : `kind`.
- [Le nom, le libellé et les compartiments d’un type](kind-text.md) : `compartments`, `stereotype` et `hideName`.
- [Ce que peuvent contenir les éléments d’un type](kind-contents.md) : `canContain`.

## Types de relations

Une ligne nomme son type entre crochets : `book -[uml:inherits]-> item`. Les lignes structurelles :

| Type         | Dessinée comme                                                                                |
| ------------ | --------------------------------------------------------------------------------------------- |
| `inherits`   | Un triangle vide à la cible                                                                   |
| `realizes`   | Une ligne en tirets, avec un triangle vide                                                    |
| `associates` | Une ligne simple. Chaque extrémité peut indiquer son rôle, sa multiplicité et sa navigabilité |
| `composes`   | Une association avec un losange plein à la source, le tout                                    |
| `aggregates` | Une association avec un losange vide à la source                                              |
| `connects`   | Une ligne simple entre deux parties ou ports                                                  |
| `provides`   | Une ligne simple jusqu’à la boule de l’interface                                              |
| `requires`   | Une ligne simple jusqu’au réceptacle de l’interface                                           |
| `extension`  | Un triangle plein à la cible, d’un stéréotype vers sa métaclasse                              |

Vers une interface dessinée comme un bloc, `provides` est une ligne en tirets avec un triangle vide, et `requires` une ligne en tirets avec une pointe de flèche ouverte.

Les dépendances sont en tirets, avec une pointe de flèche ouverte. Toutes sauf `depends` dessinent un mot-clé :

| Type          | Mot-clé      | De quoi vers quoi                                        |
| ------------- | ------------ | -------------------------------------------------------- |
| `depends`     | Aucun        | D’un élément vers celui qu’il utilise                    |
| `substitutes` | «substitute» | D’un classificateur vers celui qu’il peut remplacer      |
| `binds`       | «bind»       | D’un élément vers le modèle qu’il remplit                |
| `imports`     | «import»     | D’un espace de noms vers celui dont il prend les noms    |
| `merges`      | «merge»      | D’un paquetage vers celui dont il prend le contenu       |
| `applies`     | «apply»      | D’un paquetage vers un profil                            |
| `deploys`     | «deploy»     | D’un artefact vers son nœud                              |
| `manifests`   | «manifest»   | D’un artefact vers ce dont il est une forme              |
| `flows`       | «flow»       | D’une source d’information vers sa cible                 |
| `extends`     | «extend»     | D’un cas d’utilisation vers celui qu’il étend            |
| `includes`    | «include»    | D’un cas d’utilisation vers celui qu’il exécute toujours |

Les autres concernent le comportement et les commentaires :

| Type          | Dessinée comme                                                                     |
| ------------- | ---------------------------------------------------------------------------------- |
| `transition`  | Une pointe de flèche ouverte, entre des états                                      |
| `controlflow` | Une pointe de flèche ouverte, entre des actions                                    |
| `objectflow`  | Une pointe de flèche ouverte, pour les objets transmis entre des actions           |
| `interrupts`  | Une pointe de flèche ouverte et un éclair en travers de la ligne                   |
| `annotates`   | Une ligne en tirets sans pointe de flèche, depuis un commentaire ou une contrainte |

### Ce qu’en dit le manifeste

| Type                     | Clé        | Ce qu’elle indique                                                  |
| ------------------------ | ---------- | ------------------------------------------------------------------- |
| `composes`, `aggregates` | `ends`     | L’agrégation à la source, `composite` ou `shared`                   |
| `provides`, `requires`   | `row`      | La ligne de texte d’un composant à laquelle correspond la ligne     |
| `provides`               | `connects` | Une ligne dessinée sur le canevas vers une interface est `provides` |

Le `connects` de `provides` accepte une ligne qui part d’une classe, d’un composant, d’une partie, d’un port, d’un nœud, d’un appareil, d’un environnement d’exécution ou d’un artefact. La page [Les types de relations dans le manifeste](relationships.md) décrit ces clés.

## La notation

`uml:interfacelists` dessine les interfaces d’un composant sous la forme de deux listes de noms dans son bloc, au lieu de boules et de réceptacles. Une vue la prend avec `notation uml:interfacelists`, comme le décrit la page [Interfaces fournies et requises](../dsl/provided-and-required-interfaces.md#les-interfaces-sous-forme-de-listes).

Dans le manifeste, la notation indique `listed: true` pour `interface` ([Ce que seule une notation dessine](notation-drawings.md#les-interfaces-sous-forme-de-listes)).

## Importateurs

Les importateurs PlantUML, Mermaid et draw.io écrivent ces types, avec la ligne de texte `import "uml"`.

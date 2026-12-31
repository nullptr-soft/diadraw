# Styles et thèmes

`theme` choisit les couleurs avec lesquelles un document est dessiné. Un bloc `style` donne une apparence à tous les éléments d’un type, à tous les éléments ou lignes qui ont une étiquette, à toutes les relations, ou à un seul élément ou une seule ligne :

```
theme dark

style container {
  fill "#438dd5"
  stroke "#3c7fc0"
}
style tag "external" { fill "#999999" dashed true }
style relationship async { endArrow open }   // every asynchronous flow
style component { shape hexagon }   // every component, as a hexagon
style shop.db { fill "#fee2e2" }    // one element, by its id

model { … }

view checkout of shop {
  include *
  theme default        // this view only
}
```

Cinq chapitres prolongent celui-ci :

| Chapitre                                    | Contenu                                                                |
| ------------------------------------------- | ---------------------------------------------------------------------- |
| [Quel style l’emporte](which-style-wins.md) | L’ordre dans lequel s’appliquent les thèmes, les types et les blocs    |
| [Styles prédéfinis](predefined-styles.md)   | Les étiquettes de couleur que possède chaque thème, comme `tag "blue"` |
| [Vos propres thèmes](your-own-themes.md)    | `theme name { … }`, ses clés et ses règles                             |
| [Vos propres types](your-own-kinds.md)      | `kind name = base { … }` pour les éléments                             |
| [Types de relations](relationship-kinds.md) | `->>`, `-[kind]->` et `kind name = relationship { … }`                 |

## Thèmes

`theme` nomme un thème intégré, [un thème à vous](your-own-themes.md) ou celui d’une bibliothèque :

| Thèmes                                                                         | Ce qu’ils sont                                                                                        |
| ------------------------------------------------------------------------------ | ----------------------------------------------------------------------------------------------------- |
| `default`, `dark`, `mono`                                                      | Le thème par défaut, un fond foncé, et du noir sur blanc avec des remplissages gris pour l’impression |
| `ocean`, `forest`, `sunset`, `lavender`, `sand`, `graphite`, `pastel`, `vivid` | Clairs                                                                                                |
| `contrast`                                                                     | Clair : noir sur blanc avec un texte plus grand, pour l’accessibilité et les projecteurs              |
| `blueprint`, `midnight`, `aurora`, `ember`, `terminal`                         | Foncés                                                                                                |
| `drawio`                                                                       | Les valeurs par défaut de draw.io, que choisit une importation draw.io                                |

Avec `drawio`, les blocs d’un élément ou d’une ligne sont son propre style draw.io (voir [Diagrammes importés de draw.io](drawio-diagrams.md#le-thème-drawio)). La page du guide [Styles et thèmes sur le canevas](../guide/styles-and-themes.md#thèmes-intégrés) décrit chaque thème.

| Écrit                                 | Ce qui se passe                                                      |
| ------------------------------------- | -------------------------------------------------------------------- |
| `theme dark` au niveau supérieur      | Le document est dessiné avec ce thème                                |
| `theme default` dans une vue          | Cette vue est dessinée avec ce thème, qui remplace celui du document |
| Aucune instruction `theme`            | Chaque vue utilise `default`                                         |
| Un nom inconnu                        | Un avertissement, et le dessin utilise `default`                     |
| Un second `theme` au niveau supérieur | Un avertissement, et le dernier l’emporte                            |

## Sélecteurs

Un bloc commence par un sélecteur, qui dit ce qu’il met en forme :

| Sélecteur                                                      | Ce qu’il choisit                                                    |
| -------------------------------------------------------------- | ------------------------------------------------------------------- |
| `*`                                                            | Tous les éléments                                                   |
| `container`                                                    | Tous les éléments de ce type                                        |
| `shop.db`                                                      | L’élément qui a cet identifiant                                     |
| `calls`                                                        | La ligne qui a ce nom, `calls = a -> b`                             |
| `tag "legacy"`                                                 | Tous les éléments qui ont cette étiquette                           |
| `container tag "legacy"`, `shop.db tag "legacy"`               | Les éléments de ce type, ou cet élément, quand ils ont l’étiquette  |
| `relationship`                                                 | Toutes les lignes                                                   |
| `relationship async`, `relationship uml:inherits`              | Toutes les lignes de ce [type de relation](relationship-kinds.md)   |
| `relationship tag "legacy"`, `relationship async tag "legacy"` | Toutes les lignes, ou toutes celles de ce type, qui ont l’étiquette |

Les `include` et `exclude` d’une vue acceptent les mêmes sélecteurs d’éléments (voir [Vues](views-and-scenarios.md#vues-et-sélecteurs)).

### Ce que choisit un nom

Un mot ne signifie qu’une chose, car le nom d’un type n’est pas un identifiant (voir [Sémantique](semantics.md)) :

- Le nom d’un type choisit ce type et tous ceux construits sur lui. `style container` touche `kind store = container`, `style bpmn:task` les tâches utilisateur, et `style bpmn:event` tous les événements.
- Tout autre nom choisit le seul élément ou la seule ligne qui le porte.

Dans un sélecteur, `relationship` et `tag` sont des mots-clés ; aucun type, élément, ligne, scénario ni alias de bibliothèque ne peut donc porter l’un de ces noms. `include`, `exclude`, `align` et `pin … first` ou `last` lisent `tag` de la même façon.

### Les blocs qui ne s’appliquent à rien

| Sélecteur                                                                                          | Ce qui se passe                                                                                     |
| -------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------- |
| Un type qui n’est pas intégré, ne vient pas d’une bibliothèque utilisée et n’est sur aucun élément | Un avertissement, car le bloc ne s’applique à rien                                                  |
| Une étiquette qu’aucun élément n’a                                                                 | Le même avertissement. Quand des lignes ont cette étiquette, il montre `style relationship tag "…"` |

### Quand un élément est renommé ou supprimé

Renommer un élément renomme le sélecteur qui le nomme, et supprimer l’élément supprime le bloc. Le nom d’une ligne fonctionne de même.

Un changement de nom que l’annulation ne pourrait pas défaire est refusé. C’est le cas d’un changement vers un nom de bloc qu’aucun élément n’utilise comme type, ou vers le nom d’un type utilisé alors qu’un bloc nomme l’élément.

## Ce que contient un bloc

Chaque ligne d’un bloc est un `key value`. Les clés sont celles qu’énumèrent [Clés de style des éléments](element-style-keys.md) et [Clés de style des lignes](line-style-keys.md), et les clés inconnues sont conservées. Un bloc ne change que ce qu’il règle : l’élément garde les autres couleurs du thème et son libellé en gras.

Une valeur est une chaîne, un nombre, un mot, un nom à points ou, pour une clé de plusieurs nombres, des nombres séparés par des virgules (`labelOffset 0, 10`). `true` et `false` sont enregistrés comme `1` et `0`, à la manière de draw.io. Écrire `1` ou `0` pour une clé qui s’active ou se désactive provoque un avertissement qui montre le mot.

### `shape`

`shape` dans le bloc d’un élément donne le contour : une forme de base ou `alias:shape` (`style container { shape cylinder }`, `style review { shape c4:database }`).

- Le bloc qui nomme l’élément l’emporte sur les autres, et tous l’emportent sur la forme du type.
- Dans un bloc `relationship`, il est ignoré, avec un avertissement.

### Le cadre d’un conteneur

Les blocs d’un type qui a des enfants changent le style de sa frontière : `fill`, `stroke`, `strokeWidth`, `dashed`, `rounded` et `fontColor`. Les coins d’un cadre sont arrondis, sauf si `rounded` vaut `false`, ou si le type dessine une icône dans le coin et que `rounded` n’est pas réglé.

## Les couleurs

Ces clés acceptent une couleur :

| Où                                               | Clés                                                                            |
| ------------------------------------------------ | ------------------------------------------------------------------------------- |
| Un bloc de style                                 | `fill`, `stroke`, `fontColor`, `bodyFill`, `iconBackground`                     |
| [Un thème](your-own-themes.md#les-clés-du-thème) | `background`, `boundary`, `boundaryText`, `surface`, `dividerFill`, `labelText` |

| Écrit                                                              | Ce que c’est                                                                           |
| ------------------------------------------------------------------ | -------------------------------------------------------------------------------------- |
| `"#dae8fc"`, `"#abc"`                                              | De l’hexadécimal                                                                       |
| `"#dae8fc80"`, `"#abcd"`                                           | De l’hexadécimal avec transparence                                                     |
| `aliceblue`, `forestgreen`                                         | L’une des 148 couleurs nommées du web, en minuscules                                   |
| `none`                                                             | Pas de couleur : rien n’est dessiné                                                    |
| `rgb(…)`, `transparent`, `currentColor`, `inherit`                 | Transmis tel qu’il est écrit                                                           |
| `default`, `swimlane`, `fillColor`, `strokeColor`, `light-dark(…)` | Transmis tel qu’il est écrit : ce sont les mots que draw.io écrit dans une importation |

SVG, PNG et PDF dessinent chaque nom, et les boutons de couleur le montrent. La complétion propose les noms avec leur valeur hexadécimale.

Chacun de ces cas provoque un avertissement :

| Écrit                                                 | Ce qui se passe                                                                                                 |
| ----------------------------------------------------- | --------------------------------------------------------------------------------------------------------------- |
| Un nom dans une autre casse, `ForestGreen`            | Il se dessine quand même. L’avertissement le montre en minuscules, comme l’écrivent `print` et les importations |
| Un mot qui ne nomme aucune couleur, `forrestgreen`    | L’avertissement donne le nom que vous vouliez le plus probablement écrire : did you mean forestgreen?           |
| De l’hexadécimal sans son `#`, `"438dd5"`             | Un avertissement                                                                                                |
| Un nom après `#`, `"#Orange"`, comme l’écrit PlantUML | Un avertissement                                                                                                |
| Une couleur qui nomme une adresse, comme `url(…)`     | Elle n’est pas dessinée                                                                                         |

Un nom de couleur n’est pas une étiquette de couleur : `fill red` est `#ff0000`, tandis que `tag "red"` prend l’apparence rouge du thème (voir [Styles prédéfinis](predefined-styles.md)).

## Où vont ces instructions

`style` et `theme` sont des instructions de niveau supérieur, et `theme` peut aussi figurer dans une vue. Dans `model { … }`, ce sont des noms ordinaires.

`print` écrit d’abord les déclarations de thèmes, puis le thème choisi, puis [les déclarations de types](your-own-kinds.md), puis les blocs de style dans l’ordre, un `key value` par ligne.

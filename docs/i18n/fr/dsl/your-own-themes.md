# Vos propres thèmes

Un document déclare un thème avec un corps, et le choisit comme un thème intégré :

```
theme brand extends dark {
  background "#101418"
  fontFamily "IBM Plex Sans, sans-serif"
  style * { fill "#1e293b" }
  style person { fill "#08427b" stroke "#052e56" fontColor "#ffffff" }
  style tag "external" { fill "#444444" }
  style relationship { stroke "#9aa5b1" fontColor "#cbd5e1" }
}

theme brand
```

## Ce qu’il étend

`extends` nomme un thème intégré, un autre thème déclaré ou celui d’une bibliothèque. Sans lui, le thème part de `default`. Chaque thème ne change que ce qu’il règle.

Les bibliothèques fournissent aussi des thèmes (voir [Le manifeste](../libraries/manifest.md)). Avec `import "acme-brand@^1" as acme`, `theme acme:corporate` en choisit un et `theme mine extends acme:corporate { … }` construit dessus.

## Les clés du thème

| Clé                        | Ce qu’elle règle                                                                                              |
| -------------------------- | ------------------------------------------------------------------------------------------------------------- |
| `background`               | L’arrière-plan                                                                                                |
| `fontFamily`               | La police                                                                                                     |
| `fontSize`                 | La taille du texte là où aucune règle ne la donne. Le `fontSize` d’une règle l’emporte pour ce qu’elle touche |
| `smallFontSize`            | La taille du petit texte, comme le libellé d’une ligne                                                        |
| `boundary`, `boundaryText` | Les cadres des conteneurs et des groupes, et leur texte                                                       |
| `surface`                  | Les activations et les pointes de flèche vides                                                                |
| `dividerFill`              | Le remplissage derrière le libellé d’un séparateur dans un diagramme de séquence                              |
| `labelText`                | Les libellés hors d’une forme                                                                                 |

`background`, `boundary`, `boundaryText`, `surface`, `dividerFill` et `labelText` acceptent [une couleur](styles-and-themes.md#les-couleurs), comme les clés de couleur d’un bloc de style.

## Les règles

Tout le reste, dans un thème, ce sont des règles `style`, écrites comme celles du document :

| Règle                                                                   | Ce qu’elle met en forme                     |
| ----------------------------------------------------------------------- | ------------------------------------------- |
| `style *`                                                               | Tous les éléments                           |
| `style person`, `style uml:class`                                       | Un type, y compris celui d’une bibliothèque |
| `style tag "external"`                                                  | Une étiquette                               |
| `style relationship`                                                    | Toutes les lignes                           |
| `style relationship uml:inherits`                                       | Un type de relation                         |
| Une étiquette après `*`, un type, `relationship` ou un type de relation | Ceux d’entre eux qui ont cette étiquette    |
| `style note`                                                            | Les notes qui sont des décorations, aussi   |

Un thème sert à n’importe quel document, ses règles nomment donc des types et des étiquettes, et il colore ce que dessine le document :

| Dans une règle                                                                               | Ce qui se passe                                              |
| -------------------------------------------------------------------------------------------- | ------------------------------------------------------------ |
| L’identifiant d’un élément ou le nom d’une ligne                                             | Une erreur                                                   |
| `shape`                                                                                      | Une erreur                                                   |
| `labelAt`, ou les `align` et `verticalAlign` d’une ligne                                     | Un avertissement : la place des libellés revient au document |
| Un type que n’a aucun élément, aucune déclaration, aucune bibliothèque ni l’ensemble intégré | Un avertissement, comme dans le document                     |

Les règles d’un thème sont en retrait. Un `style` au début d’une ligne termine un thème auquel il manque son `}`, comme dans le document.

## La place de ses règles

Un thème est la couche la plus basse de l’apparence d’un dessin, et seules ses règles d’étiquette, sauf celle d’`external`, vont plus haut. [Quel style l’emporte](which-style-wins.md#où-se-placent-les-règles-dun-thème) donne l’ordre, et dit ce qu’il signifie pour un libellé hors de sa forme.

## Écritures supprimées

Avant les règles, on écrivait `node kind { … }`, `edge` et `edgeText`. Chacun est une erreur, qui dit quelle règle écrire :

| Avant                 | Écrivez                              |
| --------------------- | ------------------------------------ |
| `node default { … }`  | `style * { … }`                      |
| `node external { … }` | `style tag "external" { … }`         |
| `node person { … }`   | `style person { … }`                 |
| `edge`                | `style relationship { stroke … }`    |
| `edgeText`            | `style relationship { fontColor … }` |

## Ce qui est signalé

| Écrit                            | Ce qui se passe  |
| -------------------------------- | ---------------- |
| Une clé inconnue                 | Un avertissement |
| Un thème inconnu après `extends` | Un avertissement |
| Un nom déclaré deux fois         | Une erreur       |
| Le nom d’un thème intégré        | Une erreur       |
| Un cycle d’`extends`             | Une erreur       |

Un thème qui ne peut pas être résolu se dessine comme `default`.

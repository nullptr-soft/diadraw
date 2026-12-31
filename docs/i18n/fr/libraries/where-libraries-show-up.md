# Où apparaissent les bibliothèques

Les bibliothèques d’un document servent partout où le document est lu.

| Où                    | Ce qu’y font les bibliothèques                                                                         |
| --------------------- | ------------------------------------------------------------------------------------------------------ |
| La CLI                | `render` et `check` trouvent les bibliothèques du document ; `render` les dessine                      |
| Le serveur de langage | Complète les noms d’une bibliothèque, et avertit d’un nom que la bibliothèque n’a pas                  |
| L’éditeur web         | **Add shape** liste les types, les formes et les fragments des bibliothèques intégrées                 |
| Une vue               | `notation alias:name` dessine autrement les types de la bibliothèque                                   |
| Un document, une vue  | `theme alias:name` choisit un thème de la bibliothèque                                                 |
| Le moteur de rendu    | Dessine les formes, les types et les types de relations d’une bibliothèque que lui donne l’application |

## Le serveur de langage

La complétion propose ce que contiennent les bibliothèques du document :

| Après                                 | Elle propose                                                          |
| ------------------------------------- | --------------------------------------------------------------------- |
| `import "`                            | Les noms des bibliothèques                                            |
| `shape`                               | Les formes des bibliothèques                                          |
| Un alias et son deux-points           | Les noms de cette bibliothèque                                        |
| `=`                                   | Les types des bibliothèques                                           |
| `-[`                                  | Les types de relations des bibliothèques                              |
| Une nouvelle ligne dans `model { … }` | Les fragments à insérer, avec leurs paramètres comme champs à remplir |
| `notation`                            | Les notations des bibliothèques                                       |
| `theme`                               | Les thèmes des bibliothèques                                          |

Un endroit qui aurait plus de 400 noms à proposer liste à la place l’alias de chaque bibliothèque et son deux-points. Les noms viennent dès que vous tapez quelque chose.

Une bibliothèque manquante, une forme inconnue et un type inconnu sont des avertissements. De même une notation et un thème que la bibliothèque n’a pas, que `diadraw check` et `diadraw render` signalent aussi.

## L’éditeur web

**Add shape** ouvre une liste des types intégrés et des types, formes, formes composites et fragments de chaque bibliothèque intégrée. Son champ de recherche les parcourt tous, par nom et par mot-clé. [Ajouter un symbole](../guide/flowcharts.md#ajouter-un-symbole) montre cette liste.

| Vous cliquez sur | Ce que cela écrit                                         |
| ---------------- | --------------------------------------------------------- |
| Une forme        | Un élément, et un bloc de style qui lui donne cette forme |
| Un type          | Un élément de ce type                                     |
| Un fragment      | Le texte du fragment, à la fin du modèle                  |

Le premier ajout tiré d’une bibliothèque écrit aussi l’`import` de celle-ci. L’annulation retire l’ajout en une étape, et l’`import` en une seconde.

### L’ordre dans la liste d’une bibliothèque

**Add shape** liste le contenu d’une bibliothèque par catégorie. L’ordre dépend de ce qui n’est pas un type : les formes, les formes composites et les fragments.

| Ce qui n’est pas un type                                     | L’ordre                                                                                |
| ------------------------------------------------------------ | -------------------------------------------------------------------------------------- |
| Tout est dans des catégories qui contiennent aussi des types | Les catégories dans l’ordre où le `kinds` du manifeste les nomme pour la première fois |
| Quelque chose est dans une catégorie sans type               | L’ordre du moteur : d’abord les formes, puis les types                                 |

Dans le premier cas, chaque catégorie liste ses types dans l’ordre du manifeste, puis le reste.

## Notations et thèmes

Une vue choisit une notation de bibliothèque avec `notation alias:name`. Un document ou une vue choisit un thème de bibliothèque avec `theme alias:name`. L’application web, l’application de bureau et l’extension VS Code proposent les notations dans le panneau du thème et des styles, sous **This view's notation**.

## Dans un programme

[Le code de DiaDraw](../guide/code.md#les-bibliothèques-en-c) liste ce qu’un programme qui appelle le moteur demande à une bibliothèque.

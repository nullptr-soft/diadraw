# Notations

Certains diagrammes ont plusieurs dessins pour une même chose : un modèle ER peut se dessiner avec des pattes de corbeau, à la manière de Chen ou en IDEF1X. Une bibliothèque qui en propose plusieurs les déclare (les `notations` de son manifeste, voir [Les notations dans le manifeste](../libraries/notations.md)) et dessine par défaut ses types à sa façon. Une vue en choisit une autre avec `notation alias:name` :

```
import "er"

view lecture {
  include *
  notation er:chen
}
```

## Ce que change une notation

La notation change la façon dont les types d’éléments et de relations de la bibliothèque sont dessinés dans cette vue : la forme, la taille, les clés de style, et si les multiplicités d’une ligne sont des pattes de corbeau ou du texte. Elle ne change jamais ce que dit le modèle ; deux vues d’un même modèle peuvent donc utiliser deux notations.

Les types des autres bibliothèques et les types intégrés sont dessinés comme d’habitude. Sans `notation`, une vue dessine à la façon de la bibliothèque. Les éditeurs proposent les notations des bibliothèques du document dans une liste de choix pour la vue courante.

## Des éléments dessinés à d’autres endroits

Certaines notations dessinent aussi des éléments du modèle à d’autres endroits :

| Notation             | Ce qu’elle dessine à un autre endroit                                                                                                                                                                           |
| -------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `er:chen`            | Les attributs comme des ovales autour de leur entité, reliés à elle, et une ligne entre deux entités comme un losange entre elles                                                                               |
| `er:idef1x`          | Les attributs de clé d’une entité en premier, au-dessus d’un trait                                                                                                                                              |
| `er:barker`          | Un sous-type à l’intérieur d’un supertype sans attributs, sans ensemble de catégories                                                                                                                           |
| `uml:interfacelists` | Les interfaces qu’un composant fournit et requiert comme [deux listes de noms dans son bloc](provided-and-required-interfaces.md#les-interfaces-sous-forme-de-listes), à la place des boules et des réceptacles |

Le document, le plan et le panneau Properties gardent le modèle tel qu’il est écrit. Le canevas ne déplace pas un bloc que seule la notation dessine, comme un losange de Chen.

L’exportation draw.io écrit ces vues avec le dessin propre à la bibliothèque, car ses cellules sont les éléments et les lignes du modèle. Elle le signale par un message ([Ce que seule une notation dessine](../libraries/notation-drawings.md#lexportation-drawio)).

### Les sous-types de Barker qui restent des lignes

Dans `er:barker`, un supertype avec des attributs garde son tableau. Une ligne de sous-type reste une ligne dans les cas suivants, et son ensemble est alors dessiné avec toutes ses lignes :

| La ligne de sous-type                          | C’est-à-dire                                                                                                                                                                             |
| ---------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Montre quelque chose qui lui est propre        | Un libellé, un classificateur, une étiquette, son propre style, une clause d’extrémité, un bloc de style qui la nomme, un élément `on` elle, ou une ligne qui en part ou y arrive        |
| Ne peut pas entrer dans son supertype          | Son sous-type est dans un conteneur où le supertype ne se trouve pas, contient déjà le supertype, a plus d’une ligne vers un supertype, ou fait partie d’un cycle de lignes de sous-type |
| A une ligne à une extrémité                    | Elle part d’une ligne ou se termine sur une ligne                                                                                                                                        |
| Est dans un ensemble dont autre chose a besoin | L’ensemble a un élément `on` lui ou dedans, une ligne qui en part ou y arrive, ou une autre de ses lignes qui reste dessinée                                                             |

## Ce qui est signalé

Une notation est toujours précédée de l’alias de la bibliothèque, comme ses types et ses thèmes. Une vue n’a qu’un `notation`.

| Écrit                                    | Ce qui est signalé                                                                              |
| ---------------------------------------- | ----------------------------------------------------------------------------------------------- |
| Un nom seul, comme dans `notation chen`  | Une erreur qui montre l’écriture correcte                                                       |
| Un alias qu’aucun `import` ne déclare    | Un avertissement                                                                                |
| Une notation que la bibliothèque n’a pas | Un avertissement de `diadraw check`, de `diadraw render`, du serveur de langage et de l’éditeur |
| Un second `notation` dans une vue        | Un avertissement, et le dernier l’emporte                                                       |

Une vue dont l’alias ou la notation est inconnu dessine à la façon de la bibliothèque. Avec un second `notation`, celui que la bibliothèque n’a pas ne compte pas comme le dernier : après `notation er:chen`, un `notation er:chan` laisse la vue dessinée à la manière de Chen.

## La vérification de la notation

La [vérification de la notation](../guide/notation-check.md) ne lit le `notation` d’une vue que pour départager les bibliothèques dont la vue dessine le plus de blocs.

## Ce qu’écrit l’importation draw.io

| Une page dessinée avec                                                    | Reçoit               |
| ------------------------------------------------------------------------- | -------------------- |
| Les losanges et les ovales de Chen ou les cercles de spécialisation d’EER | `notation er:chen`   |
| Les sous-types imbriqués de Barker                                        | `notation er:barker` |

L’importation écrit cette ligne quand rien sur la page n’appartient à une autre notation (voir [Les diagrammes ER et draw.io](../libraries/er-drawio.md)). Un ovale de Chen garde sa place dans draw.io sous forme de `pin`, et un cercle EER est un ensemble de catégories (voir [Ensembles de catégories et arcs exclusifs](category-sets-and-exclusive-arcs.md)).

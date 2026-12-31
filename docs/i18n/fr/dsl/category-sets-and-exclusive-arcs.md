# Ensembles de catégories et arcs exclusifs

Deux formes sont dessinées à partir des lignes qui sont [`in`](belonging-to-groups.md) elles, plutôt qu’autour d’éléments : un ensemble de catégories et un arc exclusif. Les `er:category` et `er:arc` de la bibliothèque er sont dessinés ainsi, et les types propres à un document peuvent l’être aussi :

```
kind specialization = group { shape category }
kind exclusive = group { shape arc }

model {
  customer = system "Customer"
  individual = system "Person"
  company = system "Company"
  byKind = specialization "kind"
  individual -> customer "P" in byKind
  company -> customer "C" in byKind

  account = system "Account"
  owner = exclusive "owner"
  account -> individual "held by" in owner
  account -> company "held by" in owner
}
```

## Un ensemble de catégories

Un **ensemble de catégories** (`category`) est un cercle entre l’élément que ses lignes ont en commun et leurs autres extrémités :

| Les lignes ont en commun                                                                              | Ce qui est dessiné                                                                       |
| ----------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------- |
| Leur cible, une spécialisation : `individual -> customer`                                             | Le supertype au-dessus du cercle, et les sous-types en dessous                           |
| Leur source, une union (la catégorie d’EER) : `vehicleOwner -> individual`, `vehicleOwner -> company` | Les supertypes au-dessus du cercle, l’unique sous-type en dessous, et `∪` dans le cercle |

Chaque ligne va du cercle à son autre extrémité, et une ligne, la tige, joint le cercle à l’élément commun. L’élément commun est celui sur lequel se terminent le plus de lignes de l’ensemble, une cible passant avant une source.

| Quand                                                          | Ce qui est dessiné                                                     |
| -------------------------------------------------------------- | ---------------------------------------------------------------------- |
| Une ligne de l’ensemble ne se termine pas sur l’élément commun | Cette ligne seule, avec un avertissement                               |
| L’ensemble n’a pas de ligne                                    | L’ensemble seul, avec un avertissement                                 |
| La vue laisse de côté l’élément commun                         | Pas de tige, et les lignes de l’ensemble vont comme elles sont écrites |

### Disjoint, chevauchant et complet

Le cercle montre `d` pour un ensemble disjoint et `o` pour un ensemble chevauchant, et la tige est double quand l’ensemble est complet. Ce sont les faits `overlap` et `complete` que déclare le type de l’ensemble, comme le fait `er:category` de la bibliothèque er :

```
byKind = er:category "kind" complete true overlap overlapping   // draws o and a double stem
```

- Un fait qui n’est pas écrit prend la valeur par défaut du type, disjoint et partiel pour `er:category`.
- Un type qui ne déclare aucun des deux dessine `d` et une tige simple quoi que dise l’ensemble, avec un avertissement : il n’a pas un tel fait.
- Le type d’un document construit sur `group` avec `shape category` est de cette sorte. Pour avoir les marques, construisez-le sur `er:category`.
- Le nom de l’ensemble, son discriminateur, est écrit à côté du cercle. Le libellé d’une ligne est la valeur du discriminateur pour son sous-type.

## Un arc exclusif

Un **arc exclusif** (`arc`) est dessiné en travers de ses lignes, près de l’élément sur lequel elles se terminent toutes, avec un point sur chacune : pour chaque instance, une seule des lignes est valable. Il ne prend pas de place dans la disposition, et son nom n’est pas dessiné.

Un arc dont les lignes n’ont aucun élément en commun, ou qui n’a qu’une ligne, n’est pas dessiné, avec un avertissement.

## Les deux contiennent des lignes

| Écrit                                                                                     | Ce qui se passe                                                                   |
| ----------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------- |
| Une ligne qui se termine sur un arc                                                       | Un avertissement                                                                  |
| Une ligne `in` l’ensemble sur lequel elle se termine                                      | Un avertissement                                                                  |
| Un élément à l’intérieur d’un `er:category` ou d’un `er:arc`, ou `in` celui-ci            | Une erreur : ils ne peuvent pas contenir d’autres éléments                        |
| De même, pour votre propre type construit sur une autre base et qui a l’une de ces formes | Un avertissement. S’il contient des éléments, il est dessiné comme leur conteneur |

## Rangées, ports et connecteurs

- Une ligne d’un ensemble peut se terminer sur une rangée ou un port. La tige se termine alors du côté du tableau où se trouve cette rangée, ou au port.
- Une ligne d’un ensemble dessinée avec `connector` atteint le cercle par son connecteur à l’extrémité que les lignes de l’ensemble ont en commun.

## Dans une vue fixe

Dans une vue `fixed`, une ligne d’un ensemble est tracée jusqu’au cercle ou depuis lui. Le `to NX, NY` d’un `route` sur une telle ligne est donc relatif au cadre du cercle. Dans une union, dont les lignes partent du cercle, c’est le `from EX, EY` du tracé.

La tige est dessinée droite.

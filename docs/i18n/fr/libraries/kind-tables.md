# Tableaux, rangées, ensembles de catégories et arcs

Quatre formes de base dessinent les éléments d’un type à partir de ce qu’ils contiennent, ou de leurs lignes. La bibliothèque `er` utilise les quatre.

| Un type sur la forme de base | Est dessiné comme                                                             | Dans la bibliothèque `er`               |
| ---------------------------- | ----------------------------------------------------------------------------- | --------------------------------------- |
| `table`                      | Un tableau : son nom dans un en-tête, et ses enfants en rangées               | `entity`, `relationship`, `associative` |
| `row`                        | Une rangée d’un tableau                                                       | `attribute`                             |
| `category`                   | Un cercle entre l’élément que ses lignes partagent et leurs autres extrémités | `category`                              |
| `arc`                        | Un arc en travers de ses lignes, près de l’élément qu’elles partagent         | `arc`                                   |

## Tableaux

Un type sur `table` dessine un élément comme un tableau quand tous ses enfants se dessinent comme des `row`. Le nom va dans un en-tête, et chaque enfant en dessous, en rangée. La disposition ne place pas une rangée comme un bloc à part.

| Ce que contient le tableau                        | Comment il est dessiné                       |
| ------------------------------------------------- | -------------------------------------------- |
| Des rangées, et des ports sur le tableau lui-même | Comme un tableau : un tel port ne compte pas |
| Tout autre enfant, ou un port sur une rangée      | Comme un conteneur ordinaire                 |

## Rangées

Un type sur `row` est une telle rangée : son nom sur une ligne, ses classificateurs à droite et une colonne pour ses marques.

- Les enfants d’une rangée sont des rangées du même tableau, en retrait.
- Une ligne écrite vers une rangée quitte le tableau par le côté, à la hauteur de cette rangée, même quand elle se dessine en connecteurs.

### Marques

`marks` dit ce qu’une rangée montre pour un fait qu’elle indique.

| La marque                                 | Une rangée qui indique | Montre                   |
| ----------------------------------------- | ---------------------- | ------------------------ |
| `"key": { "text": "PK" }`                 | `key`                  | `PK`                     |
| `"alternate": {}`, une marque sans `text` | `alternate "AK1"`      | La valeur du fait, `AK1` |

Une notation peut mettre les rangées de clé d’un tableau en premier, au-dessus d’un trait : voyez `keyArea` dans [Ce que seule une notation dessine](notation-drawings.md#la-zone-de-clé-didef1x).

### Pas de compartiments

Ni un tableau ni une rangée ne prend de lignes de compartiment. Les rangées d’un tableau, et celles qui sont en retrait sous une rangée, sont des éléments à l’intérieur. Un compartiment sur un tel type est donc un avertissement, et une ligne dedans une erreur.

## Ensembles de catégories

Un type sur `category` se dessine à partir des lignes qui nomment son élément dans `in`, comme un cercle entre l’élément qu’elles partagent et leurs autres extrémités : voyez [Ensembles de catégories et arcs exclusifs](../dsl/category-sets-and-exclusive-arcs.md).

Le cercle prend ses marques dans les faits que déclare le type, tels qu’ils sont écrits ou par défaut :

| Le fait                     | Ce que montre le cercle |
| --------------------------- | ----------------------- |
| `overlap` est `overlapping` | `o`                     |
| `overlap` est autre chose   | `d`                     |
| `complete` est `true`       | Une tige double         |

Un type qui ne déclare aucun des deux faits dessine `d` et une tige simple.

## Arcs exclusifs

Un type sur `arc` se dessine en travers de ses lignes, près de l’élément qu’elles partagent, et ne prend pas de place dans la disposition.

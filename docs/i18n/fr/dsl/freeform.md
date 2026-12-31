# Diagrammes libres

Les diagrammes dessinés à la main (ou importés de draw.io) gardent leur géométrie dans le texte, et l’apparence de chaque élément et de chaque ligne est un bloc `style` qui le nomme :

```
style a { fill "#dae8fc" stroke "#6c8ebf" rounded true }
style b { shape rhombus }
style check { endArrow open dashed true edgeStyle orthogonalEdgeStyle }

model {
  a = process "Billing" prop "owner" "Ann"
  b = decision "Paid?"
  check = a -> b "check"
}

view page1 {
  include *
  layout fixed
  pin a at 40, 40 size 120, 60
  pin b at 240, 30 size 100, 80
  route check via 200, 70 200, 70 from 1, 0.5 to 0, 0.5
}
```

| Sujet                                                                            | Voir                                                 |
| -------------------------------------------------------------------------------- | ---------------------------------------------------- |
| Les clés de l’apparence d’un élément                                             | [Clés de style des éléments](element-style-keys.md)  |
| Les clés de l’apparence d’une ligne, de ses extrémités et de son libellé         | [Clés de style des lignes](line-style-keys.md)       |
| Ce qu’accepte `shape`                                                            | [Formes de base](base-shapes.md)                     |
| Les points de pli et les extrémités d’une ligne, et les lignes sur une même voie | [Tracés](routes.md)                                  |
| Le thème `drawio`, et ce qu’écrit une importation                                | [Diagrammes importés de draw.io](drawio-diagrams.md) |

## Une apparence va dans un bloc de style

Une apparence va dans un bloc de style, jamais sur la déclaration :

| Sur une déclaration                     | Ce qui en résulte                                                                                     |
| --------------------------------------- | ----------------------------------------------------------------------------------------------------- |
| `shape …` sur un élément                | Une erreur qui montre le bloc à écrire                                                                |
| `style "…"` sur un élément ou une ligne | Une erreur qui montre le bloc à écrire, à partir des parties `key=value` ou `key: value` de la chaîne |
| `shape …` sur une ligne                 | Un avertissement, et l’entrée est ignorée                                                             |

Le bloc donne le `fillColor` de draw.io sous la clé `fill`, et laisse de côté les clés que DiaDraw ne dessine pas.

- Un bloc nomme un élément par son identifiant : `style shop.db { shape cylinder }`.
- Un bloc nomme une ligne par son nom, une ligne en a donc besoin d’un (`check = a -> b`) avant de pouvoir avoir une apparence à elle.
- Le canevas et le panneau Properties écrivent ces blocs.
- Renommer ou supprimer l’élément ou la ligne emporte son bloc.

## Propriétés

`prop "key" "value"` enregistre une propriété quelconque, et peut être répété. Les lignes de compartiment et les extrémités d’une ligne ont leurs propres clauses (voir [Compartiments](compartments-and-ends.md) et [Les extrémités d’une relation](relationship-ends.md)).

## Une vue fixe

`layout fixed` garde exactement chaque `pin … at X, Y size W, H`.

- Dans un conteneur, le point se compte depuis le coin de celui-ci (voir [Les épingles dans un conteneur](pins-inside-a-container.md)).
- Les éléments non épinglés s’alignent dessous, chacun dans son conteneur.
- Le nom d’un conteneur s’écarte d’un enfant épinglé par-dessus, le long de son en-tête ou sous ses enfants.

Un `route` règle les points de pli d’une ligne et les endroits où elle quitte ses blocs et y entre : voir [Tracés](routes.md).

Sur le canevas d’une vue fixe, déplacer ou redimensionner un bloc réécrit son `pin … at … size`. Faire glisser les points de pli d’une ligne, ou ses extrémités le long des bordures de leurs blocs, réécrit son `route` (voir [Dessiner à la main dans les vues fixes](../guide/fixed-views.md)).

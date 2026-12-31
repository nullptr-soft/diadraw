# Déplacer des blocs

Faites glisser un bloc pour le déplacer. Il reste là où vous le relâchez, dans chaque vue, quelle que soit sa disposition. Le relâcher écrit une ligne de texte dans la vue :

```
view main {
  include *
  pin db at 262, 246
}
```

Cette ligne n’appartient qu’à cette vue, comme un `size` ou un `rotate` : le même élément peut donc être à des endroits différents dans des vues différentes. Faites glisser le bloc de nouveau et sa ligne change.

Ce qu’écrit un glissement dépend de ce que vous faites glisser, et où :

| Vous faites glisser                                         | Cela écrit                                                                                         |
| ----------------------------------------------------------- | -------------------------------------------------------------------------------------------------- |
| Un bloc                                                     | `pin … at`, là où vous le relâchez                                                                 |
| Un bloc, avec Option (Alt) enfoncée                         | `order`, `align` ou `pin`, [selon ses voisins](#placer-par-rapport-aux-voisins)                    |
| Plusieurs blocs sélectionnés                                | Un `pin … at` [pour chacun d’eux](#sélectionner-et-déplacer-plusieurs-blocs)                       |
| Un bloc sur un autre bloc, ou hors de celui qui le contient | Rien dans la vue : le bloc [change de conteneur](#déplacer-un-bloc-dans-un-conteneur) dans `model` |

Pendant le glissement, un libellé au-dessus du bloc dit ce qui serait écrit si vous le relâchiez, comme `at 262, 246`. Le bloc s’aligne aussi sur les blocs qui l’entourent, et des [guides](alignment-guides.md) montrent sur quoi.

Dans une disposition automatique, l’algorithme arrange toujours les autres blocs. Tout bloc sur lequel tombe celui que vous déplacez est écarté, et les lignes qui le touchent sont retracées. Un bloc qui a son propre `pin … at` n’est jamais écarté : deux blocs épinglés peuvent donc se chevaucher.

Dans un conteneur, le point se compte à partir de son coin supérieur gauche :

```
view main {
  include *
  pin shop at 200, 100
  pin shop.web at 40, 60
}
```

Ici, `web` est à 40 du côté gauche de `shop` et à 60 au-dessous de son bord supérieur. Déplacer `shop` emmène `web` et ne change que la ligne de `shop`.

Dans un [conteneur pivoté](resize-and-rotate.md#faire-pivoter-un-conteneur), le bloc suit aussi le pointeur. Son `pin` dit où il est avant la rotation.

## Placer par rapport aux voisins

Maintenez Option (Alt sous Windows et Linux) pendant le glissement pour placer le bloc par rapport aux autres. L’endroit où il arrive décide de ce qui est écrit :

| Où le bloc arrive                                                                             | Ce qu’elle écrit                                                                          | Le libellé pendant le glissement    |
| --------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------- | ----------------------------------- |
| À une autre place dans sa rangée                                                              | `order`, avec les blocs qu’il a dépassés et celui à côté duquel il se trouve maintenant   | `order API, Cache, Orders, Web app` |
| Au-delà de tous les blocs de son conteneur, dans le sens de la vue, dans une vue `layered`    | `pin db first`, ou `pin db last`                                                          | `first layer`, `last layer`         |
| Aligné sur un autre bloc, à 14 pixels près, dans sa rangée et son conteneur                   | `align api db`                                                                            | `align with layer of API`           |
| Aligné sur un autre bloc, à 14 pixels près, dans le sens de la vue ou dans un autre conteneur | `align api db horizontally`, ou `vertically`                                              | `align with row of API`             |
| Partout ailleurs                                                                              | `pin db right of api`, ou `left of`, `above`, `below`, par rapport au bloc le plus proche | `right of API`                      |

Faire glisser le `cache` de `api db web cache` entre `api` et `db` écrit `order api cache db web`.

Relâcher `db` au-dessus de la première rangée d’une vue qui descend écrit `pin db first`. Un glissement ultérieur qui le place autrement le retire de cette ligne, et les autres blocs qu’elle nomme restent épinglés.

Quand la ligne choisit le bloc par une étiquette (`pin tag "db" last`), le glissement écrit les noms des autres à la place de l’étiquette.

Ces lignes gardent leur sens quand la disposition change : elles conviennent donc aux diagrammes qui grandissent. Si la ligne est déjà vraie, par exemple pour deux blocs qui partagent déjà une rangée, le bloc reste là où la disposition l’avait mis.

Dans une [vue `layout fixed`](fixed-views.md), le relâchement écrit toujours `pin … at`, avec ou sans Option.

### Ce qui compte comme une rangée

- La rangée est la bande que le bloc couvrait avant le glissement. Dans une vue orientée sur le côté, c’est une colonne.
- Ses blocs sont les autres que la disposition place avec lui : ceux du même conteneur ou du même groupe, et des mêmes couloirs.
- Les dispositions radial et force n’ont pas de rangées : le glissement y écrit donc `align` ou `pin`.

### Ce qu’un glissement qui écrit `order` fait aux autres lignes

Un glissement qui écrit `order` garde les lignes encore vraies, et retire le bloc de celles qui disaient où il était :

| Une ligne qui nomme le bloc                                            | Après le glissement |
| ---------------------------------------------------------------------- | ------------------- |
| Un `pin` au-dessus ou au-dessous (à côté, quand la vue va sur le côté) | Reste               |
| Un `align` le long de la rangée                                        | Reste               |
| Un `align` en travers de la rangée                                     | Perd le bloc        |
| Un `order` écrit auparavant                                            | Perd le bloc        |

Une ligne à laquelle il ne reste qu’un nom disparaît.

Le bloc retourne dans la dernière de ces lignes `order`, au lieu d’une nouvelle, quand ses nouveaux voisins y sont encore côte à côte. Faire glisser `db` entre `api` et `web` change `order api web cache db` en `order api db web cache`.

Le libellé affiché pendant le glissement est la ligne seule, avant qu’elle entre dans une autre.

### Quand un déplacement contredit une autre ligne

Tout autre déplacement que ne permet pas un ancien `align`, `order` ou `pin` à côté d’un bloc retire le bloc de cette ligne, dans la même modification. Faire glisser `b` loin au-delà des autres change `order a b c` en `order a c`. Une ancienne ligne qui peut encore être respectée reste telle quelle.

## Choisir une couche depuis le menu

Dans une vue [`layered`](layouts.md#layered), **Diagram › Layer** dit où vont les blocs sélectionnés, sans glissement. Un clic droit sur un bloc donne le même menu, et dans VS Code c’est **Layer…**.

| Commande                             | Ce qu’elle écrit        | Rôle                                                                                  |
| ------------------------------------ | ----------------------- | ------------------------------------------------------------------------------------- |
| **First layer**                      | `pin a b first`         | Met les blocs dans la première rangée, ou colonne, de leur conteneur                  |
| **Last layer**                       | `pin a b last`          | Les met dans la dernière                                                              |
| **Same layer**                       | `align a b`             | Met deux blocs ou plus dans une même rangée ou colonne                                |
| **Every “db” in the first layer**, … | `pin tag "db" first`, … | La même chose pour chaque bloc qui porte une étiquette commune aux blocs sélectionnés |

- Une coche marque ce que la vue dit déjà. Le choisir de nouveau l’annule.
- Une ancienne ligne qui dit autre chose, comme un `pin … at` ou l’autre extrémité, perd ces blocs dans la même modification, et un seul Undo la rétablit.
- Quand la disposition ne peut pas le faire avec les lignes qui restent, la commande le dit et ne change rien.
- Des blocs de conteneurs différents n’ont aucune couche en commun : **Same layer** est donc désactivé pour eux.

**Diagram › Let the layout place it** fait l’inverse : la commande retire les blocs sélectionnés de tout `pin`, `align` et `order` de la vue, pour que la disposition les mette où elle le juge préférable. Elle fonctionne dans toute disposition sauf `fixed` et `sequence`. Les blocs épinglés à côté de l’un d’eux restent à côté de lui.

## Sélectionner et déplacer plusieurs blocs

| Pour                                                         | Faites ceci                                                            |
| ------------------------------------------------------------ | ---------------------------------------------------------------------- |
| Sélectionner un bloc                                         | Cliquez dessus                                                         |
| Ajouter un bloc ou une ligne à la sélection, ou l’en retirer | Cliquez dessus avec Maj, ou avec Command (Ctrl sous Windows et Linux)  |
| Sélectionner une zone                                        | Appuyez sur une partie vide du canevas et tracez un cadre de sélection |
| Ajouter une zone à la sélection                              | Maintenez Maj, ou Command (Ctrl), pendant que vous tracez le cadre     |
| Tout sélectionner dans la vue                                | Command-A (Ctrl-A sous Windows et Linux), sur le canevas               |
| Annuler la sélection                                         | Échap, ou un clic sur une partie vide du canevas                       |
| Sélectionner un seul de plusieurs blocs sélectionnés         | Cliquez dessus sans le faire glisser                                   |

Un cadre de sélection prend tout ce qui est entièrement à l’intérieur, blocs et lignes. Appuyer dans un conteneur sélectionne le conteneur au lieu de commencer un cadre : commencez-le donc à l’extérieur, ou sélectionnez ses blocs avec Maj-clic.

Faites glisser l’un des blocs sélectionnés et ils se déplacent tous ensemble. Le contour de chacun montre où il arrivera.

Relâcher écrit une ligne `pin … at` pour chaque bloc, en une seule modification : un seul Undo les remet donc tous en place. Un bloc à l’intérieur d’un autre bloc sélectionné le suit et n’a pas besoin de ligne :

```
view main {
  include *
  pin api at 262, 120
  pin db at 262, 246
}
```

- Plusieurs blocs arrivent toujours là où vous les relâchez : Option (Alt) ne les place pas par rapport à leurs voisins.
- Dans une vue `layout fixed`, une ligne dont les deux extrémités se déplacent garde sa forme, car ses points de pli se déplacent avec elle.
- Suppr (ou Retour arrière) retire du fichier tout ce qui est sélectionné. [**Remove from this view**](what-a-view-shows.md#retirer-une-forme-dune-seule-vue) ne le retire que de cette vue.
- ⌘G (Ctrl+G sous Windows et Linux) [les met dans un groupe](grouping.md).

## Déplacer un bloc dans un conteneur

Faites glisser un bloc sur un autre et relâchez avec le pointeur à l’intérieur de celui-ci : le bloc y entre. L’autre peut déjà contenir des blocs, ou encore aucun, ce qui en fait un conteneur.

Faites glisser un bloc hors du conteneur où il est dessiné, sur une partie vide du canevas, et il en sort, vers le conteneur qui entoure celui-là ou vers le niveau supérieur. Le cadre d’un [groupe](grouping.md#faire-entrer-ou-sortir-une-forme) fonctionne de la même façon.

Pendant le glissement, le bloc où il entrerait est entouré d’un contour, et le libellé dit `into Shop` ou `out of Shop`. Quand des blocs sont imbriqués, c’est le plus petit sous le pointeur qui compte.

### Ce qui change dans le texte

La déclaration se déplace dans le texte, à la fin de son nouveau conteneur. Le commentaire au bout de sa ligne et les commentaires juste au-dessus la suivent, ainsi que ce que contient le bloc. Tout ce qui le nomme suit son nouvel identifiant :

```diadraw example
model {
  shop = system "Shop" {
    db = database "Orders"
  }
  edge = system "Edge" {
    cdn = container "CDN"
    web = container "Web app"  // the storefront
  }
  edge.web -> shop.db "writes"
}
```

Ici, `web` est passé de `shop` à `edge`. `shop.web` est devenu `edge.web` dans la ligne, dans le `route` de chaque vue et dans toute autre référence. Undo le remet en place.

Le nom du bloc peut masquer un autre élément pour une ligne écrite dans le nouveau conteneur : un `web` y désignait le `web` du niveau supérieur. Cette ligne nomme alors l’autre depuis le niveau supérieur, avec `.web`.

### Où le bloc est placé

La disposition place le bloc dans son nouveau conteneur, avec ou sans Option (Alt) : aucun `pin` n’est donc écrit. Ce qui le plaçait auparavant disparaît, dans chaque vue qui dessinait le bloc là où il était :

- son propre `pin` ; dans une vue `layout fixed`, la taille qu’avait le `pin` reste, sous forme de `size`
- un `pin` entre lui, ou quelque chose à l’intérieur, et un bloc qu’il a quitté
- son nom dans un `align` ou un `order`
- dans une vue `layout fixed`, les points de pli des lignes entre ce qu’il contient

Ses `size` et `rotate` restent, comme les positions épinglées de ce qu’il contient, qui se comptent à partir de son propre coin. Faites-le glisser de nouveau dans le conteneur pour l’y placer.

Une vue de séquence garde l’ordre de ses lignes de vie. La vue `layout fixed` dans laquelle vous relâchez le bloc l’épingle là où vous l’avez relâché.

### Ce qui n’accueille rien

| Vous relâchez sur                                                                                                                      | Ce qui se passe                                      |
| -------------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------- |
| Une personne, une décision, un acteur UML ou un autre élément [qui ne peut pas en contenir](../dsl/what-can-contain-other-elements.md) | Le bloc va dans le conteneur qui entoure cet élément |
| Un port, un tableau ou une de ses lignes, un ornement, ou un bloc dessiné sur le bord d’un autre                                       | Rien n’y entre                                       |

Sur le cadre d’un groupe, le bloc entre [dans ce groupe](grouping.md#faire-entrer-ou-sortir-une-forme).

### Quand un bloc garde son conteneur

| Le glissement                                                                           | Ce qui se passe                                                                    |
| --------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------- |
| Un bloc dans lui-même, ou dans un bloc qu’il contient                                   | Impossible                                                                         |
| Un bloc dans un conteneur qui a déjà un bloc, une ligne nommée ou un scénario de ce nom | Refusé : changez d’abord son identifiant                                           |
| Un bloc qui contient un scénario que nomme une vue                                      | Refusé, car le texte ne peut pas être modifié sur place. Déplacez-le dans le texte |
| Un port, une ligne de tableau, un ornement ou un bloc dessiné sur le bord d’un autre    | Il se déplace seulement                                                            |
| Plusieurs blocs sélectionnés                                                            | Ils se déplacent ensemble et gardent leurs conteneurs                              |
| N’importe quel bloc dans une vue de séquence                                            | Il ne change pas de conteneur                                                      |

Quand un déplacement est refusé, la ligne d’état dit pourquoi.

## Changer l’ordre dans le texte

Là où les indications de la vue et les lignes laissent un choix, une disposition place les formes dans l’ordre où le texte les déclare. Il en va de même des lignes d’un tableau, des couloirs d’un pool et des ports d’un même côté d’une forme.

Pour changer cet ordre, sélectionnez un élément, puis au choix :

- Choisissez **Move up** ou **Move down** dans **Edit › Order** ou dans le menu du canevas.
- Appuyez sur Alt+↑ ou Alt+↓ (⌥↑ et ⌥↓ sur Mac).

Les lignes de l’élément passent devant celles du précédent, ou après celles du suivant, avec leurs commentaires et tout ce que contient son `{ … }` :

```
model {
  // Takes the orders.
  api = container "API"
  db = database "Orders"
}
```

Avec `db` monté d’un cran :

```
model {
  db = database "Orders"
  // Takes the orders.
  api = container "API"
}
```

Il dépasse le plus proche de ceux que cette vue dessine à côté de lui : dans le même conteneur, le même groupe et le même couloir, et pour un port du même côté. Tout le reste du texte reste où il est.

Les lignes propres à la vue, comme `pin`, `align` et `order`, restent et disent où est une forme, quel que soit l’ordre. Les deux ne peuvent se contredire que dans une vue `fixed`, car les formes sans `pin` y sont en rangée dans l’ordre du texte. Une ligne que contredit le nouvel ordre est alors retirée.

Undo rétablit tout.

Ce que vous voyez dépend de la vue :

| Dans                     | Le nouvel ordre se voit par                                                          |
| ------------------------ | ------------------------------------------------------------------------------------ |
| Une vue `layered`        | Sa place dans sa couche, quand cela n’ajoute pas de croisements                      |
| Un `tree`                | L’ordre des racines. Les enfants suivent l’ordre de leurs lignes                     |
| Un `grid`                | La case suivante                                                                     |
| Une vue `fixed`          | Laquelle de deux formes qui se chevauchent est au-dessus : la dernière dans le texte |
| Un tableau, un pool      | L’ordre des lignes du tableau et des couloirs                                        |
| Un diagramme de séquence | Rien, les commandes sont donc désactivées. Les étapes ordonnent les lignes de vie    |

Quand la forme est toujours dessinée au même endroit, un message le dit. L’ordre dans le texte a changé malgré tout, pour les autres vues aussi.

Un attribut d’un tableau peut aussi entrer [dans la ligne au-dessus de lui](er-diagrams.md#attributs-composés).

## Remettre un bloc en place

Supprimez de la vue sa ligne `pin`, `align` ou `order`, et la disposition le place de nouveau.

# Frontières

Un élément qui a des enfants est dessiné comme une frontière autour d’eux, quelle que soit sa forme :

```
model {
  shop = system "Shop" {
    web = container "Web app"
    orders = database "Orders"
  }
}
```

`shop` est un bloc au contour en tirets autour de `web` et `orders`, avec son nom en haut. [Conteneurs et imbrication](containers.md) dit ce qui peut contenir d’autres éléments.

## Ce qui est dessiné autrement

Ces éléments ne sont pas dessinés comme une frontière :

| Un élément avec des enfants qui                                                                    | Est dessiné comme                                                                     |
| -------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------- |
| A sa propre apparence dans le thème `drawio`                                                       | Cette apparence                                                                       |
| A la forme `frame`, `lifeline` ou `swimlane`                                                       | Cette forme                                                                           |
| A la forme `looplimit`                                                                             | Une boucle, avec ses limites au-dessus et au-dessous des enfants                      |
| Est d’un type UML qui en contient d’autres dans son propre dessin : un paquetage, un nœud, un état | [Le dessin de son type](library-drawings.md#les-types-uml-qui-en-contiennent-dautres) |
| A des lignes de compartiment                                                                       | Un cadre qui les montre sous son nom (voir [Compartiments](compartments-and-ends.md)) |
| A la forme `octagon` ou `folder`, donnée par l’un de ses types                                     | Cette forme, qu’il garde autour des enfants                                           |
| Est un `table` dont tous les enfants sont des `row` ou des ports                                   | Un tableau, dont les enfants sont les rangées, sous son nom                           |

Le type qui donne un `octagon` ou un `folder` est celui d’une bibliothèque, comme `cmmn:stage` et `cmmn:caseplan`, ou celui du document. Un dossier à onglet rectangulaire écrit son nom dans l’onglet.

Un `octagon` ou un `folder` que seul un bloc de style donne dessine la frontière, comme le fait un `hexagon` ou un `cylinder` venu d’un bloc de style.

## Un tableau et ses rangées

Un `table` dont tous les enfants sont des rangées est, par exemple, un `er:entity` et ses `er:attribute`. C’est le tableau qui place et dimensionne une rangée :

- Un `pin`, un `size` ou un `rotate` sur une rangée, et un `route` pour une ligne vers elle, sont signalés comme ignorés.
- Faire glisser une rangée sur le canevas ne fait rien.

Un port sur une rangée fait du tableau un conteneur ordinaire, car une rangée n’a pas de bord propre pour lui.

## La taille d’un conteneur

Le `size` d’une vue sur un élément qui a des enfants est la plus petite taille qu’occupe son bloc.

- Celui-ci n’est jamais plus petit que ses enfants et l’espace qui les entoure, ni que [son titre](#la-largeur-dune-frontière).
- L’espace supplémentaire se place à droite et en bas, si bien que les enfants gardent leur place sous le nom.
- Un `size` qui ne dépasse cette taille dans aucun des deux sens ne fait rien, et il est signalé comme ignoré.

Un conteneur épinglé dans une vue fixed prend exactement la taille qu’on lui donne : celle de l’épingle, sinon celle de son `size`, même plus petite que ses enfants. Sans l’une ni l’autre, il est aussi grand que ses enfants l’exigent.

## Ce qu’il y a dans le coin

| La frontière de                                 | Montre                                                                      | Où                             |
| ----------------------------------------------- | --------------------------------------------------------------------------- | ------------------------------ |
| Un type de bibliothèque qui a son propre dessin | Ce dessin, suivi du nom : le drapeau d’une `aws:region`                     | Dans son coin supérieur gauche |
| Un élément sans un tel dessin                   | En miniature, la forme que l’élément aurait seul, dans ses propres couleurs | Dans son coin supérieur droit  |

Le dessin d’un type de bibliothèque est omis quand l’élément a des lignes de compartiment (voir [Comment un type est dessiné](../libraries/kind-looks.md#un-élément-avec-des-enfants)).

La miniature est le cylindre d’une `database`, le cylindre couché d’une `queue`, le `hexagon` ou le `cloud` d’un bloc de style, ou le bloc d’une classe UML avec son compartiment de nom.

Un bloc simple (un `system`, un `container`) n’en montre pas, car la frontière en est déjà un. Une forme qui encadre, annote ou remplace d’autres éléments n’en montre pas non plus : un texte, une image, une personne, un tableau qui contient autre chose que des rangées.

La miniature est omise là où elle ne tient pas : dans un bloc trop étroit ou trop bas pour elle à côté du titre, ou quand un enfant empiète sur la rangée d’en-tête.

## La largeur d’une frontière

Une frontière sans dessin de type de bibliothèque, ainsi que le dessin propre d’un type UML, est au moins aussi large que son titre, avec à côté sa miniature ou son icône de coin (celle d’un `uml:component`) quand il en a une.

Le titre se compose de son nom et de la ligne du mot-clé, sans le texte du type avec `kindText false`.

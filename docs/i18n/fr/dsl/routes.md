# Tracés

Dans une vue `layout fixed`, un `route` règle les points de pli d’une ligne, et les endroits où elle quitte sa source et entre dans sa cible :

```
model {
  a = process "Billing"
  b = decision "Paid?"
  check = a -> b "check"
}

view page1 {
  layout fixed
  pin a at 40, 40 size 120, 60
  pin b at 240, 30 size 100, 80
  route check via 200, 70 200, 70 from 1, 0.5 to 0, 0.5
}
```

`route a -> b via X, Y … from EX, EY to NX, NY` a trois parties :

| Partie | Ce qu’elle règle                                                    |
| ------ | ------------------------------------------------------------------- |
| `via`  | Les points de pli de la ligne                                       |
| `from` | L’endroit où la ligne quitte sa source, par rapport au bloc, 0–1    |
| `to`   | L’endroit où la ligne entre dans sa cible, par rapport au bloc, 0–1 |

`from` est l’extrémité que la relation nomme en premier, même dans un `route b -> a` d’un `a <-> b`.

Là où la ligne partage une voie avec d’autres, elle est dessinée quelques pixels à côté (voir [Lignes sur une même voie](#lignes-sur-une-même-voie)).

## Nommer la ligne

La ligne est nommée comme les autres indications nomment les éléments :

| La ligne est nommée par                           | Écrit          | Quand                                            |
| ------------------------------------------------- | -------------- | ------------------------------------------------ |
| Ses extrémités, résolues dans la portée de la vue | `route a -> b` | Quand aucune autre ligne ne relie ces extrémités |
| Le nom de la relation                             | `route pay`    | Quand la relation a un nom                       |

Pour les extrémités, chaque ligne de `a` à `b` compte, nommée ou non, et une ligne `<->` dans les deux sens.

- Des extrémités que relie plus d’une ligne sont une erreur, qui demande le nom de la ligne.
- Un numéro après les extrémités (`route a -> b #2`) en est une aussi : la ligne qu’il choisit changerait quand une ligne qui la précède disparaît.
- L’identifiant entre guillemets (`route "a->b#2"`) était l’ancienne écriture, et c’est maintenant une erreur qui montre le tracé à écrire.

`print`, les importations et les modifications sur le canevas écrivent le nom quand la ligne en a un, sinon ses extrémités. Quand les extrémités ne désignent pas cette seule ligne, ils lui donnent d’abord un nom (voir [Les références](references-and-diagnostics.md#une-ligne-nommée-pour-vous)).

Dans une liste, comme `include api route db`, `route` est le nom d’un élément, comme tout mot d’une liste sur sa ligne (voir [Lignes et instructions](syntax.md#lignes-et-instructions)). Un `route` qui est un tracé commence sa propre ligne.

## Où la ligne sort et entre

Sans `from` ni `to`, la ligne part vers son premier point de pli.

Une ligne à angles droits dont le `from` ou le `to` est sur un côté d’un bloc non pivoté rejoint ce côté perpendiculairement. Si son dernier pli devait l’amener le long du côté, elle tourne d’abord à 20 pixels de celui-ci.

Sans `via`, la ligne contourne les autres blocs à partir de là. Depuis un coin ou un point intérieur du bloc (sur la pente d’un losange), elle sort d’abord tout droit du bloc, sauf si le bloc contient son autre extrémité.

### Avec le thème drawio

Avec le thème `drawio`, une ligne qui prend son `edgeStyle` du bloc d’une étiquette, comme le font les lignes importées, ne contourne pas les blocs à partir d’un `from` ou d’un `to`.

Sans `via`, une telle ligne se plie à mi-chemin entre les deux blocs, comme dans draw.io. Elle le fait quand son `to` est sur le côté tourné vers sa source et que son `from`, s’il y en a un, est sur le côté tourné vers sa cible.

## Lignes sur une même voie

Les lignes dont des segments droits se superposeraient sur une certaine longueur sont dessinées côte à côte, à 4 pixels l’une de l’autre, centrées sur la voie où elles ont été tracées. Cela vaut pour toutes les dispositions sauf `sequence` et `tree`, et aussi pour la voie d’un `route`.

| Une extrémité                                                                               | Ce qui lui arrive                                                                                                |
| ------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------- |
| À un port                                                                                   | Elle se déplace le long du côté extérieur du rectangle qui entoure le port, quelle que soit la forme de celui-ci |
| À un port rond ou en losange, à l’écart du milieu                                           | Elle s’arrête un peu avant le contour dessiné                                                                    |
| À une rangée de tableau, ou sur un élément rond, en losange ou pivoté qui n’est pas un port | Elle reste où elle est                                                                                           |
| À tout autre bloc                                                                           | Elle se déplace le long du côté de son bloc                                                                      |

Le canevas modifie un `route` tel qu’il est écrit, pas tel qu’il est dessiné (voir [Les lignes sur une même voie sont dessinées côte à côte](../decisions/lines-on-one-track-are-drawn-side-by-side.md)).

### Un faisceau trop large pour le côté

Un faisceau trop large pour le côté est dessiné plus serré, jusqu’à 2 pixels d’écart. Un port de 14 px accueille ainsi quatre lignes espacées de 4 pixels, et jusqu’à sept plus serrées.

Un port qui a plus de lignes grandit le long de son côté pour les accueillir, sauf si sa taille est écrite, par `size` ou par son `pin … at … size`.

### Les lignes qui tournent du même côté

Les lignes qui partent d’un même port, ou d’un même point si l’une d’elles est `perpendicular`, et tournent du même côté, tournent dans l’ordre de leur portée, celle qui va le plus loin en premier. Elles ne se croisent donc pas : une ligne à angles droits tourne avant ou après la fin du court segment d’une ligne `perpendicular`.

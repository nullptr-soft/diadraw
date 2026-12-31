# Les références

Une ligne est désignée par ses extrémités ou par son propre nom. Un élément est désigné par un chemin de noms séparés par des points, cherché à partir de l’endroit où il est écrit vers l’extérieur, ou depuis le niveau supérieur s’il commence par `.` :

```
model {
  db = database "Top DB"
  shop = system "Shop" {
    web = container "Web"
    db = database "Shop DB"
    web -> db "inner"          // shop.db, the nearest db
    web -> .db "top"           // the top-level db
    pay = web -> .shop.db      // a named relationship
  }
}
```

Ce que l’outil signale est dans [Diagnostics](diagnostics.md) et [Avertissements](warnings.md), et la façon dont une modification sur le canevas change le texte dans [Règles de réécriture](round-trip-rules.md).

## L’identifiant d’une relation

L’identifiant d’une relation vient de ses extrémités, sauf si elle a un nom. Les identifiants dérivés suivent la relation : déplacer une extrémité change l’identifiant, et supprimer la première de deux relations parallèles transforme `a->b#2` en `a->b`.

### Une ligne désignée par ses extrémités

Un tracé désigne une ligne sans nom par ses extrémités, `route a -> b`, jamais par son identifiant dérivé, et seulement quand aucune autre ligne ne joint ces extrémités. Les extrémités suivent les éléments :

- Renommer un élément y renomme aussi les extrémités.
- Déplacer un élément dans un autre conteneur les renomme comme change son identifiant.
- Rebrancher une ligne sur le canevas réécrit les extrémités de son tracé.

On ne désigne une ligne parmi plusieurs entre les mêmes extrémités que par son nom. Ainsi, supprimer ou réordonner les autres ne déplace jamais un tracé ou un connecteur vers une autre ligne.

Un `route` qui désigne une telle ligne par ses extrémités est une erreur qui demande le nom de la ligne, tout comme un nombre après les extrémités (`route a -> b #2`). Un identifiant dérivé entre guillemets (`route "a->b#2"`) est une erreur qui montre le tracé à écrire.

### Une relation qui a un nom

Donner un nom à la relation, `pay = a -> b`, lui donne pour de bon l’identifiant `pay` : il survit aux changements d’extrémités et d’ordre, et `route pay …` continue de s’appliquer. [Identifiants des relations](../guide/relationships.md#les-identifiants-des-relations), dans le guide de l’éditeur, dit quand en nommer une.

- Le nom est utilisé tel quel, où que la relation soit déclarée. Le chemin de l’élément qui la contient n’est pas placé devant.
- Il doit être unique parmi les relations.
- Il ne peut pas répéter l’identifiant d’un élément ni le nom d’un type, car un bloc de style désigne la ligne par ce nom.
- Nommer une relation ne décale pas les identifiants dérivés des autres.
- `print` écrit un identifiant qui est un nom sous la forme `name = …`. Les identifiants qui ne sont pas des noms (venus de JSON, par exemple) ne peuvent pas être écrits et reviennent sous forme dérivée.

### Une ligne nommée pour vous

Là où un tracé ou un connecteur aurait besoin d’une ligne sans nom, `print` (et donc une importation) et les modifications sur le canevas lui donnent un nom. Le panneau Properties nomme de la même façon une ligne sans nom quand il lui donne un style.

| Le nom                                                                                                                                                                           | Par exemple                              |
| -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------- |
| Vient de quatre mots au plus du libellé de la ligne, sans leurs accents                                                                                                          | `authenticate`, `Prufen` pour « Prüfen » |
| Vient des extrémités de la ligne quand son libellé ne donne pas de nom                                                                                                           | `a_b`                                    |
| Est suivi de `_` quand c’est un mot-clé                                                                                                                                          | `via_`                                   |
| Est suivi de `2`, `3`, … quand une ligne, un élément, un type ou un bloc de style porte déjà ce nom, ou quand on le lirait comme le mot d’une instruction ou une valeur (`true`) | `true2`                                  |

Effacer le nom d’une telle ligne dans le panneau Properties est refusé.

## Désigner un élément

Une référence à points se résout de la portée la plus proche vers l’extérieur : dans `shop { … }`, `web` signifie `shop.web`, et `shop.web` fonctionne partout où aucun élément plus proche ne prend ce chemin.

Un port est un enfant : `api.http` désigne donc le port `http` de `api` comme n’importe quel enfant.

### Depuis le niveau supérieur

Une référence qui commence par `.` est l’identifiant entier d’un élément, lu depuis le niveau supérieur, où qu’elle soit écrite. Dans `shop { … }`, où `db` signifie `shop.db`, `.db` est le `db` du niveau supérieur, et `.shop.db` est `shop.db` depuis n’importe où.

- Le `.` touche le nom, et aucun nom ne vient juste devant lui : `g.db` est un seul nom et `g .db` en est deux, comme dans `in g .db`.
- Une instruction ne commence par une telle référence qu’au début d’une ligne ou juste après le `{` d’un bloc : `web -> g .db` est une erreur qui montre `g.db`.

Elle fonctionne partout où l’on désigne un élément : les extrémités d’une ligne, `on`, `in`, l’élément d’un fait, les étapes d’un scénario, et les sélecteurs, indications, tracés et décorations d’une vue.

### Écrites par les outils

`print`, les importations et les modifications sur le canevas n’écrivent une référence depuis le niveau supérieur que là où aucun nom plus court n’atteint l’élément.

Une modification sur le canevas après laquelle une référence désignerait un autre élément écrit cette référence de cette façon, sur place, au lieu de réimprimer le fichier. C’est le cas quand on rebranche une ligne, renomme un élément, le déplace dans un conteneur, ou quand un nouvel élément prend le nom.

### Dans une vue

Les sélecteurs et les indications d’une vue se résolvent de la même façon par rapport à la portée de la vue ; ces deux écritures sont donc valides :

```
model {
  shop = system "Shop" {
    web = container "Web"
    db = database "DB"
    web -> db
  }
}
view checkout of shop {
  pin db below web
}
view routed of shop {
  layout fixed
  route web -> db via 10, 10
}
```

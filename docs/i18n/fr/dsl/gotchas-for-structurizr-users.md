# Pièges pour les utilisateurs de Structurizr

Quand on vient de Structurizr, certaines choses se ressemblent mais ont un autre sens, et d’autres ont un autre nom. L’importateur Structurizr (voir [Architecture](../architecture.md#integrations)) écrit tout cela pour vous, avec `include *` et les voisins nommés un par un.

```
model {
  user = person "User"
  shop = system "Shop" {
    api = container "API" classifier "Go"
    db = database "Orders"
    api -> db "reads" classifier "SQL"
  }
  user -> shop.api "orders"
}

view containers of shop {
  include **
}
```

## Vues

| Écrit ou dessiné                       | Dans DiaDraw                                                                                                                                                                                                        |
| -------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `include *` dans une `view … of shop`  | Seulement les enfants de la boutique                                                                                                                                                                                |
| `include **` dans une `view … of shop` | Ajoute la boutique comme un contour autour de ses enfants, ainsi que les éléments extérieurs qu’une ligne relie à quoi que ce soit à l’intérieur. La seconde étoile désigne les voisins, pas un niveau plus profond |
| Un système voisin                      | Pas un bloc unique, comme Structurizr le dessine à côté d’une vue de conteneurs. DiaDraw dessine le voisin qu’atteint la ligne, un conteneur par exemple, dans un contour de son système                            |
| `exclude shop`                         | Va jusqu’à l’intérieur : il laisse de côté la boutique et tout ce qu’elle contient, vous n’avez donc pas à nommer ses conteneurs                                                                                    |

## Types et formes

| Dans Structurizr                | Dans DiaDraw                                                                                                                                  |
| ------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------- |
| `softwareSystem`                | `system`. Les types intégrés sont `person`, `system`, `container` et `component`, avec `database` et `queue` à côté d’eux                     |
| `technology`                    | Un classificateur : `container "API" classifier "Go"`. Il existe sur les éléments comme sur les lignes, et un élément peut en avoir plusieurs |
| Les styles `cylinder` et `pipe` | Les types `database` et `queue` : `db = database "Orders"` plutôt qu’un style sur un conteneur étiqueté                                       |

La [bibliothèque c4](../libraries/c4.md) ajoute d’autres types.

## Instances de déploiement

Les instances héritent de leurs lignes dans la vue. Une `c4:instance` prend les lignes de ce dont elle est l’instance (`of`), dessinées entre les instances d’un même `c4:environment`, il n’y a donc rien à recopier. Une ligne écrite entre deux instances est dessinée à la place des lignes héritées.

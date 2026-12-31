# Dessiner des diagrammes ER sur le canevas

La bibliothèque er donne à un diagramme entité-association ses types : les entités et leurs attributs, les associations, les entités associatives, les ensembles de catégories et les arcs exclusifs. Dans l’application web et dans l’application de bureau, vous les ajoutez, mettez des attributs dans une entité, tracez la bonne ligne entre deux d’entre elles et choisissez la cardinalité de chaque extrémité, le tout sans rien saisir.

```diadraw example
import "er"

model {
  customer = er:entity "Customer" {
    id = er:attribute "id" key true
    name = er:attribute "name"
  }
  purchase = er:entity "Order" {
    number = er:attribute "number" key true
    customer_id = er:attribute "customer_id" foreign true
  }
  product = er:entity "Product"
  item = er:associative "Order line" {
    quantity = er:attribute "quantity"
  }
  customer -[er:relates]-> purchase "places"
    source multiplicity "1"
    target multiplicity "0..*"
  purchase -[er:participates]-> item
    source multiplicity "1"
    target multiplicity "1..*"
  product -[er:participates]-> item
}

view main {
  include *
}
```

| Pour                                  | Faites ceci                                                  | Ce qui est écrit                            |
| ------------------------------------- | ------------------------------------------------------------ | ------------------------------------------- |
| Ajouter une entité                    | Choisissez **Entity** dans **Add shape**, sous **ER**        | `entity1 = er:entity "New entity"`          |
| Ajouter un attribut                   | Sélectionnez l’entité, puis choisissez-y **Attribute**       | `attribute1 = er:attribute "New attribute"` |
| Relier deux entités                   | Tracez une ligne entre elles                                 | `customer -[er:relates]-> purchase`         |
| Régler la cardinalité d’une extrémité | Choisissez-la sous **Ends**, dans les Properties de la ligne | `target multiplicity "0..*"`                |
| Marquer une clé                       | Écrivez `key true` dans le champ **Facts** de l’attribut     | `id = er:attribute "id" key true`           |

[La bibliothèque er](../libraries/er.md) dit ce que signifie et dessine chaque type.

## Ajouter des entités et des attributs

**Add shape** présente la bibliothèque sous **ER**, en trois groupes. [Ajouter un symbole](flowcharts.md#ajouter-un-symbole) décrit la liste elle-même.

| Groupe                     | Ses types                                |
| -------------------------- | ---------------------------------------- |
| Entities and relationships | Entity, Relationship, Associative entity |
| Attributes                 | Attribute                                |
| Subtypes                   | Category set, Exclusive arc              |

Cliquez sur l’un d’eux pour l’ajouter. Le premier apporte `import "er"` avec lui, et Undo retire les deux, en deux étapes.

### Où va un attribut

Un attribut est une ligne de son entité, **Attribute** l’ajoute donc à sa place :

| Ce qui est sélectionné                                | Où va le nouvel attribut              |
| ----------------------------------------------------- | ------------------------------------- |
| Une entité, une association ou une entité associative | À l’intérieur                         |
| Un attribut                                           | À côté de lui, dans la même entité    |
| Rien, ou autre chose                                  | Dans le modèle, comme tout autre type |

Le nouvel attribut est sélectionné. En choisissant Attribute encore et encore, vous remplissez donc les lignes d’une entité, l’une après l’autre :

```
customer = er:entity "Customer" {
  attribute1 = er:attribute "New attribute"
  attribute2 = er:attribute "New attribute"
}
```

Pour changer l’ordre des lignes, sélectionnez-en une et appuyez sur Alt+↑ ou Alt+↓ (⌥↑ et ⌥↓ sur un Mac), ou choisissez **Move up** ou **Move down** dans **Edit › Order**.

### Attributs composés

Un attribut composé a ses propres attributs, en retrait sous lui :

```
customer = er:entity "Customer" {
  id = er:attribute "id" key true
  address = er:attribute "address" {
    street = er:attribute "street"
    city = er:attribute "city"
  }
}
```

Mettez ces attributs dans les lignes au-dessous, sélectionnez le premier et choisissez **Edit › Order › Move into the row above**, puis faites de même avec le suivant. **Move out of its row** remet un attribut dans la table, après la ligne où il se trouvait. Les deux commandes sont aussi dans le menu du canevas.

L’identifiant d’un attribut déplacé suit, `customer.street` devenant `customer.address.street`, avec tout ce qui le nomme dans le document.

### Clés et autres faits

Qu’un attribut soit une clé ou une clé étrangère est un fait qui lui appartient. Sélectionnez l’attribut et écrivez le fait dans **Facts**, sous **Advanced** dans [Properties](panels.md#le-panneau-properties), un par ligne :

| Dans Facts        | Ce qui est écrit                                        | Comment la ligne est dessinée |
| ----------------- | ------------------------------------------------------- | ----------------------------- |
| `key true`        | `id = er:attribute "id" key true`                       | Soulignée, après **PK**       |
| `foreign true`    | `customer_id = er:attribute "customer_id" foreign true` | Après **FK**                  |
| `alternate "AK1"` | `email = er:attribute "email" alternate "AK1"`          | Après **AK1**                 |

Le champ nomme les faits que possède le type. Pour un attribut, ce sont `key`, `partial`, `alternate`, `foreign`, `multivalued`, `derived` et `optional`.

## Lignes entre entités

Tracez une ligne entre deux éléments, et elle prend le type de ligne que la bibliothèque dessine entre leurs types :

| Entre                                                   | La ligne devient                                                  |
| ------------------------------------------------------- | ----------------------------------------------------------------- |
| Deux entités, ou deux entités associatives              | `er:relates`, une association binaire                             |
| Deux attributs                                          | `er:relates` aussi, une clé étrangère dessinée de rangée à rangée |
| Une entité et une association ou une entité associative | `er:participates`                                                 |
| Tout le reste                                           | Une ligne simple (`->`)                                           |

```
customer -[er:relates]-> purchase
purchase.customer_id -[er:relates]-> customer.id
student -[er:participates]-> enrolment
```

Une ligne `er:participates` est écrite à partir de l’entité, quel que soit le sens de votre tracé.

Pour un sous-type, sélectionnez la ligne et saisissez ou choisissez `er:subtype` dans **Kind**, sous **Advanced** dans ses Properties.

Une bibliothèque dit quels types relie chacun de ses types de lignes dans le `connects` de son manifeste, une bibliothèque à vous peut donc faire de même ([Les types de relations dans le manifeste](../libraries/relationships.md#lignes-dessinées-sur-le-canevas)).

## La cardinalité à chaque extrémité

Sélectionnez une ligne et ouvrez **Ends** dans Properties. **Source multiplicity** et **Target multiplicity** proposent ce que dessine le type de la ligne. Pour `er:relates` et `er:participates`, ce sont :

| Multiplicité  | Signifie          |
| ------------- | ----------------- |
| `1`           | Exactement un     |
| `0..1`        | Zéro ou un        |
| `1..*`        | Un ou plusieurs   |
| `0..*`        | Zéro ou plusieurs |
| `*`, `N`, `M` | Plusieurs         |

Chacune est dessinée avec sa patte de corbeau :

```
customer -[er:relates]-> purchase
  source multiplicity "1"
  target multiplicity "0..*"
```

Vous pouvez saisir toute autre multiplicité, comme `2..5`. Elle est dessinée à l’extrémité sous forme de texte. Une ligne d’un autre type ne propose pas de liste, et ses multiplicités se saisissent.

## Ensembles de catégories et arcs exclusifs

**Category set** et **Exclusive arc** dans Add shape ajoutent un ensemble ou un arc. Ce qu’il dessine vient des lignes qui en sont membres : des lignes de sous-type pour un ensemble, des lignes d’association pour un arc.

Pour rendre une ligne membre, sélectionnez-la et écrivez le nom de l’ensemble ou de l’arc dans **In groups**, sous **Advanced** dans ses Properties :

```
byKind = er:category "kind"
individual -[er:subtype]-> customer in byKind
company -[er:subtype]-> customer in byKind
```

[Ensembles de catégories et arcs exclusifs](../dsl/category-sets-and-exclusive-arcs.md) dit comment chacun est dessiné.

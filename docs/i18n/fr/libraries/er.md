# La bibliothèque er

`import "er"` donne les types pour les diagrammes entité-association : `customer = er:entity "Customer"`. Une entité se dessine comme un tableau de ses attributs, et une ligne entre deux entités en notation patte de corbeau. Une vue peut choisir à la place la notation de Chen, IDEF1X ou celle de Barker.

```diadraw example
import "er"

model {
  customer = er:entity "Customer" {
    id = er:attribute classifier "uuid" key true
    email = er:attribute classifier "text" alternate "AK1"
  }
  purchase = er:entity "Order" {
    number = er:attribute key true
    customerId = er:attribute "customer_id" foreign true
  }
  line = er:entity "Order line" {
    position = er:attribute partial true
    quantity = er:attribute
  }

  customer -[er:relates]-> purchase "places"
    source multiplicity "1"
    target multiplicity "0..*"
  purchase -[er:relates]-> line "contains" identifying true
    source multiplicity "1"
    target multiplicity "1..*"
}

view orders {
  include *
  layout direction right
}
```

La page [Dessiner des diagrammes ER sur le canevas](../guide/er-diagrams.md) montre comment en dessiner un dans l’application.

## Tous les types

[Tous les types de la bibliothèque er](../../assets/builtin/er/diadraw-library.json)

### Tous les types de lignes

Les marques aux extrémités d’une ligne viennent de ses [lignes de texte de multiplicité](#la-multiplicité-de-chaque-extrémité), comme ici sur `er:relates`. `er:participates` les accepte aussi.

[Tous les types de lignes de la bibliothèque er](../../assets/builtin/er/diadraw-library.json#relationships)

## Types

| Type              | Ce que c’est                                                               | Dessiné comme                   |
| ----------------- | -------------------------------------------------------------------------- | ------------------------------- |
| `er:entity`       | Une entité                                                                 | Un tableau                      |
| `er:attribute`    | Un attribut de l’élément dans lequel il est écrit                          | Une rangée de ce tableau        |
| `er:relationship` | Une association avec ses propres attributs, ou entre trois entités ou plus | Un tableau                      |
| `er:associative`  | Une association qui est aussi une entité et a ses propres associations     | Un tableau                      |
| `er:category`     | Un ensemble de sous-types                                                  | Un cercle sur ses lignes        |
| `er:arc`          | Un choix : une seule de ses lignes vaut pour chaque instance               | Un arc en travers de ses lignes |

- Le type d’un attribut est son classificateur : `classifier "uuid"`.
- Un attribut composé contient ses parties, qui sont des attributs.
- Les attributs sont des éléments, donc une ligne de texte `attribute "…"` dans une entité est une erreur : ces types ne déclarent aucun compartiment.

`er:category` et `er:arc` contiennent des lignes, et non des éléments. Un ensemble de catégories peut indiquer `complete true` et `overlap overlapping`. La page [Ensembles de catégories et arcs exclusifs](../dsl/category-sets-and-exclusive-arcs.md) montre les deux.

## Les faits d’un attribut

| Fait               | L’attribut                                | Sa rangée                      |
| ------------------ | ----------------------------------------- | ------------------------------ |
| `key true`         | Fait partie de la clé primaire            | `PK` devant un nom souligné    |
| `partial true`     | Fait partie de la clé d’une entité faible | `PK` devant un nom souligné    |
| `foreign true`     | Vient de la clé d’une autre entité        | `FK` devant le nom             |
| `alternate "AK1"`  | Fait partie de la clé alternative `AK1`   | Le texte du fait devant le nom |
| `multivalued true` | A plusieurs valeurs                       | Aucune marque                  |
| `derived true`     | Est calculé à partir d’autres             | Aucune marque                  |
| `optional true`    | Peut n’avoir aucune valeur                | Aucune marque                  |

Un attribut peut appartenir à plusieurs clés alternatives : `alternate "AK1, AK2"`. Les faits sans marque se voient dans les [autres notations](#les-autres-notations).

## Lignes

| Type              | Source                   | Cible                                                      |
| ----------------- | ------------------------ | ---------------------------------------------------------- |
| `er:relates`      | Une entité               | Une autre entité                                           |
| `er:participates` | Une entité qui participe | L’association ou l’entité associative                      |
| `er:subtype`      | Un sous-type             | Son supertype, d’ordinaire avec un `er:category` dans `in` |

`er:relates` relie aussi deux attributs, pour une clé étrangère dessinée de rangée à rangée. Une ligne qui se termine sur un attribut quitte le tableau directement depuis sa rangée.

### La multiplicité de chaque extrémité

La multiplicité d’une extrémité dit combien d’éléments de cette extrémité correspondent à un seul de l’autre. Dans l’exemple, un client a `"0..*"` commandes et une commande a `"1"` client.

| Multiplicité | Signifie                          | Dessinée comme                     |
| ------------ | --------------------------------- | ---------------------------------- |
| `"1"`        | Exactement un                     | Deux barres                        |
| `"0..1"`     | Zéro ou un                        | Un anneau et une barre             |
| `"1..*"`     | Un ou plusieurs                   | Une barre et une patte de corbeau  |
| `"0..*"`     | Zéro ou plusieurs                 | Un anneau et une patte de corbeau  |
| `"*"`        | Plusieurs, sans minimum indiqué   | Une patte de corbeau               |
| `"N"`, `"M"` | La même chose, comme l’écrit Chen | Une patte de corbeau               |
| Toute autre  | Ce qu’elle dit                    | Le texte à l’extrémité de la ligne |

### Les associations identifiantes

Une ligne `er:relates` est en tirets. Avec `identifying true`, elle est pleine, et l’entité sur laquelle elle se termine est **faible** : on ne la reconnaît que par l’autre, comme une ligne de commande par sa commande.

Un `er:relationship` a lui aussi le fait `identifying`.

## Les autres notations

Une vue dessine le même modèle dans une autre notation avec `notation er:chen`, `notation er:idef1x` ou `notation er:barker`. La page [Ce que seule une notation dessine](notation-drawings.md) a un exemple dessiné de chacune.

### La notation de Chen

| Le modèle a                            | Dessiné comme                                                 |
| -------------------------------------- | ------------------------------------------------------------- |
| Une entité                             | Un bloc, double quand l’entité est faible                     |
| Un attribut                            | Un ovale relié à son propriétaire                             |
| `key` ou `partial`                     | Un nom souligné                                               |
| `multivalued`                          | Un ovale double                                               |
| `derived`                              | Un ovale en tirets                                            |
| `er:relationship`                      | Un losange, double avec `identifying`                         |
| Une ligne `er:relates`                 | Le même losange entre les deux entités                        |
| Une extrémité d’une ligne `er:relates` | `1` ou `N` ; `"M"`, `"2..5"` ou `"7"` tels qu’ils sont écrits |
| Un ensemble de catégories              | Un cercle, comme en notation patte de corbeau                 |

Une ligne `er:participates` a le même texte à l’extrémité côté entité : `1`, `N` ou tel qu’il est écrit. Son autre extrémité dit combien de fois l’entité participe :

| La multiplicité côté association | Dessinée comme                             |
| -------------------------------- | ------------------------------------------ |
| `"1..*"`                         | Une ligne double : chaque entité participe |
| `"0..*"`, `"*"` ou aucune        | Une ligne simple                           |
| Toute autre, comme `"0..1"`      | Un couple `(min,max)`, comme `(0,1)`       |

### La notation IDEF1X

| Le modèle a              | Dessiné comme                                            |
| ------------------------ | -------------------------------------------------------- |
| Une entité               | Un tableau, à angles arrondis quand l’entité est faible  |
| `key`                    | La rangée de l’attribut au-dessus de la ligne, sans `PK` |
| `partial`                | Aucune marque, et la rangée reste sous la ligne          |
| `foreign` et `alternate` | `FK` et le texte de la clé alternative                   |
| `er:relates`             | Une ligne en tirets, pleine avec `identifying`           |

Seul `er:entity` a la ligne sous sa clé, et seul `er:relates` a les points : `er:participates` garde ses pattes de corbeau.

Un point à une extrémité dit qu’il peut y en avoir plusieurs, ou marque la cible :

| Multiplicité                  | À la cible        | À la source       |
| ----------------------------- | ----------------- | ----------------- |
| `"1"`                         | Un point avec `1` | Aucune marque     |
| `"0..1"`                      | Un point avec `Z` | Un losange vide   |
| `"1..*"`                      | Un point avec `P` | Un point avec `P` |
| `"0..*"`, `"*"`, `"N"`, `"M"` | Un point          | Un point          |

### La notation de Barker

| Le modèle a                           | Dessiné comme                                                            |
| ------------------------------------- | ------------------------------------------------------------------------ |
| Une entité                            | Un tableau à angles arrondis                                             |
| `key` ou `partial`                    | `#` devant le nom                                                        |
| `optional`                            | `o` devant le nom                                                        |
| `foreign` et `alternate`              | Aucune marque                                                            |
| `er:relates`                          | Une ligne pleine                                                         |
| Une extrémité qui en admet plusieurs  | Une patte de corbeau sans barre ni anneau                                |
| Une extrémité qui en admet au plus un | Aucune marque                                                            |
| `er:subtype`                          | Un sous-type à l’intérieur de son supertype, sans ensemble de catégories |

Un supertype qui a ses propres attributs garde son tableau, les lignes de sous-type et l’ensemble. La section [Les sous-types de Barker qui restent des lignes](../dsl/notations.md#les-sous-types-de-barker-qui-restent-des-lignes) donne les autres cas.

## Ce qu’écrivent les importations

### Mermaid

Un `erDiagram` devient des types de cette bibliothèque :

| En Mermaid                         | S’écrit                                                                               |
| ---------------------------------- | ------------------------------------------------------------------------------------- |
| `CUSTOMER`                         | `er:entity`                                                                           |
| `string email UK "for sign-in"`    | `er:attribute`, avec le type comme classificateur et le commentaire comme description |
| `PK` et `FK`                       | `key true` et `foreign true`                                                          |
| `UK`                               | `alternate "AK1"`, et `"AK2"` pour le suivant dans cette entité                       |
| `CUSTOMER \|\|--o{ ORDER : places` | Une ligne `er:relates` avec les deux multiplicités                                    |
| Une ligne pleine, `--`             | `identifying true`                                                                    |

### draw.io

L’importateur draw.io lit comme ces types les pages en notation patte de corbeau, de Chen et EER, ainsi que les sous-types imbriqués de Barker. La page [Les diagrammes ER et draw.io](er-drawio.md) dit comment chaque forme est lue et ce qu’écrit l’exportation.

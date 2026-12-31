# Les notations dans le manifeste

Certains diagrammes se dessinent de plusieurs façons à partir du même modèle : un modèle ER avec des pattes de corbeau, à la manière de Chen ou en IDEF1X. Une bibliothèque dessine ses types à sa façon, avec ses `kinds` et ses `relationships`. Elle peut déclarer d’autres façons sous `notations`, et une vue en choisit une avec `notation alias:id` ([Notations](../dsl/notations.md)).

```json
"kinds": {
  "attribute": { "label": "Attribute", "base": "rect" }
},
"relationships": {
  "relates": {
    "style": { "endArrow": "none" },
    "endArrows": { "1": { "arrow": "ERmandOne" }, "0..*": { "arrow": "ERzeroToMany" } }
  }
},
"notations": {
  "chen": {
    "label": "Chen",
    "description": "Attributes as ovals, multiplicities as text",
    "kinds": { "attribute": { "base": "ellipse", "width": 90, "height": 40 } },
    "relationships": { "relates": { "endArrows": {} } }
  }
}
```

Dans une vue avec cette notation, un attribut est un ovale, et les multiplicités d’une ligne sont écrites en texte. Une vue sans elle dessine un bloc et des pattes de corbeau.

La bibliothèque `er` déclare trois notations. Voici un modèle dans le dessin propre de la bibliothèque, et en dessous dans `er:chen` :

```diadraw example
import "er"

model {
  customer = er:entity "Customer" {
    id = er:attribute "id" key true
    name = er:attribute "name"
  }
  purchase = er:entity "Order" {
    number = er:attribute "number" key true
  }
  customer -[er:relates]-> purchase "places"
    source multiplicity "1"
    target multiplicity "0..*"
}

view crow {
  include *
}

view chen {
  include *
  notation er:chen
}
```

```diadraw render view=chen
import "er"

model {
  customer = er:entity "Customer" {
    id = er:attribute "id" key true
    name = er:attribute "name"
  }
  purchase = er:entity "Order" {
    number = er:attribute "number" key true
  }
  customer -[er:relates]-> purchase "places"
    source multiplicity "1"
    target multiplicity "0..*"
}

view crow {
  include *
}

view chen {
  include *
  notation er:chen
}
```

## Les clés d’une notation

| Clé                    | Contenu                                                                                 |
| ---------------------- | --------------------------------------------------------------------------------------- |
| `label`, `description` | Le nom de la notation et une phrase à son sujet, là où un éditeur propose les notations |
| `kinds`                | Une entrée pour chaque type de la bibliothèque que la notation dessine autrement        |
| `relationships`        | Une entrée pour chaque type de relation qu’elle dessine autrement                       |

Une entrée accepte deux groupes de clés :

| Dans une entrée pour                             | Clés                                                                                                                                  |
| ------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------- |
| Un type, pour son apparence                      | `shape`, `base`, `fill`, `stroke`, `fontColor`, `style`, `width`, `height`, `drawing`, `hideName`, `kindLabel`, `marks`, `factStyles` |
| Un type, dans une notation seulement             | `keyArea`, `attached`, `hidden`, `listed`                                                                                             |
| Un type de relation, pour son apparence          | `style`, `endArrows`, `sourceArrows`, `factStyles`                                                                                    |
| Un type de relation, dans une notation seulement | `participation`, `node`, `nest`                                                                                                       |

Une clé d’apparence signifie la même chose que dans un type ([Les types dans le manifeste](kinds.md)) ou dans un type de relation ([Les types de relations dans le manifeste](relationships.md)). Les sept autres n’appartiennent qu’à une notation : [Ce que seule une notation dessine](notation-drawings.md).

## Une notation n’écrit que ce qui diffère

Une entrée se superpose au dessin propre du type :

| Dans la notation                                        | Est dessiné avec                                                     |
| ------------------------------------------------------- | -------------------------------------------------------------------- |
| Une clé que donne l’entrée                              | La valeur de l’entrée, à la place de toute la valeur du type         |
| Une clé de `style` que donne l’entrée                   | La valeur de l’entrée, et les autres clés de `style` du type restent |
| Une clé que l’entrée omet                               | La valeur propre du type                                             |
| Un type sans entrée                                     | Son propre dessin                                                    |
| Un type construit sur un type qui a une entrée (`kind`) | Ce qu’il prend à ce type, tel que l’entrée le dessine                |

Une valeur vide remplace aussi celle du type. Le `chen` de la bibliothèque `er` donne à un attribut `"marks": {}`, et un attribut ne montre donc aucune marque. Avec `"endArrows": {}`, aucune multiplicité ne dessine de pointe, et la multiplicité de chaque extrémité est donc écrite en texte.

Une clé ne peut pas être `null` : omettez-la pour garder la valeur propre du type.

## Ce qu’une notation ne peut pas changer

Une notation ne dessine que les types et les types de relations de la bibliothèque, et ne change rien à ce qu’est un type. Les règles de style et `include` choisissent les éléments d’un type comme avant.

Ces clés restent celles du type, et chacune est une erreur dans l’entrée d’une notation :

| Dans l’entrée pour  | Les clés qui restent celles du type                                                                                                             |
| ------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------- |
| Un type             | `label`, `description`, `category`, `keywords`, `stereotype`, `kind`, `facts`, `compartments`, `closed`, `canContain`, `abstract`, `on`, `owns` |
| Un type de relation | `label`, `description`, `ends`, `facts`, `targetFacts`, `participationEnd`, `twoWay`, `row`                                                     |

```text
team-model: error: notations.chen.kinds.attribute.label: `label` belongs to the kind, not a notation
```

## Le modèle reste tel qu’il est écrit

Une notation change le dessin, pas le modèle :

- Le document, le plan et le panneau Properties gardent les éléments et les lignes du modèle.
- Ce que seule la notation dessine, comme un losange de Chen, a un identifiant qui commence par `~`, qu’aucun document ne peut écrire. Le canevas ne le déplace pas.
- La disposition d’une vue est celle de son dessin ; une vue est donc disposée de nouveau quand on choisit une autre notation.

## Ce que signale lib build

`lib build` et le moteur vérifient une entrée avec le type auquel elle se superpose, selon les règles d’un type : les mêmes clés et les mêmes types de valeurs.

| Dans une notation                                                               | Ce qui est signalé                        |
| ------------------------------------------------------------------------------- | ----------------------------------------- |
| Un nom qui n’est pas un identifiant, comme `my-way`                             | Une erreur                                |
| Une entrée pour un type ou un type de relation qui n’est pas de la bibliothèque | Une erreur                                |
| Une clé qui reste celle du type, ou une clé qui vaut `null`                     | Une erreur                                |
| Toute autre clé dans l’entrée d’un type de relation, comme `connects`           | Une erreur qui énumère les clés acceptées |
| Toute autre clé dans l’entrée d’un type                                         | Rien                                      |
| Une clé de la notation elle-même qui n’est aucune de ses quatre clés            | Un avertissement                          |
| Une marque ou une apparence pour un fait absent des `facts` du type             | Un avertissement                          |
| `marks` dans l’entrée d’un type qui n’est pas dessiné comme une rangée          | Un avertissement                          |

Un type sans `facts` ne reçoit pas d’avertissement pour un fait. Un fait qu’une ligne donne à sa cible non plus ([Ce que seule une notation dessine](notation-drawings.md#un-fait-quune-ligne-donne-à-sa-cible)).

Les vérifications des sept clés que seule une notation accepte sont dans [Ce que seule une notation dessine](notation-drawings.md).

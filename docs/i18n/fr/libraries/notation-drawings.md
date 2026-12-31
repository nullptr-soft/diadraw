# Ce que seule une notation dessine

La plupart des clés d’une [notation](notations.md) changent l’apparence d’un type. Sept n’appartiennent qu’à une notation. Six d’entre elles changent quels blocs et quelles lignes une vue dessine, ou à quel endroit, et `participation` change ce que montre une extrémité d’une ligne :

| Clé                   | La vue dessine                                                                                   |
| --------------------- | ------------------------------------------------------------------------------------------------ |
| `attached: true`      | Un élément hors de son parent, relié à lui par une ligne                                         |
| `node`                | Une ligne comme un bloc entre ses extrémités                                                     |
| `participation: true` | Une ligne double ou un couple `(min,max)` à une extrémité d’une ligne                            |
| `nest: true`          | La source d’une ligne à l’intérieur de sa cible, sans la ligne                                   |
| `hidden: true`        | Rien pour un élément, et ses enfants dans son parent                                             |
| `keyArea`             | Les rangées d’un tableau qui indiquent un fait en premier, au-dessus d’un trait                  |
| `listed: true`        | Un élément sous forme de lignes de texte, dans les éléments d’où partent les lignes qui y mènent |

Trois vont dans l’entrée d’une notation pour un type de relation : `node`, `nest` et `participation`. Les quatre autres vont dans son entrée pour un type d’élément.

Le dessin propre de la bibliothèque montre le modèle tel qu’il est écrit. `lib build` signale donc une telle clé comme une erreur sur le type ou le type de relation lui-même :

```text
team-model: error: kinds.attribute.attached: `attached` is a notation's drawing: set it under notations.<name>.kinds.attribute
```

## Les ovales et les losanges de Chen

Une partie du `chen` de la bibliothèque `er` :

```json
"chen": {
  "kinds": {
    "attribute": { "base": "ellipse", "attached": true },
    "relationship": { "base": "rhombus" }
  },
  "relationships": {
    "relates": { "node": "relationship" },
    "participates": { "participation": true }
  }
}
```

```diadraw example
import "er"

model {
  student = er:entity "Student" {
    id = er:attribute "id" key true
  }
  course = er:entity "Course"
  enrolment = er:relationship "enrols"
  student -[er:participates]-> enrolment
    target multiplicity "1..*"
  course -[er:participates]-> enrolment
    target multiplicity "0..*"
  student -[er:relates]-> course "tutors"
    source multiplicity "1"
    target multiplicity "0..*"
}

view chen {
  include *
  notation er:chen
}
```

### Un élément relié à son parent

Avec `attached`, un élément du type est dessiné hors de son parent et relié à lui par une ligne simple. Un enfant de cet élément dont le type est relié de la même façon est dessiné à côté de lui et relié à lui. Un élément sans parent est dessiné comme d’habitude.

### Une ligne dessinée comme un nœud

`node` nomme un type de la bibliothèque. La ligne est dessinée comme un élément de ce type entre ses extrémités, tel que la notation dessine le type, avec une ligne de ce nœud à chaque extrémité :

| Ce qu’a la ligne                           | Où la vue le dessine                                                |
| ------------------------------------------ | ------------------------------------------------------------------- |
| Son libellé et ses classificateurs         | Sur le nœud : le libellé devient son nom, dans la police du libellé |
| Ses faits                                  | Sur le nœud et sur les deux lignes                                  |
| La multiplicité et le rôle d’une extrémité | Sur la ligne vers cette extrémité                                   |
| Une ligne qui en part ou s’y termine       | Au nœud                                                             |
| Un élément `on` elle                       | Sur la ligne vers sa source                                         |
| Un bloc de style qui la nomme              | Sur les deux lignes                                                 |

Le losange d’une ligne identifiante est donc double, car c’est ainsi que le `relationship` de Chen dessine `identifying`. Le nœud va dans le parent que partagent ses extrémités, quand elles en partagent un. Une ligne qui a une autre ligne à une extrémité reste une ligne.

`lib build` signale un `node` qui ne nomme aucun type de la bibliothèque par une erreur qui énumère les types. L’apparence du nœud va dans l’entrée de la notation pour ce type.

### Participation

Avec `participation`, une ligne montre combien de fois son élément participe, à l’extrémité que nomme [`participationEnd`](relationships.md#ce-que-lit-une-notation) dans le type de relation :

| La multiplicité à cette extrémité | Est dessinée comme                   |
| --------------------------------- | ------------------------------------ |
| `1..*`                            | Une ligne double                     |
| `0..*`, `*` ou aucune             | Une ligne simple                     |
| Toute autre, comme `0..1`         | Un couple `(min,max)`, comme `(0,1)` |

## Les sous-types de Barker

```json
"barker": {
  "kinds": { "category": { "hidden": true } },
  "relationships": { "subtype": { "nest": true } }
}
```

```diadraw example
import "er"

model {
  vehicle = er:entity "Vehicle"
  car = er:entity "Car"
  truck = er:entity "Truck"
  byType = er:category "type"
  car -[er:subtype]-> vehicle in byType
  truck -[er:subtype]-> vehicle in byType
}

view barker {
  include *
  notation er:barker
}
```

### Une source dessinée à l’intérieur de sa cible

Avec `nest`, la source d’une ligne est dessinée à l’intérieur de sa cible, et la ligne n’est pas dessinée. La ligne reste une ligne dans ces cas :

| La ligne                                              | C’est-à-dire                                                                                                                                                              |
| ----------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Montre quelque chose qui lui est propre               | Un libellé, un classificateur, une étiquette, un style, une clause d’extrémité, un bloc de style qui la nomme, un élément `on` elle, ou une ligne qui y arrive ou en part |
| N’a pas un bloc unique où aller                       | Ses extrémités ont des parents différents, sa cible a des enfants ou est à l’intérieur de sa source, ou sa source a deux lignes de ce genre                               |
| Est dans un cycle                                     | De telles lignes ramènent de sa source à celle-ci                                                                                                                         |
| A une ligne à une extrémité                           | Elle part d’une ligne ou se termine sur une ligne                                                                                                                         |
| Est dans un ensemble masqué dont autre chose a besoin | L’ensemble a un élément `on` lui ou dedans, une ligne qui y arrive ou en part, ou une autre de ses lignes reste dessinée                                                  |

Dans `er:barker`, un supertype avec des attributs a des enfants : il garde son tableau, et ses sous-types gardent leurs lignes.

Un ensemble est un élément que des lignes nomment dans `in`, comme un ensemble de catégories ([Ensembles de catégories et arcs exclusifs](../dsl/category-sets-and-exclusive-arcs.md)). Un ensemble masqué dont une ligne reste dessinée est dessiné avec toutes ses lignes ; aucun de ses sous-types n’est donc montré hors de lui.

Un ensemble que la notation ne masque pas reste dessiné, et ses lignes s’imbriquent une par une.

### Un type qui n’est pas dessiné

Avec `hidden`, un élément du type n’est pas dessiné, et ses enfants vont dans son parent.

Il est dessiné comme d’habitude quand quelque chose que la vue dessine en a besoin : une ligne ou un connecteur qui s’y termine ou en fait partie, ou un élément qui est dedans ou `on` lui. Rien de ce que montre la vue n’est donc perdu.

## La zone de clé d’IDEF1X

```json
"idef1x": {
  "kinds": { "entity": { "keyArea": "key" } }
}
```

```diadraw example
import "er"

model {
  purchase = er:entity "Order" {
    placed = er:attribute "placed"
    number = er:attribute "number" key true
    total = er:attribute "total"
  }
}

view idef1x {
  include *
  notation er:idef1x
}
```

`keyArea` nomme un fait. Dans un tableau du type, les rangées qui indiquent ce fait viennent en premier, dans leur ordre, au-dessus d’un trait qui traverse le tableau. `lib build` avertit dans deux cas :

| L’entrée                                                    | L’avertissement                                        |
| ----------------------------------------------------------- | ------------------------------------------------------ |
| Est pour un type qui n’est pas sur la forme de base `table` | `Only a kind on the base shape table draws a key area` |
| Nomme un fait qu’aucun type de la bibliothèque ne déclare   | `No kind of this library declares the fact "primary"`  |

## Les interfaces sous forme de listes

Une partie du manifeste de la bibliothèque `uml` :

```json
"relationships": {
  "provides": { "row": "provided" },
  "requires": { "row": "required" }
},
"notations": {
  "interfacelists": { "kinds": { "interface": { "listed": true } } }
}
```

```diadraw example
import "uml"

model {
  shop = uml:component "Shop"
  billing = uml:component "Billing"
  ipayment = uml:interface "IPayment"
  billing -[uml:provides]-> ipayment
  shop -[uml:requires]-> ipayment
}

view lists {
  include *
  notation uml:interfacelists
}
```

Avec `listed`, un élément du type est dessiné comme une ligne de texte qui porte son nom, dans chaque élément d’où lui vient une ligne. L’élément et ces lignes ne sont pas dessinés.

Le type de chaque ligne nomme le compartiment, avec [`row`](relationships.md#une-ligne-qui-est-aussi-une-ligne-de-texte). Les lignes de texte écrites dans le document viennent d’abord, puis celles des relations dans l’ordre de celles-ci, et chaque nom ne figure qu’une fois.

### Un élément énuméré qui reste dessiné

L’élément reste dessiné, avec toutes ses lignes, quand une ligne de texte n’en dirait pas tout :

| Quoi                | Pourquoi l’élément reste dessiné                                                                                                                                                                                                                     |
| ------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| L’élément           | Il n’a pas de nom, ou il a un compartiment, un classificateur, une étiquette, un style ou une forme à lui, ou il est `on` quelque chose                                                                                                              |
| Ce qui le nomme     | Un bloc de style, une note, un cadre ou une flèche de la vue le nomme, ou quelque chose est dedans ou `on` lui                                                                                                                                       |
| L’endroit où il est | Son parent, un élément qu’il nomme dans `in` ou son bloc `group` ne contiendrait aucune de ses lignes de texte                                                                                                                                       |
| Ses lignes          | Aucune ligne ne s’y termine, une ligne en part, ou un connecteur le touche                                                                                                                                                                           |
| Une ligne vers lui  | Son type n’a pas de `row`, ou elle part d’une ligne, va dans les deux sens, est dans un ensemble, remplace des lignes que la vue omet ou montre quelque chose qui lui est propre, [comme pour `nest`](#une-source-dessinée-à-lintérieur-de-sa-cible) |
| Une source          | Son type n’a pas un tel compartiment ou est `hidden`, ou elle n’a pas de place pour des lignes de texte, pas plus que la rangée d’un tableau                                                                                                         |

Une description, des faits et des propriétés ne le font pas rester dessiné, pas plus qu’un bloc de style pour son type, dont l’apparence ne se voit alors pas. Une vue d’un scénario n’énumère rien : ses lignes de vie sont dessinées comme d’habitude.

Une indication de disposition qui nomme un élément énuméré n’a rien à placer et reste dans le texte. `diadraw render` avertit que la disposition n’a pas pu la respecter.

`lib build` avertit dans deux cas :

| Dans une notation qui énumère un type                            | L’avertissement                                                      |
| ---------------------------------------------------------------- | -------------------------------------------------------------------- |
| Aucun type de relation de la bibliothèque n’a de `row`           | `A kind is listed, but no relationship kind has a row to list it in` |
| Un type de relation avec un `row` accepte aussi `node` ou `nest` | `A line is drawn one way: as a row, or by node`, ou `by nest`        |

## Un fait qu’une ligne donne à sa cible

Les [`targetFacts`](relationships.md#ce-que-lit-une-notation) d’un type de relation donnent un fait à la cible d’une ligne. Dans la bibliothèque `er`, la cible d’une ligne identifiante est `weak`. Une notation dessine ce fait quand elle a une apparence pour lui dans les `factStyles` d’un type, comme `er:chen`, qui dessine en double le contour du bloc d’une entité faible :

```json
"entity": { "base": "rect", "factStyles": { "weak": { "double": "1" } } }
```

Une ligne donne le fait dans une notation qui a une telle apparence, et dans une notation qui règle `attached`, `hidden`, `listed`, `keyArea`, `node` ou `nest`. Le dessin propre de la bibliothèque ne le donne jamais, et une notation qui ne règle que `participation` non plus.

## L’exportation draw.io

Les cellules de draw.io sont les éléments et les lignes du modèle, avec leurs faits. L’exportation écrit donc une vue dans le dessin propre de la bibliothèque, comme si elle n’avait pas de `notation`, dans deux cas :

- La notation règle `attached`, `hidden`, `listed`, `keyArea`, `node` ou `nest`.
- La notation a une apparence pour un fait qu’une ligne donne à sa cible.

L’exportation le dit dans un message :

```text
chen.draw: note: view "chen" is exported as its library draws it without `notation er:chen`: the file's shapes are the model's elements, lines and facts, which that notation draws otherwise
```

L’exportation BPMN fait de même, avec le même message. Une vue dont la notation ne change que des apparences, ou règle `participation`, est exportée dans cette notation.

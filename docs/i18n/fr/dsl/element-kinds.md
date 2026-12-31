# Types d’éléments

Le type dit ce qu’est un élément. Les blocs de style et les thèmes choisissent d’après lui, et l’exportation BPMN le lit :

```
model {
  ann = person "Ann"
  shop = system "Shop" {
    web = container "Web app"
    orders = database "Orders"
    jobs = queue "Jobs"
  }
  ann -> shop.web "orders"
}
```

Les types d’éléments sont des identifiants ouverts. Tout type qui n’est ni intégré ni déclaré est accepté avec un avertissement.

- Les bibliothèques en ajoutent : voir [Types des bibliothèques intégrées](built-in-library-kinds.md).
- Un document déclare les siens : voir [vos propres types](your-own-kinds.md).

## Les types intégrés

Douze types sont intégrés : les mots qui n’appartiennent à aucune bibliothèque. La [vérification de notation](../guide/notation-check.md) compte `person`, `system`, `container` et `component` parmi ceux de C4. Chacun dessine sa propre forme, que remplace le `shape` d’un bloc de style :

| Type                               | Forme      |
| ---------------------------------- | ---------- |
| `person`                           | `person`   |
| `system`, `container`, `component` | `rounded`  |
| `database`                         | `cylinder` |
| `queue`                            | `queue`    |
| `process`                          | `rounded`  |
| `decision`                         | `rhombus`  |
| `start`, `end`                     | `stadium`  |
| `group`                            | `rect`     |
| `port`                             | `port`     |

`person`, `decision`, `start` et `end` ne peuvent pas contenir d’autres éléments, pas plus qu’un type construit sur l’un d’eux, sauf si sa bibliothèque dit qu’il le peut. Un port, de n’importe quel type, ne le peut jamais ([ce qui peut contenir d’autres éléments](what-can-contain-other-elements.md)).

## Le nom d’un type n’est pas un identifiant

Aucun élément, aucune ligne ni aucun scénario ne peut porter le nom d’un type, à aucun niveau d’imbrication. Ici, un type est l’un de ceux-ci :

| Porte le nom de                                                         | Par exemple                               |
| ----------------------------------------------------------------------- | ----------------------------------------- |
| Un type intégré                                                         | `queue`, `decision`, …                    |
| Le mot qui désigne toutes les relations, ou le type de relation intégré | `relationship`, `async`                   |
| Le mot qui commence une étiquette dans un sélecteur                     | `tag`                                     |
| Un type que déclare le fichier                                          | `phase`, après `kind phase = process { }` |
| Un type avec lequel un élément ou une ligne est écrit                   | `widget`, après `a = widget "A"`          |
| L’alias d’une bibliothèque qu’utilise le fichier                        | `uml`                                     |

Chacun de ces conflits est une erreur sur le nom, tout comme une ligne qui porte le nom d’un élément. Ainsi, un mot dans un sélecteur ne signifie qu’une chose. Les importations donnent à un tel élément un autre identifiant (`queue1`).

## Une note n’est pas un type

Une note n’est le type d’aucun élément. Elle explique une image et appartient donc à la vue : `note "…" right of a` (voir [décorations](decorations-and-connectors.md)). `x = note` est une erreur qui montre cette ligne.

Une remarque qui fait partie du modèle est un type dessiné comme une note :

- Celui d’une bibliothèque : `uml:comment` ou `bpmn:annotation`.
- Le vôtre, construit sur la base `note` : `kind remark = note { }`.

Le `style note` d’un thème colore les notes de la vue et les éléments des types déclarés sur la base note.

## Une forme, ou une autre casse, comme type

| Écrit                                      | L’avertissement                          |
| ------------------------------------------ | ---------------------------------------- |
| Une forme comme type : `a = cylinder "DB"` | Nomme le type qui la dessine, `database` |
| Un type dans une autre casse : `Person`    | Nomme le type mal écrit                  |

## Une forme qui contredit son type

Pour les types dont le contour est le sens, un `shape` qui leur donne le contour d’un autre type de cette sorte donne un avertissement : `style check { shape person }` pour `check = decision "In stock?"`. Les familles sont :

| Famille            | Formes                         |
| ------------------ | ------------------------------ |
| La personne        | `person`, `actor`              |
| La décision        | `rhombus`                      |
| Le début et la fin | `stadium`, `circle`, `ellipse` |

Dans une même famille, toute forme convient : un `start` avec `shape circle`.

Un type d’une bibliothèque intégrée dessine sa propre apparence ; son contour est donc une famille à lui seul, sauf si c’est l’un de ceux-ci. `style paid { shape person }` pour un `uml:state` donne aussi un avertissement. Une bibliothèque lue sur le disque n’est pas encore vérifiée.

Tout autre type accepte n’importe quelle forme.

## Comment une personne est dessinée

Une `person` est dessinée comme un bonhomme avec son libellé dessous, dans la couleur `labelText` du thème, car le libellé est posé sur le canevas. Le `fontColor` d’un style remplace cette couleur, et le `style` propre d’une importation draw.io garde le noir de draw.io.

Son remplissage colore la tête. Le `style person { fontColor }` du thème ne colore le libellé que lorsqu’un `shape` dessine la personne comme un bloc rempli.

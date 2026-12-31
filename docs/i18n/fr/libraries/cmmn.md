# La bibliothèque cmmn

`import "cmmn"` donne les types pour les modèles de cas de CMMN 1.1. Ce que CMMN dessine comme un décorateur est un fait que l’élément de plan indique : `required true`, `manual true`. La version 1.0.0 a 16 types, 3 types de relations et un fragment.

```diadraw example
import "cmmn"

model {
  claim = cmmn:caseplan "Claim" {
    review = cmmn:humantask "Review claim"
    call = cmmn:humantask "Call the customer" discretionary true blocking false
    pay = cmmn:processtask "Pay claim" required true manual true
    closed = cmmn:milestone "Claim closed"
    form = cmmn:casefileitem "Claim form"
  }
  claim.review -[cmmn:planning]-> claim.call
}

view case {
  include *
  layout direction right
}
```

## Tous les types

[Tous les types de la bibliothèque cmmn](../../assets/builtin/cmmn/diadraw-library.json)

### Tous les types de lignes

[Tous les types de lignes de la bibliothèque cmmn](../../assets/builtin/cmmn/diadraw-library.json#relationships)

## Types

| Type                              | Dessiné comme                                             |
| --------------------------------- | --------------------------------------------------------- |
| `caseplan`                        | Un bloc avec le nom du cas sur un onglet au-dessus de lui |
| `stage`                           | Un bloc aux angles coupés                                 |
| `planfragment`                    | Un bloc arrondi en tirets                                 |
| `task`                            | Un bloc arrondi                                           |
| `milestone`                       | Un bloc aux extrémités arrondies                          |
| `eventlistener`                   | Un cercle double                                          |
| `casefileitem`                    | Une page au coin replié                                   |
| `entrycriterion`, `exitcriterion` | Un losange vide et un losange plein                       |
| `annotation`                      | Son texte à côté d’un crochet ouvert                      |

Six autres types sont construits sur `task` ou sur `eventlistener`, chacun avec sa propre marque :

| Type                 | Dessiné comme                                                        |
| -------------------- | -------------------------------------------------------------------- |
| `humantask`          | Une tâche avec un personnage, ou avec une main pour `blocking false` |
| `processtask`        | Une tâche avec un chevron                                            |
| `casetask`           | Une tâche avec un dossier                                            |
| `decisiontask`       | Une tâche avec un tableau                                            |
| `timereventlistener` | Un écouteur d’événements avec une horloge                            |
| `usereventlistener`  | Un écouteur d’événements avec un personnage                          |

Un critère s’écrit avec `on` et l’élément de plan qu’il garde. Cela dit à quoi il appartient, mais c’est toujours la vue qui le place ([Éléments attachés](../dsl/attached-elements.md)).

## Faits

| Fait            | Indiqué par                      | Dessiné comme            |
| --------------- | -------------------------------- | ------------------------ |
| `discretionary` | Une tâche ou une étape           | Un contour en tirets     |
| `required`      | Une tâche, une étape ou un jalon | `!`                      |
| `repetition`    | Une tâche, une étape ou un jalon | `#`                      |
| `manual`        | Une tâche ou une étape           | Un triangle de lecture   |
| `autocomplete`  | Une étape ou le plan de cas      | Pas encore dessiné       |
| `blocking`      | Une tâche humaine                | `false` dessine une main |
| `condition "…"` | Un critère                       | Non dessiné              |

Une tâche désigne ici `task` ou un type construit dessus. Une tâche et un jalon dessinent leurs décorateurs. Une étape et le plan de cas ne dessinent pas encore les leurs, donc `required`, `repetition` et `manual` ne montrent rien sur une étape.

## Lignes

| Type          | Dessinée comme   | De quoi vers quoi                                                               |
| ------------- | ---------------- | ------------------------------------------------------------------------------- |
| `onpart`      | En traits mixtes | D’un élément de plan ou d’un élément de dossier vers le critère qu’il déclenche |
| `planning`    | En tirets        | D’une tâche humaine vers un élément discrétionnaire qu’elle propose             |
| `association` | En pointillé     | D’une annotation vers ce qu’elle concerne                                       |

Aucune n’a de pointe de flèche. Un `onpart` indique dans `event` l’événement qu’il attend. Ici, le paiement commence une fois la vérification terminée :

```
reviewed = cmmn:entrycriterion on pay
review -[cmmn:onpart]-> reviewed event complete
```

`event` accepte les événements standard de CMMN : `complete`, `occur`, `start`, `terminate` et 19 autres.

## Le fragment

« Task started by another » ajoute deux tâches humaines. La seconde a un critère d’entrée, que la première déclenche quand elle se termine.

## Importation

L’importation CMMN écrit ces types, avec l’identifiant de chaque élément sous la forme `prop "cmmn.id"` :

- Un décorateur s’écrit comme son fait, par exemple `blocking false`.
- Le critère d’une sentinelle (sentry) s’écrit avec `on` et son élément de plan, et chacune de ses parties « on » comme une ligne `onpart` avec son `event`.

DiaDraw n’a pas d’exportation CMMN.

[Le code de DiaDraw](../guide/code.md#les-bibliothèques-quun-script-écrit) dit quel script écrit la bibliothèque.

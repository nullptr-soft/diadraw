# Diagrammes de séquence

Un diagramme de séquence montre qui envoie quel message à qui, dans l’ordre. Dans DiaDraw, c’est un `scenario` : une liste d’étapes dans le modèle, et une vue qui la dessine.

```diadraw example
model {
  user = person "Shopper"
  web = container "Web shop"
  pay = system "Payments"

  checkout = scenario "Check out" {
    user -> web "Pay now"
    activate web
    web -> pay "charge(card)"
    alt "accepted" {
      pay --> web "paid"
      web --> user "Thank you"
    } else "declined" {
      pay --> web "declined"
      web --> user "Try another card"
    }
    deactivate web
  }
}

view checkout of checkout {
  autonumber
}
```

Les blocs sont ceux du modèle, si bien que le même `web` peut figurer dans une vue C4 et dans de nombreux scénarios.

## Les étapes

| À dessiner                                 | Écrivez                                                    |
| ------------------------------------------ | ---------------------------------------------------------- |
| Un appel                                   | `user -> web "Pay now"`                                    |
| Un message que personne n’attend           | `web ->> mail "receipt"`                                   |
| Une réponse                                | `web --> user "Thank you"`                                 |
| Une barre pendant que quelqu’un est occupé | `activate web`, et plus tard `deactivate web`              |
| Un choix                                   | `alt "accepted" { … } else "declined" { … }`               |
| Quelque chose qui peut arriver             | `opt "has a coupon" { … }`                                 |
| Une répétition                             | `loop "for each line" { … }`                               |
| Des choses en même temps                   | `par "stock" { … } else "mail" { … }`                      |
| Une note                                   | `note "sent within a minute" right of web`                 |
| Une ligne en travers du diagramme          | `divider "Later"`                                          |
| Un participant qui arrive plus tard        | `web -> new session "open"`, avec `session` dans le modèle |

[Scénarios](../dsl/scenarios.md) présente toutes les étapes, y compris celles que seul UML utilise.

## La vue

| Pour                                                  | Écrivez dans la vue  |
| ----------------------------------------------------- | -------------------- |
| Numéroter les messages                                | `autonumber`         |
| Choisir l’ordre des lignes de vie                     | `order user web pay` |
| Laisser un participant de côté                        | `exclude pay`        |
| Dessiner plutôt des lignes numérotées entre des blocs | `layout layered`     |

## Sur le canevas

| Pour                    | Faites ceci                                                              |
| ----------------------- | ------------------------------------------------------------------------ |
| En commencer un         | Choisissez **New sequence diagram…** dans la liste des vues              |
| Ajouter un message      | Faites glisser d’une ligne de vie à une autre                            |
| Ajouter une autre étape | **Add…** dans le panneau **Steps**, dans Properties                      |
| Déplacer une étape      | Faites-la glisser vers le haut ou vers le bas                            |
| Modifier un message     | Écrivez dans sa ligne du panneau Steps                                   |
| Numéroter les messages  | Cliquez sur une partie vide du canevas et cochez **Number the messages** |

[Modifier les étapes d’un diagramme de séquence](scenario-steps.md) décrit le panneau.

## Ensuite

- **File ▸ Examples… ▸ UML ▸ Sequence checkout** en est [un plus grand](examples.md#uml).
- [Importer et exporter](import-export.md) lit les diagrammes de séquence de Mermaid et de PlantUML.

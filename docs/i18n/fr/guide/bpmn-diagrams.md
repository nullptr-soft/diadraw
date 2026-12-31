# Diagrammes BPMN

Un diagramme BPMN montre qui fait quoi dans un processus, étape par étape. Ses symboles viennent de la bibliothèque `bpmn`, avec un type pour chacun.

```diadraw example
import "bpmn"

model {
  received = bpmn:start "Order received" trigger message
  check = bpmn:usertask "Check stock"
  ok = bpmn:exclusive "In stock?"
  ship = bpmn:servicetask "Ship"
  sorry = bpmn:sendtask "Apologise"
  done = bpmn:end "Done"

  received -> check
  check -> ok
  ok -> ship "yes"
  ok -> sorry "no" default true
  ship -> done
  sorry -> done
}

view process {
  include *
  layout direction right
}
```

## Les symboles

| À dessiner                         | Écrivez                                                                                                     |
| ---------------------------------- | ----------------------------------------------------------------------------------------------------------- |
| Le début et la fin                 | `bpmn:start "Order received"`, `bpmn:end "Done"`                                                            |
| Une tâche                          | `bpmn:task "Pack"`, ou `bpmn:usertask` pour une personne, `bpmn:servicetask` pour un programme, et d’autres |
| Le choix d’un seul chemin          | `bpmn:exclusive "In stock?"`                                                                                |
| Des chemins suivis en parallèle    | `bpmn:parallel ""`, un pour séparer et un pour rejoindre                                                    |
| Un processus dans le processus     | `bpmn:subprocess "Pay" { … }`                                                                               |
| Un document, un magasin de données | `bpmn:dataobject "Invoice"`, `bpmn:datastore "Orders"`                                                      |
| Une remarque                       | `bpmn:annotation "Within a day"`                                                                            |

Ce que BPMN dessine à l’intérieur d’un symbole est un mot après son nom : `trigger message` sur un événement est une enveloppe, `trigger timer` une horloge, `loop parallel` sur une tâche trois traits.

[La bibliothèque bpmn](../libraries/bpmn.md) décrit le reste des 41 types et tous les mots de ce genre.

## Les lignes

| À dessiner                                    | Écrivez                                  |
| --------------------------------------------- | ---------------------------------------- |
| L’ordre des étapes                            | `check -> ok`                            |
| Le chemin suivi quand aucun autre ne convient | `ok -> sorry "no" default true`          |
| Un message vers un autre pool                 | `order -[bpmn:messageflow]-> seller`     |
| Le document d’une étape                       | `invoice -[bpmn:dataassociation]-> bill` |

## Pools, couloirs et événements de bordure

| À dessiner                        | Écrivez                                               |
| --------------------------------- | ----------------------------------------------------- |
| Un pool avec ses étapes           | `shop = bpmn:pool "Web shop" { … }`                   |
| Un couloir                        | `sales = bpmn:lane "Sales"`, dans le pool             |
| Le couloir où se trouve une étape | `in sales` à la fin de la ligne de l’étape            |
| Un événement au bord d’une tâche  | `late = bpmn:boundary "2 days" on ship trigger timer` |

Avec `layout direction right`, les couloirs sont l’un au-dessus de l’autre, comme les dessinent les outils BPMN.

DiaDraw ne place pas de lui-même un événement au bord de sa tâche. Pour cela, dessinez le processus à la main dans une [vue fixe](fixed-views.md).

## Sur le canevas

| Pour                                 | Faites ceci                                                                                 |
| ------------------------------------ | ------------------------------------------------------------------------------------------- |
| Ajouter un symbole                   | **Add shape**, puis **BPMN**. Les types sont rangés en groupes comme Activities et Gateways |
| Changer ce qu’est un symbole         | Sélectionnez-le et choisissez un autre **Kind** dans Properties                             |
| Définir un déclencheur ou une boucle | Sélectionnez l’élément, et écrivez `trigger timer` dans **Facts**, dans Properties          |
| Relier deux étapes                   | Faites glisser la poignée ronde de l’une sur l’autre                                        |

## Ensuite

- **File ▸ Examples… ▸ BPMN** propose [deux processus](examples.md#bpmn) avec des pools et des couloirs.
- [Importer et exporter](import-export.md#bpmn-dmn-et-cmmn) lit un fichier `.bpmn` et en réécrit un.

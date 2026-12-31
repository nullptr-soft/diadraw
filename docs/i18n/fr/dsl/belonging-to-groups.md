# L’appartenance à des groupes

Certains groupes traversent l’arbre des éléments : les partitions d’une activité (swimlane) ou une région interruptible. Un ensemble de généralisations ne groupe que des lignes. Un élément ou une ligne nomme avec `in` les groupes auxquels il appartient, et reste là où il est déclaré :

```
kind partition = group { shape swimlane }
kind region = group { dashed true }

model {
  finance = partition "Finance"
  logistics = partition "Logistics"
  europe = partition "Europe"
  cancellable = region "Cancellable"

  bill = process "Bill" in finance europe cancellable
  pack = process "Pack" in logistics europe
  bill -> pack in cancellable          // a line is in a group too
}
```

`in` n’est pas `group "Build" { … }`, qui groupe les déclarations écrites à l’intérieur.

## Écrire la clause

- `in` nomme un ou plusieurs groupes, sur la même ligne que `in`.
- Chaque groupe est désigné de la portée la plus proche vers l’extérieur, déclaré avant ou après.
- Un élément comme une ligne peuvent avoir cette clause. C’est une seule clause, écrite une fois : un second `in` donne un avertissement, et le dernier l’emporte.
- Sur une ligne, elle se place dans l’en-tête, avant les lignes `source` et `target`. Écrite sur la ligne d’une extrémité, elle termine les faits de celle-ci.

### Où se termine la liste

Après le premier groupe, le mot suivant peut terminer la liste :

| Le mot suivant                                                                 | Termine-t-il la liste ?                                                       |
| ------------------------------------------------------------------------------ | ----------------------------------------------------------------------------- |
| Le mot d’une autre clause ou un fait d’extrémité : `tag`, `source`, `shared` … | Oui                                                                           |
| Une ligne de compartiment, ou un fait textuel                                  | Oui                                                                           |
| Un fait suivi d’un mot ou d’un nom                                             | Non ; les faits se placent donc avant `in` ([Faits des types](kind-facts.md)) |

Un groupe dont le nom terminerait la liste s’y écrit par un chemin qui contient un `.` (`p.source`). Quand il est au niveau supérieur, ou qu’un élément y prend tous ces chemins, il s’écrit depuis le niveau supérieur : `.source` (voir [Les références](references-and-diagnostics.md#depuis-le-niveau-supérieur)).

## Ce qui peut être un groupe

| Pour       | Un groupe est                                                                    |
| ---------- | -------------------------------------------------------------------------------- |
| Un élément | Tout élément qui [peut en contenir d’autres](what-can-contain-other-elements.md) |
| Une ligne  | Tout élément sauf un port. Une ligne n’est jamais un groupe                      |

Un groupe ne peut être ni l’élément lui-même, ni ce qui le contient, ni ce qu’il contient. En nommer un deux fois donne un avertissement.

Un port n’est dans aucun groupe non plus : il est sur le bord de son propriétaire ; `in` se place donc sur le propriétaire.

Supprimer un groupe le retire de ses membres, et le renommer réécrit leur `in`.

## Comment une vue dessine un groupe

La façon dont une vue dessine un groupe vient de sa forme.

| Dans une vue                                       | Un groupe est dessiné comme                                                                               |
| -------------------------------------------------- | --------------------------------------------------------------------------------------------------------- |
| `layered`, quand la forme du groupe est `swimlane` | Un couloir : ses membres sont disposés dans sa bande, et les couloirs sont côte à côte en travers du flux |
| `layered`, quand il a une autre forme              | Un cadre autour de ses membres, comme une région interruptible                                            |
| `tree`, `grid`, `radial` ou `force`                | Un cadre autour de ses membres, même pour un groupe `swimlane`                                            |
| `fixed`                                            | Un cadre autour de ses membres, quand le groupe n’est pas épinglé                                         |

Un ensemble de catégories ou un arc exclusif fait exception : il contient des lignes, et il est dessiné à partir d’elles (voir [Ensembles de catégories et arcs exclusifs](category-sets-and-exclusive-arcs.md)).

Une ligne vers un groupe se termine sur son cadre. Un groupe dans un conteneur reste à l’intérieur.

### Des couloirs qui se croisent

Quand deux couloirs partagent un membre, ils se croisent et forment une grille. Une série va en travers du flux, l’autre dans son sens, comme les partitions d’une activité en deux dimensions.

Quand trois couloirs partagent chacun un membre avec les deux autres, ils ne peuvent pas former de grille. De deux couloirs qui se croisent et iraient dans le même sens, celui déclaré en dernier est dessiné comme un cadre autour de ses membres.

## Les couloirs et les groupes de BPMN

Les couloirs et les groupes de BPMN sont des groupes de cette sorte. Un nœud de flux appartient à son pool et dit quel couloir l’énumère ; le déplacer dans un autre couloir change donc une clause, pas son identifiant :

```
import "bpmn"

model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales"
    billing = bpmn:lane "Billing"
    review = bpmn:usertask "Review order" loop parallel in sales
    charge = bpmn:servicetask "Charge card" in billing audited
    review -> charge
  }
  audited = bpmn:group "Audited"    // a group (a category value) gathers across lanes and pools
}
```

Un `bpmn:lane` ne possède que ses couloirs enfants : un couloir imbriqué se déclare dans son couloir. Tout autre élément déclaré dans un couloir est une erreur qui montre le `in` à écrire.

Une disposition automatique ne dispose pas encore les couloirs imbriqués : le couloir extérieur n’est pas dessiné comme une bande de ses couloirs enfants. Une vue fixed et tout fichier importé les dessinent là où ils sont épinglés.

### Les appartenances que BPMN ne peut pas dire

Chacune donne un avertissement :

- Un couloir d’un autre processus que celui où l’élément est directement déclaré : un autre pool, le pool autour de son sous-processus, ou un couloir au niveau supérieur du modèle.
- Deux couloirs d’un même ensemble de couloirs : `in sales billing`.
- Un couloir et le couloir qui le contient.

### Importer et exporter

L’importation et l’exportation BPMN lisent et écrivent les membres d’un couloir comme ses `flowNodeRef`, et ceux d’un groupe comme le `categoryValueRef` de chaque élément de flux qu’il contient.

L’importation DMN écrit les décisions d’un service de décision comme `in` ce service, car les décisions de DMN appartiennent au modèle et un service ne fait que les énumérer. Elle écrit `encapsulated true` sur chacune qui n’est pas une sortie du service.

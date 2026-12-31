# Éléments attachés et lignes sur des lignes

`on` attache un élément à un autre élément ou à une ligne : un événement de bordure à sa tâche, une classe d’association ou une note à une ligne. Une ligne peut aussi se terminer sur une ligne.

## `on`

```
import "bpmn"

model {
  review = bpmn:task "Review"
  late = bpmn:boundary "Late" on review trigger timer
}
```

`on` désigne un élément comme le fait l’extrémité d’une ligne : de la portée la plus proche vers l’extérieur, déclaré avant ou après. Le nom se place sur la même ligne que `on`.

Il dit à quoi l’élément appartient, pas où il est dessiné : c’est toujours une vue qui le place. Supprimer l’élément désigné supprime ce qui lui est attaché, et le renommer réécrit le `on`.

`on` ne peut pas désigner :

- l’élément lui-même ;
- ce que l’élément contient ;
- un élément qui lui est lui-même attaché.

`on` et les lignes de compartiment appartiennent aux éléments, `source` et `target` aux lignes. Écrits sur l’autre sorte, ce sont des erreurs.

## Lignes sur des lignes

Une ligne qui a un nom peut être désignée là où l’est un élément : dans le `on` d’un élément, et comme extrémité d’une autre ligne. Une classe d’association UML et une note sur une ligne sont `on` celle-ci, et une dépendance peut s’y terminer :

```
import "uml"

model {
  student = uml:class "Student"
  course = uml:class "Course"
  enrol = student -[uml:associates]-> course "enrols in"
  enrolment = uml:class "Enrolment" on enrol
    attribute "grade: Grade"
  rule = uml:comment "Closes at week 3" on enrol
  audit = uml:class "Audit"
  audit -[uml:depends]-> enrol
}
```

### Nommer la ligne

Seule une ligne déclarée avec un nom (`enrol = …`) peut être désignée, et par ce seul nom : une ligne déclarée dans le bloc d’un élément reste `enrol`, sans le chemin du bloc. La ligne peut être déclarée avant ou après ce qui la désigne, dans le même fichier.

Une ligne sans nom n’en a pas à écrire ; donnez-lui-en donc un d’abord. Le canevas le fait quand vous [déposez une ligne dessus](../guide/relationships.md#terminer-une-ligne-sur-une-ligne).

Le nom d’un élément l’emporte sur celui, identique, d’une ligne. Une ligne ne peut pas prendre le nom d’un élément du niveau supérieur du modèle : c’est une erreur.

Une ligne ne peut pas se terminer sur elle-même, ni sur une ligne qui se termine elle-même sur elle.

### Comment c’est dessiné

| Écrit                                  | Dessiné                                                                             |
| -------------------------------------- | ----------------------------------------------------------------------------------- |
| Un élément `on` une ligne              | Un lien en tirets du bord de l’élément au milieu de la ligne                        |
| Une ligne qui se termine sur une ligne | Une ligne à part entière jusqu’au milieu de l’autre ligne, avec sa pointe de flèche |

Le lien en tirets est la façon dont UML dessine une classe d’association et l’ancrage d’une note ; une note sur une ligne s’écrit donc `on` cette ligne. Une vue dessine le lien, ou la ligne sur une ligne, quand elle montre à la fois la ligne et l’autre extrémité.

### Supprimer et renommer

- Supprimer une ligne supprime les lignes qui se terminent sur elle, comme supprimer un élément supprime les lignes qui le touchent.
- Un élément posé sur la ligne reste, attaché à rien.
- Renommer la ligne réécrit ce qui la désigne, et une ligne que quelque chose désigne garde un nom.

Un élément `on` un élément (un événement de bordure) lui appartient et disparaît avec lui. Une classe ou une note posée sur une ligne a ses propres membres et son propre texte, que la suppression d’une ligne ne doit pas emporter.

## Ce qu’écrivent les importations et les exportations

| Format  | Ce qui est lu et écrit                                                                                                                       |
| ------- | -------------------------------------------------------------------------------------------------------------------------------------------- |
| BPMN    | L’importation écrit l’`attachedToRef` d’un événement de bordure comme `on`, et l’exportation réécrit `on` comme `attachedToRef`              |
| CMMN    | L’importation écrit un critère d’entrée ou de sortie comme `on` son élément de plan                                                          |
| draw.io | L’importation lit comme `on` la première arête en tirets, sans flèche ni libellé, qui va d’une forme à une arête                             |
| draw.io | Elle lit toute autre arête dont une extrémité est une arête comme une ligne sur cette ligne. L’exportation réécrit les deux comme des arêtes |

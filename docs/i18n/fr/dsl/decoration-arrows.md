# Flèches vers et depuis les décorations

Une flèche est une ligne d’une note, d’un texte, d’un cadre ou d’une légende vers un élément ou vers une autre de ces décorations : une note qui montre l’élément qu’elle explique, un commentaire qui montre un cadre, deux notes reliées. Comme les décorations qu’elle relie, elle appartient à la vue, et le modèle et ses exportations n’en savent rien.

```
view checkout of shop {
  include *
  note memo "Eventually consistent" below db
  text title "Checkout"
  memo -> api                                        // a note to an element
  memo -> web                                        // and to another: one arrow each
  title -> memo { dashed false startArrow classic }  // two decorations, a head at each end
  plain = title -> db { endArrow none }              // a plain line, with a name
}
```

## Écrire une flèche

Une flèche s’écrit dans la vue comme une relation dans le modèle, sans mot-clé : `memo -> api`, ou avec un nom `plain = title -> db`. Une instruction de vue qui commence par un nom et `->` est une flèche. Elle peut continuer sur des lignes en retrait sous la première, comme toute instruction.

### Ses extrémités

- Chaque extrémité est le nom d’une décoration de la vue ou un élément que la vue dessine.
- Au moins une extrémité est une décoration : entre deux éléments, écrivez la relation dans le modèle.
- Une décoration a besoin d’un nom pour être une extrémité. Ce nom peut être écrit sous la flèche, car les instructions d’une vue peuvent venir dans n’importe quel ordre.
- Le nom d’une décoration passe avant l’identifiant identique d’un élément ; un avertissement le signale là où la décoration est écrite.
- Un élément à une extrémité peut être désigné depuis le niveau supérieur, comme `.db`, de même que dans une relation.
- Grâce au point, une flèche atteint un élément qui porte le même nom qu’une décoration : `t -> .memo`.

La flèche peut avoir un nom (`plain = title -> db`), comme toute décoration, mais elle n’est jamais elle-même une extrémité. Le nom d’une flèche ne masque jamais un élément de même identifiant.

### Ses pointes

Une flèche s’écrit seulement avec `->`, qui dessine une pointe à son extrémité. `startArrow` et `endArrow` dans son apparence règlent les pointes. Les autres flèches du langage sont ici des erreurs :

| Écrit                | L’erreur montre                                                   |
| -------------------- | ----------------------------------------------------------------- |
| `<->`                | `{ startArrow classic }`                                          |
| `->>` ou `-[kind]->` | l’apparence qui règle les pointes, car une flèche n’a pas de type |

## Comment elle est dessinée

Une flèche est dessinée après la disposition et après les autres décorations, elle ne déplace donc jamais d’élément. C’est une ligne droite entre les contours de ses extrémités, le long de la ligne qui joint leurs milieux. Elle est dessinée par-dessus les éléments, dans la couleur des cadres du thème, en tirets comme la ligne d’une note.

Son apparence accepte `stroke`, `strokeWidth`, `dashed` (`dashed false` pour une ligne continue), `dashPattern`, `opacity`, `startArrow` et `endArrow` (les pointes que prend une ligne, `none` pour aucune). Toute autre clé provoque un avertissement et est laissée de côté.

Le SVG donne à une flèche la classe `dd-decoration dd-arrow` et son index `data-decoration`. L’exportation draw.io laisse les flèches de côté pour l’instant.

## Avertissements et erreurs

| Écrit                                                                | Ce qui se passe                                                                                      |
| -------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------- |
| Une extrémité qui nomme une relation, ou une autre flèche            | Une erreur                                                                                           |
| La même flèche deux fois                                             | Un avertissement                                                                                     |
| Une flèche déjà écrite dans l’autre sens (`b -> a` après `a -> b`)   | Un avertissement : pour une pointe à chaque extrémité, donnez à la première `{ startArrow classic }` |
| Une flèche entre une note et l’élément près duquel elle est placée   | Un avertissement : la note y dessine déjà sa ligne en tirets                                         |
| Une flèche entre un cadre et un élément autour duquel il est dessiné | Un avertissement : elle n’a pas la place d’être dessinée                                             |
| Une extrémité à un élément que la vue ne dessine pas                 | Un avertissement, et la flèche n’est pas dessinée                                                    |

## Sur le canevas

- Un clic près de la ligne d’une flèche la sélectionne, et Suppr la supprime.
- Une flèche sélectionnée a une poignée à chaque extrémité : faites-la glisser sur un élément ou une autre décoration pour y déplacer cette extrémité.
- Une note, un texte, un cadre ou une légende sélectionnés ont une poignée à droite : faites-la glisser sur un élément ou une autre décoration pour y dessiner une flèche.
- Faites glisser la poignée d’un élément sur une décoration pour dessiner une flèche depuis l’élément.

### Quand une extrémité est nommée, renommée ou supprimée

- Une décoration sans nom en reçoit un (`note1`, `text1`) quand elle devient une extrémité.
- Supprimer une décoration supprime les flèches qui s’y terminent.
- Renommer une décoration dans Properties renomme les extrémités de ses flèches. Une décoration garde un nom tant qu’une flèche s’y termine.
- Supprimer un élément supprime les flèches qui se terminent à lui, ou à une décoration qui y est attachée ou qui l’encadre.

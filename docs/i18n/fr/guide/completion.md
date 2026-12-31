# La complétion pendant la frappe

Pendant que vous tapez dans le volet de texte, une liste sous le curseur propose ce qui convient à cet endroit : les instructions qu’un bloc accepte, les types et les clauses d’un élément, les noms des éléments que vous pouvez atteindre, les valeurs d’une clé de style, les bibliothèques qu’un `import` peut nommer. Choisissez une proposition, et DiaDraw l’écrit pour vous.

## Essayez

Placez le curseur sur une ligne vide dans un bloc `model { }`.

1. Tapez `shop =`. La liste s’ouvre avec les types qu’un élément peut avoir.
2. Tapez une espace et `sy`. La liste se réduit à `system`. Appuyez sur Entrée pour l’écrire.
3. Tapez ` "Shop"` et une espace. La liste montre les clauses qu’une déclaration accepte.
4. Tapez `de` et appuyez sur Tab. La liste écrit `description`.

La ligne est maintenant `shop = system "Shop" description`, prête à recevoir la description entre guillemets.

## Quand la liste s’ouvre

La liste s’ouvre d’elle-même là où quelque chose convient :

| Après avoir tapé            | Par exemple                          | La liste montre                        |
| --------------------------- | ------------------------------------ | -------------------------------------- |
| La première lettre d’un mot | `v` en haut du fichier               | `view`                                 |
| Une espace                  | `shop = system "Shop"` et une espace | Les clauses qu’une déclaration accepte |
| `=`                         | `shop =`                             | Les types                              |
| `:`                         | `uml:`                               | Les types de la bibliothèque           |
| `.`                         | `shop.`                              | Les membres de l’élément               |
| `[`                         | `-[`                                 | Les types de ligne                     |
| Un `"` ouvrant              | `import "`                           | Les bibliothèques                      |

Pour l’ouvrir vous-même, appuyez sur Ctrl+Espace ou choisissez **Edit ▸ Show completions**. Sur Mac, ⌥Échap l’ouvre aussi.

Juste après un guillemet fermant, la liste reste fermée, et Entrée y termine donc la ligne. Tapez une espace pour voir ce qui peut suivre.

Continuer à taper filtre la liste, avec la meilleure correspondance en premier. La liste se ferme quand le curseur quitte le mot, quand plus rien ne convient et avec Échap. Après Échap, elle reste fermée pendant que vous tapez la fin du mot, et se rouvre au suivant.

## Les touches

| Touche                   | Ce qu’elle fait                                                                                  |
| ------------------------ | ------------------------------------------------------------------------------------------------ |
| ↑ et ↓                   | Sélectionnent la proposition au-dessus ou au-dessous, en passant d’un bout de la liste à l’autre |
| Page préc. et Page suiv. | Déplacent la sélection d’une page                                                                |
| Entrée ou Tab            | Écrit la proposition sélectionnée                                                                |
| Échap                    | Ferme la liste                                                                                   |

Un clic sur une proposition l’écrit aussi. Une proposition remplace tout le mot où se trouve le curseur, y compris la partie après le curseur.

Tant que la liste est ouverte, Entrée écrit la proposition sélectionnée et ne termine pas la ligne. Appuyez d’abord sur Échap pour terminer la ligne telle quelle.

## Ce qu’elle propose, et où

À côté d’une proposition, la liste dit ce que c’est : le type et le libellé d’un élément, ce que dessine un type de bibliothèque, la version d’une bibliothèque et ce qu’elle contient.

### Dans un modèle

| Où est le curseur                                              | Ce que propose la liste                                                                                    |
| -------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------- |
| Au début d’une ligne                                           | Les éléments, pour commencer une ligne à partir de l’un d’eux, `group`, et les fragments des bibliothèques |
| Après `=`                                                      | Les types intégrés, les vôtres, et l’alias de chaque bibliothèque importée (`uml:`) pour ses types         |
| Après un type, ou sur une ligne en retrait sous la déclaration | Les clauses pas encore écrites, comme `description`, `tag` et `in`                                         |
| Après une flèche                                               | Les éléments que la ligne peut atteindre, chacun sous le nom le plus court qui l’atteint de là             |
| Après `-[`                                                     | Les types de ligne : `async` et ceux des bibliothèques                                                     |
| Après un `.` qui commence un nom                               | Les éléments du niveau supérieur, nommés depuis ce niveau (`.db`)                                          |

Une classe reçoit aussi, parmi les clauses, les mots de ses compartiments : `attribute`, `method` et `parameter`.

Un fragment est un morceau de diagramme tout prêt venu d’une bibliothèque, comme `c4:context`. Il écrit plusieurs lignes et y sélectionne le premier nom pour que vous tapiez le vôtre. Les bibliothèques `bpmn`, `c4`, `cmmn` et `dmn` ont des fragments.

### Dans une vue

| Où est le curseur            | Ce que propose la liste                                                          |
| ---------------------------- | -------------------------------------------------------------------------------- |
| Au début d’une ligne         | Les instructions d’une vue, comme `include`, `layout` et `theme`                 |
| Après `include` ou `exclude` | Les éléments, les types, `*` et `tag` ; après `include`, aussi `**`              |
| Après `align` ou `pin`       | Les éléments, les types, `tag`, et les mots qui terminent la ligne, comme `last` |
| Après `layout`               | Les dispositions et leurs options, `direction` et `spacing`                      |
| Après `direction`            | `down`, `left`, `right` et `up`                                                  |
| Après `theme`                | Les thèmes                                                                       |
| Après `notation`             | Les notations des bibliothèques importées, comme `er:chen`                       |

### Dans un bloc de style

| Où est le curseur                  | Ce que propose la liste                                                                                                |
| ---------------------------------- | ---------------------------------------------------------------------------------------------------------------------- |
| Après `style`                      | Ce qu’un bloc peut mettre en forme : les éléments et les lignes nommées, les types, `*`, `relationship`, `tag`, `port` |
| Au début d’une ligne à l’intérieur | Les clés de ce que le bloc met en forme : celles d’un bloc (`fill`, `shape`) ou celles d’une ligne (`endArrow`)        |
| Après une clé                      | Ses valeurs : les formes après `shape`, les extrémités de ligne après `endArrow`                                       |
| Après `labelAt`                    | `start`, `middle` et `end` pour une ligne ; `inside` et `outside` pour un port                                         |

Deux clés ne sont proposées que là où elles s’appliquent : `side` dans un bloc qui met en forme des ports, et `labelAt` dans un bloc qui met en forme des lignes ou des ports.

### Dans un scénario

| Où est le curseur                           | Ce que propose la liste                                                               |
| ------------------------------------------- | ------------------------------------------------------------------------------------- |
| Au début d’une étape                        | Les participants, les cadres (`alt`, `loop`), les mots des étapes (`note`) et `found` |
| Après une flèche                            | Les participants, `lost` et `new`                                                     |
| Après `new`                                 | Les participants qui n’ont pas encore pris part                                       |
| Après `activate`, `deactivate` ou `destroy` | Les participants                                                                      |
| Après `over`, `left of` ou `right of`       | Les participants                                                                      |

### Entre guillemets

| Où est le curseur | Ce que propose la liste                                                                               |
| ----------------- | ----------------------------------------------------------------------------------------------------- |
| Dans `import "…"` | Les bibliothèques, chacune avec sa version et ce qu’elle contient                                     |
| Dans `tag "…"`    | Les étiquettes utilisées dans le reste du document, puis les étiquettes de couleur (`grey`, `red`, …) |

Là où DiaDraw donne un alias court à une bibliothèque, choisir la bibliothèque écrit aussi l’alias : `import "flowchart" as fc`. L’alias est omis quand la ligne a déjà un `as`, et quand le document écrit les types de la bibliothèque sous son nom complet (`flowchart:process`).

## Ce que la liste laisse de côté

La liste suit les règles du langage. Elle laisse de côté ce que le texte refuserait ou signalerait par un avertissement :

- une apparence dans une déclaration, comme `shape`, qui va dans un bloc de style ;
- un type de ligne après `=` ;
- après `new`, un participant qui a déjà pris part ;
- une écriture que le langage a supprimée ;
- tout ce qui commence une instruction, sur une ligne en retrait sous une autre instruction.

Quelques règles qui dépendent de l’ordre des étapes d’un scénario sont laissées aux diagnostics, par exemple quand on nomme un participant qu’une étape précédente a détruit.

## Dans les autres éditeurs

La liste vient d’un seul mécanisme dans le moteur de DiaDraw, l’application web, l’application de bureau et l’éditeur de la macro Confluence montrent donc les mêmes propositions dans le même ordre. VS Code les reçoit par le serveur de langage et les montre dans sa propre liste, avec ses propres touches. La conception est décrite dans [un seul mécanisme de complétion pour tous les éditeurs](../decisions/one-completion-engine-for-every-editor.md).

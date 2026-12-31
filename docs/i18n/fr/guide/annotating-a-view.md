# Annoter une vue

Une vue peut porter des choses qui lui appartiennent, et non au modèle :

| Annotation | Ce que c’est                                            |
| ---------- | ------------------------------------------------------- |
| Note       | Une remarque à côté d’un élément, ou à une place à elle |
| Texte      | Une ligne de texte, comme un titre                      |
| Cadre      | Un cadre en tirets autour de quelques éléments          |
| Légende    | Une liste de ce que dessine la vue                      |
| Flèche     | Une ligne de l’une d’elles à un élément ou à une autre  |

Elles ne sont dessinées que dans la vue où elles sont écrites, et les éléments et relations du modèle n’en savent rien. [Notes et décorations](../dsl/decorations-and-connectors.md) et [Flèches vers et depuis les décorations](../dsl/decoration-arrows.md) donnent les lignes qu’elles écrivent.

Un cadre est une remarque sur une seule image. Pour réunir des formes dans le modèle, avec un contour de groupe dans toutes les vues, [groupez-les](grouping.md).

## En ajouter une

Dans l’application web et l’application de bureau, **Add shape** propose les quatre premières sous **Annotate**, après **Common shapes**. Une recherche de « note », « box », etc. les trouve aussi. Un clic en ajoute une à la vue du canevas et la sélectionne, en une seule modification qu’Undo annule.

| Cliquez, avec ceci de sélectionné | Ce qui s’écrit, et où va l’annotation                                                      |
| --------------------------------- | ------------------------------------------------------------------------------------------ |
| **Note**, un élément              | `note "Note" right of lint`, à côté de l’élément et jointe à lui par une ligne en tirets   |
| **Note**, rien ou plusieurs       | `note "Note" at 587, 136`, son coin supérieur gauche au milieu de ce que montre le canevas |
| **Box**, un élément ou plus       | `box "Box" around lint unit e2e`, autour d’eux                                             |
| **Box**, rien                     | `box "Box" at 587, 136 size 240, 160`, au même coin, et de 240 sur 160 unités              |
| **Text**                          | `text "Text"`, au-dessus du dessin                                                         |
| **Legend**                        | `legend`, à droite du dessin                                                               |

Une vue que le texte n’écrit pas encore, comme la vue `default` d’un modèle sans bloc `view`, est écrite en même temps, avec la nouvelle ligne dedans.

## En modifier une

Sélectionnez une note, un texte, un cadre, une légende ou une flèche sur le canevas et ouvrez le [panneau Properties](panels.md#le-panneau-properties). Il montre les champs propres à l’annotation, sous **In this view only** :

| Champ                                                     | Sur                               | Ce qu’il écrit                                                           |
| --------------------------------------------------------- | --------------------------------- | ------------------------------------------------------------------------ |
| **Text**                                                  | Une note, un texte et un cadre    | Le texte après son mot                                                   |
| **Name**                                                  | Les cinq                          | `note memo "Retries twice"` : le nom que lui donne une flèche qui y mène |
| **Place**                                                 | Une note, un texte, une légende   | `below`, `above`, `left of`, `right of`, `at`, ou rien                   |
| **Attached to** (**Beside** pour un texte ou une légende) | Une annotation placée sur un côté | L’élément près duquel elle est placée                                    |
| **Goes around**                                           | Un cadre                          | `around lint unit`                                                       |
| **Appearance**                                            | Les cinq                          | [Son apparence](#son-apparence)                                          |

Chaque modification est un seul changement de sa ligne dans le texte, qu’Undo annule.

Le libellé d’un cadre laissé vide disparaît (`box around lint unit e2e`), car un cadre peut s’en passer. Une note ou un texte garde son texte quand le champ est laissé vide.

**Name** entoure un nom qu’il ne prend pas, et dit pourquoi :

- une autre annotation de la vue le porte ;
- un élément le porte ;
- c’est un mot qui dit où va un cadre ou une légende, comme `around` ou `below`, ou quelle taille a une légende (`size`).

Un nouveau nom entre aussi dans les flèches qui se terminent à l’annotation. Une annotation ne peut pas perdre son nom tant qu’il y en a.

### Où elle va

| **Place**                       | Où est l’annotation                                                                                                           |
| ------------------------------- | ----------------------------------------------------------------------------------------------------------------------------- |
| Where it fits                   | Un texte au-dessus du dessin, une note ou une légende à sa droite                                                             |
| Below, Above, Left of, Right of | De ce côté de l’élément indiqué dans le champ au-dessous, et elle le suit ; une note a une ligne jusqu’à lui                  |
| At a place of its own           | Là où elle est dessinée maintenant, jusqu’à ce que vous la [fassiez glisser](#les-déplacer-les-redimensionner-et-les-retirer) |

Un côté commence avec l’élément le plus proche de l’annotation, et le champ au-dessous permet d’en choisir n’importe quel autre que dessine la vue. Une annotation garde [sa taille](#redimensionner-une-annotation) où qu’elle aille.

**Goes around** énumère les éléments d’un cadre. Tapez un nom, ou choisissez-en un, pour ajouter un élément, et utilisez son × pour le retirer.

Quand le dernier part, le cadre reste où il est, écrit `at 587, 136 size 240, 160`. Ajouter un élément le remet autour de celui-ci.

### Son apparence

| Champ                                               | Sur                               |
| --------------------------------------------------- | --------------------------------- |
| Couleur de **Line**, **Line width**, **Line style** | Les cinq                          |
| **Opacity**                                         | Les cinq                          |
| **Fill**, **Text colour**, **Size**, **Style**      | Toutes sauf une flèche            |
| **Rounded**                                         | Un texte, un cadre et une légende |
| **Align**, **Vertical**                             | Une note et un texte              |
| **Start**, **End** : la pointe à chaque extrémité   | Une flèche                        |

Chaque sorte a les champs qui changent son dessin. **Style** est le gras, l’italique et le souligné : le libellé d’un cadre est toujours en gras, et le texte d’une légende ne prend que l’italique.

Un cadre et une flèche sont en tirets, et les coins d’un cadre arrondis, sauf si vous dites autre chose : **Solid** écrit `dashed false`. Un texte n’a pas d’encadrement tant qu’il n’a pas de couleur **Fill** ou **Line** ; l’épaisseur, le style et les coins sont ceux de cet encadrement.

Un champ non réglé affiche **Default**, avec la valeur dessinée. Le bouton à côté d’un champ réglé (**↶**) le remet par défaut, et **Clear style** les remet tous. Ce que vous réglez s’écrit dans le bloc `{ … }` de la ligne, dans cette vue seulement :

```
note "Retries twice" right of lint { fill "#ffe0e0" bold true }
box "Checks" around lint unit { dashed false strokeWidth 2 }
```

Une note répétée dans plusieurs vues est une ligne dans chacune d’elles, et en modifier une laisse les autres telles quelles.

## Les déplacer, les redimensionner et les retirer

| Pour                                       | Faites ceci                           | Le texte                                                      |
| ------------------------------------------ | ------------------------------------- | ------------------------------------------------------------- |
| Déplacer une note, un texte ou une légende | Par glissement                        | Sa ligne reçoit `at` et la place : `legend at 500, 72`        |
| Déplacer un cadre écrit avec `at`          | Par glissement                        | Son `at` change                                               |
| Attacher une note, un texte ou une légende | Faites-la glisser sur un élément      | Sa ligne reçoit le côté : `legend right of e2e`               |
| Déplacer un cadre écrit avec `around`      | Déplacez les éléments, et il les suit | Reste tel quel                                                |
| En redimensionner une                      | Faites glisser l’un de ses coins      | Sa ligne reçoit une taille : `legend at 500, 72 size 240, 90` |
| En retirer une                             | Sélectionnez-la et appuyez sur Suppr  | Perd sa ligne, et les flèches qui s’y terminent               |

Une note que vous faites glisser dans un espace vide n’est plus attachée à son élément : `right of lint` devient `at` et la place, et la ligne en tirets disparaît. Ce que vous faites glisser s’aligne sur [la grille](grid.md) et [les guides d’alignement](alignment-guides.md), comme un bloc.

### En attacher une à un élément

Faites glisser une note, un texte ou une légende jusqu’à ce que le pointeur soit sur un élément. L’élément est entouré d’un contour, l’un de ses côtés est marqué, et un libellé dit où ira la note : **right of Lint**. Relâchez, et la note se place de ce côté et suit désormais l’élément.

| Où est le pointeur                                                 | Le relâchement                                  |
| ------------------------------------------------------------------ | ----------------------------------------------- |
| Sur un élément                                                     | L’attache au côté vers lequel est le pointeur   |
| Sur le bord d’un élément qui en contient d’autres                  | L’attache à ce côté de l’élément extérieur      |
| Sur un port                                                        | L’attache au port, à l’extérieur de son élément |
| Plus à l’intérieur d’un tel élément, ou sur un espace vide         | La pose là                                      |
| N’importe où, avec **⌘** enfoncée (**Ctrl** sous Linux et Windows) | La pose là, même par-dessus un élément          |

Pour mettre une note d’un autre côté de son élément, relâchez-la de nouveau sur lui, vers cet autre côté. Si autre chose y est dessiné, la note se met plus loin.

### Redimensionner une annotation

Une note, un texte ou une légende sélectionnés, ou un cadre à une place à lui, ont une poignée à chaque coin. Faites-en glisser une comme [celle d’un bloc](resize-and-rotate.md#redimensionner) : **Maj** garde les proportions. Quand la grille est affichée, le coin s’y pose ; à côté d’un élément, c’est la taille qui compte des pas entiers de la grille.

| L’annotation                     | Ce qu’écrit le relâchement                                                               |
| -------------------------------- | ---------------------------------------------------------------------------------------- |
| Est à une place à elle           | `note "Retries twice" at 40, 60 size 200, 80`. Le coin opposé reste en place             |
| Est sur un côté d’un élément     | `note "Retries twice" right of lint size 200, 80`. Elle est de nouveau placée de ce côté |
| Est là où elle tient             | `text "Checks" size 300, 40`. Elle y est de nouveau placée                               |
| Est un cadre écrit avec `around` | Rien : il n’a pas de poignées, car il est aussi grand que le demandent ses éléments      |

Le texte d’une note va à la ligne selon la largeur de la note. Pour redonner à une note, un texte ou une légende la taille de son contenu, double-cliquez sur un coin ou choisissez **Size to fit** dans le menu **Diagram** (⌥⌘= sur Mac, Ctrl+Alt+= ailleurs). Cela retire la taille de sa ligne.

## Dessiner une flèche

Une note, un texte, un cadre ou une légende sélectionnés ont une poignée ronde à leur droite. Faites-la glisser sur un élément, ou sur une autre annotation, pour y mener une flèche. L’application donne un nom à l’annotation si elle n’en a pas, et écrit la flèche dans la vue :

```
note note1 "Retries twice" right of lint
note1 -> e2e
```

Faire glisser la poignée d’un élément sur une annotation dessine la flèche dans l’autre sens (`e2e -> note1`).

| Pour                             | Faites ceci                                                                               |
| -------------------------------- | ----------------------------------------------------------------------------------------- |
| Sélectionner une flèche          | Cliquez près de sa ligne                                                                  |
| Déplacer l’une de ses extrémités | Faites glisser la poignée de cette extrémité sur un autre élément ou une autre annotation |
| Changer son apparence            | Réglez son [Appearance](#son-apparence) dans le panneau Properties                        |
| La retirer                       | Appuyez sur Suppr                                                                         |

## Une remarque dans toutes les vues

Une remarque qui appartient au modèle, et apparaît dans chaque vue qui l’inclut, est un élément et non une note : un commentaire d’une notation, comme `uml:comment` ou `bpmn:annotation`.

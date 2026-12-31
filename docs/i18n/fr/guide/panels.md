# Masquer le texte et les propriétés

L’application web et l’application de bureau montrent le texte à gauche, le canevas au milieu et le panneau Properties à droite. Masquez l’un ou l’autre côté pour donner toute la fenêtre au canevas, par exemple pour présenter un diagramme ou dessiner sur un petit écran.

Sur Mac, appuyez sur ⌘ là où cette page dit Ctrl, et sur ⌥ là où elle dit Alt.

## Le texte et le canevas

Le sélecteur au milieu de la barre du haut choisit ce que montre la fenêtre. **View ▸ Workspace** a les trois mêmes choix.

| Espace de travail | La fenêtre montre          |
| ----------------- | -------------------------- |
| **Source**        | Le texte seul              |
| **Split**         | Le texte à côté du canevas |
| **Canvas**        | Le canevas seul            |

Ctrl+B masque le texte et le montre de nouveau : depuis **Split** ou **Source**, on passe à **Canvas**, et depuis **Canvas** à **Split**.

En **Split**, faites glisser la bordure entre le texte et le canevas pour changer la largeur du texte. Le texte revient avec cette largeur après avoir été masqué.

Un volet de texte masqué continue de fonctionner. Le diagramme est toujours dessiné à partir du texte : une modification sur le canevas y arrive donc, et Undo l’annule. Si le curseur était dans le texte quand vous l’avez masqué, les touches vont au canevas.

## Le panneau Properties

Le panneau montre les propriétés de ce qui est sélectionné sur le canevas. Sans rien de sélectionné, il montre celles du diagramme et de la vue. Sélectionner quelque chose n’ouvre pas le panneau.

| Pour                           | Faites ceci                                                                                                                                      |
| ------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------ |
| Afficher ou masquer le panneau | Choisissez **View ▸ Properties**, appuyez sur Ctrl+Alt+B, ou utilisez le bouton Properties à l’extrémité droite de la barre au-dessus du canevas |
| Le fermer                      | Cliquez sur le × de son en-tête                                                                                                                  |
| Changer sa largeur             | Faites glisser sa bordure avec le canevas                                                                                                        |
| Le garder ouvert               | Cliquez sur l’épingle de son en-tête, ou choisissez **View ▸ Pin Properties**                                                                    |

L’épingle décide de ce que fait au panneau Échap sur le canevas, ou un clic sur le canevas vide :

| Épingle    | Le panneau                                                       |
| ---------- | ---------------------------------------------------------------- |
| Désactivée | Se ferme                                                         |
| Activée    | Reste ouvert, et montre les propriétés du diagramme et de la vue |

- Une fenêtre d’au moins 1400 pixels de large s’ouvre avec le panneau affiché et épinglé. Une fenêtre plus étroite s’ouvre avec le panneau fermé.
- Un panneau épinglé que vous fermez est toujours épinglé quand vous le rouvrez.
- **View ▸ Pin Properties** est disponible quand le panneau est affiché.

## Ce que garde une fenêtre

Chaque fenêtre a son propre espace de travail, ses largeurs de volets et son épingle. Rien de cela n’est écrit dans le texte du diagramme. Une fenêtre ouverte ou rechargée recommence en **Split**, avec les largeurs initiales des volets.

Une fenêtre de moins de 980 pixels de large est disposée pour un petit écran :

- **Split** met le canevas au-dessus du texte.
- Le panneau Properties s’ouvre par-dessus le canevas et n’a pas d’épingle.
- Les menus sont derrière le bouton ☰ en haut à gauche.

## Présenter

Choisissez **View ▸ Present**, cliquez sur le bouton Present en haut à droite, ou appuyez sur Ctrl+Entrée. La vue remplit l’écran, agrandie ou réduite pour y tenir, avec une petite barre au-dessous. La barre nomme la vue et sa place parmi les vues, comme `2 / 3`.

| Pour                                | Faites ceci                                                                         |
| ----------------------------------- | ----------------------------------------------------------------------------------- |
| Aller à la vue suivante             | Appuyez sur →, Page suivante ou Espace, ou cliquez sur la flèche droite de la barre |
| Aller à la vue précédente           | Appuyez sur ← ou Page précédente, ou cliquez sur la flèche gauche de la barre       |
| Agrandir ou réduire                 | Appuyez sur + ou -, ou cliquez sur **+** ou **−** dans la barre                     |
| Zoomer sous le pointeur             | Maintenez Ctrl et faites défiler, ou pincez sur un pavé tactile                     |
| Déplacer une vue agrandie           | Faites-la glisser, ou faites défiler                                                |
| Ajuster de nouveau la vue à l’écran | Appuyez sur 0, ou cliquez sur le niveau de zoom dans la barre                       |
| Arrêter la présentation             | Appuyez sur Échap, ou cliquez sur **Exit** dans la barre                            |

Après la dernière vue vient la première, et chaque vue commence ajustée à l’écran. Les touches de zoom de l’éditeur fonctionnent aussi. À l’arrêt, vous revenez à la modification de la vue qui était à l’écran, et présenter ne change rien dans le texte.

## Où se trouve le diagramme

Quand l’application ouvre un diagramme, ou que vous choisissez une autre vue, la vue entière est visible :

- Un diagramme plus grand que le canevas est réduit pour y tenir.
- Un plus petit est dessiné à 100 %.
- Dans les deux cas, il reste au milieu du canevas quand la fenêtre ou les volets changent de taille.

Le réglage du zoom est en bas à gauche du canevas, et le menu **View** a les mêmes commandes.

| Commande       | Rôle                                                                 | Touches          |
| -------------- | -------------------------------------------------------------------- | ---------------- |
| **−** et **+** | Réduisent et agrandissent                                            | Ctrl+- et Ctrl+= |
| Le pourcentage | Revient à 100 %                                                      | Ctrl+0           |
| **Fit view**   | Ajuste la vue, et la garde ajustée quand le canevas change de taille | Ctrl+Maj+H       |

Zoomer à la main désactive **Fit view**, et la vue garde ensuite son zoom. Faire défiler avec Ctrl, ou pincer sur un pavé tactile, zoome sous le pointeur.

## La ligne d’état sous le texte

| Partie                | Ce qu’elle montre                                                             |
| --------------------- | ----------------------------------------------------------------------------- |
| À gauche, le décompte | **No problems**, ou les erreurs et les avertissements : `1 error, 2 warnings` |
| À droite, le curseur  | Sa ligne et sa colonne : `Ln 3, Col 19`                                       |

Cliquez sur le décompte pour sélectionner la première erreur dans le texte, ou le premier avertissement s’il n’y a pas d’erreur.

## Du texte au canevas

Faites un clic droit dans le texte et choisissez **Reveal on canvas** :

| Clic droit sur                              | Reveal on canvas                                                 |
| ------------------------------------------- | ---------------------------------------------------------------- |
| La déclaration d’un élément                 | Sélectionne l’élément sur le canevas et fait défiler jusqu’à lui |
| L’instruction d’une ligne                   | Sélectionne la ligne                                             |
| La déclaration d’une vue, comme `view ci {` | Montre cette vue                                                 |

Quand la vue à l’écran ne dessine pas l’élément ou la ligne, l’application le dit et ne sélectionne rien.

## Le texte et le canevas se désignent l’un l’autre

Chaque côté montre où vous êtes dans l’autre :

| Quand vous                                                                      | L’autre côté                                                          |
| ------------------------------------------------------------------------------- | --------------------------------------------------------------------- |
| Sélectionnez des formes ou des lignes sur le canevas                            | Le texte marque chaque déclaration d’une teinte et d’une barre à côté |
| Sélectionnez une seule forme sur le canevas                                     | Le curseur va aussi au nom de la forme dans le texte                  |
| Mettez le curseur dans la déclaration d’un élément ou l’instruction d’une ligne | Le canevas entoure cette forme ou cette ligne d’un contour            |
| Survolez le nom d’un élément n’importe où dans le texte                         | Le canevas teinte légèrement cette forme                              |
| Changez quelque chose sur le canevas                                            | Les lignes de texte écrites s’illuminent un instant                   |

Le contour n’est pas une sélection : les touches du canevas agissent toujours sur ce qui y est sélectionné. Rien de tout cela n’écrit quoi que ce soit dans votre texte.

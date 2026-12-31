# DiaDraw dans VS Code

L’extension dessine un fichier `.draw` sur un canevas à côté de son texte. Vous pouvez modifier l’un ou l’autre, comme dans l’application web. Elle n’est pas encore proposée au téléchargement : [compilez-la à partir des sources](install.md#à-partir-des-sources).

## Pour commencer

Ces commandes sont dans la palette de commandes (Command Palette), sous **DiaDraw:**.

| Pour                                  | Lancez                                |
| ------------------------------------- | ------------------------------------- |
| Commencer un nouveau diagramme        | **DiaDraw: New Diagram**              |
| Partir d’un exemple                   | **DiaDraw: Open Example…**            |
| Dessiner un fichier `.draw` ouvert    | **DiaDraw: Open Preview to the Side** |
| Utiliser le canevas seul              | **DiaDraw: Open Canvas**              |
| Reprendre le fichier d’un autre outil | **DiaDraw: Import Diagram…**          |

L’icône **DiaDraw** de la barre d’activité (Activity Bar) ouvre un panneau latéral avec les vues du diagramme et les formes que vous pouvez ajouter.

**DiaDraw: Get Started** est une présentation en trois étapes.

## Dans le texte

| Ce que vous avez                                 | Comment                                                                 |
| ------------------------------------------------ | ----------------------------------------------------------------------- |
| Coloration syntaxique                            | Dans les fichiers `.draw`, et dans les blocs ` ```diadraw ` en Markdown |
| Les erreurs pendant la frappe                    | Dans le texte et dans le panneau Problems                               |
| Des suggestions                                  | Pendant la frappe, ou avec la touche que votre éditeur leur réserve     |
| Ce qu’est un nom                                 | Survolez-le                                                             |
| Un saut vers l’endroit où un élément est déclaré | **Go to Definition**                                                    |
| Les parties du fichier                           | Outline                                                                 |
| La correction d’un nom mal orthographié          | L’ampoule, ou **Quick Fix…**                                            |
| Un texte bien rangé                              | **Format Document**                                                     |

## Sur le canevas

Le canevas fonctionne comme dans l’application web, [le guide](README.md) vaut donc aussi ici : [déplacer](moving.md), [relier](relationships.md), [ajouter des notes](annotating-a-view.md) et le reste. Chaque changement sur le canevas est une étape pour Undo dans VS Code.

Certaines choses ont une autre place dans VS Code :

| Pour                                  | Dans VS Code                                               |
| ------------------------------------- | ---------------------------------------------------------- |
| Ajouter une forme                     | Le panneau latéral, **Add Shape** sur le canevas, ou Maj+A |
| Modifier une forme ou une ligne       | **Properties** dans la barre du canevas                    |
| Choisir, ajouter ou renommer une vue  | Cliquez sur le nom de la vue au-dessus du canevas          |
| Présenter le diagramme                | **DiaDraw: Present Diagram**                               |
| L’exporter                            | **DiaDraw: Export Diagram…**                               |
| Le partager sous forme de lien        | **DiaDraw: Share Link…**                                   |
| Passer du texte au canevas et revenir | **Reveal on Canvas**, **Reveal in Source**                 |

Tant que le texte a une erreur, le canevas la montre et ne peut pas être modifié.

## Ce qui diffère de l’application

- Les pages PDF sont des images. Pour des dessins qui restent nets, exportez en SVG.
- Il n’y a pas de connexion à Google Drive ni à OneDrive ici. Ouvrez un dossier qu’ils synchronisent avec votre ordinateur.
- [Les tutoriels de l’application](tutorials.md) ne fonctionnent que dans les applications web et de bureau.

## Réglages

Cherchez `diadraw` dans les réglages. Les trois sont désactivés au départ.

| Réglage                      | Rôle                                                                         |
| ---------------------------- | ---------------------------------------------------------------------------- |
| **Check Notation**           | Avertit des formes étrangères à [la notation de leur vue](notation-check.md) |
| **Format: Wrap Properties**  | Met les propriétés des longues instructions sur leurs propres lignes         |
| **Format: Group Statements** | Range un modèle en éléments, connexions et scénarios à la mise en forme      |

Le retrait suit la taille de tabulation de l’éditeur.

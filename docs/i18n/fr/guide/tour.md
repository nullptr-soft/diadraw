# Un tour de l’application

L’application web et l’application de bureau ont la même fenêtre. Cette page en nomme les parties et dit où trouver ce que l’on cherche d’abord.

![La fenêtre de l’application, avec douze parties numérotées : les menus, le sélecteur Source, Split et Canvas, trois boutons, le texte, la ligne d’état, l’annulation, Add shape, les vues, le canevas, le zoom, la grille et Properties](images/window.png)

## Les parties de la fenêtre

| Partie                                      | Rôle                                                                                                                            |
| ------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------- |
| 1 · Les menus                               | Toutes les commandes. Dans l’application de bureau, elles sont dans la barre de menus de votre système ou en haut de la fenêtre |
| 2 · **Source**, **Split**, **Canvas**       | Montrent le texte, les deux, ou le canevas seul. Voir [Masquer le texte et les propriétés](panels.md)                           |
| 3 · **Present**, **Share link**, **Export** | Montrent le diagramme en plein écran, copient un lien qui le contient, ou l’enregistrent comme image ou comme fichier           |
| 4 · Le texte                                | Le diagramme sous forme de texte. C’est ce que DiaDraw enregistre                                                               |
| 5 · La ligne d’état                         | Combien de problèmes a le texte, et où est le curseur. Cliquez sur un nombre de problèmes pour aller au premier                 |
| 6 · Annuler et rétablir                     | Un seul historique pour le texte et le canevas                                                                                  |
| 7 · **Add shape**                           | Toutes les formes telles qu’elles sont dessinées, avec une recherche. Voir [Ajouter une forme](#ajouter-une-forme)              |
| 8 · La vue                                  | La vue que dessine le canevas. La liste sert aussi à ajouter, renommer et supprimer des [vues](what-a-view-shows.md)            |
| 9 · Le canevas                              | La vue, dessinée. Ce que vous changez ici s’écrit dans le texte                                                                 |
| 10 · Le zoom                                | Réduire, revenir à 100 %, agrandir, et **Fit view**                                                                             |
| 11 · La grille                              | Affiche ou masque [la grille](grid.md)                                                                                          |
| 12 · **Properties**                         | Le nom, le type et l’apparence de ce qui est sélectionné. Le bouton au-dessus ouvre et ferme le panneau                         |

La barre sombre à côté du bloc sélectionné contient ce que l’on fait le plus avec un bloc : **Rename**, **Connect**, **Duplicate** et, sous les trois points, le reste.

## Un diagramme, deux côtés

Un document a un `model`, qui dit ce qui existe, et une ou plusieurs vues `view`. Le canevas dessine une vue à la fois.

- Changez le texte, et le canevas suit pendant que vous écrivez.
- Changez le canevas, et seules les lignes concernées sont réécrites dans le texte.
- Sélectionnez un bloc sur le canevas, et le texte marque la ligne qui le déclare.

Une erreur dans le texte est soulignée, et une ligne au-dessus du canevas dit ce qui ne va pas. Le reste du diagramme continue de se dessiner.

## Ajouter une forme

Cliquez sur **Add shape**, ou appuyez sur Maj+A. La liste commence par les formes courantes, puis viennent les bibliothèques : organigrammes, UML, ER, BPMN, C4, les clouds et d’autres.

![Add shape avec la bibliothèque Flowchart choisie : ses types par groupe, chacun avec une petite image](images/add-shape.png)

## Où trouver les choses

| Pour                                      | Utilisez                                                                                                                       |
| ----------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------ |
| Ouvrir et enregistrer des diagrammes      | Le menu **File** : des fichiers sur votre ordinateur, dans ce navigateur, ou dans [Google Drive ou OneDrive](cloud-storage.md) |
| Partir d’un exemple                       | **File ▸ Examples…**, qui range [les exemples](examples.md) par notation                                                       |
| Reprendre le diagramme d’un autre outil   | **File ▸ Import…** : Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN et CMMN. Voir [Importer et exporter](import-export.md) |
| Enregistrer une image                     | **Export** : [SVG, PNG, PDF et plus](exporting.md)                                                                             |
| Montrer le diagramme à quelqu’un          | **Share link** : le lien lui-même contient le document, il n’y a donc pas de serveur entre vous                                |
| Changer un bloc ou une ligne              | Sélectionnez-les, puis utilisez [le panneau Properties](element-properties.md)                                                 |
| Changer le texte d’un bloc ou d’une ligne | Double-cliquez dessus                                                                                                          |
| Relier deux blocs                         | Sélectionnez-en un, puis faites glisser la poignée ronde de son côté jusqu’à l’autre. Voir [Relations](relationships.md)       |
| Mettre le texte en ordre                  | **Edit ▸ Format source**. Voir [Mettre le texte en forme](formatting.md) pour ses réglages                                     |
| Voir les gestes et les touches            | **Help ▸ Mouse and keyboard**, ou F1                                                                                           |

## Faire le tour dans l’application

**Help ▸ Tutorials ▸ Take the tour** présente la même fenêtre par la pratique : quatre étapes, environ deux minutes. Voir [Les tutoriels de l’application](tutorials.md).

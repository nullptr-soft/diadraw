# Guide d’utilisation de DiaDraw

Ce guide s’adresse à celles et ceux qui dessinent avec DiaDraw, dans l’éditeur de texte, sur le canevas ou les deux. Il explique à quoi servent les fonctions et quand les utiliser. La syntaxe exacte se trouve dans la [référence du DSL](../dsl/README.md) ; le guide y renvoie au lieu de la répéter.

## Chapitres

### Se repérer

- [Qu’est-ce que DiaDraw ?](what-is-diadraw.md) : le texte et le canevas, le modèle et ses vues, ce que l’on peut dessiner, et quand un autre outil convient mieux.
- [Installer DiaDraw](install.md) : l’application web, qui ne demande aucune installation, l’application de bureau sur chaque système, la ligne de commande, et ce qui se compile à partir des sources.
- [Nouveautés](releases.md) : ce que chaque version a ajouté, et ce qu’il faut changer dans un diagramme écrit par une version plus ancienne.
- [Un tour de l’application](tour.md) : les parties de la fenêtre, numérotées sur une image, et où trouver ce que l’on cherche en premier.
- [Tutoriel sur le canevas](canvas-tutorial.md) : dessiner une petite boutique en ligne à la souris, en six étapes illustrées.
- [Aide-mémoire](cheat-sheet.md) : la partie du langage dont la plupart des diagrammes ont besoin, sur une page.
- [Trouver de l’aide](help.md) : le menu Help, la liste des gestes de la souris et des touches, et où changer une touche.
- [Les tutoriels de l’application](tutorials.md) : la visite et les autres tutoriels de **Help ▸ Tutorials**, ce que chacun enseigne et ce que ses étapes acceptent.
- [Masquer le texte et les propriétés](panels.md) : donner toute la fenêtre au canevas, afficher de nouveau le texte et le panneau, et présenter en plein écran.
- [Vider le canevas](clear-canvas.md) : recommencer le diagramme ouvert à zéro, quand l’application demande d’abord confirmation, et comment Undo le rétablit.

### Placer et organiser les formes

- [Déplacer des blocs](moving.md) : faire glisser un bloc, le placer par rapport à ses voisins, le faire entrer dans un conteneur ou en sortir, et en déplacer plusieurs à la fois.
- [Redimensionner et faire pivoter](resize-and-rotate.md) : agrandir, réduire ou tourner un bloc, et les lignes `size` et `rotate` qui le gardent.
- [Dispositions](layouts.md) : les algorithmes de disposition, lequel choisir, et comment les indications et les conteneurs fonctionnent avec eux.
- [Dessiner à la main dans les vues fixes](fixed-views.md) : déplacer et redimensionner des blocs, plier des lignes sur le canevas, et les lignes `pin` et `route` qui le gardent.
- [Grouper des formes](grouping.md) : mettre des formes dans un cadre avec un titre, ce qui le distingue d’un conteneur, et dégrouper.
- [La grille](grid.md) : afficher une grille sur le canevas, et comment les déplacements, les redimensionnements et les plis s’y alignent.
- [Les guides d’alignement](alignment-guides.md) : comment un bloc que l’on fait glisser s’aligne sur les blocs qui l’entourent, et comment désactiver cela.

### Lignes

- [Relations](relationships.md) : relier des éléments, flèches et libellés, ports et interfaces, et dessiner une ligne sous forme de connecteurs.
- [Rebrancher des lignes](reconnecting-lines.md) : déplacer l’extrémité d’une ligne vers un autre élément, un port ou une autre ligne, et ce que le canevas écrit.
- [Extrémités et styles de trait](line-styles.md) : flèches, losanges, pattes de corbeau et autres extrémités, et lignes pointillées, doubles, courbes et arrondies.
- [Les propriétés d’une relation sur le canevas](relationship-properties.md) : le panneau d’une ligne, ses extrémités, son type et son nom, et les noms qui sont refusés.
- [Identifiants et noms des relations](relationship-ids.md) : l’identifiant que porte chaque ligne, quand donner un nom à une ligne, et ce que deviennent l’un et l’autre quand on la rebranche.

### Vues

- [Ce que montre une vue](what-a-view-shows.md) : choisir ce dont une vue parle et ce qu’elle montre, retirer une forme d’une seule vue, et l’ordre des vues.
- [Annoter une vue](annotating-a-view.md) : ajouter des notes, du texte, des cadres et des légendes à une vue, les modifier et les attacher, et en faire partir des flèches.
- [Modifier les étapes d’un diagramme de séquence](scenario-steps.md) : le panneau Steps, ajouter et saisir des étapes, les faire entrer dans des cadres ou en sortir, les supprimer, le titre du scénario, et supprimer un scénario avec ses vues.
- [Vérifier la notation d’une vue](notation-check.md) : les avertissements sur les formes et les lignes étrangères à la notation d’une vue, et comment cette notation est déterminée.

### Propriétés et apparence

- [Modifier les propriétés sur le canevas](element-properties.md) : le panneau Properties d’un élément, ce qu’écrit chaque champ, et les descriptions.
- [Renommer un élément](renaming.md) : depuis le panneau Properties, le canevas ou le texte, et ce qui suit le nouveau nom.
- [L’apparence d’un élément](element-look.md) : sa forme, les réglages de la section Appearance, la palette et le sélecteur de couleurs, et le bloc de style qu’ils écrivent.
- [Styles et thèmes sur le canevas](styles-and-themes.md) : les blocs de style pour les types, les étiquettes et les relations, et les couleurs prédéfinies.
- [Les thèmes sur le canevas](themes.md) : choisir un thème intégré pour le document ou pour une vue, et créer le vôtre avec ses clés et ses règles.

### Travailler dans le texte

- [La complétion pendant la frappe](completion.md) : la liste de ce qui convient au point d’insertion, quand elle s’ouvre, les touches qu’elle utilise, et ce qu’elle propose à chaque endroit.
- [Mettre le texte en forme](formatting.md) : ce que Format source change, ce qu’il laisse tel quel, et ses réglages.
- [Replier des blocs dans le texte](folding.md) : cacher un bloc `model`, `view` ou de conteneur derrière la flèche de la marge, et le montrer de nouveau.
- [Retirer les propriétés d’importation](import-properties.md) : enlever ce qu’une importation a gardé pour draw.io ou Structurizr d’un diagramme qui n’y retournera pas.

### Fichiers et partage

- [Exporter un diagramme](exporting.md) : les formats, le nom du fichier, et une seule vue ou toutes.
- [Google Drive et OneDrive](cloud-storage.md) : ouvrir et enregistrer des diagrammes dans l’un ou l’autre service, ce que DiaDraw y voit, et enregistrer votre propre version compilée.

### Types de diagrammes

- [Exemples](examples.md) : les dix-sept diagrammes d’exemple fournis avec les applications, ce que montre chacun, et comment en ouvrir un.
- [Diagrammes C4](c4-diagrams.md) : personnes, systèmes, conteneurs et composants dans un seul modèle, avec une vue par niveau.
- [Dessiner des organigrammes sur le canevas](flowcharts.md) : ajouter des symboles, changer le type d’une étape ou d’une ligne, travailler à l’intérieur d’une boucle, et attacher des commentaires.
- [Diagrammes de séquence](sequence-diagrams.md) : messages, réponses, choix et boucles comme étapes d’un scénario.
- [Dessiner des diagrammes UML sur le canevas](uml.md) : ajouter les types d’UML, des éléments à l’intérieur d’un autre et sur son bord, les compartiments, et les lignes vers une interface.
- [Dessiner des diagrammes ER sur le canevas](er-diagrams.md) : ajouter des entités, des attributs et des associations, les clés, la cardinalité de chaque extrémité, les ensembles de catégories et les arcs exclusifs.
- [Diagrammes BPMN](bpmn-diagrams.md) : événements, tâches, passerelles, pools et couloirs.
- [Diagrammes AWS et Google Cloud](cloud-diagrams.md) : les services par leur nom, avec les icônes et les cadres de chaque fournisseur.
- [Diagrammes libres](freeform-diagrams.md) : des blocs là où vous les mettez, avec l’apparence que vous leur donnez.

### Agents, documents et code

- [Importer et exporter](import-export.md) : les outils dont DiaDraw lit et écrit les fichiers, et ce que chaque importation reprend.
- [La ligne de commande](command-line.md) : vérifier, dessiner, mettre en forme et convertir des diagrammes dans un terminal, un script ou une CI.
- [DiaDraw dans VS Code](vscode.md) : les commandes de l’extension, ce qu’elle ajoute au texte et au canevas, et ses réglages.
- [Dessiner avec des agents IA](agents.md) : le serveur MCP (`diadraw mcp`) et la compétence pour Claude Code, avec lesquels un agent écrit, vérifie, dessine et corrige des diagrammes.
- [Diagrammes dans Markdown](markdown.md) : écrire un diagramme dans un bloc ` ```diadraw `, et le dessiner sur un site de documentation ou dans le navigateur.
- [Diagrammes dans Confluence](confluence.md) : la macro DiaDraw pour Confluence Cloud, son éditeur, et la publication de fichiers `.draw` d’un dépôt sur des pages.
- [DiaDraw depuis Python](python.md) : le paquet `diadraw`, qui vérifie, met en forme, dessine et importe des diagrammes depuis un script.

### Nous joindre

- [Signaler un bogue et donner son avis](feedback.md) : les deux formulaires, ce que l’application remplit pour vous, et ce qu’elle n’envoie jamais.
- [Le code de DiaDraw](code.md) : pour qui modifie DiaDraw ou l’appelle depuis un programme : comment il est construit, comment le texte est lu, et les noms du modèle.

<!-- repository-only -->

_Ce guide a été écrit avec l’aide de l’IA. Vous avez trouvé une erreur ? [Dites-le-nous](https://github.com/nullptr-soft/diadraw/issues/new?template=feedback.yml)._

<!-- /repository-only -->

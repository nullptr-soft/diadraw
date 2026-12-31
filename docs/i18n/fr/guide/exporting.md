# Exporter un diagramme

**File ▸ Export** enregistre un diagramme en SVG, PNG, PDF, draw.io ou BPMN. La boîte de dialogue montre la vue actuelle et demande trois choses :

| Elle demande  | Ce qu’il faut savoir                                                                              |
| ------------- | ------------------------------------------------------------------------------------------------- |
| **File name** | C’est au départ le nom du diagramme. Tapez le nom sans extension ; le format ajoute la sienne     |
| **Format**    | SVG et PNG contiennent une vue. PDF, draw.io et BPMN contiennent une page pour chaque vue incluse |
| **Include**   | La vue actuelle, ou toutes les vues                                                               |

Toutes les vues en SVG ou PNG donnent un fichier par vue. Son nom est le nom du fichier, un tiret et la vue : `shop-Containers.svg`, `shop-Components.svg`.

## Où vont les fichiers

| Application           | Un fichier                                                             | Plusieurs fichiers                                                                 |
| --------------------- | ---------------------------------------------------------------------- | ---------------------------------------------------------------------------------- |
| Application web       | Le navigateur le télécharge                                            | Le navigateur télécharge chacun d’eux                                              |
| Application de bureau | Une boîte de dialogue d’enregistrement s’ouvre avec le nom déjà rempli | Vous choisissez un dossier ; l’application demande avant de remplacer des fichiers |

## PDF

Chaque page a la taille de sa vue, et reste nette à tous les zooms. Le texte est dans la police que le diagramme utilise sur le canevas, et vous pouvez le sélectionner, y chercher et le copier.

Quelques éléments y sont mis sous forme d’images, à 288 points par pouce, car le PDF ne peut pas les contenir comme dessins ou comme texte :

- les noms en chinois, japonais, coréen, arabe ou hébreu, et les émojis
- le texte dans une police à vous (`fontFamily`), autre que Helvetica et Arial
- les formes de bibliothèque et les images importées avec des dégradés, des ombres ou des photographies

Ils ont le même aspect que sur le canevas, mais leur texte ne peut pas être sélectionné.

## draw.io

Un composant UML qui énumère ses interfaces devient dans draw.io un bloc de classe, avec une ligne pour chaque nom. Un tel bloc ne peut pas contenir d’autres éléments, un composant qui en contient est donc exporté sans ses listes. L’application le dit après l’exportation.

Une vue dont la notation dessine les éléments du modèle à d’autres endroits, comme `er:chen` ou `uml:interfacelists`, est exportée telle que sa bibliothèque la dessine sans la notation. L’application le dit aussi.

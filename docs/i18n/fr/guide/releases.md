# Nouveautés

Ce que chaque version de DiaDraw a ajouté, en commençant par la plus récente, et ce qu’il faut changer dans un diagramme écrit par une version plus ancienne.

L’[application web](https://nullptr-soft.github.io/diadraw/app/) est toujours à la dernière version. L’application de bureau et la ligne de commande sont sur [la page des versions](https://github.com/nullptr-soft/diadraw/releases), qui ne les a pas toutes. **Help ▸ About DiaDraw** montre la version que vous avez.

## Ouvrir un diagramme plus ancien

DiaDraw n’a pas atteint la version 1.0, son langage change donc encore.

### Ce qui est maintenant une erreur

L’erreur montre quoi écrire, et le reste du diagramme continue de se dessiner. Tout ceci est arrivé avec la version 0.0.27 :

| Avant                                                 | Maintenant                                                                                                               |
| ----------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------ |
| `use "uml"`                                           | `import "uml"`                                                                                                           |
| Plusieurs instructions sur une ligne                  | [Une instruction par ligne](../dsl/lines.md#4-une-instruction-par-ligne)                                                 |
| `tag "x"` sous un élément, sans retrait               | [En retrait sous lui](../dsl/lines.md#2-une-ligne-plus-en-retrait-continue-linstruction)                                 |
| Un élément dans une personne, une décision ou un port | [À côté](../dsl/what-can-contain-other-elements.md)                                                                      |
| `n = note "…"` dans le modèle                         | [Une note dans la vue](annotating-a-view.md)                                                                             |
| Une broche ou un point d’entrée `uml` tout seul       | [Dans son action ou son état](uml.md#broches-points-dentrée-et-points-de-sortie)                                         |
| Un diagramme importé de draw.io                       | Importez-le de nouveau, ou déplacez l’apparence dans des blocs de style sous [`theme drawio`](themes.md#le-thème-drawio) |

### Ce qui est dessiné autrement

Ici, il n’y a pas d’erreur :

| Depuis       | Quoi                                                | Maintenant                                                                                                         |
| ------------ | --------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------ |
| 0.0.20       | Un élément sans couleur à lui                       | Est gris, et non indigo                                                                                            |
| 0.0.27       | `exclude shop`                                      | Prend aussi [ce qui est à l’intérieur de `shop`](../dsl/views-and-scenarios.md#ce-qui-est-à-lintérieur-part-aussi) |
| 0.0.27       | `size shop 600, 400` sur un conteneur               | [Lui donne au moins cette taille](resize-and-rotate.md#redimensionner-un-conteneur)                                |
| 0.0.27       | Une broche `uml` dans une action                    | [Se place sur le bord](uml.md#broches-points-dentrée-et-points-de-sortie)                                          |
| Après 0.0.32 | `pin shop.db at 40, 40`                             | [Compte à partir du coin de `shop`](fixed-views.md#les-blocs-dans-un-conteneur), et non de la page                 |
| Après 0.0.32 | `rotate shop 90` sur un conteneur                   | [Le fait pivoter](resize-and-rotate.md#faire-pivoter-un-conteneur)                                                 |
| Après 0.0.32 | Les attributs d’un élément qui en contient d’autres | [Sont dessinés au-dessus de ceux-ci](../dsl/compartments-and-ends.md#avec-des-enfants-dans-la-vue)                 |

## Après 0.0.32

Pas encore dans une version numérotée.

### Placer et grouper

| Nouveau                                                                     | Lisez                                                                                      |
| --------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------ |
| Grouper des formes, les faire entrer dans un groupe et en sortir, dégrouper | [Grouper des formes](grouping.md)                                                          |
| Faire pivoter un conteneur avec ce qu’il contient                           | [Faire pivoter un conteneur](resize-and-rotate.md#faire-pivoter-un-conteneur)              |
| Mettre des formes dans une même couche, ou dans la première ou la dernière  | [Choisir une couche](moving.md#choisir-une-couche-depuis-le-menu)                          |
| Monter et descendre une forme dans le texte                                 | [L’ordre dans le texte](moving.md#changer-lordre-dans-le-texte)                            |
| Monter et descendre une vue parmi les vues                                  | [L’ordre des vues](what-a-view-shows.md#lordre-des-vues)                                   |
| Fixer l’endroit où une ligne touche un bloc                                 | [Extrémités fixes](fixed-views.md#où-une-ligne-touche-ses-blocs)                           |
| Terminer une ligne sur une autre ligne                                      | [Terminer une ligne sur une ligne](reconnecting-lines.md#terminer-une-ligne-sur-une-ligne) |

### Texte et propriétés

| Nouveau                                                                          | Lisez                                                            |
| -------------------------------------------------------------------------------- | ---------------------------------------------------------------- |
| Une visite et cinq tutoriels dans **Help ▸ Tutorials**                           | [Les tutoriels de l’application](tutorials.md)                   |
| Modifier des libellés de plusieurs lignes sur le canevas et dans **Properties**  | [Propriétés](element-properties.md)                              |
| Attacher une note en la déposant, et la modifier entièrement dans **Properties** | [Annoter une vue](annotating-a-view.md)                          |
| Renommer et supprimer un thème                                                   | [Thèmes](themes.md#renommer-et-supprimer-un-thème)               |
| Modifier le titre d’un scénario                                                  | [Le titre du scénario](scenario-steps.md#le-titre-du-scénario)   |
| Supprimer un scénario avec ses vues                                              | [Supprimer un scénario](scenario-steps.md#supprimer-un-scénario) |

Une modification sur le canevas garde maintenant les commentaires et les lignes inachevées du texte.

### Langage, importation et exportation

| Nouveau                                                                                 | Lisez                                                                                                                 |
| --------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------- |
| `align`, `pin … first` et `pin … last` pour tous les éléments qui portent une étiquette | [Des indications qui choisissent par étiquette](../dsl/semantics.md#indications-qui-choisissent-par-étiquette)        |
| Les interfaces d’un composant sous forme de liste dans son bloc                         | [Les interfaces sous forme de listes](../dsl/provided-and-required-interfaces.md#les-interfaces-sous-forme-de-listes) |
| Exporter un PDF sans la boîte d’impression du navigateur                                | [Exporter](exporting.md#pdf)                                                                                          |
| Retirer les propriétés qu’une importation a laissées                                    | [Propriétés d’importation](import-properties.md)                                                                      |
| Les diagrammes d’états de PlantUML dans la notation d’UML                               | [Importer et exporter](import-export.md#plantuml)                                                                     |

## De 0.0.30 à 0.0.32

29 décembre 2026.

- **Properties** permet de choisir [ce que montre une vue](what-a-view-shows.md#choisir-ce-quelle-montre).
- **Properties** règle [la flèche d’une ligne](relationship-properties.md).

## 0.0.29

29 décembre 2026. Un bloc déplacé dans un conteneur est [placé par la disposition](moving.md#où-le-bloc-est-placé).

## 0.0.27 et 0.0.28

29 décembre 2026. Le plus grand changement jusqu’ici. L’application de bureau est maintenant [l’application web dans sa propre fenêtre](install.md#lapplication-de-bureau), sur macOS, Linux et Windows, et les anciennes applications propres à chaque système ont disparu.

### Le canevas et VS Code

| Nouveau                                                                           | Lisez                                                                              |
| --------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------- |
| Le canevas, **Add shape** et **Properties** dans VS Code                          | [DiaDraw dans VS Code](vscode.md)                                                  |
| Notes, textes, cadres et légendes dans **Add shape**                              | [En ajouter](annotating-a-view.md#en-ajouter-une)                                  |
| Une flèche à partir d’une note                                                    | [Dessiner une flèche](annotating-a-view.md#dessiner-une-flèche)                    |
| Régler la disposition, la direction et l’espacement d’une vue dans **Properties** | [Dispositions](layouts.md#régler-la-disposition-depuis-le-canevas)                 |
| Retirer une forme d’une seule vue, ou l’ajouter à une seule                       | [Ce que montre une vue](what-a-view-shows.md#retirer-une-forme-dune-seule-vue)     |
| Déposer un bloc dans tout bloc qui peut en contenir un                            | [Déplacer un bloc dans un conteneur](moving.md#déplacer-un-bloc-dans-un-conteneur) |

### Le langage

| Nouveau                                                              | Lisez                                                                           |
| -------------------------------------------------------------------- | ------------------------------------------------------------------------------- |
| Un modèle en plusieurs fichiers                                      | [Modèles en plusieurs fichiers](../dsl/models-in-several-files.md)              |
| Des couleurs par leur nom, avec un avertissement pour un nom inconnu | [Couleurs](../dsl/styles-and-themes.md#les-couleurs)                            |
| `labelAt` : le libellé d’une ligne au début, au milieu ou à la fin   | [Clés de style des lignes](../dsl/line-style-keys.md)                           |
| `kindText` : masque `[Container]` sous un nom                        | [L’apparence d’un élément](element-look.md)                                     |
| Un thème qui dessine comme draw.io, pour ses importations            | [Le thème draw.io](themes.md#le-thème-drawio)                                   |
| Un avertissement pour une indication qui ne peut pas être respectée  | [Les indications restent valables](layouts.md#les-indications-restent-valables) |

## De 0.0.24 à 0.0.26

24 décembre 2026.

- Une nouvelle apparence pour l’application et ses boîtes de dialogue, et une seule boîte **Export** pour une vue ou pour toutes.
- Un [titre et une description](element-properties.md#le-titre-et-la-description-du-modèle) pour le modèle.
- Les lignes qui partent d’un même port ne se croisent plus.

## De 0.0.20 à 0.0.23

23 décembre 2026.

| Nouveau                                                              | Lisez                                                                                   |
| -------------------------------------------------------------------- | --------------------------------------------------------------------------------------- |
| Une vérification qu’une vue s’en tient à une notation                | [Vérifier la notation d’une vue](notation-check.md)                                     |
| Des guides qui alignent sur les autres le bloc que l’on fait glisser | [Les guides d’alignement](alignment-guides.md)                                          |
| Les interfaces UML en boule et en réceptacle                         | [Joindre un réceptacle à une boule](relationships.md#joindre-un-réceptacle-à-une-boule) |
| Un diagramme de séquence depuis le menu des vues                     | [Modifier les étapes d’un diagramme de séquence](scenario-steps.md)                     |
| Lignes droites                                                       | [Le tracé des lignes](line-styles.md#le-tracé)                                          |
| Des lignes sur une même voie, dessinées côte à côte                  | [Des lignes sur une même voie](../dsl/routes.md#lignes-sur-une-même-voie)               |

## De 0.0.17 à 0.0.19

20 et 21 décembre 2026.

| Nouveau                                                                                | Lisez                                                                              |
| -------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------- |
| La barre de menus et la barre d’outils, à la place d’un ruban                          | [Un tour de l’application](tour.md)                                                |
| **Add shape** cherche dans toutes les bibliothèques, et s’ouvre avec Maj+A             | [Ajouter une forme](tour.md#ajouter-une-forme)                                     |
| Le texte marque ce qui est sélectionné sur le canevas, et inversement                  | [Un diagramme, deux côtés](tour.md#un-diagramme-deux-côtés)                        |
| **Present** montre un diagramme en plein écran                                         | [Présenter](panels.md#présenter)                                                   |
| Des styles prédéfinis qu’applique une étiquette                                        | [Styles prédéfinis](../dsl/predefined-styles.md)                                   |
| Déplacer et supprimer des notes, des textes, des cadres et des légendes sur le canevas | [En déplacer](annotating-a-view.md#les-déplacer-les-redimensionner-et-les-retirer) |
| Un glissement le long d’une rangée écrit un `order`                                    | [Placer par rapport aux voisins](moving.md#placer-par-rapport-aux-voisins)         |

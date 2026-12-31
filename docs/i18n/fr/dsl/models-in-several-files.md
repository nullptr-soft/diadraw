# Modèles en plusieurs fichiers

Un modèle peut être réparti sur plusieurs fichiers. `import` lit un autre fichier `.draw` et ajoute à celui-ci ce qu’il déclare. Un même modèle, gardé à un seul endroit, peut ainsi être dessiné par plusieurs fichiers :

```
// people.draw
model {
  customer = person "Customer"
  bank = system "Bank" tag "external"
}
```

```
// checkout.draw
import "people.draw"

model {
  shop = system "Shop"
  customer -> shop "buys from"
  shop -> bank "takes payments"
}

view checkout { include * }
```

## Ce que désigne une ligne d’importation

`import` importe aussi une bibliothèque (`import "uml"`, voir [Importer une bibliothèque](../libraries/importing.md)). Une chaîne qui se termine par `.draw` désigne un fichier, et toute autre chaîne une bibliothèque. Le chemin d’un fichier se termine donc toujours par `.draw`.

La chaîne est le chemin du fichier depuis le dossier du fichier qui l’écrit, avec `/` entre les dossiers sur tous les systèmes : `"people.draw"`, `"shared/people.draw"`, `"../model/people.draw"`.

| Écrit                               | Résultat                                                                      |
| ----------------------------------- | ----------------------------------------------------------------------------- |
| `as` après un fichier               | Une erreur : les noms d’un fichier s’utilisent comme ils y sont écrits        |
| Un chemin absolu, une URL ou un `\` | Une erreur, pour qu’un dossier de fichiers s’ouvre partout où il est récupéré |

Ici, `import` lit un fichier `.draw`. Amener dans DiaDraw un fichier d’un autre format (draw.io, PlantUML, Mermaid, …), c’est le convertir avec les importateurs (voir [Règles de réécriture](round-trip-rules.md)), qu’une ligne `import` ne lance pas.

## Ce qu’apporte une importation

| Du fichier importé                                  | Apporté                                       |
| --------------------------------------------------- | --------------------------------------------- |
| Ses importations de bibliothèques                   | Oui                                           |
| Ses types, ses thèmes et ses blocs de style         | Oui                                           |
| Son modèle : éléments, lignes, groupes et scénarios | Oui                                           |
| Ce que le fichier importe lui-même                  | Oui                                           |
| Ses vues                                            | Non : chaque fichier dessine ses propres vues |
| Le `theme` qu’il choisit                            | Non                                           |

## Un seul espace de noms

Les identifiants importés s’utilisent comme ils sont écrits là-bas (`customer`, et non `people.customer`) : les fichiers partagent un même espace de noms.

| Déclaré dans deux fichiers                                     | Résultat                                                                       |
| -------------------------------------------------------------- | ------------------------------------------------------------------------------ |
| Un élément, une ligne nommée, un scénario, un type ou un thème | Une erreur qui nomme l’autre fichier                                           |
| Des lignes sans nom entre les deux mêmes éléments              | Elles sont numérotées, comme dans un seul fichier                              |
| Un `group "Backend"`                                           | Deux cadres avec le libellé Backend, comme pour deux groupes d’un seul fichier |

Les groupes ne sont pas des noms. On place un élément dans un groupe dans le fichier qui déclare ce groupe.

Un nom apporté par une importation ne peut pas être un type de ce fichier ou d’une autre importation, ni l’inverse : l’erreur dit quel fichier déclare quoi.

## Des bibliothèques dans plusieurs fichiers

| Deux fichiers importent                           | Résultat                                  |
| ------------------------------------------------- | ----------------------------------------- |
| La même bibliothèque sous le même alias           | Permis                                    |
| Deux bibliothèques différentes sous un même alias | Une erreur sur l’`import`                 |
| Deux plages de versions d’une même bibliothèque   | Un avertissement qui dit laquelle est lue |

## Blocs de style

Les blocs de style apportés par une importation viennent avant ceux du fichier, donc ceux du fichier gagnent quand les deux règlent une même clé.

Chaque fichier vérifie ses propres blocs de style par rapport à ce qu’il déclare et importe. Pour partager une apparence dans un fichier à part, écrivez des blocs pour des étiquettes et des types (`style tag "external" { … }`). Un bloc pour un élément que seuls les fichiers importateurs déclarent provoque un avertissement quand on ouvre le fichier du bloc, pas dans les fichiers qui l’importent.

## Fichiers lus une fois, cycles et erreurs

| Cas                                                                                   | Résultat                                                     |
| ------------------------------------------------------------------------------------- | ------------------------------------------------------------ |
| Un fichier importé par plusieurs des fichiers qu’un document importe                  | Il est lu une seule fois                                     |
| Un fichier qui importe un fichier qui l’importe à son tour, même après un long détour | Une erreur qui nomme toute la chaîne                         |
| Un fichier importé deux fois par le même fichier                                      | Un avertissement                                             |
| Un fichier impossible à lire                                                          | Une erreur sur son chemin                                    |
| Une erreur dans un fichier importé                                                    | Une erreur avec le nom de ce fichier, la ligne et la colonne |
| Un avertissement dans un fichier importé                                              | Il s’affiche quand ce fichier est ouvert                     |
| Une importation dans un nouveau document                                              | Une erreur jusqu’à l’enregistrement du document              |

L’erreur d’un fichier importé se lit `people.draw:3:5: …`. Un nouveau document n’a pas encore de dossier, c’est pourquoi ses importations sont des erreurs.

## Sur le canevas

Sur le canevas, vous pouvez inclure un élément importé dans une vue, l’épingler, le redimensionner, le pivoter, le relier et tracer ses lignes : ces instructions s’écrivent dans ce fichier.

Changer ce que déclare l’importation est refusé, avec un message qui nomme le fichier à ouvrir, et DiaDraw n’écrit jamais dans ce fichier quoi que ce soit d’importé. Ces changements sont refusés :

- renommer ou supprimer un élément importé
- le modifier dans le panneau Properties
- lui ajouter un enfant
- placer un élément dans un groupe importé
- modifier un bloc de style apporté par l’importation

## D’où sont lus les fichiers importés

L’application web lit les fichiers importés à l’endroit d’où le diagramme a été ouvert :

| D’où le diagramme a été ouvert            | D’où sont lues ses importations                                                                          |
| ----------------------------------------- | -------------------------------------------------------------------------------------------------------- |
| Un fichier dans l’application de bureau   | Le dossier du fichier                                                                                    |
| Ce navigateur, Google Drive ou OneDrive   | Les autres diagrammes au même endroit : `import "people.draw"` trouve le diagramme `people`              |
| Un fichier ouvert seul dans un navigateur | Nulle part : la page ne peut lire aucun dossier pour lui, ses importations ne peuvent donc pas être lues |

Les applications relisent les fichiers importés quand l’un d’eux change sur le disque. Le serveur de langage les relit à chaque modification.

Certains outils reçoivent un texte sans fichier d’où lire des importations : la mise en forme d’une chaîne par l’ABI C, la bibliothèque Python ou le `parse` du module WebAssembly. Un tel outil signale les importations du texte comme des erreurs et réécrit les lignes `import` telles quelles.

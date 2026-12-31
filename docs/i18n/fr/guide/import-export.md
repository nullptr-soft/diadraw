# Importer et exporter

DiaDraw lit les fichiers de sept autres outils et formats, et écrit cinq formats.

| Format                           | Importation                                     | Exportation            |
| -------------------------------- | ----------------------------------------------- | ---------------------- |
| [Mermaid](#mermaid)              | `.mmd`, `.mermaid`                              |                        |
| [PlantUML](#plantuml)            | `.puml`, `.plantuml`                            |                        |
| [Structurizr](#structurizr)      | `.dsl`, `.json`                                 |                        |
| [draw.io](#drawio)               | `.drawio`, `.xml`, `.drawio.svg`, `.drawio.png` | `.drawio`              |
| [BPMN](#bpmn-dmn-et-cmmn)        | `.bpmn`, `.xml`                                 | `.bpmn`                |
| [DMN et CMMN](#bpmn-dmn-et-cmmn) | `.dmn`, `.cmmn`, `.xml`                         |                        |
| Images                           |                                                 | `.svg`, `.png`, `.pdf` |

## Comment importer

| Où                                           | Comment                                                         |
| -------------------------------------------- | --------------------------------------------------------------- |
| L’application web et l’application de bureau | **File ▸ Import…**, choisissez le format, puis **Choose file…** |
| VS Code                                      | **DiaDraw: Import Diagram…**                                    |
| La ligne de commande                         | `diadraw import diagram.mmd -o diagram.draw`                    |

Le résultat est un nouveau document. Le fichier importé ne change pas.

Ce qui n’a pas de place dans DiaDraw est laissé de côté, et vous en recevez la liste, avec sa ligne dans le fichier. L’application la montre au-dessus du canevas, VS Code dans le panneau Problems, et la ligne de commande l’affiche.

## Comment exporter

| Où                                           | Comment                                                 |
| -------------------------------------------- | ------------------------------------------------------- |
| L’application web et l’application de bureau | **File ▸ Export…**, ou **Export** dans la barre du haut |
| VS Code                                      | **DiaDraw: Export Diagram…**                            |
| La ligne de commande                         | `diadraw render diagram.draw -o diagram.svg`            |

[Exporter un diagramme](exporting.md) décrit la boîte de dialogue, les noms des fichiers et ce que contient un PDF.

## Mermaid

| Importé                                                          | Non importé                                             |
| ---------------------------------------------------------------- | ------------------------------------------------------- |
| Organigrammes, diagrammes de séquence, de classes, d’états et ER | Diagrammes de Gantt, camemberts et quadrants            |
| C4, cartes mentales, diagrammes d’exigences et d’architecture    | Parcours utilisateur, chronologies et graphes Git       |
|                                                                  | Tableaux Kanban, diagrammes en blocs et quelques autres |

Les styles, les icônes et les liens sont laissés de côté. DiaDraw dispose lui-même le diagramme.

## PlantUML

| Importé                                                                                | Non importé                      |
| -------------------------------------------------------------------------------------- | -------------------------------- |
| Diagrammes de classes, d’objets, de composants, de déploiement et de cas d’utilisation | Diagrammes de Gantt              |
| Diagrammes d’états, d’activité et de séquence                                          | Diagrammes de temps et de réseau |
| C4-PlantUML, cartes mentales et WBS                                                    | JSON, YAML et quelques autres    |

`!include` de C4-PlantUML fonctionne sans connexion à Internet : DiaDraw en a une copie.

## Structurizr

Le DSL et le JSON d’un espace de travail sont tous deux lus, avec tous les types de vues sauf les vues d’image. Une vue dynamique devient un [scénario](../dsl/scenarios.md), dessiné sous forme de lignes numérotées entre les blocs.

Le JSON contient des positions, ses blocs restent donc où ils étaient. À partir du DSL, c’est DiaDraw qui dispose les vues.

[Pièges pour les utilisateurs de Structurizr](../dsl/gotchas-for-structurizr-users.md) donne la liste des mots qui ont ici un autre sens.

## draw.io

Les blocs gardent leur position et leur taille, et les lignes leur tracé. Chaque page devient une vue.

| Vous voulez                               | Faites ceci                                                              |
| ----------------------------------------- | ------------------------------------------------------------------------ |
| Renvoyer plus tard le diagramme à draw.io | Laissez **Keep draw.io properties** coché                                |
| Avoir un texte propre                     | Décochez-le, ou [retirez les propriétés](import-properties.md) plus tard |
| Laisser DiaDraw disposer le diagramme     | Importez-le en ligne de commande avec `--geometry drop`                  |

Une image que draw.io a enregistrée avec le diagramme à l’intérieur est lue quand son nom se termine par `.drawio.svg` ou `.drawio.png`. Sinon, renommez-la.

Une exportation écrit chaque vue sous forme de page. [Diagrammes importés de draw.io](../dsl/drawio-diagrams.md) dit à quoi ressemble le texte.

## BPMN, DMN et CMMN

Les formes gardent leur position, et chaque diagramme du fichier devient une vue. Elles deviennent les types des bibliothèques [bpmn](../libraries/bpmn.md#importer-et-exporter), [dmn](../libraries/dmn.md) et [cmmn](../libraries/cmmn.md).

BPMN peut faire le chemin inverse : l’exportation écrit du BPMN 2.0 avec ses diagrammes.

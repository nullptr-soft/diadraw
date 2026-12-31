# Bibliothèques de formes

Une bibliothèque est un ensemble nommé et versionné de choses avec lesquelles un document peut dessiner. C’est par les bibliothèques qu’on étend DiaDraw : un plugin est une bibliothèque.

| Une bibliothèque contient | Ce que c’est                                                                |
| ------------------------- | --------------------------------------------------------------------------- |
| **Formes**                | Des dessins                                                                 |
| **Formes composites**     | Des formes dessinées à partir d’autres formes                               |
| **Types**                 | Des types d’éléments que le DSL n’a pas d’origine                           |
| **Types de relations**    | Des types de lignes, chacun avec son dessin                                 |
| **Fragments**             | Des morceaux de texte DiaDraw à insérer                                     |
| **Thèmes**                | Des thèmes qu’un document peut choisir                                      |
| **Notations**             | D’autres façons de dessiner les types de la bibliothèque                    |
| **Correspondances**       | Les noms que d’autres outils donnent à ses formes, lus par les importations |

Un document nomme les bibliothèques qu’il utilise, et l’application les trouve. Ni le dessin ni l’importation ne touchent jamais au réseau.

```
import "c4"
import "cloud-icons@^2.1" as icons

style user { shape c4:person }
style fn { shape icons:function }

model {
  user = person "User"
  fn = component "Handler" classifier "Node"
  user -> fn
}
```

Les deux blocs de style donnent chacun à un élément une forme d’une des bibliothèques. [Importer une bibliothèque](libraries/importing.md) explique la ligne `import` et la façon dont un document écrit les noms d’une bibliothèque.

## Chapitres

### Utiliser des bibliothèques

- [Importer une bibliothèque](libraries/importing.md) : la ligne `import`, son alias et sa plage de versions, et comment un document écrit les noms qu’ajoute une bibliothèque.
- [Trouver une bibliothèque](libraries/resolution.md) : où un `import` trouve sa bibliothèque : la version que fixe le fichier de verrouillage, le cache, puis les bibliothèques intégrées.
- [Les commandes diadraw lib](libraries/commands.md) : créer, construire, empaqueter, ajouter, installer et lister des bibliothèques en ligne de commande, et le fichier de verrouillage qu’écrit `lib add`.
- [Où apparaissent les bibliothèques](libraries/where-libraries-show-up.md) : ce que la CLI, le serveur de langage, l’éditeur web et le moteur de rendu font des bibliothèques d’un document.

### Bibliothèques intégrées

- [Bibliothèques intégrées](libraries/built-in-libraries.md) : les 21 bibliothèques fournies avec DiaDraw, dont les jeux d’icônes de PlantUML, et comment elles sont intégrées au moteur.
- [La bibliothèque c4](libraries/c4.md) : les types C4 qui ne sont pas intégrés, pour les applications de navigateur et mobiles, les environnements, les nœuds et l’infrastructure de déploiement, et les instances.
- [La bibliothèque uml](libraries/uml.md) : les types d’éléments d’UML par groupe, ses 25 types de relations avec leur dessin, et sa notation pour les listes d’interfaces.
- [La bibliothèque er](libraries/er.md) : les types entité-association et leurs faits, les lignes à patte de corbeau, les trois notations qu’une vue peut choisir, et ce qu’écrit l’importation Mermaid.
- [Les diagrammes ER et draw.io](libraries/er-drawio.md) : quelles pages draw.io sont lues comme des diagrammes ER, comment est lue chaque forme et chaque ligne, et ce que réécrit l’exportation.
- [La bibliothèque flowchart](libraries/flowchart.md) : les symboles et les types de lignes de l’organigramme, les types qui contiennent des étapes, et ce qu’en font l’exportation et l’importation draw.io.

### Processus, décisions et cas

- [La bibliothèque bpmn](libraries/bpmn.md) : les types de BPMN, les faits qui dessinent ses marques, ses lignes et ses fragments, l’importation et l’exportation, et les noms des versions antérieures.
- [La bibliothèque dmn](libraries/dmn.md) : les types et les exigences des diagrammes d’exigences de décision de DMN, les faits d’une décision, et ce qu’écrit l’importation.
- [La bibliothèque cmmn](libraries/cmmn.md) : les types des modèles de cas de CMMN, les faits qui dessinent ses marques, ses lignes, et ce qu’écrit l’importation.

### Icônes cloud et gabarits de draw.io

- [La bibliothèque aws](libraries/aws.md) : les services, ressources et groupes d’AWS sous forme de types, son thème, et comment les écrivent les importations PlantUML, Structurizr et draw.io.
- [La bibliothèque gcp](libraries/gcp.md) : les produits et les frontières de Google Cloud sous forme de types, son thème, et comment les écrivent les importations PlantUML, Structurizr et draw.io.
- [Gabarits de draw.io](libraries/drawio-stencils.md) : les jeux de gabarits de draw.io sous forme de bibliothèques, ce que permet leur licence, et deux façons d’utiliser votre propre copie.

### Écrire une bibliothèque

- [Le manifeste](libraries/manifest.md) : `diadraw-library.json`, avec un exemple, un tableau de ses champs, et ses thèmes, fragments, correspondances, types renommés et dépendances.
- [Formes et formes composites](libraries/shapes.md) : les clés d’une forme, les trois façons de donner son SVG, une bibliothèque qui accepte tout nom de forme, et les formes dessinées à partir d’autres formes.
- [Archives et nettoyage](libraries/bundles.md) : ce que `lib build` met dans une archive, et comment un dessin est nettoyé, à ce moment et chaque fois qu’il est dessiné.
- [Licences](libraries/licences.md) : la licence que porte chaque bibliothèque, les quatre résultats de la vérification, et les deux exceptions pour des fournisseurs.

### Types d’éléments

- [Les types dans le manifeste](libraries/kinds.md) : ce qu’est un type de bibliothèque, les clés d’un type et où chacune est expliquée, et un type construit sur un autre.
- [Comment un type est dessiné](libraries/kind-looks.md) : la forme, les couleurs, les clés de style et la taille d’un type, et un dessin assemblé à partir de parties selon les faits d’un élément.
- [Le nom, le libellé et les compartiments d’un type](libraries/kind-text.md) : les types qui masquent le nom ou dessinent leur libellé dessous, les stéréotypes, et les compartiments que déclare un type.
- [Ce que peuvent contenir les éléments d’un type](libraries/kind-contents.md) : les types qui ne peuvent pas en contenir d’autres, ce que possède un type, les types fermés, et les types qui se posent sur un autre élément.
- [Tableaux, rangées, ensembles de catégories et arcs](libraries/kind-tables.md) : les quatre formes de base qui dessinent un élément à partir de ses enfants ou de ses lignes, et les marques d’une rangée.

### Types de relations, faits et notations

- [Les types de relations dans le manifeste](libraries/relationships.md) : le dessin d’un type de ligne, ses faits et ses extrémités prédéfinies, ce que dessine une multiplicité, et quels éléments il relie sur le canevas.
- [Les faits dans le manifeste](libraries/facts.md) : les faits que déclare un type d’élément ou de relation, leurs types, leurs valeurs et leurs valeurs par défaut, et ce que signale `lib build`.
- [Les notations dans le manifeste](libraries/notations.md) : d’autres façons de dessiner les types d’une bibliothèque, qu’une vue choisit, et ce qu’une notation peut changer ou non.
- [Ce que seule une notation dessine](libraries/notation-drawings.md) : les sept clés que seule une notation accepte, avec les ovales et les losanges de Chen, les sous-types de Barker, la zone de clé d’IDEF1X et les listes d’interfaces.

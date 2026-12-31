# Qu’est-ce que DiaDraw ?

DiaDraw est un programme gratuit pour dessiner des diagrammes, sous forme de texte et sur un canevas. Les deux montrent un seul modèle : écrivez une ligne et un bloc apparaît, déplacez le bloc et le texte suit.

```diadraw example title="Une boutique en ligne"
model {
  customer = person "Customer"
  shop = container "Web shop"
  orders = database "Orders"
  bank = system "Bank"

  customer -> shop "buys"
  shop -> orders "stores"
  shop -> bank "charges the card"
}

view overview {
  include *
  layout direction right
}
```

## Le texte et le canevas

| Où vous travaillez | Vous                                                                | DiaDraw                                                                    |
| ------------------ | ------------------------------------------------------------------- | -------------------------------------------------------------------------- |
| Dans le texte      | Dites ce qui existe et ce qui est relié                             | Dispose les blocs et trace les lignes                                      |
| Sur le canevas     | Ajoutez, reliez, déplacez, nommez et colorez des formes à la souris | Écrit ce que vous avez fait en quelques lignes et laisse le reste tel quel |

Vous pouvez utiliser l’un sans jamais ouvrir l’autre. Ce qui est enregistré est le texte, un petit fichier `.draw`. Un bloc n’y a pas de coordonnées tant que vous ne l’avez pas déplacé vous-même, si bien qu’un changement se lit facilement dans un diff Git.

## Un modèle, plusieurs diagrammes

La plupart des programmes de dessin contiennent une page de formes. DiaDraw contient un **modèle**, ce qui existe et comment c’est relié, et en dessine des **vues**. Changez une fois le libellé d’un service, et toutes les vues le montrent.

[DiaDraw en neuf idées](https://nullptr-soft.github.io/diadraw/fr/learn/concepts/) explique le reste.

## Ce que vous pouvez dessiner

- [L’architecture logicielle en C4](c4-diagrams.md)
- [Des organigrammes](flowcharts.md)
- [Des diagrammes de séquence](sequence-diagrams.md)
- [UML](uml.md)
- [Les diagrammes ER d’une base de données](er-diagrams.md)
- [Des processus métier en BPMN](bpmn-diagrams.md)
- [Des systèmes sur AWS et Google Cloud](cloud-diagrams.md)

Pour tout le reste, [dessinez librement](freeform-diagrams.md) : placez chaque forme vous-même.

## Si vous utilisez un autre outil

| Vous dessinez avec                       | Ce qui change                                                                                                                                         | Vos diagrammes                                                     |
| ---------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------ |
| draw.io, ou un canevas du même genre     | La disposition se fait pour vous, et vous pouvez toujours déplacer les choses. Le fichier est un texte lisible. Une page importée garde ses positions | [Importez les fichiers `.drawio`](import-export.md#drawio)         |
| Mermaid ou PlantUML                      | Un seul langage pour tous les types de diagrammes qu’il dessine, et un canevas pour ce qui se déplace plus facilement que cela ne s’écrit             | [Importez les deux](import-export.md)                              |
| Structurizr                              | La même idée d’un modèle avec des vues, plus de types de diagrammes, et le canevas                                                                    | [Importez-les](import-export.md#structurizr)                       |
| Un outil de modélisation qui lit le BPMN | Le processus est un texte à côté de votre code                                                                                                        | [Importez les fichiers `.bpmn`](import-export.md#bpmn-dmn-et-cmmn) |

## Quand un autre outil convient mieux

| Il vous faut                                | Dans DiaDraw                                                                                                                |
| ------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------- |
| Plusieurs personnes dans un même diagramme  | Deux personnes ne peuvent pas le modifier en même temps. Elles peuvent partager des fichiers, des liens et des branches Git |
| Des croquis à main levée                    | Il n’y a pas de crayon                                                                                                      |
| Des graphiques de chiffres ou des plannings | Il n’y a ni camembert, ni histogramme, ni diagramme de Gantt                                                                |

## Où il fonctionne et où restent vos diagrammes

L’[application web](https://nullptr-soft.github.io/diadraw/app/) ne demande ni installation ni compte. Il y a aussi une application de bureau, une ligne de commande, une extension pour VS Code et d’autres encore : [Installer DiaDraw](install.md) les énumère.

Un diagramme reste là où vous l’enregistrez : sur votre disque, dans le navigateur, ou dans [votre propre Google Drive ou OneDrive](cloud-storage.md). DiaDraw n’a pas de serveur qui conserve des diagrammes.

DiaDraw est un logiciel libre sous licence MIT. Les icônes d’AWS et de Google Cloud gardent les conditions de leurs propriétaires : [Credits](../credits.md) les énumère.

## Ensuite

[Dessinez votre premier diagramme](https://nullptr-soft.github.io/diadraw/fr/start/first-diagram/). Cela prend quelques minutes, sans rien installer.

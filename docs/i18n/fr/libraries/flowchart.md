# La bibliothèque flowchart

`import "flowchart" as fc` donne les symboles d’organigramme d’Ecma-4, d’ISO 5807 et de la palette Flowchart de draw.io. La version 1.0.0 a 27 types d’éléments et 5 types de lignes. `process`, `decision`, `start` et `end` restent intégrés.

```diadraw example
import "flowchart" as fc

model {
  begin = start "Start"
  read = fc:data "Read order"
  each = fc:loop "For each line" {
    price = fc:predefined "Price the line"
  }
  invoice = fc:document "Invoice"
  finish = end "End"
  hint = fc:comment "One line per product"
  begin -> read
  read -> each
  each -> invoice
  invoice -[fc:transport]-> finish
  hint -[fc:annotates]-> each
}

view chart {
  include *
}
```

La page [Dessiner des organigrammes sur le canevas](../guide/flowcharts.md) montre comment ajouter ces symboles dans les applications.

## Tous les types

Avec `import "flowchart" as fc`, le type `flowchart:data` s’écrit `fc:data`.

[Tous les types de la bibliothèque flowchart](../../assets/builtin/flowchart/diadraw-library.json)

### Tous les types de lignes

[Tous les types de lignes de la bibliothèque flowchart](../../assets/builtin/flowchart/diadraw-library.json#relationships)

## Les opérations

Neuf types sont construits sur le type intégré `process`, donc `style process { … }` les atteint tous :

| Type          | Symbole                                       | Représente                                                  |
| ------------- | --------------------------------------------- | ----------------------------------------------------------- |
| `predefined`  | Un bloc avec une barre le long de chaque côté | Un sous-programme traité comme une seule étape              |
| `preparation` | Un hexagone                                   | Le réglage d’un commutateur, l’initialisation d’une routine |
| `manual`      | Un trapèze, le grand côté en haut             | Une étape hors du système, au rythme d’une personne         |
| `auxiliary`   | Un carré                                      | Une étape hors du système, sur un matériel séparé           |
| `merge`       | Un triangle pointe en bas                     | Un seul ensemble ordonné, formé de plusieurs                |
| `extract`     | Un triangle pointe en haut                    | Les sous-ensembles d’un ensemble qui remplissent un critère |
| `collate`     | Deux triangles qui se touchent par la pointe  | Une fusion et une extraction à la fois                      |
| `sort`        | Un losange coupé en travers par le milieu     | Un ensemble ordonné selon une clé                           |
| `delay`       | Un bloc au côté droit arrondi                 | Une attente avant que le flux ne continue                   |

## Données et supports

`data` est le parallélogramme : des données sur n’importe quel support, ou une étape d’entrée ou de sortie. Quatorze supports sont construits dessus, donc `include fc:data` les prend tous dans une vue :

| Type          | Symbole                                                                        | Support                              |
| ------------- | ------------------------------------------------------------------------------ | ------------------------------------ |
| `document`    | Une feuille au bord inférieur ondulé                                           | Un document imprimé                  |
| `documents`   | Des feuilles empilées l’une derrière l’autre                                   | Plusieurs documents                  |
| `manualinput` | Un bloc au bord supérieur incliné                                              | Un clavier ou une console            |
| `card`        | Une carte à l’angle supérieur gauche coupé                                     | Des cartes perforées                 |
| `carddeck`    | Un bloc en perspective                                                         | Un paquet de cartes                  |
| `cardfile`    | Une carte avec une marque d’angle derrière elle                                | Un fichier de cartes                 |
| `papertape`   | Une bande aux bords supérieur et inférieur ondulés                             | Une bande perforée                   |
| `tape`        | Une bobine : un cercle avec une queue                                          | Une bande magnétique                 |
| `drum`        | Un cylindre couché sur le côté                                                 | Un tambour magnétique                |
| `disk`        | Un cylindre debout                                                             | Un disque magnétique                 |
| `internal`    | Un bloc avec une ligne à l’intérieur, près du bord supérieur et du bord gauche | Une mémoire interne                  |
| `stored`      | Un bloc au côté gauche arrondi et au côté droit concave                        | Des données stockées dans le système |
| `offline`     | Un triangle pointe en bas, avec une barre près de la pointe                    | Un stockage hors du système          |
| `display`     | Un bloc au côté gauche pointu et au côté droit arrondi                         | Un écran                             |

## Contrôle du flux et commentaires

| Type       | Symbole                                                        | Représente                                  |
| ---------- | -------------------------------------------------------------- | ------------------------------------------- |
| `parallel` | Deux barres parallèles, sans nom                               | Des chemins qui s’exécutent en même temps   |
| `loop`     | Une limite de début et une limite de fin, chacune avec son nom | Une boucle autour des étapes qu’elle répète |
| `comment`  | Son texte à côté d’un crochet ouvert                           | Des précisions sur une étape ou une ligne   |

## Les types qui contiennent des étapes

Deux types contiennent d’autres éléments. Les autres ont `canContain: false`, ou sont construits sur un type qui l’a.

| Type         | Ses enfants           | Où ils sont dessinés                              |
| ------------ | --------------------- | ------------------------------------------------- |
| `loop`       | Le corps d’une boucle | Entre ses deux limites                            |
| `predefined` | Un sous-programme     | Seulement dans sa vue, comme `view steps of bill` |

`predefined` a pour cela `closed: true` ([Ce que peuvent contenir les éléments d’un type](kind-contents.md#types-fermés)).

## Les types de lignes

Une `->` simple est le flux. La bibliothèque ajoute cinq types de lignes :

| Type        | Dessinée comme                             | Représente                                            |
| ----------- | ------------------------------------------ | ----------------------------------------------------- |
| `transport` | Une double pointe de flèche                | Un support transporté à la main ou par véhicule       |
| `link`      | Un zigzag au milieu                        | Des données envoyées par un réseau                    |
| `deferred`  | Une ligne en pointillé                     | Un flux hors de l’échelle de temps de l’organigramme  |
| `jump`      | Une barre en travers du début              | Un saut hors du flux normal                           |
| `annotates` | Une ligne en tirets, sans pointe de flèche | L’attache d’un commentaire à une étape ou à une ligne |

`annotates` a `connects` avec `comment` comme source. Une ligne que vous tracez sur le canevas depuis un commentaire s’écrit donc `-[fc:annotates]->`.

## draw.io

L’exportation draw.io écrit chaque type comme une forme draw.io, le plus souvent de la palette Flowchart, `mxgraph.flowchart.…`. Deux types partagent la forme d’un autre : `offline` s’écrit comme `merge`, et `cardfile` comme `card`.

Une importation draw.io ne lit les formes d’une page comme ces types que sur une page d’organigramme. C’est une page qui n’a pas été lue comme UML, ER ou BPMN et qui a l’un de ces deux éléments :

- une forme qu’on ne dessine que dans un organigramme, comme une limite de boucle, un renvoi vers une autre page ou l’une des formes propres à la palette pour laquelle la bibliothèque a un type
- un losange accompagné d’un parallélogramme, d’un hexagone ou d’un bloc à barres latérales

| Sur une page d’organigramme                                       | Lu comme                                            |
| ----------------------------------------------------------------- | --------------------------------------------------- |
| Une forme de la palette pour laquelle la bibliothèque a un type   | Son type                                            |
| Une forme simple que la palette a aussi : un parallélogramme      | Son type : `data`                                   |
| Une limite de boucle et une autre, inversée, avec le même libellé | Un seul `loop`, qui contient les étapes entre elles |
| Une limite de boucle sans son pendant                             | Un `process` avec la forme de limite                |

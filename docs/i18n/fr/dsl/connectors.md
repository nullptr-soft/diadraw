# Connecteurs

Une ligne longue, ou une ligne vers une étape qu’une autre vue dessine, peut être dessinée plutôt comme des connecteurs : de petits symboles portant un libellé, qui disent « continuez à celui qui a le même libellé ». La ligne reste une seule ligne dans le modèle ; seule cette vue la dessine en deux parties.

```
view main {
  exclude archive
  connector "A" err -> read         // a pair of circles labelled A
  connector "P2" post -> archive    // archive is left out: an off-page connector at post
}
```

## Écrire un connecteur

`connector "label" line` nomme sa ligne comme le fait `route` : par ses extrémités quand aucune autre ligne ne les relie (`connector "A" a -> b`), ou par le nom de la relation (`connector "A" retry`). Le libellé est obligatoire ; c’est ce que les deux connecteurs d’une paire ont en commun.

Un libellé désigne un seul endroit où continuer : les lignes qui partagent un libellé doivent se terminer au même élément, tel que la vue le dessine.

`connector` est un mot-clé contextuel : dans une liste, comme `include api connector db`, c’est le nom d’un élément, car une liste se termine avec sa ligne.

Ce n’est pas le connecteur d’UML entre des parties ou des ports, qui est une ligne de type `uml:connects`.

## Ce que la vue dessine

| La vue montre                            | Elle dessine                                                                                 |
| ---------------------------------------- | -------------------------------------------------------------------------------------------- |
| Les deux extrémités de la ligne          | Une paire : une courte ligne de la source à un cercle, et d’un second cercle à la cible      |
| Une extrémité, et laisse l’autre de côté | Un renvoi vers une autre page à l’extrémité qu’elle montre : un pentagone pointé vers le bas |

Le renvoi vers une autre page porte le libellé de la ligne sur sa courte ligne, qui rejoint le pentagone comme une partie d’une paire rejoint son cercle.

Une ligne entre des descendants masqués est dessinée entre leurs ancêtres visibles, comme toute ligne, et ses connecteurs aussi.

Un connecteur est dimensionné pour son libellé à la taille du thème. Un `fontSize` plus grand venu de l’apparence de la ligne n’est dessiné dans le connecteur que dans la mesure où il y tient.

### Ce que montre chaque partie d’une paire

- Le libellé et les classificateurs de la ligne vont sur la première partie.
- Chaque partie dessine l’extrémité qu’elle touche, avec son rôle, sa multiplicité, ses qualificateurs et ses marques, et rien de ceux de l’autre extrémité.
- Une marque est un losange, une pointe de flèche ou une croix, qu’elle vienne de l’extrémité, d’un style ou du type de la ligne.

À son connecteur, une partie répète la pointe de flèche que la ligne a à l’autre extrémité (classique, ouverte ou en bloc plein), si bien que le sens de la ligne se voit là aussi :

| La ligne  | La partie            | À son cercle                                 |
| --------- | -------------------- | -------------------------------------------- |
| `a -> b`  | du côté de la source | y entre avec la pointe de flèche de la ligne |
| `a <-> b` | du côté de la cible  | en sort avec une pointe                      |

Aucune autre marque n’est dessinée à un connecteur : ni un losange, ni une patte de corbeau, ni le triangle vide d’UML.

C’est la forme de la marque qui compte. Un type dont le sens est dessiné par une autre marque ne montre donc pas encore de sens à un connecteur : le `bpmn:messageflow` de BPMN, avec sa pointe vide, ou une demi-flèche `async`.

## Où sont placés les connecteurs

Chaque disposition automatique place les connecteurs comme elle place les nœuds, chacun dans le conteneur et les couloirs de son extrémité.

Une disposition fixe garde ses conteneurs et ses couloirs tels qu’ils sont dessinés, et place chaque connecteur juste à côté d’un bord de son extrémité :

- au départ de la source, dans le sens de la vue, et à l’arrivée à la cible, dans le sens inverse ;
- au départ du côté d’un port, pour une ligne à un port.

Un connecteur peut donc s’y trouver hors du couloir de son extrémité.

## Les connecteurs font partie de la ligne

- Cliquer sur un connecteur sélectionne la ligne.
- Le SVG donne aux connecteurs le `data-id` de la ligne et la classe `dd-edge dd-connector`.
- L’exportation draw.io les écrit comme les renvois de draw.io, sur la même page et vers une autre page, chacun avec sa courte ligne.
- Supprimer la ligne supprime ses connecteurs.
- Renommer ou rebrancher la ligne réécrit la ligne que nomme le connecteur, comme pour un tracé.

## Avertissements

| Écrit                                                                      | L’avertissement                          |
| -------------------------------------------------------------------------- | ---------------------------------------- |
| Un second `connector` pour la même ligne                                   | Le dernier l’emporte                     |
| Un `route` pour une ligne que la vue dessine comme des connecteurs         | La ligne n’a pas de tracé à elle à plier |
| Un libellé vide                                                            | Demande un libellé                       |
| Un même libellé pour des lignes qui se terminent à des éléments différents | Demande un autre libellé                 |
| Un connecteur que la vue ne peut pas dessiner                              | Dit que le connecteur ne dessine rien    |

La vue ne peut pas dessiner un connecteur quand :

- aucune extrémité de la ligne n’est dans la vue ;
- la vue ne dessine pas de ligne à part entre ses extrémités : les deux sont dans un même élément, l’une est dans l’autre, ou une autre ligne relie déjà ces deux éléments ;
- la vue est celle d’un scénario, qui dessine des étapes.

## Les lignes qui se terminent à une ligne

Une ligne qui se termine à une ligne n’y a pas d’extrémité à elle pour un connecteur : la vue la dessine en entier, avec un avertissement.

Une ligne ou un lien (`on`) vers une ligne dessinée comme des connecteurs va au milieu de sa courte ligne à la source, ou à la cible quand seule la cible est dessinée. L’exportation draw.io la termine aussi à cette courte ligne.

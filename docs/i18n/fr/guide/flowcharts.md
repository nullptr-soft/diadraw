# Dessiner des organigrammes sur le canevas

La bibliothèque flowchart donne à un organigramme ses symboles : documents, bandes, opérations manuelles, boucles, processus prédéfinis et commentaires, 27 types en tout. Dans l’application web et dans l’application de bureau, vous les ajoutez, remplissez d’étapes une boucle ou un processus prédéfini, et attachez des commentaires, le tout sans rien saisir.

```diadraw example
import "flowchart" as fc

model {
  order = fc:document "Order"
  check = decision "In stock?"
  each = fc:loop "For each line" {
    pick = process "Pick"
    pack = fc:manual "Pack"
    pick -> pack
  }
  bill = fc:predefined "Bill"
  remark = fc:comment "Ask the warehouse"
  order -> check
  check -> each "yes"
  each -> bill
  remark -[fc:annotates]-> check
}

view main {
  include *
}
```

| Pour                                                        | Faites ceci                                                    | Ce qui est écrit                      |
| ----------------------------------------------------------- | -------------------------------------------------------------- | ------------------------------------- |
| Ajouter un symbole                                          | Choisissez-le dans **Add shape**                               | `loop1 = fc:loop "New loop"`          |
| Changer ce qu’est une étape                                 | Choisissez un autre **Kind** dans Properties                   | `ship = fc:document "Ship"`           |
| Ajouter des étapes à une boucle ou à un processus prédéfini | Sélectionnez l’élément et choisissez **Diagram ▸ Open inside** | `view each of each`, la première fois |
| Attacher un commentaire à une étape                         | Tracez une ligne entre les deux                                | `remark -[fc:annotates]-> check`      |

[La bibliothèque flowchart](../libraries/flowchart.md) donne la liste de ses types et ce que chacun dessine.

## Ajouter un symbole

**Add shape**, dans la barre au-dessus du canevas, ouvre la liste de ce que vous pouvez ajouter. ⇧A l’ouvre depuis le canevas.

![Add shape dans l’application web avec la bibliothèque Flowchart choisie : ses types par groupe, chacun avec une petite image](images/add-shape.png)

| Partie de la liste    | Contenu                                                                                                 |
| --------------------- | ------------------------------------------------------------------------------------------------------- |
| Les noms à gauche     | **Common shapes**, puis chaque bibliothèque intégrée : **Flowchart**, **UML**, **ER**, **BPMN**…        |
| **Common shapes**     | Les types intégrés, dont `process`, `decision`, `start` et `end`                                        |
| **Flowchart**         | Les types de la bibliothèque en quatre groupes : Operations, Data and media, Flow control et Annotation |
| Le champ de recherche | Cherche dans toutes les bibliothèques à la fois, par nom, type, bibliothèque, groupe ou mot-clé         |

Cliquez sur un type pour l’ajouter : la liste se ferme, et le nouveau symbole est sélectionné sur le canevas. **Entrée** dans le champ de recherche ajoute le premier résultat. La liste se rouvre sur la dernière bibliothèque utilisée.

### Ce que l’ajout écrit

Le nouvel élément va dans le modèle, et aussi dans la vue quand celle-ci énumère ses éléments. Le premier symbole d’organigramme apporte avec lui l’`import` de la bibliothèque :

```
import "flowchart" as fc

model {
  loop1 = fc:loop "New loop"
}
```

Undo retire les deux, en deux étapes. Le nom que reçoit la bibliothèque dépend du document :

| Le document                               | Une nouvelle boucle est                      |
| ----------------------------------------- | -------------------------------------------- |
| N’importe pas la bibliothèque flowchart   | `fc:loop`, avec `import "flowchart" as fc`   |
| De même, et `fc` nomme déjà quelque chose | `fc2:loop`, avec `import "flowchart" as fc2` |
| Contient `import "flowchart" as f`        | `f:loop`                                     |
| Contient `import "flowchart"`             | `flowchart:loop`                             |

`fc` nomme quelque chose quand un élément, une ligne nommée, un scénario, un type déclaré ou une autre bibliothèque porte ce nom.

## Changer un type

Sélectionnez une étape et saisissez ou choisissez un autre type dans **Kind**, sous **General**, dans [Properties](panels.md#le-panneau-properties). Le champ propose les types intégrés et ceux des bibliothèques que le document importe.

Une ligne a aussi un type. Son champ **Kind** se trouve sous **Advanced** dans les Properties de la ligne :

| Le type de la ligne | Comment la ligne est dessinée        |
| ------------------- | ------------------------------------ |
| `fc:transport`      | Avec une double pointe de flèche     |
| `fc:link`           | Avec un zigzag                       |
| `fc:deferred`       | En pointillé                         |
| `fc:jump`           | Avec un trait en travers à son début |

Videz le champ et la ligne redevient une simple ligne de flux.

## Des étapes dans une boucle ou un processus prédéfini

Une boucle (`fc:loop`) contient les étapes qu’elle répète, et un processus prédéfini (`fc:predefined`) celles de son sous-programme. L’organigramme les dessine différemment :

| Le symbole             | Dans une vue de tout l’organigramme                                 |
| ---------------------- | ------------------------------------------------------------------- |
| Une boucle             | Ses limites de début et de fin, avec ses étapes entre les deux      |
| Un processus prédéfini | Le processus seul. Une vue qui lui est consacrée dessine ses étapes |

Pour ajouter des étapes, sélectionnez la boucle ou le processus et choisissez **Diagram ▸ Open inside**. Le canevas montre la vue de cet élément. La première fois, il en écrit une, qui porte le nom de l’élément :

```
view each of each {
  include *
}
```

| Dans cette vue                         | Ce qui se passe                                                                  |
| -------------------------------------- | -------------------------------------------------------------------------------- |
| **Add shape**                          | Ajoute l’étape à l’intérieur de l’élément                                        |
| Il n’y a encore rien à l’intérieur     | La ligne d’état affiche un avertissement : la vue ne montre rien                 |
| Le nom de la vue, à droite de la barre | Donne la liste des vues : choisissez la principale pour voir tout l’organigramme |

Dans la vue principale, Add shape ajoute une étape à côté de la boucle, que celle-ci soit sélectionnée ou non.

**Open inside** fonctionne avec tout élément qui peut en contenir d’autres, y compris un simple `process` ou un système. La commande est grisée pour un élément qui ne le peut pas, comme une décision, un document ou un commentaire.

## Attacher un commentaire

Tracez une ligne entre un commentaire (`fc:comment`, ou un type à vous fondé sur lui) et une étape, dans un sens ou dans l’autre :

- faites glisser la poignée ronde à droite de l’élément sélectionné jusqu’à l’autre ;
- ou choisissez **Connect** dans la barre près de la sélection, puis cliquez sur l’autre.

La ligne devient l’attache du commentaire, en tirets et sans pointe de flèche. Elle est écrite à partir du commentaire, quel que soit le sens de votre tracé :

```
remark -[fc:annotates]-> check
```

Toute autre ligne que vous tracez entre des symboles d’organigramme est une simple ligne de flux (`->`). Deux bibliothèques choisissent le type d’une ligne de la même façon : [les diagrammes ER](er-diagrams.md#lignes-entre-entités), et UML pour [une interface et ce qui la fournit](relationships.md#extrémités-et-ports).

Une bibliothèque dit quels types relie chacun de ses types de lignes dans le `connects` de son manifeste ([Les types de relations dans le manifeste](../libraries/relationships.md#lignes-dessinées-sur-le-canevas)).

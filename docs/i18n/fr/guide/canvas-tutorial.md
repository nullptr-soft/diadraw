# Tutoriel sur le canevas

Dans ce tutoriel, vous dessinez à la souris une petite boutique en ligne : qui l’utilise, de quoi elle est faite, et comment ses parties communiquent. Vous n’écrivez que les libellés. À côté du canevas, DiaDraw écrit le diagramme sous forme de texte.

Ouvrez [l’application web](https://nullptr-soft.github.io/diadraw/app/) ou l’application de bureau, et choisissez **File ▸ New** pour partir d’un diagramme vide.

## 1. Ajoutez deux blocs

1. Cliquez sur **Add shape** et choisissez **person**.
2. Double-cliquez sur la figure, écrivez `Customer` et appuyez sur Entrée.
3. Ajoutez un **system** de la même façon, et nommez-le `Shop`.

![Customer et Shop côte à côte sur le canevas, et les deux lignes de texte qui les déclarent](images/tutorial-shapes.png)

Chaque forme est une ligne de texte. `person1` est le nom que le canevas a donné à la figure, pour que le reste du texte puisse l’utiliser, et `"Customer"` est le libellé que vous avez écrit :

```
  person1 = person "Customer"
```

## 2. Reliez-les

1. Cliquez sur `Customer`. Une poignée ronde apparaît sur son côté droit.
2. Faites glisser cette poignée (1) sur `Shop` (2) et relâchez.

![Customer sélectionné, avec 1 à sa poignée ronde et 2 à côté de Shop](images/tutorial-connect.png)

`Shop` passe sous `Customer` : la disposition suit les flèches, et vous n’avez rien eu à placer. La ligne est aussi dans le texte, sous la forme `person1 -> system1`.

## 3. Dites ce que signifie la ligne

Double-cliquez sur la ligne, écrivez `buys from` et appuyez sur Entrée.

![Le libellé "buys from" en cours de saisie sur la ligne entre Customer et Shop](images/tutorial-label.png)

## 4. Regardez à l’intérieur de la boutique

1. Cliquez sur `Shop` et choisissez **Diagram ▸ Open inside**. Le canevas est vide, et la ligne d’état le signale, tant que la boutique n’a aucune partie.
2. Ajoutez un **container** et nommez-le `Web app`.
3. Ajoutez-en un autre, et nommez-le `API`.
4. Ajoutez une **database** et nommez-la `Orders DB`.

![L’intérieur de la boutique : Web app, API et Orders DB en rang, dans la vue system1](images/tutorial-inside.png)

Vous avez maintenant deux vues d’un même modèle. La liste au-dessus du canevas, à droite, dit laquelle vous voyez. Choisissez-y `default` pour voir tout le diagramme, avec les parties dans la boutique, et `system1` pour revenir.

Reliez les parties comme à l’étape 2 : `Web app` à `API`, et `API` à `Orders DB`.

## 5. Déplacez un bloc

Faites glisser `Orders DB` à droite de `API`. Une ligne rouge indique quand les deux sont au même niveau.

![Orders DB en route vers la droite de API, avec une ligne rouge par le milieu des deux](images/tutorial-move.png)

Quand vous relâchez, la position du bloc s’écrit dans cette vue, avec vos propres nombres :

```
  pin system1.database1 at 200, 89
```

Maintenez Option (Alt sous Windows et Linux) pendant le déplacement, et c’est une règle qui s’écrit au lieu de nombres : ici `align system1.container2 system1.database1`, qui garde les deux au même niveau. [Déplacer des blocs](moving.md#placer-par-rapport-aux-voisins) énumère les autres.

## 6. Donnez-lui une couleur

1. Cliquez sur `Orders DB`, et ouvrez **Properties** avec le bouton à l’extrémité droite de la barre au-dessus du canevas.
2. Sous **Appearance**, cliquez sur la couleur à côté de **Fill** et choisissez **Orange**.

![Orders DB sélectionné, et les couleurs que propose Fill dans le panneau Properties](images/tutorial-colour.png)

La couleur va dans un bloc `style` en haut du texte, elle vaut donc dans toutes les vues.

## Ce que vous avez dessiné

Voici tout le document, tel que le montre la vue `default` :

```diadraw example
style system1.database1 {
  fill "#f97316"
}

model {
  person1 = person "Customer"
  system1 = system "Shop" {
    container1 = container "Web app"
    container2 = container "API"
    database1 = database "Orders DB"
  }
  person1 -> system1 "buys from"
  system1.container1 -> system1.container2
  system1.container2 -> system1.database1
}

view default {
  include *
}

view system1 of system1 {
  include *
  pin system1.database1 at 200, 89
}
```

Enregistrez-le avec **File ▸ Save**, ou faites-en une image avec [**File ▸ Export**](exporting.md).

## Pour continuer

| Pour                                                 | Lisez                                                                                                                             |
| ---------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------- |
| Construire la même boutique en écrivant              | [Le tutoriel](https://nullptr-soft.github.io/diadraw/fr/learn/tutorial/), qui va jusqu’à un diagramme de séquence                 |
| Apprendre une fonction à la fois, dans l’application | [Les tutoriels de l’application](tutorials.md), sous **Help ▸ Tutorials**                                                         |
| Donner vos propres noms à `person1` et aux autres    | [Renommer un élément](renaming.md)                                                                                                |
| Dessiner un autre type de diagramme                  | [Des organigrammes](flowcharts.md), [UML](uml.md), [des diagrammes de séquence](sequence-diagrams.md) ou [BPMN](bpmn-diagrams.md) |

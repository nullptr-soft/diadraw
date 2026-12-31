# Diagrammes importés de draw.io

Un diagramme importé de draw.io s’écrit comme tout [diagramme libre](freeform.md), avec son apparence dans des blocs de style. Il choisit le thème `drawio`. L’importation écrit une seule fois chaque apparence qu’elle rencontre, forme comprise, comme un bloc pour une étiquette nommée d’après la couleur et la forme, et donne cette étiquette aux éléments et aux lignes qui ont cette apparence :

```
theme drawio

model {
  a = process "Billing" tag "blue ellipse" prop "drawio.id" "2" prop "drawio.style" "ellipse;fillColor=#dae8fc;strokeColor=#6c8ebf;"
  b = process "Ship" tag "blue ellipse" prop "drawio.id" "3" prop "drawio.style" "ellipse;fillColor=#dae8fc;strokeColor=#6c8ebf;"
  a_b = a -> b "paid" tag "black line" prop "drawio.id" "4" prop "drawio.style" "endArrow=classic;"
}

style tag "blue ellipse" {
  shape ellipse
  fill "#dae8fc"
  stroke "#6c8ebf"
}

style relationship tag "black line" {
  endArrow classic
}

style a_b {
  labelAt -0.5
}
```

Ce qu’un seul élément ou une seule ligne possède va dans un bloc qui le nomme : la place de son libellé ou de son bloc, et les passages en gras ou barrés du libellé.

## Ce qu’écrit l’importation

| Dans le texte                                    | Ce que c’est                                                                                                                |
| ------------------------------------------------ | --------------------------------------------------------------------------------------------------------------------------- |
| Un bloc d’étiquette                              | Une apparence. La même apparence sur deux formes donne deux blocs, le nom de l’étiquette dit donc la forme                  |
| Une étiquette avec un numéro, `"blue ellipse 2"` | La seconde de deux apparences du même nom                                                                                   |
| Un bloc qui nomme un élément ou une ligne        | Les six clés que l’importation y écrit : `labelAt`, `labelOffset`, `anchor`, `anchorOffset`, `fontRuns` et `lineFontStyles` |
| Le nom d’une ligne, comme `a_b`                  | Le nom que l’importation donne à une ligne qui a besoin de son propre bloc                                                  |
| `drawio.id`                                      | L’identifiant de la cellule, pour l’exportation. Il ne change pas le dessin                                                 |
| `drawio.style`                                   | La chaîne de draw.io telle quelle, pour l’exportation                                                                       |

Une importation écrit ses blocs de style en dernier, après le modèle et ses vues, pour que le diagramme vienne en premier. **Format source** (**Format Document** dans VS Code) les laisse là. Une réécriture de tout le fichier dans l’ordre canonique (`diadraw format`, ou une modification sur le canevas qui remet le fichier en forme) les ramène en haut.

## Le thème drawio

Avec le thème `drawio`, ou un thème déclaré dans le document qui l’étend, les blocs d’étiquette et de type avec étiquette d’un élément ou d’une ligne sont son propre style draw.io, et les blocs qui le nomment passent par-dessus.

| Un élément ou une ligne                                       | Comment c’est dessiné                                                                                                                      |
| ------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------ |
| Avec une telle apparence à soi                                | À la façon de draw.io, fond blanc et trait noir là où les blocs ne disent rien, dans chaque vue, quel que soit le thème que choisit la vue |
| Un conteneur avec une telle apparence                         | Avec sa propre forme, au lieu d’une frontière en tirets                                                                                    |
| Sans une telle étiquette, comme ce que vous ajoutez à la main | Avec l’apparence du thème. Un bloc qui le nomme ne change que ce qu’il dit                                                                 |

Un bloc pour une étiquette que rien ne porte est un avertissement. Dans un document avec un autre thème, un bloc d’étiquette modifie l’apparence du thème, comme tout bloc.

## Importer sans les propriétés draw.io

Importer sans les propriétés draw.io laisse de côté toutes les propriétés `drawio.*`.

| Où                                             | Comment                               |
| ---------------------------------------------- | ------------------------------------- |
| Sur la ligne de commande                       | `--drawio-properties drop`            |
| Dans la boîte d’importation des applications   | **Keep draw.io properties**, décochée |
| Là où VS Code le demande plutôt dans une liste | **Leave out draw.io properties**      |

- Le diagramme se dessine de la même façon, sauf la ligne de type d’une cellule de la palette C4 de draw.io, qui lit encore `drawio.style`.
- L’exportation donne de nouveaux identifiants aux cellules, et écrit un style établi à partir de chaque apparence.

Un diagramme importé avec ces propriétés peut les perdre plus tard : voir [Retirer les propriétés d’importation](../guide/import-properties.md).

## Un fichier d’une importation plus ancienne

Un fichier importé à l’époque où l’importation gardait encore l’apparence dans les déclarations signale une seule erreur. Elle demande d’importer à nouveau le diagramme, ou de corriger le fichier à la main :

1. Écrivez `theme drawio` en haut.
2. Déplacez chaque `shape`, et ce que plusieurs éléments partagent, dans le bloc de leur étiquette.
3. Déplacez ce qu’un seul élément possède dans le bloc qui le nomme.

# Les thèmes sur le canevas

Un **thème** choisit le fond, les polices et les couleurs de départ de chaque type. Vous pouvez choisir un thème intégré pour tout le document ou pour une vue, et créer le vôtre à partir de n’importe lequel. Chaque choix arrive dans votre texte.

```diadraw example
theme blueprint

model {
  customer = person "Customer"
  shop = system "Shop"
  bank = system "Bank" tag "external"
  customer -> shop "orders from"
  shop -> bank "charges cards at"
}
```

[Styles et thèmes sur le canevas](styles-and-themes.md) traite des blocs de style, qui changent l’apparence d’un type, d’une étiquette ou d’un élément. La [référence du DSL](../dsl/your-own-themes.md) contient toutes les clés d’un thème.

## Choisir un thème

Cliquez sur une partie vide du canevas. Tant que rien n’est sélectionné, le panneau Properties montre le document.

| Pour                                 | Faites ceci                                                              | Dans le texte                       |
| ------------------------------------ | ------------------------------------------------------------------------ | ----------------------------------- |
| Définir le thème du document         | Sous **General**, choisissez ou tapez un nom dans **Theme**              | `theme ocean`                       |
| Revenir au thème `default`           | Videz **Theme**                                                          | L’instruction est retirée           |
| Donner à cette vue son propre thème  | Sous **Advanced**, choisissez ou tapez un nom dans **This view's theme** | `theme forest` dans la vue          |
| Rendre à la vue le thème du document | Videz **This view's theme**, qui montre alors **Document default**       | L’instruction de la vue est retirée |

Les deux champs énumèrent les thèmes intégrés et les thèmes que le document déclare. Tapez le thème d’une bibliothèque avec son alias, comme dans `acme:corporate`.

**View ▸ Appearance…** offre un choix plus court, **Diagram theme**. **Light** retire l’instruction `theme` du document et **Dark** écrit `theme dark`. Une troisième entrée montre un autre thème quand le document en a choisi un.

### La notation de cette vue

**This view's notation**, aussi sous **Advanced**, dessine autrement les types d’une bibliothèque dans cette vue : choisir `er:chen` écrit `notation er:chen` dans la vue. Le champ énumère les notations des bibliothèques que le document importe, et vide il montre **Library default**. Voir [Notations](../dsl/notations.md).

## Thèmes intégrés

Chaque thème définit son propre fond, un diagramme a donc le même aspect dans une application claire ou sombre et dans un fichier exporté. Chaque thème après `mono` garde pour chaque libellé un contraste d’au moins 4,5:1 avec ce sur quoi il est posé.

| Thème       | Fond   | Apparence                                                                                    |
| ----------- | ------ | -------------------------------------------------------------------------------------------- |
| `default`   | clair  | Gris ardoise et bleu, le thème de toutes les vues tant que vous n’en choisissez pas un autre |
| `dark`      | sombre | Les couleurs par défaut sur une page ardoise sombre                                          |
| `mono`      | clair  | Noir sur blanc avec des remplissages gris, pour l’impression                                 |
| `ocean`     | clair  | Cyan et bleu-vert sur une page blanc bleuté pâle                                             |
| `forest`    | clair  | Verts émeraude sur une page blanc verdâtre douce                                             |
| `sunset`    | clair  | Oranges chauds et rose sur une page crème                                                    |
| `lavender`  | clair  | Violet et pourpre sur une page blanc lilas                                                   |
| `sand`      | clair  | Bruns de terre et gris pierre sur une page beige chaud                                       |
| `graphite`  | clair  | Gris neutres avec un accent bleu ciel, pour les documents techniques                         |
| `pastel`    | clair  | Un pastel doux différent par type, avec un texte foncé                                       |
| `vivid`     | clair  | Une couleur saturée différente par type, avec un texte blanc                                 |
| `contrast`  | clair  | Noir sur blanc avec des remplissages francs et un texte plus grand, pour l’accessibilité     |
| `blueprint` | sombre | Lignes blanches sur bleu de plan                                                             |
| `midnight`  | sombre | Violet et fuchsia sur une page indigo presque noire                                          |
| `aurora`    | sombre | Bleu-vert et violet sur une page vert marin foncé                                            |
| `ember`     | sombre | Orange et rouge sur une page brun foncé                                                      |
| `terminal`  | sombre | Vert phosphore sur noir                                                                      |
| `drawio`    | clair  | Les valeurs par défaut de draw.io, noir sur blanc en Helvetica 12px                          |

Un thème à vous peut partir de n’importe lequel d’entre eux : `theme brand extends blueprint { … }`.

### Le thème draw.io

Un diagramme importé de draw.io choisit `drawio`. Sous ce thème, les blocs écrits par l’importation sont l’apparence propre de chaque élément, et le diagramme est dessiné comme draw.io le dessine, dans toutes les vues. Dans une vue, `theme drawio` ne change que ses couleurs et ses polices ; voir [Diagrammes importés de draw.io](../dsl/drawio-diagrams.md#le-thème-drawio).

## Un thème à vous

Tapez un nom qui n’est pas encore celui d’un thème, disons `night`, dans **Theme** ou **This view's theme**. DiaDraw le déclare pour vous, à partir du thème qu’il remplace, et le choisit :

```
theme night extends dark {}

theme night
```

Tant que la vue est dessinée avec un thème que le document déclare, **Advanced** montre ce thème, sous le titre **Theme night**, en quatre parties :

| Partie         | Ce qu’elle change                                                              |
| -------------- | ------------------------------------------------------------------------------ |
| **Name**       | Le nom du thème, un seul mot qu’aucun autre thème ne porte                     |
| **Extends**    | Le thème dont il part. Vide signifie `default`                                 |
| **Theme keys** | Les clés propres au thème : son fond, ses polices et quelques couleurs de plus |
| **Rules**      | Les règles `style` du thème, pour les types et les étiquettes                  |

Les thèmes intégrés et ceux des bibliothèques ne se modifient pas sur place, et **Advanced** le dit. Créez votre propre thème qui en étend un. Un thème venu d’un fichier importé se renomme et se supprime dans ce fichier.

### Renommer et supprimer un thème

Pour renommer un thème, tapez un autre mot dans **Name**. Toutes les vues, tous les autres thèmes et l’instruction `theme` du document qui le nomment prennent le nouveau nom.

**Remove theme**, sous les règles, retire du texte la déclaration du thème. Ce qui utilisait le thème prend à sa place celui qu’il étend, le diagramme garde donc son apparence autant que possible :

| Le thème que vous supprimez   | Il est remplacé par |
| ----------------------------- | ------------------- |
| `night extends dark`          | `dark`              |
| `night`, qui n’en étend aucun | Le thème `default`  |

Le panneau montre le thème avec lequel la vue est dessinée. Pour en renommer ou en supprimer un autre, choisissez-le d’abord pour la vue. Un seul **Undo** annule un renommage ou une suppression, partout où il a changé quelque chose.

### Les clés du thème

Chaque clé apparaît sous son nom, comme **Font family**, **Small text size** et **Boundary text**. Survolez un nom pour voir sa clé dans le texte, comme `fontFamily`. La [référence du DSL](../dsl/your-own-themes.md#les-clés-du-thème) dit ce que colore chaque clé.

| Clé                                          | Son réglage                                                                              |
| -------------------------------------------- | ---------------------------------------------------------------------------------------- |
| Une couleur, comme **Background**            | Un bouton de couleur avec la palette prédéfinie, et **Custom…** pour toute autre couleur |
| **Font family** et les deux tailles de texte | Un champ de texte                                                                        |

Une clé que le thème ne définit pas montre **Inherited** : elle vient du thème qu’il étend. Le **×** à côté d’un bouton de couleur retire la clé, et le thème revient à cette valeur. Les clés que le panneau n’énumère pas sont conservées.

### Les règles

**Rules** est une liste semblable aux [blocs de style](styles-and-themes.md#blocs-de-style) du document, avec une ligne pour chaque règle du thème. Choisissez ou tapez le sélecteur d’une ligne, ouvrez la ligne avec **▸** pour changer ses clés, et supprimez-la avec **−**.

| Une règle peut nommer                                            | Une règle ne peut pas                         |
| ---------------------------------------------------------------- | --------------------------------------------- |
| `*`, un type, une étiquette, `relationship`, un type de relation | Nommer un élément ou une ligne en particulier |
| N’importe quelle clé de style sauf `shape`                       | Définir une forme                             |

Le `fontColor` d’une personne ne colore son libellé que si une `shape` la dessine comme un bloc rempli. Le libellé du bonhomme est posé sur le canevas, comme tout libellé placé hors de sa forme (celui d’un acteur, celui sous une icône), et il est dessiné avec `labelText`.

## L’apparence du canevas

**Appearance**, dans le même panneau, et la boîte de dialogue **View ▸ Appearance…** changent la façon dont le canevas montre le diagramme :

| Réglage              | Ce qu’il fait                                                                      | Dans le texte                      |
| -------------------- | ---------------------------------------------------------------------------------- | ---------------------------------- |
| **Canvas workspace** | Rend clair ou sombre le canevas autour du diagramme, ou le laisse suivre l’éditeur | Rien : l’application s’en souvient |
| **Show kind text**   | Décoché, aucun élément n’écrit son type à côté de son nom                          | `style * { kindText false }`       |
| **Preview export**   | Ouvre la boîte de dialogue d’exportation                                           | Rien                               |

Quand **Show kind text** est décoché, `[Container: Java]` apparaît comme `[Java]`. Le cocher de nouveau retire le bloc, et un bloc de style pour un type ou un élément peut toujours activer ou désactiver ce texte pour eux seuls.

Seuls le thème et les styles du diagramme changent les couleurs d’un fichier exporté. **View ▸ Theme** est l’aspect clair ou sombre de l’application elle-même, et ne change aucun diagramme.

Les champs s’appliquent ici comme la page sur les styles le dit sous [Appliquer une modification](styles-and-themes.md#appliquer-une-modification), et le texte change le moins possible : voir [Ce qui arrive à votre texte](styles-and-themes.md#ce-qui-arrive-à-votre-texte).

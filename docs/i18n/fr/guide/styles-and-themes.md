# Styles et thèmes sur le canevas

L’apparence d’un diagramme vient de trois endroits : le **thème**, les **blocs de style** pour les types et les étiquettes, et le bloc qui nomme un élément ou une ligne. Vous pouvez changer les trois depuis le canevas, et chaque modification arrive dans votre texte.

```diadraw example
theme brand extends dark {
  background "#101418"
  style person { fill "#08427b" stroke "#052e56" fontColor "#ffffff" }
}

theme brand

style container { fill "#438dd5" }
style tag "external" { fill "#999999" dashed true }
style relationship tag "legacy" { dashed true }
style shop.db { shape cylinder fill "#f5a623" }

model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db  = container "Orders DB"
    web -> db "writes" tag "legacy"
  }
  mail = system "Mail service" tag "external"
  customer -> shop.web "places order"
  shop.web -> mail "sends receipts"
}

view main {
  include customer shop.web shop.db mail
}
```

Une couleur s’écrit en hexadécimal, comme ci-dessus, ou avec l’un des noms de couleurs du web : `fill aliceblue` et `stroke forestgreen` dessinent la même chose que `"#f0f8ff"` et `"#228b22"`.

[Les thèmes sur le canevas](themes.md) explique comment choisir un thème et créer le vôtre, et la [référence du DSL](../dsl/styles-and-themes.md) contient tous les sélecteurs et toutes les clés.

## Lequel utiliser, et quand

| L’apparence concerne                                                   | Utilisez                                                                                                                | Dans le texte          |
| ---------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------- | ---------------------- |
| Un type ou une étiquette : « toutes les bases de données sont orange » | Un [bloc de style](#blocs-de-style), aussi dans le champ [Shared styles](#les-styles-partagés-dun-élément) d’un élément | `style database { … }` |
| Le seul élément ou la seule ligne qui diffère                          | Son [propre bloc](#lapparence-dun-élément)                                                                              | `style shop.db { … }`  |
| Un élément qui n’a besoin que d’une couleur                            | Un [style prédéfini](#styles-prédéfinis)                                                                                | `tag "blue"`           |
| Tout le diagramme : fond, polices, couleurs                            | Un [thème](themes.md)                                                                                                   | `theme ocean`          |

Les nouveaux éléments de ce type, ou portant cette étiquette, prennent d’eux-mêmes le style du bloc.

Quand plusieurs s’appliquent, le plus précis l’emporte : le thème, puis les blocs `*`, les blocs de type, les [styles prédéfinis](#styles-prédéfinis) du thème, les blocs d’étiquette, les blocs de type avec étiquette, et enfin le propre bloc de l’élément.

## Styles prédéfinis

Le moyen le plus rapide de colorer quelque chose est un **style prédéfini**. Sélectionnez un élément ou une ligne et ouvrez **Advanced** dans le panneau Properties. La section commence par une rangée d’échantillons : gris, rouge, orange, jaune, vert, bleu-vert, bleu, violet et rose.

| Vous cliquez sur      | Ce qui se passe                                                                 |
| --------------------- | ------------------------------------------------------------------------------- |
| Un échantillon        | L’élément reçoit son étiquette, `tag "blue"` dans le texte, et prend sa couleur |
| Un autre échantillon  | Son étiquette remplace la première                                              |
| L’échantillon enfoncé | L’étiquette est retirée                                                         |

Les autres étiquettes, dont `external`, restent telles quelles. Un élément importé de draw.io garde sa propre apparence et ne montre pas d’échantillons.

```diadraw example
model {
  api = container "API" tag "blue"
  db  = database "Orders DB" tag "green"
  jobs = queue "Jobs" tag "orange"
  api -> db "writes" tag "red"
  api -> jobs "queues"
}
```

Les couleurs viennent du thème. Un bloc bleu est bleu clair avec un texte foncé dans un thème clair, et bleu foncé avec un texte clair dans un thème sombre.

Un style prédéfini compte comme un bloc d’étiquette. Il l’emporte sur les couleurs propres à un type, il agit donc aussi sur les formes des bibliothèques, et sur vos blocs `*` et vos blocs de type. Vos propres blocs d’étiquette et les blocs qui nomment l’élément l’emportent toujours sur lui.

### Vos propres styles prédéfinis

Un thème à vous peut en ajouter d’autres, avec n’importe quelles clés, en donnant une règle à une étiquette :

```
theme brand extends default {
  style tag "critical" { fill "#fee2e2" stroke "#b91c1c" strokeWidth 3 }
}
```

Son échantillon apparaît après les neuf couleurs. Un style qui dit plus qu’une couleur, comme `critical`, reste quand vous cliquez sur une couleur. S’il définit les mêmes couleurs, le clic est refusé et la ligne d’état vous demande de le retirer d’abord.

## L’apparence d’un élément

Sélectionnez un élément. **Shape**, sous **General**, et les réglages sous **Appearance** écrivent le bloc qui le nomme, comme `style shop.web { fill "#15803d" }`. [L’apparence d’un élément](element-look.md) décrit les réglages, le sélecteur de couleurs et les mentions qui disent d’où vient chaque valeur.

L’apparence propre d’une ligne se trouve sous **Connection style** ; voir [Extrémités et styles de ligne](line-styles.md#les-choisir-dans-lapplication).

## Les styles partagés d’un élément

Sélectionnez un élément et ouvrez **Advanced**. Son champ **Shared styles** énumère les blocs de style qui s’appliquent à cet élément, un par ligne, dans l’ordre où ils sont écrits :

```
container: fill=#438dd5
tag "external": fill=#999999;dashed=1
```

Chaque ligne se compose d’un sélecteur, d’un deux-points et des clés sous la forme `key=value`, séparées par `;`. Modifier le champ modifie les blocs :

| Vous                                          | Le texte                                          |
| --------------------------------------------- | ------------------------------------------------- |
| changez une valeur                            | cette ligne du bloc est réécrite                  |
| ajoutez une clé à une ligne                   | la clé est ajoutée à la fin du bloc               |
| retirez une clé                               | sa ligne dans le bloc est supprimée               |
| ajoutez une ligne, comme `database: fill=red` | un nouveau bloc `style`, après les blocs affichés |
| supprimez une ligne                           | son bloc est supprimé                             |
| changez le sélecteur d’une ligne              | le sélecteur du bloc change, son contenu reste    |

Une modification faite ici change le style de **tous** les éléments auxquels le bloc s’applique, pas seulement de l’élément sélectionné ; c’est le but. Pour ne changer que cet élément, utilisez plutôt [sa propre apparence](#lapparence-dun-élément).

### Les sélecteurs que le champ accepte

Le champ n’accepte que les sélecteurs qui s’appliquent à l’élément sélectionné :

| Sélecteur                                              | Exemple                    |
| ------------------------------------------------------ | -------------------------- |
| Son type                                               | `container`                |
| Une de ses étiquettes                                  | `tag "external"`           |
| Son type, ou son identifiant, et une de ses étiquettes | `container tag "external"` |
| Tous les éléments                                      | `*`                        |
| Son identifiant                                        | `shop.db`                  |

Une ligne avec son identifiant, comme `shop.db: fill=#fee2e2`, ne donne un style qu’à cet élément, comme un bloc dans le texte. Une clé `shape` donne son contour, comme le fait une clause `shape`. Le champ n’affiche pas ce bloc : c’est l’apparence propre de l’élément.

Une ligne pour un autre type, ou pour les relations, est refusée, et la ligne d’état dit pourquoi : `style person does not apply to shop.db; edit it with nothing selected`.

## Le thème et les styles du document

Cliquez sur une partie vide du canevas. Tant que rien n’est sélectionné, le panneau Properties montre le document, en six sections :

| Section        | Contenu                                                                                                                                                   |
| -------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **View**       | Ce que montre la vue actuelle, et sa [disposition](layouts.md#régler-la-disposition-depuis-le-canevas)                                                    |
| **General**    | Le [titre et la description](element-properties.md#le-titre-et-la-description-du-modèle) du modèle, et le [thème](themes.md#choisir-un-thème) du document |
| **Appearance** | [L’apparence du canevas](themes.md#lapparence-du-canevas) : son fond, **Show kind text** et **Preview export**                                            |
| **Styles**     | Tous les [blocs de style](#blocs-de-style) du document                                                                                                    |
| **Kinds**      | Chaque [type que vous avez déclaré](#vos-propres-types)                                                                                                   |
| **Advanced**   | Le thème et la notation de cette vue, et [le thème que vous avez déclaré](themes.md#un-thème-à-vous)                                                      |

**Styles**, **Kinds** et **Advanced** sont repliées au départ, et l’application retient les sections que vous avez ouvertes.

### Blocs de style

**Styles** a une ligne pour chaque bloc de style du document, y compris ceux des relations. Une ligne montre le sélecteur du bloc et un court résumé de ses clés, comme `fill=#438dd5`.

| Pour                               | Faites ceci                                                                                       |
| ---------------------------------- | ------------------------------------------------------------------------------------------------- |
| Changer ce qu’un bloc met en forme | Choisissez ou tapez son sélecteur                                                                 |
| Changer ses clés                   | Ouvrez la ligne avec **▸** et utilisez ses réglages, les mêmes que pour un élément                |
| Supprimer le bloc                  | Cliquez sur **−**                                                                                 |
| Ajouter un bloc                    | Cliquez sur **Add style block**, donnez un sélecteur à la nouvelle ligne, puis définissez une clé |

Un sélecteur est `*`, `relationship`, un type, un type de relation comme `relationship async`, ou une étiquette comme `tag "external"` ou `relationship tag "legacy"`. Une nouvelle ligne est écrite dans le texte dès qu’elle a sa première clé.

### Vos propres types

**Kinds** a une ligne pour chaque [type que le document déclare](../dsl/your-own-kinds.md), y compris ceux des relations. Une ligne montre le nom du type et un court résumé : sur quoi il est construit, sa forme et son apparence.

| Pour                    | Faites ceci                                                                                          |
| ----------------------- | ---------------------------------------------------------------------------------------------------- |
| Ajouter un type         | Cliquez sur **Add kind**, choisissez sur quoi il est construit et tapez son nom                      |
| Renommer un type        | Tapez le nouveau nom à la place de l’ancien. Tout ce qui a ce type suit                              |
| Changer ce qu’il dit    | Ouvrez la ligne avec **▸** : sur quoi il est construit, sa forme, ses compartiments et son apparence |
| Ajouter un compartiment | Cliquez sur **Add compartment** dans la ligne ouverte et nommez-le. Il peut ensuite avoir un titre   |
| Supprimer un type       | Cliquez sur **−**. Ce qui a ce type prend sa base, et ses blocs de style disparaissent               |

Un nouveau type est écrit dans le texte dès qu’il a un nom, et **Add shape** et le champ **Kind** d’un élément le proposent alors. Un type de relation est construit sur `relationship`, `async` ou un autre type de relation, et n’a ni forme ni compartiments.

Quand une modification est impossible, l’application dit pourquoi et ne touche pas au texte :

- Le nom est déjà pris par un autre type, même intégré, par un élément, une relation ou un scénario, ou le texte l’emploie déjà comme type sans le déclarer.
- Un élément ou une relation a le type modifié, et sa nouvelle base ne lui convient pas.
- Le type à supprimer sert à une vue pour choisir ses éléments, ou des éléments l’ont et il n’est construit sur rien ou l’est sur `note`.
- Des éléments ont des lignes dans un compartiment qui disparaîtrait ou changerait de nom.

Un type venu d’un [fichier importé](../dsl/models-in-several-files.md) figure aussi dans la liste, et se modifie dans ce fichier.

## Thèmes intégrés

[Les thèmes sur le canevas](themes.md#thèmes-intégrés) énumère les dix-huit thèmes intégrés, de `default` à `terminal`, et dit comment en choisir un.

## Appliquer une modification

Un champ de texte s’applique quand vous appuyez sur Entrée ou quand vous le quittez après une modification, et Échap remet l’ancienne valeur. **Shared styles**, qui a plusieurs lignes, s’applique quand vous le quittez ou avec Ctrl+Entrée (⌘Entrée sur Mac). Une couleur, un choix ou une case à cocher s’applique aussitôt.

Chaque modification est une étape d’annulation, commune avec l’éditeur de texte : Ctrl+Z (⌘Z sur Mac) d’un côté ou de l’autre l’annule.

## Ce qui arrive à votre texte

Le texte reste la source de vérité, et le panneau y change le moins de choses possible :

| Modification                      | Dans le texte                                                                         |
| --------------------------------- | ------------------------------------------------------------------------------------- |
| Une valeur changée                | Réécrite là où elle est, les commentaires et l’alignement de cette ligne restent donc |
| Une clé retirée                   | Sa ligne est supprimée. Un bloc écrit sur une ligne reste sur une ligne               |
| Une nouvelle clé                  | Va à la fin de son bloc                                                               |
| Un nouveau bloc                   | Va après les autres blocs de style, ou au-dessus de `model` s’il n’y en a pas         |
| Une nouvelle instruction de thème | Va après les déclarations de thèmes                                                   |
| Un thème renommé                  | Son nom change partout où le texte le nomme                                           |
| Un thème supprimé                 | Ses lignes disparaissent, et ce qui le nommait nomme le thème qu’il étend             |
| Un nouveau type                   | Va après les autres types, ou au-dessus des blocs de style                            |
| Un type renommé                   | Son nom change partout où le texte le nomme                                           |
| Un type supprimé                  | Ses lignes et ses blocs de style disparaissent, et ce qui le nommait nomme sa base    |

L’ordre dans lequel vous avez écrit les choses est conservé, quel que soit celui dans lequel vous les tapez dans un champ. Changer le remplissage du conteneur depuis le panneau transforme

```
style container {
  fill "#438dd5"   // brand blue
  stroke "#3c7fc0"
}
```

en

```
style container {
  fill "#1168bd"   // brand blue
  stroke "#3c7fc0"
}
```

## À savoir

| Sujet                                  | Ce qu’il faut savoir                                                                                                                                                              |
| -------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `true` et `false`                      | Ils apparaissent comme `1` et `0` dans les champs, tels que draw.io les écrit : `dashed true` est `dashed=1`. Une entrée que vous ne changez pas garde le mot que vous avez écrit |
| `;` dans une valeur                    | Impossible dans **Shared styles** et **Other**, où `;` sépare les clés                                                                                                            |
| Le nom d’un type                       | Aucun élément ne le porte : `database = component "…"` est une erreur, donc `style database { … }` désigne toujours le type                                                       |
| Les types fondés sur un type           | Un bloc pour ce type les atteint : `style container` s’applique aussi à un `kind store = container`, et `style bpmn:task` aux tâches utilisateur                                  |
| Plusieurs blocs avec le même sélecteur | Ils apparaissent sur plusieurs lignes. Le dernier l’emporte quand ils définissent la même clé                                                                                     |
| Où c’est possible                      | L’application web et l’application de bureau                                                                                                                                      |

### Pools et couloirs

Les pools et les couloirs se dessinent en bandes (swimlanes) de par leur type. Un `bpmn:pool` ou un `bpmn:lane` porte son nom le long du côté gauche, comme les outils BPMN le dessinent, et `style bpmn:pool { horizontal true }` le met en haut.

Un couloir placé par une disposition automatique est une bande en travers du flux ; son nom va donc là où le flux laisse de la place : sur le côté quand le flux va vers la droite, en haut quand il descend.

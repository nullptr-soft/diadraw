# Modifier les propriétés sur le canevas

Un élément est plus qu’un bloc avec un nom. Son type décide comment il est dessiné, `classifier` et `description` ajoutent des détails, `shape` choisit un contour, les étiquettes le regroupent pour les styles, `style` change son apparence et `prop` conserve tout ce que vous voulez garder avec lui :

```diadraw example
model {
  web = container "Web app" classifier "React"
  db = database "Orders DB" classifier "Postgres" tag "pii" prop "owner" "Ann" description "Orders and their lines."
  web -> db "writes"
}
```

Vous pouvez écrire tout cela dans le texte, mais rien ne vous y oblige. Sélectionnez un élément sur le canevas, et le [panneau Properties](panels.md#le-panneau-properties) à côté du canevas montre ses champs.

## Ce que montre le panneau

| Sélection        | Le panneau montre                                                                                                                                                                                 |
| ---------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Rien             | Le document : sa [vue, son thème et ses styles](styles-and-themes.md#le-thème-et-les-styles-du-document), ainsi que le [titre et la description](#le-titre-et-la-description-du-modèle) du modèle |
| Un élément       | [Les champs de l’élément](#les-champs-dun-élément), sous son libellé, son type et son identifiant                                                                                                 |
| Une ligne        | [Les champs de la relation](relationship-properties.md)                                                                                                                                           |
| Une annotation   | [Ses propres champs](annotating-a-view.md#en-modifier-une)                                                                                                                                        |
| Plusieurs objets | Combien sont sélectionnés, et rien à modifier                                                                                                                                                     |

Le panneau reste à côté du canevas quelle que soit la sélection : sélectionner ne déplace donc jamais le diagramme.

## Les champs d’un élément

Les champs sont répartis en quatre sections. **General** et **Appearance** sont ouvertes au départ, et **Layout** et **Advanced** repliées.

Cliquez sur le titre d’une section pour l’ouvrir ou la replier. L’application retient les sections que vous avez ouvertes, dans ce navigateur, pour tous les documents. Survolez le titre d’un champ pour voir comment le texte l’appelle.

### La section General

| Champ     | Ce qu’il écrit                  | Comment le remplir                                                                                                                            |
| --------- | ------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------- |
| **Label** | Le libellé entre guillemets     | N’importe quel texte. S’il reste vide, le libellé est `""` et le bloc n’a pas de texte à lui ; tapez l’identifiant pour le montrer de nouveau |
| **Kind**  | Le type après `=`               | `container`, `database`, `person`, … ou l’`alias:kind` d’une bibliothèque                                                                     |
| **Shape** | `shape …` dans `style ID { … }` | Une forme de base comme `cylinder` ou `hexagon`, ou la forme d’une bibliothèque. Voir [son apparence propre](element-look.md)                 |

**Kind** est une liste où choisir, qui accepte aussi une valeur saisie. Elle contient les types intégrés et ceux des bibliothèques du document.

### La section Appearance

**Appearance** est l’apparence propre à l’élément : ses couleurs, son trait, son texte et, pour un port, son côté. [L’apparence d’un élément](element-look.md) décrit ses réglages et son sélecteur de couleurs.

### La section Layout

| Champ                            | Ce qu’il écrit                        | Comment le remplir                                                                                         |
| -------------------------------- | ------------------------------------- | ---------------------------------------------------------------------------------------------------------- |
| **Direction**, pour un conteneur | `layout of … direction …` dans la vue | Dans quel sens va ce qu’il contient ; voir [Conteneurs](layouts.md#conteneurs)                             |
| **Attached to**                  | `on …`                                | L’identifiant complet de l’élément auquel celui-ci est attaché, comme la tâche d’un événement de bordure   |
| **In groups**                    | `in …`                                | Les identifiants complets des groupes auxquels il appartient, séparés par des virgules : `finance, europe` |

### La section Advanced

**Advanced** commence par les échantillons des [styles prédéfinis](styles-and-themes.md#styles-prédéfinis) et se termine par [Shared styles](styles-and-themes.md#les-styles-partagés-dun-élément), les blocs de style qui s’appliquent à l’élément.

| Champ            | Ce qu’il écrit                       | Comment le remplir                                                                                |
| ---------------- | ------------------------------------ | ------------------------------------------------------------------------------------------------- |
| **Id**           | L’identifiant avant `=`              | Un nom comme `orders`. Toutes les références le suivent : voir [Renommer un élément](renaming.md) |
| **Classifiers**  | Un `classifier "…"` par entrée       | [Des pastilles](#pastilles-et-rangées), comme `entity` et `Java`                                  |
| **Description**  | `description "…"`                    | N’importe quel texte. Voir [plus bas](#les-descriptions)                                          |
| **Tags**         | Un `tag "…"` par étiquette           | Des pastilles, comme `external` et `legacy`                                                       |
| **Facts**        | Une clause `name value` pour chacun  | Un par ligne, les faits que déclare son type, comme `trigger message`                             |
| **Compartments** | Une ligne sous l’en-tête pour chacun | Un par ligne, d’abord le mot de sa partie du bloc : `attribute + id: UUID`, `method + pay()`      |
| **Properties**   | Un `prop "…" "…"` par clé            | Une rangée pour chaque clé                                                                        |

L’aide sous **Facts** énumère les faits du type de l’élément.

### Pastilles et rangées

**Classifiers** et **Tags** montrent chaque entrée sous forme de pastille, et **Properties** est un tableau de clés et de valeurs.

| Pour                                       | Faites ceci                                                                                             |
| ------------------------------------------ | ------------------------------------------------------------------------------------------------------- |
| Ajouter un classificateur ou une étiquette | Tapez le texte, puis appuyez sur Entrée ou sur la virgule. Le champ propose ceux qu’utilise le document |
| Retirer une entrée                         | Cliquez sur son **×**, ou appuyez sur Retour arrière dans le champ vide pour retirer la dernière entrée |
| Ajouter une propriété                      | Cliquez sur **+**, puis tapez sa clé et sa valeur                                                       |
| Changer une propriété                      | Modifiez sa clé ou sa valeur, et appuyez sur Entrée                                                     |
| Retirer une propriété                      | Cliquez sur son **−**                                                                                   |

## Appliquer une modification

| Champ                                                   | Quand elle s’applique                                                                                         |
| ------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------- |
| Un champ d’une ligne                                    | Quand vous appuyez sur Entrée, ou passez à un autre champ après l’avoir modifié                               |
| **Label**                                               | De même. Maj+Entrée commence une nouvelle ligne                                                               |
| **Description**, **Facts**, **Compartments**            | Quand vous quittez le champ, ou appuyez sur Ctrl+Entrée (⌘Entrée sur Mac). Entrée commence une nouvelle ligne |
| Une liste, une case à cocher, une couleur, une pastille | Aussitôt                                                                                                      |

Échap remet un champ comme il était. Chaque modification est une étape d’annulation, commune avec l’éditeur de texte : Ctrl+Z (⌘Z sur Mac) d’un côté ou de l’autre l’annule.

Un libellé peut avoir plusieurs lignes, dans le champ **Label** d’un élément ou d’une relation comme dans le champ qu’un double-clic sur une forme ou une ligne ouvre sur le canevas. Dans le texte, le saut de ligne est `\n` : `web -> db "reads\nand writes"`.

Vider **Shape**, **Description** ou **Attached to** supprime cette propriété. Vider **Compartments**, ou retirer toutes les pastilles ou toutes les rangées, les supprime tous.

### Les valeurs refusées

Une valeur qui serait refusée est entourée de rouge pendant la saisie, et l’infobulle du champ dit pourquoi. Le contour disparaît dès que la valeur est valide.

| Champ               | Refusé                                                                                          |
| ------------------- | ----------------------------------------------------------------------------------------------- |
| **Id**              | Une valeur qui n’est pas un nom, ou un nom déjà pris                                            |
| **Kind**, **Shape** | Une valeur qui n’est pas un nom, par exemple avec des espaces ou d’autres signes de ponctuation |
| **Other**           | Une clé contenant `=` ou `;`. Une valeur ne peut pas non plus contenir `;`, comme dans le texte |
| **Shared styles**   | Une ligne qui ne peut pas être lue, ou qui ne s’applique pas à l’élément                        |
| **Compartments**    | Une ligne dont le premier mot n’est pas l’un des compartiments du type                          |

Une `uml:class` a les compartiments `parameter`, `attribute` et `method`, et un `container` n’en a aucun. Quand un type ou une forme est refusé, la ligne d’état dit aussi pourquoi, et rien n’est écrit.

Une modification qui mettrait une erreur dans le texte est refusée aussi. Un message au bas du canevas dit pourquoi, et rien n’est écrit. Deux exemples :

- Le fait `abstract true`, parce que le texte lit `abstract` comme une partie de l’apparence de l’élément.
- Un nouveau **Kind** qui n’accepte pas les compartiments de l’élément. Videz d’abord **Compartments**.

## Les descriptions

Dans **Description**, Entrée commence une nouvelle ligne. Une description de plusieurs lignes est écrite sous forme de chaîne bloc, une ligne de texte par ligne, en retrait sous l’élément :

```
model {
  db = container "Orders DB" classifier "Postgres" description """
    Orders and their lines.

    Archived after two years.
  """
}
```

Vous pouvez aussi la saisir ainsi dans le texte. `"""` l’ouvre et la ferme, et le retrait commun aux lignes ne fait pas partie de la description (voir la [référence du DSL](../dsl/syntax.md#chaînes-blocs)).

Le canevas dessine la description sous le libellé et les classificateurs, en plus petits caractères. Elle rend le bloc plus haut pour y tenir, et plus large pour les longues lignes : jusqu’à 240 px, ou 320 px pour un losange ou une ellipse. Les lignes plus longues vont à la ligne, et les sauts de ligne et les lignes vides sont gardés.

Ceux-ci ne montrent que le libellé :

- les cercles ;
- les libellés dessinés hors de la forme : acteurs, `labelPosition` et `verticalLabelPosition` ;
- les dessins qui contiennent leur libellé ;
- les importations de draw.io avec un `style` à elles ;
- les éléments dessinés comme des limites autour de leurs enfants.

## Le titre et la description du modèle

Un modèle peut dire comment il s’appelle et de quoi il parle. Les deux vont en tête du bloc `model`, écrits comme le libellé et la description d’un élément :

```
model "Order system" description """
  How an order goes from the shop to the warehouse.

  Owned by the checkout team.
""" {
  shop = system "Shop"
}
```

Cliquez sur une partie vide du canevas, et le panneau Properties les montre comme les deux premiers champs sous **General** :

| Champ           | Ce qu’il écrit                   | Comment le remplir                                                              |
| --------------- | -------------------------------- | ------------------------------------------------------------------------------- |
| **Title**       | Le libellé après `model`         | N’importe quel texte sur une ligne. Vide, il disparaît                          |
| **Description** | `description "…"` après le titre | N’importe quel texte. Entrée commence une nouvelle ligne ; vide, elle disparaît |

Le titre change quand vous appuyez sur Entrée ou quittez le champ, et la description quand vous le quittez. Échap rétablit le champ. Une description de plus d’une ligne est écrite sous forme de chaîne bloc.

Les deux appartiennent au modèle, pas à une vue. Ils ne disent rien de la façon dont le diagramme est dessiné, et aucune vue ne les dessine : le titre d’une vue est une décoration [`text`](../dsl/decorations-and-connectors.md).

## Relations

Sélectionnez une ligne, et le panneau montre la relation. Voir [Les propriétés d’une relation sur le canevas](relationship-properties.md).

## Ce qui arrive à votre texte

Le texte reste la source de vérité : chaque modification dans le panneau devient donc une modification du fichier, et le panneau écrit le moins possible :

| Modification                          | Dans le texte                                                                                           |
| ------------------------------------- | ------------------------------------------------------------------------------------------------------- |
| Une valeur changée                    | Est remplacée là où vous l’avez écrite : un nouveau type ne remplace que le type, dans une flèche aussi |
| Une propriété vidée                   | Est supprimée, avec l’espace qui la précède                                                             |
| Une nouvelle propriété                | S’ajoute après la dernière de la ligne, avant un corps `{ … }` ou un commentaire                        |
| Le nouveau libellé d’une ligne        | Se met juste après sa cible, là où s’écrivent les libellés                                              |
| Des étiquettes et des classificateurs | Ceux que vous gardez restent où ils sont, et les nouveaux vont à la fin                                 |

Les commentaires, l’alignement, le corps de l’élément et tout le reste du fichier restent intacts. Si vous changez le libellé dans le panneau,

```
    web = container "Web app" classifier "React" tag "edge"  // storefront
```

devient

```
    web = container "Storefront" classifier "React" tag "edge"  // storefront
```

## À savoir

| Sujet                       | Ce qu’il faut savoir                                                                                                                                         |
| --------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Un objet à la fois          | Sélectionnez un seul élément ou une seule ligne pour le modifier. Avec plusieurs éléments sélectionnés, le panneau dit seulement combien                     |
| Supprimer un élément        | Son propre bloc de style part avec lui, comme il le suit quand vous [le renommez](renaming.md)                                                               |
| L’apparence de tout un type | Elle a sa place dans un bloc `style`, pas dans la section **Appearance** de chaque élément. **Shared styles** modifie les blocs qui s’appliquent à l’élément |
| Un port                     | Ajoutez-en un avec [**Diagram ▸ Add port**](relationships.md#ajouter-des-ports-et-des-interfaces-sur-le-canevas)                                             |
| Où c’est possible           | L’application web et l’application de bureau                                                                                                                 |

# Les propriétés d’une relation sur le canevas

Une relation est plus qu’une flèche avec un libellé. Son type choisit une notation, chaque extrémité peut avoir un rôle et une multiplicité, et les étiquettes, les classificateurs et les propriétés en disent davantage :

```diadraw example
import "uml"

model {
  order = uml:class "Order"
  line = uml:class "OrderLine"
  order -[uml:associates]-> line
    source "order" multiplicity "1"
    target "lines" multiplicity "1..*" navigable
}

view main {
  include order line
  layout layered direction right spacing 150
}
```

Vous pouvez écrire tout cela dans le texte, ou sélectionner la ligne sur le canevas et remplir les champs. Le [panneau Properties](panels.md#le-panneau-properties) montre alors la relation. Son titre est le libellé de la ligne ou, si elle n’en a pas, la ligne telle que vous l’écririez, comme `web -> db`.

[Modifier les propriétés sur le canevas](element-properties.md) présente les champs d’un élément, et comment un champ [est appliqué](element-properties.md#appliquer-une-modification) et [arrive dans votre texte](element-properties.md#ce-qui-arrive-à-votre-texte).

## Les quatre sections

| Section              | Contenu                                                                                        | Au départ |
| -------------------- | ---------------------------------------------------------------------------------------------- | --------- |
| **General**          | Les deux extrémités, le libellé et la flèche                                                   | Ouverte   |
| **Connection style** | L’apparence propre à la ligne                                                                  | Ouverte   |
| **Ends**             | Le rôle, la multiplicité et les marques de chaque extrémité                                    | Repliée   |
| **Advanced**         | Le type, le nom, les groupes, les classificateurs, les étiquettes, les faits et les propriétés | Repliée   |

## La section General

| Champ            | Ce qu’il écrit              | Comment le remplir                                                                                                                    |
| ---------------- | --------------------------- | ------------------------------------------------------------------------------------------------------------------------------------- |
| **From**, **To** | Rien                        | Ils montrent les deux extrémités. Pour en changer une, [faites-la glisser](reconnecting-lines.md#rebrancher-une-ligne) sur le canevas |
| **Label**        | Le libellé entre guillemets | N’importe quel texte. Maj+Entrée commence une nouvelle ligne. S’il reste vide, la ligne n’a pas de libellé                            |
| **Arrow**        | `->` ou `<->`               | **One way**, ou **Both ways** avec une pointe à chaque extrémité                                                                      |

Le choix de la flèche s’applique aussitôt. Il garde le type de la ligne, de sorte que `->>` devient `<-[async]->`, et tout le reste de la ligne.

Le style propre à la ligne peut masquer la pointe à la source, avec `startArrow none`. Une remarque sous **Arrow** le dit alors, et son bouton **Use automatic marker** retire cette clé.

## La section Connection style

Ces réglages écrivent le bloc de style qui nomme la ligne. [Extrémités et styles de trait](line-styles.md#les-choisir-dans-lapplication) les énumère.

Une ligne a besoin d’un nom pour avoir un bloc de style. Donner un style à une ligne sans nom la nomme d’abord, comme DiaDraw nomme une ligne dont un tracé a besoin :

| Ce qu’a la ligne | Son nom                                         |
| ---------------- | ----------------------------------------------- |
| Un libellé       | Quatre de ses mots au plus : `writes_orders_to` |
| Pas de libellé   | Ses extrémités : `a_b`                          |
| Un nom déjà pris | Le même nom suivi de `2`, `3`, …                |

Le `route` de la ligne suit le nouveau nom. Pour le choisir, tapez d’abord le vôtre dans **Name**. Tant qu’un bloc de style nomme la ligne, vider **Name** est refusé, et la ligne d’état dit pourquoi.

## La section Ends

Chaque extrémité a six champs. Voici ceux de la source ; ceux de la cible écrivent la même chose sur `target`.

| Champ                   | Ce qu’il écrit                 | Comment le remplir                                                             |
| ----------------------- | ------------------------------ | ------------------------------------------------------------------------------ |
| **Source role**         | `source "…"`                   | Le rôle que joue la source, comme `owner`                                      |
| **Source multiplicity** | `source multiplicity "…"`      | Le texte à cette extrémité, comme `1` ou `0..*`                                |
| **Source navigable**    | `navigable` ou `not navigable` | Choisissez : une pointe ouverte, une croix, ou **unspecified**                 |
| **Source aggregation**  | `shared` ou `composite`        | Choisissez : un losange vide ou plein à cette extrémité, ou **unspecified**    |
| **Source owned**        | `owned`                        | **owned (dot)** dessine le point de propriété, et **unspecified** n’écrit rien |
| **Source qualifiers**   | Un `qualifier "…"` par ligne   | Un par ligne, comme `id: UUID`                                                 |

Un choix dans une liste s’applique aussitôt, et les autres champs s’appliquent comme ceux d’un élément. Un rôle ou une multiplicité laissés vides ne mettent rien à cette extrémité.

Les listes ne montrent que ce qu’écrit la ligne elle-même, pas ce que son type fixe d’avance. `uml:composes` met une composition à la source, et sa **Source aggregation** indique toujours **unspecified**. Ce que fixe un type peut aussi donner la propriété d’une extrémité qui indique **unspecified**.

## La section Advanced

**Advanced** commence par les [styles prédéfinis](styles-and-themes.md#styles-prédéfinis), comme pour un élément.

| Champ                  | Ce qu’il écrit                      | Comment le remplir                                                                            |
| ---------------------- | ----------------------------------- | --------------------------------------------------------------------------------------------- |
| **Kind**               | Le type dans la flèche              | `async`, `uml:inherits`, …, dans la liste du champ. S’il reste vide, la ligne n’a pas de type |
| **Name (optional id)** | `name =` devant la ligne            | Un identifiant comme `checkout`. Laissé vide, il montre en gris l’identifiant dérivé          |
| **In groups**          | `in …`                              | Les identifiants complets des groupes auxquels appartient la ligne, séparés par des virgules  |
| **Classifiers**        | Un `classifier "…"` pour chacun     | [Des pastilles](element-properties.md#pastilles-et-rangées), comme `HTTPS` et `JSON`          |
| **Tags**               | Un `tag "…"` pour chacune           | Des pastilles, comme `async` et `legacy`                                                      |
| **Facts**              | Une clause `name value` pour chacun | Un par ligne, les faits que déclare le type de la ligne, comme `identifying true`             |
| **Properties**         | Un `prop "…" "…"` par clé           | Une rangée pour chaque clé                                                                    |

L’aide sous **Facts** énumère les faits du type de la ligne. Un `bpmn:association` y dit sa direction : `towards both`.

## Nommer une relation

**Name** est l’identifiant de la relation quand vous lui en avez donné un, et reste vide quand l’identifiant est tiré des extrémités (voir [Relations nommées](relationship-ids.md#les-relations-nommées)).

| Vous         | Le texte                         |
| ------------ | -------------------------------- |
| Tapez un nom | `name = ` se met devant la ligne |
| Videz le nom | Il est de nouveau supprimé       |

La ligne reste sélectionnée sous son nouvel identifiant. Son `route` prend le nouveau nom ou, quand vous videz le nom, les extrémités de la ligne : les points de pli faits à la main sont donc gardés. Nommer la ligne dans

```
model {
  …
  web -> db "writes"
}

view main {
  route web -> db via 200, 80
}
```

`calls` change deux endroits :

```
  calls = web -> db "writes"
  …
  route calls via 200, 80
```

Nommer une ligne ou lui retirer son nom peut changer les identifiants dérivés d’autres lignes entre les deux mêmes éléments, car leurs `#2`, `#3` comptent les lignes sans nom qui les précèdent. Aucun tracé n’utilise ces identifiants : rien de ce qui a été tracé à la main ne perd donc son tracé.

### Les noms refusés

Le champ est entouré de rouge tant qu’il contient un nom qu’il ne peut pas prendre, et la ligne d’état dit pourquoi.

| Refusé                                                                                                                                                                          | Pourquoi                                                 |
| ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------- |
| Un nom qui n’est pas un identifiant, ou qu’une autre relation porte déjà                                                                                                        | Un nom est un seul mot, et il désigne une seule ligne    |
| Vider le nom d’une ligne qu’une vue trace ou dessine en connecteurs, quand d’autres lignes joignent les mêmes extrémités                                                        | Son tracé ne pourrait pas dire de quelle ligne il s’agit |
| Vider le nom d’une telle ligne qui se termine sur une ligne nommée comme [un élément à l’intérieur du conteneur de la vue](reconnecting-lines.md#quand-un-élément-porte-ce-nom) | La même raison                                           |
| Donner un tel nom à une ligne pendant que la vue trace ou met en connecteurs une ligne sans nom qui s’y termine                                                                 | Nommez d’abord cette autre ligne                         |
| Vider le nom pendant qu’un bloc de style nomme la ligne                                                                                                                         | La ligne garde un nom tant qu’elle a un style            |

## À savoir

| Sujet                           | Ce qu’il faut savoir                                                                                                                                   |
| ------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Une ligne à la fois             | Avec plusieurs éléments sélectionnés, le panneau dit seulement combien. Un double-clic sur une ligne permet toujours de modifier son libellé sur place |
| `shape` et `description`        | Les relations les ignorent. Le panneau ne les propose pas, et le texte les signale par un avertissement                                                |
| Renommer ou supprimer une ligne | Son propre bloc de style la suit                                                                                                                       |
| Où c’est possible               | L’application web et l’application de bureau                                                                                                           |

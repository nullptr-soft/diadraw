# Styles prédéfinis

Chaque thème intégré donne une apparence aux étiquettes de couleur `grey`, `red`, `orange`, `yellow`, `green`, `teal`, `blue`, `purple` et `pink`, une étiquette suffit donc à un élément ou à une ligne pour en prendre une :

```
model {
  api = container "API" tag "blue"
  db  = database "Orders DB" tag "green"
  api -> db "writes" tag "red"
}
```

## Ce que prend un élément, et ce que prend une ligne

| Entrée     | Ce qu’elle prend                                                 |
| ---------- | ---------------------------------------------------------------- |
| Un élément | Le remplissage, la ligne et la couleur de texte de cette couleur |
| Une ligne  | La couleur de ligne et de libellé de cette couleur               |

Les nuances viennent du thème :

| Thème                              | Nuances                                     |
| ---------------------------------- | ------------------------------------------- |
| Intégré, sur un arrière-plan clair | Des remplissages clairs avec un texte foncé |
| Intégré, sur un arrière-plan foncé | Des remplissages foncés avec un texte clair |
| Un thème que vous déclarez         | Les nuances du thème qu’il étend            |

`external` dit ce qu’est un élément (un système externe), il n’est donc pas proposé comme style.

## Leur place dans l’ordre

Les styles prédéfinis sont les règles d’étiquette du thème écrites sans type : `style tag "blue" { … }` et `style relationship tag "blue" { … }`.

Ils s’appliquent à l’étape des étiquettes de l’ordre du document : au-dessus de l’apparence d’un type et des blocs `*` et de type du document, au-dessous de ses blocs d’étiquette et des blocs qui nomment l’élément ou la ligne. [Les règles d’étiquette d’un thème](which-style-wins.md#les-règles-détiquette-dun-thème) donne la règle entière.

`style container { fill … }` ne masque donc pas un conteneur bleu, et le `style tag "blue"` du document en change le style.

## Les libellés hors d’une forme

La couleur de texte d’un style est faite pour un texte sur son remplissage. Un libellé dessiné sur le canevas, comme le nom d’une personne sous la silhouette ou celui d’une icône, prend une autre couleur :

| Le document                                                                                                     | La couleur du libellé   |
| --------------------------------------------------------------------------------------------------------------- | ----------------------- |
| Donne à l’élément ou à la ligne un `fontColor` sans le style prédéfini, par un bloc `*`, de type ou d’étiquette | Ce `fontColor`          |
| N’en donne aucun                                                                                                | Le `labelText` du thème |

## Vos propres styles prédéfinis

[Votre propre thème](your-own-themes.md) ajoute ses styles prédéfinis, avec n’importe quelles clés, et change un style intégré en l’écrivant à nouveau :

```
theme brand extends default {
  style tag "critical" { fill "#fee2e2" strokeWidth 3 }
}

theme brand
```

## Sur le canevas

Le panneau Properties montre les styles prédéfinis du thème de la vue sous forme d’échantillons, au début de la section **Advanced**. Il montre ceux des éléments quand un élément est sélectionné, et ceux des lignes quand une ligne l’est.

| Vous cliquez sur                                                                                      | Ce qui se passe                                                 |
| ----------------------------------------------------------------------------------------------------- | --------------------------------------------------------------- |
| Un échantillon                                                                                        | La sélection reçoit l’étiquette de ce style                     |
| L’échantillon du style que la sélection a déjà                                                        | Le style est retiré                                             |
| Un échantillon, quand la sélection a un style qui dit plus qu’une couleur et règle les mêmes couleurs | Le clic est refusé, avec le conseil de retirer d’abord ce style |

Le nouveau style prend la place des autres styles qui ne règlent que des couleurs et ont une clé en commun avec lui. Une couleur remplace une couleur, et un style qui met seulement la ligne en tirets reste.

- Un style qui dit plus qu’une couleur, comme `critical` avec son contour épais, n’est jamais retiré par un autre.
- Les autres étiquettes restent.
- Un élément ou une ligne qui a sa propre apparence d’une importation draw.io, c’est-à-dire les blocs que l’importation a écrits pour lui, ne montre pas d’échantillons.

La complétion après `tag "` propose aussi ces styles, sur une déclaration et dans un `style … tag`, et ceux des lignes sur une ligne. Le guide montre les échantillons dans [Styles prédéfinis](../guide/styles-and-themes.md#styles-prédéfinis).

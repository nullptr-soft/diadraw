# Quel style l’emporte

Plusieurs choses donnent son apparence à un élément ou à une ligne : le thème, son type, et chaque bloc `style` qui le touche. Chacune ne règle que ses propres clés. Quand deux règlent la même clé, celle qui vient plus loin dans l’ordre ci-dessous l’emporte, et au sein d’une même étape, c’est le dernier bloc.

## Un élément

| Étape | Ce qui s’applique                                                                                                                                    |
| ----- | ---------------------------------------------------------------------------------------------------------------------------------------------------- |
| 1     | Le thème                                                                                                                                             |
| 2     | L’apparence d’[un type déclaré](your-own-kinds.md)                                                                                                   |
| 3     | Les blocs `*`                                                                                                                                        |
| 4     | Les blocs du type, avec ceux du type de base au-dessous                                                                                              |
| 5     | Les règles d’étiquette du thème, sauf celle d’`external`, dans l’ordre propre au thème. Ses [styles prédéfinis](predefined-styles.md) en font partie |
| 6     | Les blocs d’étiquette                                                                                                                                |
| 7     | Les blocs de type avec étiquette                                                                                                                     |
| 8     | Les blocs qui nomment l’élément                                                                                                                      |
| 9     | Les blocs qui nomment l’élément avec une étiquette                                                                                                   |

```
style * { fontColor "#334155" }          // step 3
style container { fill "#438dd5" }       // step 4
style tag "legacy" { fill "#999999" }    // step 6: a legacy container is grey
style shop.db { fill "#fee2e2" }         // step 8: shop.db is pink, legacy or not

model {
  shop = system "Shop" {
    db = container "Orders" tag "legacy"
    api = container "API" tag "legacy"
  }
}
```

Le `notation` d’une vue y change l’apparence d’un type de bibliothèque à l’étape 2, celle de l’apparence propre au type : au-dessus du thème, au-dessous de tous les blocs de style.

Un `c4:instance` dessiné comme un autre élément reçoit le style de cet élément, puis celui de ses propres blocs, à partir de l’étape 4. Un type déclaré à partir de l’instance vient en premier, donc au-dessus des blocs `*`.

## Une relation

| Étape | Ce qui s’applique                                                                                                                   |
| ----- | ----------------------------------------------------------------------------------------------------------------------------------- |
| 1     | Le thème                                                                                                                            |
| 2     | Les blocs `relationship`                                                                                                            |
| 3     | Le dessin de son [type de relation](relationship-kinds.md), dans la notation de la vue si elle en a une                             |
| 4     | L’apparence de l’interface à laquelle elle se termine (voir [Interfaces fournies et requises](provided-and-required-interfaces.md)) |
| 5     | Les clés propres à un type déclaré                                                                                                  |
| 6     | Les blocs de type                                                                                                                   |
| 7     | Les règles d’étiquette du thème                                                                                                     |
| 8     | Les blocs d’étiquette                                                                                                               |
| 9     | Les blocs de type avec étiquette                                                                                                    |
| 10    | Les blocs qui nomment la ligne                                                                                                      |

L’étape 3 est au-dessus de l’étape 2, un bloc pour toutes les lignes ne touche donc pas au triangle d’un héritage.

## Où se placent les règles d’un thème

Un thème est la couche la plus basse de l’apparence d’un dessin. Il est sous l’apparence d’un type, qu’elle vienne d’un type déclaré ou des couleurs d’un type de bibliothèque, et sous les blocs `style` du document. Seules ses règles d’étiquette, sauf celle d’`external`, vont plus haut.

- Au sein du thème, les règles s’appliquent dans l’ordre du document : `*`, type, étiquette, type avec étiquette, et le type le plus proche l’emporte.
- Les règles d’un thème viennent après celles du thème qu’il étend ; de deux règles aussi précises, c’est donc la sienne qui l’emporte.
- Les `fill`, `stroke` et `fontColor` d’un thème sont les couleurs de l’élément, que remplace tout bloc `style` ou toute apparence d’un type. Cela ne vaut pas pour ses règles d’étiquette.
- Un libellé dessiné hors de sa forme, sur le canevas, prend la couleur `labelText`, sauf si le document règle `fontColor`. C’est le cas du libellé d’un bonhomme, de celui d’un acteur ou de celui placé sous une icône.

### Les règles d’étiquette d’un thème

Les règles d’étiquette d’un thème, sauf celle d’`external`, s’appliquent à l’étape des étiquettes de l’ordre du document : l’étape 5 pour un élément et l’étape 7 pour une ligne.

| Elles sont    | Quoi                                                                                                                     |
| ------------- | ------------------------------------------------------------------------------------------------------------------------ |
| Au-dessus de  | L’apparence d’un type, y compris les couleurs propres à un type de bibliothèque, et les blocs `*` et de type du document |
| Au-dessous de | Les blocs d’étiquette du document et les blocs qui nomment l’élément ou la ligne                                         |

`style container { fill … }` ne masque donc pas un conteneur bleu, et le `style tag "blue"` du document en change le style.

- Les règles du thème pour un type avec étiquette, comme `style process tag "blue"`, viennent aussi à cette étape.
- Entre elles, elles gardent l’ordre propre au thème ; au sein du thème, la plus précise l’emporte donc toujours.
- Toutes passent avant les blocs d’étiquette du document.
- Les autres règles du thème, dont celle d’`external`, restent dans la couche du thème, sous tous les blocs du document.

## Avec le thème `drawio`

Dans un document qui a le thème `drawio`, les étapes à partir des blocs d’étiquette sont le style draw.io propre à l’élément ou à la ligne :

| Un élément ou une ligne                            | Comment c’est dessiné                                                                                                 |
| -------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------- |
| Avec un bloc d’étiquette ou de type avec étiquette | À la manière de draw.io, remplissage blanc et contour noir, pour ce que ne disent ni ces blocs ni ceux qui le nomment |
| Sans un tel bloc                                   | Avec l’apparence du thème, quoi que change un bloc qui le nomme                                                       |

Il s’agit du thème du document : `theme drawio` dans une vue ne change que les couleurs et les polices de la vue.

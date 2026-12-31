# Clés de style des éléments

Les clés d’un bloc règlent l’apparence, un `key value` par ligne :

```
style api {
  fill "#dae8fc"
  stroke "#6c8ebf"
  strokeWidth 2
  dashed true
  dashPattern "4 2"
  italic true
}

model {
  api = process "API"
}
```

| Partie de l’apparence                                                    | Clés                                                                                                                                           |
| ------------------------------------------------------------------------ | ---------------------------------------------------------------------------------------------------------------------------------------------- |
| Le remplissage et le contour                                             | `fill`, `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded`, `double`, `opacity`                                                       |
| Le texte                                                                 | `fontColor`, `fontSize`, `fontStyle`, `bold`, `italic`, `lineFontStyles`, `fontRuns`, `fontFamily`                                             |
| La place du libellé                                                      | `align`, `verticalAlign`, `labelPosition`, `verticalLabelPosition`, `spacingTop`, `spacingLeft`, `spacingRight`, `spacingBottom`, `boundedLbl` |
| Les formes de draw.io                                                    | `size`, `direction`, `tabWidth`, `tabHeight`, `tabPosition`, `jettyWidth`, `jettyHeight`                                                       |
| Les ports, les cadres, les lignes de vie, les bandes et les branchements | `side`, `labelAt`, `bodyFill`, `participant`, `lifelineDashed`, `horizontal`, `gatewayMarker`                                                  |
| Le texte du type                                                         | `kindText`                                                                                                                                     |
| Les ornements                                                            | `anchor`, `anchorOffset`                                                                                                                       |

[Clés de style des lignes](line-style-keys.md) donne les clés d’une ligne, et [Formes de base](base-shapes.md) ce qu’accepte `shape`.

## Comment s’écrit une valeur

`labelAt`, `labelOffset`, `anchor`, `anchorOffset` et `lineFontStyles` acceptent plusieurs nombres, comme les épingles d’une vue : `labelOffset 0, 10`. Entre guillemets (`"0,10"`), c’est une erreur qui montre cette écriture, et ils ne sont pas lus.

Dans un bloc, une clé qui s’active ou se désactive s’écrit `true` ou `false`. `1` ou `0` y provoque un avertissement qui montre le mot : `dashed 1` avertit d’écrire `dashed true`.

Les clés inconnues sont conservées, les styles de draw.io passent donc tels quels. Provoquent un avertissement :

- Une clé à une ou deux lettres d’une clé connue : `fontcolor`, `colour`.
- Un mot là où une clé prend un nombre : `fontStyle bold`, `dashed yes`.

## Le remplissage et le contour

| Clé           | Ce qu’elle accepte                                        |
| ------------- | --------------------------------------------------------- |
| `dashPattern` | Avec `dashed true`, les tirets entre guillemets : `"4 2"` |
| `double`      | Un second contour à l’intérieur du premier                |
| `opacity`     | 0–100                                                     |

## Le texte

| Clé              | Ce qu’elle accepte                                                                                                                               |
| ---------------- | ------------------------------------------------------------------------------------------------------------------------------------------------ |
| `fontStyle`      | Gras 1, italique 2, souligné 4, barré 8                                                                                                          |
| `bold`, `italic` | `true` ou `false`                                                                                                                                |
| `lineFontStyles` | Un `fontStyle` par ligne du libellé, comme `0, 1` pour une première ligne normale et une seconde en gras                                         |
| `fontRuns`       | Des suites de caractères du libellé (points de code), sauts de ligne compris, chacune sous la forme `count:fontStyle` et toutes entre guillemets |
| `fontFamily`     | La police d’un libellé, sur un élément ou une ligne : `"Courier New"`, ou une liste comme `"Permanent Marker, cursive"`                          |

`fontRuns "5:0,4:8,5:0"` donne «Text » normal, «Text» barré et « Text» normal. Il est ignoré quand les nombres ne totalisent pas la longueur du libellé, comme après une modification. Tant que `fontRuns` s’applique, `fontStyle` et `lineFontStyles` ne s’appliquent pas.

Un ordinateur qui n’a pas la police de `fontFamily` prend celle du thème, ou Helvetica et Arial pour un élément ou une ligne importés.

## La place du libellé

Les clés d’espacement gardent de la place libre autour d’un libellé dans la forme, ou à l’écart de son coin.

- Avec à la fois un `labelPosition` de `left` ou `right` et un `verticalLabelPosition` de `top` ou `bottom`, le libellé est à l’écart de ce coin, aligné dans une zone de la taille de la forme.
- Un espacement négatif, jusqu’à -10000, ramène cette zone vers la forme. Les espacements négatifs ne comptent nulle part ailleurs.
- Un libellé sur un seul côté ne prend pas d’espacement.

`boundedLbl true` tient le libellé hors de la profondeur d’un cube, du pli d’une note et de l’onglet d’un dossier.

Un `labelPosition` de `left` ou `right` donné seul place le libellé à côté de la forme, quoi que disent du haut et du bas les couches inférieures. Le nom d’un événement temporel UML est sous lui, et à côté de lui avec `labelPosition right`.

Pour cela, les blocs de style du document comptent ensemble, puis chaque type, de celui de l’élément à sa base, puis les blocs du thème.

## Les clés des formes de draw.io

| Clé                                      | Ce qu’elle règle                                                                                                          |
| ---------------------------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| `size`                                   | La profondeur d’un cube, le coin plié d’une note, la coupe des coins d’un octogone                                        |
| `direction` d’un cube                    | Où est la profondeur : `east` en haut à gauche, `south` en haut à droite, `west` en bas à droite, `north` en bas à gauche |
| `tabWidth`, `tabHeight` et `tabPosition` | L’onglet rectangulaire d’un dossier. `tabPosition` vaut `left` ou `right`                                                 |
| `jettyWidth` et `jettyHeight`            | Les deux languettes d’un module                                                                                           |

Un dossier à onglet rectangulaire qui contient des éléments écrit son nom dans l’onglet.

## Ports

| Clé       | Ce qu’elle règle                                                                                                                |
| --------- | ------------------------------------------------------------------------------------------------------------------------------- |
| `side`    | Le côté de son propriétaire où se trouve le port : `north`, `south`, `east` ou `west`                                           |
| `labelAt` | Si le nom du port est dessiné à l’intérieur de son propriétaire ou à l’extérieur : `inside`, ou `outside`, la valeur par défaut |

Voir [Ports](ports-and-groups.md#où-se-trouve-un-port).

## Cadres

| Clé                     | Ce qu’elle règle pour un `frame`                                              |
| ----------------------- | ----------------------------------------------------------------------------- |
| `tabWidth`, `tabHeight` | L’onglet de son nom, d’au moins 10 × 15. Sans elles, l’onglet s’ajuste au nom |
| `fill`                  | La couleur de l’onglet                                                        |
| `bodyFill`              | La couleur du reste du cadre, qui sinon n’est pas rempli                      |

Un corps rempli est dessiné sous les lignes de vie, les conteneurs, les blocs, les groupes et les cadres plus petits qu’il entoure, et par-dessus ceux qui l’entourent. Un cadre dessiné avec le thème `drawio` garde sa place, comme dans draw.io.

Un onglet réglé par `tabWidth` ou `tabHeight` n’est jamais plus grand que le cadre. Une ligne `size f W, H` dans la vue fait de la place pour un onglet plus large, que le cadre ait des enfants ou non :

- Un cadre qui a des enfants est aussi large qu’ils l’exigent, ou que le dit son `size` si c’est davantage.
- Il garde au-dessus d’eux la place habituelle, quelle que soit la hauteur de son onglet.

## Lignes de vie

Une `lifeline` dessine son libellé dans une tête haute de `size` (40 par défaut), et une ligne en tirets qui descend en son milieu.

| Clé                    | Rôle                        |
| ---------------------- | --------------------------- |
| `participant umlActor` | Fait de la tête un bonhomme |
| `lifelineDashed false` | Rend la ligne continue      |

## Bandes (swimlanes)

| Clé                | Ce qu’elle règle pour un `swimlane`                                                                           |
| ------------------ | ------------------------------------------------------------------------------------------------------------- |
| `size`             | La hauteur de son en-tête, 26 sans indication                                                                 |
| `fill`             | La couleur de l’en-tête                                                                                       |
| `bodyFill`         | La couleur du corps. Sans elle, le corps prend aussi le `fill`, et `bodyFill none` le laisse sans remplissage |
| `horizontal false` | Met l’en-tête le long du côté gauche, large de `size`, avec le nom tourné à la verticale en son milieu        |

`size` et `bodyFill` sont les startSize et swimlaneFillColor de draw.io. Une importation écrit `bodyFill none` pour l’absence de remplissage, valeur par défaut de swimlaneFillColor. Le corps d’un cadre, au contraire, n’est pas rempli sans `bodyFill`.

Avec un `size`, le nom se place dans l’en-tête là où le mettent `verticalAlign` et les clés d’espacement. Une disposition automatique garde la place habituelle au-dessus des enfants d’un conteneur ; un en-tête plus haut convient donc à une vue `layout fixed`, où les enfants sont épinglés.

Un type UML dessiné comme un conteneur accepte aussi `bodyFill` (voir [Les types UML qui en contiennent d’autres](library-drawings.md#les-types-uml-qui-en-contiennent-dautres)). De même un élément qui a des lignes de compartiment et des enfants (voir [Compartiments](compartments-and-ends.md)).

## Branchements

`gatewayMarker false` dessine un branchement `bpmn:exclusive` sans son X, comme le fait `isMarkerVisible="false"` dans BPMN.

## Le texte du type

`kindText false` retire le texte du type à côté du nom d’un élément :

| Le texte du type                                    | Par exemple                                                                                  |
| --------------------------------------------------- | -------------------------------------------------------------------------------------------- |
| Le type C4                                          | `[Container: Java]` devient `[Java]`                                                         |
| Le libellé d’un type de bibliothèque qui le dessine | `[Cloud SQL]` (voir [`kindLabel`](../libraries/kind-text.md#le-libellé-du-type-sous-le-nom)) |
| Le stéréotype d’un type                             | Le «dataType» d’un type de données UML, `[Software System]` à côté du nom d’une frontière    |

Les classificateurs propres à l’élément restent. Un élément dont le nom n’est pas écrit porte toujours le libellé de son type, et le bloc est dimensionné sans cette ligne.

| Écrit                                                 | Rôle                                                                                                           |
| ----------------------------------------------------- | -------------------------------------------------------------------------------------------------------------- |
| `style * { kindText false }`                          | Le désactive pour tout le document                                                                             |
| `kindText true` dans un bloc plus précis              | Le réactive                                                                                                    |
| `kindText` dans le corps d’un type déclaré            | Le règle pour ses éléments là où aucun bloc ne le fait, car les blocs passent par-dessus l’apparence d’un type |
| La case **Kind text** du panneau Properties, décochée | Écrit `kindText false` dans le bloc de l’élément                                                               |

Ce réglage appartient au document. La règle d’un thème provoque un avertissement et est ignorée, car elle masquerait un texte auquel la disposition a fait de la place. Il en va de même d’un bloc pour les lignes et du corps d’un type de relation : le mot-clé d’une ligne, comme «include», est ce que la ligne signifie.

Une bibliothèque dit si son type dessine son libellé avec le `kindLabel` du manifeste.

## Les ornements

`anchor X, Y` fait d’un élément d’un conteneur (et non d’un `group`) un ornement de celui-ci, comme la géométrie relative de draw.io.

Dans une vue `layout fixed`, l’ornement se place à cette fraction du bloc de son parent, décalé de `anchorOffset DX, DY` pixels : `1, 0` est le coin supérieur droit. Il y reste quand le parent est déplacé ou redimensionné.

- Sa taille vient de `size`. Un `pin … at` ne le déplace pas.
- Le faire glisser change son `anchorOffset`.
- Un ornement est une feuille : il n’agit pas sur la taille de son parent et n’entoure pas d’enfants à lui.

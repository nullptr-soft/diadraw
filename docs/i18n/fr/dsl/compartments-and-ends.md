# Compartiments

Les compartiments d’un élément contiennent des lignes de texte dans son bloc, comme une classe énumère ses attributs et ses méthodes. Une ligne s’écrit après la déclaration : le nom du compartiment, puis le texte.

```
import "uml"

model {
  order = uml:class "Order" classifier "entity"
    attribute "id: UUID"
    attribute "total: Money"
    method "place()"
    method "cancel()"
  first = uml:object "first: Order"
    slot "id = 42"
  paid = uml:state "Paid"
    behavior "entry / notify()"
}
```

Les lignes des compartiments d’un élément, ce qu’une ligne dit de ses extrémités et ce à quoi un élément est attaché sont des clauses du langage : l’éditeur les vérifie donc, les complète et renomme ce qu’elles nomment :

| Clause                 | Ce qu’elle dit                                                                                                                   |
| ---------------------- | -------------------------------------------------------------------------------------------------------------------------------- |
| `<compartment> "…"`    | sur un élément : une ligne du compartiment que nomme ce mot ; répétable                                                          |
| `source …`, `target …` | sur une ligne : [cette extrémité](relationship-ends.md), son rôle et ses faits                                                   |
| `on <element>`         | sur un élément : [l’élément ou la ligne auxquels il est attaché](attached-elements.md), comme la tâche d’un événement de bordure |
| `in <group> …`         | sur les deux : [les groupes auxquels il appartient](belonging-to-groups.md), sans être dessiné à l’intérieur                     |

## Les compartiments d’un type

Un type déclare dans l’ordre les compartiments que dessinent ses éléments, et le mot qui ajoute une ligne à chacun est le nom du compartiment. Les types de la bibliothèque `uml` déclarent ceux-ci :

| Type              | Compartiments, dans l’ordre du dessin                                                                          |
| ----------------- | -------------------------------------------------------------------------------------------------------------- |
| `uml:class`       | `parameter` (paramètres de modèle, dans un bloc en tirets dans le coin supérieur droit), `attribute`, `method` |
| `uml:object`      | `slot`                                                                                                         |
| `uml:interface`   | `attribute`, `method`                                                                                          |
| `uml:datatype`    | `attribute`, `method`                                                                                          |
| `uml:enumeration` | `literal`, `attribute`, `method`                                                                               |
| `uml:signal`      | `attribute`                                                                                                    |
| `uml:stereotype`  | `attribute`                                                                                                    |
| `uml:state`       | `behavior` (transitions entry, do, exit et internes)                                                           |
| `uml:usecase`     | `extension`, avec l’en-tête « extension points »                                                               |
| `uml:component`   | `provided`, avec l’en-tête « provided interfaces », et `required`, avec l’en-tête « required interfaces »      |

### Les interfaces d’un composant

Un composant énumère par leur nom les interfaces qu’il fournit et celles qu’il requiert :

```
import "uml"

model {
  shop = uml:component "Shop"
    provided "IOrders"
    provided "ICart"
    required "IPayment"
}
```

Ces noms sont du texte, la façon rapide d’esquisser un composant. Pour montrer qui est relié à qui, écrivez les interfaces comme des éléments et reliez-les par des lignes [`uml:provides` et `uml:requires`](provided-and-required-interfaces.md). Elles sont dessinées comme des boules et des réceptacles, ou comme ces listes dans une vue avec [`notation uml:interfacelists`](provided-and-required-interfaces.md#les-interfaces-sous-forme-de-listes).

Un nom dans une liste est l’interface de ce nom ; un composant qui a à la fois le nom et la ligne [la montre donc une seule fois](provided-and-required-interfaces.md#un-nom-qui-est-aussi-écrit).

### Les compartiments de vos propres types

Le type d’un document déclare les siens avec `compartment name`, après ceux du type sur lequel il est construit (voir [vos propres types](your-own-kinds.md)) :

```
kind requirement = process {
  compartment risk
  compartment verify
}

model {
  login = requirement "Log in" risk "high" verify "by test"
}
```

Le type d’une bibliothèque les déclare avec `compartments` dans son manifeste (voir [Le nom, le libellé et les compartiments d’un type](../libraries/kind-text.md#compartiments)).

### Le titre et les options d’un compartiment

Un type peut dire comment chacun de ses compartiments est dessiné, avec un titre et un bloc d’options :

```
kind requirement = process {
  compartment risk "risks"
  compartment verify "verified by"
}

kind record = process {
  compartment field { keepEmpty true }
}

kind template = process {
  compartment input { placement corner }
  compartment step
}
```

| Écrit                   | Ce que cela dessine                                                                                                                                                     |
| ----------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `"risks"`, après le nom | Un en-tête au-dessus des lignes, petit, en italique et centré, tel qu’il est écrit                                                                                      |
| `{ keepEmpty true }`    | Le compartiment même quand l’élément n’y a aucune ligne, si bien que l’élément est toujours un bloc, sauf [avec des enfants dans la vue](#avec-des-enfants-dans-la-vue) |
| `{ placement corner }`  | Les lignes dans un bloc en tirets dans le coin supérieur droit, comme les paramètres de modèle d’une classe                                                             |

Un type peut nommer un compartiment du type sur lequel il est construit, pour le modifier. Le compartiment garde sa place, et ce que le type ne dit pas reste comme avant. `""` enlève un titre, et `keepEmpty false` masque le compartiment quand il est vide :

```
import "uml"

kind entity = uml:class {
  compartment attribute "columns" { keepEmpty false }
  compartment method "triggers"
}
```

Un seul compartiment d’un type au plus se place dans le coin, en comptant ceux des types sur lesquels il est construit. Un compartiment qui est dans le coin dans la base y reste.

Ces écritures donnent un avertissement ou une erreur là où le type est déclaré :

| Écrit                                                      | Ce qui se passe                                     |
| ---------------------------------------------------------- | --------------------------------------------------- |
| Un second compartiment dans le coin                        | Une erreur                                          |
| Un titre ou `keepEmpty true` dans le coin, écrit ou hérité | Un avertissement : le coin ne montre que les lignes |
| `title "risks"`                                            | Une erreur qui montre où se place le titre          |
| `keepEmpty` ou `placement` hors du bloc                    | Une erreur qui montre le bloc                       |
| Un compartiment écrit deux fois dans un même type          | Un avertissement, et le dernier l’emporte           |
| Un compartiment de la base nommé de nouveau sans option    | Un avertissement                                    |

## Écrire les lignes

- Les lignes d’un compartiment sont du texte libre, que DiaDraw dessine sans le lire.
- Une autre relation ne peut pas pointer vers une ligne de compartiment : une partie ou un état imbriqué auxquels d’autres choses se relient est un élément enfant.
- Les clauses peuvent s’écrire sur leurs propres lignes, en retrait sous l’en-tête de la déclaration, comme dans le premier exemple.
- Les lignes de chaque compartiment gardent l’ordre dans lequel elles sont écrites, et l’ordre des compartiments sur le dessin est celui du type.

## Comment l’élément est dessiné

Un élément est dessiné comme un bloc à compartiments quand il a une ligne dans l’un d’eux, ou quand son type en dessine un même vide :

| Type                                                        | Montre toujours              |
| ----------------------------------------------------------- | ---------------------------- |
| `uml:class`, `uml:datatype`, `uml:signal`, `uml:stereotype` | son compartiment d’attributs |
| `uml:enumeration`                                           | ses littéraux                |
| `uml:object`                                                | ses slots                    |

- Le type d’un document en dessine un même vide avec [`keepEmpty true`](#le-titre-et-les-options-dun-compartiment).
- La [notation](provided-and-required-interfaces.md#les-interfaces-sous-forme-de-listes) d’une vue peut aussi ajouter des lignes.
- Un `uml:state` garde ses coins arrondis.
- Une `uml:interface` avec des opérations est un bloc, et sans elles une sucette.

### Avec des enfants dans la vue

Quand la vue contient aussi des enfants, un élément qui a une ligne dans un compartiment est un cadre avec sa propre apparence : son nom, ses compartiments, puis ses enfants en dessous. Une classe montre ses membres au-dessus de ses classes imbriquées, et un état son comportement au-dessus de ses sous-états.

- Le cadre est aussi large que sa ligne la plus longue et prend `bodyFill` derrière ses enfants.
- Comme sur un bloc à compartiments, ses classificateurs sont au-dessus de son nom (`«Go»`).
- Il ne montre ni type (`[Container]`) ni icône de son type, sauf celle d’un `uml:component`.
- Un enfant épinglé par-dessus les compartiments les couvre. Son `pin` se compte à partir du coin du cadre.
- Un type UML qui a son propre dessin de conteneur (un paquetage, un nœud, un état) le garde, avec ses autres compartiments sous son nom.
- Un compartiment placé dans le coin y reste, au-dessus du nom. Celui d’un paquetage est dans le coin de son corps, sous l’onglet.
- Une forme sans coin droit, comme l’ellipse d’une `uml:collaboration`, a ce compartiment sous le nom.

Un élément qui a des enfants mais aucune ligne à lui est dessiné comme une frontière, sans ses compartiments vides.

Dès qu’il a des enfants, un élément ne montre pas ses compartiments quand il est dessiné :

- comme un `frame`, un `swimlane`, un `lifeline`, un `looplimit` ou un `table` ;
- comme un `octagon` ou un `folder` que lui donne un type autre qu’un type UML ;
- avec sa propre apparence dans le thème `drawio`.

## Erreurs

| Écrit                                                           | Ce qui se passe                                                                                                                                                          |
| --------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Un mot pour lequel le type de l’élément n’a pas de compartiment | Une erreur qui dit quels compartiments a le type, ou quelle clause était voulue (`tech "Go"` sur un conteneur : vouliez-vous dire classifier ?). La ligne est abandonnée |
| Une ligne de compartiment sur un type inconnu                   | Les lignes sont conservées, après l’avertissement sur le type inconnu                                                                                                    |
| Le mot d’un compartiment sur une ligne entre éléments           | Une erreur : une ligne n’a pas de compartiments                                                                                                                          |
| `compartment` avec un nom du tableau ci-dessous                 | Une erreur                                                                                                                                                               |

Le titre et les options d’un compartiment ont [leurs propres avertissements et erreurs](#le-titre-et-les-options-dun-compartiment).

Le moteur connaît les types intégrés, les types que déclare un document et les types des bibliothèques intégrées. Une bibliothèque sur le disque est vérifiée par les applications et par `diadraw check`, qui signalent aussi les lignes de ses types comme des erreurs.

### Les noms qu’un compartiment ne peut pas avoir

Chacun de ces mots se lit pour lui-même sur sa propre ligne ; aucun ne peut donc nommer un compartiment :

| Sorte de mot                        | Les mots                                                                                                                                                                       |
| ----------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Une autre clause                    | `classifier`, `shape`, `tag`, `description`, `style`, `prop`, `multiplicity`, `on`, `in`, `source`, `target`                                                                   |
| Un fait d’extrémité                 | `navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`                                                                                                                |
| Un mot qui commence une instruction | `group`, `use`, `import`, `model`, `view`, `theme`, `kind`                                                                                                                     |
| Le mot propre au bloc de type       | `compartment`                                                                                                                                                                  |
| Une clé de style d’élément          | `fill`, …, les clés qu’énumère [Clés de style des éléments](element-style-keys.md), et `abstract`, `interface`, `aspect`, `horizontal`, `whiteSpace`, `iconBackground`, `side` |

## Ce qu’écrivent les importations et les exportations

| Importation ou exportation | Ce qu’elle écrit                                                                                                                                                                              |
| -------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Importation PlantUML       | Les membres d’une classe comme lignes `attribute` et `method`, ceux d’un objet comme `slot`, les valeurs d’une énumération comme `literal`                                                    |
| Importation PlantUML       | Les multiplicités comme [extrémités](relationship-ends.md), et les stéréotypes comme classificateurs                                                                                          |
| Importation draw.io        | De même pour les lignes de texte d’un bloc de classe. Un bloc de classe est la liste empilée de draw.io avec un membre UML, un séparateur ou un en-tête «keyword»                             |
| Exportation draw.io        | Les lignes de nouveau sous forme de lignes de texte                                                                                                                                           |
| Exportation draw.io        | Les noms `provided` et `required` d’un composant comme un bloc de classe d’en-tête «component», chaque liste sous une ligne qui porte son en-tête. L’importation les relit depuis un tel bloc |

Les membres d’un type qui n’a pas de compartiments pour eux sont abandonnés, avec un message. C’est le cas de `class Dev <<device>> { … }`, ou d’un type dont les seuls compartiments ont un en-tête, comme celui d’un cas d’utilisation.

L’exportation draw.io a des limites :

- Un composant qui contient d’autres éléments est exporté sans ses listes d’interfaces, avec un message.
- Un composant importé d’une autre forme draw.io devient lui aussi un bloc de classe dès qu’il énumère des interfaces. L’exportation ne garde alors que les couleurs de son `drawio.style`.
- Le bloc de classe de draw.io a deux sections ; l’exportation laisse donc de côté les autres compartiments d’un type : le `parameter` d’une classe, l’`attribute` d’une énumération, le `behavior` d’un état.

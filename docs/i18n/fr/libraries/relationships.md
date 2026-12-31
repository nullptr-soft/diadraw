# Les types de relations dans le manifeste

Une bibliothèque ajoute des types de lignes sous `relationships`. Un document en écrit un dans une flèche, avec l’alias de la bibliothèque ([Types de relations](../dsl/relationship-kinds.md)) :

```json
"relationships": {
  "calls": {
    "label": "Calls",
    "description": "A request that waits for its answer",
    "style": { "endArrow": "block" },
    "facts": { "cached": { "type": "bool", "default": false } },
    "factStyles": { "cached": { "dashed": "1" } }
  }
}
```

```
import "team-shapes@^0.1" as team

model {
  web = system "Web"
  api = system "API"
  web -[team:calls]-> api "orders" cached true
}
```

La ligne a une pointe triangulaire pleine, et elle est en tirets parce qu’elle indique `cached`.

## Les clés d’un type de relation

| Clés                              | Ce qu’elles disent, et où elles sont expliquées                                                                                                                     |
| --------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `label`, `description`            | Son nom là où les types de lignes sont énumérés, et une phrase à son sujet. Sans `label`, l’identifiant écrit comme un titre, avec des majuscules au début des mots |
| `style`                           | Comment la ligne est dessinée : [Le dessin](#le-dessin)                                                                                                             |
| `facts`, `factStyles`, `twoWay`   | Ce qu’une ligne peut indiquer, et ce que dessine un fait : [Faits](#faits)                                                                                          |
| `ends`                            | Ce que le type dit de ses deux extrémités : [Extrémités prédéfinies](#extrémités-prédéfinies)                                                                       |
| `endArrows`, `sourceArrows`       | Ce qu’une multiplicité dessine à une extrémité : [Pointes de flèche pour les multiplicités](#pointes-de-flèche-pour-les-multiplicités)                              |
| `row`                             | Le compartiment qui peut nommer la cible de la ligne : [Une ligne qui est aussi une ligne de texte](#une-ligne-qui-est-aussi-une-ligne-de-texte)                    |
| `connects`                        | Les types d’éléments qu’il relie : [Lignes dessinées sur le canevas](#lignes-dessinées-sur-le-canevas)                                                              |
| `targetFacts`, `participationEnd` | Ce qu’une notation dessine d’après la ligne : [Ce que lit une notation](#ce-que-lit-une-notation)                                                                   |

`lib build` ne signale pas, dans un type de relation, une clé qu’il ne connaît pas, comme un `styel` mal orthographié. Il avertit d’une telle clé dans `style`, dans `facts`, dans `connects`, dans une extrémité et dans une pointe d’extrémité.

## Le dessin

`style` contient des [clés de style pour les lignes](../dsl/line-style-keys.md), chacune avec une chaîne pour valeur : `"style": { "dashed": "1", "endArrow": "none" }`. Un bloc de style pour le type passe avant : `style relationship team:calls { … }`.

| Dans `style`                        | Ce que dit `lib build`                                           |
| ----------------------------------- | ---------------------------------------------------------------- |
| Une clé qu’une ligne n’a pas        | Un avertissement                                                 |
| `labelAt`, `align`, `verticalAlign` | Un avertissement : c’est le document qui décide où va un libellé |
| Une valeur qui n’est pas une chaîne | Une erreur                                                       |

## Faits

`facts` déclare ce qu’une ligne du type peut indiquer, comme les `facts` d’un type d’élément le font pour ses éléments ([Les faits dans le manifeste](facts.md)). Les deux autres clés vont avec eux :

| Clé          | Ce qu’elle dit                                                                                 |
| ------------ | ---------------------------------------------------------------------------------------------- |
| `factStyles` | Les clés de style qu’un fait ajoute à la ligne quand elle l’indique et qu’il n’est pas `false` |
| `twoWay`     | La clause de fait qui dit que la ligne pointe vers ses deux extrémités                         |

`twoWay` est pour un type dont la direction est un fait. Le type `association` de la bibliothèque bpmn l’a :

```json
"association": {
  "twoWay": "towards both",
  "facts": { "towards": { "values": ["none", "target", "both"], "default": "none" } }
}
```

Un document écrit alors `-[bpmn:association]-> … towards both`, et `<-[bpmn:association]->` est un avertissement qui montre cette écriture. `lib build` vérifie que `twoWay` nomme un fait du type avec une liste `values`, et une de ces valeurs.

## Extrémités prédéfinies

`ends` dit ce que le type indique de ses extrémités `source` et `target`. Le type `composes` de la bibliothèque uml est une association dont la source est le tout :

```json
"composes": { "ends": { "source": { "aggregation": "composite" } } }
```

| Clé d’une extrémité | Contenu                                               |
| ------------------- | ----------------------------------------------------- |
| `role`              | Le rôle de l’élément à cette extrémité                |
| `multiplicity`      | Combien il y en a à cette extrémité                   |
| `navigable`         | Si l’autre extrémité atteint celle-ci                 |
| `aggregation`       | `shared` ou `composite`                               |
| `owned`             | Si l’élément de l’autre extrémité possède celle-ci    |
| `qualifiers`        | Les clés qui désignent l’élément de l’autre extrémité |

Les `source …` et `target …` propres à une ligne passent avant ce que prédéfinit son type. [Les extrémités d’une relation](../dsl/relationship-ends.md) dit ce que signifie chaque fait et comment il est dessiné.

## Pointes de flèche pour les multiplicités

`endArrows` dit ce qu’une multiplicité dessine à l’une ou l’autre extrémité, à la place de son texte. Le type `relates` de la bibliothèque er dessine ainsi des pattes de corbeau :

```json
"endArrows": {
  "1": { "arrow": "ERmandOne" },
  "0..*": { "arrow": "ERzeroToMany" }
}
```

Chaque entrée est une multiplicité et un objet avec ces clés :

| Clé     | Ce qu’elle dit                                                                                                      |
| ------- | ------------------------------------------------------------------------------------------------------------------- |
| `arrow` | La [pointe de flèche](../dsl/line-style-keys.md#les-extrémités) à dessiner à une extrémité qui a cette multiplicité |
| `fill`  | `false` dessine une pointe vide                                                                                     |
| `text`  | Ce qui est écrit à la place de la multiplicité. `""` n’écrit rien                                                   |

- Une entrée avec un `arrow` et sans `text` n’écrit rien : la pointe le dit déjà.
- Une multiplicité sans entrée est écrite en texte.
- Une extrémité qui a un losange ou une pointe à elle les garde, et sa multiplicité est écrite en texte.
- `sourceArrows` contient la même chose pour l’extrémité source, où il passe avant `endArrows`.

Le panneau Properties propose, dans les champs des extrémités d’une ligne, les multiplicités qui dessinent une pointe.

## Une ligne qui est aussi une ligne de texte

`row` nomme un compartiment de la source de la ligne qui peut, lui aussi, nommer la cible. Le type `provides` de la bibliothèque uml a `"row": "provided"` : un composant peut énumérer une interface par son nom et avoir une ligne vers elle.

| Avec un `row`                                                                     | Ce qui se passe                                                      |
| --------------------------------------------------------------------------------- | -------------------------------------------------------------------- |
| Une vue dessine la ligne, et la source énumère le nom de la cible                 | La ligne de texte est omise, et le nom ne s’affiche donc qu’une fois |
| La source énumère le nom d’un élément auquel ne mène aucune ligne de ce genre     | Un avertissement qui montre la ligne à écrire                        |
| Une notation dessine le type de la cible sous forme de lignes de texte (`listed`) | La ligne est dessinée comme une ligne de texte de sa source          |

L’avertissement concerne un nom qu’écrit un élément d’un type de cette bibliothèque, et que porte un élément d’un type `listed`. `lib build` vérifie qu’un type de la bibliothèque déclare le compartiment. [Interfaces fournies et requises](../dsl/provided-and-required-interfaces.md) montre `row` à l’œuvre, et [Ce que seule une notation dessine](notation-drawings.md#les-interfaces-sous-forme-de-listes) explique `listed`.

## Lignes dessinées sur le canevas

`connects` dit quelle ligne reçoit une paire d’éléments quand on la dessine sur le canevas :

```json
"connects": [{ "source": ["entity", "associative"], "target": ["relationship"] }]
```

- Chaque paire a une `source`, un `target` ou les deux, et chaque côté énumère des types. Un côté omis accepte n’importe quel élément.
- Un nom est un type de cette bibliothèque quand elle en a un de ce nom. Sinon, c’est un type intégré, comme `port`.
- La première paire qui accepte les deux extrémités l’emporte, dans l’ordre des bibliothèques et dans celui de chaque manifeste.
- Une paire qui n’accepte les extrémités que dans l’autre sens retourne la ligne.

Une ligne entre des éléments qu’aucune paire n’accepte est une ligne simple.

## Ce que lit une notation

Deux clés ne disent rien dans le dessin propre de la bibliothèque. C’est une notation de la bibliothèque qui dessine d’après elles ([Ce que seule une notation dessine](notation-drawings.md)) :

| Clé                | Ce qu’elle dit                                                                              |
| ------------------ | ------------------------------------------------------------------------------------------- |
| `targetFacts`      | Un fait que la ligne donne à sa cible quand elle en indique un autre                        |
| `participationEnd` | `source` ou `target` : l’extrémité qui compte les relations auxquelles participe une entité |

Avec le `"targetFacts": { "identifying": "weak" }` de la bibliothèque er, la cible d’une ligne identifiante est dessinée comme `weak`. Les `factStyles` d’une notation disent comment. `lib build` traite un tel fait comme un fait de tous les types.

Le type `participates` de la bibliothèque er a `"participationEnd": "target"`. Une notation avec `participation` dessine à cette extrémité la participation à la manière de Chen. L’exportation draw.io lit aussi cette clé, pour une ligne conservée d’une importation draw.io ([Les diagrammes ER et draw.io](er-drawio.md#les-multiplicités)).

L’entrée d’une notation pour un type de relation peut régler `style`, `endArrows`, `sourceArrows` et `factStyles`. `participation`, `node` et `nest` n’appartiennent qu’à une notation, et `lib build` les signale sur un type de relation.

## Lignes simples

`plainRelationship` déclare les faits d’une ligne simple, `->` ou `<->`, dont la source est un élément d’un type de cette bibliothèque :

```json
"plainRelationship": {
  "facts": { "condition": { "type": "text" } }
}
```

Un flux de séquence BPMN est une telle ligne : `a -> b condition "paid"`.

# Conteneurs et imbrication

Un **conteneur** n’est pas un type d’élément : c’est tout élément à l’intérieur duquel d’autres éléments sont déclarés. Écrivez un corps entre accolades après un élément, et les éléments qu’il contient sont ses **enfants** ; l’élément est leur **parent**.

```
model {
  shop = system "Shop" {
    web = container "Web app"
    api = container "API" {
      orders = component "Orders"
    }
  }
  pay = queue "Payments" {        // a queue can hold elements too
    retry = process "Retry"
  }
  alice = person "Alice" {
    phone = component "Phone"     // error: "alice" (person) can't contain other elements
  }
  shop.api.orders -> pay "publishes"
}
```

## Ce qui peut être un conteneur

Un élément peut être un conteneur quand son type peut en contenir d’autres, quelle que soit sa forme : `shop`, `shop.api` et `pay` ci-dessus sont des conteneurs.

| Le type                                                                                                                                                                                                                                                                   | Peut-il contenir des éléments ?                                                   |
| ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------- |
| `person`, `decision`, `start`, `end` ou `port`                                                                                                                                                                                                                            | Non                                                                               |
| Un type de bibliothèque dont le manifeste dit `canContain: false` : un acteur ou une action UML, une tâche ou un événement BPMN, la plupart des symboles d’organigramme ([la liste complète](../libraries/kind-contents.md#dans-les-bibliothèques-fournies-avec-diadraw)) | Non                                                                               |
| Un type construit sur l’un de ceux-ci                                                                                                                                                                                                                                     | Non, sauf si sa bibliothèque dit qu’il le peut. Un type de port ne le peut jamais |
| Tout autre type                                                                                                                                                                                                                                                           | Oui                                                                               |

Un élément autre qu’un port, déclaré à l’intérieur d’un élément qui ne peut pas en contenir, est une erreur et il est laissé de côté. Une ligne ou un scénario écrits à cet endroit ne sont pas des éléments et y restent. Voir [Ce qui peut contenir d’autres éléments](what-can-contain-other-elements.md).

### Pas le type `container` de C4

Le type `container` de C4 (`web = container "Web app"`) est autre chose : un bloc arrondi portant la mention `[Container]`, sans rapport avec le fait de contenir des éléments. Un `container` sans enfant est un bloc ordinaire, et un `system` qui a des enfants est un conteneur.

### Parents et identifiants

On imbrique aussi profondément que nécessaire, et un élément a exactement un parent, ou aucun au niveau supérieur du bloc `model`. Son identifiant est le chemin des noms depuis le haut, séparés par des points : `shop.api.orders`.

Dans `shop`, `api` désigne `shop.api` et `api.orders` désigne `shop.api.orders`. [Les références](references-and-diagnostics.md#désigner-un-élément) dit comment un nom se résout.

Un enfant se déclare dans le corps de son parent. Pour faire d’un élément l’enfant d’un autre, déplacez sa déclaration dans ce corps et remplacez ce qui le désigne par son nouvel identifiant, comme [le canevas](#sur-le-canevas) le fait pour vous.

### Les types qui limitent leur contenu

Un type de bibliothèque peut limiter ce qu’il contient ([`owns`](../libraries/kind-contents.md#ce-que-possède-un-type)). Un `bpmn:lane` ne contient que des couloirs, et un nœud de flux déclaré dedans est une erreur qui montre le `in` à écrire.

## Comment un conteneur est dessiné

Là où une vue dessine ses enfants, un élément est dessiné comme une frontière autour d’eux, quelle que soit la forme qu’il a sans enfant. Son nom et son type ou son classificateur se placent dans le coin supérieur gauche : `Shop [Software System]`.

Certaines formes et certains types gardent leur propre dessin autour de leurs enfants :

- un `frame`, un `lifeline` ou un `looplimit` ;
- un `octagon` ou un `folder` que lui donne un type (`cmmn:stage`) ;
- un type UML ;
- un élément qui a des lignes de compartiment, qu’il montre au-dessus de ses enfants ([Compartiments](compartments-and-ends.md)) ;
- un élément qui a sa propre apparence dans le thème `drawio` ;
- un `table` dont tous les enfants sont des `row` : il les dessine comme des rangées sous son nom. Les enfants d’une rangée sont eux-mêmes des rangées, en retrait sous elle.

Un ensemble de catégories ou un arc exclusif contient des lignes, pas des éléments. Les `er:category` et `er:arc` de la bibliothèque er ne peuvent pas contenir d’autres éléments. Le type propre à un document dessiné comme l’un d’eux, avec des éléments à l’intérieur, est dessiné comme leur conteneur, avec un avertissement ([Ensembles de catégories et arcs exclusifs](category-sets-and-exclusive-arcs.md)).

[Frontières](boundaries.md) donne la règle complète.

### Apparence et taille

Un bloc de style pour un conteneur change l’apparence de sa frontière (`fill`, `stroke`, `strokeWidth`, `dashed`, `rounded`, `fontColor`) ; voir [Styles et thèmes](styles-and-themes.md#le-cadre-dun-conteneur).

Sa taille vient de ses enfants : la disposition les entoure de la frontière. Le `size` d’une vue est la plus petite qu’il occupe. Épinglé dans une vue `fixed`, il prend exactement la taille qu’on lui donne ([Redimensionnement](../guide/resize-and-rotate.md)).

## Dans une vue

| La vue                                     | Dessine                                                                                                                                                         |
| ------------------------------------------ | --------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| N’a pas de portée                          | Chaque élément dans la frontière de son parent                                                                                                                  |
| Est une `view … of shop`                   | Les enfants de `shop`, chacun comme un bloc, mais pas `shop` lui-même. Les lignes vers ce qu’ils contiennent sont dessinées jusqu’à eux                         |
| Est une `view … of shop` avec `include **` | Ces enfants, `shop` comme contour autour d’eux, et les éléments extérieurs reliés par une ligne à celui-ci ou à ce qu’il contient, dans un sens ou dans l’autre |

Voir [Vues et sélecteurs](views-and-scenarios.md#vues-et-sélecteurs).

### Un enfant que la vue laisse de côté

Quand une vue laisse un enfant de côté, une ligne vers lui est dessinée jusqu’à l’ancêtre le plus proche que dessine la vue : `shop.api.orders -> pay` ci-dessus part de `shop` dans une vue qui dessine `shop` mais pas ce qu’il contient. C’est ainsi qu’une vue montre moins de détails.

### Exclure un conteneur

| Écrit                                    | Laisse de côté                                                      |
| ---------------------------------------- | ------------------------------------------------------------------- |
| `exclude shop`                           | `shop` et tout ce qu’il contient                                    |
| `exclude shop` dans une `view … of shop` | Seulement son contour                                               |
| `exclude` et le nom d’un groupe          | Le groupe. Ses membres (`in`) ne sont pas à l’intérieur, et restent |

Voir [Ce que supprime `exclude`](views-and-scenarios.md#ce-que-supprime-exclude).

### Disposition

Les dispositions automatiques disposent d’abord l’intérieur de chaque conteneur, puis placent le conteneur comme un seul bloc parmi ses voisins. Dans une vue `layered`, `layout of shop direction right` donne aux enfants d’un conteneur leur propre sens de flux. Voir [Dispositions](../guide/layouts.md#conteneurs).

### Types fermés

Les enfants d’un type fermé en sont la définition : le processus prédéfini de la bibliothèque flowchart en est un. Une vue de tout dessine l’élément fermé, et une `view … of` cet élément dessine ses enfants. Une vue qui nomme l’un d’eux le montre.

## Parent, enfant et appartenance

Un élément est lié de trois façons aux éléments qui l’entourent. Seule la première forme un conteneur.

|                                    | Parent et enfant                                       | Membre d’un groupe (`in`)                                                                                                      | Dans un bloc `group "…" { … }`                  |
| ---------------------------------- | ------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------ | ----------------------------------------------- |
| S’écrit                            | l’enfant déclaré dans le corps du parent               | `in` et le nom du groupe sur la ligne du membre                                                                                | la déclaration écrite à l’intérieur du bloc     |
| Combien                            | un seul parent au plus                                 | autant de groupes que nécessaire                                                                                               | le bloc le plus proche (les blocs s’imbriquent) |
| L’autre côté est                   | un élément dont le type peut en contenir d’autres      | pour un élément, un élément dont le type peut en contenir d’autres ; pour une ligne, tout élément sauf un port                 | un bloc avec un libellé, pas un élément         |
| L’identifiant                      | le chemin du parent et le nom de l’enfant (`shop.web`) | inchangé (`bill` reste `bill`)                                                                                                 | inchangé                                        |
| Une ligne                          | n’est jamais un enfant                                 | peut être membre (`bill -> pack in cancellable`)                                                                               | n’est jamais dedans                             |
| Dans une vue qui le laisse de côté | ses lignes sont dessinées jusqu’à son parent           | ses lignes sont dessinées jusqu’à son parent, pas jusqu’au groupe                                                              | la même chose                                   |
| Dessiné comme                      | une frontière autour des enfants                       | selon la forme du groupe : un couloir, un cadre autour de ses membres, ou les marques d’un ensemble ou d’un arc sur ses lignes | un cadre autour de ce qu’il contient            |

### Parent et enfant : une possession

L’enfant fait partie de son parent :

- son identifiant commence par celui du parent ;
- une vue du parent le dessine ;
- déplacer la déclaration du parent l’emporte aussi ;
- supprimer le parent le supprime.

C’est la hiérarchie du modèle : un système et ses conteneurs, un pool et ses tâches.

### L’appartenance traverse la hiérarchie

Un élément reste là où il est déclaré et nomme les groupes auxquels il appartient : `bill = process "Bill" in finance europe` est dans deux couloirs (swimlane) et reste l’enfant de l’élément où il est déclaré.

Le groupe d’un élément est un élément dont le type peut en contenir d’autres ; celui d’une ligne, tout élément sauf un port.

Un groupe est un élément ordinaire : il a donc des lignes, et des enfants quand son type le permet. Mais il ne peut être ni son propre membre, ni le contenir, ni être contenu par lui.

Supprimer le groupe le retire de ses membres, et le renommer réécrit leur `in`. Voir [L’appartenance à des groupes](belonging-to-groups.md).

### Un bloc `group "…" { … }`

Le bloc rassemble sous un libellé les déclarations écrites dedans, comme un cadre autour d’elles. Ce n’est pas un élément : il n’a pas d’identifiant, aucune ligne ne peut s’y terminer, et deux blocs de même libellé sont deux cadres. Les éléments qu’il contient gardent le parent qu’ils auraient sans lui.

Sur le canevas, **Group selection** en écrit un et **Ungroup** le supprime. Faire glisser une forme sur le cadre ou hors de lui déplace sa déclaration dans le bloc ou hors du bloc : voir [Grouper des formes](../guide/grouping.md).

### Un port

Un port est un enfant de l’élément sur lequel il se trouve, mais il n’y est pas contenu. Il est sur le bord de son propriétaire, et celui-ci reste un bloc plutôt qu’un conteneur.

Tout élément sauf un port peut donc avoir des ports, même s’il ne peut pas en contenir d’autres : une personne, ou une action UML avec ses broches (`uml:inputpin`, `uml:outputpin`), qui sont des ports, tout comme `uml:entrypoint` et `uml:exitpoint`. Voir [Ports](ports-and-groups.md).

## Sur le canevas

Les deux applications écrivent le même texte.

### Déplacer un élément dans un autre

| Pour                           | Faites ceci                                                                         | Pendant le glissement                                            |
| ------------------------------ | ----------------------------------------------------------------------------------- | ---------------------------------------------------------------- |
| Déplacer un bloc dans un autre | Faites-le glisser sur le bloc où il doit entrer, puis relâchez                      | Ce bloc est entouré d’un contour et le vôtre indique `into Shop` |
| Sortir un bloc                 | Faites-le glisser hors du conteneur où il est dessiné, sur une zone vide du canevas | Le vôtre indique `out of Shop`                                   |

La déclaration du bloc passe dans le nouveau corps, et chaque référence suit son nouvel identifiant. [Déplacer un bloc dans un conteneur](../guide/moving.md#déplacer-un-bloc-dans-un-conteneur) dit où il est placé, ce que deviennent ses lignes `pin`, `align` et `order`, et ce qui n’accepte rien.

Le canevas refuse de donner à un conteneur un type qui ne peut pas contenir d’autres éléments.

### Ajouter un enfant

Sélectionnez l’élément et choisissez **Diagram ▸ Open inside**. La commande montre la `view … of` de l’élément, et l’écrit la première fois ; ce que **Add shape** y crée est donc créé à l’intérieur.

La commande est grisée pour un élément qui ne peut pas en contenir d’autres, sauf s’il en existe déjà une vue.

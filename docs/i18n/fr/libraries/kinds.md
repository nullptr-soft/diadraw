# Les types dans le manifeste

Le DSL intègre douze types d’éléments : `person`, `system`, `container`, `component`, `database`, `queue`, `process`, `decision`, `start`, `end`, `group` et `port`. Une bibliothèque en ajoute d’autres sous `kinds`, et les documents les utilisent par l’alias de la bibliothèque :

```
import "team-shapes@^0.1" as team

model {
  lb = team:edge "Load balancer"
  orders = team:topic "Orders"
  lb -> orders
}
```

Un type donne à ses éléments leur apparence. Tout le reste marche comme pour n’importe quel élément : libellés, classificateurs, enfants, ports, relations et vues.

Les types d’UML, de BPMN, des diagrammes ER et des organigrammes sont eux aussi des types de bibliothèque, ceux des bibliothèques intégrées `uml`, `bpmn`, `er` et `flowchart`.

Il y a aussi la base `note`. Aucun élément n’est une `note`, mais un type dessiné comme une note, un commentaire par exemple, est construit sur elle.

## Les clés d’un type

Chaque entrée de `kinds` est l’identifiant du type et ses clés.

| Clés                                                                                     | Ce qu’elles disent, et où elles sont expliquées                                                                                                                                                 |
| ---------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `label`, `description`, `category`, `keywords`                                           | Comment **Add shape** nomme, décrit, groupe et trouve le type d’une bibliothèque intégrée : [Les types dans un document et dans les éditeurs](#les-types-dans-un-document-et-dans-les-éditeurs) |
| `kind`, `abstract`                                                                       | Le type sur lequel il est construit, et s’il sert seulement de base à d’autres : [Un type construit sur un autre](#un-type-construit-sur-un-autre)                                              |
| `shape`, `base`, `fill`, `stroke`, `fontColor`, `style`, `width`, `height`, `factStyles` | L’apparence de ses éléments : [Comment un type est dessiné](kind-looks.md)                                                                                                                      |
| `drawing`                                                                                | Une notation composée de parties, d’après les faits de l’élément : [Un dessin en parties](kind-looks.md#un-dessin-en-parties)                                                                   |
| `hideName`, `kindLabel`, `stereotype`, `compartments`                                    | Le texte que montrent ses éléments : [Le nom, le libellé et les compartiments d’un type](kind-text.md)                                                                                          |
| `canContain`, `owns`, `closed`, `on`                                                     | Ce que contiennent ses éléments, et sur quoi ils se placent : [Ce que peuvent contenir les éléments d’un type](kind-contents.md)                                                                |
| `marks`                                                                                  | Ce qu’une rangée de tableau montre pour un fait : [Tableaux, rangées, ensembles de catégories et arcs](kind-tables.md)                                                                          |
| `facts`                                                                                  | Ce que ses éléments peuvent dire d’eux-mêmes : [Les faits dans le manifeste](facts.md)                                                                                                          |

## Les faits

`facts` déclare ce qu’un élément de ce type peut indiquer, par exemple `"key": { "type": "bool", "default": false }`. Un document écrit un fait comme une clause : `key true`, `alternate "AK1"` ou `trigger timer`. Voyez [Les faits dans le manifeste](facts.md), et [Faits des types](../dsl/kind-facts.md) pour les clauses.

## Un type construit sur un autre

`kind` dit le type sur lequel celui-ci est construit : un type intégré, ou un autre type de la bibliothèque. Deux entrées de la bibliothèque `flowchart` montrent les deux : `"merge": { "kind": "process", "base": "merge" }` et `"tape": { "kind": "data", … }`.

| Ce qui atteint le type                          | Comment                                                                                                |
| ----------------------------------------------- | ------------------------------------------------------------------------------------------------------ |
| Les blocs de style, les sélecteurs et `include` | Celui qui nomme le type de base atteint aussi les éléments du type construit sur lui                   |
| Les faits                                       | Le type a aussi les faits de sa base                                                                   |
| La forme et le contour                          | Sans `shape` ni `base` à lui, il se dessine comme le type sur lequel il est construit                  |
| Les couleurs                                    | Le `fill`, le `stroke` et le `fontColor` de sa base, quand il n’en règle aucun des trois               |
| Le stéréotype                                   | Celui de sa base, quand il n’en a pas                                                                  |
| Les compartiments                               | Ceux des types de la bibliothèque sur lesquels il est construit viennent avant les siens               |
| `width` et `height`, `hideName`, `kindLabel`    | La valeur la plus proche en remontant les types sur lesquels il est construit, quand il n’en donne pas |

Ainsi, `style bpmn:event { … }` atteint tous les événements BPMN. La forme est le `shape` le plus proche en remontant les types sur lesquels le type est construit, et le contour, pour la disposition et les exportations, le contour le plus proche.

Un type que déclare un document prend la même chose à sa base : voyez [Vos propres types](../dsl/your-own-kinds.md).

Un type `abstract` sert seulement de base à d’autres. Un élément de ce type est une erreur qui énumère les types à écrire.

## Formes qui sont des types, et types renommés

Une forme dont l’entrée dans le manifeste a un `kind` est aussi un type, dessiné avec cette forme : `db = team:store "Orders"` est une base de données.

Un type de `kinds` passe avant une forme du même nom : si la bibliothèque a un type `store`, `team:store` est ce type, et le `kind` et les `facts` de la forme ne sont pas lus.

Un type ou un type de relation que la bibliothèque énumère sous `renamed` est une erreur qui montre ce qu’il faut écrire maintenant : `"bpmn:user_task" was renamed: write bpmn:usertask`. [Types renommés](manifest.md#types-renommés) énumère trois endroits où une bibliothèque que vous ajoutez ne reçoit pas l’erreur.

## Les types dans un document et dans les éditeurs

Dans le modèle, les types gardent leur alias (`team:topic`), et un document les conserve donc quand DiaDraw le réécrit.

| Où                                   | Ce qu’il fait des types d’une bibliothèque                                                             |
| ------------------------------------ | ------------------------------------------------------------------------------------------------------ |
| Le serveur de langage                | Propose les types `alias:` après `=`, et avertit pour un type que la bibliothèque n’a pas              |
| `diadraw check` et `diadraw render`  | Avertissent de la même façon                                                                           |
| **Add shape** dans l’application web | Énumère les types des bibliothèques intégrées, sous **Kinds** quand un type ne nomme pas de `category` |

**Add shape** montre le `label` et la `description` d’un type, groupe les types par `category` et trouve aussi un type par ses `keywords`. Y ajouter un type déclare un élément de ce type. Il n’énumère que les bibliothèques fournies avec DiaDraw ; une bibliothèque à vous n’y figure donc pas.

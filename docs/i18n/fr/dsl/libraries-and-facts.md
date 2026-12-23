# Propriétés, sortes des bibliothèques et faits des sortes

## Propriétés lues par DiaDraw

`prop "key" "value"` enregistre n’importe quelle clé. `drawio.id` marque un élément importé de draw.io, dont l’apparence est faite de ses blocs d’étiquette, de ses blocs de type et d’étiquette, des blocs qui le nomment et de son propre `style "…"`, et les clés qui commencent par `bpmn.` conservent des détails BPMN pour l’import et l’export BPMN. Parmi elles, tant que les détails d’un déclencheur ne sont pas des faits : `bpmn.triggers` liste ce que combine un événement `trigger multiple` (`"message,timer"`), `bpmn.definitionIds` les identifiants de ses définitions d’événement, et `bpmn.timer`, `bpmn.messageRef` et les autres ce que chacune nomme. Un flux de messages nomme le message qu’il porte avec son fait `message` quand le diagramme dessine ce message, et garde sinon `bpmn.messageRef`. `bpmn.element` dit quel type BPMN était un élément quand son genre en couvre plusieurs (`"implicitThrowEvent"` pour un `bpmn:throw`, `"dataStore"` pour un `bpmn:datastore`) ; un type que le genre ne peut pas être, ou la clé sur un genre qui ne vient pas de la bibliothèque bpmn, donne un avertissement, et c’est le type propre du genre qui est écrit. `bpmn.multiplicity` garde les bornes d’un pool `multiple true` sous la forme `"min..max"` quand elles ne sont pas 2..2 (`"0..10"`, `".."` s’il n’y en a pas), et `bpmn.attr.<name>` tout autre attribut, réécrit tel qu’il était. Sur une ligne importée d’une table Entity Relation de draw.io, `drawio.key` est le texte de sa colonne de clé quand il en dit plus que les faits de la ligne (un `FK1` numéroté ; l’export l’écrit tant qu’il dit les mêmes faits que la ligne, sinon les marques des faits de la ligne, `PK,FK`), et `drawio.keyWidth` et `drawio.nameWidth` les largeurs de ses cellules de clé et de nom ; l’export draw.io réécrit les cellules de la ligne à partir d’elles, et donne à un type ajouté depuis l’import la moitié de la ligne à côté de la clé quand la largeur de nom conservée ne lui laisse pas de place, et au moins un quart de celle-ci sinon. Elles gardent l’apparence draw.io de la ligne ; ce qu’est la ligne (`key true`, `alternate "AK1"`) s’écrit comme ses faits. Sur une forme er importée, un `drawio.style` conservé suit l’élément à l’export : son soulignement, ses tirets, sa double ellipse et son double losange disent ce que l’élément déclare. `drawio.derived "1"` marque un élément que l’import draw.io a créé pour ce que draw.io dessine comme partie d’une autre forme (l’événement de début d’un sous-processus événementiel) ; l’export draw.io l’omet, sauf si une ligne y mène.

## Types d’éléments des bibliothèques

Une bibliothèque peut ajouter des types d’éléments (champ `kinds` de son manifeste, voir [libraries.md](../libraries.md#types-déléments)). Le document les désigne par l’alias de la bibliothèque, comme ses formes :

```
use "acme-platform@^1" as acme

model {
  orders = acme:service "Orders" classifier "Go"
  events = acme:topic "Order events"
  jobs = acme:queue "Jobs" {
    worker = component "Worker"
  }
  orders -> events "publishes"
}
```

- Un élément d’un type de bibliothèque est dessiné avec la forme du type (dessin de bibliothèque ou forme de base) et ses couleurs, sauf s’il définit une `shape` ou un `style` propre. S’il a des enfants, il est représenté, comme les types C4, par un cadre dont le libellé indique ses classificateurs, ou à défaut le stéréotype du type (`Jobs [queue]`), avec le dessin du type, s’il en a un, dans le coin. Un type dessiné comme `looplimit` est dessiné comme une boucle autour d’eux, et les enfants d’un type fermé sont sa définition, dessinée seulement dans une vue de lui (voir `*` dans [Vues et sélecteurs](views-and-scenarios.md#vues-et-sélecteurs)).
- Le type est enregistré tel quel, `acme:topic`, et conservé dans le modèle et le texte produit.
- Si aucun `use` ne déclare l’alias du type, l’analyse produit un avertissement. Si la bibliothèque ne contient pas le type, `diadraw check`, `diadraw render` et l’éditeur le signalent comme une forme inconnue. L’élément prend alors la forme d’un bloc aux couleurs par défaut. Dans les deux cas, le document est quand même traduit en modèle.
- Les types de bibliothèque sont toujours qualifiés ; ils n’entrent donc en conflit ni avec les types intégrés ni entre eux.
- Une bibliothèque qui propose plusieurs notations (`notations` dans le manifeste) laisse une vue dessiner ses types autrement avec `notation alias:nom`, par exemple `notation er:chen`. La notation ne change que le dessin des types de la bibliothèque dans cette vue (forme, taille, clés de style, et si les multiplicités d’une ligne sont dessinées en pattes de corbeau ou écrites en texte), jamais le modèle ; les autres types restent tels quels. Un nom sans alias (`notation chen`) est une erreur, une notation que la bibliothèque n’a pas, un avertissement. Sans `notation`, la vue dessine les types comme la bibliothèque les dessine elle-même. La bibliothèque `er` propose `er:chen` (les attributs en ovales autour de leur entité, une association binaire en losange), `er:idef1x` (zone de clé, points avec P et Z, entités dépendantes arrondies) et `er:barker` (les sous-types dans un surtype sans attributs propres). Une telle notation dessine d’autres boîtes et lignes que le modèle ; l’export draw.io écrit ces pages dans le dessin propre de la bibliothèque. L’import draw.io écrit `notation er:chen` sur une page dessinée avec les losanges et ovales de Chen ou les cercles de spécialisation d’EER, et `notation er:barker` sur une page aux sous-types imbriqués de Barker, quand rien sur la page n’appartient à une autre notation ; un ovale de Chen garde sa place dans draw.io par un `pin`, et un cercle d’EER devient un ensemble de catégories (voir [Ensembles de catégories et arcs exclusifs](ports-and-groups.md#ensembles-de-catégories-et-arcs-exclusifs)).
- Une forme de bibliothèque qui indique quel type d’élément elle dessine (son `kind` dans le manifeste) est aussi un type : `db = team:store "Orders"` dessine la forme, comme `db = database "Orders"` avec `style db { shape team:store }`. Les formes de la bibliothèque c4 n’en indiquent aucun : ce sont des apparences (`style db { shape c4:database }`), et les éléments de C4 sont les types intégrés et ceux de la bibliothèque.
- Un type de bibliothèque que la bibliothèque a renommé est une erreur qui montre la nouvelle écriture, et un type sur lequel d’autres ne font que se construire (`bpmn:event`) une erreur qui énumère les types construits dessus.

## Faits des types

Un type de bibliothèque peut déclarer des faits : des clauses par lesquelles ses éléments (ou ses lignes) disent quelque chose d’eux-mêmes, par exemple ce qui déclenche un événement ou si un flux est le flux par défaut. Un fait s’écrit après la déclaration, comme les autres clauses, avec son nom et une seule valeur :

```
use "team-flows@^1" as flow

model {
  buyer = person
  seller = person
  paid = flow:event "Paid" trigger message
  review = flow:task "Review" loop standard
  late = flow:event "2 days" on review trigger timer interrupting false
  done = flow:end "Done"
  deal = flow:exchange "Deal" party buyer party seller initiator buyer
  review -> paid "rework" condition "missing items"
  review -> done default true
}
```

`team-flows` est l’exemple de manifeste de [libraries.md](../libraries.md#faits).

| Type du fait | S’écrit                                         | Exemple                     |
| ------------ | ----------------------------------------------- | --------------------------- |
| valeurs      | un des mots que le type énumère                 | `trigger message`           |
| `bool`       | `true` ou `false`                               | `interrupting false`        |
| `text`       | un texte entre guillemets                       | `condition "missing items"` |
| `element`    | un élément, nommé comme l’extrémité d’une ligne | `initiator buyer`           |
| `elements`   | un élément par clause ; la clause se répète     | `party buyer party seller`  |

- Le manifeste du type dit quels faits il a, et de quel type. Un élément d’un type bâti sur un type de bibliothèque (un type déclaré, ou une forme de bibliothèque qui dessine un type) a aussi les faits de ce type.
- Une ligne sans type (`->` ou `<->`) a les faits de ligne de la bibliothèque d’où vient le type de son élément source (`plainRelationship` dans le manifeste). Une ligne d’un type de bibliothèque (`-[flow:message]->`) a les faits de ce type.
- Un fait que le type ne déclare pas, une valeur qu’il n’accepte pas, un mot là où il attend un texte (ou l’inverse) et un fait à une valeur écrit deux fois sont des avertissements qui énumèrent ce que le type accepte ; l’élément est tout de même traduit, et la première valeur compte. Un élément nommé par un fait et absent du modèle est une erreur, tout comme le nom d’un fait sans valeur en fin de ligne. L’éditeur, `diadraw check` et `render` vérifient les faits d’une bibliothèque sur disque.
- Un fait non écrit a la valeur par défaut du type, si le manifeste en donne une.
- Les clauses peuvent aller sur des lignes à elles sous l’en-tête de la déclaration, plusieurs par ligne (`party buyer party seller`). Une ligne qui se lit comme une instruction en est une : `b person "B"` est une déclaration à qui il manque son `=`, tout comme `b person` quand les faits du type sont connus et qu’aucun ne ressemble à `b`. Un fait garde sa place quand on le modifie, et l’impression écrit les faits après `on` et avant les tags et `in`.
- Un fait dont la valeur est un mot ou un nom va avant un `in` de la même ligne, dont la liste de groupes prendrait sinon ses mots pour des groupes : `a = er:attribute "a" key true in g`. Un fait texte termine la liste, comme une ligne de compartiment. Écrit après, c’est une erreur qui le dit (`` `key` is a fact of er:attribute: write it before `in` ``). Sur une ligne, un fait va sur l’en-tête ou sur une ligne à lui, pas après `source` ou `target`, dont les faits vont jusqu’au bout de leur ligne (`` `identifying` is a fact of the line: write it before `source`, or on a line of its own ``). Une modification qui ajoute un fait le place avant le `in`, et la complétion ne propose aucun fait après `in`.
- Un fait texte se lit comme la ligne d’un compartiment (`alternate "AK1"`). Sur un élément, c’est le fait quand le type déclare un fait de ce nom ; sinon la ligne du compartiment quand le type a ce compartiment, le sien ou celui d’une bibliothèque que l’hôte a passée ; sinon un fait quand le type déclare des faits. Ainsi `alternat "AK1"` mal orthographié est un avertissement qui demande `did you mean alternate?` et cite aussi les compartiments du type. Un type d’une bibliothèque que l’analyseur n’a pas reçue (une liaison qui analyse sans les bibliothèques de son hôte) garde la ligne du compartiment. Une ligne n’a pas de compartiments : c’y est donc un fait, sauf si le mot est celui d’un compartiment et pas un fait de la ligne, ce qui est l’erreur disant que les compartiments appartiennent aux éléments. Une bibliothèque ne donne jamais à un type un fait et un compartiment du même nom, en comptant les types sur lesquels il est bâti, et un type du document qui déclare un compartiment portant le nom d’un fait de sa base est un avertissement.
- Les faits ne sont pas un aspect : aucun fait ne peut porter le nom d’une clé de style, d’élément ou de ligne, et une clé de style écrite comme clause (`fill "#fde68a"`, ou `fill` seul) est l’erreur qui conseille une règle de style.
- Un fait s’écrit comme une clause, pas comme une propriété : `prop "trigger" "timer"` sur un type d’une bibliothèque intégrée qui déclare `trigger` est un avertissement qui montre la clause.
- Un fait d’élément nomme un élément de la portée la plus intérieure vers l’extérieur, comme `on`. Renommer l’élément réécrit le fait ; le supprimer le retire du fait. Cela vaut aussi pour une bibliothèque sur disque quand l’hôte passe ses bibliothèques à l’analyseur, comme le font les éditeurs, le serveur de langage, MCP et la CLI.
- L’inspecteur montre les faits dans le champ _Facts_, une clause `name value` par ligne, avec en dessous ce que le type déclare, et, sous le champ _Facts_ d’un élément, une liste déroulante pour chaque fait de son type qui nomme un élément, qui règle la ligne de ce fait : les autres éléments, ou pour l’`of` d’une `c4:instance` les systèmes, conteneurs, bases de données et files (les types dont elle peut être une instance). La complétion après `of` (ou le nom d’un autre fait de ce genre) propose les mêmes éléments.
- Dans le JSON du modèle, `facts` d’un élément ou d’une ligne est une liste de `{ "name", "values", "valueKind" }`, `valueKind` valant `text` ou `element` et absent pour un mot.

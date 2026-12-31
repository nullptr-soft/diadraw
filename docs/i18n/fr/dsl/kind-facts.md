# Faits des types

Un type de bibliothèque peut déclarer des faits : des clauses que ses éléments (ou ses lignes) énoncent sur eux-mêmes, comme ce qui déclenche un événement ou si un flux est le flux par défaut. Un fait s’écrit après la déclaration, avec son nom et une valeur, comme les autres clauses :

```
import "team-flows@^1" as flow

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

`team-flows` est le manifeste d’exemple de [Les faits dans le manifeste](../libraries/facts.md).

## Le type d’un fait

| Le type d’un fait | S’écrit                                                   | Exemple                     |
| ----------------- | --------------------------------------------------------- | --------------------------- |
| des valeurs       | un des mots que le type d’élément énumère                 | `trigger message`           |
| `bool`            | `true` ou `false`                                         | `interrupting false`        |
| `text`            | un texte entre guillemets                                 | `condition "missing items"` |
| `element`         | un élément, désigné comme le fait l’extrémité d’une ligne | `initiator buyer`           |
| `elements`        | un élément par clause ; la clause se répète               | `party buyer party seller`  |

Le manifeste du type d’élément dit quels faits il a, et de quelle sorte ([Les faits dans le manifeste](../libraries/facts.md)). Un fait qui n’est pas réglé a la valeur par défaut du type, si le manifeste en donne une.

## Quels faits a un élément ou une ligne

| Ce qui est déclaré                                         | Ses faits                                                                      |
| ---------------------------------------------------------- | ------------------------------------------------------------------------------ |
| Un élément d’un type de bibliothèque                       | Ceux du type                                                                   |
| Un élément d’un type construit sur un type de bibliothèque | Ceux de ce type de bibliothèque aussi                                          |
| Une ligne d’un type de bibliothèque, `-[flow:message]->`   | Ceux du type                                                                   |
| Une ligne sans type, `->` ou `<->`                         | Les faits de ligne de la bibliothèque d’où vient le type de son élément source |

Un type construit sur un type de bibliothèque est un type déclaré, ou une forme de bibliothèque qui dessine un type. Une ligne sans type prend les faits de `plainRelationship` dans le manifeste, donc `review -> done default true` dit que ce flux est le flux par défaut.

## Où s’écrit un fait

Les clauses peuvent aller sur leurs propres lignes de texte, en retrait sous la première ligne de la déclaration, à plusieurs par ligne (`party buyer party seller`). Un fait garde sa place quand vous le modifiez, et DiaDraw écrit les faits après `on` et avant les étiquettes et `in`.

Une ligne de texte sans retrait est une instruction à part : `b person` y est une déclaration à laquelle il manque son `=`, et l’erreur le dit. En retrait, `b person` est un fait. Quand les faits du type sont connus et qu’aucun ne ressemble à `b`, c’est aussi signalé comme une déclaration à laquelle il manque son `=`.

### Avant `in`, et avant les extrémités d’une ligne

Un fait dont la valeur est un mot ou un nom se place avant un `in` sur la même ligne de texte, car la liste de groupes qui suit prendrait ses mots pour des groupes : `a = er:attribute "a" key true in g`. Un fait textuel termine cette liste, comme une ligne de compartiment.

Pour une ligne, un fait va dans sa première ligne de texte ou dans une ligne en retrait dessous. Il ne va pas après `source` ou `target`, dont les faits vont jusqu’au bout de leur ligne de texte.

| Écrit                                       | L’erreur                                                                                                         |
| ------------------------------------------- | ---------------------------------------------------------------------------------------------------------------- |
| Un fait mot ou nom après `in`               | `` `key` is a fact of er:attribute: write it before `in` ``                                                      |
| Un fait de ligne après `source` ou `target` | `` `identifying` is a fact of the line: write it before `source`, or on a line indented under the line's head `` |

Une modification qui ajoute un fait le place avant le `in`, et la complétion ne propose aucun fait après `in`.

## Un fait textuel ou une ligne de compartiment

Un fait textuel se lit comme une ligne de compartiment (`alternate "AK1"`). Sur un élément, la première rangée du tableau qui convient dit lequel des deux c’est :

| Le type de l’élément                                                               | La clause est            |
| ---------------------------------------------------------------------------------- | ------------------------ |
| Déclare un fait de ce nom                                                          | Le fait                  |
| A ce compartiment, le sien ou celui d’une bibliothèque transmise par l’application | La ligne du compartiment |
| Déclare des faits                                                                  | Un fait                  |

D’après la dernière rangée, `alternat "AK1"` mal orthographié est un avertissement qui demande `did you mean alternate?` et énumère aussi les compartiments du type. Pour un type d’une bibliothèque que l’analyseur n’a pas reçue (une liaison avec un langage de programmation qui analyse le texte sans les bibliothèques de son application), la clause reste une ligne de compartiment.

Une ligne n’a pas de compartiments, la clause y est donc un fait. L’exception est un mot qui désigne un compartiment et non un fait de la ligne : c’est l’erreur qui dit que les compartiments appartiennent aux éléments.

Une bibliothèque ne donne jamais à un type un fait et un compartiment du même nom, y compris ceux des types sur lesquels il est construit. Un type du document qui déclare un compartiment nommé comme un fait de sa base provoque un avertissement.

## Ce qui est signalé

| Écrit                                                  | Ce qui est signalé                                                 |
| ------------------------------------------------------ | ------------------------------------------------------------------ |
| Un fait que le type ne déclare pas                     | Un avertissement qui énumère les faits du type                     |
| Une valeur que le fait n’accepte pas                   | Un avertissement qui énumère les valeurs qu’il accepte             |
| Un mot là où le fait accepte un texte                  | Un avertissement qui montre le texte entre guillemets              |
| Un texte là où le fait accepte un mot                  | Un avertissement qui énumère les mots qu’il accepte                |
| Un fait qui accepte une seule valeur, écrit deux fois  | Un avertissement, et la dernière valeur que le type accepte compte |
| Un élément désigné par un fait et absent du modèle     | Une erreur                                                         |
| Le nom d’un fait en fin de ligne de texte, sans valeur | Une erreur                                                         |

Avec un avertissement, l’élément entre quand même dans le modèle. Pour un fait écrit deux fois, voir [Une clause écrite deux fois](semantics.md#une-clause-écrite-deux-fois). Les faits d’une bibliothèque sur disque sont vérifiés par l’éditeur, `diadraw check` et `render`, comme ses types.

## Les faits ne sont ni une apparence ni des propriétés

Les faits ne décrivent pas l’apparence : aucun fait ne peut porter le nom d’une clé de style, d’élément ou de ligne. Une clé de style écrite comme une clause (`fill "#fde68a"`, ou `fill` seul) est l’erreur qui dit d’écrire une règle de style.

Un fait s’écrit comme une clause, pas comme une propriété. `prop "trigger" "timer"` sur un type d’une bibliothèque intégrée qui déclare `trigger` est un avertissement qui montre la clause.

## Un fait qui désigne un élément

Un fait qui accepte un élément le désigne de la portée la plus proche vers l’extérieur, comme `on`. Renommer l’élément réécrit le fait, et le supprimer l’enlève du fait.

Cela vaut aussi pour une bibliothèque sur disque quand l’application transmet ses bibliothèques à l’analyseur, comme le font les éditeurs, le serveur de langage, MCP et la CLI.

## Dans le panneau Properties et dans le modèle JSON

Le panneau Properties montre les faits dans un champ Facts, une clause `name value` par ligne, avec dessous ce que déclare le type. Sous le champ Facts d’un élément se trouve une liste déroulante pour chaque fait de son type qui désigne un seul élément. Elle règle la ligne de ce fait.

| Le fait                     | La liste propose                                                                                           |
| --------------------------- | ---------------------------------------------------------------------------------------------------------- |
| Le `of` d’une `c4:instance` | Les systèmes, conteneurs, bases de données et files d’attente : les types dont elle peut être une instance |
| Tout autre                  | Les autres éléments                                                                                        |

La complétion après `of` (ou après le nom d’un autre fait de ce genre) propose les mêmes éléments.

Dans le modèle JSON, le `facts` d’un élément ou d’une ligne est une liste de `{ "name", "values", "valueKind" }`. `valueKind` vaut `text` ou `element`, et est absent pour un mot.

# Lignes et instructions

DiaDraw lit le texte ligne par ligne. Ce sont les lignes et leur retrait qui disent où finit une instruction, jamais les mots qui suivent. Une ligne a donc le même sens quoi qu’on écrive autour d’elle, qu’une personne l’ait écrite ou le canevas, et une erreur reste sur la ligne qui la contient.

Cette page explique chaque règle avec des exemples. La version courte se trouve dans [Règles lexicales et grammaire](syntax.md#lignes-et-instructions).

Dans cette page, une _ligne_ est une ligne de texte. Ailleurs dans la documentation, on appelle souvent ligne aussi une relation, parce qu’elle est dessinée ainsi.

| Règle | En bref                                                                                                                                                                                                                     |
| ----- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 1     | [Une instruction finit avec sa ligne.](#1-une-instruction-finit-avec-sa-ligne) Les lignes vides et celles qui ne contiennent que des commentaires ne la terminent pas                                                       |
| 2     | [Une ligne plus en retrait continue l’instruction.](#2-une-ligne-plus-en-retrait-continue-linstruction) Toute autre ligne commence une nouvelle instruction. Une tabulation et une espace comptent chacune pour une colonne |
| 3     | [Un `{` ouvre un bloc, et chaque ligne qu’il contient est une instruction distincte.](#3-les-blocs) Une ligne qui commence par `{` continue l’instruction au-dessus, quel que soit son retrait                              |
| 4     | [Une ligne contient une instruction.](#4-une-instruction-par-ligne) L’exception, ce sont les entrées `key value` d’une apparence                                                                                            |
| 5     | [Une chaîne bloc est une seule chaîne.](#5-une-chaîne-bloc-est-une-seule-chaîne)                                                                                                                                            |
| 6     | [Les listes, les faits d’une extrémité et les étapes qui finissent par un nom finissent avec leur ligne.](#6-ce-qui-finit-avec-sa-ligne) Sur sa ligne, chaque mot après `include` ou `exclude` est un nom                   |

## 1. Une instruction finit avec sa ligne

Chaque instruction commence sur sa propre ligne, et la fin de cette ligne la termine :

```
model {
  customer = person "Customer"
  shop = system "Shop"
  customer -> shop "places orders"
}
```

Il y a trois instructions dans le bloc `model`, une par ligne. Rien d’autre n’est nécessaire entre elles : ni `;`, ni virgule, ni mot-clé.

Comme la ligne termine l’instruction, une clause écrite à la ligne suivante, au même retrait, n’en fait pas partie. Elle est lue comme une instruction distincte, et l’erreur dit comment la corriger :

```
model {
  api = container "API"
  db = database "Orders"
  api -> db "reads"
  classifier "SQL"          // error: a clause goes on a line indented under its statement
}
```

Une ligne vide, ou une ligne qui ne contient qu’un commentaire, n’est pas une instruction et n’en termine aucune, quel que soit le retrait du commentaire. L’instruction continue à la prochaine ligne qui contient des mots, si celle-ci est plus en retrait (règle 2) :

```
model {
  api = container "API"
    // what it does

    description "Takes orders"
}
```

## 2. Une ligne plus en retrait continue l’instruction

Une ligne plus en retrait que celle où commence son instruction continue cette instruction. C’est ainsi qu’une instruction à plusieurs clauses s’écrit sur plusieurs lignes :

```
model {
  web = container "Web app"
    classifier "React"
    description "Serves the shop's pages"
    tag "public"
  db = database "Orders"
}
```

`classifier`, `description` et `tag` sont en retrait sous `web = …`, ce sont donc des clauses de `web`. `db = …` revient au retrait de l’instruction, et commence donc une nouvelle instruction.

La profondeur se compare à la ligne où l’instruction _commence_, pas à la ligne au-dessus. Chaque ligne de continuation doit seulement être plus en retrait que la première, ces lignes peuvent donc s’aligner comme vous voulez :

```
import "uml"

model {
  order = uml:class "Order"
     attribute "id: UUID"
       attribute "total: Money"
    method "pay()"
}
```

L’autre côté de cette règle : une ligne en retrait sous une instruction la continue toujours. Une ligne qui devait être une instruction distincte, mais mise en retrait par accident, est lue comme une partie de l’instruction au-dessus. C’est alors une erreur, qui dit de l’écrire au même retrait que l’instruction :

```
model {
  api = container "API"
    db = database "Orders"  // error: a line indented under a statement goes on with it
}
```

### Tabulations et espaces

Une tabulation compte pour une colonne, et une espace aussi. Un éditeur peut dessiner une tabulation aussi large que quatre espaces, les règles la comptent tout de même pour une colonne.

Dans ce texte, où la première ligne du bloc est en retrait d’une tabulation et la seconde de deux espaces, c’est donc la seconde la plus en retrait. `→` représente une tabulation et `·` une espace :

```
model {
→api = container "API"
··db = database "Orders"  // error: … goes on with it … (a tab counts as one column, as a space does)
}
```

Faites vos retraits avec des tabulations ou avec des espaces, pas les deux. Quand les lignes que compare une erreur les mélangent, l’erreur le dit : « a tab counts as one column, as a space does ». [Format source](../guide/formatting.md) met toutes les lignes en retrait de la même façon.

## 3. Les blocs

Un `{` ouvre un bloc, qui continue jusqu’au `}` correspondant. Chaque ligne d’un bloc est une instruction distincte, quel que soit son retrait par rapport à la ligne du `{` :

```
model {
  shop = system "Shop" {
    web = container "Web app"
    db = database "Orders"
  }
}
```

`web` et `db` sont en retrait sous `shop = …`, mais ils sont à l’intérieur de son bloc : ce sont donc des instructions distinctes, pas des clauses de `shop`.

Les blocs s’imbriquent sur 500 niveaux au plus, bloc `model` compris.

À l’intérieur du bloc, les règles 1 et 2 s’appliquent de nouveau. Chaque instruction peut y continuer sur des lignes plus en retrait que sa propre première ligne :

```
model {
  shop = system "Shop" {
    web = container "Web app"
      classifier "React"
    db = database "Orders"
  }
}
```

`classifier "React"` est une clause de `web`, et `db` commence l’instruction suivante du bloc.

### Les clauses vont avant le bloc

Les clauses d’une instruction viennent avant son `{`. Elles peuvent occuper plusieurs lignes en retrait sous l’instruction, et le `{` peut alors commencer sa propre ligne :

```
model {
  shop = system "Shop"
    description "Sells things"
  {
    web = container "Web app"
  }
}
```

Après le `}` du bloc, l’instruction est terminée : une ligne en retrait dessous est une erreur.

### Un `{` sur sa propre ligne

Le `{` va d’ordinaire à la fin de la ligne de son instruction. Il peut aussi commencer sa propre ligne, qui continue alors l’instruction au-dessus quel que soit son retrait. Le canevas écrit un bloc ainsi quand un commentaire termine la ligne de l’instruction :

```
model {
  shop = system "Shop"   // the store
  {
    web = container "Web app"
  }
}
```

Une ligne qui commence par `{` est la seule qui continue une instruction sans être plus en retrait.

### Une instruction sur la ligne du `{`

Un bloc court peut s’écrire sur une ligne. L’instruction après le `{` finit avec cette ligne :

```
model {
  shop = system "Shop" { web = container "Web app" }
}
```

Sauf si la ligne suivante commence par `{` (qui ouvre le bloc propre à cette instruction), une ligne en retrait dessous est une instruction distincte du même bloc, pas une de ses clauses. Pour donner à l’instruction des clauses sur d’autres lignes, commencez-la sur sa propre ligne. Une clause dessous est une erreur :

```
model {
  shop = system "Shop" { web = container "Web app"
    description "Serves pages" }   // error: a statement after a { on its line ends with that line
}
```

## 4. Une instruction par ligne

Une ligne contient une instruction. Une deuxième instruction sur la même ligne est une erreur :

```
model {
  api = container "API" db = database "Orders"   // error: a line holds one statement
}
```

La seule exception est une apparence : un bloc `style`, un bloc `kind`, le `{ … }` d’une décoration et les entrées d’un bloc `theme`. Leurs entrées sont des paires `key value`, pas des instructions, plusieurs peuvent donc partager une ligne :

```
style tag "draft" { fill "#ffffff" dashed true }
```

Les règles `style` d’un thème sont pourtant des instructions, chacune occupe donc sa propre ligne dans le thème :

```
theme paper {
  background "#fdfdf8"
  style * { fill "#ffffff" stroke "#333333" }
  style tag "external" { fill "#eeeeee" }
}
```

Une règle `style` après une entrée du thème ou une autre règle de style sur la même ligne est une erreur : « a style rule goes on a line of its own ».

## 5. Une chaîne bloc est une seule chaîne

Une chaîne bloc, entre `"""` et `"""`, est une seule chaîne. Ses lignes font partie de la chaîne, pas de l’instruction : leur retrait ne compte donc pas pour les règles des lignes. L’instruction continue après le `"""` fermant :

```
model {
  api = container "API" description """
Takes orders
  and payments
"""
    tag "core"
}
```

`tag "core"` est en retrait sous `api = …`, c’est donc une clause de `api`.

Le retrait commun aux lignes de la chaîne est retiré du texte, et le reste est conservé : voir [Chaînes blocs](syntax.md#chaînes-blocs). Une chaîne bloc sans son `"""` fermant est une erreur : `Unclosed block string: end it with """`.

## 6. Ce qui finit avec sa ligne

À l’intérieur d’une instruction, voici ce qui finit avec sa ligne : une liste de noms, les faits d’une extrémité, une étape qui finit par un nom, et le nom après `on`.

[Ce qui finit avec sa ligne](line-ends.md) traite chacun d’eux, avec des exemples et les erreurs. On y trouve aussi la règle des [mots après `include` ou `exclude`](line-ends.md#chaque-mot-après-include-ou-exclude-est-un-nom).

## Mettre en forme

[Format source](../guide/formatting.md), que VS Code appelle Format Document, suit ces règles et ne fait jamais passer une ligne d’une instruction à une autre. [La mise en forme](syntax.md#mettre-en-forme) dit quel retrait reçoivent une ligne qui continue une instruction, une ligne qui commence par `{` et un commentaire.

Un texte qui contient des erreurs est mis en forme aussi. Là où le retrait changerait ce qu’il dit, chaque ligne garde celui que vous lui avez donné.

## Les erreurs, en bref

| Ce qui a été écrit                                                                       | Ce que dit l’erreur                                   |
| ---------------------------------------------------------------------------------------- | ----------------------------------------------------- |
| Une clause au même retrait que l’instruction                                             | a clause goes on a line indented under its statement  |
| Une instruction en retrait sous une autre, ou une ligne en retrait sous le `}` d’un bloc | a line indented under a statement goes on with it     |
| Deux instructions sur une ligne                                                          | a line holds one statement                            |
| Une règle `style` après une entrée du thème ou une autre règle de style sur sa ligne     | a style rule goes on a line of its own                |
| Une clause sous une instruction écrite après `{` sur sa ligne                            | a statement after a { on its line ends with that line |
| Un bloc imbriqué sur plus de 500 niveaux                                                 | Blocks can be nested at most 500 levels deep          |
| Une chaîne bloc sans son `"""` fermant                                                   | Unclosed block string: end it with """                |
| Un retrait qui mélange tabulations et espaces (avec l’une des erreurs ci-dessus)         | a tab counts as one column, as a space does           |

Les erreurs de la règle 6 se trouvent dans [Ce qui finit avec sa ligne](line-ends.md#les-erreurs-en-bref).

[Diagnostics](diagnostics.md) en dit plus sur les messages.

# Ce qui finit avec sa ligne

C’est la sixième des [règles des lignes](lines.md). À l’intérieur d’une instruction, ces parties finissent avec leur ligne :

| Ce qui finit avec sa ligne     | Lesquels                                                                                 |
| ------------------------------ | ---------------------------------------------------------------------------------------- |
| Une liste de noms              | Celle qui suit `include`, `exclude`, `align`, `order`, `around`, `over` et `in`          |
| Les faits d’une extrémité      | Ceux qui suivent `source` ou `target`                                                    |
| Une étape qui finit par un nom | `activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to` et `… before …` |
| Un nom                         | Celui qui suit `on`                                                                      |

Une liste et les faits d’une extrémité acceptent autant de mots qu’on veut, c’est donc la fin de la ligne qui les termine : les mots de la ligne suivante ne sont pas lus comme leur suite. Le nom d’une étape et le nom après `on` se trouvent sur la ligne même du mot-clé. [`over`](#over-sans-nom-sur-sa-ligne) fait exception quand sa propre ligne n’a pas de nom.

Pour cette raison, `source`, `target`, `on`, `in` et les faits d’une extrémité sont des clauses sur une ligne qui continue une instruction, et des noms sur leur propre ligne. Un élément peut donc s’appeler `source` ou `in`, et une ligne qui commence par ce nom commence une instruction à son sujet.

## La ligne suivante commence la clause suivante

Une ligne qui continue l’instruction commence sa clause suivante. Ici, la liste après `align` finit avec sa ligne, et la ligne en retrait donne la clause suivante de `align`, `horizontally` :

```
view v {
  include *
  align customer shop
    horizontally
}
```

Les faits d’une extrémité fonctionnent de la même façon : ils finissent avec leur ligne, ou au mot de la clause suivante, y compris le `source` ou le `target` de l’autre extrémité. Ici, chaque extrémité a sa propre ligne, comme DiaDraw les écrit :

```
import "uml"

model {
  loan = uml:class "Loan"
  item = uml:class "Item"
  loan -[uml:associates]-> item "of"
    source multiplicity "0..*" qualifier "copy: Int"
    target navigable
}
```

## Une liste ne peut pas continuer sur plusieurs lignes

Des noms après `include`, `exclude`, `align`, `order` ou `around` écrits à la ligne suivante sont une erreur, qui dit de les écrire sur la ligne de la liste :

```
view v {
  include api
    web                        // error: a list of names ends with its line
}
```

Écrivez plutôt une longue liste en plusieurs instructions. `include` et `exclude` peuvent s’écrire autant de fois que nécessaire :

```
view v {
  include customer shop
  include payments warehouse
}
```

## Chaque mot après `include` ou `exclude` est un nom

Sur sa ligne, chaque mot après `include` ou `exclude` est un nom (ou un sélecteur `tag "…"`, qui [s’ajoute au nom qui le précède](views-and-scenarios.md#vues-et-sélecteurs)). Ainsi, `include api layout web` énumère trois éléments, dont un s’appelle `layout`. Si aucun élément ne porte ce nom, l’erreur dit de commencer `layout` sur sa propre ligne :

```
view v {
  include api layout direction right   // error: start layout on a line of its own
}
```

Les autres listes finissent aussi à leurs propres mots, sur la même ligne :

| La liste de | Finit à                                                                                               |
| ----------- | ----------------------------------------------------------------------------------------------------- |
| `align`     | `horizontally` ou `vertically`                                                                        |
| `pin`       | `first` ou `last`                                                                                     |
| `around`    | `style`, une [écriture supprimée](keywords.md#écritures-supprimées) qui n’est lue que pour son erreur |
| `in`        | Le mot de la clause suivante                                                                          |

Dans un `align`, et dans un `pin` qui finit par `first` ou `last`, `tag "…"` est aussi un sélecteur et s’ajoute au type qui le précède.

## `over` sans nom sur sa ligne

Une étape avec `over` lit ses noms à la ligne suivante quand la ligne même de `over` n’en a aucun : `note "n" over`, puis `web api` en retrait dessous, se lit comme `note "n" over web api`. Seule cette ligne est lue : un nom sur une ligne après celle qui contient les noms de `over` est une erreur.

## Les erreurs, en bref

| Ce qui a été écrit                                                                                                            | Ce que dit l’erreur, par exemple                                                  |
| ----------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------- |
| Des noms après `include`, `exclude`, `align`, `order` ou `around` à la ligne suivante                                         | a list of names ends with its line                                                |
| Un groupe après `in`, ou un nom après `on`, à la ligne suivante                                                               | "ops" is no clause of this declaration: a clause has a value on its line          |
| Un fait d’une extrémité à la ligne suivante. `multiplicity` a son propre message                                              | `` `navigable` says what a line says about one of its ends, on that end's line `` |
| Le participant d’une étape à la ligne suivante                                                                                | Expected a participant on the same line                                           |
| Le message que nomme une étape `time … at`, `duration … from … to` ou `… before …`, à la ligne suivante                       | Expected a message's name on the same line                                        |
| Un nom après `over`, dans une note, un ref, une continuation ou un invariant, sur une ligne après celle qui contient ses noms | a line indented under a statement goes on with it                                 |
| Un élément qui porte le nom d’un mot-clé de vue, non déclaré, dans une liste `include` ou `exclude`                           | start layout on a line of its own (après « Unknown element »)                     |

Un mot de la ligne suivante que la liste n’accepterait pas, comme un nom qu’aucun élément ne porte, donne `a line indented under a statement goes on with it` au lieu du premier de ces messages.

Les erreurs des autres règles se trouvent dans [Lignes et instructions](lines.md#les-erreurs-en-bref).

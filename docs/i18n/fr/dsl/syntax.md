# Règles lexicales et grammaire

## Lignes et instructions

DiaDraw lit le texte ligne par ligne : ce sont les lignes qui disent où finit une instruction, jamais les mots qui suivent. Une ligne se lit de la même façon quoi qu’on écrive autour d’elle, à la main ou depuis le canevas.

Dans cette partie, une ligne est une ligne de texte ; ailleurs, on appelle souvent ligne une relation, puisqu’elle est dessinée ainsi. [Lignes et instructions](lines.md) explique chaque règle avec des exemples et les erreurs qu’elle donne.

| Règle | En bref                                                                                                                     |
| ----- | --------------------------------------------------------------------------------------------------------------------------- |
| 1     | Une instruction finit avec sa ligne                                                                                         |
| 2     | Une ligne plus en retrait que celle où commence son instruction continue cette instruction                                  |
| 3     | Un `{` ouvre un bloc, dont les lignes sont des instructions distinctes                                                      |
| 4     | Une ligne contient une instruction                                                                                          |
| 5     | Une chaîne bloc est une seule chaîne                                                                                        |
| 6     | Une liste de noms, les faits d’une extrémité, une étape qui finit par un nom et le nom après `on` finissent avec leur ligne |

### 1. Une instruction finit avec sa ligne

Une ligne vide ou une ligne de commentaires seuls n’est pas une instruction et n’en termine aucune.

### 2. Une ligne plus en retrait continue l’instruction

Une ligne plus en retrait que celle où commence son instruction continue cette instruction. Toute autre ligne commence sa propre instruction.

```
loan -[uml:associates]-> item "of"
  source multiplicity "0..*" qualifier "copy: Int"
  target navigable
order = uml:class "Order"
  attribute "id: UUID"
```

Une tabulation et une espace comptent chacune pour une colonne : une tabulation qu’un éditeur dessine plus large que deux espaces reste donc une seule colonne. Faites vos retraits avec l’une ou avec l’autre : une erreur sur le retrait dit quand les lignes qu’elle compare les mélangent.

Ces lignes mal placées donnent une erreur qui dit comment les corriger :

| Écrit                                                                                                                 | L’erreur dit                                  |
| --------------------------------------------------------------------------------------------------------------------- | --------------------------------------------- |
| Une clause d’une déclaration ou d’une relation, écrite dessous sans retrait, ce qui en fait une instruction distincte | De la mettre en retrait                       |
| Une ligne en retrait sous une instruction, mais qui ne continue pas celle-ci                                          | De l’écrire au même retrait que l’instruction |

### 3. Les blocs

Un `{` ouvre un bloc. Les lignes du bloc sont des instructions distinctes jusqu’au `}` correspondant, quel que soit leur retrait.

| Le `{` est                      | Il                                                                                                                                           |
| ------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------- |
| Sur la ligne de son instruction | Ouvre le bloc de l’instruction                                                                                                               |
| Au début de sa propre ligne     | Continue l’instruction au-dessus, quel que soit son retrait. Le canevas l’écrit ainsi quand un commentaire termine la ligne de l’instruction |

Une instruction écrite après un `{` sur la même ligne finit avec cette ligne (`model { a = person }`), sauf si la ligne suivante commence par `{`. Une ligne en retrait dessous est une instruction distincte.

Les blocs s’imbriquent sur 500 niveaux au plus, bloc `model` compris. Un bloc plus profond est une erreur, et son contenu est laissé de côté. Une modification sur le canevas qui imbriquerait un bloc plus profondément est refusée.

### 4. Une instruction par ligne

Une ligne contient une instruction. Une deuxième instruction sur la même ligne est une erreur. Une apparence est la seule exception : ses entrées sont des paires `key value`, et plusieurs peuvent partager une ligne (`style tag "x" { fill "#ffffff" dashed true }`).

Une apparence est un bloc `style` ou `kind`, le `{ … }` d’une décoration, ou les entrées d’un bloc `theme`. Les règles `style` d’un thème sont des instructions, une par ligne.

### 5. Une chaîne bloc est une seule chaîne

Une chaîne bloc s’écrit `"""` … `"""`. Les lignes qu’elle contient ne sont pas des lignes de l’instruction.

### 6. Ce qui finit avec sa ligne

À l’intérieur d’une instruction, ces parties finissent avec leur ligne. Une ligne qui continue l’instruction commence sa clause suivante. [Ce qui finit avec sa ligne](line-ends.md) donne des exemples, les erreurs, et ce que fait `over` sans nom sur sa ligne.

| Ce qui finit avec sa ligne     | Lesquels                                                                               |
| ------------------------------ | -------------------------------------------------------------------------------------- |
| Une liste de noms              | Celle qui suit `include`, `exclude`, `align`, `order`, `around`, `over` ou `in`        |
| Les faits d’une extrémité      | Ceux qui suivent `source` ou `target`                                                  |
| Une étape qui finit par un nom | `activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to`, `… before …` |
| Un nom                         | Celui qui suit `on`                                                                    |

Sur sa ligne, chaque mot après `include` ou `exclude` est un nom, ou un sélecteur `tag "…"`, qui [s’ajoute au nom qui le précède](views-and-scenarios.md#vues-et-sélecteurs).

Ainsi, `include api layout web` énumère trois éléments, quand le modèle a un élément `layout`. Quand il n’en a pas, l’erreur sur le nom inconnu dit de commencer `layout` sur sa propre ligne.

Les autres listes finissent aussi à leurs propres mots, sur la même ligne :

| La liste de | Finit à                                                                                               |
| ----------- | ----------------------------------------------------------------------------------------------------- |
| `align`     | `horizontally` ou `vertically`                                                                        |
| `around`    | `style`, une [écriture supprimée](keywords.md#écritures-supprimées) qui n’est lue que pour son erreur |
| `in`        | Le mot de la clause suivante                                                                          |

### Mettre en forme

[Format source](../guide/formatting.md), que VS Code appelle Format Document, ne fait jamais passer une ligne d’une instruction à une autre.

| La ligne                                     | Son retrait                                                                                   |
| -------------------------------------------- | --------------------------------------------------------------------------------------------- |
| Continue une instruction                     | Un cran de plus que l’instruction                                                             |
| Continue une instruction et commence par `{` | Celui de l’instruction                                                                        |
| Est un commentaire seul sur sa ligne         | Celui de l’instruction de la ligne au-dessous, ou celui des instructions du bloc avant un `}` |

## Règles lexicales

| Dans le texte          | Règle                                                                                                                                                                |
| ---------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Espaces et tabulations | À l’intérieur d’une ligne, elles séparent les mots et n’ont pas d’autre effet, sauf devant un `.` qui précède un nom                                                 |
| Sauts de ligne         | Ils suivent, avec le retrait en début de ligne, [les règles des lignes](#lignes-et-instructions)                                                                     |
| Commentaires           | `// to end of line` et `/* block */`. Les deux sont conservés dans l’arbre syntaxique                                                                                |
| Identifiants           | `[A-Za-z_][A-Za-z0-9_]*`. On désigne les éléments imbriqués avec des points : `shop.web`                                                                             |
| Chaînes                | Entre guillemets doubles, avec les échappements `\` (`\n` est un saut de ligne), sur une seule ligne. Une [chaîne bloc](#chaînes-blocs) s’étend sur plusieurs lignes |
| Nombres                | `-?digits(.digits)?`                                                                                                                                                 |
| Mots-clés              | [Contextuels](#mots-clés-contextuels) : des mots-clés là où la grammaire en attend un, et des noms ordinaires ailleurs                                               |

Un `.` devant un nom le fait lire depuis le niveau supérieur, où qu’il soit écrit : `.db` (voir [Les références](references-and-diagnostics.md#depuis-le-niveau-supérieur)). C’est pourquoi une espace y compte : `g.db` est un nom et `g .db` en est deux, dont le second est lu depuis le niveau supérieur.

### Chaînes blocs

Une **chaîne bloc** s’étend sur plusieurs lignes : elle s’ouvre par `"""` et finit au `"""` suivant, avec les mêmes échappements. Son texte peut être mis en retrait avec l’instruction qui l’entoure :

| Partie de la chaîne bloc                  | Ce qui lui arrive              |
| ----------------------------------------- | ------------------------------ |
| La fin de la ligne après le `"""` ouvrant | Supprimée si elle est vide     |
| La ligne du `"""` fermant                 | Supprimée si elle est vide     |
| Le retrait commun aux lignes du texte     | Supprimé                       |
| Les lignes vides à l’intérieur            | Conservées, comme lignes vides |

```
db = container "Orders DB" description """
  Orders and their lines.

  Archived after two years.
"""
```

Les chaînes blocs marchent partout où marche une chaîne. `diadraw format` écrit une `description` de plusieurs lignes comme une chaîne bloc, et toute autre chaîne avec `\n`.

### Mots-clés contextuels

Les mots-clés dépendent du contexte : les mots qu’énumère [Mots-clés](keywords.md) en sont là où la grammaire en attend un, et des noms ordinaires ailleurs (`layout = container "Layout"` est correct).

Les mots supprimés ne sont lus que pour signaler ce qu’il faut écrire à la place. Parmi eux :

| Supprimé                                        | Lu seulement pour signaler |
| ----------------------------------------------- | -------------------------- |
| La clause `port` et ses `north south east west` | L’enfant à écrire          |
| `use`                                           | L’`import` à écrire        |

Une liste de noms finit avec sa ligne, et une ligne contient une instruction. Chaque mot d’une liste est donc un nom, sauf celui qui la termine : `include layout web` énumère les éléments `layout` et `web`.

Ces listes sont celles qui suivent `include`, `exclude`, `align`, `order`, `around`, `over` ou `in`, et celle qui suit `pin` quand `first` ou `last` termine sa ligne.

Le mot qui termine une liste est l’axe après `align`, `first` ou `last` après `pin`, ou le mot d’une clause après `in` ou `around`.

Une liste après `include` ou `exclude` accepte aussi `*`, `**` et les sélecteurs `tag "…"`, et celle d’un `align` ou d’un `pin … first` ou `last` accepte les sélecteurs `tag "…"`.

Un mot qui commence une clause est une clause partout où une instruction continue. Cela vaut pour `source`, `target`, `on`, `in` et les faits d’une extrémité :

| La ligne                       | Les lit comme                         |
| ------------------------------ | ------------------------------------- |
| Continue une déclaration       | Des clauses, toujours                 |
| Commence sa propre instruction | Des noms, comme dans `source = queue` |

## Grammaire (informelle)

```
Document     := (Use | Import | ThemeDef | Theme | KindDef | StyleBlock | ModelBlock | ViewBlock)*

Import       := "import" String ("as" Name)?       // a library (docs/libraries.md), or a file
                                                   // when String ends in .draw (no "as"), see below
Use          := "use" String ("as" Name)?          // removed: read only for the error that
                                                   // shows the import to write

Theme        := "theme" QName
ThemeDef     := "theme" Name ("extends" QName)? "{" (Name Value | StyleBlock)* "}"   // "node" Name
                                                   // "{" … "}": removed, read for its error
KindDef      := "kind" Name ("=" Kind)? "{" ("shape" QName | Compartment | Name Value)* "}"
Compartment  := "compartment" Name Label? ("{" CompartmentOption* "}")?   // Label is its title
CompartmentOption := "keepEmpty" ("true" | "false") | "placement" "corner"
StyleBlock   := "style" StyleSelector Look
Look         := "{" (Name (String | Number | Ident | QName))* "}"
StyleSelector:= ("*" | "relationship" | Kind | QName) ("tag" String)? | "tag" String   // QName: an element

ModelBlock   := "model" Label? ("description" String)* ModelBody   // the model's title and description
ModelBody    := "{" ModelItem* "}"
ModelItem    := ElementDecl | Relationship | Scenario | Group

ElementDecl  := Name "=" Kind Label? Property* ModelBody?
Kind         := Ident | Alias ":" Ident               // built in, declared, or a library's kind
Relationship := (Name "=")? QName Arrow QName Label? Property*
Arrow        := "->" | "<->" (both ends) | "->>" (async) | "-[" Kind "]->" | "<-[" Kind "]->"
Scenario     := Name "=" "scenario" Label? SeqBody?
Group        := "group" Label ModelBody
Property     := "classifier" String               // repeats, as tag does
              | "shape" QName                      // removed: read only for the error that shows
                                                   // the style block to write
              | "tag" String
              | "description" String
              | "style" String                     // removed, as shape is
              | "prop" String String               // repeatable
              | Name String                        // a line of the compartment Name, which the kind
                                                   // declares (attribute, method, slot …); repeats
              | "on" QName                         // the element this one is attached to
              | "in" QName+                        // the groups this one belongs to; after
                                                   // the facts, as it takes the names after it
              | End                                // on a line: what it says about one end
              | Name (String | QName)              // a fact its library kind declares; see below.
                                                   // Name String is the kind's fact of that
                                                   // name, else its compartment's line, else a
                                                   // fact (see Kind facts)
End          := ("source" | "target") String? EndFact*   // all on the keyword's line
EndFact      := "multiplicity" String | "navigable" | "not" "navigable" | "composite" | "shared"
              | "owned" | "qualifier" String          // qualifier repeats

ViewBlock    := "view" Name ("of" QName)? "{" ViewItem* "}"   // QName: an element or a scenario
ViewItem     := "include" Selector+
              | "exclude" Selector+
              | "layout" Algorithm ("direction" Dir | "spacing" Number)*
              | "layout" "of" QName "direction" Dir    // a container's children, in a layered view
              | "pin" QName (Placement QName | "at" Coord Size?)
              | "pin" Listed+ ("first" | "last")   // the word ends the line
              | "route" Line ("via" Coord+)? ("from" Coord)? ("to" Coord)?
              | "size" QName Coord                 // width, height in this view
              | "rotate" QName Number              // degrees, clockwise
              | "connector" String Line            // the line drawn as connectors labelled so
              | "align" (TagSelector | Listed Listed+) ("horizontally" | "vertically")?  // none: across the flow
              | "order" QName QName+
              | "autonumber"                       // in a scenario's view: number the messages
              | "theme" QName
              | "notation" QName                   // a library's notation, alias:name
              | ("note" | "text") Name? String Anchor? Size? Look?
              | "box" Name? String? ("around" QName+ | "at" Coord Size) Look?
              | "legend" Name? Anchor? Size? Look?  // a key to what the view draws
              | (Name "=")? QName "->" QName Look?  // a line from a decoration
Selector     := "*" | "**" | QName | TagSelector  // an element or a kind
TagSelector  := QName? "tag" String               // a kind and a tag, or a tag
Listed       := QName | TagSelector               // an element, not a kind
Line         := QName | QName Arrow QName ("#" Number)?  // name, or ends
Algorithm    := Name                               // layered (default), tree, grid, radial, force, fixed, sequence
Dir          := "right" | "left" | "down" | "up"
Placement    := "below" | "above" | "left" "of" | "right" "of"
Coord        := Number "," Number
Anchor       := Placement QName | "at" Coord
Size         := "size" Coord                       // width, height

SeqBody      := "{" SeqItem* "}"
SeqItem      := (Name "=")? End MessageArrow "new"? End Label?
              | ("activate" | "deactivate" | "destroy") QName
              | "note" Label ("over" QName+ | ("left" | "right") "of" QName)
              | "divider" Label?
              | "delay" Label?
              | "ref" Label "over" QName+
              | "continuation" Label "over" QName+
              | "invariant" Label "over" QName
              | "coregion" "over" QName SeqBody
              | "time" Label "at" Name
              | "duration" Label "from" Name "to" Name
              | Name "before" Name
              | FrameKind Label? SeqBody ("else" Label? SeqBody)*
End          := QName | "lost" | "found" | "[" | "]"
MessageArrow := "->" (call) | "->>" (async) | "-->" (reply)
FrameKind    := "alt" | "opt" | "loop" | "par" | "critical" | "break" | "group"
              | "seq" | "strict" | "neg" | "assert" | "ignore" | "consider"

Label        := String
QName        := Name ("." Name)* | Alias ":" Name    // an element's id, or a library's name
```

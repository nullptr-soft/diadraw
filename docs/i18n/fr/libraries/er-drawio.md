# Les diagrammes ER et draw.io

L’importateur draw.io lit les formes de la palette Entity Relation de draw.io comme les types de [la bibliothèque er](er.md). [L’exportation](#lexportation) écrit la plupart des formes importées telles qu’elles étaient dessinées, avec vos modifications.

## Quelles pages sont des pages ER

L’importateur ne lit les formes ainsi que sur une page ER. Il suffit d’un de ces indices pour qu’une page en soit une :

- Une patte de corbeau ou une association identifiante.
- Une entité faible ou associative.
- Un attribut clé ou à plusieurs valeurs.
- La forme empilée Entity de la palette, c’est-à-dire une liste avec un en-tête.
- Un tableau dont les rangées marquent une clé : `PK`, `FK` ou un `AK1` numéroté.
- L’un des [cercles d’EER](#les-cercles-deer), quand la page n’a rien d’une autre bibliothèque.

Un tableau seul ne suffit pas, car les tableaux Kanban et les diagrammes en T sont aussi des tableaux. Une ellipse soulignée ou double ne compte que si des lignes simples l’attachent à un losange ou à un bloc qui a un libellé, car on dessine aussi des ellipses doubles dans les organigrammes.

| La page a aussi                                                                   | Elle est lue comme                 |
| --------------------------------------------------------------------------------- | ---------------------------------- |
| Des formes UML, un bloc de classe avec des membres, ou un «keyword»               | UML, et l’importation le dit       |
| Un losange double à côté d’un terminateur, et aucun autre indice d’ER             | Un organigramme, avec une décision |
| Un terminateur à côté de n’importe quel autre indice d’ER, sauf les cercles d’EER | Une page ER                        |

Terminateur désigne ici tout symbole qu’on ne dessine que dans les organigrammes. Les autres formes d’une page ER gardent leurs types. Les points composés d’IDEF1X, une page de tableaux IDEF1X et les arcs ne sont pas lus.

## Tableaux et listes

| Dans draw.io                                                         | Est lu comme                                                                       |
| -------------------------------------------------------------------- | ---------------------------------------------------------------------------------- |
| Un tableau avec un en-tête                                           | `er:entity`                                                                        |
| Une de ses rangées                                                   | Un `er:attribute`, nommé par la cellule du nom                                     |
| La colonne de clé d’une rangée                                       | Des faits : `PK` donne `key`, `FK1` donne `foreign`, `AK1` donne `alternate "AK1"` |
| Chaque cellule suivante                                              | Un classificateur de l’attribut                                                    |
| Une rangée de la forme empilée Entity                                | Un `er:attribute`                                                                  |
| Un élément d’une forme List, ou une cellule de texte dans un tableau | Un `er:attribute`                                                                  |

L’apparence du nom donne aussi un fait :

| Le nom est                                             | Le fait        |
| ------------------------------------------------------ | -------------- |
| Souligné                                               | `key true`     |
| Souligné en pointillé                                  | `partial true` |
| En tirets, dans une forme List ou une cellule de texte | `derived true` |

Les lignes de texte d’une cellule Entity qui contient plusieurs attributs n’ont pas d’apparence propre.

Une rangée garde le texte de sa colonne de clé sous la forme `prop "drawio.key"` quand il dit plus que les faits de la rangée, comme `FK1`.

## Blocs, losanges et ellipses

| En notation de Chen                                                               | Est lu comme                                                 |
| --------------------------------------------------------------------------------- | ------------------------------------------------------------ |
| Un bloc avec un libellé et des lignes                                             | `er:entity`                                                  |
| Un losange                                                                        | Un `er:relationship`, avec `identifying` quand il est double |
| Une ellipse attachée par une seule ligne simple à une entité ou à une association | Un `er:attribute` de celle-ci                                |
| Une ellipse attachée à un attribut                                                | Une partie de cet attribut                                   |
| Une ellipse soulignée, ou soulignée en pointillé                                  | Un attribut avec `key`, ou avec `partial`                    |
| Une ellipse en tirets, ou double                                                  | Un attribut avec `derived`, ou avec `multivalued`            |

- La ligne simple qui attache une ellipse dit à qui appartient l’attribut, elle n’est donc pas lue comme une ligne.
- Le bloc double d’une entité faible reste tel qu’il est dessiné et n’indique aucun fait, car une entité est faible par son association identifiante.
- Un losange reste un élément même quand seules deux entités y participent, donc ni son nom ni un attribut ne se perd.

## Lignes

| Une ligne                                                            | Est lue comme                                          |
| -------------------------------------------------------------------- | ------------------------------------------------------ |
| Entre une entité et une association                                  | `er:participates`, de l’entité vers l’association      |
| Entre entités ou attributs, ou toute autre avec une patte de corbeau | `er:relates`, avec la multiplicité de chaque extrémité |

Une ligne `er:relates` reste pleine ou en tirets, telle qu’elle est dessinée. `identifying` n’est jamais deviné, car les lignes de draw.io sont pleines par défaut.

### Les libellés de Chen

Une multiplicité dit combien d’éléments de son extrémité participent pour un seul de l’autre. Chaque libellé de Chen va donc à l’extrémité qu’il compte, où qu’il soit dessiné :

| Dessiné sur la ligne                            | Est lu comme                                                                                  |
| ----------------------------------------------- | --------------------------------------------------------------------------------------------- |
| Un rapport : `1`, `N` ou `M`                    | L’extrémité côté entité, tel qu’il est écrit                                                  |
| Un couple : `(1,1)` ou `(4,N)`                  | L’extrémité côté association, sous forme d’intervalle : `1` ou `4..*`                         |
| Une ligne double                                | Une participation totale : `1..*` à l’extrémité côté association, sauf si un couple l’indique |
| Une ligne simple                                | Rien sur l’extrémité côté association                                                         |
| Un intervalle, comme `1..N`                     | L’extrémité près de laquelle il est écrit, sous la forme `1..*`                               |
| Un autre libellé à l’extrémité côté association | Un rôle de l’entité, ou une partie du libellé de la ligne. L’importation dit combien          |

## Sous-types

### Les cercles d’EER

Un petit cercle marqué `d`, `o`, `U` ou `∪` est lu comme un `er:category`. Il a des lignes simples ou doubles vers un seul bloc avec un libellé au-dessus de lui et vers d’autres en dessous ou, pour une union, vers plusieurs au-dessus et un seul en dessous.

| Dans draw.io                             | Est lu comme                                                                                                 |
| ---------------------------------------- | ------------------------------------------------------------------------------------------------------------ |
| `o` dans le cercle                       | `overlap overlapping`                                                                                        |
| La ligne double vers le supertype        | `complete true`                                                                                              |
| Le libellé de la ligne vers le supertype | Le nom de l’ensemble. Les autres libellés de cette ligne forment la description de l’ensemble                |
| La ligne vers un sous-type               | Une ligne `er:subtype` de celui-ci vers le supertype, avec l’ensemble dans `in` et avec ses propres libellés |
| Le signe de sous-ensemble, `⊂` ou `⊃`    | Rien de plus : c’est le type de la ligne qui le dit. L’importation le signale                                |

Dans une union, les rôles sont échangés. La ligne vers l’unique sous-type donne le nom de l’ensemble et `complete true`, et chaque ligne vers un supertype est une ligne `er:subtype`.

L’identifiant de l’ensemble vient de son supertype, ou du sous-type d’une union, comme dans `EMPLOYEESet`.

### Les blocs imbriqués de Barker

Un bloc sans libellé qui contient un `mxgraph.er.anchor` avec un libellé et d’autres blocs est un supertype en notation de Barker. Il est lu comme une entité qui porte le nom de cette forme. Chaque bloc à l’intérieur est une entité à côté d’elle, avec une ligne `er:subtype` vers elle.

## La notation de la vue

| La page a                                                                                            | Sa vue reçoit        |
| ---------------------------------------------------------------------------------------------------- | -------------------- |
| Des losanges de Chen, des ellipses attachées ou des cercles d’EER, et rien d’une notation à tableaux | `notation er:chen`   |
| Des sous-types imbriqués de Barker, et aucun tableau ni forme de Chen                                | `notation er:barker` |

Un tableau, une patte de corbeau et une ligne directe entre deux entités relèvent d’une notation à tableaux. Sur une page en notation de Chen, chaque attribut garde sa place sous forme de `pin`.

## L’exportation

| La forme                                         | Dans draw.io                                                                                                                                                            |
| ------------------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Importée de draw.io                              | Telle qu’elle était dessinée, avec vos modifications, sauf les [ellipses de Chen](#les-formes-de-chen-importées) et les [sous-types](#les-sous-types-dans-lexportation) |
| Une entité ou une association créée dans DiaDraw | Un bloc avec une ligne de texte par attribut                                                                                                                            |
| Une ligne créée dans DiaDraw                     | Des pattes de corbeau à ses extrémités, ou un libellé, comme [ci-dessous](#les-multiplicités)                                                                           |

Une entité écrite dans DiaDraw perd dans draw.io les types de ses attributs et leurs marques de clé. Réimportée, elle est un simple bloc, et non un `er:entity`. Un attribut que vous ajoutez à une entité importée est aussi une ligne de texte, sans type ni faits.

Une vue avec `notation` est écrite comme si elle n’en avait pas, et l’exportation [le signale dans une note](notation-drawings.md#lexportation-drawio). Les formes importées gardent leur propre apparence, donc les blocs, les losanges et les ellipses de Chen reviennent tels quels, sauf les cercles d’EER.

### Les rangées d’un tableau importé

| Partie de la rangée | Ce qui est écrit                                                                                                     |
| ------------------- | -------------------------------------------------------------------------------------------------------------------- |
| La colonne de clé   | Le texte gardé de draw.io, tant qu’il dit la même chose que les faits de la rangée, et sinon leurs marques : `PK,FK` |
| Le nom              | Gras et souligné pour une clé, comme dans la palette de draw.io                                                      |

Les clés étrangères gardent leurs numéros.

### Les multiplicités

Une ligne dessinée dans DiaDraw a une patte de corbeau à chaque extrémité qui a une multiplicité, même sur une page en notation de Chen. Sur une ligne importée, une extrémité dessinée avec une patte de corbeau en reçoit une nouvelle quand vous changez sa multiplicité. Une multiplicité à toute autre extrémité est un libellé, comme celle qu’aucune patte de corbeau ne dessine.

- À l’extrémité côté association, le libellé est un couple `(min,max)`, pour revenir à la même extrémité.
- Un simple « plusieurs », `*` ou `N`, s’y écrit `(0,N)` et revient sous la forme `0..*`.
- Une ligne double devient simple quand le minimum de cette extrémité n’est plus 1 ou plus.

### Les formes de Chen importées

Une forme de Chen importée garde son apparence, qui suit les faits que vous changez :

- Une ellipse revient sous forme de rangée dans son propriétaire, sans sa ligne, sa place ni sa taille. Le bloc du propriétaire grandit pour la contenir.
- Le soulignement et les tirets d’une ellipse viennent de son propre style ou de ses faits.
- Le second contour d’une ellipse double ou d’un losange double ne suit que son fait.

Une ellipse à l’intérieur de son propriétaire ne marque plus une page ER. Réimportée, la page n’est lue comme telle que si elle a un autre indice, comme un losange double.

### Les sous-types dans l’exportation

Les cercles d’EER et les blocs imbriqués de Barker ne sont pas écrits tels qu’ils étaient dessinés :

- L’ensemble est une ellipse avec son nom, sur laquelle aucune ligne ne se termine. Son `complete` et son `overlap` se perdent.
- Chaque sous-type est un bloc à lui seul, avec une ligne simple directement vers son supertype.

À la réimportation, ni les uns ni les autres ne sont lus comme des sous-types. Un ensemble écrit dans DiaDraw est exporté de la même façon. D’un `er:arc` il ne reste que le nom, sous forme de texte : son arc et ses points se perdent.

### Les soulignements et les tirets

Le soulignement d’une clé ou d’une clé partielle et les tirets d’un attribut dérivé ne s’écrivent que dans les cellules venues de draw.io :

- Les deux sur une ellipse, une cellule de texte, un élément d’une forme List et une cellule Entity d’une seule ligne de texte.
- Le soulignement seul dans la rangée d’un tableau.

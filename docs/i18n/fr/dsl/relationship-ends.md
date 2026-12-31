# Les extrémités d’une relation

`source` et `target` disent ce qu’une ligne énonce de chacune de ses extrémités, comme UML le fait pour celles d’une association. Le mot-clé prend un rôle facultatif, puis les faits de l’extrémité, dans n’importe quel ordre, tous sur la ligne de texte du mot-clé :

```
import "uml"

model {
  order = uml:class "Order"
  line = uml:class "OrderLine"
  order -[uml:associates]-> line
    source "order" multiplicity "1" composite qualifier "id: UUID"
    target "lines" multiplicity "1..*" navigable
}
```

## Les faits

| Fait               | Ce qu’il dit, et comment il est dessiné                                                                                                                                  |
| ------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `"role"`           | le rôle que joue l’élément de cette extrémité, juste après le mot-clé ; dessiné à côté de l’extrémité                                                                    |
| `multiplicity "…"` | combien il y en a à cette extrémité : `1`, `0..1`, `1..*` ; dessiné à côté de l’extrémité, de l’autre côté de la ligne, ou comme une patte de corbeau sur une ligne `er` |
| `navigable`        | l’autre extrémité atteint celle-ci ; une pointe de flèche ouverte                                                                                                        |
| `not navigable`    | elle ne l’atteint pas ; une croix                                                                                                                                        |
| `composite`        | l’élément de cette extrémité est le tout et possède les parties situées à l’autre ; un losange plein                                                                     |
| `shared`           | l’élément de cette extrémité contient l’autre, qui existe par lui-même ; un losange vide                                                                                 |
| `owned`            | l’extrémité appartient à l’élément situé à l’autre extrémité ; un point                                                                                                  |
| `qualifier "…"`    | une clé qui choisit l’élément de l’autre extrémité ; répétable ; un cadre contre l’élément de cette extrémité                                                            |

### Sur quelle extrémité se place un fait

`composite` et `shared` se placent sur l’extrémité du tout, là où le losange est dessiné, et un qualificateur sur l’extrémité contre laquelle son cadre est dessiné. Le texte dit ce que voit le lecteur. L’importation ou l’exportation d’un outil UML, dont le métamodèle range l’agrégation à l’autre extrémité, fait la conversion.

### Navigabilité

`navigable` a deux écritures parce qu’une extrémité a trois états :

| L’extrémité dit | Dessiné                               |
| --------------- | ------------------------------------- |
| rien            | ce que décide l’apparence de la ligne |
| `navigable`     | une pointe de flèche                  |
| `not navigable` | une croix                             |

`not navigable` est le terme même d’UML pour le troisième état, et `not` n’accepte rien d’autre.

`<->` dessine une pointe de flèche à chaque extrémité et ne dit rien des extrémités. Sur une association, dites avec `navigable` quelle extrémité l’autre atteint.

## Écrire une extrémité

- Une extrémité s’écrit une seule fois, avec tous ses faits.
- Les faits [se terminent avec la ligne du mot-clé](line-ends.md) ; la ligne suivante commence donc toujours une clause ou une instruction à part.
- DiaDraw écrit chaque extrémité qui dit quelque chose sur sa propre ligne sous l’en-tête de la ligne, avec ses faits dans l’ordre du tableau.

Ailleurs, `source` et `target` sont des noms. Une ligne de texte qui commence par l’un d’eux sans être en retrait sous une ligne du modèle commence une déclaration ou une ligne à part (`source = queue "In"`, `target -> db`).

### Avertissements et erreurs

| Écrit                                                               | Ce qui se passe                                                                                                           |
| ------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| Un fait dit deux fois                                               | Un avertissement, et le dernier l’emporte                                                                                 |
| Une extrémité qui ne dit rien, ou un texte vide (`multiplicity ""`) | Un avertissement                                                                                                          |
| Une extrémité écrite deux fois                                      | Un avertissement. Les faits de la seconde clause s’ajoutent, et un fait que disent les deux prend la valeur de la seconde |
| `composite` avec `shared`, ou `navigable` avec `not navigable`      | Une erreur, et le dernier l’emporte                                                                                       |
| Un fait incomplet : `multiplicity` sans son texte, `not` seul       | Une erreur qui montre ce qu’il faut écrire                                                                                |
| Un fait mal orthographié                                            | Une erreur qui montre ce qu’il faut écrire                                                                                |
| Un rôle écrit après les faits                                       | Une erreur qui montre ce qu’il faut écrire                                                                                |
| Un fait sans son extrémité (`a -> b composite`)                     | Une erreur qui montre ce qu’il faut écrire                                                                                |
| `source` ou `target` sur un élément                                 | Une erreur : un élément n’a pas d’extrémités                                                                              |

L’ancien `multiplicity "src" "tgt"` sur une ligne est une erreur qui montre les extrémités à écrire (`source multiplicity "1" target multiplicity "*"`). Ses valeurs sont encore lues : le dessin reste donc en place pendant que vous corrigez le fichier. Modifier une extrémité dans le panneau Properties écrit les deux extrémités à sa place.

## L’apparence d’une extrémité et celle de la ligne

Le losange, la pointe de flèche ou la croix d’une extrémité fait partie de l’apparence de la ligne, comme le dessin de son type. Il l’emporte sur l’apparence du type et sur le thème, mais cède devant les blocs de style qui nomment la ligne : `style pay { startArrow none }` l’enlève donc toujours.

Une extrémité qui ne dit rien de la navigabilité ni de l’agrégation garde la pointe de flèche que lui donne l’apparence de la ligne.

## Les types qui fixent d’avance une extrémité

Le `uml:associates` de la bibliothèque uml est une association, dessinée comme une ligne simple. `uml:composes` et `uml:aggregates` sont des associations dont l’extrémité source a d’avance `composite` ou `shared`. `a -[uml:composes]-> b` dit la même chose que `a -[uml:associates]-> b source composite`.

Les faits propres à une ligne l’emportent sur ceux de son type, avec un avertissement quand l’un d’eux contredit un type d’une bibliothèque intégrée (`-[uml:composes]-> … source shared`). Une bibliothèque déclare les extrémités que fixent ses types dans les `ends` de son manifeste (voir [Les types de relations dans le manifeste](../libraries/relationships.md#extrémités-prédéfinies)).

## Ce que lisent les importations et les exportations

### draw.io

L’importation lit une ligne comme un `uml:associates` avec des extrémités quand elle a :

- un losange ou une croix à une extrémité, ou
- une multiplicité dans un libellé à l’une de ses extrémités et aucune pointe de flèche, sauf une pointe ouverte.

Les étapes numérotées sur les flèches d’un organigramme restent des libellés.

| Sur la ligne draw.io         | L’extrémité dit                                   |
| ---------------------------- | ------------------------------------------------- |
| Un losange plein             | `composite`                                       |
| Un losange vide              | `shared`                                          |
| Une croix                    | `not navigable`                                   |
| Une pointe de flèche ouverte | `navigable`                                       |
| Un libellé à l’extrémité     | la multiplicité de l’extrémité, ou sinon son rôle |

Le libellé propre de la ligne en fait partie quand il se trouve à une extrémité, là où le placent les modèles UML de draw.io.

Les pointes de flèche lues par les extrémités dépendent ensuite d’elles ; les blocs de style de la ligne ne gardent donc que celles qu’aucune extrémité ne lit (une pointe classique, par exemple, écrite explicitement là où draw.io la dessine par défaut).

Une extrémité à laquelle on fait dire plus tard sa navigabilité ou son agrégation, alors que ces blocs y fixent encore une autre pointe ou le remplissage d’un losange, donne un avertissement, car les blocs de la ligne l’emportent.

L’exportation réécrit les extrémités comme des pointes de flèche, par-dessus le style draw.io d’une ligne importée, et comme des libellés aux extrémités.

### PlantUML

L’importation lit les associations d’un diagramme de classes comme l’importation draw.io lit une ligne UML. `*--`, `o--` et `x--` sont des `uml:associates` avec des extrémités, tout comme `-->` et `--` entre des blocs de classe ou avec une multiplicité. Les blocs de classe sont les classes, les objets, les types de données, les énumérations, les signaux et les stéréotypes.

### La palette Entity Relation de draw.io

Sur une page de cette palette, l’importation lit plutôt les pattes de corbeau et les libellés d’extrémité de Chen comme les multiplicités de lignes `er:relates` et `er:participates` (voir [Les diagrammes ER et draw.io](../libraries/er-drawio.md)) :

- pattes de corbeau : `ERmandOne`, `ERone`, `ERzeroToOne`, `ERoneToMany`, `ERzeroToMany`, `ERmany` ;
- libellés d’extrémité de Chen : `1`, `N`, `M`, `(1,1)`.

L’exportation n’écrit pas de libellé pour une multiplicité que dessine déjà sa patte de corbeau, et redessine la patte de corbeau d’une extrémité modifiée depuis.

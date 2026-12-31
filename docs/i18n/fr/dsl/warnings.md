# Avertissements

Un avertissement signale une ligne de texte qui, sinon, ne ferait rien, ou ferait autre chose que ce qu’elle dit. Le diagramme est quand même dessiné. `diadraw check` affiche un avertissement comme ceci :

```text
shop.draw:9:11: warning: Unknown style key "fil"; did you mean fill?
```

[Diagnostics](diagnostics.md) traite des erreurs, et de la façon dont un message donne sa ligne et sa colonne.

## Types et formes

- Un type d’élément inconnu, avec le type que vous vouliez probablement écrire, ou le type qui dessine une forme employée comme type.
- Un type de bibliothèque dont aucun `import` ne déclare l’alias.
- Un type de bibliothèque intégrée que sa bibliothèque n’a pas. L’avertissement montre le plus proche, ou quoi écrire à la place de son type de relation ou de sa forme.
- Un `shape` qui contredit son type.

## Interfaces

- Une ligne `uml:provides` ou `uml:requires` qui se termine sur autre chose qu’une interface.
- Un nom de la liste `provided` ou `required` d’un composant que porte une interface, quand aucune ligne de cette sorte ne relie les deux. L’avertissement montre la ligne à écrire.

[Interfaces fournies et requises](provided-and-required-interfaces.md) donne les règles.

## Clés de style et couleurs

- Une clé de style proche d’une clé connue.
- Une couleur qui n’est ni hexadécimale ni un nom de couleur du web. L’avertissement montre le nom que vous vouliez probablement écrire, le `#` qu’exige l’hexadécimal, ou le nom que précède un `#`.
- Un nom de couleur qui n’est pas en minuscules, dans un bloc.
- Un mot là où une clé de style prend un nombre.
- `1` ou `0` pour une clé qui s’active ou se désactive, dans un bloc.

## Blocs de style

- Une clé qu’une note, un texte, un cadre ou une flèche ne dessine pas.
- Un bloc de style pour un type qu’aucun élément n’a et qui n’est ni intégré, ni déclaré dans le document, ni celui d’une bibliothèque utilisée.
- Un bloc de style pour une étiquette qu’aucun élément n’a.
- Le `side` d’un port qui n’est ni `north`, ni `south`, ni `east`, ni `west`.
- Un `side` dans un bloc pour un élément ou un type qui n’est pas un port.

## Une clause écrite deux fois

Une clause qui porte une seule valeur, écrite deux fois, est un avertissement, et la dernière valide gagne (voir [Une clause écrite deux fois](semantics.md#une-clause-écrite-deux-fois)) :

| Où                                 | Ce qui est écrit deux fois                                                                          |
| ---------------------------------- | --------------------------------------------------------------------------------------------------- |
| Dans une même déclaration          | `description`, `shape`, `style`, `on`, `in` ou une clé `prop`, ou un fait à une seule valeur        |
| Dans un même bloc                  | Une clé                                                                                             |
| Dans une même vue                  | `layout`, `theme`, `notation` ou `autonumber`                                                       |
| Dans une vue, pour un même élément | `pin … at`, `size`, `rotate`, `layout of`, ou `pin … first` ou `last`                               |
| Dans une vue, pour une même ligne  | `route`                                                                                             |
| Pour le modèle                     | Son titre ou sa `description`, dans la même première ligne de `model` ou dans un autre bloc `model` |

## Vues

- La `notation` d’une vue dont aucun `import` ne déclare l’alias, ou que sa bibliothèque n’a pas.
- Une vue avec une portée qui ne peut rien montrer.
- Un élément que nomme `include` et qui se trouve dans un élément que l’`exclude` de la vue laisse de côté.
- Un type ou une étiquette dans `include` quand tout ce qu’il choisit est laissé de côté, et qu’une partie ne l’est qu’à cause de ce qui la contient.

Un `layout of` qui ne déplace rien est aussi un avertissement. Il ne déplace rien :

- Dans une vue dont la disposition n’est pas `layered`.
- Pour la portée de la vue elle-même. L’avertissement montre la ligne `layout` à écrire à la place.
- Pour un élément que la vue ne dessine pas, ou dans lequel elle ne dessine rien.
- Avec un `spacing`, qui est celui de la vue.

Un `pin … first` ou `last` est un avertissement dans une vue dont la disposition n’est pas `layered`, car elle n’a pas de couches, et quand il nomme un élément deux fois. Quand un `tag "…"` dans l’une de deux lignes de ce genre choisit un élément que l’autre épingle aussi, la seconde ligne le dit, et gagne.

Un `tag "…"` dans un `align` ou dans un `pin … first` ou `last` est un avertissement :

- Quand la vue ne dessine rien de ce qu’il choisit.
- Quand il est deux fois sur la ligne de texte, ou que celle-ci a aussi son étiquette sans le type.
- Quand tout ce qu’il choisit est à l’intérieur ou autour des autres éléments d’un `align`.
- Quand il ne laisse qu’un élément à un `align`.
- Quand les étiquettes des lignes de texte de la vue choisissent en tout plus de 100 000 éléments, un élément comptant une fois pour chaque ligne de texte.

## Éléments fermés et boucles

- Un élément fermé avec des enfants (un processus prédéfini) dont aucune vue ne dessine l’intérieur : il n’y a ni `view … of` cet élément, ni vue qui nomme une étape qu’il contient.
- Une ligne entre un `fc:loop` et une étape qu’il contient.

## Importations

- Un fichier importé deux fois par un même fichier.
- Une bibliothèque que deux fichiers utilisent dans deux plages de versions.

## Vues de séquence et scénarios

- Un participant qu’une vue de séquence exclut, ou que son `include` ne choisit pas.
- Un `include` dans une telle vue qui énumère les lignes de vie dans un autre ordre que celui du dessin. L’avertissement montre l’`order` à écrire.
- `autonumber` dans une vue qui ne dessine aucun scénario.

Dans une vue qui dessine son scénario sur les blocs, voici d’autres avertissements :

- `autonumber`, car les messages y sont toujours numérotés.
- Un `connector` ou un `route`.
- Chaque message dont la vue ne dessine pas une extrémité.

## Connecteurs

- Un second `connector` pour une même ligne dans une vue. Le dernier gagne.
- Un `route` pour une ligne que la vue dessine avec des connecteurs.
- Un connecteur au libellé vide, ou dont le libellé est déjà celui de lignes vers d’autres éléments.
- Un connecteur que la vue ne peut pas dessiner.
- Un connecteur sur une ligne qui se termine sur une ligne.

[Connecteurs](connectors.md) donne les règles.

## Les flèches

- Une flèche qui se termine sur un élément que la vue ne dessine pas.
- La même flèche écrite deux fois, ou dans les deux sens, ce qu’un `{ startArrow classic }` dit en une fois.
- Une flèche d’une note vers l’élément à côté duquel elle est placée, car cette ligne est déjà dessinée.
- Une flèche entre un cadre et un élément qu’il entoure, car il n’y a pas de place pour la dessiner.

[Les flèches](decoration-arrows.md) donne les règles.

## Relations

`shape` ou `description` sur une relation est ignoré, avec un avertissement.

## La vérification de la notation

Sur demande, la vérification de la notation ajoute des avertissements pour un élément, une ligne ou une forme qui n’est pas de la bibliothèque dont viennent la plupart des blocs de sa vue. La `notation` d’une vue départage une égalité.

| Où                                           | Comment la lancer                  |
| -------------------------------------------- | ---------------------------------- |
| La ligne de commande                         | `diadraw check --lint`             |
| L’application web et l’application de bureau | **Edit ▸ Check notation**          |
| VS Code                                      | Le réglage `diadraw.checkNotation` |

Elle est désactivée par défaut et ne change rien au dessin. Voir [Vérifier la notation d’une vue](../guide/notation-check.md).

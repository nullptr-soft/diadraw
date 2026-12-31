# Le nom, le libellé et les compartiments d’un type

Quatre clés d’un type disent quel texte montrent ses éléments.

| Clé               | Ce qu’elle fait                                                                       |
| ----------------- | ------------------------------------------------------------------------------------- |
| `hideName: true`  | Dessine ses éléments sans nom, sauf si un nom est écrit                               |
| `kindLabel: true` | Dessine le `label` du type sous les noms de ses éléments                              |
| `stereotype`      | Donne son libellé à une frontière du type, ou se place au-dessus du nom comme mot-clé |
| `compartments`    | Énumère les compartiments que dessinent ses éléments                                  |

## Sans nom

`hideName: true` dessine ses éléments sans nom, sauf si un nom est écrit. Un nœud initial d’`uml` est `begin = uml:initial`, et `begin = uml:initial "Start"` montre Start.

## Le libellé du type sous le nom

`kindLabel: true` dessine le `label` du type dans la ligne des classificateurs, sous les noms de ses éléments et avant leurs classificateurs. Ainsi, `db = gcp:cloudsql "Orders" classifier "PostgreSQL 15"` dessine Orders au-dessus de `[Cloud SQL: PostgreSQL 15]`.

Un élément dont le nom n’est pas écrit (`db = gcp:cloudsql`), ou est le libellé, dessine le libellé une seule fois, comme son nom.

### Quel libellé est dessiné, et qui peut l’enlever

| Pour                                         | Le libellé                                                                          |
| -------------------------------------------- | ----------------------------------------------------------------------------------- |
| Un type de la bibliothèque construit sur lui | Son propre libellé, sauf s’il règle `kindLabel: false`                              |
| Un type du document construit sur lui        | Le libellé du type de la bibliothèque                                               |
| Une notation                                 | Affiché ou non dans son dessin, selon ce que dit la notation                        |
| Les éléments qu’atteint un bloc de style     | Affiché ou non avec tout le texte du type : `style gcp:cloudsql { kindText false }` |

[Le texte du type](../dsl/element-style-keys.md#le-texte-du-type) explique `kindText`.

### Ce que remplace le libellé

Le libellé prend la place du `stereotype` du type à côté du nom écrit d’une frontière. Un bloc avec des lignes de compartiment ne dessine pas de libellé : il indique ses classificateurs comme une classe.

`lib build` avertit pour un type qui dessine son libellé dans trois cas :

- Il a un stéréotype, le sien ou celui de sa base directe.
- Il a des compartiments, les siens ou ceux des types sur lesquels il est construit.
- Il n’a pas de `label` à lui : c’est son identifiant qui serait dessiné, avec une majuscule.

Il avertit de même pour un type qui ne dessine son libellé que dans une notation, quand elle l’active pour ce type ou pour un type sur lequel il est construit.

## Stéréotype

| Le type                          | Comment son `stereotype` est dessiné                                                       |
| -------------------------------- | ------------------------------------------------------------------------------------------ |
| Un type d’une autre bibliothèque | Un élément qui a des enfants se dessine comme une frontière au libellé `Name [stereotype]` |
| Un type d’`uml`                  | Comme son mot-clé, `«device»` au-dessus du nom, avec ou sans enfants                       |

## Compartiments

`compartments` énumère les compartiments que dessinent ses éléments, dans l’ordre. Chacun est un nom (`"slot"`) ou un objet avec ces clés :

| Clé                   | Ce qu’elle dit                                                                                 |
| --------------------- | ---------------------------------------------------------------------------------------------- |
| `name`                | Le mot avec lequel s’écrit une ligne du compartiment : `slot "id = 42"`                        |
| `title`               | L’en-tête du compartiment, en italique : `"extension points"`                                  |
| `keepEmpty: true`     | Dessine le compartiment même sans lignes, comme les attributs d’une classe                     |
| `placement: "corner"` | Le dessine dans un bloc en tirets dans le coin supérieur droit, comme les paramètres de modèle |

Un mot pour lequel le type n’a pas de compartiment est une erreur. Un nom ne peut pas être celui d’une autre clause (`classifier`, `tag`, `on`, …), d’un fait d’extrémité (`composite`, …) ni d’une clé de style (`fill`, …).

Un type a au plus un compartiment en coin, en comptant les types sur lesquels il est construit. Le coin montre seulement les lignes ; `lib build` avertit donc d’un `title` ou d’un `keepEmpty` à cet endroit.

[Écrire les lignes](../dsl/compartments-and-ends.md#écrire-les-lignes), dans le chapitre de la référence du langage sur les compartiments, dit comment un document les écrit.

### Les compartiments du type sur lequel il est construit

Un type prend les compartiments des types de la bibliothèque sur lesquels il est construit, avant les siens, comme un type déclaré. Il peut en énumérer un de nouveau, pour le modifier :

- Le compartiment garde la place que lui a donnée sa base.
- Ce que l’entrée omet reste comme avant, le coin aussi.
- `"title": ""` enlève l’en-tête.
- `keepEmpty: false` cache le compartiment quand il est vide.

`lib build` avertit d’une telle entrée qui ne donne aucune option.

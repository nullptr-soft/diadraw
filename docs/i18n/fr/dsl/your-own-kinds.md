# Vos propres types

Un document déclare un type avec une base, une forme et une apparence, et en déclare des éléments comme de n’importe quel type :

```
kind phase = process {
  shape ellipse
  fill "#fef3c7"
  strokeWidth 2
}

model {
  draft = phase "Draft"
  review = phase "In review"
}
```

| Écrit              | Ce que dit chaque partie                                                                              |
| ------------------ | ----------------------------------------------------------------------------------------------------- |
| `= base`           | Le type dont il est une sorte : intégré, d’une bibliothèque (`acme:service`) ou un autre type déclaré |
| `shape`            | La forme de ses éléments quand ils ne définissent pas leur propre `shape`                             |
| `compartment name` | Un [compartiment](#compartiments) que dessinent ses éléments                                          |
| Toute autre clé    | Une clé de bloc de style, pour [son apparence](#lapparence)                                           |

Un type de relation se déclare de la même façon, sur `relationship` ou sur un autre type de relation : voir [Types de relations](relationship-kinds.md#vos-propres-types).

## La base

Ses éléments se dessinent comme ceux de la base, dans les couleurs que le thème donne à la base, tant que la déclaration ne dit pas autre chose. Sans base, un type se dessine comme un bloc dans les couleurs par défaut du thème.

Un type est construit sur sa base ; un bloc de style ou un sélecteur pour un type choisit donc aussi les types construits sur lui : `style process { … }` et `include process` atteignent les éléments phase. De deux blocs pour des types d’une même chaîne, celui du type le plus proche l’emporte : `style phase` sur `style process`.

## La forme

`shape` prend une forme de base ou `alias:shape` d’une bibliothèque. Un élément définit sa propre forme dans un [bloc `style`](styles-and-themes.md#shape), et le `shape` de n’importe quel bloc l’emporte sur celui du type.

## L’apparence

Les autres clés sont celles d’un bloc de style.

- Elles se dessinent par-dessus le thème, y compris le `style phase { … }` d’un thème.
- Les blocs de style du document se dessinent par-dessus elles.
- Les clés d’un type l’emportent sur celles de sa base.

[Quel style l’emporte](which-style-wins.md) donne l’ordre complet.

## Compartiments

`compartment name` déclare un compartiment que dessinent les éléments du type ; les compartiments suivent l’ordre où ils sont écrits, après ceux de la base (voir [compartiments](compartments-and-ends.md)). Les éléments y ajoutent des lignes avec son nom : `compartment risk` permet d’écrire `req = requirement "Login" risk "high"`.

Il peut avoir un titre entre guillemets et un bloc d’options, comme dans `compartment risk "risks" { keepEmpty true }` : voir [le titre et les options d’un compartiment](compartments-and-ends.md#le-titre-et-les-options-dun-compartiment).

Un élément qui a des lignes de compartiment indique ses classificateurs au-dessus de son nom, comme une classe. Ainsi, un type de bibliothèque qui dessine son libellé sous le nom ne dessine alors plus ce libellé ([`kindLabel`](../libraries/kind-text.md#ce-que-remplace-le-libellé)).

Un type dessiné comme `table` ou `row` n’accepte pas de lignes de compartiment, car ses rangées sont des éléments placés à l’intérieur. Un compartiment sur un tel type donne un avertissement, et une ligne dedans une erreur.

## Ce qui est signalé

| Écrit                                 | Ce qui se passe  |
| ------------------------------------- | ---------------- |
| Le nom d’un type intégré              | Une erreur       |
| Un nom déclaré deux fois              | Une erreur       |
| Une base qui n’est pas un type        | Un avertissement |
| Un type qui est une sorte de lui-même | Une erreur       |

`print` écrit les déclarations après les thèmes et avant les blocs de style. Dans l’application, elles se modifient dans [les propriétés du diagramme](../guide/styles-and-themes.md#vos-propres-types).

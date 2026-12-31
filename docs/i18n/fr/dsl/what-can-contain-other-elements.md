# Ce qui peut contenir d’autres éléments

Le corps d’un élément déclare ce que l’élément contient, mais tous les éléments ne peuvent pas en contenir d’autres : une personne, une décision ou une tâche est une seule chose. C’est son type qui le dit. Déclarer un élément dans le corps d’un élément qui ne peut pas en contenir est une erreur, qui laisse de côté cet élément et ce qui est entre ses propres accolades :

```
model {
  alice = person "Alice" {
    phone = component "Phone"   // error: "alice" (person) can't contain other elements
  }
}
```

## Les types qui ne le peuvent pas

| Type                                                              | Peut-il contenir d’autres éléments ?                                                                   |
| ----------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------ |
| `person`, `decision`, `start`, `end`                              | Non                                                                                                    |
| Un type de bibliothèque dont le manifeste dit `canContain: false` | Non                                                                                                    |
| Un type construit sur l’un de ceux-ci                             | Non, sauf si son propre manifeste dit qu’il le peut. `kind buyer = person { }` ne le peut pas non plus |

[Ce que peuvent contenir les éléments d’un type](../libraries/kind-contents.md#dans-les-bibliothèques-fournies-avec-diadraw) énumère ceux des bibliothèques fournies avec DiaDraw.

## Ce que couvre la règle

- Un port n’est pas contenu : il se trouve sur le bord de son propriétaire. Tout élément sauf un port peut donc avoir des [ports](ports-and-groups.md), même une personne.
- Ce qui vaut pour le corps vaut pour [`in`](belonging-to-groups.md) : un élément ne peut pas être `in` dans un élément qui ne peut pas en contenir d’autres.
- Une ligne ou un scénario écrit dans le corps n’est pas un élément ; il peut donc y rester.
- Les importations écrivent une forme dessinée à l’intérieur d’un tel élément à côté de lui, dans le même conteneur et au même endroit de la page, et nomment ces formes dans un message d’importation.

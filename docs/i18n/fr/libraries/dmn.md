# La bibliothèque dmn

`import "dmn"` donne les types pour les diagrammes d’exigences de décision de DMN : les décisions, ce dont elles ont besoin et les exigences qui les relient. La version 1.0.0 a 7 types, 4 types de relations et un fragment. La logique d’une décision, comme une table de décision, n’est pas dessinée.

```diadraw example
import "dmn"

model {
  quote = dmn:decisionservice "Quote"
  price = dmn:decision "Price" question "What does it cost?" in quote
  discount = dmn:decision "Discount" encapsulated true in quote
  customer = dmn:inputdata "Customer"
  rules = dmn:businessknowledgemodel "Discount rules"
  policy = dmn:knowledgesource "Pricing policy"
  remark = dmn:annotation "Reviewed each year"
  discount -[dmn:information]-> price
  customer -[dmn:information]-> discount
  rules -[dmn:knowledge]-> discount
  policy -[dmn:authority]-> discount
  remark -[dmn:association]-> policy
}

view requirements {
  include *
  layout direction up
}
```

## Tous les types

[Tous les types de la bibliothèque dmn](../../assets/builtin/dmn/diadraw-library.json)

### Tous les types de lignes

[Tous les types de lignes de la bibliothèque dmn](../../assets/builtin/dmn/diadraw-library.json#relationships)

## Types

| Type                     | Ce que c’est, et son dessin                                                                    |
| ------------------------ | ---------------------------------------------------------------------------------------------- |
| `decision`               | Un résultat déterminé à partir de ses données d’entrée : un bloc                               |
| `businessknowledgemodel` | Une logique que des décisions invoquent : un bloc à deux angles coupés                         |
| `decisionservice`        | Des décisions invoquées comme une seule : un bloc arrondi autour de celles qui l’ont dans `in` |
| `inputdata`              | Une information venue de l’extérieur : un bloc aux extrémités arrondies                        |
| `knowledgesource`        | Une politique ou un expert : une page au bord inférieur ondulé                                 |
| `annotation`             | Un commentaire : son texte à côté d’un crochet ouvert                                          |
| `group`                  | Un bloc en tirets autour des éléments qui l’ont dans `in`                                      |

Une décision nomme son service dans `in` et reste dans le modèle, elle peut donc appartenir à plusieurs services ([L’appartenance à des groupes](../dsl/belonging-to-groups.md)).

## Les faits d’une décision

| Fait                | Ce qu’il dit                                                                                 |
| ------------------- | -------------------------------------------------------------------------------------------- |
| `question "…"`      | La question à laquelle répond la décision                                                    |
| `answers "…"`       | Les réponses qu’elle permet, écrites comme dans DMN                                          |
| `encapsulated true` | Son service ne l’utilise qu’en interne. Sans ce fait, la décision est un résultat du service |

Un fait s’écrit avant `in`.

## Les exigences

| Type          | Dessinée comme                               | De quoi vers quoi                                         |
| ------------- | -------------------------------------------- | --------------------------------------------------------- |
| `information` | Pleine, avec une pointe de flèche pleine     | D’une donnée d’entrée ou d’une décision vers une décision |
| `knowledge`   | En tirets, avec une pointe de flèche ouverte | D’un modèle de connaissances métier vers ce qui l’invoque |
| `authority`   | En tirets, terminée par un point plein       | D’une source de connaissances vers ce qu’elle régit       |
| `association` | En pointillé, sans pointe de flèche          | D’une annotation vers ce qu’elle concerne                 |

## Le fragment

« Decision and its requirements » ajoute une décision avec la donnée d’entrée, le modèle de connaissances métier et la source de connaissances dont elle a besoin, et les trois lignes vers elle.

## Importation

L’importation DMN écrit ces types, avec l’identifiant de chaque élément sous la forme `prop "dmn.id"` :

- Les décisions d’un service de décision s’écrivent avec ce service dans `in`, et chacune qui n’est pas l’un de ses résultats reçoit `encapsulated true`.
- La logique d’une décision est abandonnée, et l’importation le signale par une ligne de texte.

DiaDraw n’a pas d’exportation DMN.

[Le code de DiaDraw](../guide/code.md#les-bibliothèques-quun-script-écrit) dit quel script écrit la bibliothèque.

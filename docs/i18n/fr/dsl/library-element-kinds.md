# Types d’éléments des bibliothèques

Une bibliothèque peut ajouter des types d’éléments (les `kinds` de son manifeste, voir [Les types dans le manifeste](../libraries/kinds.md)). Un document les nomme par l’alias de la bibliothèque, comme il nomme ses formes :

```
import "acme-platform@^1" as acme

model {
  orders = acme:service "Orders" classifier "Go"
  events = acme:topic "Order events"
  jobs = acme:queue "Jobs" {
    worker = component "Worker"
  }
  orders -> events "publishes"
}
```

Le type est enregistré tel qu’il est écrit, `acme:topic`, le modèle et le texte écrit le gardent donc. Les types de bibliothèque ont toujours un alias, ils ne se confondent donc jamais avec les types intégrés ni entre eux.

## Comment est dessiné un élément d’un type de bibliothèque

Un élément d’un type de bibliothèque se dessine avec la forme du type (un dessin de la bibliothèque ou une forme de base) et dans les couleurs du type, sauf s’il règle son propre `shape` ou `style`.

Avec des enfants, il se dessine comme une frontière, avec dans le coin le dessin du type, s’il en a un. La frontière porte les classificateurs de l’élément ou, s’il n’en a pas, le stéréotype du type (`Jobs [queue]`), comme les types C4.

Certains types traitent autrement leurs enfants :

| Le type                      | Ses enfants                                                                         |
| ---------------------------- | ----------------------------------------------------------------------------------- |
| Dessiné comme un `looplimit` | L’élément se dessine comme une boucle autour d’eux                                  |
| Fermé                        | Ils sont la définition de l’élément, dessinée seulement dans une vue de cet élément |

Pour un type fermé, voir `*` dans [Vues et sélecteurs](views-and-scenarios.md#vues-et-sélecteurs).

Une vue peut dessiner autrement les types d’une bibliothèque avec `notation`, quand la bibliothèque en propose une (voir [Notations](notations.md)).

## Une forme qui est aussi un type

Une forme de bibliothèque qui dit quel type d’élément elle dessine (son `kind` dans le manifeste) est aussi un type. `db = team:store "Orders"` dessine donc cette forme, comme `db = database "Orders"` avec `style db { shape team:store }`.

Un type de la bibliothèque passe avant une forme du même nom : quand la bibliothèque a aussi un type `store`, `team:store` est ce type.

Les formes de la bibliothèque c4 n’en indiquent aucun : ce sont des apparences (`style db { shape c4:database }`), et les éléments de C4 sont les types intégrés et ceux de la bibliothèque.

## Ce qui est signalé

| Écrit                                                          | Ce qui est signalé                                                                 |
| -------------------------------------------------------------- | ---------------------------------------------------------------------------------- |
| Un type dont aucun `import` ne déclare l’alias                 | Un avertissement de l’analyseur                                                    |
| Un type que la bibliothèque n’a pas                            | Un avertissement sur le type écrit, avec le type le plus proche de la bibliothèque |
| Le type de relation de la bibliothèque sur un élément          | Un avertissement qui dit de l’écrire dans une flèche                               |
| L’une des formes de la bibliothèque qui n’est pas un type      | Un avertissement qui montre comment la dessiner comme une forme                    |
| Un type que la bibliothèque a renommé                          | Une erreur qui montre la nouvelle écriture                                         |
| Un type qui ne sert que de base à d’autres, comme `bpmn:event` | Une erreur qui énumère les types construits sur lui                                |

Pour `er:attribute2`, l’avertissement demande : did you mean `er:attribute`? Un élément d’un type que la bibliothèque n’a pas se dessine comme un bloc dans les couleurs par défaut.

Les types des bibliothèques intégrées sont vérifiés à la lecture du texte, dans tous les éditeurs. Une bibliothèque sur disque est vérifiée là où les bibliothèques sont résolues : par `diadraw check`, `diadraw render` et le serveur de langage. Dans les deux cas, un document avec ces avertissements donne quand même un modèle.

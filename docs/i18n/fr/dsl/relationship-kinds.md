# Types de relations

Le type d’une relation dit ce que signifie la ligne, et c’est lui qui la dessine. Il s’écrit dans le `-[kind]->` :

```
import "uml"

kind weak = relationship { dashed true dashPattern "2 3" }
kind ping = async { stroke "#7c3aed" }

model {
  book -[uml:inherits]-> item
  library -[uml:composes]-> item "catalogue"
  orders ->> billing "order placed"      // -[async]->
  cache -[weak]-> store
  a <-[ping]-> b                         // both ends
}

style relationship uml:inherits { stroke "#999999" }
```

## Écrire le type

| Écrit            | Ce que c’est                                                                         |
| ---------------- | ------------------------------------------------------------------------------------ |
| `a ->> b`        | Le type intégré `async`, dessiné en tirets                                           |
| `a -[kind]-> b`  | N’importe quel type : `async`, un type déclaré ou le `alias:kind` d’une bibliothèque |
| `a <-[kind]-> b` | Le type, avec une pointe de flèche à chaque extrémité                                |

Un type dont la direction est un fait n’accepte pas `<-`. Une association dans les deux sens s’écrit `-[bpmn:association]-> … towards both`, et `<-[bpmn:association]->` donne un avertissement.

`print` écrit `->>` pour `async`, `-[kind]->` pour les autres types et `->` sans type. Les étiquettes restent libres : elles ne remplacent plus la signification d’une ligne.

## Les types des bibliothèques

| Bibliothèque | Types de relations                                                                                                                                                                                                                                                                                               |
| ------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `uml`        | `associates`, `connects`, `inherits`, `realizes`, `substitutes`, `binds`, `composes`, `aggregates`, `depends`, `requires`, `provides`, `imports`, `merges`, `applies`, `deploys`, `manifests`, `flows`, `extension`, `extends`, `includes`, `annotates`, `transition`, `controlflow`, `objectflow`, `interrupts` |
| `bpmn`       | `messageflow`, `association`, `dataassociation`, `conversationlink`                                                                                                                                                                                                                                              |
| `flowchart`  | `transport`, `link`, `deferred`, `jump`, `annotates`                                                                                                                                                                                                                                                             |

Les bibliothèques déclarent les leurs dans les `relationships` de leur manifeste (voir [Les types de relations dans le manifeste](../libraries/relationships.md)).

### Les mots-clés sur les lignes UML

Les dépendances à mot-clé de la bibliothèque uml écrivent leur mot-clé sur la ligne :

| Écrit                                  | Ce que cela dessine                                         |
| -------------------------------------- | ----------------------------------------------------------- |
| `-[uml:imports]->`                     | «import»                                                    |
| `-[uml:includes]->`                    | «include»                                                   |
| `-[uml:deploys]->`                     | «deploy»                                                    |
| `-[uml:merges]-> classifier "deep"`    | «merge, deep» : un `classifier` de la ligne suit le mot-clé |
| `-[uml:depends]-> classifier "access"` | «access», un import privé                                   |

Un mot-clé d’un autre type s’écrit comme un `uml:depends` avec ce classificateur, comme l’est l’import privé. Une arête d’interruption, `uml:interrupts`, porte un éclair en son milieu.

## Vos propres types

`kind name = relationship { … }` déclare un type de relation à part entière. `kind name = async`, `= uml:depends` ou `= weak` le construit sur un autre.

- Les clés sont celles d’un bloc de style de relation, dessinées par-dessus le dessin de la base.
- Un type de relation n’a pas de `shape`.

## Les blocs de style d’un type

Le bloc de style d’un type de relation commence par `relationship` : `style relationship uml:inherits { … }`.

- Le bloc d’un type atteint aussi les types construits sur lui. `style relationship async` change aussi l’apparence de `ping`, mais le bloc propre à `ping` l’emporte.
- Le nom d’une ligne reste un sélecteur simple : `style calls { … }`.

## Avertissements et erreurs

| Écrit                                                                  | Ce qui se passe                                                                              |
| ---------------------------------------------------------------------- | -------------------------------------------------------------------------------------------- |
| Le simple `style async { … }`                                          | Une erreur qui montre l’écriture avec `relationship`                                         |
| Un bloc de style pour un type de relation que la bibliothèque n’a pas  | Un avertissement qui nomme le plus proche                                                    |
| Un type inconnu dans une flèche                                        | Un avertissement                                                                             |
| Un type d’élément dans une flèche                                      | Un avertissement                                                                             |
| Un type de relation sur un élément                                     | Un avertissement                                                                             |
| Le type de relation d’une bibliothèque qui ne l’a pas, dans une flèche | Un avertissement                                                                             |
| Le type d’élément d’une bibliothèque qui ne l’a pas                    | Un avertissement là où il est écrit, avec le type le plus proche que possède la bibliothèque |

[Types d’éléments des bibliothèques](library-element-kinds.md) en dit plus sur cette dernière ligne du tableau.

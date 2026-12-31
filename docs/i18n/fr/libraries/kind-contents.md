# Ce que peuvent contenir les éléments d’un type

Quatre clés d’un type disent ce que contiennent ses éléments, et sur quoi ils se placent.

| Clé                 | Ce qu’elle dit                                                                  |
| ------------------- | ------------------------------------------------------------------------------- |
| `canContain: false` | Ses éléments ne peuvent pas contenir d’autres éléments                          |
| `owns`              | Les seuls types qu’un élément du type peut avoir à l’intérieur                  |
| `closed: true`      | Les enfants d’un élément sont sa définition, dessinée dans une vue de l’élément |
| `on: true`          | Ses éléments se placent sur le bord d’un autre élément                          |

## Types qui ne peuvent pas en contenir d’autres

`canContain: false` dit que ses éléments ne peuvent pas contenir d’autres éléments, comme un acteur ou une décision. Il en résulte trois choses :

- Déclarer un élément à l’intérieur d’un tel élément est une erreur.
- Les importateurs écrivent une forme dessinée à l’intérieur d’un tel élément à côté de celui-ci.
- Le canevas ne dépose rien dans un tel élément.

| `canContain` | Ce qui vaut                                                       |
| ------------ | ----------------------------------------------------------------- |
| Omis         | Le type sur lequel il est construit décide                        |
| `true`       | Le type peut en contenir d’autres, même si sa base ne le peut pas |

`true` ne fait rien pour un type de port, qui ne contient rien : `lib build` en avertit.

Un port se place sur le bord d’un élément et n’est pas contenu dedans. Un élément qui ne peut pas en contenir d’autres peut donc avoir des ports.

### Dans les bibliothèques fournies avec DiaDraw

Parmi les types intégrés, `person`, `decision`, `start`, `end` et `port` ne peuvent pas en contenir d’autres. Dans les bibliothèques, ce sont ceux-ci :

| Bibliothèque | Les types qui ne peuvent pas en contenir d’autres                                                                                                                |
| ------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `uml`        | `actor`, `usecase`, `interface` et 28 autres : voyez sous le tableau                                                                                             |
| `bpmn`       | Événements, branchements, tâches, `callactivity`, données, `message`, `annotation`, `choreographytask`, `callchoreography`, `conversation` et `callconversation` |
| `flowchart`  | Tous les types sauf `loop` et `predefined`                                                                                                                       |
| `cmmn`       | Tâches, `milestone`, écouteurs d’événements, critères et `annotation`                                                                                            |
| `er`         | `category` et `arc`                                                                                                                                              |
| `dmn`        | Tous les types sauf `decisionservice` et `group`                                                                                                                 |

Dans la bibliothèque `uml`, ceux-ci ne le peuvent pas : `actor`, `usecase`, `interface`, `action`, `sendsignal`, `acceptevent`, `accepttime`, `callbehavior`, `association`, `collaborationuse`, `objectnode`, `parameternode`, `expansionnode`, `generalizationset`, `comment` et `constraint`. Les broches non plus, ni les symboles qui commandent un flux ou un état : `initial`, `final`, `fork`, `decision`, `shallowhistory` et autres.

Les services d’`aws` et de `gcp` le peuvent, puisqu’un VPC contient des sous-réseaux et qu’un déploiement tourne dans un service.

## Ce que possède un type

`owns` est une liste de types de la bibliothèque. C’est tout ce qu’un élément du type peut avoir à l’intérieur, et un type construit sur l’un d’eux compte aussi. Tout autre élément déclaré dedans est une erreur qui montre le `in` à écrire à la place.

Le couloir de la bibliothèque `bpmn` a `"owns": ["lane"]`. Un couloir possède ses couloirs enfants ; ses nœuds de flux restent dans le pool et nomment le couloir dans `in`.

Un élément qui nomme un tel groupe dans `in` reçoit un avertissement dans trois cas :

- Il n’est pas déclaré directement dans le propriétaire du groupe.
- Il est dans deux groupes d’un même propriétaire.
- Il est dans un groupe et dans le groupe qui contient celui-ci.

Le langage ne vérifie `owns` que pour les bibliothèques intégrées.

## Types fermés

`closed: true` fait des enfants d’un élément sa définition.

| La vue                                                    | Ce qu’elle dessine                   |
| --------------------------------------------------------- | ------------------------------------ |
| Une vue de tout : `*`, et un type ou une étiquette dedans | L’élément lui-même, sans ses enfants |
| `view … of` l’élément                                     | Ses enfants                          |
| Une vue qui nomme un des enfants                          | Cet enfant                           |

Le processus prédéfini de la bibliothèque `flowchart` est fermé : l’organigramme principal dessine l’appel, et une vue du processus dessine le sous-programme.

## Types qui se placent sur un autre élément

`on: true` dit que ses éléments se placent sur le bord d’un autre élément : `bpmn:boundary … on review`. Deux choses reçoivent un avertissement :

- Un élément du type sans `on`.
- Un élément avec `on` d’un autre type construit sur le même type. L’avertissement dit d’écrire le type dont les éléments se placent sur un bord.

# Dessiner des diagrammes UML sur le canevas

La bibliothèque uml contient les types d’éléments d’UML, des classes et composants aux états, activités et nœuds de déploiement, 55 en tout, ainsi que les types de lignes d’UML. Dans l’application web et dans l’application de bureau, vous les ajoutez, remplissez leurs compartiments et choisissez ce que signifie chaque ligne, dans Add shape et Properties.

```diadraw example
import "uml"

model {
  order = uml:class "Order"
    attribute "id: UUID"
    attribute "total: Money"
    method "place()"
  line = uml:class "OrderLine"
  payable = uml:interface "Payable"
  remark = uml:comment "Totals are in euro"
  order -[uml:composes]-> line
  order -[uml:provides]-> payable
  remark -[uml:annotates]-> order
}

view main {
  include *
}
```

| Pour                                      | Faites ceci                                                             |
| ----------------------------------------- | ----------------------------------------------------------------------- |
| Ajouter un élément                        | Choisissez-le dans **Add shape**, sous **UML**                          |
| Mettre une broche ou un point sur un bord | Sélectionnez l’élément, puis choisissez la broche ou le point           |
| Mettre un élément dans un autre           | Ouvrez le propriétaire avec **Diagram ▸ Open inside**, et ajoutez-le là |
| Remplir les compartiments d’une classe    | Écrivez-les dans **Compartments**, dans Properties                      |
| Choisir ce que signifie une ligne         | Choisissez son **Kind** dans Properties                                 |
| Attacher un commentaire ou une contrainte | Tracez une ligne à partir de lui, et donnez-lui le type `uml:annotates` |

[Les types des bibliothèques intégrées](../dsl/built-in-library-kinds.md#uml) donne la liste des types, et [Ce que dessinent les bibliothèques intégrées](../dsl/library-drawings.md#uml) dit ce que chacun dessine.

## Ajouter un élément UML

**Add shape** présente la bibliothèque sous **UML**, en huit groupes. [Ajouter un symbole](flowcharts.md#ajouter-un-symbole) décrit la liste elle-même.

| Groupe        | Types                                                                                                                                                                                                                                                                                                  |
| ------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Classifiers   | Classe, objet, interface, type de données, énumération, signal, composant, partie, association n-aire, collaboration et son utilisation                                                                                                                                                                |
| Use cases     | Cas d’utilisation, acteur                                                                                                                                                                                                                                                                              |
| States        | État, région, historique superficiel et profond, points d’entrée et de sortie, jonction, terminaison                                                                                                                                                                                                   |
| Control nodes | Nœuds initial et final, bifurcation, union, décision, fusion, fin de flux                                                                                                                                                                                                                              |
| Packages      | Paquetage, modèle, profil, stéréotype                                                                                                                                                                                                                                                                  |
| Annotation    | Commentaire, contrainte, ensemble de généralisations                                                                                                                                                                                                                                                   |
| Deployment    | Nœud, appareil, environnement d’exécution, artefact, spécification de déploiement                                                                                                                                                                                                                      |
| Activities    | Activité, action, appel de comportement, actions d’envoi de signal, d’acceptation d’événement et d’événement temporel, nœuds d’objet et de paramètre d’activité, broches d’entrée et de sortie, partition d’activité, région interruptible, nœud d’activité structurée, région d’expansion et son nœud |

Cliquez sur l’un d’eux pour l’ajouter. Le premier apporte `import "uml"` avec lui, et Undo retire les deux, en deux étapes :

```
import "uml"

model {
  enumeration1 = uml:enumeration "New enumeration"
}
```

| Le type                                                                                    | Comment s’appelle le nouvel élément                      |
| ------------------------------------------------------------------------------------------ | -------------------------------------------------------- |
| La plupart des types                                                                       | Comme son type : « New accept event action »             |
| Un type qui ne dessine pas de nom : un nœud initial ou final, une bifurcation ou une union | Rien : `initial1 = uml:initial` ne dessine que son point |

Un document qui importe la bibliothèque sous un nom à lui le garde : avec `import "uml" as u`, une nouvelle classe est `u:class`.

## Broches, points d’entrée et points de sortie

Une broche, un point d’entrée ou un point de sortie se place sur le bord d’un élément. Sélectionnez donc d’abord l’action ou l’état, puis choisissez la broche ou le point. Il se place sur l’élément sélectionné :

```
pay = uml:action "Pay" {
  inputpin1 = uml:inputpin "New input pin"
}
```

Si rien n’est sélectionné, rien n’est ajouté, et l’application vous demande de sélectionner l’élément.

## Des éléments dans un autre

Pour mettre un élément dans un autre, comme un état dans une région ou une action dans une activité :

1. Sélectionnez le propriétaire.
2. Choisissez **Diagram ▸ Open inside**. Le canevas montre la vue du propriétaire.
3. Ajoutez-y l’élément avec **Add shape**.

[Des étapes dans une boucle](flowcharts.md#des-étapes-dans-une-boucle-ou-un-processus-prédéfini) en dit plus sur cette vue. Les points d’entrée et de sortie d’un état se trouvent sur le bord à l’intérieur duquel vous êtes, la vue de cet état ne les dessine donc pas.

## Types et compartiments

Tous trois sont des champs de [Properties](panels.md#le-panneau-properties) :

| Pour changer                               | Sélectionnez | Le champ                            |
| ------------------------------------------ | ------------ | ----------------------------------- |
| Le type d’un élément                       | L’élément    | **Kind**, sous **General**          |
| Les attributs et les méthodes d’une classe | La classe    | **Compartments**, sous **Advanced** |
| Le type d’une ligne                        | La ligne     | **Kind**, sous **Advanced**         |

Dans **Compartments**, chaque ligne de texte est une ligne d’un compartiment et commence par le mot de ce compartiment :

| Dans Compartments    | Ce qui est écrit       |
| -------------------- | ---------------------- |
| `attribute id: UUID` | `attribute "id: UUID"` |
| `method place()`     | `method "place()"`     |
| `provided IOrders`   | `provided "IOrders"`   |

Un composant accepte `provided` et `required`, les noms des interfaces qu’il fournit et dont il a besoin. [Compartiments](../dsl/compartments-and-ends.md#les-compartiments-dun-type) donne les mots de chaque type. Un nom que porte aussi une ligne vers une interface n’est dessiné qu’une fois, sous forme de boule ou de réceptacle, et suit l’interface quand vous la renommez.

Le **Kind** d’une ligne propose les 25 types de lignes de la bibliothèque, dont `uml:inherits`, `uml:includes` et `uml:transition`.

## Lignes vers une interface

Une ligne que vous tracez entre une interface et une classe, un composant ou un autre élément qui peut la fournir s’écrit comme si cet élément la fournissait :

```
order -[uml:provides]-> payable
```

**Diagram ▸ Add provided interface** et **Add required interface** ajoutent l’interface et sa ligne en une seule étape. [Extrémités et ports](relationships.md#extrémités-et-ports) explique le reste.

Pour montrer les interfaces d’un composant sous forme de listes dans son bloc au lieu de boules et de réceptacles, réglez [**This view's notation**](themes.md#la-notation-de-cette-vue) sur `uml:interfacelists`. Une interface qui dit plus que son nom, par exemple parce qu’elle a des opérations ou qu’un port la fournit, [reste dessinée](../dsl/provided-and-required-interfaces.md#une-interface-qui-reste-dessinée).

## Attacher un commentaire ou une contrainte

Tracez une ligne du commentaire ou de la contrainte vers ce dont il parle. Réglez ensuite le **Kind** de la ligne sur `uml:annotates`, qui la dessine en tirets et sans pointe de flèche :

```
remark -[uml:annotates]-> order
```

# Interfaces fournies et requises

UML dessine une interface que fournit un élément ou un port comme une boule (une sucette) sur une ligne qui en part, et une interface qu’il requiert comme un réceptacle (un demi-cercle). Là où un élément obtient l’interface d’un autre, il dessine une boule dans un réceptacle. DiaDraw les dessine d’après les lignes vers une `uml:interface` :

```
import "uml"

model {
  shop = component "Shop" {
    pay = port
  }
  billing = component "Billing" {
    api = port
  }
  ipayment = uml:interface "IPayment"
  billing.api -[uml:provides]-> ipayment   // a ball on Billing's port
  shop.pay -[uml:requires]-> ipayment      // a socket on Shop's port, round that ball
}
```

Pour seulement énumérer leurs noms dans le bloc du composant, écrivez [`provided` et `required`](compartments-and-ends.md#les-interfaces-dun-composant). Pour dessiner les lignes elles-mêmes sous forme de telles listes, choisissez une [notation](#les-interfaces-sous-forme-de-listes) pour la vue.

## Ce qui est dessiné

| Les lignes qui se terminent à l’interface | Elle est dessinée comme      |
| ----------------------------------------- | ---------------------------- |
| Seulement des lignes `uml:provides`       | Une boule                    |
| Seulement des lignes `uml:requires`       | Un réceptacle                |
| Les deux                                  | Une boule dans un réceptacle |

L’interface est un seul symbole dans une vue ; ceux qui la fournissent et ceux qui la requièrent s’y rejoignent donc, comme sur le dessin commun de la boule et du réceptacle d’UML. Les deux lignes sont simples, et une ligne qui requiert se termine sur le réceptacle.

- Un réceptacle s’ouvre du côté opposé à la ligne qui requiert l’interface.
- Les lignes qui arrivent d’un même côté partagent un réceptacle. Celles d’un autre côté y ont le leur.
- Le nom reste un texte simple, sous le symbole, ou au-dessus ou à côté quand une ligne arrive par le bas.
- Les dispositions automatiques disposent une ligne qui requiert à partir de l’interface. Une boule dans un réceptacle se place donc entre l’élément qui la fournit et celui qui la requiert.

### Un nom qui est aussi écrit

Un composant peut aussi [énumérer le nom](compartments-and-ends.md#les-interfaces-dun-composant) d’une interface à laquelle une ligne le relie. C’est la même interface ; elle est donc dessinée une seule fois :

```
import "uml"

model {
  shop = uml:component "Shop"
    provided "IOrders"    // drawn as the ball below
    provided "IAdmin"     // a row in Shop's box
  orders = uml:interface "IOrders"
  shop -[uml:provides]-> orders
}
```

| Dans une vue qui dessine                                 | Le nom est                       |
| -------------------------------------------------------- | -------------------------------- |
| L’interface et la ligne                                  | L’interface, sans ligne de texte |
| La ligne comme une ligne de texte (`uml:interfacelists`) | Une ligne de texte               |
| Ni l’une ni l’autre, car elle laisse l’interface de côté | Une ligne de texte               |

- Une ligne partant d’un port du composant compte comme celle du composant. Une ligne partant d’un autre composant situé à l’intérieur, non.
- `provided` va seulement avec les lignes `uml:provides`, et `required` avec les lignes `uml:requires`.

#### Les noms sans ligne

| Le nom dans la liste                                                     | Ce qui se passe                                                            |
| ------------------------------------------------------------------------ | -------------------------------------------------------------------------- |
| Aucune interface ne le porte                                             | Ce n’est que du texte                                                      |
| Une interface le porte, et aucune ligne de cette sorte ne relie les deux | Un avertissement, qui montre la ligne à écrire                             |
| Plusieurs interfaces le portent                                          | Aucun avertissement, dès qu’une ligne de cette sorte va vers l’une d’elles |

Une liste dans un [fichier importé](models-in-several-files.md) est comparée aux interfaces que ce fichier contient ou importe.

#### Renommer l’interface

Une liste suit les lignes de sa propre sorte : `provided` celles de `uml:provides`, `required` celles de `uml:requires`.

| Où vous la renommez | Les listes qui la nomment                                                                                             |
| ------------------- | --------------------------------------------------------------------------------------------------------------------- |
| Dans l’application  | Celles des composants qu’une telle ligne lui relie changent aussi. Une seule annulation rétablit le nom et les listes |
| Dans le texte       | Modifiez-les vous-même : aucun avertissement ne trouve un nom que plus aucune interface ne porte                      |

Une liste d’un fichier importé reste telle quelle quand une interface du fichier qui l’importe change de nom. Modifiez-la dans son propre fichier.

### Une interface dessinée comme un bloc

Une interface qui a des attributs ou des opérations est plutôt un bloc qui les contient. Celle à laquelle on donne un autre `shape` est dessinée avec cette forme. Les lignes vers l’une ou l’autre sont dessinées comme UML les dessine vers un bloc :

| Ligne                  | Dessinée comme                                                |
| ---------------------- | ------------------------------------------------------------- |
| Une ligne qui fournit  | Une réalisation : en tirets, avec un triangle vide            |
| Une ligne qui requiert | Une dépendance : en tirets, avec une pointe de flèche ouverte |

### Changer l’apparence

Ces apparences l’emportent sur les types de ligne de la bibliothèque uml, mais cèdent devant les clés propres d’un type déclaré et les blocs de style. `kind uses = uml:requires { dashed true }`, `style relationship uml:requires { … }` et le bloc propre d’une ligne les changent donc toujours.

### Une ligne qui se termine ailleurs

Une ligne `uml:provides` ou `uml:requires` qui se termine sur autre chose qu’une interface donne un avertissement : elle n’a ni boule ni réceptacle où se terminer. Une interface est le type de la bibliothèque ou un type déclaré sur lui, et une ligne n’en est pas une.

### Dans le SVG

La boule appartient à l’interface, tout comme un réceptacle seul. Un réceptacle autour d’une boule appartient à la ligne qui requiert (classe `dd-socket`, dans le groupe de la ligne) ; un clic dessus choisit donc la ligne.

## Les interfaces sous forme de listes

UML dessine aussi les interfaces d’un composant comme deux listes dans son bloc. `notation uml:interfacelists` dessine une vue de cette façon, d’après les mêmes lignes :

```
import "uml"

model {
  shop = uml:component "Shop"
  billing = uml:component "Billing"
  ipayment = uml:interface "IPayment"
  billing -[uml:provides]-> ipayment
  shop -[uml:requires]-> ipayment
}

view lists {
  include *
  notation uml:interfacelists   // Billing lists IPayment as provided, Shop as required
}
```

L’interface et ses lignes ne sont pas dessinées. Chaque composant a une ligne de texte qui porte le nom de l’interface, sous « provided interfaces » ou « required interfaces ». Les noms [écrits dans le composant](compartments-and-ends.md#les-interfaces-dun-composant) viennent en premier, et un nom n’apparaît qu’une fois.

### Une interface qui reste dessinée

Une interface garde sa boule ou son réceptacle, avec toutes ses lignes, quand une ligne de texte laisserait quelque chose de côté :

| Quoi                      | Garde la boule ou le réceptacle quand                                                                                                                                                                                                         |
| ------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| L’interface               | Elle a des attributs, des opérations, un classificateur, une étiquette ou un bloc de style à elle, ou une note, un cadre ou une flèche de la vue la nomme                                                                                     |
| L’endroit où elle est     | Elle est dans un paquetage ou un groupe de la vue où ne se trouve aucun composant qui l’énumère                                                                                                                                               |
| Ce que relient ses lignes | Autre chose qu’un `uml:component` (ou un type construit sur lui) la fournit ou la requiert, comme un port ou une classe, ou bien une autre ligne s’y termine ou en part                                                                       |
| Une ligne vers elle       | La ligne a un libellé, un classificateur, une étiquette, un style, une clause d’extrémité ou une note posée dessus, est dessinée comme un connecteur, ou est dessinée pour quelque chose à l’intérieur du composant que la vue laisse de côté |
| Le composant              | Il contient d’autres éléments et il est dessiné avec une forme [sans place pour les listes](compartments-and-ends.md#avec-des-enfants-dans-la-vue), comme un `frame`                                                                          |

Une interface où aucune ligne ne se termine est dessinée comme une boule, comme dans toute vue.

### Travailler dans une telle vue

- Une indication qui nomme une interface énumérée (`pin ipayment at 200, 0`) n’a rien à placer. Elle reste dans le texte pour le moment où la notation sera retirée.
- **Add provided interface** et **Add required interface** sur un composant ajoutent une ligne de texte. La nouvelle interface s’affiche dans les propriétés, pour que vous la nommiez.
- L’exportation draw.io écrit la vue avec des boules et des réceptacles, et le signale par un message.

## Sur le canevas

| Une ligne dessinée entre une interface et                                                                                 | S’écrit                                |
| ------------------------------------------------------------------------------------------------------------------------- | -------------------------------------- |
| Un port, ou une classe, un composant, une partie, un nœud, un appareil, un environnement d’exécution ou un artefact d’uml | `-[uml:provides]->` depuis cet élément |
| Tout le reste                                                                                                             | Une ligne simple                       |

**Diagram ▸ Add provided interface** et **Add required interface** écrivent une interface et sa ligne, et **Switch interface** fait passer la ligne d’un type à l’autre. Dans VS Code, ce sont les commandes **DiaDraw: Add Provided Interface**, **DiaDraw: Add Required Interface** et **DiaDraw: Switch Provided / Required**.

### Déposer une interface sur une autre

Une interface dessinée comme une boule ou un réceptacle, glissée sur une autre, s’y joint en une seule modification :

1. Les lignes qui fournissent ou requièrent l’interface glissée passent à l’autre. Cela comprend les lignes d’un type déclaré comme `kind uses = uml:requires`.
2. Un composant qui énumère aussi le nom de l’interface glissée énumère à la place celui de l’autre.
3. Une ligne qui en répète une déjà présente mot pour mot, sans nom et sans rien dessus, disparaît.
4. L’interface glissée disparaît aussi, sauf si autre chose la nomme encore ou si elle dit plus que son nom.

Elle reste par exemple quand elle a une description, des étiquettes, un bloc de style, une note ou une indication à côté d’elle, une ligne d’un autre type, ou une autre vue qui l’inclut par son nom.

- Rien ne permet de les séparer de nouveau en les faisant glisser.
- Deux interfaces que la vue dessine comme des boules (toutes deux seulement fournies) ou comme des réceptacles (toutes deux seulement requises) ne se joignent pas, car cela ne relierait rien. Le dépôt déplace simplement l’interface.
- Plusieurs éléments peuvent toujours fournir ou requérir une même interface, en l’écrivant dans le texte ou en faisant glisser l’extrémité d’une ligne.

## draw.io

### Ce que lit l’importation

L’importation draw.io lit la boule (`lollipop`), le réceptacle (`requiredInterface`) et la boule dans un réceptacle (`providedRequiredInterface`) de draw.io comme une `uml:interface`.

| Une ligne simple entre un élément et | Est lue comme                                                                                                                                                             |
| ------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Une boule                            | `uml:provides`                                                                                                                                                            |
| Un réceptacle                        | `uml:requires`                                                                                                                                                            |
| Une boule dans un réceptacle         | `uml:provides` du côté de la boule, et `uml:requires` du côté du réceptacle ou en face, selon la façon dont les orientent la `direction` et les retournements de la forme |

Une ligne avec des pointes de flèche, en tirets ou avec un «keyword» dit plutôt par là ce qu’elle est. Dans tous les cas, la ligne part de l’élément. Un réceptacle seul, dessiné dans la moitié du cadre qui entoure la boule à laquelle il est destiné, est épinglé comme ce cadre entier.

Une ligne peut aussi porter elle-même la marque, un réceptacle (`halfCircle`) ou une boule vide (`oval`) à son extrémité :

| La ligne se termine sur               | Comment la marque est lue                                                                                                                                 |
| ------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Une interface                         | `uml:requires` ou `uml:provides`. Sur une forme de boule ou de réceptacle, la marque ne dit que cela, et n’est pas conservée dans l’apparence de la ligne |
| Autre chose, comme une ellipse simple | Rien : la marque reste l’apparence de la ligne                                                                                                            |

Sur une page UML qui a un composant, un petit cercle (au plus 20 × 20) peut être une interface dessinée à la main, comme le font les modèles de composants de draw.io. C’en est une quand une ligne portant une telle marque s’y termine, ou quand il est coloré et qu’une ligne simple et continue s’y termine.

Un tel cercle est lui aussi une `uml:interface`, et une ligne simple vers lui est un `uml:provides`.

### Ce qu’écrit l’exportation

| Une interface dessinée comme | Redevient                   |
| ---------------------------- | --------------------------- |
| Une boule                    | `lollipop`, sans bâtonnet   |
| Un réceptacle                | `requiredInterface`         |
| Une boule dans un réceptacle | `providedRequiredInterface` |

Un réceptacle et une boule dans un réceptacle sont orientés vers le côté qu’indiquent la plupart de leurs lignes, car les réceptacles de draw.io ne s’ouvrent que d’un côté.

Les lignes de l’interface sont simples, sauf une ligne que la forme seule ne permettrait pas de relire avec son type : une ligne avec un «keyword», ou vers une boule dans un réceptacle depuis un côté qui se lit comme l’autre type. Une telle ligne se termine par le réceptacle (`halfCircle`) ou la boule vide (`oval`) de draw.io, qui le dit.

Une interface lue d’un cercle dessiné à la main, avec ses propriétés draw.io conservées, redevient ce cercle, et ses lignes retrouvent les extrémités qui y dessinent la boule et le réceptacle.

## Mermaid et PlantUML

| Dans un fichier Mermaid ou PlantUML                                            | Ce que cela devient                  |
| ------------------------------------------------------------------------------ | ------------------------------------ |
| La sucette d’une classe : `Pay ()-- Shop` ou `Shop --() Pay`                   | Une interface que fournit la classe  |
| Le demi-cercle de PlantUML sur une classe : `Pay ))-- Shop` ou `Shop --(( Pay` | Une interface que requiert la classe |

PlantUML dessine chaque sucette comme un symbole à part. Ici, un nom est une seule interface, et une classe déclarée `interface` que nomme une sucette est cette interface.

Dans un diagramme de composants PlantUML, une interface est `() Pay`, ou `interface Pay`, dessinée de la même façon. Une ligne entre un élément et une interface se lit ainsi :

| La ligne                                                     | Ce que cela devient           |
| ------------------------------------------------------------ | ----------------------------- |
| Simple                                                       | L’élément fournit l’interface |
| Se termine par un réceptacle à l’interface, `[Shop] -( Pay`  | L’élément la requiert         |
| Une utilisation en tirets vers l’interface, `[Shop] ..> Pay` | L’élément la requiert         |

La ligne part de l’élément, et un composant `[Shop]` est alors un `uml:component`. Un réceptacle sur toute autre ligne, ou sur une ligne avec des multiplicités, est signalé et laissé de côté.

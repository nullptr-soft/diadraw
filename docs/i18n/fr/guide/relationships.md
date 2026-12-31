# Relations

Une relation est une ligne entre deux éléments : un appel, un flux de données, une dépendance. Vous la déclarez une fois dans le bloc `model`, et chaque vue qui montre les deux extrémités la dessine.

```diadraw example
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db  = container "Orders DB"
    web -> db "writes" classifier "SQL"
  }
  customer -> shop.web "places order"
}

view main {
  include customer shop.web shop.db
}
```

Après la cible viennent un libellé facultatif et, au choix, un ou plusieurs de `classifier`, `tag`, `style` et `prop`, comme sur les éléments. Le libellé et les classificateurs sont ce que le diagramme montre sur la ligne.

Dans l’application web et dans l’application de bureau, le canevas écrit le même texte pour vous :

| Pour                                     | Faites ceci                                                                                 | Ce qui est écrit      |
| ---------------------------------------- | ------------------------------------------------------------------------------------------- | --------------------- |
| Tracer une ligne                         | Faites glisser la poignée ronde à droite d’un élément sélectionné jusque sur un autre       | `web -> db`           |
| La tracer sans glissement                | Choisissez **Connect** dans la barre près de la sélection, puis cliquez sur l’autre élément | `web -> db`           |
| Lui donner un libellé                    | Sélectionnez la ligne et choisissez **Edit label** dans la barre près d’elle                | `web -> db "writes"`  |
| L’inverser                               | Choisissez **Reverse** dans la même barre                                                   | `db -> web "writes"`  |
| La diriger vers autre chose              | [Faites glisser le cercle de l’une de ses extrémités](reconnecting-lines.md)                | `web -> api "writes"` |
| Lui donner une flèche à chaque extrémité | Choisissez **Both ways** pour **Arrow** dans Properties                                     | `web <-> db "writes"` |

## Les flèches

| Flèche      | Dessinée comme                            | Usage courant                         |
| ----------- | ----------------------------------------- | ------------------------------------- |
| `->`        | Ligne pleine, une pointe de flèche        | Un appel, une requête, une dépendance |
| `->>`       | Ligne en tirets (le type `async`)         | Un flux asynchrone                    |
| `<->`       | Des pointes de flèche aux deux extrémités | Un échange dans les deux sens         |
| `-[kind]->` | Dans la notation de ce type               | Ce que la ligne signifie en UML       |

Le type dans `-[kind]->` dit ce que la ligne signifie et apporte sa notation. Avec la bibliothèque uml, `-[uml:inherits]->` dessine un triangle vide et `-[uml:composes]->` un losange plein.

`->>` est l’abréviation de `-[async]->`, et `<-[kind]->` a des pointes de flèche aux deux extrémités. Voir [Types de relations](../dsl/relationship-kinds.md).

Dans le modèle, `-->` est une erreur : écrivez `->>` pour un flux asynchrone ou `->` pour une flèche ordinaire. Dans un scénario, `-->` est une réponse (voir [Scénarios](../dsl/scenarios.md)).

Dans Properties, le champ **Arrow** d’une ligne sélectionnée la met en **One way** ou en **Both ways**. Il écrit la flèche dans le texte, et le reste de la ligne ne change pas (voir [Les propriétés d’une relation](relationship-properties.md#la-section-general)).

## Extrémités et styles de trait

La flèche donne à une ligne son aspect habituel. Pour tout le reste, comme une flèche ouverte, un losange, des pattes de corbeau, une ligne pointillée, double ou courbe, donnez un style à la relation. Voir [Extrémités et styles de trait](line-styles.md).

## Extrémités et ports

Une extrémité est un élément, écrit comme on le désigne depuis l’endroit où la relation est déclarée : `web` dans `shop { … }`, `shop.web` partout ailleurs.

Un port est un enfant du type `port`, dessiné comme un petit carré sur le bord de son propriétaire. Une ligne vers `api.http` s’attache à ce port :

```diadraw example
model {
  web = container "Web app"
  api = container "API" {
    http = port "HTTP"
  }
  web -> api.http "calls"
}

view main {
  include *
}
```

Un bloc de style met le port sur un côté : `style api.http { side north }` (voir [Ports](../dsl/ports-and-groups.md)).

### Ajouter des ports et des interfaces sur le canevas

Sélectionnez un élément et choisissez une commande dans le menu **Diagram**. Une interface UML s’ajoute à un port de la même façon : sélectionnez d’abord le port.

| Commande                   | Ce qu’elle ajoute                 | Ce qui est écrit                                                                   |
| -------------------------- | --------------------------------- | ---------------------------------------------------------------------------------- |
| **Add port**               | Un port sur l’élément             | `port1 = port "New port"`, dans le corps de l’élément                              |
| **Add provided interface** | Une boule à côté de l’élément     | `interface1 = uml:interface "New interface"` et `api -[uml:provides]-> interface1` |
| **Add required interface** | Un réceptacle à côté de l’élément | La même chose, avec `uml:requires`                                                 |

**Add port** se trouve aussi dans le menu du clic droit et sous **⋯** à côté de la sélection. Ce que vous avez ajouté est sélectionné : vous pouvez donc le renommer aussitôt dans Properties.

Pour un port :

- Videz son libellé, sur le canevas ou dans Properties, pour un port sans nom (`port1 = port ""`).
- Un port ne contient rien : on ne peut donc pas lui donner de ports.
- **Side**, dans Properties, est le côté de son propriétaire où il se trouve.
- **From its line**, le premier choix de **Side**, laisse sa première ligne décider. Un port sans ligne se trouve du côté ouest.

Pour une interface :

- Elle est écrite à côté de l’élément, ou à côté du propriétaire du port, avec sa ligne.
- Le document reçoit `import "uml"` s’il n’avait pas encore la bibliothèque uml.
- Pour changer une boule en réceptacle ou l’inverse, sélectionnez sa ligne et choisissez **Diagram ▸ Switch interface**.

Une ligne que vous tracez vous-même entre une interface et un autre élément s’écrit selon ce qu’est cet élément :

| L’autre extrémité                                                                                                         | La ligne s’écrit comme                                                            |
| ------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------- |
| Un port, ou une classe, un composant, une partie, un nœud, un appareil, un environnement d’exécution ou un artefact d’uml | L’interface fournie par cet élément                                               |
| Toute autre chose, comme un `component` de C4 ou un commentaire                                                           | Une ligne ordinaire. Utilisez les commandes du menu pour lui donner une interface |

Voir [Interfaces fournies et requises](../dsl/provided-and-required-interfaces.md).

### Joindre un réceptacle à une boule

Faites glisser l’interface du réceptacle sur celle de la boule, ou la boule sur le réceptacle, et relâchez. Pendant le glissement, la cible est entourée d’un contour, avec **join** et son nom. Les deux sont ensuite dessinées comme une seule boule dans un réceptacle.

C’est une seule modification du texte :

| Quoi                                                                  | Ce qui lui arrive                                              |
| --------------------------------------------------------------------- | -------------------------------------------------------------- |
| Les lignes qui fournissent ou requièrent l’interface déplacée         | Elles passent à l’autre interface                              |
| Une ligne déplacée qui en répète mot pour mot une autre déjà présente | Elle disparaît si elle n’a pas de nom et ne porte rien         |
| L’interface déplacée                                                  | Elle disparaît aussi, sauf si quelque chose en a encore besoin |

Une ligne compte aussi comme fournissant ou requérant quand c’est par un type déclaré, comme `kind uses = uml:requires`.

L’interface déplacée reste dans le texte dans deux cas :

- Elle dit plus que son nom : une description, des étiquettes ou un bloc de style.
- Autre chose la nomme encore : une note ou une indication près d’elle, une ligne d’un autre type, ou une autre vue qui l’inclut par son nom.

Une ligne entre les deux mêmes éléments peut recevoir un nouvel identifiant dérivé (`shop->pay#2`). On ne peut pas séparer de nouveau les deux par un glissement, car une interface est un seul symbole. Undo les rétablit, et on peut diriger une ligne vers une autre interface en faisant glisser son extrémité.

## Rebrancher une ligne

Pour diriger une ligne vers un autre élément, un autre port ou une autre ligne, sélectionnez-la et faites-y glisser le petit cercle de l’une de ses extrémités. Le texte ne change que là où cette extrémité est écrite. [Rebrancher des lignes](reconnecting-lines.md) donne les étapes, où peut aller une extrémité et comment la nouvelle s’écrit.

## Terminer une ligne sur une ligne

Une dépendance sur une association, ou une vérification sur un appel, se termine sur une ligne et non sur un élément. Relâchez l’extrémité sur cette ligne, et le texte la désigne par le nom de la ligne : `audit -> calls`. Voir [Terminer une ligne sur une ligne](reconnecting-lines.md#terminer-une-ligne-sur-une-ligne).

## Dessiner une ligne sous forme de connecteurs

Une ligne longue, ou qui traverse tout le diagramme, peut se dessiner comme une paire de petits cercles avec un libellé. L’un est à la source, avec une courte ligne vers lui, et l’autre à la cible, avec une courte ligne qui en part.

1. Sélectionnez la ligne et choisissez **Diagram ▸ Draw connectors…**.
2. Tapez le libellé commun aux deux cercles, comme `A`. L’application en propose un qu’aucun autre connecteur de la vue ne porte.

La vue reçoit `connector "A" a -> b`. Le `route` que la ligne y avait disparaît, car les connecteurs n’ont pas de points de pli.

| Pour                                         | Faites ceci                                                     |
| -------------------------------------------- | --------------------------------------------------------------- |
| Changer le libellé                           | Choisissez de nouveau **Draw connectors…** et tapez-en un autre |
| La dessiner de nouveau comme une seule ligne | Choisissez de nouveau **Draw connectors…** et videz le libellé  |

Les connecteurs appartiennent à la vue : la ligne reste telle quelle dans le modèle et dans toutes les autres vues. Une vue de séquence dessine des étapes, pas des lignes, et ne dessine donc pas de connecteurs. Voir [Connecteurs](../dsl/connectors.md).

## Les identifiants des relations

Chaque relation a un identifiant. Vous ne le voyez jamais sur le diagramme, mais un `route`, le canevas et le SVG exporté s’en servent pour désigner une ligne précise.

| La ligne               | Son identifiant                                          |
| ---------------------- | -------------------------------------------------------- |
| `web -> api`, sans nom | `web->api`, tiré de ses extrémités. Il change avec elles |
| `calls = web -> api`   | `calls`, définitivement                                  |

[Identifiants et noms des relations](relationship-ids.md) dit le reste : quand nommer une ligne, comment un `route` la désigne, et ce que le rebranchement fait aux deux.

## Voir aussi

- [Référence du DSL : sémantique](../dsl/semantics.md) pour les règles exactes.
- [Tracés](../dsl/routes.md) pour `route`, et [Diagrammes libres](../dsl/freeform.md) pour les autres indications de disposition.
- [Dessiner à la main dans les vues fixes](fixed-views.md) pour plier des lignes sur le canevas.
- [Rebrancher des lignes](reconnecting-lines.md) pour déplacer l’extrémité d’une ligne sur le canevas.

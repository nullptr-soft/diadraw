# Ce que montre une vue

Une vue dessine une partie des éléments du fichier : ceux que choisit sa ligne `include`, sans ceux que retire sa ligne `exclude` ([la référence](../dsl/views-and-scenarios.md#vues-et-sélecteurs)). Cette vue montre tout sauf `mail` :

```diadraw example
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db = database "Orders"
  }
  mail = system "Mail"
  customer -> shop.web "orders"
  shop.web -> shop.db "writes"
  shop.web -> mail "sends"
}

view checkout {
  include *
  exclude mail
}
```

Le panneau Properties écrit ces deux lignes, tout comme le canevas quand vous ajoutez une forme à une vue ou l’en retirez.

## Choisir ce qu’elle montre

Cliquez sur une partie vide du canevas. Le panneau Properties commence par **View**, au sujet de la vue que vous regardez :

| Réglage                 | Ce qu’il choisit                                                                                 | Ce qu’il écrit    |
| ----------------------- | ------------------------------------------------------------------------------------------------ | ----------------- |
| **View of**             | Le sujet de la vue : tout le diagramme, un élément qui en contient d’autres, ou un scénario      | Le nom après `of` |
| **Shows**               | Ce qu’il faut en dessiner : tout, ou seulement ce que vous énumérez                              | `include`         |
| **List**                | Les noms, types et étiquettes à dessiner. Présent quand **Shows** est sur **Only these**         | `include`         |
| **Except**              | Ce qu’il faut omettre. Il l’emporte sur **Shows**, et ce que contient un conteneur suit celui-ci | `exclude`         |
| **Number the messages** | Des numéros sur les messages. Présent pour un diagramme de séquence                              | `autonumber`      |

Chacun écrit sa propre ligne et laisse le reste de la vue tel que vous l’avez écrit, et Undo l’annule :

```
view checkout of shop {     // was: view checkout
  include container mail    // Only these: container, mail
  exclude tag "old"         // Except: tag "old"
}
```

### Le champ Shows

Les choix dépendent du sujet de la vue :

| Le sujet de la vue | Premier choix         | Autres choix                            |
| ------------------ | --------------------- | --------------------------------------- |
| Tout le diagramme  | **Everything**        | **Only these**                          |
| Un élément         | **What is inside**    | **With its neighbours**, **Only these** |
| Un scénario        | **Every participant** | **Only these**                          |

**With its neighbours** écrit `include **`, qui dessine le cadre de l’élément et ce vers quoi mènent ses lignes.

### Les listes

**List** et **Except** se remplissent de la même façon :

| Pour                           | Faites ceci                                                                                |
| ------------------------------ | ------------------------------------------------------------------------------------------ |
| Ajouter une entrée             | Tapez un nom, un type ou une étiquette et appuyez sur Entrée, ou choisissez une suggestion |
| En ajouter plusieurs à la fois | Séparez-les par des virgules                                                               |
| Retirer une entrée             | Cliquez sur son ×                                                                          |
| Retirer la dernière entrée     | Appuyez sur Retour arrière dans le champ vide                                              |

Une entrée s’écrit comme dans le texte : `shop.web`, `container`, `tag "old"`, `container tag "old"`.

- Un nom qui ne désigne rien reste dans le champ, et un message dit pourquoi.
- De même pour une autre façon d’écrire ce qui est déjà dans la liste, comme `db` pour `shop.db`.
- Une liste vide ne s’écrit pas. Choisir **Only these** change la vue une fois que vous ajoutez quelque chose.
- Retirer la dernière entrée revient au premier choix de **Shows**.

### Changer le sujet de la vue

**View of** peut changer plus que le nom après `of`. Il fait en sorte que les noms de la vue désignent toujours les mêmes éléments :

- Un nom qui, depuis là, désignerait un autre élément, ou aucun, est réécrit. `web` dans une `view … of shop` devient `shop.web` quand la vue porte sur tout le diagramme.
- Un nom qui ne trouvait rien reste tel quel, et peut maintenant trouver son élément.
- Quand un élément y porte le nom d’une ligne qu’utilisent les tracés de la vue, le changement est refusé avec un message qui nomme les deux.

Un scénario se dessine comme une séquence, et tout le reste en couches. Quand la vue devient celle d’un scénario, ou cesse de l’être, certaines de ses lignes de texte disparaissent :

| Dans la vue                                                                                   | Ce qui se passe                                                                          |
| --------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------- |
| La disposition habituelle de l’ancienne sorte, avec la direction et l’espacement sur sa ligne | Disparaît                                                                                |
| Une disposition d’une autre sorte, comme `layout tree`                                        | Reste                                                                                    |
| `include *`                                                                                   | Disparaît quand la vue devient celle d’un scénario, pour qu’elle montre les participants |
| `autonumber`                                                                                  | Disparaît quand la vue cesse d’être celle d’un scénario                                  |
| Une liste de noms, de types et d’étiquettes                                                   | Reste                                                                                    |

## Ajouter une forme

Tout ce que vous ajoutez va dans le fichier, et la vue que vous regardez le montre : une forme ou un modèle de **Add shape**, un port ou une interface, et ce que vous collez ou dupliquez. Ce que cela change dans la vue dépend de ses lignes de texte :

| La vue                                                 | Ce qu’y change l’ajout d’une forme                   |
| ------------------------------------------------------ | ---------------------------------------------------- |
| Montre tout : `include *`, ou pas de `include` du tout | Rien                                                 |
| Énumère ses éléments                                   | Le nouveau nom se met à la fin de sa ligne `include` |

```
view checkout {
  include customer shop payments   // the main parts
}
```

Ici, `payments` a été ajouté sur le canevas. Les autres vues gardent leurs lignes de texte : une vue qui énumère ses éléments ne montre donc pas la nouvelle forme.

Deux sortes de vues peuvent ne pas montrer ce que vous ajoutez. La forme est dans le fichier malgré tout, et un message dit que la vue ne la montre pas :

- Une vue dont la ligne `exclude` retire la forme, comme `exclude database` pour une base de données. `exclude` l’emporte toujours sur `include` : le canevas la laisse donc telle quelle.
- Un diagramme de séquence sans `include`. Il dessine une ligne de vie pour chaque participant que nomment ses étapes : un nouvel élément apparaît donc une fois qu’une étape le nomme.

## Retirer une forme d’une seule vue

Sélectionnez une ou plusieurs formes et choisissez **Edit ▸ Remove from this view**, ou faites un clic droit dessus et choisissez la même commande. Elles ne quittent que cette vue : le fichier garde les éléments et leurs lignes, et les autres vues aussi. **Delete** retire une forme de tout le fichier.

| Ce qui amène la forme dans la vue       | Ce qu’écrit le retrait                                        |
| --------------------------------------- | ------------------------------------------------------------- |
| Son nom sur la ligne `include`          | Le nom disparaît de la ligne                                  |
| Autre chose, comme `*` ou un type       | Son nom est ajouté à `exclude`                                |
| Les derniers noms de la ligne `include` | Ils restent dans `include` et s’écrivent aussi dans `exclude` |

```
view overview {
  include *
  exclude audit legacy   // removed on the canvas: `legacy` was added to the line
}
```

Une ligne `include` n’est jamais laissée vide, car une vue sans elle montre tout. C’est pourquoi les derniers noms y restent (pour un conteneur, son seul nom) et vont aussi dans `exclude`, ce qui laisse la vue vide.

Un type ou une étiquette dans `include` reste aussi. Quand tout ce qu’il choisit était dans ce que vous avez retiré, un avertissement dit qu’il n’ajoute plus rien.

### Les conteneurs et leurs parties

- Ce que contient un conteneur part avec lui : `exclude shop` omet `shop` et toutes ses parties, ainsi que celles que vous y ajouterez plus tard.
- Ne retirer qu’une partie garde le conteneur. Une ligne de cette partie est alors dessinée jusqu’au conteneur.
- Dans une vue d’un seul élément (`view … of shop`), le nom de cet élément ne retire que son contour. Retirer le contour avec ce qu’il contient nomme chaque partie.

### Ce qui disparaît aussi de la vue

Ce que cette vue dit de la forme disparaît aussi :

- ses lignes `pin`, `size` et `rotate`
- un `pin` qui place une autre forme à côté d’elle
- les tracés de ses lignes
- son nom dans un `align` ou un `order`
- les notes à côté d’elle

Les lignes d’une forme retirée suivent ces règles :

- Une ligne dessinée [sous forme de connecteurs](../dsl/connectors.md) reste tant que l’une de ses extrémités reste, comme un renvoi vers ce que la vue omet.
- On ne peut pas retirer d’une vue une ligne seule : elle est dessinée chaque fois que ses deux extrémités le sont.
- Dans un diagramme de séquence, la ligne de vie part avec les messages qui vont vers elle ou en viennent. Le scénario a toujours ces étapes : un avertissement dit donc que cette vue les omet.

## La faire revenir

Undo remet la forme là où elle était. Plus tard, utilisez les listes sous **View** dans le panneau Properties, ou modifiez le texte :

| Où est le nom de la forme   | Pour faire revenir la forme                                         |
| --------------------------- | ------------------------------------------------------------------- |
| Dans **Except** (`exclude`) | Retirez-le. Cela fait revenir aussi ses parties                     |
| Pas dans **Except**         | Remettez-le dans **List** (`include`), avec les noms de ses parties |

Un nom présent dans les deux listes n’est pas montré, car `exclude` l’emporte. Il en va de même d’une partie d’un conteneur que nomme `exclude` : un avertissement le dit quand `include` nomme la partie.

## L’ordre des vues

La liste des vues au-dessus du canevas et **Diagram ▸ Views** les énumèrent dans l’ordre du texte. La première est celle sur laquelle s’ouvre un diagramme, et celle que dessinent la ligne de commande, le paquet Python et Markdown quand vous ne nommez aucune vue. [Présenter](panels.md#présenter) parcourt les vues dans cet ordre, et les pages d’un fichier draw.io le suivent.

Pour changer cet ordre, choisissez la vue, puis **Move “…” up** ou **Move “…” down** dans l’une ou l’autre liste, ou faites-la glisser à sa place dans la liste au-dessus du canevas, avec la souris. Une ligne montre où elle ira. Dans VS Code, les deux commandes sont dans **Switch View…** et dans la palette de commandes.

Monter `people` dans ce texte :

```diadraw
// Everything there is.
view all {
  include *
}

// Who uses the shop.
view people {
  include person
}
```

donne celui-ci :

```diadraw
// Who uses the shop.
view people {
  include person
}

// Everything there is.
view all {
  include *
}
```

Les commentaires juste au-dessus de la vue la suivent. Une ligne vide après un commentaire sur tout le fichier laisse celui-ci à sa place. Tout le reste ne bouge pas, et chaque vue dessine ce qu’elle dessinait avant.

Un [scénario qu’aucune vue ne dessine](../dsl/scenarios.md#un-scénario-quaucune-vue-ne-dessine) reçoit une vue que le texte n’écrit pas. Elle est énumérée avant les autres et y reste : le diagramme s’ouvre donc sur elle, quelle que soit la première vue du texte. Pour lui donner une place parmi elles, écrivez `view login of login { }` pour le scénario `login`.

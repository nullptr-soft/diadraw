# Aide-mémoire

La partie du langage de DiaDraw dont la plupart des diagrammes ont besoin, sur une page. [La référence du langage](../dsl/README.md) contient le reste, et [Mots-clés](../dsl/keywords.md) énumère tous les mots.

## Un document entier

```diadraw example
style tag "external" { fill "#e5e7eb" stroke "#6b7280" fontColor "#374151" }

model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db = database "Orders DB"
    web -> db "saves orders"
  }
  bank = system "Bank" tag "external"
  customer -> shop.web "buys"
  shop.web ->> bank "charges"
}

view parts of shop {
  include **
  layout direction right
  pin bank below shop.web
}
```

`model` dit une fois ce qui existe. Chaque `view` en choisit une partie, la dispose et la dessine, et un bloc `style` donne une apparence.

`model`, `view`, `style`, `theme` et `import` s’écrivent les uns à côté des autres, dans n’importe quel ordre. Seul `theme` peut aussi se trouver dans une vue.

## Éléments

| Pour                                                | Écrivez                                                                |
| --------------------------------------------------- | ---------------------------------------------------------------------- |
| Déclarer un élément                                 | `shop = system "Shop"` : son nom, son type et son libellé              |
| Dire avec quoi il est construit                     | `web = container "Web app" classifier "React"`                         |
| Mettre des éléments à l’intérieur                   | `shop = system "Shop" { … }`, chacun sur sa propre ligne à l’intérieur |
| Nommer un élément dans un autre                     | `shop.web`                                                             |
| Marquer des éléments pour les styler ou les choisir | `bank = system "Bank" tag "external"`                                  |
| Encadrer des éléments sans les imbriquer            | `group "Build" { … }`                                                  |
| Utiliser un type d’une bibliothèque                 | `import "uml"`, puis `order = uml:class "Order"`                       |
| Couper un libellé en plusieurs lignes               | `"Web\napp"`                                                           |
| Laisser un commentaire                              | `// to the end of the line`, ou `/* … */`                              |

Ces types ne demandent pas d’import : `person`, `system`, `container`, `component`, `database`, `queue`, `process`, `decision`, `start` et `end`.

## Lignes

| Pour                                      | Écrivez                            |
| ----------------------------------------- | ---------------------------------- |
| Relier deux éléments                      | `web -> db`                        |
| Donner un libellé à la ligne              | `web -> db "saves orders"`         |
| Mettre une flèche dans les deux sens      | `web <-> db`                       |
| Montrer un appel asynchrone               | `web ->> bank`, dessinée en tirets |
| Utiliser une ligne d’une bibliothèque     | `book -[uml:inherits]-> item`      |
| Nommer la ligne, pour la styler plus tard | `saves = web -> db "saves orders"` |

## Vues

| Pour                                      | Écrivez                                                                           |
| ----------------------------------------- | --------------------------------------------------------------------------------- |
| Tout dessiner                             | `view all { include * }`, ou aucune vue du tout                                   |
| Dessiner quelques éléments                | `include customer shop`                                                           |
| En laisser un de côté                     | `exclude bank`                                                                    |
| Dessiner ce qui est dans un élément       | `view parts of shop { include * }` : `parts` est le nom de la vue                 |
| Dessiner aussi son contour et ses voisins | `include **` dans cette vue                                                       |
| Disposer de gauche à droite               | `layout direction right`                                                          |
| Choisir une autre disposition             | `layout tree`, `grid`, `radial`, `force`, `fixed`, ou `layered`, celle par défaut |

Chaque instruction d’une vue prend une ligne. [Ce que montre une vue](what-a-view-shows.md) et [Dispositions](layouts.md) en disent plus.

## Placer et annoter

Ces lignes vont dans une vue :

| Pour                                       | Écrivez                                         |
| ------------------------------------------ | ----------------------------------------------- |
| Mettre un bloc à côté d’un autre           | `pin db below web`, ou `right of`               |
| Mettre un bloc en un point                 | `pin db at 200, 80`                             |
| Aligner des blocs                          | `align web db`                                  |
| Changer l’ordre côte à côte                | `order a b c`, pour les blocs d’une même couche |
| Laisser plus de place entre les blocs      | `layout spacing 60`                             |
| Ajouter une note                           | `note "Check the cache" right of web`           |
| Dessiner un cadre autour de quelques blocs | `box "In the cloud" around web db`              |
| Ajouter une légende à l’image              | `legend below db`                               |

## Apparence

| Pour                                  | Écrivez                                |
| ------------------------------------- | -------------------------------------- |
| Styler tous les éléments d’un type    | `style container { fill "#438dd5" }`   |
| Styler d’après une étiquette          | `style tag "external" { dashed true }` |
| Styler un seul élément                | `style shop.web { shape hexagon }`     |
| Styler une ligne nommée               | `style saves { stroke "#b91c1c" }`     |
| Changer toutes les couleurs à la fois | `theme dark`                           |

Les clés les plus utilisées : `fill`, `stroke`, `strokeWidth`, `dashed`, `rounded`, `fontColor`, `fontSize` et `shape`. [Clés de style des éléments](../dsl/element-style-keys.md) les donne toutes.

## Diagrammes de séquence

Les étapes sont un `scenario` dans le modèle, et une vue `of` ce scénario les dessine :

```diadraw example
model {
  user = person "User"
  app = system "App"

  login = scenario "Log in" {
    user -> app "name and password"
    alt "correct" {
      app --> user "home page"
    } else "wrong" {
      app --> user "try again"
    }
  }
}

view login of login {
  autonumber
}
```

`->` est un appel, `-->` une réponse et `->>` un message asynchrone. [Diagrammes de séquence](sequence-diagrams.md) montre les cadres, les notes et les activations.

## Quand quelque chose ne va pas

| Vous voyez                                                | C’est en général                                                             |
| --------------------------------------------------------- | ---------------------------------------------------------------------------- |
| Un avertissement sur un type ou une bibliothèque inconnus | Une faute de frappe dans le type, ou un `import` qui manque                  |
| Une erreur sur la deuxième chose d’une ligne              | Deux instructions sur une ligne : donnez à chacune la sienne                 |
| Une erreur sur `queue = queue "Jobs"`                     | Le nom d’un type utilisé comme nom d’élément : écrivez `jobs = queue "Jobs"` |
| Une erreur sur `shape` ou `fill` dans `model`             | Une apparence écrite sur un élément : mettez-la dans un bloc `style`         |

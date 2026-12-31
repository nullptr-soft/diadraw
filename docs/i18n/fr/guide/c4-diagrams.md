# Diagrammes C4

Le modèle C4 décrit un logiciel à quatre niveaux, des personnes autour d’un système jusqu’à ses composants. Dans DiaDraw, tous les niveaux forment un seul modèle. Un bloc contient ce qui est à l’intérieur, et chaque niveau est une vue.

```diadraw example
model {
  client = person "Customer"
  bank = system "Internet banking" {
    web = container "Web app" classifier "React"
    api = container "API" classifier "Java"
    db = database "Accounts" classifier "PostgreSQL"
  }
  mail = system "E-mail" tag "external"

  client -> bank.web "uses"
  bank.web -> bank.api "calls" classifier "JSON/HTTPS"
  bank.api -> bank.db "reads and writes"
  bank.api -> mail "sends e-mail"
}

view context {
  include client bank mail
}

view containers of bank {
  include **
  layout direction right
}
```

Vous ne dessinez jamais une ligne deux fois. La vue de contexte montre le client relié à la banque, parce que le client est relié à quelque chose à l’intérieur.

## Les blocs

| À dessiner                                | Écrivez                                                                 |
| ----------------------------------------- | ----------------------------------------------------------------------- |
| Une personne                              | `client = person "Customer"`                                            |
| Un système logiciel                       | `bank = system "Internet banking"`                                      |
| Un conteneur                              | `api = container "API" classifier "Java"`, à l’intérieur de son système |
| Un composant                              | `login = component "Sign-in"`, à l’intérieur de son conteneur           |
| Une base de données ou une file d’attente | `db = database "Accounts"`, `jobs = queue "Jobs"`                       |
| Quelque chose d’extérieur à votre système | `tag "external"` après son nom. Il est alors dessiné en gris            |
| À quoi il sert                            | `description "Shows the balance"` après son nom                         |

`classifier` est la technologie. Aucun de ces éléments ne demande de bibliothèque.

## Les vues

| Diagramme C4        | La vue                                                                                             |
| ------------------- | -------------------------------------------------------------------------------------------------- |
| Contexte du système | `view context { include client bank mail }`                                                        |
| Conteneurs          | `view containers of bank { include ** }`                                                           |
| Composants          | `view components of bank.api { include ** }`                                                       |
| Dynamique           | Un [scénario sur des blocs](../dsl/scenarios.md#un-scénario-sur-des-blocs)                         |
| Déploiement         | Les types de [la bibliothèque c4](../libraries/c4.md) : environnements, nœuds et copies en service |

`of bank` dessine l’intérieur de la banque. `include **` ajoute les personnes et les systèmes avec lesquels elle échange, et `include *` les laisse de côté. [Vues](../dsl/views-and-scenarios.md) présente les autres façons de choisir ce que montre une vue.

## Sur le canevas

| Pour                                             | Faites ceci                                                           |
| ------------------------------------------------ | --------------------------------------------------------------------- |
| Ajouter une personne, un système ou un conteneur | **Add shape**. Ils font partie des formes courantes                   |
| Mettre un conteneur dans un système              | Choisissez **Diagram ▸ Open inside** sur le système, et ajoutez-le là |
| Dire quelle technologie il utilise               | Sélectionnez-le, et remplissez **Classifiers** dans Properties        |
| Déplacer un bloc dans un autre                   | Faites-le glisser à l’intérieur. Voir [Déplacer des blocs](moving.md) |
| Passer à une autre vue                           | La liste des vues, au-dessus du canevas                               |

## Ensuite

- **File ▸ Examples… ▸ C4** propose [quatre diagrammes](examples.md#c4) pour commencer.
- Une application dans le navigateur, une application de téléphone et un déploiement ont leurs propres dessins dans [la bibliothèque c4](../libraries/c4.md).
- [Importer et exporter](import-export.md) lit Structurizr et C4-PlantUML.

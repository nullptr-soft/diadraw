# Diagrammes AWS et Google Cloud

Deux bibliothèques dessinent une architecture cloud avec les icônes mêmes de chaque fournisseur : `aws` pour Amazon Web Services et `gcp` pour Google Cloud. Un service est un type, il vous suffit donc d’écrire son nom.

## AWS

```diadraw example
import "aws"

model {
  user = aws:client "Browser"
  cloud = aws:cloud "AWS Cloud" {
    api = aws:apigateway "API"
    orders = aws:lambda "Orders"
    db = aws:dynamodb "Orders"
    files = aws:s3 "Invoices"
  }

  cloud.api -> cloud.orders
  cloud.orders -> cloud.db "saves"
  cloud.orders -> cloud.files
  user -> cloud.api "HTTPS"
}

view shop {
  include *
  layout direction right spacing 130
  theme aws:amazon
}
```

## Google Cloud

```diadraw example
import "gcp"

model {
  shop = gcp:project "shop-prod" {
    web = gcp:cloudrun "Storefront"
    db = gcp:cloudsql "Orders"
    events = gcp:pubsub "Order events"
  }
  warehouse = gcp:bigquery "Analytics"

  shop.web -> shop.db
  shop.web -> shop.events "order placed"
  shop.events -> warehouse
}

view shop {
  include *
  layout direction right spacing 70
  theme gcp:google
}
```

Le nom d’un service se place sous son icône, et un nom long prend de la place : `spacing` écarte les icônes.

## Trouver le nom d’un service

Un type est le nom du service en minuscules, sans espaces et sans « Amazon », « AWS » ni « Google Cloud » devant :

| Service                       | Type                                             |
| ----------------------------- | ------------------------------------------------ |
| AWS Lambda                    | `aws:lambda`                                     |
| Amazon API Gateway            | `aws:apigateway`                                 |
| Amazon Simple Storage Service | `aws:s3`, le nom court que tout le monde utilise |
| Cloud Run                     | `gcp:cloudrun`                                   |
| Google Kubernetes Engine      | `gcp:gke`                                        |

Inutile de les retenir. Saisissez `aws:` ou `gcp:` dans le texte et choisissez dans la liste, ou cherchez dans **Add shape** sur le canevas.

## Les cadres

Un cadre est un bloc qui en contient d’autres :

| Cadre                  | AWS                    | Google Cloud  |
| ---------------------- | ---------------------- | ------------- |
| Tout le cloud          | `aws:cloud`            | `gcp:cloud`   |
| Un compte ou un projet | `aws:account`          | `gcp:project` |
| Une région             | `aws:region`           | `gcp:region`  |
| Une zone               | `aws:availabilityzone` | `gcp:zone`    |
| Un réseau privé        | `aws:vpc`              | `gcp:vpc`     |
| Un sous-réseau public  | `aws:publicsubnet`     | `gcp:subnet`  |
| Un sous-réseau privé   | `aws:privatesubnet`    | `gcp:subnet`  |

## L’apparence

`theme aws:amazon` et `theme gcp:google` donnent aux lignes, au texte et aux cadres l’apparence propre à chaque fournisseur. Sans eux, les icônes restent les mêmes.

## Ensuite

- [La bibliothèque aws](../libraries/aws.md) et [la bibliothèque gcp](../libraries/gcp.md) disent comment se nomme et se dessine chaque service, chaque ressource et chaque cadre.
- [Importer et exporter](import-export.md) récupère des diagrammes cloud de draw.io et de PlantUML.

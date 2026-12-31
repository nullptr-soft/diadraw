# Diagramme für AWS und Google Cloud

Zwei Bibliotheken zeichnen Cloud-Architektur mit den eigenen Symbolen der Anbieter: `aws` für Amazon Web Services und `gcp` für Google Cloud. Ein Dienst ist eine Art, du schreibst also seinen Namen.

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

Der Name eines Dienstes steht unter seinem Symbol, und ein langer braucht Platz: `spacing` rückt die Symbole auseinander.

## Den Namen eines Dienstes finden

Eine Art ist der Name des Dienstes in Kleinbuchstaben, ohne Leerzeichen und ohne „Amazon“, „AWS“ oder „Google Cloud“ davor:

| Dienst                        | Art                                          |
| ----------------------------- | -------------------------------------------- |
| AWS Lambda                    | `aws:lambda`                                 |
| Amazon API Gateway            | `aws:apigateway`                             |
| Amazon Simple Storage Service | `aws:s3`, der kurze Name, den alle verwenden |
| Cloud Run                     | `gcp:cloudrun`                               |
| Google Kubernetes Engine      | `gcp:gke`                                    |

Du musst sie dir nicht merken. Tippe `aws:` oder `gcp:` in den Text und wähle aus der Liste, oder suche in **Add shape** auf der Zeichenfläche.

## Die Rahmen

Ein Rahmen ist ein Kasten, der andere enthält:

| Rahmen                   | AWS                    | Google Cloud  |
| ------------------------ | ---------------------- | ------------- |
| Die ganze Cloud          | `aws:cloud`            | `gcp:cloud`   |
| Ein Konto oder Projekt   | `aws:account`          | `gcp:project` |
| Eine Region              | `aws:region`           | `gcp:region`  |
| Eine Zone                | `aws:availabilityzone` | `gcp:zone`    |
| Ein privates Netzwerk    | `aws:vpc`              | `gcp:vpc`     |
| Ein öffentliches Subnetz | `aws:publicsubnet`     | `gcp:subnet`  |
| Ein privates Subnetz     | `aws:privatesubnet`    | `gcp:subnet`  |

## Das Aussehen

`theme aws:amazon` und `theme gcp:google` geben Linien, Text und Rahmen das Aussehen des jeweiligen Anbieters. Die Symbole sind ohne sie dieselben.

## Weiter

- [Die Bibliothek aws](../libraries/aws.md) und [die Bibliothek gcp](../libraries/gcp.md) sagen, wie jeder Dienst, jede Ressource und jeder Rahmen heißt und gezeichnet wird.
- [Import und Export](import-export.md) übernimmt Cloud-Diagramme aus draw.io und PlantUML.

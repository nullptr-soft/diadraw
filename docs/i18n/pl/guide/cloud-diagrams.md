# Diagramy AWS i Google Cloud

Dwie biblioteki rysują architekturę chmurową ikonami samych dostawców: `aws` dla Amazon Web Services i `gcp` dla Google Cloud. Usługa jest rodzajem, więc piszesz jej nazwę.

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

Nazwa usługi stoi pod ikoną, a długa potrzebuje miejsca: `spacing` rozsuwa ikony.

## Jak znaleźć nazwę usługi

Rodzaj to nazwa usługi małymi literami, bez spacji i bez „Amazon”, „AWS” ani „Google Cloud” na początku:

| Usługa                        | Rodzaj                                         |
| ----------------------------- | ---------------------------------------------- |
| AWS Lambda                    | `aws:lambda`                                   |
| Amazon API Gateway            | `aws:apigateway`                               |
| Amazon Simple Storage Service | `aws:s3`, krótka nazwa, której wszyscy używają |
| Cloud Run                     | `gcp:cloudrun`                                 |
| Google Kubernetes Engine      | `gcp:gke`                                      |

Nie musisz ich pamiętać. Wpisz `aws:` lub `gcp:` w tekście i wybierz z listy albo poszukaj w **Add shape** na płótnie.

## Ramki

Ramka to prostokąt, który mieści inne:

| Ramka             | AWS                    | Google Cloud  |
| ----------------- | ---------------------- | ------------- |
| Cała chmura       | `aws:cloud`            | `gcp:cloud`   |
| Konto lub projekt | `aws:account`          | `gcp:project` |
| Region            | `aws:region`           | `gcp:region`  |
| Strefa            | `aws:availabilityzone` | `gcp:zone`    |
| Sieć prywatna     | `aws:vpc`              | `gcp:vpc`     |
| Podsieć publiczna | `aws:publicsubnet`     | `gcp:subnet`  |
| Podsieć prywatna  | `aws:privatesubnet`    | `gcp:subnet`  |

## Wygląd

`theme aws:amazon` i `theme gcp:google` nadają liniom, tekstowi i ramkom wygląd danego dostawcy. Bez nich ikony są takie same.

## Co dalej

- [Biblioteka aws](../libraries/aws.md) i [biblioteka gcp](../libraries/gcp.md) mówią, jak nazywa się i jak jest rysowana każda usługa, każdy zasób i każda ramka.
- [Import i eksport](import-export.md) wczytuje diagramy chmurowe z draw.io i z PlantUML.

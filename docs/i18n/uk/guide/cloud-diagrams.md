# Діаграми AWS і Google Cloud

Дві бібліотеки малюють хмарну архітектуру іконками самих постачальників: `aws` для Amazon Web Services і `gcp` для Google Cloud. Сервіс — це вид, тож ви пишете його назву.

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

Назва сервісу стоїть під його іконкою, і довгій потрібне місце: `spacing` розсуває іконки.

## Як знайти назву сервісу

Вид — це назва сервісу малими літерами, без пробілів і без «Amazon», «AWS» чи «Google Cloud» на початку:

| Сервіс                        | Вид                                            |
| ----------------------------- | ---------------------------------------------- |
| AWS Lambda                    | `aws:lambda`                                   |
| Amazon API Gateway            | `aws:apigateway`                               |
| Amazon Simple Storage Service | `aws:s3`, коротка назва, якою всі користуються |
| Cloud Run                     | `gcp:cloudrun`                                 |
| Google Kubernetes Engine      | `gcp:gke`                                      |

Запам’ятовувати їх не треба. Введіть `aws:` або `gcp:` у тексті й виберіть зі списку чи пошукайте в **Add shape** на полотні.

## Рамки

Рамка — це блок, що містить інші:

| Рамка                      | AWS                    | Google Cloud  |
| -------------------------- | ---------------------- | ------------- |
| Уся хмара                  | `aws:cloud`            | `gcp:cloud`   |
| Обліковий запис або проєкт | `aws:account`          | `gcp:project` |
| Регіон                     | `aws:region`           | `gcp:region`  |
| Зона                       | `aws:availabilityzone` | `gcp:zone`    |
| Приватна мережа            | `aws:vpc`              | `gcp:vpc`     |
| Публічна підмережа         | `aws:publicsubnet`     | `gcp:subnet`  |
| Приватна підмережа         | `aws:privatesubnet`    | `gcp:subnet`  |

## Вигляд

`theme aws:amazon` і `theme gcp:google` надають лініям, тексту й рамкам вигляду відповідного постачальника. Іконки без них такі самі.

## Що далі

- [Бібліотека aws](../libraries/aws.md) і [бібліотека gcp](../libraries/gcp.md) розповідають, як називається й малюється кожен сервіс, ресурс і рамка.
- [Імпорт та експорт](import-export.md) переносить хмарні діаграми з draw.io та PlantUML.

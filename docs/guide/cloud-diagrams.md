# AWS and Google Cloud diagrams

Two libraries draw cloud architecture with each provider's own icons: `aws` for Amazon Web Services
and `gcp` for Google Cloud. A service is a kind, so you write its name.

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

A service's name stands under its icon, and a long one needs room: `spacing` moves the icons apart.

## Finding a service's name

A kind is the service's name in small letters, with no spaces and without "Amazon", "AWS" or
"Google Cloud" in front:

| Service                       | Kind                                        |
| ----------------------------- | ------------------------------------------- |
| AWS Lambda                    | `aws:lambda`                                |
| Amazon API Gateway            | `aws:apigateway`                            |
| Amazon Simple Storage Service | `aws:s3`, the short name that everyone uses |
| Cloud Run                     | `gcp:cloudrun`                              |
| Google Kubernetes Engine      | `gcp:gke`                                   |

You need not remember them. Type `aws:` or `gcp:` in the text and pick from the list, or search in
**Add shape** on the canvas.

## The frames

A frame is a box that holds others:

| Frame                   | AWS                    | Google Cloud  |
| ----------------------- | ---------------------- | ------------- |
| The whole cloud         | `aws:cloud`            | `gcp:cloud`   |
| An account or a project | `aws:account`          | `gcp:project` |
| A region                | `aws:region`           | `gcp:region`  |
| A zone                  | `aws:availabilityzone` | `gcp:zone`    |
| A private network       | `aws:vpc`              | `gcp:vpc`     |
| A public subnet         | `aws:publicsubnet`     | `gcp:subnet`  |
| A private subnet        | `aws:privatesubnet`    | `gcp:subnet`  |

## The look

`theme aws:amazon` and `theme gcp:google` give the lines, the text and the frames each provider's
own look. The icons are the same without them.

## Next

- [The aws library](../libraries/aws.md) and [the gcp library](../libraries/gcp.md) say how every
  service, resource and frame is named and drawn.
- [Import and export](import-export.md) brings in cloud diagrams from draw.io and from PlantUML.

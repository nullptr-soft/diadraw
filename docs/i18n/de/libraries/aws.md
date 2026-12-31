# Die Bibliothek aws

`import "aws"` gibt dir die Dienste und Ressourcen von AWS als Arten, gezeichnet mit den Architektursymbolen von AWS: `db = aws:dynamodb "Orders"`. Version 1.0.0 hat 302 Dienste, 445 Ressourcen, 13 Gruppen, 21 Formen und ein Design, aus dem Symbolpaket von AWS vom 31. Juli 2026.

```diadraw example
import "aws"

model {
  cloud = aws:cloud "AWS Cloud" {
    eu = aws:region "eu-west-1" {
      vpc = aws:vpc "Shop" {
        az = aws:availabilityzone "eu-west-1a" {
          web = aws:ec2instance "Storefront"
          db = aws:rds "Orders" classifier "MySQL 8"
        }
      }
      backup = aws:backup "Backups"
    }
  }

  cloud.eu.vpc.az.web -> cloud.eu.vpc.az.db "reads and writes"
  cloud.eu.vpc.az.db -> cloud.eu.backup
}

view shop {
  include *
  layout direction right
  theme aws:amazon
}
```

## Alle Arten

Die Arten stehen in den Gruppen, unter denen **Add shape** sie auflistet.

[Alle Arten der Bibliothek aws](../../assets/builtin/aws/diadraw-library.json)

## Dienste

Zu jedem der 302 Dienstsymbole von AWS gibt es eine Art. Ihre ID ist der Name bei AWS in Kleinbuchstaben, ohne Leerzeichen und Satzzeichen und ohne „Amazon“ oder „AWS“ am Anfang: `aws:lambda`, `aws:apigateway`, `aws:cloudfront`, `aws:stepfunctions`.

Wo alle den Kurznamen schreiben, den AWS selbst dem Dienst gibt, ist die ID dieser Name:

| Art              | Name bei AWS                                |
| ---------------- | ------------------------------------------- |
| `aws:s3`         | Amazon Simple Storage Service               |
| `aws:s3glacier`  | Amazon Simple Storage Service Glacier       |
| `aws:ebs`        | Amazon Elastic Block Store                  |
| `aws:sqs`        | Amazon Simple Queue Service                 |
| `aws:sns`        | Amazon Simple Notification Service          |
| `aws:ses`        | Amazon Simple Email Service                 |
| `aws:msk`        | Amazon Managed Streaming for Apache Kafka   |
| `aws:mwaa`       | Amazon Managed Workflows for Apache Airflow |
| `aws:flink`      | Amazon Managed Service for Apache Flink     |
| `aws:ecs`        | Amazon Elastic Container Service            |
| `aws:eks`        | Amazon Elastic Kubernetes Service           |
| `aws:ecr`        | Amazon Elastic Container Registry           |
| `aws:evs`        | Amazon Elastic VMware Service               |
| `aws:iam`        | AWS Identity and Access Management          |
| `aws:kms`        | AWS Key Management Service                  |
| `aws:vpc`        | Amazon Virtual Private Cloud                |
| `aws:elb`        | Elastic Load Balancing                      |
| `aws:dms`        | AWS Database Migration Service              |
| `aws:cli`        | AWS Command Line Interface                  |
| `aws:cdk`        | AWS Cloud Development Kit                   |
| `aws:prometheus` | Amazon Managed Service for Prometheus       |
| `aws:grafana`    | Amazon Managed Grafana                      |

In der App listet **Add shape** die Dienste unter den Kategorien von AWS auf, zum Beispiel Compute und Storage.

## Ressourcen

Es gibt 445 Ressourcensymbole, die etwas Eigenes darstellen, und zu jedem gibt es eine Art. Die ID einer Ressource ist die ID ihres Dienstes und der Name der Ressource, zusammengeschrieben: `aws:ec2instance`, `aws:s3bucket`, `aws:lambdafunction`, `aws:iamrole`.

Drei Regeln decken den Rest ab:

- Die allgemeinen Symbole von AWS sind Ressourcen ohne Dienst: `aws:client`, `aws:internet`, `aws:officebuilding`, `aws:server`.
- Die Ressourcen von IoT Core beginnen nur mit `iot`: `aws:iottopic`, `aws:iotrule`.
- Wo die ID die eines Dienstes wäre, endet sie auf `resource`: `aws:cloudmapresource` ist die Ressource von Cloud Map mit dem Namen Resource.

## Worauf eine Art aufbaut

Jeder Dienst baut auf einer eingebauten Art auf und eine Ressource auf derselben wie ihr Dienst. `include database` und `style container` erreichen sie also, und ein Bucket ist wie S3 eine `database`.

| Aufbauend auf | Dienste und Ressourcen                                                                    |
| ------------- | ----------------------------------------------------------------------------------------- |
| `database`    | 138 Datenspeicher, zum Beispiel RDS, Aurora, DynamoDB, S3, EBS und EFS                    |
| `queue`       | 25 für Nachrichten, zum Beispiel SQS, SNS, MQ, EventBridge, Kinesis und MSK               |
| `container`   | 77, die deinen Code ausführen, zum Beispiel EC2, Lambda, ECS, EKS, Fargate und App Runner |
| `component`   | Die übrigen 507                                                                           |

## Wie eine Art gezeichnet wird

Ein Dienst oder eine Ressource wird als Symbol von AWS gezeichnet, mit dem Namen darunter.

| Was                            | Wie es gezeichnet wird                                       |
| ------------------------------ | ------------------------------------------------------------ |
| Ein Dienst                     | Ein Zeichen auf einer Kachel in der Farbe seiner Kategorie   |
| Eine Ressource                 | Das Symbol von AWS für diese Ressource                       |
| Der Name bei AWS, unter deinem | Vor den Klassifikatoren: Orders über `[Amazon RDS: MySQL 8]` |
| Eine Art ohne Namen            | Der Name bei AWS, einmal: `db = aws:rds` zeichnet Amazon RDS |

Ein Name, der nur die ID des Elements oder den Namen bei AWS wiederholt, zählt als kein Name. Den Klassifikator bestimmst weiterhin du: `classifier "MySQL 8"`. Die Zeile unter dem Namen ist die Beschriftung der Art, die die Seite [Name, Beschriftung und Abschnitte einer Art](kind-text.md#die-beschriftung-der-art-unter-dem-namen) beschreibt.

### Ein anderes Aussehen ist eine Form

Ein Symbol, das etwas zeichnet, wofür es schon eine Art gibt, ist eine Form, die ein Stilblock auswählt. Es gibt 21 davon:

- 11 alternative Symbole von AWS, zum Beispiel `aws:aurorainstancealternate` und `aws:internetalt1`.
- 5 Ressourcensymbole, die einen Dienst noch einmal zeichnen, zum Beispiel `aws:ec2autoscalingresource` und `aws:cloud9resource`.
- Die allgemeinen Symbole Database und Shield: `aws:database` und `aws:shieldresource`.
- 3 Personensymbole: `aws:user`, `aws:users` und `aws:authenticateduser`.

`style db { shape aws:aurorainstancealternate }` gibt einer Aurora-Instanz ihr anderes Aussehen, und `style customers { shape aws:users }` zeichnet eine `person` mit dem Symbol Users von AWS. Eine Form, die als Art geschrieben ist, bekommt eine Warnung, die sagt, was du schreiben musst.

### Ein Dienst, den die Bibliothek nicht aufführt

Für einen solchen Dienst gibt es `aws:service`. Sein Klassifikator benennt ihn, und sein Fakt `category` wählt das Symbol:

```
cache = aws:service "Edge cache" classifier "Amazon Example" category compute
```

`category` nimmt eine der 26 Kategorie-IDs von AWS an, zum Beispiel `compute` oder `databases`. Ohne den Fakt ist die Kategorie `other`, die eine schlichte, für DiaDraw gestaltete Kachel zeichnet.

## Gruppen

Dreizehn Arten bauen auf `group` auf: `aws:cloud`, `aws:region`, `aws:availabilityzone`, `aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`, `aws:autoscalinggroup`, `aws:ec2instancecontents`, `aws:servercontents`, `aws:corporatedatacenter`, `aws:spotfleet` und `aws:iotgreengrassdeployment`.

Jede Gruppe wird so gezeichnet, wie AWS sie zeichnet:

- Ihr Umriss hat die Farbe der Gruppe und rechtwinklige Ecken und ist dort gestrichelt, wo AWS ihn strichelt.
- Das Symbol von AWS für die Gruppe steht in der Ecke oben links. Die Verfügbarkeitszone und die Sicherheitsgruppe haben keines.
- Die beiden Subnetze sind gefüllt.

Eine Gruppe enthält, was in ihr geschrieben ist, und was sie mit `in` nennt. Ein Subnetz, das in seiner VPC geschrieben ist, kann daher auch eine Verfügbarkeitszone in `in` haben.

### Ein Dienst mit Kindern

Ein Dienst mit Kindern wird als Rahmen gezeichnet, wie jedes Element mit Kindern. In der Ecke des Rahmens steht das Symbol des Dienstes. Sein Titel ist der Name, dann der Dienst und seine Klassifikatoren: `Shop [Amazon Virtual Private Cloud]`.

Vier Dienste bekommen die Farbe, die AWS ihrer Gruppe gibt, und einen durchgezogenen Umriss: eine VPC, eine Elastic-Beanstalk-Umgebung, ein Step-Functions-Workflow und ein IoT-Greengrass-Core. Ein Titel, der länger ist als sein Rahmen, ragt darüber hinaus.

Jede andere Gruppierung ist eine einfache `group`.

## Das Design

`theme aws:amazon`, in einer Ansicht oder für das ganze Dokument, zeichnet in den Farben von AWS:

| Was                                                      | Mit diesem Design                                          |
| -------------------------------------------------------- | ---------------------------------------------------------- |
| Linien, ihre Beschriftungen und der Titel eines Rahmens  | Squid Ink von AWS, ein dunkles Blaugrau                    |
| Eine einfache `group`                                    | Die allgemeine Gruppe von AWS: grau, gestrichelt und eckig |
| Jeder andere Rahmen, zum Beispiel ein System mit Kindern | Dasselbe Grau                                              |

## Was die Importe schreiben

### PlantUML

Der PlantUML-Importer liest die Makros von vier Symbolsätzen als diese Arten: `awslib10` und `awslib14` der Standardbibliothek (`awslib` ist `awslib14`), ihr älteres `aws` und aws-icons-for-plantuml, über seine URL `AWSPuml` oder eine lokale Kopie.

| In PlantUML                             | In DiaDraw                                                              |
| --------------------------------------- | ----------------------------------------------------------------------- |
| `Lambda(fn, "Handler")`                 | `fn = aws:lambda "Handler"`                                             |
| `VPCGroup(vpc, "Shop") {`               | Eine `aws:vpc`, die enthält, was darin geschrieben ist                  |
| `AWSCloudGroup(cloud)`                  | Eine `aws:cloud` mit dem Titel AWS Cloud                                |
| `Users(u, "Customers")`                 | Eine `person` mit `style u { shape aws:users }`                         |
| Ein alternatives Symbol                 | Seine Art, mit der alternativen Form                                    |
| `KinesisFirehose`, inzwischen umbenannt | Der heutige Dienst: `aws:datafirehose`                                  |
| `OpsWorks`, inzwischen eingestellt      | `aws:service` mit seiner Kategorie und dem Klassifikator AWS OpsWorks   |
| `Analytics`, ein Kategoriesymbol        | `aws:service` mit dieser Kategorie                                      |
| `EC2C5Instance`                         | `aws:ec2instance` mit `classifier "C5"`                                 |
| `GenericGreenGroup`                     | Eine `group` mit dem Grün von AWS als `stroke`, durchgezogen gezeichnet |
| `GenericGroup`                          | Eine `group` im Grau von AWS, gestrichelt wie die Gruppen               |

Ein drittes Argument ist der Klassifikator, außer wenn es nur den Namen des Dienstes wiederholt.

### Der ältere Satz aws von PlantUML

Der ältere Satz `aws` schreibt seine Makros in Großbuchstaben:

- `LAMBDAFUNCTION(fn, "Handler")` wird als `fn = aws:lambdafunction "Handler"` geschrieben.
- Das große Symbol, `LAMBDAFUNCTION_LARGE`, und der Name mit seiner Kategorie, `MESSAGING_AMAZONPINPOINT`, werden genauso gelesen.
- Was das Makro nach der Beschriftung annimmt, ist der Elementtyp von PlantUML und wird weggelassen.
- Das Symbol einer RDS-Engine ist `aws:rds` mit der Engine als Klassifikator: `MYSQLDBINSTANCE` ergibt `classifier "MySQL"`.

Sechs Makros bedeuten in zwei Dateien des Satzes Verschiedenes: `TOPIC`, `RULE`, `STACK`, `INSTANCES`, `PERMISSIONS` und `LAMBDAFUNCTION`. Was ein solches Makro bedeutet, bestimmt diejenige dieser Dateien, die das Diagramm davor zuletzt eingebunden hat.

Ist keine von beiden eingebunden, sind die sechs das Topic von SNS, die Regel von CloudWatch, der Stack von CloudFormation, die Instanzen von EC2, die Berechtigungen von IAM und die Funktion von Lambda.

### Structurizr

Ein Element mit einem Tag aus einem der drei AWS-Designs von Structurizr, zum Beispiel `Amazon Web Services - Lambda`, wird als diese Art gelesen, und der Tag wird weggelassen. Auch eine Technologie, die nur den Namen des Dienstes wiederholt, wird weggelassen.

- Ein Tag für ein Personensymbol, zum Beispiel `Amazon Web Services - Users`, gibt dem Element die Form von AWS und lässt seine Art, wie sie ist.
- Eine Person mit einem anderen dieser Tags bleibt eine `person` und behält den Tag.
- Eine Instanz bleibt eine Instanz dessen, wovon sie es war.
- Ein Deployment-Knoten, der in `instances` die Zahl seiner Instanzen angibt, bleibt ein `c4:node` und behält den Tag.

### draw.io

Der draw.io-Importer liest die AWS-Symbole, Ressourcenformen und Gruppen von draw.io als diese Arten, aus der Palette aws4 und der alten Palette aws3. Auf einer Seite, die eine dieser Formen zeichnet, werden der Kasten einer Verfügbarkeitszone und der Kasten einer Sicherheitsgruppe als diese Gruppen gelesen und enthalten die darin gezeichneten Kästen.

Der draw.io-Export schreibt die Arten als AWS-Formen von draw.io zurück. Die ganze Zuordnung steht auf der Seite [Die AWS-Formen von draw.io werden als die Arten aws gelesen](../decisions/drawios-aws-shapes-are-read-as-the-aws-kinds.md).

### Die eingestellte Bibliothek plantuml-aws

`plantuml-aws` zeichnete die AWS-Namen von PlantUML als Kästen mit Symbol. Diese Bibliothek hat sie abgelöst, und ein `import "plantuml-aws@…"` bekommt eine Warnung, die sagt, dass du `import "aws"` schreiben sollst.

## Lizenz und Quelle

Die Symbole gehören AWS und sind so, wie AWS sie für Diagramme veröffentlicht. Sie haben keine eigene Lizenz, daher ist die Lizenz der Bibliothek `LicenseRef-AWS-Architecture-Icons`, die die Lizenzprüfung nur für diese Bibliothek erlaubt ([Die zwei Ausnahmen für Anbieter](licences.md#die-zwei-ausnahmen-für-anbieter)). Einzelheiten stehen in `assets/builtin/aws/NOTICE`.

[Der Code von DiaDraw](../guide/code.md#bibliotheken-die-ein-skript-schreibt) sagt, welche Skripte die Bibliothek schreiben.

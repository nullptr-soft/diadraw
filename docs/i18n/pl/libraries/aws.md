# Biblioteka aws

`import "aws"` daje usługi i zasoby AWS jako rodzaje, rysowane ikonami architektury AWS: `db = aws:dynamodb "Orders"`. Wersja 1.0.0 ma 302 usługi, 445 zasobów, 13 grup, 21 kształtów i motyw, z pakietu ikon AWS z 31 lipca 2026.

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

## Wszystkie rodzaje

Rodzaje są w grupach, pod którymi wymienia je **Add shape**.

[Wszystkie rodzaje biblioteki aws](../../assets/builtin/aws/diadraw-library.json)

## Usługi

Każda z 302 ikon usług AWS ma swój rodzaj. Jego identyfikator to nazwa z AWS małymi literami, bez spacji i znaków przestankowych i bez „Amazon” lub „AWS” na początku: `aws:lambda`, `aws:apigateway`, `aws:cloudfront`, `aws:stepfunctions`.

Tam, gdzie wszyscy używają krótkiej nazwy nadanej przez sam AWS, identyfikatorem jest właśnie ona:

| Rodzaj           | Nazwa w AWS                                 |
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

**Add shape** w aplikacji wymienia usługi pod kategoriami AWS, na przykład Compute i Storage.

## Zasoby

Jest 445 ikon zasobów, które przedstawiają coś odrębnego, i każda z nich ma swój rodzaj. Identyfikator zasobu to identyfikator jego usługi i nazwa zasobu zapisane razem: `aws:ec2instance`, `aws:s3bucket`, `aws:lambdafunction`, `aws:iamrole`.

Pozostałe przypadki obejmują trzy reguły:

- Ogólne ikony AWS to zasoby bez usługi: `aws:client`, `aws:internet`, `aws:officebuilding`, `aws:server`.
- Zasoby IoT Core zaczynają się od samego `iot`: `aws:iottopic`, `aws:iotrule`.
- Tam, gdzie identyfikator byłby taki sam jak identyfikator usługi, kończy się on na `resource`: `aws:cloudmapresource` to zasób usługi Cloud Map o nazwie Resource.

## Na czym zbudowany jest rodzaj

Każda usługa jest zbudowana na wbudowanym rodzaju, a zasób na tym samym, na czym jego usługa. Dlatego `include database` i `style container` do nich sięgają, a bucket jest `database`, tak jak S3.

| Zbudowane na | Usługi i zasoby                                                                         |
| ------------ | --------------------------------------------------------------------------------------- |
| `database`   | 138 magazynów danych, na przykład RDS, Aurora, DynamoDB, S3, EBS i EFS                  |
| `queue`      | 25 do przesyłania komunikatów, na przykład SQS, SNS, MQ, EventBridge, Kinesis i MSK     |
| `container`  | 77, które uruchamiają Twój kod, na przykład EC2, Lambda, ECS, EKS, Fargate i App Runner |
| `component`  | Pozostałych 507                                                                         |

## Jak rysowany jest rodzaj

Usługa lub zasób jest rysowany jako ikona AWS z nazwą pod spodem.

| Co                     | Jak jest rysowane                                         |
| ---------------------- | --------------------------------------------------------- |
| Usługa                 | Znak na kafelku w kolorze jej kategorii                   |
| Zasób                  | Ikona AWS dla tego zasobu                                 |
| Nazwa z AWS, pod Twoją | Przed klasyfikatorami: Orders nad `[Amazon RDS: MySQL 8]` |
| Rodzaj bez nazwy       | Nazwa z AWS, jeden raz: `db = aws:rds` rysuje Amazon RDS  |

Nazwa, która tylko powtarza identyfikator elementu lub nazwę z AWS, liczy się jako jej brak. Klasyfikator nadal wybierasz Ty: `classifier "MySQL 8"`. Wiersz pod nazwą to etykieta rodzaju, którą opisuje strona [Nazwa, etykieta i przegródki rodzaju](kind-text.md#etykieta-rodzaju-pod-nazwą).

### Inne wyglądy to kształty

Ikona, która rysuje coś, co ma już swój rodzaj, jest kształtem, który wybiera blok stylu. Takich kształtów jest 21:

- 11 alternatywnych ikon AWS, na przykład `aws:aurorainstancealternate` i `aws:internetalt1`.
- 5 ikon zasobów, które jeszcze raz rysują usługę, na przykład `aws:ec2autoscalingresource` i `aws:cloud9resource`.
- Ogólne ikony Database i Shield: `aws:database` i `aws:shieldresource`.
- 3 ikony osób: `aws:user`, `aws:users` i `aws:authenticateduser`.

`style db { shape aws:aurorainstancealternate }` nadaje instancji Aurora jej drugi wygląd, a `style customers { shape aws:users }` rysuje `person` jako użytkowników z AWS. Kształt zapisany jako rodzaj dostaje ostrzeżenie, które mówi, co napisać.

### Usługa, której biblioteka nie wymienia

Dla takiej usługi jest `aws:service`. Nazywa ją klasyfikator, a jej fakt `category` wybiera ikonę:

```
cache = aws:service "Edge cache" classifier "Amazon Example" category compute
```

`category` przyjmuje jeden z 26 identyfikatorów kategorii AWS, na przykład `compute` lub `databases`. Bez tego faktu kategorią jest `other`, która rysuje zwykły kafelek zaprojektowany dla DiaDraw.

## Grupy

Trzynaście rodzajów jest zbudowanych na `group`: `aws:cloud`, `aws:region`, `aws:availabilityzone`, `aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`, `aws:autoscalinggroup`, `aws:ec2instancecontents`, `aws:servercontents`, `aws:corporatedatacenter`, `aws:spotfleet` i `aws:iotgreengrassdeployment`.

Każda grupa jest rysowana tak, jak rysuje ją AWS:

- Jej obrys ma kolor grupy i proste narożniki, a kreskowany jest tam, gdzie AWS rysuje go linią kreskowaną.
- Ikona AWS dla tej grupy jest w lewym górnym rogu. Strefa dostępności i grupa bezpieczeństwa nie mają ikony.
- Obie podsieci są wypełnione.

Grupa zawiera to, co zapisano w jej wnętrzu, i to, co wskazuje ją w `in`. Dlatego podsieć zapisana wewnątrz swojego VPC może też mieć w `in` strefę dostępności.

### Usługa z dziećmi

Usługa z dziećmi jest rysowana jako ramka, tak jak każdy element z dziećmi. W rogu ramki jest ikona usługi. Tytuł to nazwa, a potem usługa i jej klasyfikatory: `Shop [Amazon Virtual Private Cloud]`.

Cztery usługi dostają kolor, który AWS nadaje ich grupie, i ciągły obrys: VPC, środowisko Elastic Beanstalk, przepływ pracy Step Functions i rdzeń IoT Greengrass. Tytuł dłuższy niż ramka wystaje poza nią.

Każde inne grupowanie to zwykła `group`.

## Motyw

`theme aws:amazon`, w widoku lub dla całego dokumentu, rysuje w kolorach AWS:

| Co                                             | Z tym motywem                                                |
| ---------------------------------------------- | ------------------------------------------------------------ |
| Linie, ich etykiety i tytuł ramki              | Kolor Squid Ink z AWS, ciemny niebieskoszary                 |
| Zwykła `group`                                 | Ogólna grupa AWS: szara, kreskowana i z prostymi narożnikami |
| Każda inna ramka, na przykład system z dziećmi | Ten sam szary                                                |

## Co zapisują importy

### PlantUML

Importer PlantUML odczytuje jako te rodzaje makra czterech zestawów ikon: `awslib10` i `awslib14` z biblioteki standardowej (`awslib` to `awslib14`), starszy zestaw `aws` z tej biblioteki oraz aws-icons-for-plantuml, wskazany adresem URL `AWSPuml` lub kopią lokalną.

| W PlantUML                                         | W DiaDraw                                                      |
| -------------------------------------------------- | -------------------------------------------------------------- |
| `Lambda(fn, "Handler")`                            | `fn = aws:lambda "Handler"`                                    |
| `VPCGroup(vpc, "Shop") {`                          | `aws:vpc`, który zawiera to, co zapisano w środku              |
| `AWSCloudGroup(cloud)`                             | `aws:cloud` o tytule AWS Cloud                                 |
| `Users(u, "Customers")`                            | `person` z `style u { shape aws:users }`                       |
| Alternatywna ikona                                 | Jej rodzaj z alternatywnym kształtem                           |
| `KinesisFirehose`, której nazwa się potem zmieniła | Dzisiejsza usługa: `aws:datafirehose`                          |
| `OpsWorks`, od tamtej pory wycofana                | `aws:service` ze swoją kategorią i klasyfikatorem AWS OpsWorks |
| `Analytics`, ikona kategorii                       | `aws:service` z tą kategorią                                   |
| `EC2C5Instance`                                    | `aws:ec2instance` z `classifier "C5"`                          |
| `GenericGreenGroup`                                | `group` z zielenią AWS jako `stroke`, rysowana linią ciągłą    |
| `GenericGroup`                                     | `group` w szarości AWS, kreskowana tak jak grupy               |

Trzeci argument to klasyfikator, chyba że tylko powtarza nazwę usługi.

### Starszy zestaw aws z PlantUML

Starszy zestaw `aws` zapisuje swoje makra wielkimi literami:

- `LAMBDAFUNCTION(fn, "Handler")` zapisuje się jako `fn = aws:lambdafunction "Handler"`.
- Duża ikona, `LAMBDAFUNCTION_LARGE`, i nazwa z kategorią, `MESSAGING_AMAZONPINPOINT`, są odczytywane tak samo.
- To, co makro przyjmuje po etykiecie, jest typem elementu z PlantUML i zostaje pominięte.
- Ikona silnika RDS to `aws:rds` z silnikiem jako klasyfikatorem: `MYSQLDBINSTANCE` daje `classifier "MySQL"`.

Sześć makr znaczy co innego w dwóch plikach zestawu: `TOPIC`, `RULE`, `STACK`, `INSTANCES`, `PERMISSIONS` i `LAMBDAFUNCTION`. O znaczeniu takiego makra decyduje ten z tych plików, który diagram dołączył przed nim jako ostatni.

Gdy nie dołączono żadnego z nich, te sześć to temat SNS, reguła CloudWatch, stos CloudFormation, instancje EC2, uprawnienia IAM i funkcja Lambda.

### Structurizr

Element ze znacznikiem z jednego z trzech motywów AWS w Structurizr, na przykład `Amazon Web Services - Lambda`, jest odczytywany jako ten rodzaj, a znacznik jest pomijany. Pomijana jest też technologia, która tylko powtarza nazwę usługi.

- Znacznik ikony osoby, na przykład `Amazon Web Services - Users`, nadaje elementowi kształt z AWS i nie zmienia jego rodzaju.
- Osoba z każdym innym znacznikiem pozostaje `person` i zachowuje ten znacznik.
- Instancja pozostaje instancją tego, czego była.
- Węzeł wdrożenia, który podaje w `instances` liczbę swoich instancji, pozostaje `c4:node` i zachowuje znacznik.

### draw.io

Importer draw.io odczytuje jako te rodzaje ikony, kształty zasobów i grupy AWS z draw.io, z palety aws4 i z dawnej palety aws3. Na stronie, która rysuje jeden z tych kształtów, prostokąt strefy dostępności i prostokąt grupy bezpieczeństwa są odczytywane jako te grupy i zawierają prostokąty narysowane w ich wnętrzu.

Eksport do draw.io zapisuje te rodzaje z powrotem jako kształty AWS z draw.io. Całe odwzorowanie zawiera strona [Kształty AWS z draw.io są odczytywane jako rodzaje aws](../decisions/drawios-aws-shapes-are-read-as-the-aws-kinds.md).

### Wycofana biblioteka plantuml-aws

`plantuml-aws` rysowała nazwy AWS z PlantUML jako prostokąty z ikoną. Zastąpiła ją ta biblioteka, a `import "plantuml-aws@…"` dostaje ostrzeżenie, które mówi, żeby napisać `import "aws"`.

## Licencja i źródło

Ikony należą do AWS i są takie, jakie AWS publikuje do diagramów. Nie mają własnej licencji, więc licencją biblioteki jest `LicenseRef-AWS-Architecture-Icons`, na którą kontrola licencji zezwala tylko dla tej biblioteki ([Dwa wyjątki dla dostawców](licences.md#dwa-wyjątki-dla-dostawców)). Szczegóły są w pliku `assets/builtin/aws/NOTICE`.

[Kod DiaDraw](../guide/code.md#biblioteki-które-zapisuje-skrypt) mówi, które skrypty zapisują tę bibliotekę.

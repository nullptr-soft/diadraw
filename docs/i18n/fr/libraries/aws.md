# La bibliothèque aws

`import "aws"` donne les services et les ressources d’AWS comme des types, dessinés avec les icônes d’architecture d’AWS : `db = aws:dynamodb "Orders"`. La version 1.0.0 a 302 services, 445 ressources, 13 groupes, 21 formes et un thème, tirés du paquet d’icônes d’AWS du 31 juillet 2026.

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

## Tous les types

Les types sont dans les groupes sous lesquels **Add shape** les énumère.

[Tous les types de la bibliothèque aws](../../assets/builtin/aws/diadraw-library.json)

## Services

Chacune des 302 icônes de service d’AWS a son type. Son identifiant est le nom d’AWS en minuscules, sans espaces ni ponctuation et sans « Amazon » ou « AWS » au début : `aws:lambda`, `aws:apigateway`, `aws:cloudfront`, `aws:stepfunctions`.

Là où tout le monde écrit le nom court qu’AWS donne lui-même au service, l’identifiant est ce nom :

| Type             | Nom chez AWS                                |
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

Dans l’application, **Add shape** énumère les services sous les catégories d’AWS, comme Compute et Storage.

## Ressources

Il y a 445 icônes de ressource qui représentent une chose à part entière, et chacune a son type. L’identifiant d’une ressource est l’identifiant de son service suivi du nom de la ressource, en un seul mot : `aws:ec2instance`, `aws:s3bucket`, `aws:lambdafunction`, `aws:iamrole`.

Trois règles couvrent le reste :

- Les icônes générales d’AWS sont des ressources sans service : `aws:client`, `aws:internet`, `aws:officebuilding`, `aws:server`.
- Les ressources d’IoT Core commencent par `iot` seul : `aws:iottopic`, `aws:iotrule`.
- Là où l’identifiant serait celui d’un service, il se termine par `resource` : `aws:cloudmapresource` est la ressource de Cloud Map nommée Resource.

## Sur quoi un type est construit

Chaque service est construit sur un type intégré, et une ressource sur le même type que son service. `include database` et `style container` les atteignent donc, et un bucket est une `database`, comme S3.

| Construit sur | Services et ressources                                                          |
| ------------- | ------------------------------------------------------------------------------- |
| `database`    | 138 magasins de données, comme RDS, Aurora, DynamoDB, S3, EBS et EFS            |
| `queue`       | 25 pour la messagerie, comme SQS, SNS, MQ, EventBridge, Kinesis et MSK          |
| `container`   | 77 qui exécutent votre code, comme EC2, Lambda, ECS, EKS, Fargate et App Runner |
| `component`   | Les 507 autres                                                                  |

## Comment un type est dessiné

Un service ou une ressource se dessine comme l’icône d’AWS avec son nom dessous.

| Quoi                            | Comment c’est dessiné                                                    |
| ------------------------------- | ------------------------------------------------------------------------ |
| Un service                      | Un symbole sur une tuile de la couleur de sa catégorie                   |
| Une ressource                   | L’icône d’AWS pour cette ressource                                       |
| Son nom chez AWS, sous le vôtre | Devant les classificateurs : Orders au-dessus de `[Amazon RDS: MySQL 8]` |
| Un type sans nom                | Le nom d’AWS, une seule fois : `db = aws:rds` dessine Amazon RDS         |

Un nom qui ne fait que répéter l’identifiant de l’élément ou le nom d’AWS compte comme une absence de nom. Le classificateur reste votre choix : `classifier "MySQL 8"`. La ligne de texte sous le nom est le libellé du type, que décrit la page [Le nom, le libellé et les compartiments d’un type](kind-text.md#le-libellé-du-type-sous-le-nom).

### Les autres apparences sont des formes

Une icône qui dessine une chose qui a déjà son type est une forme, que choisit un bloc de style. Il y en a 21 :

- 11 icônes alternatives d’AWS, comme `aws:aurorainstancealternate` et `aws:internetalt1`.
- 5 icônes de ressource qui dessinent encore une fois un service, comme `aws:ec2autoscalingresource` et `aws:cloud9resource`.
- Les icônes générales Database et Shield : `aws:database` et `aws:shieldresource`.
- 3 icônes de personne : `aws:user`, `aws:users` et `aws:authenticateduser`.

`style db { shape aws:aurorainstancealternate }` donne à une instance Aurora son autre apparence, et `style customers { shape aws:users }` dessine une `person` avec l’icône Users d’AWS. Une forme écrite comme un type reçoit un avertissement qui dit quoi écrire.

### Un service que la bibliothèque n’énumère pas

`aws:service` est fait pour un tel service. Son classificateur le nomme, et son fait `category` choisit l’icône :

```
cache = aws:service "Edge cache" classifier "Amazon Example" category compute
```

`category` accepte l’un des 26 identifiants de catégorie d’AWS, comme `compute` ou `databases`. Sans ce fait, la catégorie est `other`, qui dessine une tuile simple propre à DiaDraw.

## Groupes

Treize types sont construits sur `group` : `aws:cloud`, `aws:region`, `aws:availabilityzone`, `aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`, `aws:autoscalinggroup`, `aws:ec2instancecontents`, `aws:servercontents`, `aws:corporatedatacenter`, `aws:spotfleet` et `aws:iotgreengrassdeployment`.

Chaque groupe se dessine comme AWS le dessine :

- Son contour a la couleur du groupe et des angles droits, et il est en tirets là où AWS le trace en tirets.
- L’icône d’AWS pour le groupe est dans le coin supérieur gauche. La zone de disponibilité et le groupe de sécurité n’en ont pas.
- Les deux sous-réseaux sont remplis.

Un groupe contient ce qui est écrit à l’intérieur et ce qui le nomme avec `in`. Un sous-réseau écrit dans son VPC peut donc aussi avoir une zone de disponibilité dans `in`.

### Un service qui a des enfants

Un service qui a des enfants se dessine comme un cadre, comme tout élément qui en a. L’icône du service est dans le coin du cadre. Son titre est le nom, puis le service et ses classificateurs : `Shop [Amazon Virtual Private Cloud]`.

Quatre services reçoivent la couleur qu’AWS donne à leur groupe et un contour plein : un VPC, un environnement Elastic Beanstalk, un flux de travail Step Functions et un cœur IoT Greengrass. Un titre plus long que son cadre en dépasse.

Tout autre regroupement est un simple `group`.

## Le thème

`theme aws:amazon`, dans une vue ou pour tout le document, dessine avec les couleurs d’AWS :

| Quoi                                                 | Avec ce thème                                                  |
| ---------------------------------------------------- | -------------------------------------------------------------- |
| Les lignes, leurs libellés et le titre d’un cadre    | Le Squid Ink d’AWS, un gris-bleu foncé                         |
| Un simple `group`                                    | Le groupe générique d’AWS : gris, en tirets et à angles droits |
| Tout autre cadre, comme un système qui a des enfants | Ce même gris                                                   |

## Ce qu’écrivent les importations

### PlantUML

L’importateur PlantUML lit comme ces types les macros de quatre jeux d’icônes : `awslib10` et `awslib14` de la bibliothèque standard (`awslib` est `awslib14`), son ancien `aws`, et aws-icons-for-plantuml, par son URL `AWSPuml` ou une copie locale.

| En PlantUML                         | Dans DiaDraw                                                         |
| ----------------------------------- | -------------------------------------------------------------------- |
| `Lambda(fn, "Handler")`             | `fn = aws:lambda "Handler"`                                          |
| `VPCGroup(vpc, "Shop") {`           | Un `aws:vpc` qui contient ce qui est écrit à l’intérieur             |
| `AWSCloudGroup(cloud)`              | Un `aws:cloud` intitulé AWS Cloud                                    |
| `Users(u, "Customers")`             | Une `person` avec `style u { shape aws:users }`                      |
| Une icône alternative               | Son type, avec la forme alternative                                  |
| `KinesisFirehose`, renommé depuis   | Le service actuel : `aws:datafirehose`                               |
| `OpsWorks`, retiré depuis           | Un `aws:service` avec sa catégorie et le classificateur AWS OpsWorks |
| `Analytics`, une icône de catégorie | Un `aws:service` avec cette catégorie                                |
| `EC2C5Instance`                     | Un `aws:ec2instance` avec `classifier "C5"`                          |
| `GenericGreenGroup`                 | Un `group` avec le vert d’AWS comme `stroke`, dessiné en trait plein |
| `GenericGroup`                      | Un `group` dans le gris d’AWS, en tirets comme les groupes           |

Un troisième argument est le classificateur, sauf s’il ne fait que répéter le nom du service.

### L’ancien jeu aws de PlantUML

L’ancien jeu `aws` écrit ses macros en majuscules :

- `LAMBDAFUNCTION(fn, "Handler")` devient `fn = aws:lambdafunction "Handler"`.
- La grande icône, `LAMBDAFUNCTION_LARGE`, et le nom avec sa catégorie, `MESSAGING_AMAZONPINPOINT`, sont lus de la même façon.
- Ce que la macro prend après le libellé est le type d’élément de PlantUML, et il est abandonné.
- L’icône d’un moteur RDS est `aws:rds` avec le moteur comme classificateur : `MYSQLDBINSTANCE` donne `classifier "MySQL"`.

Six macros veulent dire des choses différentes dans deux fichiers du jeu : `TOPIC`, `RULE`, `STACK`, `INSTANCES`, `PERMISSIONS` et `LAMBDAFUNCTION`. Le sens d’une telle macro vient de celui des deux fichiers que le diagramme a inclus en dernier avant elle.

Si aucun des deux n’est inclus, les six sont la rubrique de SNS, la règle de CloudWatch, la pile de CloudFormation, les instances d’EC2, les autorisations d’IAM et la fonction de Lambda.

### Structurizr

Un élément qui a une étiquette de l’un des trois thèmes AWS de Structurizr, comme `Amazon Web Services - Lambda`, est lu comme ce type, et l’étiquette est abandonnée. Une technologie qui ne fait que répéter le nom du service l’est aussi.

- Une étiquette d’icône de personne, comme `Amazon Web Services - Users`, donne à l’élément la forme d’AWS et ne change pas son type.
- Une personne qui a une autre de ces étiquettes reste une `person` et garde l’étiquette.
- Une instance reste une instance de ce dont elle l’était.
- Un nœud de déploiement qui dit combien il a d’`instances` reste un `c4:node` et garde l’étiquette.

### draw.io

L’importateur draw.io lit comme ces types les icônes, les formes de ressource et les groupes AWS de draw.io, de sa palette aws4 et de l’ancienne aws3. Sur une page qui dessine l’une de ces formes, un bloc de zone de disponibilité et un bloc de groupe de sécurité sont lus comme ces groupes et contiennent les blocs dessinés à l’intérieur.

L’exportation draw.io réécrit les types sous forme de formes AWS de draw.io. La page [Les formes AWS de draw.io sont lues comme les types aws](../decisions/drawios-aws-shapes-are-read-as-the-aws-kinds.md) donne toute la correspondance.

### La bibliothèque retirée plantuml-aws

`plantuml-aws` dessinait les noms AWS de PlantUML comme des blocs avec une icône. Elle a été retirée au profit de cette bibliothèque, et un `import "plantuml-aws@…"` reçoit un avertissement qui dit d’écrire `import "aws"`.

## Licence et source

Les icônes sont celles d’AWS, telles qu’AWS les publie pour les diagrammes. Elles n’ont pas de licence propre, la licence de la bibliothèque est donc `LicenseRef-AWS-Architecture-Icons`, que le contrôle des licences ne permet que pour cette bibliothèque ([Les deux exceptions pour des fournisseurs](licences.md#les-deux-exceptions-pour-des-fournisseurs)). Le fichier `assets/builtin/aws/NOTICE` donne les détails.

[Le code de DiaDraw](../guide/code.md#les-bibliothèques-quun-script-écrit) dit quels scripts écrivent la bibliothèque.

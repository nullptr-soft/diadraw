# Бібліотека aws

`import "aws"` дає сервіси та ресурси AWS як види, намальовані архітектурними іконками AWS: `db = aws:dynamodb "Orders"`. Версія 1.0.0 має 302 сервіси, 445 ресурсів, 13 груп, 21 фігуру й тему, з пакета іконок AWS від 31 липня 2026 року.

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

## Усі види

Види поділено на групи, під якими їх перелічує **Add shape**.

[Усі види бібліотеки aws](../../assets/builtin/aws/diadraw-library.json)

## Сервіси

Кожна з 302 іконок сервісів AWS має свій вид. Його ідентифікатор — це назва з AWS малими літерами, без пробілів і розділових знаків та без «Amazon» чи «AWS» на початку: `aws:lambda`, `aws:apigateway`, `aws:cloudfront`, `aws:stepfunctions`.

Там, де всі користуються короткою назвою, яку дав сам AWS, ідентифікатором є саме вона:

| Вид              | Назва в AWS                                 |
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

**Add shape** у застосунку перелічує сервіси під категоріями AWS, як-от Compute і Storage.

## Ресурси

Є 445 іконок ресурсів, які зображують щось окреме, і кожна з них має свій вид. Ідентифікатор ресурсу — це ідентифікатор його сервісу та назва ресурсу, записані разом: `aws:ec2instance`, `aws:s3bucket`, `aws:lambdafunction`, `aws:iamrole`.

Решту охоплюють три правила:

- Загальні іконки AWS — це ресурси без сервісу: `aws:client`, `aws:internet`, `aws:officebuilding`, `aws:server`.
- Ресурси IoT Core починаються із самого `iot`: `aws:iottopic`, `aws:iotrule`.
- Коли ідентифікатор збігався б з ідентифікатором сервісу, він закінчується на `resource`: `aws:cloudmapresource` — це ресурс сервісу Cloud Map із назвою Resource.

## На чому побудовано вид

Кожен сервіс побудовано на вбудованому виді, а ресурс — на тому самому, що і його сервіс. Тож `include database` і `style container` їх сягають, а бакет є `database`, як і S3.

| Побудовано на | Сервіси та ресурси                                                           |
| ------------- | ---------------------------------------------------------------------------- |
| `database`    | 138 сховищ даних, як-от RDS, Aurora, DynamoDB, S3, EBS і EFS                 |
| `queue`       | 25 для обміну повідомленнями, як-от SQS, SNS, MQ, EventBridge, Kinesis і MSK |
| `container`   | 77, що виконують ваш код, як-от EC2, Lambda, ECS, EKS, Fargate і App Runner  |
| `component`   | Решта 507                                                                    |

## Як малюється вид

Сервіс або ресурс малюється як іконка AWS з іменем під нею.

| Що                            | Як це намальовано                                         |
| ----------------------------- | --------------------------------------------------------- |
| Сервіс                        | Символ на плитці кольору його категорії                   |
| Ресурс                        | Іконка AWS для цього ресурсу                              |
| Назва з AWS, під вашим іменем | Перед класифікаторами: Orders над `[Amazon RDS: MySQL 8]` |
| Вид без імені                 | Назва з AWS, один раз: `db = aws:rds` малює Amazon RDS    |

Ім’я, яке лише повторює ідентифікатор елемента або назву з AWS, вважається відсутнім. Класифікатор і далі вибираєте ви: `classifier "MySQL 8"`. Рядок під іменем — це підпис виду, який описує сторінка [Ім’я, підпис і секції виду](kind-text.md#підпис-виду-під-іменем).

### Інші вигляди — це фігури

Іконка, яка малює те, що вже має свій вид, є фігурою, яку вибирає блок стилю. Таких фігур 21:

- 11 альтернативних іконок AWS, як-от `aws:aurorainstancealternate` і `aws:internetalt1`.
- 5 іконок ресурсів, які ще раз малюють сервіс, як-от `aws:ec2autoscalingresource` і `aws:cloud9resource`.
- Загальні іконки Database і Shield: `aws:database` і `aws:shieldresource`.
- 3 іконки людей: `aws:user`, `aws:users` і `aws:authenticateduser`.

`style db { shape aws:aurorainstancealternate }` дає екземпляру Aurora його інший вигляд, а `style customers { shape aws:users }` малює `person` як користувачів з AWS. Фігура, записана як вид, отримує попередження, яке каже, що писати.

### Сервіс, якого бібліотека не перелічує

Для такого сервісу є `aws:service`. Його називає класифікатор, а його факт `category` вибирає іконку:

```
cache = aws:service "Edge cache" classifier "Amazon Example" category compute
```

`category` приймає один із 26 ідентифікаторів категорій AWS, як-от `compute` або `databases`. Без цього факту категорія — `other`, яка малює просту плитку, створену для DiaDraw.

## Групи

Тринадцять видів побудовано на `group`: `aws:cloud`, `aws:region`, `aws:availabilityzone`, `aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`, `aws:autoscalinggroup`, `aws:ec2instancecontents`, `aws:servercontents`, `aws:corporatedatacenter`, `aws:spotfleet` і `aws:iotgreengrassdeployment`.

Кожна група малюється так, як її малює AWS:

- Її обрис має колір групи та прямі кути, а штриховий він там, де AWS малює його штриховою лінією.
- Іконка AWS для цієї групи — у лівому верхньому куті. Зона доступності та група безпеки іконки не мають.
- Обидві підмережі зафарбовано.

Група містить те, що записано в ній, і те, що називає її в `in`. Тож підмережа, записана всередині свого VPC, може також мати в `in` зону доступності.

### Сервіс із дочірніми елементами

Сервіс із дочірніми елементами малюється як рамка, як і будь-який елемент із дочірніми. У куті рамки — іконка сервісу. Заголовок — це ім’я, а потім сервіс і його класифікатори: `Shop [Amazon Virtual Private Cloud]`.

Чотири сервіси отримують колір, який AWS дає їхній групі, і суцільний обрис: VPC, середовище Elastic Beanstalk, робочий процес Step Functions і ядро IoT Greengrass. Заголовок, довший за рамку, виходить за неї.

Будь-яке інше групування — це звичайна `group`.

## Тема

`theme aws:amazon`, у поданні або для всього документа, малює кольорами AWS:

| Що                                                        | Із цією темою                                        |
| --------------------------------------------------------- | ---------------------------------------------------- |
| Лінії, їхні підписи та заголовок рамки                    | Колір Squid Ink від AWS, темний синьо-сірий          |
| Звичайна `group`                                          | Загальна група AWS: сіра, штрихова, з прямими кутами |
| Будь-яка інша рамка, як-от система з дочірніми елементами | Той самий сірий                                      |

## Що записує імпорт

### PlantUML

Імпортер PlantUML читає як ці види макроси чотирьох наборів іконок: `awslib10` і `awslib14` зі стандартної бібліотеки (`awslib` — це `awslib14`), старіший набір `aws` з неї ж та aws-icons-for-plantuml, указаний адресою URL `AWSPuml` або локальною копією.

| У PlantUML                                   | У DiaDraw                                                        |
| -------------------------------------------- | ---------------------------------------------------------------- |
| `Lambda(fn, "Handler")`                      | `fn = aws:lambda "Handler"`                                      |
| `VPCGroup(vpc, "Shop") {`                    | `aws:vpc`, який містить те, що записано всередині                |
| `AWSCloudGroup(cloud)`                       | `aws:cloud` із заголовком AWS Cloud                              |
| `Users(u, "Customers")`                      | `person` зі `style u { shape aws:users }`                        |
| Альтернативна іконка                         | Її вид з альтернативною фігурою                                  |
| `KinesisFirehose`, який згодом перейменовано | Теперішній сервіс: `aws:datafirehose`                            |
| `OpsWorks`, який згодом припинено            | `aws:service` зі своєю категорією та класифікатором AWS OpsWorks |
| `Analytics`, іконка категорії                | `aws:service` із цією категорією                                 |
| `EC2C5Instance`                              | `aws:ec2instance` із `classifier "C5"`                           |
| `GenericGreenGroup`                          | `group` із зеленим AWS як `stroke`, намальована суцільною лінією |
| `GenericGroup`                               | `group` у сірому AWS, штрихова, як і групи                       |

Третій аргумент — це класифікатор, якщо він не просто повторює назву сервісу.

### Старіший набір aws у PlantUML

Старіший набір `aws` пише свої макроси великими літерами:

- `LAMBDAFUNCTION(fn, "Handler")` записується як `fn = aws:lambdafunction "Handler"`.
- Велика іконка, `LAMBDAFUNCTION_LARGE`, та ім’я з категорією, `MESSAGING_AMAZONPINPOINT`, читаються так само.
- Те, що макрос приймає після підпису, — це тип елемента PlantUML, і його пропускають.
- Іконка рушія RDS — це `aws:rds` із рушієм як класифікатором: `MYSQLDBINSTANCE` дає `classifier "MySQL"`.

Шість макросів означають різне у двох файлах набору: `TOPIC`, `RULE`, `STACK`, `INSTANCES`, `PERMISSIONS` і `LAMBDAFUNCTION`. Значення такого макроса визначає той із цих файлів, який діаграма підключила перед ним останнім.

Коли не підключено жодного з них, ці шість — це тема SNS, правило CloudWatch, стек CloudFormation, екземпляри EC2, дозволи IAM і функція Lambda.

### Structurizr

Елемент із тегом однієї з трьох тем AWS у Structurizr, як-от `Amazon Web Services - Lambda`, читається як цей вид, а тег пропускається. Пропускається й технологія, яка лише повторює назву сервісу.

- Тег іконки людини, як-от `Amazon Web Services - Users`, дає елементові фігуру з AWS і не змінює його виду.
- Особа з будь-яким іншим тегом лишається `person` і зберігає цей тег.
- Екземпляр лишається екземпляром того самого.
- Вузол розгортання, який указує в `instances` кількість своїх екземплярів, лишається `c4:node` і зберігає тег.

### draw.io

Імпортер draw.io читає як ці види іконки, фігури ресурсів і групи AWS із draw.io, з палітри aws4 та старої aws3. На сторінці, яка малює одну з цих фігур, блок зони доступності та блок групи безпеки читаються як ці групи й містять блоки, намальовані в них.

Експорт у draw.io записує ці види назад як фігури AWS із draw.io. Усю відповідність має сторінка [Фігури AWS із draw.io читаються як види aws](../decisions/drawios-aws-shapes-are-read-as-the-aws-kinds.md).

### Вилучена бібліотека plantuml-aws

`plantuml-aws` малювала імена AWS із PlantUML як блоки з іконкою. Її замінила ця бібліотека, а `import "plantuml-aws@…"` отримує попередження, яке каже писати `import "aws"`.

## Ліцензія та джерело

Іконки належать AWS і є такими, як AWS публікує їх для діаграм. Власної ліцензії вони не мають, тож ліцензія бібліотеки — `LicenseRef-AWS-Architecture-Icons`, яку перевірка ліцензій дозволяє лише для цієї бібліотеки ([Два винятки для постачальників](licences.md#два-винятки-для-постачальників)). Подробиці — у файлі `assets/builtin/aws/NOTICE`.

[Код DiaDraw](../guide/code.md#бібліотеки-які-записує-скрипт) каже, які скрипти записують цю бібліотеку.

# Бібліотека gcp

`import "gcp"` дає продукти Google Cloud як види, намальовані іконками Google: `db = gcp:cloudsql "Orders"`. Вона має вид для кожного з 205 продуктів із посібника Google «Google Cloud product icons» (травень 2026), сім видів для меж і тему.

```diadraw example
import "gcp"

model {
  shop = gcp:project "shop-prod" {
    eu = gcp:region "europe-west1" {
      web = gcp:cloudrun "Storefront"
      db = gcp:cloudsql "Orders" classifier "PostgreSQL 15"
      events = gcp:pubsub "Order events"
    }
    bq = gcp:bigquery "Analytics"
  }

  shop.eu.web -> shop.eu.db
  shop.eu.web -> shop.eu.events "order placed"
  shop.eu.events -> shop.bq tag "secondary"
}

view shop {
  include *
  layout direction right
  theme gcp:google
}
```

## Усі види

Види поділено на групи, під якими їх перелічує **Add shape**.

[Усі види бібліотеки gcp](../../assets/builtin/gcp/diadraw-library.json)

## Продукти

Ідентифікатор виду — це назва продукту малими літерами, без пробілів і розділових знаків та без «Google» чи «Google Cloud» на початку: `gcp:cloudrun`, `gcp:bigquery`, `gcp:pubsub`, `gcp:spanner`. Сім довгих назв скорочено, шість із них — так, як їх скорочує Google:

| Вид                | Продукт                                        |
| ------------------ | ---------------------------------------------- |
| `gcp:gke`          | Google Kubernetes Engine                       |
| `gcp:iam`          | Identity and Access Management                 |
| `gcp:kms`          | Key Management Service                         |
| `gcp:vpc`          | Virtual Private Cloud                          |
| `gcp:secops`       | Google Security Operations                     |
| `gcp:managedad`    | Managed Service For Microsoft Active Directory |
| `gcp:fleetrouting` | Cloud Optimization AI Fleet Routing API        |

**Add shape** у застосунку перелічує продукти під категоріями Google, як-от Databases і Networking.

### На чому побудовано продукт

Кожен продукт побудовано на вбудованому виді, тож `include database` і `style container` його сягають:

| Побудовано на | Продукти                                                                  |
| ------------- | ------------------------------------------------------------------------- |
| `database`    | 21 сховище даних, як-от Cloud SQL, Spanner, BigQuery і Cloud Storage      |
| `queue`       | Pub/Sub і Cloud Tasks                                                     |
| `container`   | 19, що виконують ваш код, як-от Compute Engine, Cloud Run, GKE і Dataflow |
| `component`   | Решта 163                                                                 |

### Як малюється продукт

Продукт малюється як іконка Google з іменем під нею.

| Що                                   | Як це намальовано                                              |
| ------------------------------------ | -------------------------------------------------------------- |
| Один із 19 основних продуктів Google | Його власна чотириколірна іконка                               |
| Будь-який інший продукт              | Двоколірна іконка його категорії, як у системі іконок Google   |
| Продукт, під іменем                  | Перед класифікаторами: Orders над `[Cloud SQL: PostgreSQL 15]` |
| Продукт без імені                    | Продукт, один раз: `db = gcp:cloudsql` малює Cloud SQL         |

Ім’я, яке лише повторює ідентифікатор елемента або продукт, вважається відсутнім. Класифікатор і далі вибираєте ви: `classifier "PostgreSQL 15"`. Рядок під іменем — це підпис виду, який описує сторінка [Ім’я, підпис і секції виду](kind-text.md#підпис-виду-під-іменем).

### Продукт, якого бібліотека не перелічує

Для такого продукту є `gcp:product`. Його називає класифікатор, а його факт `category` вибирає іконку:

```
nat = gcp:product "Edge" classifier "Cloud NAT" category networking
```

`category` приймає один із 26 ідентифікаторів категорій Google, як-от `networking` або `databases`. Без цього факту категорія — `other`, яка малює просту плитку, створену для DiaDraw.

## Межі

Сім видів побудовано на `group`, і їх залито так, як у палітрі зон Google: `gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`, `gcp:instancegroup` і `gcp:pod`. Межа містить те, що записано в ній, і те, що називає її в `in`.

Мережу VPC або кластер GKE записують як відповідний продукт із дочірніми елементами. Він малюється як межа, як і будь-який елемент із дочірніми:

- У її куті — іконка продукту.
- Її заголовок — це ім’я, а потім продукт і його класифікатори: `Prod [Google Kubernetes Engine]`.
- Розмір її рамки залежить від вмісту, а не від заголовка, тож довгий заголовок може виходити за неї.

Те, що не належить до Google Cloud, має вбудований вид:

| Що                  | Записано як                 |
| ------------------- | --------------------------- |
| Користувач          | `person`                    |
| Зовнішня система    | `system … tag "external"`   |
| Центр обробки даних | `group … tag "on-premises"` |

## Тема

`theme gcp:google`, у поданні або для всього документа, малює кольорами Google. Лінії в ній сині, а тег змінює вигляд лінії:

| Тег           | Лінія     |
| ------------- | --------- |
| `"secondary"` | Сіра      |
| `"success"`   | Зелена    |
| `"failure"`   | Червона   |
| `"optional"`  | Пунктирна |

Тема дає заливку й зовнішній системі.

## Що записує імпорт

### PlantUML

Імпортер PlantUML читає як продукти макроси трьох наборів іконок: `gcp1` і `gcp2026` зі стандартної бібліотеки та старішого gcp-icons.

- `CloudRun(api, "API")` записується як `api = gcp:cloudrun "API"`.
- Третій аргумент — це класифікатор: `Cloud_SQL(db, "Orders", "PostgreSQL")` дає `classifier "PostgreSQL"`. Аргумент, який лише повторює назву продукту, пропускається.
- Продукт, який Google припинив, як-от `CloudTestLab`, записується як `gcp:product` зі своєю категорією та старою назвою як класифікатором.
- Іконка категорії, як-от `Networking`, записується як `gcp:product` із цією категорією.

### Structurizr

Елемент із тегом однієї з двох тем Google Cloud у Structurizr читається як вид цього продукту, а тег пропускається. В одній темі тег — `Google Cloud Platform - Cloud Run`, а в іншій — `Google Cloud - Cloud Run`. Пропускається й технологія, яка лише повторює назву продукту.

Три речі лишаються без змін і зберігають тег:

- Особа лишається `person`.
- Екземпляр лишається екземпляром того самого.
- Вузол розгортання, який указує в `instances` кількість своїх екземплярів, лишається `c4:node`.

### draw.io

Імпортер draw.io читає іконки та зони з палітр Google Cloud у draw.io як види цієї бібліотеки, на сторінці, яка малює одну з їхніх фігур:

- Іконка продукту — це сам продукт: `shape=mxgraph.gcp3.cloudsql` — це `gcp:cloudsql`.
- Іконка категорії — це продукт, який називає її підпис: Docs над Firestore — це `gcp:firestore`. Коли в підписі немає продукту, це `gcp:product` із цією категорією.
- Блідий блок без обрису — це межа, яку означає його заливка, як-от `gcp:region`.
- Лінія, намальована так, як тема малює тег, отримує цей тег: сіра лінія отримує `tag "secondary"`.

Експорт у draw.io записує ці види назад як іконки та зони Google Cloud із draw.io. Він пропускає класифікатор продукту та кольори ліній із теми. Усю відповідність має сторінка [Фігури Google Cloud із draw.io читаються як види gcp](../decisions/drawios-google-cloud-shapes-are-read-as-the-gcp-kinds.md).

### Вилучена бібліотека plantuml-gcp

`plantuml-gcp` малювала імена Google Cloud із PlantUML як блоки з іконкою. Її замінила ця бібліотека, а `import "plantuml-gcp@…"` отримує попередження, яке каже писати `import "gcp"`.

## Ліцензія та джерело

Іконки належать Google і є такими, як Google публікує їх для діаграм. Власної ліцензії вони не мають, тож ліцензія бібліотеки — `LicenseRef-Google-Cloud-Icons`, яку перевірка ліцензій дозволяє лише для цієї бібліотеки ([Два винятки для постачальників](licences.md#два-винятки-для-постачальників)). Подробиці — у файлі `assets/builtin/gcp/NOTICE`.

[Код DiaDraw](../guide/code.md#бібліотеки-які-записує-скрипт) каже, які скрипти записують цю бібліотеку.

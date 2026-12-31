# Види вбудованих бібліотек

Подальші види C4, а також види UML, BPMN, DMN, CMMN, ER, блок-схем, AWS і Google Cloud належать своїм бібліотекам. Кожен записують із псевдонімом із рядка `import`, як і будь-який бібліотечний вид:

```
import "uml"
import "flowchart" as fc

model {
  order = uml:class "Order"
  ship = fc:predefined "Ship the order"
}
```

Як намальовано кожен вид, каже сторінка [Що малюють вбудовані бібліотеки](library-drawings.md).

## Як записують ім’я з бібліотеки

Вид, вид зв’язку, фігуру, тему чи нотацію бібліотеки записують як `alias:name`, без пробілів довкола двокрапки:

| Що          | Запис                  |
| ----------- | ---------------------- |
| Вид         | `uml:class`            |
| Вид зв’язку | `-[uml:inherits]->`    |
| Фігура      | `shape c4:database`    |
| Тема        | `theme acme:corporate` |
| Нотація     | `notation er:chen`     |

Крапка з’єднує частини ідентифікатора елемента (`shop.web`), тож ім’я саме каже, чим воно є.

- Старе написання з крапкою, `uml.class`, — це помилка, що показує нове.
- Помилкою є і двокрапка там, де має стояти елемент (`a -> shop:web`); повідомлення називає крапку.
- Коротке ім’я, як-от `class`, — це невідомий вид, із попередженням, у якій бібліотеці він є.

Малюнок визначає ім’я бібліотеки, тож `import "uml" as u` з `u:class` теж малює клас.

## C4

`import "c4"`, подальші види C4:

| Види                                  | Імена                                                                                          |
| ------------------------------------- | ---------------------------------------------------------------------------------------------- |
| Контейнери, побудовані на `container` | `c4:browserapp`, `c4:mobileapp`                                                                |
| Розгортання                           | `c4:environment`, `c4:node` (факт `instances`), `c4:infrastructure`, `c4:instance` (факт `of`) |

## UML

`import "uml"`:

| Види                  | Імена                                                                                                                                                                                                                                                                                                             |
| --------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Класифікатори         | `uml:class`, `uml:interface`, `uml:datatype`, `uml:enumeration`, `uml:signal`, `uml:component`, `uml:object`, `uml:part`, `uml:association`, `uml:collaboration`, `uml:collaborationuse`                                                                                                                          |
| Пакети                | `uml:package`, `uml:model`, `uml:profile`, `uml:stereotype`                                                                                                                                                                                                                                                       |
| Анотації              | `uml:comment`, `uml:constraint`, `uml:generalizationset`                                                                                                                                                                                                                                                          |
| Розгортання           | `uml:node`, `uml:device`, `uml:executionenvironment`, `uml:artifact`, `uml:deploymentspec`                                                                                                                                                                                                                        |
| Скінченні автомати    | `uml:state`, `uml:region`, `uml:initial`, `uml:final`, `uml:shallowhistory`, `uml:deephistory`, `uml:entrypoint`, `uml:exitpoint`, `uml:junction`, `uml:decision`, `uml:terminate`, `uml:fork`, `uml:join`                                                                                                        |
| Діяльності            | `uml:activity`, `uml:action`, `uml:callbehavior`, `uml:sendsignal`, `uml:acceptevent`, `uml:accepttime`, `uml:objectnode`, `uml:parameternode`, `uml:inputpin`, `uml:outputpin`, `uml:flowfinal`, `uml:merge`, `uml:partition`, `uml:interruptible`, `uml:structured`, `uml:expansionregion`, `uml:expansionnode` |
| Варіанти використання | `uml:usecase`, `uml:actor`                                                                                                                                                                                                                                                                                        |

## BPMN

`import "bpmn"`:

| Види             | Імена                                                                                                                                                                                                                                                            |
| ---------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Діяльності       | `bpmn:task`, `bpmn:usertask`, `bpmn:servicetask`, `bpmn:sendtask`, `bpmn:receivetask`, `bpmn:manualtask`, `bpmn:businessruletask`, `bpmn:scripttask`, `bpmn:subprocess`, `bpmn:transaction`, `bpmn:adhocsubprocess`, `bpmn:eventsubprocess`, `bpmn:callactivity` |
| Події            | `bpmn:start`, `bpmn:catch`, `bpmn:throw`, `bpmn:boundary`, `bpmn:end`                                                                                                                                                                                            |
| Шлюзи            | `bpmn:exclusive`, `bpmn:inclusive`, `bpmn:parallel`, `bpmn:complex`, `bpmn:eventbased`                                                                                                                                                                           |
| Дані             | `bpmn:dataobject`, `bpmn:datainput`, `bpmn:dataoutput`, `bpmn:datastore`, `bpmn:message`                                                                                                                                                                         |
| Артефакти        | `bpmn:annotation`, `bpmn:group`                                                                                                                                                                                                                                  |
| Смуги (swimlane) | `bpmn:pool`, `bpmn:lane`                                                                                                                                                                                                                                         |
| Хореографії      | `bpmn:choreographytask`, `bpmn:subchoreography`, `bpmn:callchoreography`                                                                                                                                                                                         |
| Розмови          | `bpmn:conversation`, `bpmn:subconversation`, `bpmn:callconversation`                                                                                                                                                                                             |

У BPMN кожному елементу нотації відповідає один вид. Те, що BPMN малює на ньому як позначку, є фактом, який каже елемент (факти перелічує сторінка [Бібліотека bpmn](../libraries/bpmn.md)).

### На чому побудовано решту

На `bpmn:event`, `bpmn:gateway` і `bpmn:data` побудовано решту видів, тож `style bpmn:event { … }` та `include bpmn:gateway` охоплюють кожну подію чи кожен шлюз. Жоден елемент не є одним із них, а оголосити такий — помилка, що перелічує види, які треба писати.

### Лінії BPMN

Звичайна `->` між вузлами потоку BPMN — це потік послідовності. Решта ліній — `-[bpmn:messageflow]->`, `-[bpmn:association]->`, `-[bpmn:dataassociation]->` і `-[bpmn:conversationlink]->`.

Наконечники асоціації — це її факт `towards`: `none`, `target` або `both`.

Асоціація може закінчуватися на лінії з іменем: `note -[bpmn:association]-> pay` — це нотатка на потоці послідовності. Інша лінія bpmn, що закінчується на лінії, викликає попередження, бо BPMN таких не має. Експорт записує кожну лінію, що закінчується на лінії, як асоціацію.

### Імена до цієї версії

Імена бібліотеки до цієї версії (`bpmn:user_task`, `bpmn:intermediate_catch_event_timer`, `-[bpmn:message]->`, …) — це помилки, що показують, що писати тепер: `bpmn:catch trigger timer, or bpmn:boundary trigger timer on the activity it is on`.

| Де стоїть старе ім’я                               | Помилка                                                                                      |
| -------------------------------------------------- | -------------------------------------------------------------------------------------------- |
| Правило стилю, оголошення виду чи селектор подання | Називає лише вид, бо ці записи не приймають фактів, і каже, як тепер записують його елементи |
| `shape`                                            | Каже записати його елементи як цей вид                                                       |

## CMMN

`import "cmmn"`:

| Види                      | Імена                                                                                   |
| ------------------------- | --------------------------------------------------------------------------------------- |
| План справи               | `cmmn:caseplan`, `cmmn:stage`, `cmmn:planfragment`                                      |
| Завдання                  | `cmmn:task`, `cmmn:humantask`, `cmmn:processtask`, `cmmn:casetask`, `cmmn:decisiontask` |
| Віха                      | `cmmn:milestone`                                                                        |
| Слухачі подій             | `cmmn:eventlistener`, `cmmn:timereventlistener`, `cmmn:usereventlistener`               |
| Елемент матеріалів справи | `cmmn:casefileitem`                                                                     |
| Критерії (sentry)         | `cmmn:entrycriterion`, `cmmn:exitcriterion`, кожен `on` елементі плану                  |
| Анотація                  | `cmmn:annotation`                                                                       |

## DMN

`import "dmn"`: `dmn:decision`, `dmn:businessknowledgemodel`, `dmn:decisionservice`, `dmn:inputdata`, `dmn:knowledgesource`, `dmn:annotation`, `dmn:group`.

## ER

`import "er"`: `er:entity`, `er:attribute`, `er:relationship`, `er:associative`, `er:category`, `er:arc`.

## Блок-схеми

`import "flowchart" as fc`:

| Види                                                 | Імена                                                                                                                                                                                                        |
| ---------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Операції, побудовані на `process`                    | `fc:predefined`, `fc:preparation`, `fc:manual`, `fc:auxiliary`, `fc:merge`, `fc:extract`, `fc:collate`, `fc:sort`, `fc:delay`                                                                                |
| Дані й носії: `fc:data` та види, побудовані на ньому | `fc:data`, `fc:document`, `fc:documents`, `fc:manualinput`, `fc:card`, `fc:carddeck`, `fc:cardfile`, `fc:papertape`, `fc:tape`, `fc:drum`, `fc:disk`, `fc:internal`, `fc:stored`, `fc:offline`, `fc:display` |
| Керування потоком                                    | `fc:parallel`, `fc:loop`                                                                                                                                                                                     |
| Анотації                                             | `fc:comment`                                                                                                                                                                                                 |

Операції блок-схеми побудовано на `process`, а її носії — на `fc:data`, тож `style process { … }` та `include fc:data` охоплюють їх усі.

## AWS

`import "aws"`:

| Види                                                                                           | Імена                                                                                                                                                     |
| ---------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 302 сервіси AWS за категоріями, побудовані на `database`, `queue`, `container` або `component` | `aws:lambda`, `aws:s3`, `aws:dynamodb`, `aws:sqs`, `aws:eks`, …                                                                                           |
| 445 ресурсів, побудованих на виді свого сервісу                                                | `aws:ec2instance`, `aws:s3bucket`, `aws:iamrole`, …                                                                                                       |
| Інші вигляди, як фігури                                                                        | `aws:users`, `aws:internetalt1`, …                                                                                                                        |
| Сервіс, якого бібліотека не перелічує                                                          | `aws:service` (факт `category`)                                                                                                                           |
| Групи, побудовані на `group`                                                                   | `aws:cloud`, `aws:region`, `aws:availabilityzone`, `aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`, `aws:autoscalinggroup`, … |

## Google Cloud

`import "gcp"`:

| Види                                                                                                       | Імена                                                                                              |
| ---------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------- |
| 205 продуктів Google Cloud за категоріями, побудованих на `database`, `queue`, `container` або `component` | `gcp:cloudrun`, `gcp:cloudsql`, `gcp:bigquery`, `gcp:pubsub`, `gcp:gke`, …                         |
| Продукт, якого бібліотека не перелічує                                                                     | `gcp:product` (факт `category`)                                                                    |
| Межі, побудовані на `group`                                                                                | `gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`, `gcp:instancegroup`, `gcp:pod` |

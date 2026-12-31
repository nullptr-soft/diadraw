# Бібліотека bpmn

`import "bpmn"` дає елементи BPMN 2.0, по одному виду на кожен. Те, що BPMN малює як позначку, — це факт, який указує елемент: `trigger timer`, `loop parallel`. Версія 1.1.0 має 41 вид, 4 види зв’язків і 2 фрагменти.

```diadraw example
import "bpmn"

model {
  received = bpmn:start "Order received" trigger message
  check = bpmn:usertask "Check stock" loop parallel
  ok = bpmn:exclusive "In stock?"
  ship = bpmn:servicetask "Ship"
  sorry = bpmn:sendtask "Apologise"
  done = bpmn:end "Done"
  received -> check
  check -> ok
  ok -> ship "yes" condition "in stock"
  ok -> sorry "no" default true
  ship -> done
  sorry -> done
}

view process {
  include *
}
```

## Усі види

[Усі види бібліотеки bpmn](../../assets/builtin/bpmn/diadraw-library.json)

### Усі види ліній

[Усі види ліній бібліотеки bpmn](../../assets/builtin/bpmn/diadraw-library.json#relationships)

## Види

| Група            | Види                                                                     |
| ---------------- | ------------------------------------------------------------------------ |
| Діяльності       | `task`, сім типізованих завдань, побудованих на ньому, та `callactivity` |
| Підпроцеси       | `subprocess` і три побудовані на ньому види, як-от `transaction`         |
| Події            | `start`, `catch`, `throw`, `boundary` і `end`, побудовані на `event`     |
| Шлюзи            | П’ять, як-от `exclusive` і `parallel`, побудованих на `gateway`          |
| Дані             | Чотири, побудовані на `data`, як-от `dataobject`, та `message`           |
| Артефакти        | `annotation` і `group`                                                   |
| Смуги (swimlane) | `pool` і `lane`                                                          |
| Хореографії      | `choreographytask`, `subchoreography` і `callchoreography`               |
| Розмови          | `conversation` і два побудовані на ньому види                            |

Це групи, під якими застосунки перелічують ці види. Довідник мови перелічує кожне ім’я, з підпроцесами серед діяльностей ([Види вбудованих бібліотек](../dsl/built-in-library-kinds.md#bpmn)), і каже, що малюється за яким фактом ([Що малюють вбудовані бібліотеки](../dsl/library-drawings.md#bpmn)).

Вид, побудований на іншому, бере його факти, тож `usertask` має `loop` завдання. Нотація — це оригінальні малюнки, складені з 65 частин бібліотеки.

`event`, `gateway` і `data` мають `abstract: true`. Жоден елемент не є одним із них:

```text
"bpmn:event" is what other kinds are built on; write one of them: bpmn:start, bpmn:catch,
bpmn:throw, bpmn:boundary or bpmn:end
```

## Факти діяльності

| Факт           | Значення                                     | Намальовано внизу блока                            |
| -------------- | -------------------------------------------- | -------------------------------------------------- |
| `loop`         | `none`, `standard`, `parallel`, `sequential` | Стрілка циклу, вертикальні або горизонтальні риски |
| `compensation` | `true` або `false`                           | Позначка перемотування назад                       |

`task`, `subprocess`, `callactivity` і побудовані на них види приймають обидва факти. Три види хореографії приймають `loop`.

У видах виклику `calls` каже, що саме викликається. Перше значення — те, яке вид має без цього факту:

| Вид                | Значення `calls`                                                              |
| ------------------ | ----------------------------------------------------------------------------- |
| `callactivity`     | `process`, `task`, `usertask`, `manualtask`, `scripttask`, `businessruletask` |
| `callchoreography` | `choreography`, `choreographytask`                                            |
| `callconversation` | `conversation`, `collaboration`                                               |

`process`, `choreography` і `collaboration` малюються з плюсом.

## Факти події

`trigger` — це позначка в кільці події. Кожен вид події має власні значення, і перше — те, яке він має без цього факту:

| Вид        | Значення `trigger`                                                                                                           |
| ---------- | ---------------------------------------------------------------------------------------------------------------------------- |
| `start`    | `none`, `message`, `timer`, `conditional`, `signal`, `multiple`, `parallelmultiple`, `error`, `escalation`, `compensation`   |
| `catch`    | `message`, `timer`, `conditional`, `link`, `signal`, `multiple`, `parallelmultiple`                                          |
| `throw`    | `none`, `message`, `escalation`, `compensation`, `link`, `signal`, `multiple`                                                |
| `boundary` | `message`, `timer`, `escalation`, `error`, `cancel`, `compensation`, `conditional`, `signal`, `multiple`, `parallelmultiple` |
| `end`      | `none`, `message`, `escalation`, `error`, `cancel`, `compensation`, `signal`, `terminate`, `multiple`                        |

`start` і `boundary` приймають також `interrupting`. З `interrupting false` кільце штрихове.

`boundary` записують з `on` і його діяльністю. Це каже, до чого належить подія, але розміщує її однаково подання ([Прикріплені елементи](../dsl/attached-elements.md)).

## Інші факти

| Факт                 | Види                                    | Що каже                                              |
| -------------------- | --------------------------------------- | ---------------------------------------------------- |
| `instantiate`        | `receivetask`, `eventbased`             | Запускає новий екземпляр процесу                     |
| `parallel`           | `eventbased`                            | Початковий шлюз чекає на всі свої події              |
| `collection`         | `dataobject`, `datainput`, `dataoutput` | Є колекцією: три риски                               |
| `state`              | `dataobject`, `datainput`, `dataoutput` | Його стан, намальований під іменем: `[paid]`         |
| `multiple`           | `pool`                                  | Багато учасників того самого виду: три риски         |
| `party`, `initiator` | Три види хореографії                    | Пули на її стрічках і той, стрічку якого не затінено |

`party` пишуть один раз для кожного пулу: `party buyer party seller` ([Факти видів](../dsl/kind-facts.md)).

## Лінії

Звичайна `->` між вузлами потоку — це потік послідовності. Бібліотека дає їй два факти ([Звичайні лінії](relationships.md#звичайні-лінії)):

| Факт            | Як намальовано                                          |
| --------------- | ------------------------------------------------------- |
| `condition "…"` | Малий ромб на початку потоку, що виходить із діяльності |
| `default true`  | Скісна риска впоперек початку потоку                    |

Чотири види зв’язків:

| Вид                | Як намальовано                                          |
| ------------------ | ------------------------------------------------------- |
| `messageflow`      | Штрихова, від порожнього кола до порожнього наконечника |
| `association`      | Пунктирна                                               |
| `dataassociation`  | Пунктирна, з відкритим наконечником                     |
| `conversationlink` | Товста лінія                                            |

Два з них приймають факт:

- `messageflow` називає `message`, тобто `bpmn:message`, яке він несе.
- `association` каже `towards none`, `towards target` або `towards both`, і від цього залежать її наконечники. Вид указує `twoWay: "towards both"` ([Факти](relationships.md#факти)).

## Фрагменти

| Фрагмент            | Що він додає                                                                                 |
| ------------------- | -------------------------------------------------------------------------------------------- |
| Approval loop       | Початок за повідомленням, завдання перевірки та виключний шлюз, від якого потік повертається |
| Task with a timeout | Завдання користувача з граничною подією таймера, яка веде до завдання ескалації              |

## Імпорт та експорт

| Що                   | Що робить                                                                          |
| -------------------- | ---------------------------------------------------------------------------------- |
| Імпорт BPMN          | Записує ці види та їхні факти, а кожен ідентифікатор зберігає як `prop "bpmn.id"`  |
| Експорт BPMN         | Записує види та факти назад як елементи й атрибути BPMN                            |
| Імпорт із draw.io    | Читає палітру BPMN із draw.io як ці види: її позначки як факти, її доріжки як `in` |
| Відповідність `bpmn` | Записує вид для кожного з 39 типів елементів BPMN, як-от `userTask`                |

## Імена до версії 1.1

До версії 1.1 бібліотека мала фігуру для кожної позначки, як-от `user_task` і `start_event_timer`, та лінію `message`. Її `renamed` перелічує 140 таких видів і 2 види зв’язків, тож старе ім’я — це помилка, яка каже, що писати ([Перейменовані види](manifest.md#перейменовані-види)):

```text
"bpmn:user_task" was renamed: write bpmn:usertask
```

[Код DiaDraw](../guide/code.md#бібліотеки-які-записує-скрипт) каже, який скрипт записує цю бібліотеку.

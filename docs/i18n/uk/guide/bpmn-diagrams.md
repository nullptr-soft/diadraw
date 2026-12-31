# Діаграми BPMN

Діаграма BPMN крок за кроком показує, хто що робить у процесі. Її символи беруться з бібліотеки `bpmn`, по одному виду на кожен.

```diadraw example
import "bpmn"

model {
  received = bpmn:start "Order received" trigger message
  check = bpmn:usertask "Check stock"
  ok = bpmn:exclusive "In stock?"
  ship = bpmn:servicetask "Ship"
  sorry = bpmn:sendtask "Apologise"
  done = bpmn:end "Done"

  received -> check
  check -> ok
  ok -> ship "yes"
  ok -> sorry "no" default true
  ship -> done
  sorry -> done
}

view process {
  include *
  layout direction right
}
```

## Символи

| Що намалювати              | Напишіть                                                                                    |
| -------------------------- | ------------------------------------------------------------------------------------------- |
| Початок і кінець           | `bpmn:start "Order received"`, `bpmn:end "Done"`                                            |
| Завдання                   | `bpmn:task "Pack"`, або `bpmn:usertask` для людини, `bpmn:servicetask` для програми та інші |
| Вибір одного шляху         | `bpmn:exclusive "In stock?"`                                                                |
| Шляхи, що йдуть паралельно | `bpmn:parallel ""`, один розділяє, другий з’єднує                                           |
| Процес усередині процесу   | `bpmn:subprocess "Pay" { … }`                                                               |
| Документ, сховище даних    | `bpmn:dataobject "Invoice"`, `bpmn:datastore "Orders"`                                      |
| Зауваження                 | `bpmn:annotation "Within a day"`                                                            |

Те, що BPMN малює всередині символу, — це слово після його імені: `trigger message` на події — це конверт, `trigger timer` — годинник, а `loop parallel` на завданні — три риски.

[Бібліотека bpmn](../libraries/bpmn.md) описує решту з 41 виду й усі такі слова.

## Лінії

| Що намалювати                       | Напишіть                                 |
| ----------------------------------- | ---------------------------------------- |
| Порядок кроків                      | `check -> ok`                            |
| Шлях, коли жоден інший не підходить | `ok -> sorry "no" default true`          |
| Повідомлення до іншого пулу         | `order -[bpmn:messageflow]-> seller`     |
| Документ кроку                      | `invoice -[bpmn:dataassociation]-> bill` |

## Пули, доріжки та граничні події

| Що намалювати               | Напишіть                                              |
| --------------------------- | ----------------------------------------------------- |
| Пул зі своїми кроками       | `shop = bpmn:pool "Web shop" { … }`                   |
| Доріжка                     | `sales = bpmn:lane "Sales"`, у пулі                   |
| Доріжка, у якій стоїть крок | `in sales` наприкінці рядка кроку                     |
| Подія на краю завдання      | `late = bpmn:boundary "2 days" on ship trigger timer` |

З `layout direction right` доріжки лежать одна над одною, як їх малюють інструменти BPMN.

DiaDraw сам не ставить подію на край завдання. Для цього намалюйте процес вручну у [фіксованому поданні](fixed-views.md).

## На полотні

| Щоб                    | Зробіть це                                                                         |
| ---------------------- | ---------------------------------------------------------------------------------- |
| Додати символ          | **Add shape**, а потім **BPMN**. Види зібрано в групи, як-от Activities і Gateways |
| Змінити, чим є символ  | Виберіть його та інший **Kind** у панелі Properties                                |
| Задати тригер або цикл | Виберіть елемент і напишіть `trigger timer` у полі **Facts** панелі Properties     |
| З’єднати два кроки     | Перетягніть круглий маркер одного на інший                                         |

## Що далі

- У **File ▸ Examples… ▸ BPMN** є [два процеси](examples.md#bpmn) з пулами й доріжками.
- [Імпорт та експорт](import-export.md#bpmn-dmn-і-cmmn) читає файл `.bpmn` і записує його назад.

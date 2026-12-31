# Діаграми послідовності

Діаграма послідовності показує, хто кому яке повідомлення надсилає і в якому порядку. У DiaDraw це `scenario`, тобто список кроків у моделі, і подання, яке його малює.

```diadraw example
model {
  user = person "Shopper"
  web = container "Web shop"
  pay = system "Payments"

  checkout = scenario "Check out" {
    user -> web "Pay now"
    activate web
    web -> pay "charge(card)"
    alt "accepted" {
      pay --> web "paid"
      web --> user "Thank you"
    } else "declined" {
      pay --> web "declined"
      web --> user "Try another card"
    }
    deactivate web
  }
}

view checkout of checkout {
  autonumber
}
```

Блоки належать моделі, тож той самий `web` може стояти в поданні C4 і в багатьох сценаріях.

## Кроки

| Що намалювати                       | Напишіть                                           |
| ----------------------------------- | -------------------------------------------------- |
| Виклик                              | `user -> web "Pay now"`                            |
| Повідомлення, на яке ніхто не чекає | `web ->> mail "receipt"`                           |
| Відповідь                           | `web --> user "Thank you"`                         |
| Смуга, поки хтось зайнятий          | `activate web`, а згодом `deactivate web`          |
| Вибір                               | `alt "accepted" { … } else "declined" { … }`       |
| Те, що може статися                 | `opt "has a coupon" { … }`                         |
| Повторення                          | `loop "for each line" { … }`                       |
| Те, що відбувається одночасно       | `par "stock" { … } else "mail" { … }`              |
| Нотатка                             | `note "sent within a minute" right of web`         |
| Лінія впоперек діаграми             | `divider "Later"`                                  |
| Учасник, який долучається пізніше   | `web -> new session "open"`, із `session` у моделі |

Усі кроки, разом із тими, що їх вживає лише UML, описано в розділі [Сценарії](../dsl/scenarios.md).

## Подання

| Щоб                                                  | Напишіть у поданні   |
| ---------------------------------------------------- | -------------------- |
| Пронумерувати повідомлення                           | `autonumber`         |
| Вибрати порядок ліній життя                          | `order user web pay` |
| Не показувати учасника                               | `exclude pay`        |
| Намалювати натомість пронумеровані лінії між блоками | `layout layered`     |

## На полотні

| Щоб                        | Зробіть це                                                        |
| -------------------------- | ----------------------------------------------------------------- |
| Почати нову                | Виберіть **New sequence diagram…** у списку подань                |
| Додати повідомлення        | Перетягніть від однієї лінії життя до іншої                       |
| Додати інший крок          | **Add…** у панелі **Steps**, у Properties                         |
| Перемістити крок           | Перетягніть його вгору або вниз                                   |
| Змінити повідомлення       | Пишіть у його рядку в панелі Steps                                |
| Пронумерувати повідомлення | Клацніть порожнє місце полотна й позначте **Number the messages** |

Панель описано на сторінці [Редагування кроків діаграми послідовності](scenario-steps.md).

## Що далі

- **File ▸ Examples… ▸ UML ▸ Sequence checkout** — це [більший приклад](examples.md#uml).
- [Імпорт та експорт](import-export.md) читає діаграми послідовності Mermaid і PlantUML.

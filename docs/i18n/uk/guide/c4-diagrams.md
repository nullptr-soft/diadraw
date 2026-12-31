# Діаграми C4

Модель C4 описує програмне забезпечення на чотирьох рівнях: від людей навколо системи до її компонентів. У DiaDraw усі рівні — це одна модель. Блок містить те, що в ньому, а кожен рівень — це подання.

```diadraw example
model {
  client = person "Customer"
  bank = system "Internet banking" {
    web = container "Web app" classifier "React"
    api = container "API" classifier "Java"
    db = database "Accounts" classifier "PostgreSQL"
  }
  mail = system "E-mail" tag "external"

  client -> bank.web "uses"
  bank.web -> bank.api "calls" classifier "JSON/HTTPS"
  bank.api -> bank.db "reads and writes"
  bank.api -> mail "sends e-mail"
}

view context {
  include client bank mail
}

view containers of bank {
  include **
  layout direction right
}
```

Жодну лінію не доводиться малювати двічі. Подання контексту показує клієнта з’єднаним із банком, бо клієнт з’єднаний із чимось усередині банку.

## Блоки

| Що намалювати            | Напишіть                                                           |
| ------------------------ | ------------------------------------------------------------------ |
| Людина                   | `client = person "Customer"`                                       |
| Програмна система        | `bank = system "Internet banking"`                                 |
| Контейнер                | `api = container "API" classifier "Java"`, усередині своєї системи |
| Компонент                | `login = component "Sign-in"`, усередині свого контейнера          |
| База даних або черга     | `db = database "Accounts"`, `jobs = queue "Jobs"`                  |
| Щось поза вашою системою | `tag "external"` після імені. Такий блок сірий                     |
| Для чого він             | `description "Shows the balance"` після імені                      |

`classifier` — це технологія. Жодному з цих елементів бібліотека не потрібна.

## Подання

| Діаграма C4      | Подання                                                                         |
| ---------------- | ------------------------------------------------------------------------------- |
| Контекст системи | `view context { include client bank mail }`                                     |
| Контейнери       | `view containers of bank { include ** }`                                        |
| Компоненти       | `view components of bank.api { include ** }`                                    |
| Динамічна        | [Сценарій на блоках](../dsl/scenarios.md#сценарій-на-блоках)                    |
| Розгортання      | Види з [бібліотеки c4](../libraries/c4.md): середовища, вузли та запущені копії |

`of bank` малює те, що всередині банку. `include **` додає людей і системи, з якими він спілкується, а `include *` їх пропускає. Інші способи вибрати, що показує подання, описано в розділі [Подання](../dsl/views-and-scenarios.md).

## На полотні

| Щоб                                 | Зробіть це                                                       |
| ----------------------------------- | ---------------------------------------------------------------- |
| Додати людину, систему чи контейнер | **Add shape**. Вони серед звичайних фігур                        |
| Помістити контейнер у систему       | Виберіть **Diagram ▸ Open inside** на системі й додайте його там |
| Зазначити технологію                | Виберіть елемент і заповніть **Classifiers** у панелі Properties |
| Перенести блок в інший              | Перетягніть його всередину. Див. [Переміщення блоків](moving.md) |
| Перейти до іншого подання           | Список подань над полотном                                       |

## Що далі

- У **File ▸ Examples… ▸ C4** є [чотири діаграми](examples.md#c4) для початку.
- Застосунок у браузері, застосунок у телефоні та розгортання мають власні малюнки в [бібліотеці c4](../libraries/c4.md).
- [Імпорт та експорт](import-export.md) читає Structurizr і C4-PlantUML.

# Малювання ER-діаграм на полотні

Бібліотека er дає діаграмі «сутність — зв’язок» її види: сутності з атрибутами, зв’язки, асоціативні сутності, набори категорій та виключні дуги. У вебзастосунку й настільному застосунку ви додаєте їх, розміщуєте атрибути в сутності, малюєте між двома сутностями правильну лінію та вибираєте кардинальність кожного кінця, і все це без набору тексту.

```diadraw example
import "er"

model {
  customer = er:entity "Customer" {
    id = er:attribute "id" key true
    name = er:attribute "name"
  }
  purchase = er:entity "Order" {
    number = er:attribute "number" key true
    customer_id = er:attribute "customer_id" foreign true
  }
  product = er:entity "Product"
  item = er:associative "Order line" {
    quantity = er:attribute "quantity"
  }
  customer -[er:relates]-> purchase "places"
    source multiplicity "1"
    target multiplicity "0..*"
  purchase -[er:participates]-> item
    source multiplicity "1"
    target multiplicity "1..*"
  product -[er:participates]-> item
}

view main {
  include *
}
```

| Щоб                         | Зробіть це                                                  | Що записується                              |
| --------------------------- | ----------------------------------------------------------- | ------------------------------------------- |
| Додати сутність             | Виберіть **Entity** в **Add shape**, у групі **ER**         | `entity1 = er:entity "New entity"`          |
| Додати атрибут              | Виберіть сутність, а потім там **Attribute**                | `attribute1 = er:attribute "New attribute"` |
| Пов’язати дві сутності      | Намалюйте між ними лінію                                    | `customer -[er:relates]-> purchase`         |
| Задати кардинальність кінця | Виберіть її в розділі **Ends** панелі Properties цієї лінії | `target multiplicity "0..*"`                |
| Позначити ключ              | Напишіть `key true` у полі **Facts** атрибута               | `id = er:attribute "id" key true`           |

[Бібліотека er](../libraries/er.md) розповідає, що означає й малює кожен вид.

## Додавання сутностей і атрибутів

**Add shape** показує бібліотеку під назвою **ER**, у трьох групах. Сам список описано в розділі [Додавання символу](flowcharts.md#додавання-символу).

| Група                      | Її види                                  |
| -------------------------- | ---------------------------------------- |
| Entities and relationships | Entity, Relationship, Associative entity |
| Attributes                 | Attribute                                |
| Subtypes                   | Category set, Exclusive arc              |

Клацніть вид, щоб додати його. Перший додає й `import "er"`, а Undo прибирає обидва рядки за два кроки.

### Куди потрапляє атрибут

Атрибут — це рядок своєї сутності, тож **Attribute** додає його туди, де йому місце:

| Що вибрано                                 | Куди потрапляє новий атрибут     |
| ------------------------------------------ | -------------------------------- |
| Сутність, зв’язок або асоціативна сутність | Усередину                        |
| Атрибут                                    | Поруч із ним, у ту саму сутність |
| Нічого або щось інше                       | У модель, як будь-який інший вид |

Новий атрибут залишається вибраним. Тож, вибираючи Attribute знову і знову, ви заповнюєте рядки сутності один за одним:

```
customer = er:entity "Customer" {
  attribute1 = er:attribute "New attribute"
  attribute2 = er:attribute "New attribute"
}
```

Щоб змінити порядок рядків, виберіть один і натисніть Alt+↑ або Alt+↓ (⌥↑ і ⌥↓ на Mac) або виберіть **Move up** чи **Move down** в **Edit › Order**.

### Складені атрибути

Складений атрибут має власні атрибути, з відступом під ним:

```
customer = er:entity "Customer" {
  id = er:attribute "id" key true
  address = er:attribute "address" {
    street = er:attribute "street"
    city = er:attribute "city"
  }
}
```

Розмістіть ці атрибути в рядках під ним, виберіть перший, а потім **Edit › Order › Move into the row above**, і те саме для наступного. **Move out of its row** повертає атрибут у таблицю, після рядка, у якому він був. Обидві команди є і в меню полотна.

Ідентифікатор перенесеного атрибута змінюється разом із ним, `customer.street` стає `customer.address.street`, а з ним і все в документі, що його називає.

### Ключі та інші факти

Чи є атрибут ключем або зовнішнім ключем — це його факт. Виберіть атрибут і напишіть факт у полі **Facts**, у розділі **Advanced** панелі [Properties](panels.md#панель-properties), по одному в рядку:

| У полі Facts      | Що записується                                          | Як малюється рядок         |
| ----------------- | ------------------------------------------------------- | -------------------------- |
| `key true`        | `id = er:attribute "id" key true`                       | Підкреслений, після **PK** |
| `foreign true`    | `customer_id = er:attribute "customer_id" foreign true` | Після **FK**               |
| `alternate "AK1"` | `email = er:attribute "email" alternate "AK1"`          | Після **AK1**              |

Поле називає факти, які має вид. Для атрибута це `key`, `partial`, `alternate`, `foreign`, `multivalued`, `derived` і `optional`.

## Лінії між сутностями

Намалюйте лінію між двома елементами, і вона отримає той вид, яким бібліотека з’єднує їхні види:

| Між чим                                     | Лінія стає                                                        |
| ------------------------------------------- | ----------------------------------------------------------------- |
| Дві сутності або дві асоціативні сутності   | `er:relates`, бінарний зв’язок                                    |
| Два атрибути                                | Теж `er:relates`, зовнішній ключ, намальований від рядка до рядка |
| Сутність і зв’язок або асоціативна сутність | `er:participates`                                                 |
| Щось інше                                   | Звичайна лінія (`->`)                                             |

```
customer -[er:relates]-> purchase
purchase.customer_id -[er:relates]-> customer.id
student -[er:participates]-> enrolment
```

Лінія `er:participates` записується від сутності, хоч би в який бік ви її малювали.

Щоб намалювати підтип, виберіть лінію і введіть або виберіть `er:subtype` у полі **Kind**, у розділі **Advanced** її панелі Properties.

Бібліотека вказує, які види з’єднує кожен її вид ліній, у `connects` свого маніфесту, тож ваша власна бібліотека може робити так само ([Види зв’язків у маніфесті](../libraries/relationships.md#лінії-намальовані-на-полотні)).

## Кардинальність на кожному кінці

Виберіть лінію й відкрийте розділ **Ends** у панелі Properties. **Source multiplicity** і **Target multiplicity** пропонують те, що малює вид лінії. Для `er:relates` та `er:participates` це:

| Кратність     | Означає         |
| ------------- | --------------- |
| `1`           | Рівно один      |
| `0..1`        | Нуль або один   |
| `1..*`        | Один або більше |
| `0..*`        | Нуль або більше |
| `*`, `N`, `M` | Багато          |

Кожна малюється своєю «воронячою лапкою»:

```
customer -[er:relates]-> purchase
  source multiplicity "1"
  target multiplicity "0..*"
```

Можна ввести будь-яку іншу кратність, як-от `2..5`. Її буде намальовано на кінці текстом. Лінія іншого виду не пропонує списку, і її кратності вводять вручну.

## Набори категорій та виключні дуги

**Category set** і **Exclusive arc** в Add shape додають набір або дугу. Їхній малюнок залежить від ліній, що до них належать: ліній підтипів для набору, ліній зв’язків для дуги.

Щоб лінія належала до набору чи дуги, виберіть її та напишіть ім’я набору чи дуги в полі **In groups**, у розділі **Advanced** її панелі Properties:

```
byKind = er:category "kind"
individual -[er:subtype]-> customer in byKind
company -[er:subtype]-> customer in byKind
```

[Набори категорій та виключні дуги](../dsl/category-sets-and-exclusive-arcs.md) розповідають, як малюється кожне з них.

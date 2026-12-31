# Код DiaDraw

Для тих, хто змінює DiaDraw або викликає його з власної програми. Щоб малювати діаграми, нічого з цієї сторінки не потрібно.

Код лежить у [репозиторії DiaDraw](https://github.com/nullptr-soft/diadraw), за [ліцензією MIT](../../README.md#licensing).

## З чого почати

| Що ви хочете                                   | Прочитайте                                                                                                        |
| ---------------------------------------------- | ----------------------------------------------------------------------------------------------------------------- |
| Перевіряти чи малювати діаграми з програми     | Пакети для [Python](python.md), [Node.js](../../bindings/node/README.md) та [Rust](../../bindings/rust/README.md) |
| Малювати діаграми на вебсторінці               | [Діаграми в Markdown](markdown.md)                                                                                |
| Зрозуміти, як частини пов’язані між собою      | [Архітектура](../architecture.md)                                                                                 |
| Дізнатися, чому щось зроблено саме так         | [Рішення](../decisions/README.md), кожне на одній короткій сторінці                                               |
| Змінити мову                                   | [Принципи DSL](../dsl-principles.md)                                                                              |
| Виправити сторінку цього сайту                 | Посилання **Редагувати сторінку** внизу сторінки                                                                  |
| Додати Google Drive і OneDrive у власну збірку | [Налаштування Google Drive і OneDrive](../cloud-storage-setup.md)                                                 |
| Випустити версію                               | [Випуск версії](../releasing.md)                                                                                  |
| Повідомити про помилку чи щось запропонувати   | [Повідомлення про помилки та відгуки](feedback.md)                                                                |

## Як це побудовано

Усі застосунки й пакети запускають одне ядро, написане на C++. Вебзастосунок, настільний застосунок і VS Code завантажують його як WebAssembly.

```diadraw example title="Від тексту до зображення й назад"
model {
  text = process "The text"
  document = process "The model"
  geometry = process "A view, laid out"
  picture = process "The picture"

  text -> document "parse"
  document -> geometry "lay out"
  geometry -> picture "render"
  picture -> text "an edit on the canvas"
}

view main {
  include *
  layout direction right
}
```

| Папка             | Вміст                                                                            |
| ----------------- | -------------------------------------------------------------------------------- |
| `src/`            | Ядро: [як його збирати й тестувати](../../src/README.md)                         |
| `src/apps/`       | Вебзастосунок, настільний застосунок, розширення VS Code і застосунок Confluence |
| `bindings/`       | Пакети для Python, Node.js і Rust                                                |
| `assets/builtin/` | Вихідні файли вбудованих бібліотек                                               |
| `corpus/`         | Діаграми, які читають тести                                                      |
| `docs/`           | Текст цих сторінок                                                               |
| `site/`           | [Сайт](../../site/README.md)                                                     |

Повну карту має [README репозиторію](../../README.md#repository-map).

## Збирання й тести

Потрібні CMake 3.25 або новіший, Ninja, компілятор C++20 і Node 20 або новіший; для сайту потрібен Node 22.23.4 або новіший. Команди, позначені зірочкою, потребують ще й [Emscripten](../../src/README.md#build), щоб зібрати ядро як WebAssembly.

| Щоб                                                    | Запустіть                                                    |
| ------------------------------------------------------ | ------------------------------------------------------------ |
| Зібрати ядро та командний рядок і запустити їхні тести | `cmake --workflow --preset core`                             |
| Встановити те, що потрібно коду JavaScript             | `npm ci`                                                     |
| Зібрати те, що малює діаграми сайту                    | `npx turbo run build --filter=@diadraw/markdown` ★           |
| Запустити вебзастосунок, поки ви його змінюєте         | `npm run dev:web` ★                                          |
| Запустити сайт, поки ви його змінюєте                  | `npm ci --prefix site`, один раз, а потім `npm run dev:site` |
| Перевірити формат і правила                            | `npm run check`                                              |
| Протестувати код JavaScript                            | `npm test` ★                                                 |

## Як читається текст

| Частина                                  | Що робить                                                                                                         |
| ---------------------------------------- | ----------------------------------------------------------------------------------------------------------------- |
| [`diadraw.grammar`](../diadraw.grammar)  | Описує граматику в нотації Lezer, для довідки. Ніщо її не компілює                                                |
| Парсер, `src/dsl/src/syntax.cpp`         | Написаний вручну й після помилки читає далі. Він будує дерево, яке описує граматика, з тими самими іменами вузлів |
| `parse(source)`, `src/dsl/src/lower.cpp` | Перетворює дерево на модель. Також повертає помилки, попередження та місце кожної речі в тексті                   |
| `print(model)`                           | Записує модель як текст. Кожен файл корпусу після повторного читання той самий                                    |

Відкриті роботи над мовою є у [списку завдань](../backlog.md#dsl).

## Імена в моделі

`parse` дає програмі документ як модель, тобто об’єкт, який можна записати і як JSON. Кожну його частину описує [`src/wasm/src/types.ts`](../../src/wasm/src/types.ts). Більшість імен — це слова мови. Головні, які ними не є:

| У тексті                                        | У моделі                                                                    |
| ----------------------------------------------- | --------------------------------------------------------------------------- |
| Підпис елемента, групи чи сценарію              | `name`                                                                      |
| `classifier`, `tag`                             | `classifiers` і `tags`, два списки                                          |
| `model "Shop"`                                  | `title`                                                                     |
| `attribute "x"` під елементом                   | `compartments`, кожна з `name` і своїми `lines`                             |
| `scenario`, `theme … extends`, `kind`, `style`  | `scenarios`, `themes`, `kinds` і `styles`, списки моделі                    |
| `extends` теми, вид, на якому побудовано `kind` | `extends` і `base`                                                          |
| `view v of shop`, подання елемента              | `scope` подання                                                             |
| `view v of login`, подання сценарію             | `scenario` подання                                                          |
| `include container tag "x"`, `align tag "db"`   | `kind:container tag:x` в `include` подання і `tag:db` в `elements` вказівки |
| `prop "k" "v"`                                  | `properties`                                                                |
| `group "Build" { … }`                           | `groups` моделі та `group` кожного елемента безпосередньо всередині         |
| `a <-> b`                                       | `bidirectional` зв’язку                                                     |
| `on` лінії, що має ім’я                         | `onRelationship` елемента                                                   |
| `style container tag "x" { … }`                 | `target` (`elements` або `relationships`), `kind`, `tag` і `style`          |
| `import "uml"`, бібліотека                      | `libraries` моделі                                                          |

Вказівки компонування подання — це список `hints`. Кожна має `kind`:

| У тексті                        | `kind`      | Що ще вона містить                                               |
| ------------------------------- | ----------- | ---------------------------------------------------------------- |
| `pin a below b`                 | `pin`       | `element`, `placement`, `reference`                              |
| `pin a b first`                 | `pinEnd`    | `elements` і `end`: `first` або `last`                           |
| `pin a at 10, 20 size 120, 60`  | `pinAt`     | `element`, `x`, `y`, а також `width` і `height`, якщо має розмір |
| `route a -> b via 1, 2`         | `route`     | `relationship`, `points`, `exit`, `entry`                        |
| `size a 200, 80`                | `size`      | `element`, `width`, `height`                                     |
| `rotate a 30`                   | `rotate`    | `element`, `degrees`                                             |
| `connector "A" a -> b`          | `connector` | `relationship`, `label`                                          |
| `align a b`                     | `align`     | `elements` і `axis`: `across`, `horizontal` або `vertical`       |
| `order a b`                     | `order`     | `elements`                                                       |
| `layout of api direction right` | `direction` | `element`, `direction`                                           |

Нотатки, тексти, рамки, легенди та стрілки подання — це список `decorations`. Кожен запис має `kind`, наприклад `note`, і те, що йому потрібно з цього:

| У тексті                | В оздобленні                                                                 |
| ----------------------- | ---------------------------------------------------------------------------- |
| Його ім’я та його текст | `name`, `text`                                                               |
| `right of a`            | `placement`, тут `right-of`, і `reference`                                   |
| `around a b`            | `around`                                                                     |
| `at 10, 20`             | `at`, точка                                                                  |
| `size 200, 80`          | `width`, `height`                                                            |
| `memo -> a`             | `from` і `to`, кожне з `id`, та `decoration: true`, якщо на кінці оздоблення |

## Бібліотеки в C++

`LibrarySet` містить бібліотеки, які імпортує документ. Ось його виклики:

| Виклик               | Що він дає                                                                                                |
| -------------------- | --------------------------------------------------------------------------------------------------------- |
| `renderer()`         | Те, що малюнку потрібно від бібліотек: фігури, види, види зв’язків, теми та нотації, як один `LibraryArt` |
| `theme_resolver()`   | Лише теми                                                                                                 |
| `notations()`        | Нотації всіх бібліотек, для списку вибору                                                                 |
| `notation_problem()` | Чому `notation` подання не можна намалювати                                                               |

Далі їх ведуть дві функції рендерера. `notation_art()` дає `LibraryArt` для одного подання, намальованого у своїй нотації. `create_measure(theme, shapes, kinds)` дає розміри елементів, що відповідають малюнку.

`RenderOptions` приймає частини `LibraryArt` під тими самими іменами, як-от `shapes` і `kinds`. `notations` там немає: нотація потрапляє в малюнок через `notation_art()`.

## Як збираються вбудовані бібліотеки

Папка з вихідними файлами кожної бібліотеки — `assets/builtin/<name>/`. Після зміни вбудуйте бібліотеки в ядро, для чого потрібен Emscripten:

```bash
npm run build -w @diadraw/wasm
node tools/gen/builtin_libraries.mjs
```

Записуються два типи файлів, які ядро компілює в себе:

| Файл, у `src/library/src/` | Вміст                                                                        |
| -------------------------- | ---------------------------------------------------------------------------- |
| `builtin/<name>.inc`       | Одна зібрана бібліотека, її JSON по одному значенню в рядку                  |
| `builtin_libraries.inc`    | Список: версія й опис кожної бібліотеки та її види з підписами й категоріями |

- Зміни в різних бібліотеках або в різних видах однієї бібліотеки зливаються без конфліктів.
- Ядро читає вбудовану бібліотеку лише тоді, коли документ або програма вперше її запитує.
- Щоб перелічити бібліотеки або види, які пропонує **Add shape**, воно читає лише список.

### Бібліотеки, які записує скрипт

П’ять папок із вихідними файлами генеруються. Змінюйте скрипт у `tools/gen/`, а не папку, і після нього запустіть `builtin_libraries.mjs`:

| Скрипт                                                    | З чого він записує папку                                                           |
| --------------------------------------------------------- | ---------------------------------------------------------------------------------- |
| `bpmn_library.mjs`, `cmmn_library.mjs`, `dmn_library.mjs` | Із самого скрипта                                                                  |
| `aws_library.mjs`                                         | З пакета іконок AWS (`--package`) і `aws_catalog.json`                             |
| `gcp_library.mjs`                                         | З двох архівів ZIP з іконками Google (`--core`, `--category`) і `gcp_catalog.json` |

Ще два записують імена, які читає імпорт, із файлів, які спершу треба завантажити:

- `aws_import_names.mjs` читає стандартну бібліотеку PlantUML (`--plantuml`), aws-icons-for-plantuml (`--aws-icons`), теми Structurizr (`--structurizr`) і `aws_import_names.json`.
- `gcp_import_names.mjs` читає стандартну бібліотеку PlantUML (`--plantuml`), теми Structurizr (`--structurizr`) і `gcp_import_names.json`.

Третій, `drawio_aws_names.mjs`, записує імена фігур AWS із draw.io. Він нічого не завантажує. Запускайте його та `aws_import_names.mjs` після `aws_library.mjs`, бо вони читають цю бібліотеку.

### Трафарети draw.io

`assets/drawio/` містить набори фігур draw.io, лише для збирання й тестів ([Трафарети draw.io](../libraries/drawio-stencils.md)). Папку створює скрипт із версії draw.io, яку він називає. Перша команда теж потребує Emscripten:

```bash
npm run build -w @diadraw/wasm
node tools/gen/drawio_stencils.mjs                   # downloads draw.io's files
node tools/gen/drawio_stencils.mjs --from ../drawio  # or reads a copy at that version
```

`diadraw lib build --drawio` створює окремі бібліотеки, а не таку папку.

# Діаграми в Markdown

Запишіть діаграму на сторінці Markdown як огороджений блок коду мовою `diadraw`, так само, як пишуть діаграми Mermaid. DiaDraw намалює її там, де показують сторінку:

````md
```diadraw
model {
  customer = person "Customer"
  shop = system "Shop"
  customer -> shop "places order"
}
```
````

Діаграма залишається текстом у вашій документації, тож її рецензують і версіонують разом зі сторінкою. На цьому сайті наступний блок малюється під час збирання:

```diadraw render
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db = database "Orders DB" classifier "Postgres"
  }
  customer -> shop.web "places order"
  shop.web -> shop.db "writes"
}

view checkout of shop {
  include *
  layout direction right
}
```

## Два способи малювати блоки

| Спосіб                                            | Як він працює                                                                                                        | Для чого                                                                        |
| ------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------- |
| [Під час збирання сайту](#під-час-збирання-сайту) | Плагін для вашого інструмента Markdown вставляє діаграму на сторінку як SVG. Читачі не завантажують жодного скрипта. | Сайти документації: Astro і Starlight, Docusaurus, Next.js, VitePress, Eleventy |
| [У браузері читача](#у-браузері-читача)           | Один скрипт, `diadraw.js`, знаходить блоки на сторінці й малює їх.                                                   | Вікі, рушій блогу, CMS: усе, до чого не можна додати плагін                     |

Обидва користуються тим самим ядром, що й застосунки, тож діаграма всюди має однаковий вигляд.

## Запис блоку

Мова блоку — `diadraw`. Плагін читає й слова після неї в першому рядку блоку:

| Перший рядок блоку         | Що малює плагін                                                                 |
| -------------------------- | ------------------------------------------------------------------------------- |
| ` ```diadraw `             | Перше подання документа або всі елементи, якщо блока `view` немає               |
| ` ```diadraw view=people ` | Подання з іменем `people`                                                       |
| ` ```diadraw source `      | Нічого: блок залишається кодом, щоб показати сам текст                          |
| ` ```diadraw render `      | Діаграму, коли плагін малює лише позначені блоки (див. [Параметри](#параметри)) |

Скрипт у браузері не бачить першого рядка блоку, бо сторінка на той час уже є HTML. Він малює кожен блок `diadraw`, а подання вибирає атрибут `data-view`. Щоб блок залишився там кодом, дайте йому іншу мову, наприклад `text`.

### Блок із помилками

Блок, у тексті якого є помилки, не малюється; попередження цьому не заважають. Помилкою є і `view=` з іменем, якого немає в документі.

| Хто малює               | Що відбувається                                                           |
| ----------------------- | ------------------------------------------------------------------------- |
| remark або Sätteri      | Збирання зупиняється й називає кожну помилку з її рядком у файлі Markdown |
| markdown-it             | Рендеринг зупиняється з тим самим повідомленням                           |
| `diadraw.js` у браузері | Блок залишається кодом, а помилки стоять під ним                          |

Повідомлення збирання починається, наприклад, з `DiaDraw block: line 8:8:`, тобто рядка й стовпця у файлі Markdown, а далі каже, що не так. Параметр, який дає змогу збирати далі, описано в розділі [Параметри](#параметри).

## Під час збирання сайту

Плагіни містяться в пакеті `@diadraw/markdown` ([`src/markdown`](../../src/markdown/README.md)). У npm його ще немає, тож зберіть його з репозиторію і встановіть його папку та папку ядра у проєкт свого сайту:

```bash
# In a checkout of DiaDraw. The build needs Emscripten, for the core.
npm ci
npx turbo run build --filter=@diadraw/markdown

# In your site's project.
npm install ../diadraw/src/wasm ../diadraw/src/markdown
```

Потім виберіть плагін для свого інструмента:

| Ваш сайт збирає                                                | Імпортуйте плагін із            |
| -------------------------------------------------------------- | ------------------------------- |
| Astro 7 або Starlight                                          | `@diadraw/markdown/satteri`     |
| Docusaurus, Next.js із MDX, Astro з `unified()`, усе на remark | `@diadraw/markdown/remark`      |
| VitePress, Eleventy, усе на markdown-it                        | `@diadraw/markdown/markdown-it` |

### Astro і Starlight

Astro 7 обробляє Markdown через Sätteri, якщо не вказано інше, тож плагін іде до його `mdastPlugins`:

```js
// astro.config.mjs
import { defineConfig } from 'astro/config';
import { satteri } from '@astrojs/markdown-satteri';
import satteriDiadraw from '@diadraw/markdown/satteri';

export default defineConfig({
  markdown: { processor: satteri({ mdastPlugins: [satteriDiadraw()] }) },
});
```

### Docusaurus

Додайте плагін remark до параметрів документації, а також блогу, якщо в ньому є діаграми:

```js
// docusaurus.config.js
module.exports = {
  presets: [
    ['classic', { docs: { remarkPlugins: [require('@diadraw/markdown/remark').default] } }],
  ],
};
```

Завантажуйте плагін через `require`, як тут. Завантажений у конфігурації через `import`, він сьогодні зупиняє збирання з повідомленням `require is not a function`.

### Next.js

Передайте `@next/mdx` ім’я плагіна. Turbopack, яким збирає Next.js, приймає плагін лише так:

```js
// next.config.mjs
import createMDX from '@next/mdx';

const withMDX = createMDX({ options: { remarkPlugins: ['@diadraw/markdown/remark'] } });
export default withMDX({ pageExtensions: ['js', 'jsx', 'md', 'mdx'] });
```

З параметрами запис стає парою: `['@diadraw/markdown/remark', { blocks: 'marked' }]`.

### VitePress і Eleventy

markdown-it рендерить без очікування, тож спершу завантажте ядро й передайте його плагіну:

```js
// .vitepress/config.mjs
import { loadDiaDraw } from '@diadraw/wasm';
import markdownItDiadraw from '@diadraw/markdown/markdown-it';

const diadraw = await loadDiaDraw();
export default { markdown: { config: (md) => md.use(markdownItDiadraw, { diadraw }) } };
```

В Eleventy той самий виклик іде до `eleventyConfig.amendLibrary('md', (md) => …)`, у функції конфігурації, яка є `async`.

### Параметри

Усі плагіни приймають однакові параметри, крім `onError`:

| Параметр    | Що робить                                                                | Типово        |
| ----------- | ------------------------------------------------------------------------ | ------------- |
| `blocks`    | `all` малює кожен блок `diadraw`; `marked` — лише позначені `render`     | `all`         |
| `languages` | Мови блоків коду, які слід малювати                                      | `['diadraw']` |
| `className` | Клас елемента `<figure>` навколо кожної діаграми                         | `diadraw`     |
| `diadraw`   | Уже завантажене ядро. markdown-it його потребує; решта завантажує власне | немає         |

Користуйтеся `blocks: 'marked'`, коли більшість блоків на ваших сторінках навчає мови, а не показує діаграму. Так робить цей сайт.

`onError` каже, що робить блок із помилками:

| Плагін             | `onError`       | Що робить блок із помилками                                        |
| ------------------ | --------------- | ------------------------------------------------------------------ |
| remark або Sätteri | `fail`, типово  | Зупиняє збирання                                                   |
| remark або Sätteri | `warn`          | Повідомляє про помилки як про попередження; блок залишається кодом |
| markdown-it        | `throw`, типово | Зупиняє рендеринг                                                  |
| markdown-it        | `source`        | Залишається кодом, а помилки стоять під ним                        |

## У браузері читача

Додайте скрипт на сторінку, після готового Markdown:

```html
<script type="module" src="https://nullptr-soft.github.io/diadraw/embed/diadraw.js"></script>
```

Він знаходить кожен `<pre><code class="language-diadraw">` і `lang-diadraw`, інше написання, яке вживають інструменти, і ставить на його місце діаграму. Ядро, `diadraw.wasm`, завантажується звідти ж, звідки скрипт, один раз на сторінку. Щоб роздавати обидва файли самостійно, скопіюйте їх із `src/markdown/dist/embed/`.

| Щоб                                       | Зробіть це                                                                                                  |
| ----------------------------------------- | ----------------------------------------------------------------------------------------------------------- |
| Вибрати подання                           | Дайте `<pre>` або `<code>` атрибут `data-view`                                                              |
| Намалювати те, що сторінка додала пізніше | Викличте `diadraw.render()` ще раз; уже намальовані блоки пропускаються                                     |
| Малювати лише тоді, коли ви скажете       | Задайте `window.diadrawConfig = { startOnLoad: false }` перед скриптом, а потім викличте `diadraw.render()` |
| Малювати з власного зібраного коду        | `import { renderDiagrams } from '@diadraw/markdown/browser'`                                                |

`diadraw.render()` повертає проміс із кількістю намальованих блоків.

## Що потрапляє на сторінку

В обох випадках намальований блок — це `<figure class="diadraw" data-view="…">`, у якому міститься `<svg>`. SVG зберігає свій розмір і ніколи не ширший за колонку. У браузері, а також з `onError: 'source'` у markdown-it, помилки блоку стоять після нього як `<p class="diadraw-error">`.

## Ще не підтримується

| Де                       | Сьогодні                                                          | Заплановано                                                                               |
| ------------------------ | ----------------------------------------------------------------- | ----------------------------------------------------------------------------------------- |
| GitHub і GitLab          | Вони не запускають чужого коду, тож блок `diadraw` видно як текст | Дія GitHub, яка малює кожен блок у файл SVG поруч зі сторінкою і додає посилання на нього |
| MkDocs і Python-Markdown | Плагіна немає                                                     | Розширення, яке малює блоки командою `diadraw`                                            |

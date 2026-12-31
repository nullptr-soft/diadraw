# Diagramy w Markdownie

Zapisz diagram na stronie Markdown jako ogrodzony blok kodu w języku `diadraw`, tak jak pisze się diagramy Mermaid. DiaDraw narysuje go tam, gdzie strona jest wyświetlana:

````md
```diadraw
model {
  customer = person "Customer"
  shop = system "Shop"
  customer -> shop "places order"
}
```
````

Diagram pozostaje tekstem w Twojej dokumentacji, więc jest recenzowany i wersjonowany razem ze stroną. W tej witrynie następny blok jest rysowany podczas jej budowania:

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

## Dwa sposoby rysowania bloków

| Sposób                                                  | Jak działa                                                                                                          | Do czego                                                                            |
| ------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------- |
| [Podczas budowania witryny](#podczas-budowania-witryny) | Wtyczka do Twojego narzędzia Markdown wstawia diagram na stronę jako SVG. Czytelnicy nie pobierają żadnego skryptu. | Witryny z dokumentacją: Astro i Starlight, Docusaurus, Next.js, VitePress, Eleventy |
| [W przeglądarce czytelnika](#w-przeglądarce-czytelnika) | Jeden skrypt, `diadraw.js`, znajduje bloki na stronie i je rysuje.                                                  | Wiki, silnik bloga, CMS: wszystko, do czego nie da się dodać wtyczki                |

Oba używają tego samego silnika co aplikacje, więc diagram wszędzie wygląda tak samo.

## Pisanie bloku

Językiem bloku jest `diadraw`. Wtyczka czyta też słowa, które stoją po nim w pierwszym wierszu bloku:

| Pierwszy wiersz bloku      | Co rysuje wtyczka                                                          |
| -------------------------- | -------------------------------------------------------------------------- |
| ` ```diadraw `             | Pierwszy widok dokumentu albo wszystkie elementy, gdy nie ma bloku `view`  |
| ` ```diadraw view=people ` | Widok o nazwie `people`                                                    |
| ` ```diadraw source `      | Nic: blok pozostaje kodem, żeby pokazać sam tekst                          |
| ` ```diadraw render `      | Diagram, gdy wtyczka rysuje tylko oznaczone bloki (zobacz [Opcje](#opcje)) |

Skrypt w przeglądarce nie widzi pierwszego wiersza bloku, bo strona jest już wtedy HTML-em. Rysuje każdy blok `diadraw`, a widok wybiera atrybut `data-view`. Aby blok pozostał tam kodem, nadaj mu inny język, na przykład `text`.

### Blok z błędami

Blok, którego tekst ma błędy, nie jest rysowany; ostrzeżenia w tym nie przeszkadzają. Błędem jest też `view=` z nazwą, której dokument nie ma.

| Kto rysuje                  | Co się dzieje                                                                   |
| --------------------------- | ------------------------------------------------------------------------------- |
| remark lub Sätteri          | Budowanie zatrzymuje się i podaje każdy błąd z numerem wiersza w pliku Markdown |
| markdown-it                 | Renderowanie zatrzymuje się z tym samym komunikatem                             |
| `diadraw.js` w przeglądarce | Blok pozostaje kodem, a błędy stoją pod nim                                     |

Komunikat budowania zaczyna się na przykład od `DiaDraw block: line 8:8:`, czyli wiersza i kolumny w pliku Markdown, a dalej mówi, co jest nie tak. Ustawienie, które pozwala budować dalej, jest w części [Opcje](#opcje).

## Podczas budowania witryny

Wtyczki są w pakiecie `@diadraw/markdown` ([`src/markdown`](../../src/markdown/README.md)). Nie ma go jeszcze w npm, więc zbuduj go z repozytorium i zainstaluj jego folder oraz folder silnika w projekcie swojej witryny:

```bash
# In a checkout of DiaDraw. The build needs Emscripten, for the core.
npm ci
npx turbo run build --filter=@diadraw/markdown

# In your site's project.
npm install ../diadraw/src/wasm ../diadraw/src/markdown
```

Potem wybierz wtyczkę do swojego narzędzia:

| Witrynę buduje                                                     | Importuj wtyczkę z              |
| ------------------------------------------------------------------ | ------------------------------- |
| Astro 7 lub Starlight                                              | `@diadraw/markdown/satteri`     |
| Docusaurus, Next.js z MDX, Astro z `unified()`, wszystko na remark | `@diadraw/markdown/remark`      |
| VitePress, Eleventy, wszystko na markdown-it                       | `@diadraw/markdown/markdown-it` |

### Astro i Starlight

Astro 7 przetwarza Markdown przez Sätteri, chyba że ustawisz inaczej, więc wtyczka trafia do jego `mdastPlugins`:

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

Dodaj wtyczkę remark do opcji dokumentacji, a także bloga, jeśli ma diagramy:

```js
// docusaurus.config.js
module.exports = {
  presets: [
    ['classic', { docs: { remarkPlugins: [require('@diadraw/markdown/remark').default] } }],
  ],
};
```

Wczytaj wtyczkę przez `require`, tak jak tutaj. Wczytana w konfiguracji przez `import` zatrzymuje dziś budowanie z komunikatem `require is not a function`.

### Next.js

Podaj `@next/mdx` nazwę wtyczki. Turbopack, którym buduje Next.js, przyjmuje wtyczkę tylko w ten sposób:

```js
// next.config.mjs
import createMDX from '@next/mdx';

const withMDX = createMDX({ options: { remarkPlugins: ['@diadraw/markdown/remark'] } });
export default withMDX({ pageExtensions: ['js', 'jsx', 'md', 'mdx'] });
```

Z opcjami wpis jest parą: `['@diadraw/markdown/remark', { blocks: 'marked' }]`.

### VitePress i Eleventy

markdown-it renderuje bez czekania, więc najpierw wczytaj silnik i przekaż go wtyczce:

```js
// .vitepress/config.mjs
import { loadDiaDraw } from '@diadraw/wasm';
import markdownItDiadraw from '@diadraw/markdown/markdown-it';

const diadraw = await loadDiaDraw();
export default { markdown: { config: (md) => md.use(markdownItDiadraw, { diadraw }) } };
```

W Eleventy to samo wywołanie trafia do `eleventyConfig.amendLibrary('md', (md) => …)`, w funkcji konfiguracji, która jest `async`.

### Opcje

Każda wtyczka przyjmuje te same opcje, z wyjątkiem `onError`:

| Opcja       | Do czego służy                                                                        | Domyślnie     |
| ----------- | ------------------------------------------------------------------------------------- | ------------- |
| `blocks`    | `all` rysuje każdy blok `diadraw`; `marked` tylko te oznaczone `render`               | `all`         |
| `languages` | Języki bloków kodu, które mają być rysowane                                           | `['diadraw']` |
| `className` | Klasa elementu `<figure>` wokół każdego diagramu                                      | `diadraw`     |
| `diadraw`   | Silnik, który jest już wczytany. markdown-it go potrzebuje; pozostałe wczytują własny | brak          |

Użyj `blocks: 'marked'`, gdy większość bloków na Twoich stronach uczy języka, a nie pokazuje diagram. Tak robi ta witryna.

`onError` mówi, co robi blok z błędami:

| Wtyczka            | `onError`          | Co robi blok z błędami                               |
| ------------------ | ------------------ | ---------------------------------------------------- |
| remark lub Sätteri | `fail`, domyślnie  | Zatrzymuje budowanie                                 |
| remark lub Sätteri | `warn`             | Zgłasza błędy jako ostrzeżenie; blok pozostaje kodem |
| markdown-it        | `throw`, domyślnie | Zatrzymuje renderowanie                              |
| markdown-it        | `source`           | Pozostaje kodem, a błędy stoją pod nim               |

## W przeglądarce czytelnika

Dodaj skrypt do strony, za wyrenderowanym Markdownem:

```html
<script type="module" src="https://nullptr-soft.github.io/diadraw/embed/diadraw.js"></script>
```

Znajduje każde `<pre><code class="language-diadraw">` oraz `lang-diadraw`, czyli drugą pisownię używaną przez narzędzia, i wstawia w to miejsce diagram. Silnik, `diadraw.wasm`, wczytuje się z tego samego miejsca co skrypt, raz na stronę. Aby udostępniać oba pliki samodzielnie, skopiuj je z `src/markdown/dist/embed/`.

| Aby                                    | Zrób to                                                                                                  |
| -------------------------------------- | -------------------------------------------------------------------------------------------------------- |
| Wybrać widok                           | Nadaj `<pre>` albo `<code>` atrybut `data-view`                                                          |
| Narysować to, co strona dodała później | Wywołaj `diadraw.render()` jeszcze raz; bloki już narysowane są pomijane                                 |
| Rysować dopiero na Twój sygnał         | Ustaw `window.diadrawConfig = { startOnLoad: false }` przed skryptem, a potem wywołaj `diadraw.render()` |
| Rysować z własnego spakowanego kodu    | `import { renderDiagrams } from '@diadraw/markdown/browser'`                                             |

`diadraw.render()` zwraca obietnicę z liczbą narysowanych bloków.

## Co trafia na stronę

W obu wypadkach narysowany blok to `<figure class="diadraw" data-view="…">`, w którym jest `<svg>`. SVG zachowuje swój rozmiar i nigdy nie jest szerszy od kolumny. W przeglądarce oraz przy `onError: 'source'` w markdown-it błędy bloku są pod nim jako `<p class="diadraw-error">`.

## Jeszcze nieobsługiwane

| Gdzie                    | Dziś                                                               | W planach                                                                    |
| ------------------------ | ------------------------------------------------------------------ | ---------------------------------------------------------------------------- |
| GitHub i GitLab          | Nie uruchamiają cudzego kodu, więc blok `diadraw` widać jako tekst | Akcja GitHub, która rysuje każdy blok do pliku SVG obok strony i go podłącza |
| MkDocs i Python-Markdown | Brak wtyczki                                                       | Rozszerzenie, które rysuje bloki poleceniem `diadraw`                        |

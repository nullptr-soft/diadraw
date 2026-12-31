# Diagramme in Markdown

Schreibe ein Diagramm als umzäunten Codeblock in der Sprache `diadraw` in eine Markdown-Seite, so wie man Mermaid-Diagramme schreibt. DiaDraw zeichnet es dort, wo die Seite angezeigt wird:

````md
```diadraw
model {
  customer = person "Customer"
  shop = system "Shop"
  customer -> shop "places order"
}
```
````

Das Diagramm bleibt Text in deiner Dokumentation und wird mit der Seite geprüft und versioniert. Auf dieser Website wird der nächste Block beim Bauen gezeichnet:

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

## Zwei Wege, die Blöcke zu zeichnen

| Weg                                               | Wie er funktioniert                                                                                     | Wofür                                                                               |
| ------------------------------------------------- | ------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------- |
| [Beim Bauen der Website](#beim-bauen-der-website) | Ein Plugin für dein Markdown-Werkzeug setzt das Diagramm als SVG in die Seite. Leser laden kein Skript. | Dokumentationsseiten: Astro und Starlight, Docusaurus, Next.js, VitePress, Eleventy |
| [Im Browser des Lesers](#im-browser-des-lesers)   | Ein einziges Skript, `diadraw.js`, findet die Blöcke auf der Seite und zeichnet sie.                    | Ein Wiki, eine Blog-Engine, ein CMS: alles, was kein Plugin zulässt                 |

Beide nutzen denselben Kern wie die Apps, ein Diagramm sieht also überall gleich aus.

## Einen Block schreiben

Die Sprache des Blocks ist `diadraw`. Ein Plugin liest auch die Wörter dahinter in der ersten Zeile des Blocks:

| Erste Zeile des Blocks     | Was das Plugin zeichnet                                                                   |
| -------------------------- | ----------------------------------------------------------------------------------------- |
| ` ```diadraw `             | Die erste Ansicht des Dokuments oder alle Elemente, wenn es keinen `view`-Block gibt      |
| ` ```diadraw view=people ` | Die Ansicht namens `people`                                                               |
| ` ```diadraw source `      | Nichts: Der Block bleibt Code, um den Text selbst zu zeigen                               |
| ` ```diadraw render `      | Das Diagramm, wenn das Plugin nur markierte Blöcke zeichnet (siehe [Optionen](#optionen)) |

Das Skript im Browser sieht die erste Zeile des Blocks nie, weil die Seite dann schon HTML ist. Es zeichnet jeden `diadraw`-Block, und ein Attribut `data-view` wählt die Ansicht. Soll ein Block dort Code bleiben, gib ihm eine andere Sprache, etwa `text`.

### Ein Block mit Fehlern

Ein Block, dessen Text Fehler hat, wird nicht gezeichnet; Warnungen halten ihn nicht auf. Auch ein Name in `view=`, den das Dokument nicht hat, ist ein Fehler.

| Gezeichnet von          | Was geschieht                                                                     |
| ----------------------- | --------------------------------------------------------------------------------- |
| remark oder Sätteri     | Der Build bricht ab und nennt jeden Fehler mit seiner Zeile in der Markdown-Datei |
| markdown-it             | Das Rendern bricht mit derselben Meldung ab                                       |
| `diadraw.js` im Browser | Der Block bleibt Code, mit den Fehlern darunter                                   |

Die Meldung eines Builds beginnt etwa mit `DiaDraw block: line 8:8:`, also Zeile und Spalte in der Markdown-Datei, und sagt dann, was falsch ist. Unter [Optionen](#optionen) steht die Einstellung, mit der der Build weiterläuft.

## Beim Bauen der Website

Die Plugins sind im Paket `@diadraw/markdown` ([`src/markdown`](../../src/markdown/README.md)). Es ist noch nicht auf npm. Baue es deshalb aus dem Repository und installiere seinen Ordner und den des Kerns in das Projekt deiner Website:

```bash
# In a checkout of DiaDraw. The build needs Emscripten, for the core.
npm ci
npx turbo run build --filter=@diadraw/markdown

# In your site's project.
npm install ../diadraw/src/wasm ../diadraw/src/markdown
```

Wähle dann das Plugin für dein Werkzeug:

| Deine Website wird gebaut mit                                                  | Importiere das Plugin aus       |
| ------------------------------------------------------------------------------ | ------------------------------- |
| Astro 7 oder Starlight                                                         | `@diadraw/markdown/satteri`     |
| Docusaurus, Next.js mit MDX, Astro mit `unified()`, alles auf Basis von remark | `@diadraw/markdown/remark`      |
| VitePress, Eleventy, alles auf Basis von markdown-it                           | `@diadraw/markdown/markdown-it` |

### Astro und Starlight

Astro 7 verarbeitet Markdown mit Sätteri, wenn nichts anderes eingestellt ist. Das Plugin kommt also in dessen `mdastPlugins`:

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

Trage das remark-Plugin in die Optionen der Dokumentation ein, und in die des Blogs, wenn er Diagramme hat:

```js
// docusaurus.config.js
module.exports = {
  presets: [
    ['classic', { docs: { remarkPlugins: [require('@diadraw/markdown/remark').default] } }],
  ],
};
```

Lade das Plugin mit `require`, wie hier. Wird es in der Konfiguration mit `import` geladen, bricht der Build derzeit mit `require is not a function` ab.

### Next.js

Gib `@next/mdx` das Plugin mit seinem Namen an. Turbopack, mit dem Next.js baut, nimmt ein Plugin nur so an:

```js
// next.config.mjs
import createMDX from '@next/mdx';

const withMDX = createMDX({ options: { remarkPlugins: ['@diadraw/markdown/remark'] } });
export default withMDX({ pageExtensions: ['js', 'jsx', 'md', 'mdx'] });
```

Mit Optionen ist der Eintrag ein Paar: `['@diadraw/markdown/remark', { blocks: 'marked' }]`.

### VitePress und Eleventy

markdown-it rendert, ohne zu warten. Lade deshalb zuerst den Kern und übergib ihn dem Plugin:

```js
// .vitepress/config.mjs
import { loadDiaDraw } from '@diadraw/wasm';
import markdownItDiadraw from '@diadraw/markdown/markdown-it';

const diadraw = await loadDiaDraw();
export default { markdown: { config: (md) => md.use(markdownItDiadraw, { diadraw }) } };
```

In Eleventy steht derselbe Aufruf in `eleventyConfig.amendLibrary('md', (md) => …)`, in einer Konfigurationsfunktion, die `async` ist.

### Optionen

Alle Plugins nehmen dieselben Optionen an, bis auf `onError`:

| Option      | Wirkung                                                                           | Standard      |
| ----------- | --------------------------------------------------------------------------------- | ------------- |
| `blocks`    | `all` zeichnet jeden `diadraw`-Block, `marked` nur die mit `render` markierten    | `all`         |
| `languages` | Die Sprachen von Codeblöcken, die gezeichnet werden                               | `['diadraw']` |
| `className` | Die Klasse des `<figure>` um jedes Diagramm                                       | `diadraw`     |
| `diadraw`   | Ein schon geladener Kern. markdown-it braucht ihn; die anderen laden selbst einen | keiner        |

Verwende `blocks: 'marked'`, wenn die meisten Blöcke auf deinen Seiten die Sprache erklären und kein Diagramm zeigen sollen. Diese Website macht es so.

`onError` sagt, was ein Block mit Fehlern tut:

| Plugin              | `onError`             | Was ein Block mit Fehlern tut                        |
| ------------------- | --------------------- | ---------------------------------------------------- |
| remark oder Sätteri | `fail`, der Standard  | Bricht den Build ab                                  |
| remark oder Sätteri | `warn`                | Meldet die Fehler als Warnung; der Block bleibt Code |
| markdown-it         | `throw`, der Standard | Bricht das Rendern ab                                |
| markdown-it         | `source`              | Bleibt Code, mit den Fehlern darunter                |

## Im Browser des Lesers

Binde das Skript in die Seite ein, hinter dem gerenderten Markdown:

```html
<script type="module" src="https://nullptr-soft.github.io/diadraw/embed/diadraw.js"></script>
```

Es findet jedes `<pre><code class="language-diadraw">` und `lang-diadraw`, die andere Schreibweise, die Werkzeuge verwenden, und setzt das Diagramm an seine Stelle. Der Kern, `diadraw.wasm`, wird einmal pro Seite von derselben Stelle wie das Skript geladen. Um beides selbst auszuliefern, kopiere es aus `src/markdown/dist/embed/`.

| Ziel                                         | So geht es                                                                                                |
| -------------------------------------------- | --------------------------------------------------------------------------------------------------------- |
| Eine Ansicht wählen                          | Gib dem `<pre>` oder dem `<code>` ein Attribut `data-view`                                                |
| Zeichnen, was die Seite später eingefügt hat | Rufe `diadraw.render()` noch einmal auf; schon gezeichnete Blöcke werden übersprungen                     |
| Erst auf Zuruf zeichnen                      | Setze `window.diadrawConfig = { startOnLoad: false }` vor dem Skript und rufe dann `diadraw.render()` auf |
| Aus eigenem gebündeltem Code zeichnen        | `import { renderDiagrams } from '@diadraw/markdown/browser'`                                              |

`diadraw.render()` gibt ein Promise mit der Zahl der gezeichneten Blöcke zurück.

## Was in der Seite landet

So oder so ist ein gezeichneter Block ein `<figure class="diadraw" data-view="…">`, das das `<svg>` enthält. Das SVG behält seine eigene Größe und ist nie breiter als seine Spalte. Im Browser und mit `onError: 'source'` bei markdown-it stehen die Fehler eines Blocks als `<p class="diadraw-error">` dahinter.

## Noch nicht unterstützt

| Wo                         | Heute                                                                           | Geplant                                                                                     |
| -------------------------- | ------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------- |
| GitHub und GitLab          | Sie führen keinen fremden Code aus, ein `diadraw`-Block erscheint also als Text | Eine GitHub Action, die jeden Block in eine SVG-Datei neben der Seite zeichnet und verlinkt |
| MkDocs und Python-Markdown | Kein Plugin                                                                     | Eine Erweiterung, die Blöcke mit dem Befehl `diadraw` zeichnet                              |

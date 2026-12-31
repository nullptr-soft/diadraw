# Diagrammes dans Markdown

Écrivez un diagramme dans une page Markdown, dans un bloc de code délimité en langage `diadraw`, comme on écrit les diagrammes Mermaid. DiaDraw le dessine là où la page est affichée :

````md
```diadraw
model {
  customer = person "Customer"
  shop = system "Shop"
  customer -> shop "places order"
}
```
````

Le diagramme reste du texte dans votre documentation : il est relu et versionné avec la page qui l’entoure. Sur ce site, le bloc suivant est dessiné à la construction du site :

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

## Deux façons de dessiner les blocs

| Façon                                                           | Comment cela fonctionne                                                                                          | À utiliser pour                                                                           |
| --------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------- |
| [À la construction du site](#à-la-construction-du-site)         | Un plugin pour votre outil Markdown met le diagramme dans la page en SVG. Les lecteurs ne chargent aucun script. | Les sites de documentation : Astro et Starlight, Docusaurus, Next.js, VitePress, Eleventy |
| [Dans le navigateur du lecteur](#dans-le-navigateur-du-lecteur) | Un seul script, `diadraw.js`, trouve les blocs de la page et les dessine.                                        | Un wiki, un moteur de blog, un CMS : tout ce à quoi vous ne pouvez pas ajouter de plugin  |

Les deux utilisent le même moteur que les applications, un diagramme a donc le même aspect partout.

## Écrire un bloc

Le langage du bloc est `diadraw`. Un plugin lit aussi les mots qui le suivent sur la première ligne du bloc :

| Première ligne du bloc     | Ce que dessine le plugin                                                                  |
| -------------------------- | ----------------------------------------------------------------------------------------- |
| ` ```diadraw `             | La première vue du document, ou tous les éléments quand il n’a pas de bloc `view`         |
| ` ```diadraw view=people ` | La vue nommée `people`                                                                    |
| ` ```diadraw source `      | Rien : le bloc reste du code, pour montrer le texte lui-même                              |
| ` ```diadraw render `      | Le diagramme, quand le plugin ne dessine que les blocs marqués (voir [Options](#options)) |

Le script du navigateur ne voit jamais la première ligne du bloc, car la page est alors déjà en HTML. Il dessine chaque bloc `diadraw`, et un attribut `data-view` choisit la vue. Pour y garder un bloc sous forme de code, donnez-lui un autre langage, comme `text`.

### Un bloc avec des erreurs

Un bloc dont le texte a des erreurs n’est pas dessiné ; les avertissements ne l’empêchent pas. Un nom dans `view=` que le document n’a pas est aussi une erreur.

| Dessiné par                     | Ce qui se passe                                                                        |
| ------------------------------- | -------------------------------------------------------------------------------------- |
| remark ou Sätteri               | La construction s’arrête et nomme chaque erreur avec sa ligne dans le fichier Markdown |
| markdown-it                     | Le rendu s’arrête avec le même message                                                 |
| `diadraw.js` dans le navigateur | Le bloc reste du code, avec les erreurs en dessous                                     |

Le message d’une construction commence comme `DiaDraw block: line 8:8:`, la ligne et la colonne dans le fichier Markdown, puis dit ce qui ne va pas. [Options](#options) présente le réglage qui laisse la construction continuer.

## À la construction du site

Les plugins sont dans le paquet `@diadraw/markdown` ([`src/markdown`](../../src/markdown/README.md)). Il n’est pas encore sur npm : compilez-le à partir du dépôt et installez son dossier, et celui du moteur, dans le projet de votre site :

```bash
# In a checkout of DiaDraw. The build needs Emscripten, for the core.
npm ci
npx turbo run build --filter=@diadraw/markdown

# In your site's project.
npm install ../diadraw/src/wasm ../diadraw/src/markdown
```

Choisissez ensuite le plugin de votre outil :

| Votre site est construit avec                                                       | Importez le plugin depuis       |
| ----------------------------------------------------------------------------------- | ------------------------------- |
| Astro 7 ou Starlight                                                                | `@diadraw/markdown/satteri`     |
| Docusaurus, Next.js avec MDX, Astro avec `unified()`, tout ce qui repose sur remark | `@diadraw/markdown/remark`      |
| VitePress, Eleventy, tout ce qui repose sur markdown-it                             | `@diadraw/markdown/markdown-it` |

### Astro et Starlight

Astro 7 traite le Markdown avec Sätteri, sauf indication contraire, le plugin va donc dans ses `mdastPlugins` :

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

Ajoutez le plugin remark aux options de la documentation, et à celles du blog s’il contient des diagrammes :

```js
// docusaurus.config.js
module.exports = {
  presets: [
    ['classic', { docs: { remarkPlugins: [require('@diadraw/markdown/remark').default] } }],
  ],
};
```

Chargez le plugin avec `require`, comme ici. Chargé avec `import` dans la configuration, il arrête aujourd’hui la construction avec `require is not a function`.

### Next.js

Donnez à `@next/mdx` le nom du plugin. Turbopack, avec lequel Next.js construit, n’accepte un plugin que de cette façon :

```js
// next.config.mjs
import createMDX from '@next/mdx';

const withMDX = createMDX({ options: { remarkPlugins: ['@diadraw/markdown/remark'] } });
export default withMDX({ pageExtensions: ['js', 'jsx', 'md', 'mdx'] });
```

Avec des options, l’entrée est une paire : `['@diadraw/markdown/remark', { blocks: 'marked' }]`.

### VitePress et Eleventy

markdown-it effectue le rendu sans attendre, chargez donc d’abord le moteur et passez-le au plugin :

```js
// .vitepress/config.mjs
import { loadDiaDraw } from '@diadraw/wasm';
import markdownItDiadraw from '@diadraw/markdown/markdown-it';

const diadraw = await loadDiaDraw();
export default { markdown: { config: (md) => md.use(markdownItDiadraw, { diadraw }) } };
```

Dans Eleventy, le même appel va dans `eleventyConfig.amendLibrary('md', (md) => …)`, dans une fonction de configuration `async`.

### Options

Tous les plugins acceptent les mêmes options, sauf `onError` :

| Option      | Rôle                                                                            | Par défaut    |
| ----------- | ------------------------------------------------------------------------------- | ------------- |
| `blocks`    | `all` dessine chaque bloc `diadraw` ; `marked`, seulement ceux marqués `render` | `all`         |
| `languages` | Les langages de blocs de code à dessiner                                        | `['diadraw']` |
| `className` | La classe de l’élément `<figure>` autour de chaque diagramme                    | `diadraw`     |
| `diadraw`   | Un moteur déjà chargé. markdown-it en a besoin ; les autres en chargent un      | aucun         |

Utilisez `blocks: 'marked'` quand la plupart des blocs de vos pages enseignent le langage au lieu de montrer un diagramme. C’est ce que fait ce site.

`onError` dit ce que fait un bloc avec des erreurs :

| Plugin            | `onError`           | Ce que fait un bloc avec des erreurs                               |
| ----------------- | ------------------- | ------------------------------------------------------------------ |
| remark ou Sätteri | `fail`, par défaut  | Arrête la construction                                             |
| remark ou Sätteri | `warn`              | Signale les erreurs comme un avertissement ; le bloc reste du code |
| markdown-it       | `throw`, par défaut | Arrête le rendu                                                    |
| markdown-it       | `source`            | Reste du code, avec les erreurs en dessous                         |

## Dans le navigateur du lecteur

Ajoutez le script à la page, après le Markdown déjà rendu :

```html
<script type="module" src="https://nullptr-soft.github.io/diadraw/embed/diadraw.js"></script>
```

Il trouve chaque `<pre><code class="language-diadraw">`, ainsi que `lang-diadraw`, l’autre graphie qu’utilisent les outils, et met le diagramme à sa place. Le moteur, `diadraw.wasm`, se charge depuis le même endroit que le script, une fois par page. Pour servir les deux vous-même, copiez-les depuis `src/markdown/dist/embed/`.

| Pour                                        | Faites ceci                                                                                                 |
| ------------------------------------------- | ----------------------------------------------------------------------------------------------------------- |
| Choisir une vue                             | Donnez au `<pre>` ou au `<code>` un attribut `data-view`                                                    |
| Dessiner ce que la page a ajouté plus tard  | Appelez de nouveau `diadraw.render()` ; les blocs déjà dessinés sont ignorés                                |
| Ne dessiner que quand vous le dites         | Définissez `window.diadrawConfig = { startOnLoad: false }` avant le script, puis appelez `diadraw.render()` |
| Dessiner depuis votre propre code empaqueté | `import { renderDiagrams } from '@diadraw/markdown/browser'`                                                |

`diadraw.render()` renvoie une promesse du nombre de blocs dessinés.

## Ce qui arrive dans la page

Dans les deux cas, un bloc dessiné est un `<figure class="diadraw" data-view="…">` qui contient le `<svg>`. Le SVG garde sa propre taille et n’est jamais plus large que sa colonne. Dans le navigateur, et avec `onError: 'source'` pour markdown-it, les erreurs d’un bloc sont un `<p class="diadraw-error">` placé après lui.

## Pas encore pris en charge

| Où                        | Aujourd’hui                                                                                       | Prévu                                                                                            |
| ------------------------- | ------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------ |
| GitHub et GitLab          | Ils n’exécutent le code de personne d’autre, un bloc `diadraw` s’affiche donc sous forme de texte | Une action GitHub qui dessine chaque bloc dans un fichier SVG à côté de la page et y met un lien |
| MkDocs et Python-Markdown | Pas de plugin                                                                                     | Une extension qui dessine les blocs avec l’outil en ligne de commande `diadraw`                  |

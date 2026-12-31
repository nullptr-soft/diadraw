// The DiaDraw website: Astro with Starlight. The language reference, the libraries and the guide are
// generated from docs/ by scripts/sync-docs.mjs before every build, so the repository's docs stay
// the one source.
//
// SITE_URL and SITE_BASE say where the site is served. tools/pages/build.mjs sets them for
// GitHub Pages (https://<owner>.github.io/<repo>/); without them the site serves from /.
import { existsSync, readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { satteri } from '@astrojs/markdown-satteri';
import starlight from '@astrojs/starlight';
import { defineConfig } from 'astro/config';
import { HELP_PAGES } from '../src/apps/web/src/help-pages.ts';
import { PUBLIC_REPOSITORY } from '../tools/pages/redirect.mjs';
import csp from './scripts/csp.mjs';
import exampleBlocks, { checkExamples, exampleLabels } from './scripts/example-blocks.mjs';
import markdownCopies from './scripts/markdown-copies.mjs';
import moved from './scripts/moved.mjs';
import { bookSidebar } from './scripts/sections.mjs';

const grammar = JSON.parse(
  readFileSync(
    new URL('../src/apps/vscode/syntaxes/diadraw.tmLanguage.json', import.meta.url),
    'utf8',
  ),
);

const root = fileURLToPath(new URL('..', import.meta.url));

// The headings over the books' chapters, in the languages of the site.
const chapterGroups = JSON.parse(
  readFileSync(new URL('./src/chapter-groups.json', import.meta.url), 'utf8'),
);

// The public repository: the site's visitors cannot open the private one it is synced from.
const repo = `https://github.com/${PUBLIC_REPOSITORY}`;

// DiaDraw's version, shown beside the site title (src/components/SiteTitle.astro).
const version = readFileSync(new URL('../VERSION', import.meta.url), 'utf8').trim();

// ```diadraw render blocks are drawn as diagrams when the site is built, by the Sätteri plugin in
// src/markdown (built with the core: `npx turbo run build --filter=@diadraw/markdown`). Only
// marked blocks are drawn: most DiaDraw blocks on the site teach the text and stay as code.
// Without the plugin built, the site still builds and those blocks show as code.
const diadrawPlugin = new URL('../src/markdown/dist/satteri.js', import.meta.url);
const mdastPlugins = [];
if (existsSync(diadrawPlugin)) {
  const { default: satteriDiadraw } = await import(diadrawPlugin.href);
  mdastPlugins.push(satteriDiadraw({ blocks: 'marked' }));
  // ```diadraw example blocks keep their text and get the diagram and an Open in DiaDraw link
  // under it (scripts/example-blocks.mjs).
  const { renderBlock, hashText } = await import(
    new URL('../src/markdown/dist/index.js', import.meta.url).href
  );
  const { loadDiaDraw } = await import(new URL('../src/wasm/dist/index.js', import.meta.url).href);
  mdastPlugins.push(
    exampleBlocks({
      load: loadDiaDraw,
      renderBlock,
      hashText,
      base: process.env.SITE_BASE || '/',
      labels: exampleLabels(new URL('./src/content/i18n/', import.meta.url)),
      root,
    }),
  );
} else {
  console.warn(
    'site: @diadraw/markdown is not built; ```diadraw render and example blocks show as code.',
  );
}

// English at the root, every other language under its code.
const locales = {
  root: { label: 'English', lang: 'en' },
  pl: { label: 'Polski' },
  uk: { label: 'Українська' },
  fr: { label: 'Français' },
  de: { label: 'Deutsch' },
};
/** The folders of the other languages. */
const translated = Object.keys(locales).filter((code) => code !== 'root');

export default defineConfig({
  site: process.env.SITE_URL || undefined,
  base: process.env.SITE_BASE || '/',
  trailingSlash: 'always',
  vite: { define: { __DIADRAW_VERSION__: JSON.stringify(version) } },
  markdown: { processor: satteri({ mdastPlugins }) },
  integrations: [
    starlight({
      // src/pages/404.astro is the page.
      disable404Route: true,
      title: 'DiaDraw',
      locales,
      routeMiddleware: './src/localizedMetadata.ts',
      logo: { src: './src/assets/logo.svg', alt: '' },
      favicon: '/favicon.svg',
      customCss: ['./src/styles/diagrams.css'],
      // The title with the version; Give feedback in the header, beside the GitHub link; Copy page
      // and View as Markdown under each page's title.
      components: {
        Footer: './src/components/Footer.astro',
        PageTitle: './src/components/PageTitle.astro',
        SiteTitle: './src/components/SiteTitle.astro',
        SocialIcons: './src/components/SocialIcons.astro',
      },
      social: [{ icon: 'github', label: 'GitHub', href: repo }],
      editLink: { baseUrl: `${repo}/edit/main/site/` },
      expressiveCode: {
        shiki: { langs: [{ ...grammar, name: 'diadraw', aliases: ['draw'] }] },
      },
      // Eight sections, each answering one question a reader comes with
      // (docs/decisions/the-website-has-eight-sections.md). A page without a label here is listed
      // by its title, in the reader's language. The long sections open on their own pages only.
      sidebar: [
        {
          label: 'Start',
          translations: { pl: 'Start', uk: 'Початок', fr: 'Démarrer', de: 'Start' },
          items: ['start/what-is-diadraw', 'start/install', 'start/first-diagram', 'start/tour'],
        },
        {
          label: 'Learn',
          translations: { pl: 'Nauka', uk: 'Навчання', fr: 'Apprendre', de: 'Lernen' },
          items: [
            {
              label: 'Concepts',
              slug: 'learn/concepts',
              translations: { pl: 'Pojęcia', uk: 'Поняття', fr: 'Concepts', de: 'Konzepte' },
            },
            'learn/tutorial',
            'learn/canvas-tutorial',
            'learn/examples',
            'learn/cheat-sheet',
          ],
        },
        {
          label: 'Diagram types',
          translations: {
            pl: 'Rodzaje diagramów',
            uk: 'Типи діаграм',
            fr: 'Types de diagrammes',
            de: 'Diagrammarten',
          },
          items: [
            {
              label: 'C4 diagrams',
              slug: 'diagrams/c4',
              translations: {
                pl: 'Diagramy C4',
                uk: 'Діаграми C4',
                fr: 'Diagrammes C4',
                de: 'C4-Diagramme',
              },
            },
            {
              label: 'Flowcharts',
              slug: 'diagrams/flowcharts',
              translations: {
                pl: 'Schematy blokowe',
                uk: 'Блок-схеми',
                fr: 'Organigrammes',
                de: 'Flussdiagramme',
              },
            },
            {
              label: 'Sequence diagrams',
              slug: 'diagrams/sequence',
              translations: {
                pl: 'Diagramy sekwencji',
                uk: 'Діаграми послідовності',
                fr: 'Diagrammes de séquence',
                de: 'Sequenzdiagramme',
              },
            },
            {
              label: 'UML diagrams',
              slug: 'diagrams/uml',
              translations: {
                pl: 'Diagramy UML',
                uk: 'Діаграми UML',
                fr: 'Diagrammes UML',
                de: 'UML-Diagramme',
              },
            },
            {
              label: 'ER diagrams',
              slug: 'diagrams/er-diagrams',
              translations: {
                pl: 'Diagramy ER',
                uk: 'ER-діаграми',
                fr: 'Diagrammes ER',
                de: 'ER-Diagramme',
              },
            },
            {
              label: 'BPMN diagrams',
              slug: 'diagrams/bpmn',
              translations: {
                pl: 'Diagramy BPMN',
                uk: 'Діаграми BPMN',
                fr: 'Diagrammes BPMN',
                de: 'BPMN-Diagramme',
              },
            },
            {
              label: 'AWS and Google Cloud',
              slug: 'diagrams/aws-and-google-cloud',
              translations: {
                pl: 'AWS i Google Cloud',
                uk: 'AWS і Google Cloud',
                fr: 'AWS et Google Cloud',
                de: 'AWS und Google Cloud',
              },
            },
            {
              label: 'Freeform diagrams',
              slug: 'diagrams/freeform',
              translations: {
                pl: 'Diagramy swobodne',
                uk: 'Вільні діаграми',
                fr: 'Diagrammes libres',
                de: 'Freie Diagramme',
              },
            },
          ],
        },
        {
          label: 'Editor guide',
          translations: {
            pl: 'Przewodnik po edytorze',
            uk: 'Посібник з редактора',
            fr: 'Guide de l’éditeur',
            de: 'Editor-Handbuch',
          },
          collapsed: true,
          items: bookSidebar(root, 'guide', chapterGroups),
        },
        {
          label: 'Language',
          translations: { pl: 'Język DSL', uk: 'Мова DSL', fr: 'Langage DSL', de: 'Sprache (DSL)' },
          collapsed: true,
          items: [...bookSidebar(root, 'dsl', chapterGroups), 'language/grammar'],
        },
        {
          label: 'Libraries',
          translations: {
            pl: 'Biblioteki',
            uk: 'Бібліотеки',
            fr: 'Bibliothèques',
            de: 'Bibliotheken',
          },
          collapsed: true,
          items: bookSidebar(root, 'libraries', chapterGroups),
        },
        {
          label: 'Integrations',
          translations: {
            pl: 'Integracje',
            uk: 'Інтеграції',
            fr: 'Intégrations',
            de: 'Integrationen',
          },
          items: [
            'integrations/import-export',
            'integrations/command-line',
            'integrations/vscode',
            'integrations/markdown',
            'integrations/confluence',
            'integrations/python',
            // The first page is for the person who sets an agent up. The three under agents/ are
            // the plugin's skill (scripts/sync-docs.mjs), for the agent itself.
            {
              label: 'AI agents',
              translations: { pl: 'Agenci AI', uk: 'Агенти ШІ', fr: 'Agents IA', de: 'KI-Agenten' },
              items: [
                {
                  label: 'Setting up an agent',
                  slug: 'integrations/agents',
                  translations: {
                    pl: 'Konfiguracja agenta',
                    uk: 'Налаштування агента',
                    fr: 'Configurer un agent',
                    de: 'Einen Agenten einrichten',
                  },
                },
                {
                  label: 'Instructions for agents',
                  slug: 'agents',
                  translations: {
                    pl: 'Instrukcje dla agentów',
                    uk: 'Інструкції для агентів',
                    fr: 'Instructions pour les agents',
                    de: 'Anleitung für Agenten',
                  },
                },
                {
                  label: 'DSL cheat sheet',
                  slug: 'agents/dsl',
                  translations: {
                    pl: 'Ściągawka z DSL',
                    uk: 'Шпаргалка з DSL',
                    fr: 'Aide-mémoire du DSL',
                    de: 'DSL-Spickzettel',
                  },
                },
                {
                  label: 'Diagram patterns',
                  slug: 'agents/patterns',
                  translations: {
                    pl: 'Wzorce diagramów',
                    uk: 'Шаблони діаграм',
                    fr: 'Modèles de diagrammes',
                    de: 'Diagramm-Muster',
                  },
                },
              ],
            },
          ],
        },
        {
          label: 'About',
          translations: {
            pl: 'O projekcie',
            uk: 'Про проєкт',
            fr: 'À propos',
            de: 'Über das Projekt',
          },
          items: [
            {
              label: 'Feedback',
              slug: 'about/feedback',
              translations: {
                pl: 'Opinie i zgłoszenia',
                uk: 'Зворотний зв’язок',
                fr: 'Vos retours',
                de: 'Feedback',
              },
            },
            {
              label: 'What is new',
              slug: 'about/releases',
              translations: {
                pl: 'Co nowego',
                uk: 'Що нового',
                fr: 'Nouveautés',
                de: 'Neuerungen',
              },
            },
            'about/contact',
            {
              label: "DiaDraw's code",
              slug: 'about/code',
              translations: {
                pl: 'Kod DiaDraw',
                uk: 'Код DiaDraw',
                fr: 'Le code de DiaDraw',
                de: 'Der Code von DiaDraw',
              },
            },
            {
              label: 'Credits',
              slug: 'about/credits',
              translations: {
                pl: 'Podziękowania',
                uk: 'Подяки',
                fr: 'Crédits',
                de: 'Danksagungen',
              },
            },
          ],
        },
      ],
    }),
    // Every example's figure is a picture and then its caption (scripts/example-blocks.mjs).
    checkExamples(),
    // What AI agents read: a Markdown copy of every page, llms.txt, llms-full.txt and
    // llms-small.txt (scripts/markdown-copies.mjs).
    markdownCopies({
      locales: translated,
      intro: fileURLToPath(new URL('./src/llms.md', import.meta.url)),
      // The instructions for agents, the language on one page and documents to start from.
      small: ['agents/', 'agents/dsl/', 'agents/patterns/'],
      // The components DiaDraw is built with, and how its code is built: nothing an agent draws
      // with.
      notInFull: ['about/credits/', 'about/code/'],
    }),
    // A page at every address that a page had before it moved (src/moved.txt).
    moved({
      list: fileURLToPath(new URL('./src/moved.txt', import.meta.url)),
      locales: translated,
      opened: HELP_PAGES.map(({ path }) => path),
    }),
    // Last, so the policy covers the pages as Starlight wrote them (scripts/csp.mjs).
    csp(),
  ],
});

// The DiaDraw website: Astro with Starlight. The reference section is generated from docs/ by
// scripts/sync-docs.mjs before every build, so the repository's docs stay the one source.
//
// SITE_URL and SITE_BASE say where the site is served. tools/pages/build.mjs sets them for
// GitHub Pages (https://<owner>.github.io/<repo>/); without them the site serves from /.
import { existsSync, readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { satteri } from '@astrojs/markdown-satteri';
import starlight from '@astrojs/starlight';
import { defineConfig } from 'astro/config';
import { PUBLIC_REPOSITORY } from '../tools/pages/redirect.mjs';
import csp from './scripts/csp.mjs';
import exampleBlocks, { checkExamples, exampleLabels } from './scripts/example-blocks.mjs';
import markdownCopies from './scripts/markdown-copies.mjs';

const grammar = JSON.parse(
  readFileSync(
    new URL('../src/apps/vscode/syntaxes/diadraw.tmLanguage.json', import.meta.url),
    'utf8',
  ),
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
      root: fileURLToPath(new URL('..', import.meta.url)),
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

export default defineConfig({
  site: process.env.SITE_URL || undefined,
  base: process.env.SITE_BASE || '/',
  trailingSlash: 'always',
  vite: { define: { __DIADRAW_VERSION__: JSON.stringify(version) } },
  markdown: { processor: satteri({ mdastPlugins }) },
  integrations: [
    starlight({
      title: 'DiaDraw',
      locales,
      routeMiddleware: './src/localizedMetadata.ts',
      logo: { src: './src/assets/logo.svg', alt: '' },
      favicon: '/favicon.svg',
      customCss: ['./src/styles/diagrams.css'],
      // The title with the version; Give feedback in the header, beside the GitHub link; Copy page
      // and View as Markdown under each page's title.
      components: {
        PageTitle: './src/components/PageTitle.astro',
        SiteTitle: './src/components/SiteTitle.astro',
        SocialIcons: './src/components/SocialIcons.astro',
      },
      social: [{ icon: 'github', label: 'GitHub', href: repo }],
      editLink: { baseUrl: `${repo}/edit/main/site/` },
      expressiveCode: {
        shiki: { langs: [{ ...grammar, name: 'diadraw', aliases: ['draw'] }] },
      },
      sidebar: [
        {
          label: 'Getting started',
          slug: 'getting-started',
          translations: {
            pl: 'Pierwsze kroki',
            uk: 'Перші кроки',
            fr: 'Premiers pas',
            de: 'Erste Schritte',
          },
        },
        {
          label: 'Concepts',
          slug: 'concepts',
          translations: { pl: 'Pojęcia', uk: 'Поняття', fr: 'Concepts', de: 'Konzepte' },
        },
        {
          label: 'Tutorial',
          slug: 'tutorial',
          translations: {
            pl: 'Samouczek',
            uk: 'Навчальний посібник',
            fr: 'Tutoriel',
            de: 'Tutorial',
          },
        },
        // The guide's chapter is for the person who sets an agent up. The three pages under
        // agents/ are the plugin's skill (scripts/sync-docs.mjs), for the agent itself.
        {
          label: 'AI agents',
          translations: { pl: 'Agenci AI', uk: 'Агенти ШІ', fr: 'Agents IA', de: 'KI-Agenten' },
          items: [
            {
              label: 'Setting up an agent',
              slug: 'reference/guide/agents',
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
        {
          label: 'Reference',
          translations: { pl: 'Dokumentacja', uk: 'Довідник', fr: 'Référence', de: 'Referenz' },
          items: [
            {
              label: 'Overview',
              slug: 'reference',
              translations: { pl: 'Przegląd', uk: 'Огляд', fr: 'Vue d’ensemble', de: 'Übersicht' },
            },
            {
              label: 'DSL',
              items: [{ autogenerate: { directory: 'reference/dsl' } }],
            },
            {
              label: 'Grammar',
              slug: 'reference/grammar',
              translations: { pl: 'Gramatyka', uk: 'Граматика', fr: 'Grammaire', de: 'Grammatik' },
            },
            {
              label: 'Libraries',
              slug: 'reference/libraries',
              translations: {
                pl: 'Biblioteki',
                uk: 'Бібліотеки',
                fr: 'Bibliothèques',
                de: 'Bibliotheken',
              },
            },
            {
              label: 'User guide',
              translations: {
                pl: 'Poradnik użytkownika',
                uk: 'Посібник користувача',
                fr: 'Guide d’utilisation',
                de: 'Benutzerhandbuch',
              },
              items: [{ autogenerate: { directory: 'reference/guide' } }],
            },
          ],
        },
        {
          label: 'Feedback',
          slug: 'feedback',
          translations: { pl: 'Opinie', uk: 'Відгуки', fr: 'Votre avis', de: 'Feedback' },
        },
        {
          label: 'Contact',
          slug: 'contact',
          translations: { pl: 'Kontakt', uk: 'Контакти', fr: 'Contact', de: 'Kontakt' },
        },
        {
          label: 'Credits',
          slug: 'credits',
          translations: { pl: 'Podziękowania', uk: 'Подяки', fr: 'Crédits', de: 'Danksagungen' },
        },
      ],
    }),
    // Every example's figure is a picture and then its caption (scripts/example-blocks.mjs).
    checkExamples(),
    // What AI agents read: a Markdown copy of every page, llms.txt, llms-full.txt and
    // llms-small.txt (scripts/markdown-copies.mjs). The sidebar's links outside any group need
    // section names.
    markdownCopies({
      locales: Object.keys(locales).filter((code) => code !== 'root'),
      intro: fileURLToPath(new URL('./src/llms.md', import.meta.url)),
      loose: { first: 'Start here', rest: 'About the project' },
      // The instructions for agents, the language on one page and documents to start from.
      small: ['agents/', 'agents/dsl/', 'agents/patterns/'],
      // A list of the components DiaDraw is built with: nothing an agent draws with.
      notInFull: ['credits/'],
    }),
    // Last, so the policy covers the pages as Starlight wrote them (scripts/csp.mjs).
    csp(),
  ],
});

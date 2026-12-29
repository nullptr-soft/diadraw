import { defineRouteMiddleware } from '@astrojs/starlight/route-data';

// Starlight's global description accepts only a string. Fill missing tags per
// locale, preserving any description or head overrides supplied by the page.
export const onRequest = defineRouteMiddleware(({ locals, url }) => {
  const { head, entry, siteTitle } = locals.starlightRoute;
  const content = locals.t('diadraw.description');
  if (!head.some(({ tag, attrs }) => tag === 'meta' && attrs?.name === 'description')) {
    head.push({ tag: 'meta', attrs: { name: 'description', content } });
  }
  if (!head.some(({ tag, attrs }) => tag === 'meta' && attrs?.property === 'og:description')) {
    head.push({ tag: 'meta', attrs: { property: 'og:description', content } });
  }
  // Starlight titles a page "<page> | <site>", which names the home page "DiaDraw | DiaDraw".
  // A page titled as the site says what the site is instead, in the page's language.
  const title = head.find(({ tag }) => tag === 'title');
  if (title && entry.data.title === siteTitle) {
    const tagline = entry.data.description?.replace(/\.$/, '');
    title.content = tagline ? `${siteTitle} | ${tagline}` : siteTitle;
  }
  // For AI agents (https://llmstxt.org/): the page's Markdown copy and the llms.txt that covers
  // it, both written by scripts/markdown-copies.mjs when the site is built.
  const base = import.meta.env.BASE_URL.replace(/\/?$/, '/');
  if (entry.id !== '404') {
    head.push({
      tag: 'link',
      attrs: {
        rel: 'alternate',
        type: 'text/markdown',
        href: `${url.pathname.replace(/\/?$/, '/')}index.md`,
      },
    });
  }
  head.push({ tag: 'link', attrs: { rel: 'describedby', href: `${base}llms.txt` } });
});

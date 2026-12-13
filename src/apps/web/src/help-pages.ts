/**
 * Help's pages on the website: Concepts, the tutorial, the language reference, the user guide and
 * the libraries. The Help tab's buttons open them in a new tab. The native apps list the same
 * pages in their Help menus from src/host/include/host/help_pages.hpp; the tests check that the
 * two lists agree.
 */

/** The website. Keep in step with DIADRAW_WEBSITE_URL in src/host/CMakeLists.txt by hand. */
export const WEBSITE_URL = 'https://nullptr-soft.github.io/diadraw/';

export type HelpPageId = 'concepts' | 'tutorial' | 'language' | 'guide' | 'libraries';

export interface HelpPage {
  readonly id: HelpPageId;
  /** The ribbon button's label: `Language`. */
  readonly label: string;
  /** Where the page is, under the website's address: `reference/dsl/`. */
  readonly path: string;
  /** What the page is for: the button's tooltip. */
  readonly about: string;
}

/** The pages, in the native Help menus' order. */
export const HELP_PAGES: readonly HelpPage[] = [
  {
    id: 'concepts',
    label: 'Concepts',
    path: 'concepts/',
    about: 'What a DiaDraw document is made of, in nine ideas, each drawn from text',
  },
  {
    id: 'tutorial',
    label: 'Tutorial',
    path: 'tutorial/',
    about: 'Build a diagram of an online shop step by step',
  },
  {
    id: 'language',
    label: 'Language',
    path: 'reference/dsl/',
    about: 'Everything the text can say, with examples',
  },
  {
    id: 'guide',
    label: 'Guide',
    path: 'reference/guide/',
    about: "What the app's features are for and how to use them",
  },
  {
    id: 'libraries',
    label: 'Libraries',
    path: 'reference/libraries/',
    about:
      'The libraries of element kinds (UML, ER, BPMN, C4, AWS, Google Cloud…) and writing your own',
  },
];

/** The page called `id`. */
export function helpPage(id: HelpPageId): HelpPage {
  return HELP_PAGES.find((p) => p.id === id)!;
}

/** The address of the page called `id`, or nothing for an id that names no page. */
export function helpPageUrl(id: string): string | undefined {
  const page = HELP_PAGES.find((p) => p.id === id);
  return page && WEBSITE_URL + page.path;
}

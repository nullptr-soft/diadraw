/**
 * Help's pages on the website: Concepts, the tutorial, the language reference, the user guide and
 * the libraries. The Help menu's items open them in a new tab, and VS Code lists them under one
 * command. A tutorial's finish opens the page of the guide that goes deeper.
 */

/** The website. */
export const WEBSITE_URL = 'https://nullptr-soft.github.io/diadraw/';

/** A page of the documentation that the app links to. */
export type HelpPageId = 'concepts' | 'tutorial' | 'language' | 'guide' | 'libraries';

/** What the app says of a documentation page, and where it is. */
export interface HelpPage {
  readonly id: HelpPageId;
  /** The menu item's label: `Language`. */
  readonly label: string;
  /** Where the page is, under the website's address: `language/`. */
  readonly path: string;
  /** What the page is for: the button's tooltip. */
  readonly about: string;
}

/** The pages, in the native Help menus' order. */
export const HELP_PAGES: readonly HelpPage[] = [
  {
    id: 'concepts',
    label: 'Concepts',
    path: 'learn/concepts/',
    about: 'What a DiaDraw document is made of, in nine ideas, each drawn from text',
  },
  {
    id: 'tutorial',
    label: 'Tutorial',
    path: 'learn/tutorial/',
    about: 'Build a diagram of an online shop step by step',
  },
  {
    id: 'language',
    label: 'Language',
    path: 'language/',
    about: 'Everything the text can say, with examples',
  },
  {
    id: 'guide',
    label: 'Guide',
    path: 'guide/',
    about: "What the app's features are for and how to use them",
  },
  {
    id: 'libraries',
    label: 'Libraries',
    path: 'libraries/',
    about:
      'The libraries of element kinds (UML, ER, BPMN, C4, AWS, Google Cloud…) and writing your own',
  },
];

/**
 * The pages the Help menu of the web app and the desktop app links to. The website's Tutorial is
 * not among them: Help › Tutorials has the app's own, which need no connection. VS Code has no
 * tutorials of its own and keeps the link.
 */
export const MENU_HELP_PAGES: readonly HelpPage[] = HELP_PAGES.filter(
  (page) => page.id !== 'tutorial',
);

/** The page called `id`. */
export function helpPage(id: HelpPageId): HelpPage {
  return HELP_PAGES.find((p) => p.id === id)!;
}

/** A page of the guide, by its name on the website: `guide/what-a-view-shows`. */
const GUIDE_PAGE = /^guide\/([a-z0-9]+(?:-[a-z0-9]+)*)$/;

/**
 * The address of the page called `id`: one of Help's pages, or a page of the guide
 * (`guide/what-a-view-shows`). Nothing for an id that names no page.
 */
export function helpPageUrl(id: string): string | undefined {
  const page = HELP_PAGES.find((p) => p.id === id);
  if (page) {
    return WEBSITE_URL + page.path;
  }
  const guide = GUIDE_PAGE.exec(id)?.[1];
  return guide === undefined ? undefined : `${WEBSITE_URL}guide/${guide}/`;
}

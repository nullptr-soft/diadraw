import { LAYOUT } from './layout';
import { LINES } from './lines';
import { LOOK } from './look';
import { STORY } from './story';
import { TOUR } from './tour';
import type { Tutorial } from './tutorials';
import { VIEWS } from './views';

/**
 * The tutorials the app has, in the order Help › Tutorials lists them (docs/design/onboarding.md).
 * The finish of each leads on to the one that follows it.
 */
export const TUTORIALS: readonly Tutorial[] = [TOUR, VIEWS, LAYOUT, LINES, LOOK, STORY];

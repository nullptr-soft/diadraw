import { html, svg, nothing } from 'lit';
import { i } from './menu-bar';

// The same location and format tiles appear in Open, Save as and Import.
const icons = {
  'This computer': svg`<g stroke="var(--accent)"><rect x="4" y="5" width="24" height="17" rx="2"/><path d="M1 26h30M13 25h6"/></g>`,
  'This tablet': svg`<g stroke="var(--accent)"><rect x="5" y="3" width="22" height="26" rx="3"/><path d="M14 25h4"/></g>`,
  'This phone': svg`<g stroke="var(--accent)"><rect x="9" y="2.5" width="14" height="27" rx="3"/><path d="M14.5 25.5h3"/></g>`,
  'Google Drive': svg`<g stroke="none"><path fill="#0066da" d="M1 21l5 8 5-8z"/><path fill="#00ac47" d="M1 21L11 3l5 9-5 9z"/><path fill="#00832d" d="M11 3h10l-5 9z"/><path fill="#ffba00" d="M21 3l10 18H21l-5-9z"/><path fill="#2684fc" d="M11 21h10l5 8H6z"/><path fill="#ea4335" d="M21 21h10l-5 8z"/></g>`,
  OneDrive: svg`<g stroke="none"><circle cx="18" cy="15.3" r="10" fill="#0364b8"/><path fill="#0078d4" d="M3 23A8.5 8.5 0 0 1 14 10l13 8L13 25Z"/><path fill="#1490df" d="M4 24L21 14a7 7 0 0 1 9 10Z"/><path fill="#28a8ea" d="M2 22l13-5.8 15 7a7 7 0 0 1-6 3.2H10A9 9 0 0 1 2 22Z"/></g>`,
  'This browser': svg`<g stroke="var(--accent)"><rect x="3" y="4.5" width="26" height="23" rx="3"/><path d="M3 11h26M7 8h.2M10.5 8h.2M14 8h.2M11.5 19l3 3 6-6"/></g>`,
  URL: svg`<g stroke="var(--accent)"><path d="M13 18a6 6 0 0 0 9 0l5-5a6 6 0 0 0-8.5-8.5l-3 3"/><path d="M19 14a6 6 0 0 0-9 0l-5 5a6 6 0 0 0 8.5 8.5l3-3"/></g>`,
  Mermaid: svg`<path stroke="none" fill="#ed3579" d="M2 4h6q5 1 8 8 3-7 8-8h6v6q-10 2-10 14v4h-8v-4Q12 12 2 10Z"/>`,
  PlantUML: svg`<g stroke="light-dark(#417835,#99cf88)"><path d="M15 27V14m0 7Q5 21 4 11q10 0 11 10Zm1-6Q16 3 28 3q0 12-12 12Z" fill="light-dark(#dcf3cf,#25472c)"/><path d="M7 28h17M16 15l6-6"/></g>`,
  Structurizr: svg`<g stroke="light-dark(#007f89,#65c9d2)" fill="light-dark(#d5f3f5,#194648)"><path d="M3 6h11v8H3zM18 18h11v8H18z"/><path d="M14 10h10v8M21 15l3 3 3-3M8 14v8h10" fill="none"/></g>`,
  'draw.io': svg`<rect x="1" y="1" width="30" height="30" rx="5" stroke="none" fill="#f08705"/><g stroke="white" fill="white"><path fill="none" d="M16 10L8 22M16 10l8 12"/><rect x="12" y="6" width="8" height="6" rx="1"/><rect x="5" y="20" width="7" height="6" rx="1"/><rect x="20" y="20" width="7" height="6" rx="1"/></g>`,
  BPMN: svg`<g stroke="var(--accent)"><circle cx="6" cy="16" r="4"/><path d="M10 16h6m-3-3 3 3-3 3"/><rect x="17" y="10" width="13" height="12" rx="3"/></g>`,
  DMN: svg`<g stroke="light-dark(#7751b5,#bba0fc)"><rect x="3" y="5" width="26" height="22" rx="2"/><path d="M3 12h26M3 19h26M10 5v22M20 5v22M22 8.5h4"/></g>`,
  CMMN: svg`<g stroke="light-dark(#976210,#edc06a)"><path d="M3 26V6h10l3 4h13v16Z"/><rect x="8" y="14" width="16" height="8" rx="1.5" stroke-dasharray="3 3"/></g>`,
};

/** What kind of device this is, from the browser's own report or its user agent. */
export type DeviceKind = 'computer' | 'tablet' | 'phone';

/** What kind of device the page is on, from what the browser says of itself. */
export function deviceKind(
  nav: Pick<Navigator, 'userAgent' | 'maxTouchPoints'> & {
    userAgentData?: { mobile?: boolean };
  } = navigator,
): DeviceKind {
  const ua = nav.userAgent;
  if (nav.userAgentData?.mobile) {
    return 'phone';
  }
  if (/iPhone|iPod|Windows Phone/i.test(ua) || (/Android/i.test(ua) && /Mobile/i.test(ua))) {
    return 'phone';
  }
  // iPadOS reports itself as a Mac, so a Mac with a touch screen is an iPad.
  if (/iPad|Android|Tablet/i.test(ua) || (/Macintosh/i.test(ua) && nav.maxTouchPoints > 1)) {
    return 'tablet';
  }
  return 'computer';
}

/** The tile for files on this device: This computer, This tablet or This phone. */
export const deviceLabel = (kind: DeviceKind = deviceKind()) =>
  (({ computer: 'This computer', tablet: 'This tablet', phone: 'This phone' }) as const)[kind];

/** One of the tiles that the Open, Save and Import dialogs choose from. */
export const fileTile = (
  value: string,
  label: keyof typeof icons,
  selected: boolean | undefined,
  choose: () => void,
  disabled = false,
) =>
  html`<button
    type="button"
    value=${value}
    aria-pressed=${selected === undefined ? nothing : String(selected)}
    ?disabled=${disabled}
    @click=${choose}
  >
    <svg
      width="28"
      height="28"
      viewBox="0 0 32 32"
      stroke-width="1.9"
      fill="none"
      stroke-linecap="round"
      stroke-linejoin="round"
      aria-hidden="true"
    >
      ${icons[label]}
    </svg>
    ${label}${selected ? i('check') : nothing}
  </button>`;

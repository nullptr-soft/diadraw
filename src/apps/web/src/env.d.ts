/// <reference types="vite/client" />

interface ImportMetaEnv {
  /** OAuth client ID of a Google Cloud "Web application" client (docs/guide/cloud-storage.md). */
  readonly VITE_GOOGLE_CLIENT_ID?: string;
  /** Application (client) ID of a Microsoft Entra app with a single-page application platform. */
  readonly VITE_ONEDRIVE_CLIENT_ID?: string;
  /**
   * The desktop app's: the OAuth client of a Google Cloud "Desktop app" client, and the secret
   * Google issues with it (not a secret for a desktop app, as Google says), for a loopback sign-in.
   */
  readonly VITE_DESKTOP_GOOGLE_CLIENT_ID?: string;
  readonly VITE_DESKTOP_GOOGLE_CLIENT_SECRET?: string;
  /** The desktop app's: a Microsoft Entra app with a "Mobile and desktop applications" platform. */
  readonly VITE_DESKTOP_ONEDRIVE_CLIENT_ID?: string;
}

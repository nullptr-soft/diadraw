# Setting up Google Drive and OneDrive

For whoever builds and ships DiaDraw. What the two services do in the app is in
[the guide](guide/cloud-storage.md).

Each service only talks to apps registered with it. So whoever builds and ships DiaDraw registers
it once with Google and once with Microsoft, and builds the IDs in. The IDs are not secrets.

A build without them says “This copy of DiaDraw is not set up for Google Drive.” (or OneDrive) in
place of the sign-in button.

## Google Drive

In the [Google Cloud console](https://console.cloud.google.com/), create a project, for example
“DiaDraw”. Then set it up in this order:

| Where                               | What to do                                             |
| ----------------------------------- | ------------------------------------------------------ |
| **APIs & Services ▸ Library**       | Enable the **Google Drive API**                        |
| **Google Auth Platform ▸ Branding** | Give the app name, a support address and the home page |
| **Audience**                        | Choose **External**                                    |
| **Data Access**                     | Add the `drive.file` scope                             |
| **Clients ▸ Create client**         | Create a **Web application** client, for the web app   |
| **Clients ▸ Create client**         | Create a **Desktop app** client, for the desktop app   |

The home page is the site's address, and the scope's full name is
`https://www.googleapis.com/auth/drive.file`. It is a non-sensitive scope, so the app does not
need Google's security review.

While the app is in “Testing”, only the test users listed under **Audience** can sign in. Publish
it when it should work for everyone.

The **Web application** client needs the site and the development server (`npm run dev:web`) in
two fields. For the public site they are:

```text
Authorised JavaScript origins
  https://nullptr-soft.github.io
  http://localhost:5173

Authorised redirect URIs
  https://nullptr-soft.github.io/diadraw/app/oauth.html
  http://localhost:5173/oauth.html
```

Another site puts its own origin and the address of its own app's `oauth.html` there.

Both clients' IDs and the Desktop app client's secret go into [the build](#building-the-ids-in).
Google issues a secret even for a desktop app. It ships in every copy, so it is not secret, and
PKCE protects the sign-in instead.

## OneDrive

In the [Microsoft Entra admin centre](https://entra.microsoft.com/), choose **App registrations ▸
New registration** and name it “DiaDraw”. For the supported account types, choose **Accounts in
any organizational directory and personal Microsoft accounts**. Then set it up:

| Where                                                                 | What to do                                           |
| --------------------------------------------------------------------- | ---------------------------------------------------- |
| **Authentication ▸ Add a platform ▸ Single-page application**         | For the web app: add the two redirect URIs below     |
| **Authentication ▸ Add a platform ▸ Mobile and desktop applications** | For the desktop app: add the URI `http://localhost`  |
| **API permissions ▸ Add a permission ▸ Microsoft Graph ▸ Delegated**  | Add `Files.ReadWrite.AppFolder` and `offline_access` |

The single-page application's redirect URIs are the app's `oauth.html` on the site and on the
development server:

```text
https://nullptr-soft.github.io/diadraw/app/oauth.html
http://localhost:5173/oauth.html
```

`http://localhost` goes in as a custom redirect URI, and any port is accepted on it. The
**Application (client) ID** on the overview page goes into [the build](#building-the-ids-in) for
both apps. There is no secret.

## Building the IDs in

**Web app.** Set two variables in the environment of the build, or in `src/apps/web/.env.local`
for `npm run dev:web`:

```ini
VITE_GOOGLE_CLIENT_ID=<the Web application client's ID>
VITE_ONEDRIVE_CLIENT_ID=<the Microsoft application's ID>
```

The GitHub Pages workflow takes them from the repository variables `DIADRAW_GOOGLE_CLIENT_ID` and
`DIADRAW_ONEDRIVE_CLIENT_ID` (**Settings ▸ Secrets and variables ▸ Actions ▸ Variables**).

**Desktop app.** Set three variables in the environment of
`npm run build:native -w @diadraw/desktop`:

```ini
VITE_DESKTOP_GOOGLE_CLIENT_ID=<the Desktop app client's ID>
VITE_DESKTOP_GOOGLE_CLIENT_SECRET=<its secret>
VITE_DESKTOP_ONEDRIVE_CLIENT_ID=<the Microsoft application's ID>
```

The Release workflow takes the two IDs from repository variables and the secret from a repository
secret. Each has the same name with `DIADRAW_` in place of `VITE_`, as
[Releasing](releasing.md) lists them.

The desktop app signs in through the system browser and a loopback address. It uses Google's
Desktop app client and the Microsoft app's desktop platform.

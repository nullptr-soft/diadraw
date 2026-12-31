import * as vscode from 'vscode';
import { feedbackUrl, type FeedbackKind } from '@diadraw/web/feedback';
import { HELP_PAGES, helpPageUrl } from '@diadraw/web/help-pages';
import { interactionGuide } from './interaction-guide';

/** Opens a page in the person's browser, and says so when that fails. */
async function browse(url: string) {
  if (!(await vscode.env.openExternal(vscode.Uri.parse(url)))) {
    void vscode.window.showErrorMessage('DiaDraw could not open the link in your browser.');
  }
}

/** Lets the person pick a documentation page, and opens it. */
async function documentation() {
  const page = await vscode.window.showQuickPick(
    HELP_PAGES.map(({ id, label, about }) => ({ id, label, detail: about })),
    { title: 'DiaDraw · Documentation', placeHolder: 'Find documentation', matchOnDetail: true },
  );
  if (page) {
    await browse(helpPageUrl(page.id)!);
  }
}

/** Opens VS Code's keyboard shortcuts, filtered to those of this extension. */
const shortcuts = () =>
  vscode.commands.executeCommand(
    'workbench.action.openGlobalKeybindings',
    '@ext:diadraw.diadraw-vscode',
  );

/** Lists the canvas gestures and shortcuts in a picker, for when no preview is active. */
async function guide() {
  const items: (vscode.QuickPickItem & { edit?: boolean })[] = [];
  for (const section of interactionGuide(
    process.platform === 'darwin' ? 'Mac' : process.platform,
  )) {
    items.push({ label: section.title, kind: vscode.QuickPickItemKind.Separator });
    for (const { action, keys } of section.entries) {
      items.push({ label: action, description: keys });
    }
  }
  items.push({ label: '$(keyboard) Open Keyboard Shortcuts', edit: true });
  const item = await vscode.window.showQuickPick(items, {
    title: 'DiaDraw · Mouse and Keyboard',
    placeHolder: 'Find a gesture or shortcut',
    matchOnDescription: true,
  });
  if (item?.edit) {
    await shortcuts();
  }
}

/**
 * Registers the help commands. `showGuide` shows the guide in the active preview and returns false
 * when there is none.
 */
export function registerHelp(context: vscode.ExtensionContext, showGuide: () => boolean) {
  const extension = context.extension;
  const version: string = extension.packageJSON.version;
  const feedback = (kind: FeedbackKind) =>
    browse(
      feedbackUrl(kind, {
        app: 'VS Code',
        version,
        os: `${process.platform === 'darwin' ? 'macOS' : process.platform === 'win32' ? 'Windows' : 'Linux'} · VS Code ${vscode.version}`,
      }),
    );
  async function about() {
    const choice = await vscode.window.showInformationMessage(
      'DiaDraw for VS Code',
      {
        modal: true,
        detail: `Version ${version}\nCopyright © 2026 Andriy Mykulyak\nMIT License`,
      },
      'Extension Details',
      'Credits',
    );
    if (choice === 'Credits') {
      await browse('https://github.com/mykulyak/diadraw/blob/main/docs/credits.md');
    } else if (choice === 'Extension Details') {
      // A development host loads the extension directly from disk, outside the installed list.
      if (context.extensionMode === vscode.ExtensionMode.Production) {
        await vscode.commands.executeCommand('extension.open', extension.id);
      } else {
        await vscode.commands.executeCommand(
          'markdown.showPreview',
          vscode.Uri.joinPath(context.extensionUri, 'README.md'),
        );
      }
    }
  }
  const actions = [
    {
      id: 'getStarted',
      label: 'Get Started',
      description: 'CI pipeline walkthrough',
      run: () =>
        vscode.commands.executeCommand(
          'workbench.action.openWalkthrough',
          `${extension.id}#gettingStarted`,
        ),
    },
    {
      id: 'documentation',
      label: 'Documentation…',
      description: 'Concepts, tutorial, language, guide and libraries',
      run: documentation,
    },
    {
      id: 'mouseAndKeyboard',
      label: 'Mouse and Keyboard',
      description: 'Canvas gestures',
      run: () => showGuide() || guide(),
    },
    {
      id: 'keyboardShortcuts',
      label: 'Open Keyboard Shortcuts',
      description: 'Customize DiaDraw commands',
      run: shortcuts,
    },
    {
      id: 'reportBug',
      label: 'Report a Bug…',
      description: 'Open a GitHub issue form',
      run: () => feedback('bug'),
    },
    {
      id: 'feedback',
      label: 'Give Feedback…',
      description: 'Open a GitHub feedback form',
      run: () => feedback('feedback'),
    },
    {
      id: 'about',
      label: 'About DiaDraw',
      description: `Version ${version} · MIT License`,
      run: about,
    },
  ];
  context.subscriptions.push(
    ...actions.map(({ id, run }) => vscode.commands.registerCommand('diadraw.' + id, run)),
    vscode.commands.registerCommand('diadraw.help', async () => {
      const picked = await vscode.window.showQuickPick(actions, {
        title: 'DiaDraw · Help',
        placeHolder: 'Find guides, shortcuts and support',
        matchOnDescription: true,
      });
      await picked?.run();
    }),
  );
}

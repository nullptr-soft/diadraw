# Installer DiaDraw

Pour dessiner, vous n’avez rien à installer : l’[application web](https://nullptr-soft.github.io/diadraw/app/) fonctionne dans votre navigateur, sans compte. Installez DiaDraw pour avoir une fenêtre à part, pour des scripts ou pour un programme que vous écrivez.

| Vous voulez                                                              | Prenez                                                                                   |
| ------------------------------------------------------------------------ | ---------------------------------------------------------------------------------------- |
| Dessiner dans le navigateur                                              | [L’application web](https://nullptr-soft.github.io/diadraw/app/)                         |
| Une application qui ouvre les fichiers `.draw` d’un double-clic          | [L’application de bureau](#lapplication-de-bureau)                                       |
| Vérifier, dessiner et convertir des diagrammes dans des scripts et en CI | [La ligne de commande](#la-ligne-de-commande)                                            |
| Laisser un agent IA dessiner                                             | [La ligne de commande](#la-ligne-de-commande), puis [configurez l’agent](agents.md)      |
| Modifier des fichiers `.draw` dans VS Code                               | [L’extension VS Code](vscode.md), compilée [à partir des sources](#à-partir-des-sources) |
| Montrer des diagrammes dans un site écrit en Markdown                    | [Les plugins Markdown](#à-partir-des-sources)                                            |
| Utiliser DiaDraw depuis Python, Node.js ou Rust                          | [Les paquets](#à-partir-des-sources)                                                     |

L’application de bureau et la ligne de commande se trouvent sur [la page des versions](https://github.com/nullptr-soft/diadraw/releases), sous **Assets** de la version la plus récente. À côté, `SHA256SUMS` donne leurs sommes de contrôle.

Il leur faut macOS 13.3 ou plus récent, un Windows 64 bits, ou un Linux au moins aussi récent qu’Ubuntu 24.04, sur un ordinateur Intel ou AMD 64 bits.

## L’application de bureau

C’est l’application web dans sa propre fenêtre, avec les menus et les boîtes de dialogue de fichiers de votre système.

| Votre système                                       | Le fichier à télécharger          |
| --------------------------------------------------- | --------------------------------- |
| macOS, Apple silicon ou Intel                       | `DiaDraw-…-macos-universal.dmg`   |
| Windows, pour vous seul                             | `DiaDraw-…-windows-x64-setup.exe` |
| Windows, pour tous les utilisateurs de l’ordinateur | `DiaDraw-…-windows-x64.msi`       |
| Debian et Ubuntu                                    | `DiaDraw-…-linux-x86_64.deb`      |
| Fedora et openSUSE                                  | `DiaDraw-…-linux-x86_64.rpm`      |
| Un autre Linux                                      | `DiaDraw-…-linux-x86_64.AppImage` |

### Sous macOS

Ouvrez le `.dmg` et faites glisser DiaDraw dans **Applications**.

Si macOS refuse d’ouvrir l’application parce qu’il ne peut pas la vérifier, ouvrez **Réglages Système ▸ Confidentialité et sécurité** (System Settings ▸ Privacy & Security), trouvez le message sur DiaDraw et choisissez **Ouvrir quand même** (Open Anyway).

### Sous Windows

Lancez l’installateur. Si Windows affiche une fenêtre bleue **Windows a protégé votre ordinateur** (Windows protected your PC), choisissez **Informations complémentaires** (More info), puis **Exécuter quand même** (Run anyway).

### Sous Linux

Installez le paquet que vous avez téléchargé :

```bash
sudo apt install ./DiaDraw-*-linux-x86_64.deb      # Debian and Ubuntu
sudo dnf install ./DiaDraw-*-linux-x86_64.rpm      # Fedora
sudo zypper install ./DiaDraw-*-linux-x86_64.rpm   # openSUSE
```

Une AppImage ne demande pas d’installation. Rendez-la exécutable et lancez-la :

```bash
chmod +x DiaDraw-*-linux-x86_64.AppImage
./DiaDraw-*-linux-x86_64.AppImage
```

## La ligne de commande

`diadraw` est un programme unique, dans une archive avec sa licence :

| Votre système                 | Le fichier à télécharger            |
| ----------------------------- | ----------------------------------- |
| macOS, Apple silicon ou Intel | `diadraw-…-cli-macos-universal.zip` |
| Windows                       | `diadraw-…-cli-windows-x64.zip`     |
| Linux                         | `diadraw-…-cli-linux-x86_64.tar.gz` |

1. Décompressez l’archive.
2. Placez `diadraw` (`diadraw.exe` sous Windows) dans un dossier de votre `PATH`, par exemple `/usr/local/bin`.
3. Vérifiez qu’il fonctionne, dans un nouveau terminal :

   ```bash
   diadraw --version
   ```

Si macOS refuse de le lancer, choisissez **Ouvrir quand même** (Open Anyway) dans **Réglages Système ▸ Confidentialité et sécurité** (System Settings ▸ Privacy & Security), comme pour [l’application](#sous-macos), et relancez-le.

[La ligne de commande](command-line.md) décrit ses commandes.

## Mettre à jour

Rien ne se met à jour tout seul. L’application web est toujours la version la plus récente. Pour l’application de bureau et la ligne de commande, téléchargez la dernière version et installez-la par-dessus l’ancienne.

**Help ▸ About DiaDraw** indique la version de votre application. [Nouveautés](releases.md) énumère ce que chaque version a ajouté et ce qu’il faut changer dans un ancien diagramme.

## À partir des sources

Ceux-ci ne se téléchargent pas encore. Chacun se compile à partir d’une copie du [dépôt de DiaDraw](https://github.com/nullptr-soft/diadraw) :

| Quoi                     | Comment                                                            |
| ------------------------ | ------------------------------------------------------------------ |
| L’extension VS Code      | [Son README](../../src/apps/vscode/README.md#develop)              |
| Le paquet Python         | [DiaDraw depuis Python](python.md#installer)                       |
| Le paquet Node.js        | [Son README](../../bindings/node/README.md)                        |
| La crate Rust            | [Son README](../../bindings/rust/README.md#building)               |
| L’application Confluence | [Diagrammes dans Confluence](confluence.md#installer-lapplication) |
| Les plugins Markdown     | [Diagrammes dans Markdown](markdown.md#à-la-construction-du-site)  |

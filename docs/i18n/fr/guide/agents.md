# Dessiner avec des agents IA

Les diagrammes DiaDraw sont du texte brut, un agent IA les écrit donc aussi facilement que du code. L’agent écrit un fichier `.draw`, le vérifie, le dessine, regarde l’image et corrige ce qui se lit mal : la même boucle qu’une personne dans l’application.

Deux éléments facilitent cette boucle, et ils vont bien ensemble :

| Élément                       | Ce qu’il donne à l’agent                                                                                                   | Fonctionne avec                                                                                                   |
| ----------------------------- | -------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------- |
| Le serveur MCP, `diadraw mcp` | Des outils pour vérifier, dessiner et importer des diagrammes. Le dessin renvoie une image, l’agent voit donc son travail. | Tout agent qui parle le [Model Context Protocol](https://modelcontextprotocol.io), comme Copilot, Claude et Codex |
| La compétence DiaDraw         | Le langage, et la boucle vérifier, dessiner, regarder et corriger. Sans le serveur, elle utilise la ligne de commande.     | Tout agent qui lit les [Agent Skills](https://agentskills.io), avec n’importe quel modèle                         |

Un agent sans la compétence peut lire le même texte sur le site : ses [instructions](../../plugins/diadraw/skills/diadraw/SKILL.md), l’[aide-mémoire du DSL](../../plugins/diadraw/skills/diadraw/references/dsl.md) et les [modèles de diagrammes](../../plugins/diadraw/skills/diadraw/references/patterns.md).

## Installer le plugin

Le plugin DiaDraw réunit les deux éléments. Il s’installe depuis le catalogue de plugins de ce dépôt (voir [plugins/diadraw/README.md](../../plugins/diadraw/README.md)). Il lance le serveur MCP avec `diadraw mcp`, mettez donc d’abord le [programme `diadraw`](#obtenir-le-programme-diadraw) dans votre `PATH`.

**GitHub Copilot CLI**, dans un terminal :

```sh
copilot plugin marketplace add nullptr-soft/diadraw
copilot plugin install diadraw@diadraw
```

**VS Code avec Copilot** : activez les plugins d’agent avec le réglage `chat.plugins.enabled`, puis ouvrez cette adresse et confirmez :

```text
vscode://chat-plugin/install?source=nullptr-soft%2Fdiadraw&plugin=diadraw
```

**Claude Code**, dans une session :

```text
/plugin marketplace add nullptr-soft/diadraw
/plugin install diadraw@diadraw
```

**Les autres agents** n’ont pas de plugin : [ajoutez le serveur](#ajouter-le-serveur-sans-le-plugin) et [copiez la compétence](#la-compétence).

## Ce que l’agent peut faire

| Outil       | Rôle                                                                                                                                     |
| ----------- | ---------------------------------------------------------------------------------------------------------------------------------------- |
| `check`     | Signale les erreurs et les avertissements sous la forme `line:column: severity: message`, puis énumère les vues du document              |
| `render`    | Dessine une vue et la renvoie en image PNG, ou en texte SVG                                                                              |
| `format`    | Renvoie le document sous sa forme canonique                                                                                              |
| `strip`     | Renvoie le document sans ses [propriétés d’importation](import-properties.md)                                                            |
| `import`    | Convertit Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN et CMMN en document DiaDraw                                                 |
| `reference` | Énumère les types d’éléments, les formes, les thèmes, les dispositions et les bibliothèques                                              |
| `examples`  | Énumère les [diagrammes d’exemple](examples.md) et renvoie celui que l’on veut, l’agent peut donc partir d’un exemple proche de sa tâche |

Chaque outil qui lit un document le prend dans `source`, son texte, ou dans `path`, un fichier. Préférez des fichiers de votre projet : le diagramme est alors versionné comme tout le reste.

Certains outils en font plus sur demande :

| Outil       | Argument                   | Ce qu’il ajoute                                                   |
| ----------- | -------------------------- | ----------------------------------------------------------------- |
| `check`     | `lint: true`               | La [vérification de la notation](notation-check.md)               |
| `render`    | `view`                     | Dessine cette vue à la place de la première                       |
| `render`    | `output`                   | Écrit aussi un fichier `.svg`, `.png` ou `.pdf`                   |
| `format`    | `write: true`, avec `path` | Réécrit le fichier                                                |
| `strip`     | `write: true`, avec `path` | Réécrit le fichier                                                |
| `import`    | `output`                   | Écrit aussi le fichier `.draw`                                    |
| `reference` | `library: "c4"`            | Énumère les types, les formes et les thèmes de cette bibliothèque |
| `examples`  | `name`                     | Renvoie cet exemple                                               |

Les bibliothèques sont trouvées hors ligne, comme pour la ligne de commande : celles qui sont intégrées et celles que `diadraw lib install` a mises dans le cache.

## Obtenir le programme `diadraw`

Le serveur fait partie de l’outil en ligne de commande `diadraw`, et la compétence utilise le même outil. [Installer DiaDraw](install.md#la-ligne-de-commande) dit comment le télécharger. Vous pouvez aussi le compiler à partir du dépôt (voir [src/README.md](../../src/README.md)) :

```sh
cmake --preset release && cmake --build --preset release
# the binary is ../diadraw-build/release/diadraw
```

Mettez-le dans votre `PATH`. Le plugin n’a besoin de rien d’autre.

## Ajouter le serveur sans le plugin

Dites à votre agent où se trouve le serveur, avec le chemin complet du programme s’il n’est pas dans votre `PATH`.

### GitHub Copilot CLI

```sh
copilot mcp add diadraw -- diadraw mcp
```

Lancez `/mcp show` dans Copilot CLI pour vérifier qu’il est connecté.

### VS Code

Ajoutez DiaDraw à `.vscode/mcp.json` dans votre projet. Pour l’avoir partout, ajoutez-le à votre `mcp.json` d’utilisateur : **MCP: Open User Configuration** dans la palette de commandes.

```json
{
  "servers": {
    "diadraw": {
      "type": "stdio",
      "command": "diadraw",
      "args": ["mcp"]
    }
  }
}
```

### Claude Code

```sh
claude mcp add diadraw -- /path/to/diadraw mcp
```

Lancez `/mcp` dans Claude Code pour vérifier qu’il est connecté. Une option dit qui reçoit le serveur :

| Option            | Qui reçoit le serveur                                                                  |
| ----------------- | -------------------------------------------------------------------------------------- |
| Aucune            | Vous, dans le projet en cours                                                          |
| `--scope user`    | Vous, dans tous les projets                                                            |
| `--scope project` | Toutes les personnes qui travaillent sur le projet : il est écrit dans son `.mcp.json` |

### Claude Desktop

Ouvrez **Settings › Developer › Edit Config** et ajoutez DiaDraw à `claude_desktop_config.json` :

```json
{
  "mcpServers": {
    "diadraw": {
      "command": "/path/to/diadraw",
      "args": ["mcp"]
    }
  }
}
```

Redémarrez Claude Desktop. Il lance le serveur en dehors de tout projet, demandez-lui donc d’utiliser des chemins complets pour les fichiers qu’il lit et écrit.

### Autres agents

Tout client MCP peut lancer `diadraw mcp` comme serveur local (stdio). Il lit un message JSON-RPC par ligne sur l’entrée standard et répond sur la sortie standard.

### La compétence

Sans le plugin, copiez `plugins/diadraw/skills/diadraw/` dans le dossier de compétences de l’agent :

| Agent              | Dossier de compétences                           |
| ------------------ | ------------------------------------------------ |
| GitHub Copilot CLI | `~/.copilot/skills/` ou `~/.agents/skills/`      |
| Claude Code        | `~/.claude/skills/`                              |
| Autres agents      | `~/.agents/skills/`, que plusieurs agents lisent |

## Faire de DiaDraw l’outil par défaut

Un agent à qui l’on demande « un diagramme » peut toujours se tourner vers Mermaid. Pour qu’il utilise DiaDraw sauf avis contraire, ajoutez une ligne à vos instructions personnelles, par exemple :

> Quand je demande un diagramme, dessine-le avec DiaDraw (la compétence diadraw) : écris un fichier `.draw`, vérifie-le, dessine-le et regarde le résultat. N’utilise pas Mermaid, PlantUML ni draw.io, sauf si je les demande.

Le fichier dépend de l’agent :

| Agent                                    | Où va la ligne                                                                                                        |
| ---------------------------------------- | --------------------------------------------------------------------------------------------------------------------- |
| GitHub Copilot CLI                       | `~/.copilot/copilot-instructions.md`                                                                                  |
| VS Code                                  | Un fichier d’instructions personnelles : **Chat: Open Customizations**, **Instructions**, puis `+` à côté de **User** |
| Claude Code                              | `~/.claude/CLAUDE.md`                                                                                                 |
| La plupart des agents, projet par projet | `AGENTS.md` dans le projet                                                                                            |

## Demander un diagramme

Demandez avec des mots simples et dites où va le fichier, par exemple :

> Dessine les conteneurs de notre service de commande sous forme de diagramme C4 dans `docs/checkout.draw`, enregistre l’image dans `docs/checkout.svg`, et vérifie qu’elle se lit bien.

L’agent travaille ensuite par tours :

1. Il écrit le fichier et lance `check` jusqu’à ce qu’il n’y ait plus d’erreur.
2. Il lance `render` et regarde l’image.
3. Si des blocs se chevauchent ou si le flux va dans le mauvais sens, il change la vue, par exemple avec `layout direction right` ou `pin db below api`, et dessine de nouveau.

Vous pouvez ensuite ouvrir le même fichier dans n’importe quelle application DiaDraw et continuer à le modifier dans le texte ou sur le canevas.

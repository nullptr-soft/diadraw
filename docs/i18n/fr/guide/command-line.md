# La ligne de commande

`diadraw` vérifie, met en forme, dessine et convertit des diagrammes dans un terminal, un script ou une CI. Pour l’obtenir, voir [Installer DiaDraw](install.md#la-ligne-de-commande).

```bash
diadraw check shop.draw                  # is the text right?
diadraw render shop.draw -o shop.svg     # draw it
```

## Les commandes

| Commande                          | Rôle                                                                    |
| --------------------------------- | ----------------------------------------------------------------------- |
| [`check`](#vérifier)              | Signale les erreurs d’un fichier                                        |
| [`render`](#dessiner)             | Dessine une vue en SVG, PNG ou PDF, ou écrit un fichier draw.io ou BPMN |
| [`format`](#mettre-en-forme)      | Réécrit le texte sous sa forme standard                                 |
| [`import`](#importer)             | Transforme le fichier d’un autre outil en fichier `.draw`               |
| [`strip`](import-properties.md)   | Retire ce qu’une importation a gardé pour l’autre outil                 |
| [`lib`](../libraries/commands.md) | Crée et installe des bibliothèques de formes                            |
| [`mcp`](agents.md)                | Lance le serveur qu’utilisent les agents IA                             |
| `lsp`                             | Lance le serveur de langage qu’utilisent les éditeurs                   |

`diadraw --help` donne la liste de toutes les options. Aucune commande n’utilise le réseau.

## Vérifier

```bash
diadraw check shop.draw
```

Un fichier sans erreur affiche `shop.draw: ok`. Une erreur donne sa ligne et sa colonne, et souvent la correction :

```text
shop.draw:2:3: error: Unknown element "a"; declare it in the model first, as a = container "a"
```

`--lint` avertit aussi des formes étrangères à la notation de leur vue, comme une classe UML dans une vue C4. Les avertissements ne font pas échouer la commande. Voir [Vérifier la notation d’une vue](notation-check.md).

`check` lit un fichier à la fois. Pour en vérifier plusieurs, utilisez [une boucle](#dans-un-script-ou-une-ci).

## Dessiner

La fin du nom du fichier de sortie détermine le format :

```bash
diadraw render shop.draw --view context -o context.png --scale 2
```

| Sortie                 | Contenu         |
| ---------------------- | --------------- |
| `.svg`, `.png`, `.pdf` | Une vue         |
| `.drawio`, `.bpmn`     | Toutes les vues |

| Option        | Rôle                                                                                    |
| ------------- | --------------------------------------------------------------------------------------- |
| `--view NAME` | Dessine cette vue. Sans cette option, la première                                       |
| `--scale N`   | Rend un PNG plus dense : `2` donne deux fois plus de pixels dans chaque sens. Au plus 8 |

Sans `-o`, `render` affiche le SVG. Un fichier qui a des erreurs n’est pas dessiné : `render` les signale comme le fait `check`.

## Mettre en forme

`format` affiche le texte sous sa forme standard. `--write` modifie plutôt le fichier :

```bash
diadraw format shop.draw --write
```

[Mettre le texte en forme](formatting.md) dit ce qui change.

## Importer

```bash
diadraw import diagram.mmd -o diagram.draw
```

Le nom du fichier ou son texte dit ce qu’il est. Si ce n’est pas le cas, ajoutez `--from` :

| Option                     | Rôle                                                                                         |
| -------------------------- | -------------------------------------------------------------------------------------------- |
| `--from FORMAT`            | Lit le fichier comme `mermaid`, `plantuml`, `structurizr`, `drawio`, `bpmn`, `dmn` ou `cmmn` |
| `--geometry drop`          | Laisse de côté les positions, pour que DiaDraw dispose le diagramme                          |
| `--drawio-properties drop` | Laisse de côté [ce dont seul draw.io a besoin](import-properties.md)                         |

Ce qui n’a pas pu être repris est signalé avec sa ligne, et le reste est importé. [Importer et exporter](import-export.md) dit ce qu’apporte chaque format.

## Dans un script ou une CI

| Code de sortie | Signification                                                                                    |
| -------------- | ------------------------------------------------------------------------------------------------ |
| 0              | Tout s’est bien passé. Une importation qui a laissé quelque chose de côté se termine aussi par 0 |
| 1              | Le diagramme a des erreurs, ou un fichier ne peut pas être lu ou écrit                           |
| 2              | La commande n’a pas été comprise, ou `import` n’a pas reconnu le format du fichier               |

Ceci vérifie chaque diagramme d’un dossier et échoue quand l’un d’eux a une erreur :

```bash
status=0
for file in docs/diagrams/*.draw; do
  diadraw check "$file" || status=1
done
exit $status
```

Un diagramme qui n’utilise que les bibliothèques intégrées n’a besoin de rien d’autre. Pour les autres bibliothèques, versionnez [`diadraw-lock.json`](../libraries/resolution.md) et les fichiers de bibliothèque qu’il nomme, et lancez d’abord `diadraw lib install`. [Ce que vérifie lib install](../libraries/commands.md#ce-que-vérifie-lib-install) dit quand cette commande échoue.

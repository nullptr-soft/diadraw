# Diagrammes dans Confluence

DiaDraw pour Confluence Cloud ajoute une macro **DiaDraw diagram** aux pages Confluence. Vous écrivez le texte du diagramme dans l’éditeur de la macro, et la page montre le diagramme. Le texte est enregistré avec la macro : toute personne qui peut modifier la page peut rouvrir le diagramme et le changer.

Le diagramme est dessiné dans le navigateur du lecteur, par le même moteur que dans les applications. C’est une application Atlassian Forge sans serveur à elle : le texte du diagramme reste sur votre site Confluence.

```diadraw render
model {
  author = person "Author"
  confluence = system "Confluence page" {
    macro = container "DiaDraw macro" classifier "Forge app"
    core = container "DiaDraw core" classifier "WebAssembly"
  }
  author -> confluence.macro "writes the text"
  confluence.macro -> confluence.core "draws it in the browser"
}

view page of confluence {
  include *
  layout direction right
}
```

## Ajouter un diagramme

1. Modifiez une page, saisissez `/diadraw` et choisissez **DiaDraw diagram**. L’éditeur s’ouvre avec un petit exemple.
2. Remplacez l’exemple par votre diagramme. Le texte est à gauche, et le dessin à droite suit votre frappe.
3. Choisissez la **View** à montrer quand le texte en a plusieurs, et un **Theme**.
4. Appuyez sur **Save**, ou sur Ctrl+S (⌘S sur un Mac). **Cancel** laisse la macro telle qu’elle était.

Pour changer le diagramme plus tard, sélectionnez la macro dans l’éditeur de page et appuyez sur son bouton **Edit**.

## L’éditeur

Le volet de texte est celui de l’application web, avec les numéros de ligne et les couleurs de syntaxe ; on y travaille donc de la même façon :

| Pour                     | Faites ceci                                                                                                                                         |
| ------------------------ | --------------------------------------------------------------------------------------------------------------------------------------------------- |
| Voir ce qui ne va pas    | Les erreurs sont soulignées dans le texte et énumérées en dessous avec la ligne et la colonne. Cliquez sur l’une d’elles dans la liste pour y aller |
| Compléter un mot         | Continuez à écrire : [la complétion](completion.md) propose ce qui convient                                                                         |
| Trouver du texte         | Ctrl+F, ou ⌘F sur un Mac                                                                                                                            |
| Mettre le texte en ordre | **Format source**, Maj+Alt+F. Ses [réglages](formatting.md) sont dans le menu **⋯** à côté de **Source**                                            |
| Replier un bloc          | Cliquez sur `⌄` dans la marge de sa première ligne (voir [Replier des blocs dans le texte](folding.md))                                             |

Tant que le texte a des erreurs, le dessin reste tel qu’il était, estompé. Le volet de texte devient sombre avec le thème sombre de la page.

## Choisir un thème

La liste **Theme** contient les [thèmes intégrés](themes.md#thèmes-intégrés) et ceux que déclare votre texte. Elle n’a pas de réglage propre : elle change le texte, qui reste donc la description complète du diagramme.

| Vous choisissez                                  | Ce qui se passe dans le texte                            |
| ------------------------------------------------ | -------------------------------------------------------- |
| Un thème                                         | Une ligne `theme` est écrite, la même que vous saisiriez |
| `default`                                        | La ligne `theme` est retirée                             |
| Un thème, quand la vue a sa propre ligne `theme` | Cette ligne change                                       |

## Importer des diagrammes Mermaid, PlantUML et autres

**Import…** convertit un diagramme d’un autre outil en texte DiaDraw. Il lit Mermaid, PlantUML, le DSL de Structurizr, draw.io, BPMN 2.0, DMN et CMMN 1.1.

1. Appuyez sur **Import…**.
2. Collez le diagramme, ou choisissez un fichier. Choisissez son **Format** ; pour un fichier, l’éditeur le déduit du nom.
3. Appuyez sur **Import**.

L’importation remplace le texte dans l’éditeur, et Ctrl+Z ramène l’ancien. Ce qui n’a pas pu être repris est énuméré sous l’éditeur, vous pouvez donc l’ajouter à la main. C’est un moyen rapide de passer de macros Mermaid ou PlantUML à DiaDraw.

## Enregistrer un diagramme comme image

Pointez sur un diagramme dans la page, et deux boutons apparaissent dans son coin. **SVG** et **PNG** enregistrent le diagramme dans un fichier qui porte le nom de sa vue. Le PNG fait deux fois la taille du diagramme, pour des diapositives nettes.

## Exporter la page

Les exportations PDF et Word de Confluence ne peuvent pas exécuter l’application. La macro y montre le texte du diagramme sous forme de bloc de code, sous les mots **DiaDraw diagram**. Quand une exportation doit montrer l’image, enregistrez le diagramme en SVG ou en PNG et joignez-le à la page.

## Publier des diagrammes depuis un dépôt

Quand vos diagrammes sont des fichiers `.draw` dans un dépôt, publiez-les sur une page au lieu de les coller dans des macros. L’outil dessine chaque vue de chaque fichier en SVG et la joint à la page :

| Le fichier a       | Le nom de sa pièce jointe                  |
| ------------------ | ------------------------------------------ |
| Une vue, ou aucune | `checkout.svg`                             |
| Plusieurs vues     | `checkout-<view>.svg`, une pour chaque vue |

Une nouvelle publication ajoute une version à chaque pièce jointe dont le dessin a changé et passe les autres, les images de la page suivent donc le dépôt.

Insérez une pièce jointe dans la page une fois, et les publications suivantes la mettent à jour sur place. Utilisez le sélecteur d’images de Confluence, ou laissez `--insert` ajouter une image de chaque nouvelle pièce jointe à la fin de la page.

### Depuis un terminal

Une fois le dépôt compilé (voir le [README de l’application](../../src/apps/confluence/README.md)) :

```bash
export CONFLUENCE_BASE_URL=https://example.atlassian.net
export CONFLUENCE_EMAIL=you@example.com
export CONFLUENCE_API_TOKEN=…   # from id.atlassian.com, Security, API tokens
node path/to/diadraw/src/apps/confluence/dist/cli.js publish docs/diagrams/*.draw --page 123456 --insert
```

| Option          | Rôle                                                                          |
| --------------- | ----------------------------------------------------------------------------- |
| `--page <id>`   | La page à laquelle joindre : le nombre dans son URL, après `/pages/`          |
| `--view <name>` | Ne publie que cette vue ; répétez l’option pour plusieurs                     |
| `--insert`      | Ajoute une image de chaque nouvelle pièce jointe à la fin de la page          |
| `--dry-run`     | Dessine les fichiers et énumère les pièces jointes, sans contacter Confluence |

Un fichier qui a des erreurs arrête la publication et les affiche, comme `diadraw check`. Le site et le compte peuvent aussi être donnés avec `--base-url` et `--email`. Le jeton n’est lu que dans `CONFLUENCE_API_TOKEN`, il ne se retrouve donc pas dans l’historique du shell.

### Dans GitHub Actions

L’action `DiaDraw to Confluence` fait de même à chaque push. Gardez le compte et son jeton d’API dans les secrets du dépôt :

```yaml
name: Diagrams to Confluence
on:
  push:
    branches: [main]
    paths: ['docs/diagrams/**']
jobs:
  publish:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - uses: nullptr-soft/diadraw/src/apps/confluence@main
        with:
          files: docs/diagrams/**/*.draw
          page-id: '123456'
          base-url: https://example.atlassian.net
          email: ${{ secrets.CONFLUENCE_EMAIL }}
          api-token: ${{ secrets.CONFLUENCE_API_TOKEN }}
```

Deux autres entrées correspondent aux options du terminal : `views`, une liste de noms de vues séparés par des espaces, et `insert: 'true'`.

L’action compile le moteur DiaDraw à chaque exécution, ce qui prend quelques minutes, tant que le moteur n’est pas publié sous forme de paquet.

## Installer l’application

L’application n’est pas encore dans l’Atlassian Marketplace. L’administrateur d’un site l’installe depuis le dépôt DiaDraw avec l’outil en ligne de commande Forge ; les étapes sont dans [src/apps/confluence/README.md](../../src/apps/confluence/README.md).

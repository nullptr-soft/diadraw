# Gabarits de draw.io

draw.io garde la plupart de ses icônes dans environ 200 **jeux de gabarits** : AWS, Azure, Cisco, formes d’organigramme et d’autres. DiaDraw ne les fournit pas, car [leur licence](#ce-que-permet-la-licence) limite les endroits où on peut les utiliser. Vous pouvez utiliser votre propre copie comme n’importe quelle bibliothèque.

Un jeu est une bibliothèque nommée `drawio-<set>`, comme `drawio-aws4` ou `drawio-cisco19` :

```
import "drawio-aws4@^32" as aws4

style fn { shape aws4:lambda_function }

model {
  fn = component "Handler"
}
```

Pour la plupart des icônes AWS, et pour les produits actuels de Google Cloud, vous n’avez besoin d’aucun jeu. Les bibliothèques intégrées [aws](aws.md) et [gcp](gcp.md) les ont, et l’importation draw.io écrit celles-là.

## Ce que permet la licence

draw.io est sous licence Apache 2.0, et ses gabarits ont une restriction de plus. Sans autorisation écrite, ni eux ni les bibliothèques en lesquelles vous les convertissez ne peuvent être utilisés ou intégrés dans ceux-ci, ni distribués pour être utilisés avec eux :

- les produits d’Atlassian,
- les produits de la place de marché ou de l’écosystème de plugins d’Atlassian.

La restriction ne concerne pas les diagrammes que vous créez et exportez. Les icônes d’AWS, d’Azure, de Cisco et d’autres fournisseurs sont aussi soumises aux conditions de ces fournisseurs sur leurs marques. `assets/NOTICE`, dans le dépôt de DiaDraw, contient le texte complet.

## Deux façons d’utiliser les jeux

|                                                              | Tous les jeux, dans un seul dossier | Quelques jeux, convertis par vous |
| ------------------------------------------------------------ | ----------------------------------- | --------------------------------- |
| Il vous faut                                                 | Une copie du dépôt de DiaDraw       | Le fichier de gabarits de draw.io |
| La version de draw.io                                        | 32.6.9                              | Celle de votre copie              |
| [L’importation draw.io](#importer-depuis-drawio) les utilise | Oui                                 | Non                               |

Les deux fonctionnent dans la CLI, dans VS Code, et dans les paquets pour Python et Node.js. L’application web et l’application de bureau n’ont que les bibliothèques intégrées, elles ne peuvent donc pas utiliser les jeux.

### Tous les jeux, dans un seul dossier

Le dossier `assets/drawio/` du dépôt de DiaDraw contient 204 jeux avec 9 088 formes. Il sert à construire et à tester DiaDraw. Réglez `DIADRAW_DRAWIO` sur votre copie de ce dossier :

```bash
export DIADRAW_DRAWIO=~/diadraw/assets/drawio
diadraw lib list
```

`lib list` liste alors chaque jeu. Le dossier est celui qui contient `index.json.gz` et `sets/`.

Pour utiliser ensuite un jeu sans la variable, ajoutez-le une fois sur chaque ordinateur, pendant que la variable est réglée :

```bash
diadraw lib add "drawio-aws4@^32"
```

Un programme qui utilise `@diadraw/wasm` donne le dossier à `setFileSystem(fs, { drawio: '…' })`. Cela suffit pour dessiner des documents. Son `importDiagram` a besoin de `loadDrawioIndex` et de `stencils: true`.

### Quelques jeux, convertis par vous

Le fichier de gabarits de draw.io est `src/main/webapp/js/stencils.min.js` dans son dépôt, `github.com/jgraph/drawio`. Convertissez les jeux que vous voulez, et ajoutez chacun d’eux :

```bash
diadraw lib build --drawio stencils.min.js --set cisco19,azure -o libs
diadraw lib add libs/drawio-cisco19-1.0.0.json
```

- [`lib add`](commands.md) affiche la ligne `import` pour votre document.
- Un fichier seul donne la version 1.0.0, à laquelle `^32` ne correspond pas. Dans une copie du dépôt de draw.io, `stencils.min.js` donne la version de draw.io.
- Sans `--set`, chaque jeu est converti.
- Le fichier `.xml` d’un seul jeu convient aussi à la place de `stencils.min.js`.

Le texte d’un gabarit, ses images et les autres gabarits qu’il contient ne sont pas dessinés. Les formes que draw.io dessine par du code ne sont pas des gabarits, aucun jeu ne les a donc.

## Importer depuis draw.io

L’importation dans la CLI et dans les paquets pour Python et Node.js utilise le dossier des jeux pour les icônes de draw.io :

| L’icône                                       | Avec le dossier                             | Sans le dossier                                        |
| --------------------------------------------- | ------------------------------------------- | ------------------------------------------------------ |
| Une icône qu’a la bibliothèque `aws` ou `gcp` | Le type de cette bibliothèque               | La même chose                                          |
| Une autre qu’a un jeu                         | Le gabarit, dans les couleurs de la cellule | Un simple bloc à icône dans les couleurs de la cellule |
| Une icône qu’aucun jeu n’a                    | Un simple bloc à icône                      | La même chose                                          |

Les symboles d’organigramme et les formes de base, comme les rectangles, deviennent dans les deux cas des formes propres à DiaDraw.

Le document importe alors les jeux qu’il utilise, à `^32`. Quiconque le dessine en a besoin aussi, depuis le dossier : un jeu que vous convertissez vous-même ne prend pas les couleurs de la cellule.

L’importation dans VS Code, l’application web et l’application de bureau fonctionne toujours comme sans le dossier.

[Le code de DiaDraw](../guide/code.md#les-gabarits-de-drawio) dit comment recréer le dossier `assets/drawio/`.

# Les commandes diadraw lib

`diadraw lib` crée une bibliothèque, et installe des bibliothèques pour les documents d’un projet.

| Commande                                | Rôle                                                                                    |
| --------------------------------------- | --------------------------------------------------------------------------------------- |
| `diadraw lib init [dir] [--name NAME]`  | Commence une bibliothèque : un manifeste, une forme et un fragment d’exemple, un README |
| `diadraw lib build [dir] [-o file]`     | Vérifie la bibliothèque et en construit une seule archive, `dist/library.json`          |
| `diadraw lib pack [dir] [-o dir]`       | La construit, écrit `dist/<name>-<version>.ddlib` et affiche son empreinte d’intégrité  |
| `diadraw lib add <library> [--range R]` | Installe une bibliothèque dans le cache et fixe sa version dans `diadraw-lock.json`     |
| `diadraw lib install`                   | Fait en sorte que le cache contienne tout ce que fixe le fichier de verrouillage        |
| `diadraw lib list`                      | Liste les bibliothèques intégrées et celles qui sont installées                         |

`dir` est le dossier de la bibliothèque. Sans lui, la commande travaille dans le dossier courant.

Aucune commande n’utilise le réseau. Pour utiliser une bibliothèque du web, téléchargez son `.ddlib` et ajoutez ce fichier.

## D’une nouvelle bibliothèque à un document

```bash
diadraw lib init shapes --name team-shapes
diadraw lib build shapes
diadraw lib pack shapes
diadraw lib add shapes/dist/team-shapes-0.1.0.ddlib
```

`lib add` affiche l’`import` à coller dans le document :

```
added team-shapes@0.1.0 as team-shapes@^0.1.0 (/work/diadraw-lock.json)
import it with: import "team-shapes@^0.1.0" as team_shapes
```

[Le manifeste](manifest.md) dit ce que contient le dossier d’une bibliothèque, et [Archives et nettoyage](bundles.md) ce qu’écrit `lib build`.

## Où écrivent lib build et lib pack

| La commande           | Le fichier qu’elle écrit                                         |
| --------------------- | ---------------------------------------------------------------- |
| `lib build`           | `dist/library.json` dans le dossier de la bibliothèque           |
| `lib build -o <file>` | `<file>`                                                         |
| `lib pack`            | `dist/<name>-<version>.ddlib` dans le dossier de la bibliothèque |
| `lib pack -o <dir>`   | `<name>-<version>.ddlib` dans le dossier `<dir>`                 |

Sans `-o`, le fichier remplace ce qui se trouve à sa place. Si c’est un lien symbolique, le fichier remplace le lien, et le fichier où il menait reste tel quel. La commande n’écrit pas dans un `dist` qui est un lien vers l’extérieur du dossier de la bibliothèque, ou vers rien :

```text
lib build: /work/shapes/dist is a link that does not lead to a folder inside the library; name the output with -o
```

`lib init` n’écrit pas non plus à travers un tel lien. Elle laisse un fichier déjà présent, même si c’est un lien, et s’arrête devant un dossier `shapes` ou `fragments` qui est un lien vers l’extérieur du dossier de la bibliothèque.

Une commande qui ne peut pas écrire son fichier dit lequel, et échoue :

```text
lib pack: cannot write /work/afile/team-shapes-0.1.0.ddlib
```

## Ce qu’accepte lib add

| Ce que vous donnez                               | Ce qu’elle installe                                                  |
| ------------------------------------------------ | -------------------------------------------------------------------- |
| Le dossier d’une bibliothèque                    | La bibliothèque, construite d’abord                                  |
| Un fichier `.ddlib`, ou le `.json` d’une archive | Cette archive                                                        |
| `name` ou `name@range`                           | La bibliothèque intégrée ou celle du cache : `diadraw lib add c4@^1` |

Le fichier de verrouillage fixe la plage que vous avez donnée. Sans plage, il fixe `^` suivi de la version de la bibliothèque, et `--range` en fixe une autre : `diadraw lib add shapes --range "~0.1"`.

## Le fichier de verrouillage

`lib add` met à jour le `diadraw-lock.json` le plus proche, dans le dossier courant ou au-dessus. S’il n’y en a pas, elle en écrit un dans le dossier courant. Versionnez le fichier de verrouillage avec le projet : [Trouver une bibliothèque](resolution.md) dit comment l’`import` d’un document le lit.

```json
{
  "lockfileVersion": 1,
  "libraries": {
    "c4@^1": { "version": "1.0.0", "resolved": "builtin", "integrity": "sha256-…" },
    "team-shapes@^0.1.0": {
      "version": "0.1.0",
      "resolved": "libs/team-shapes-0.1.0.ddlib",
      "integrity": "sha256-…"
    }
  }
}
```

| Clé         | Contenu                                      |
| ----------- | -------------------------------------------- |
| Le nom      | Le `name@range` qu’importe un document       |
| `version`   | La version que reçoit cette importation      |
| `resolved`  | D’où `lib install` tire la bibliothèque      |
| `integrity` | Le `sha256-…` du JSON canonique de l’archive |

`resolved` est l’un de ceux-ci :

| `resolved`               | D’où vient la bibliothèque                                                                   |
| ------------------------ | -------------------------------------------------------------------------------------------- |
| Un chemin                | Un dossier, un `.ddlib` ou une archive, par rapport au fichier de verrouillage               |
| `builtin`                | Les bibliothèques intégrées                                                                  |
| `cache:<name>@<version>` | Du cache local seulement, `lib install` ne peut donc pas la rétablir ailleurs                |
| Une URL                  | De nulle part : `lib install` ne la télécharge pas, et signale l’échec de cette bibliothèque |

## Ce que vérifie lib install

`lib install` lit le fichier de verrouillage le plus proche. Une bibliothèque que le cache a déjà, avec l’empreinte du fichier de verrouillage, reste telle quelle. Toute autre est lue depuis `resolved` et vérifiée deux fois avant d’entrer dans le cache :

- Sa version est la `version` que fixe le fichier de verrouillage.
- Son empreinte est l’`integrity` du fichier de verrouillage.

La commande affiche `installed`, `cached` ou `failed` pour chaque bibliothèque, et échoue si l’une a échoué.

## Les jeux de gabarits de draw.io

`lib build --drawio` convertit les jeux de gabarits de draw.io, une bibliothèque par jeu :

```bash
diadraw lib build --drawio stencils.min.js --set aws4,flowchart -o libs
```

`--set` nomme les jeux à convertir, et tous sont convertis sans lui. `-o` nomme le dossier où vont les bibliothèques, et il est obligatoire. [Gabarits de draw.io](drawio-stencils.md) dit ce que sont ces jeux et pourquoi DiaDraw ne les fournit pas.

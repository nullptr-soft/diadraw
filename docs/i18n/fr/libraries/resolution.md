# Trouver une bibliothèque

Pour chaque `import`, DiaDraw doit trouver la bibliothèque qu’il nomme. Il cherche à trois endroits, dans cet ordre, et prend le premier qui a une version convenable :

| Ordre | Où il cherche               | La version qu’il prend                                             |
| ----- | --------------------------- | ------------------------------------------------------------------ |
| 1     | Le fichier de verrouillage  | Celle que `diadraw-lock.json` fixe pour exactement ce `name@range` |
| 2     | Le cache                    | La plus haute qui entre dans la plage                              |
| 3     | Les bibliothèques intégrées | La plus haute qui entre dans la plage                              |

Rien ici n’utilise le réseau.

## Le fichier de verrouillage

Le fichier de verrouillage est le `diadraw-lock.json` le plus proche : dans le dossier du document, ou dans un dossier au-dessus. [`diadraw lib add`](commands.md) l’écrit.

Une version fixée vaut pour le `name@range` tel que l’écrit le document, et seulement tant que le cache ou les bibliothèques intégrées ont cette version. Prenez un fichier de verrouillage qui fixe `team-shapes@^0.1.0` à 0.1.0, et un cache qui a aussi 0.1.1 :

| Le document importe  | Il reçoit | Parce que                                       |
| -------------------- | --------- | ----------------------------------------------- |
| `team-shapes@^0.1.0` | 0.1.0     | Le fichier de verrouillage fixe ce `name@range` |
| `team-shapes@^0.1`   | 0.1.1     | Rien ne le fixe, donc la plus haute du cache    |

## Le cache

Le cache est un dossier qui contient une archive JSON par version de bibliothèque. C’est `$DIADRAW_CACHE`, à défaut `$XDG_CACHE_HOME/diadraw/libraries`, sinon `~/.cache/diadraw/libraries`.

`diadraw lib add` et `diadraw lib install` le remplissent, et `diadraw lib list` montre ce qu’il contient : voir [Les commandes diadraw lib](commands.md).

## Une bibliothèque introuvable

Une bibliothèque qui n’est à aucun des trois endroits n’est pas téléchargée, pas plus qu’une bibliothèque dont le fichier y est illisible. Le document reçoit un avertissement qui dit quoi lancer :

| Le cas                                                          | L’avertissement                                                                                                                                   |
| --------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------- |
| Aucune version de la bibliothèque n’y est                       | Library nope is not installed; run `diadraw lib add nope@^1`                                                                                      |
| Des versions y sont, mais aucune n’entre dans la plage          | No installed version of c4 matches ^2 (have 1.0.0); run `diadraw lib add`                                                                         |
| Une version entre dans la plage, mais son fichier est illisible | Version 0.1.0 of team-shapes is installed, but DiaDraw cannot read its file; add the library again from its folder or file with `diadraw lib add` |

Le reste du document est dessiné comme le dit [Les noms introuvables](importing.md#les-noms-introuvables).

## Quelles applications lisent le fichier de verrouillage et le cache

| L’application                                             | Les bibliothèques qu’elle a                                   |
| --------------------------------------------------------- | ------------------------------------------------------------- |
| La CLI                                                    | Celles du fichier de verrouillage, du cache, et les intégrées |
| L’extension VS Code, son aperçu et son serveur de langage | Les mêmes                                                     |
| L’application web et l’application de bureau              | Les intégrées                                                 |

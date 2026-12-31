# Importer une bibliothèque

Un document nomme chaque bibliothèque qu’il utilise dans une ligne `import`. Il écrit ensuite les noms de cette bibliothèque avec son alias :

```
import "c4"
import "cloud-icons@^2.1" as icons

style gateway { shape icons:gateway }

model {
  web = c4:browserapp "Web shop"
  gateway = component "Gateway"
  web -> gateway
}
```

## La ligne import

Une importation s’écrit `import "<name>[@<range>]" [as <alias>]`. Les importations viennent avant le modèle : une importation écrite plus bas est lue aussi, et `diadraw format` la remonte en haut.

| Partie       | Ce que dit chaque partie                                                             |
| ------------ | ------------------------------------------------------------------------------------ |
| `<name>`     | La bibliothèque, comme `c4` ou `@acme/cloud-shapes`                                  |
| `@<range>`   | Les versions qui conviennent, sous forme de [plage de versions](#plages-de-versions) |
| `as <alias>` | Le nom sous lequel le document écrit les noms de la bibliothèque                     |

Sans `as`, l’alias est le dernier segment du nom de la bibliothèque. Chaque suite de caractères qu’un identifiant ne peut pas contenir devient un seul `_`, donc `@acme/cloud-shapes` s’écrit `cloud_shapes`.

Deux règles valent pour les alias :

- Un alias désigne une seule bibliothèque dans un document. Un second `import` avec le même alias est une erreur.
- Un alias ne peut pas être `tag` ou `relationship`. Ce sont des mots-clés d’un sélecteur, aucune règle de style ne pourrait donc nommer les types de la bibliothèque.

Le même mot-clé lit un autre fichier du modèle. Une chaîne qui se termine par `.draw` désigne un fichier, et toute autre une bibliothèque : voir [Modèles en plusieurs fichiers](../dsl/models-in-several-files.md).

L’ancienne ligne `use` est une erreur qui montre l’`import` à écrire.

## Les noms d’une bibliothèque dans un document

| Écrit                     | Où                          | Ce que cela désigne                                 |
| ------------------------- | --------------------------- | --------------------------------------------------- |
| `shape <alias>:<shape>`   | Dans un bloc de style       | Une forme ou une forme composite de la bibliothèque |
| `<id> = <alias>:<kind>`   | Dans le modèle              | Un type d’élément qu’ajoute la bibliothèque         |
| `-[<alias>:<kind>]->`     | Dans une ligne du modèle    | Un type de relation de la bibliothèque              |
| `theme <alias>:<name>`    | Dans le document ou une vue | Un thème de la bibliothèque                         |
| `notation <alias>:<name>` | Dans une vue                | Une notation de la bibliothèque                     |

La référence du langage a un chapitre sur chacun :

- [Types d’éléments des bibliothèques](../dsl/library-element-kinds.md)
- [Types de relations](../dsl/relationship-kinds.md)
- [Styles et thèmes](../dsl/styles-and-themes.md)
- [Notations](../dsl/notations.md)

Une forme qui dit quel type elle dessine peut aussi s’écrire comme un type : voir [Une forme qui est aussi un type](../dsl/library-element-kinds.md#une-forme-qui-est-aussi-un-type).

### Les noms introuvables

Un nom est introuvable quand sa bibliothèque n’est pas installée, ou qu’elle n’a pas cette forme ou ce type. Le diagramme est quand même dessiné :

| Introuvable | L’élément est dessiné comme     |
| ----------- | ------------------------------- |
| Une forme   | La forme habituelle de son type |
| Un type     | Un bloc                         |

Chacun est un avertissement dans `diadraw check`, dans `diadraw render` et dans l’éditeur.

## Plages de versions

Une plage dit quelles versions de la bibliothèque conviennent. Les plages suivent semver : `^1`, `~1.2`, `1.x`, `>=1.2 <2`, `1.2 - 1.6`, `^1 || ^2`, ou une seule version exacte. Sans plage, toute version convient.

| La bibliothèque | Ce qui fixe sa version                                                                                      |
| --------------- | ----------------------------------------------------------------------------------------------------------- |
| Intégrée        | Elle est fournie avec l’application, elle s’écrit donc sans plage : `import "uml"`                          |
| Sur le disque   | Le fichier de verrouillage qu’écrit [`diadraw lib add`](commands.md) la fixe, ou une plage que vous écrivez |

Les applications, la complétion et les importateurs écrivent toujours une bibliothèque intégrée sans plage. [Trouver une bibliothèque](resolution.md) dit quelle version reçoit une importation.

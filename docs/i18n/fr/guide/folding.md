# Replier des blocs dans le texte

Il est plus facile de se repérer dans un long diagramme quand certains de ses blocs sont repliés. Replier cache les lignes d’un bloc dans le volet de texte, et ne change rien d’autre.

## Replier et déplier

Chaque bloc qui s’étend sur plusieurs lignes a une petite flèche dans la marge, entre les numéros de ligne et le texte : `⌄` quand le bloc est ouvert, `›` quand il est replié.

| Pour                   | Faites ceci                                                                             |
| ---------------------- | --------------------------------------------------------------------------------------- |
| Replier un bloc        | Cliquez sur son `⌄`, ou appuyez sur Ctrl+Maj+[ avec le curseur sur sa première ligne    |
| Le déplier             | Cliquez sur son `›` ou sur le `…` après son `{`, ou appuyez sur Ctrl+Maj+] sur sa ligne |
| Replier tous les blocs | Appuyez sur Ctrl+Alt+[                                                                  |
| Déplier tous les blocs | Appuyez sur Ctrl+Alt+]                                                                  |

Sur Mac, les touches pour un seul bloc sont ⌘⌥[ et ⌘⌥].

Un bloc replié garde sa première ligne, avec `…` après le `{`, et son `}` remonte juste au-dessous :

```
⌄ model {
›   shop = system "Shop" {…
    }
    customer -> shop "buys"
  }
```

## Ce qui peut être replié

- le bloc `model` et chaque `view` ;
- un élément qui a des enfants, comme un système avec ses conteneurs ou un groupe ;
- un scénario et chaque cadre qu’il contient, comme `alt` et son `else` ;
- un bloc `style` ou `theme`.

Un bloc écrit sur une seule ligne n’a pas de flèche.

## Ce que le repli ne touche pas

Le repli ne change que ce que montre le volet de texte. Le fichier, le canevas et l’annulation ne sont pas concernés, et copier ou enregistrer garde toutes les lignes.

| Quand vous                                     | Le bloc replié                              |
| ---------------------------------------------- | ------------------------------------------- |
| Modifiez le texte autour de lui                | Reste replié                                |
| Annulez ou rétablissez une modification        | Reste replié                                |
| Sélectionnez un de ses éléments sur le canevas | S’ouvre, pour montrer la ligne de l’élément |

## Dans les autres éditeurs

L’application de bureau et l’éditeur de la macro Confluence replient comme l’application web. Dans VS Code, le serveur de langage de DiaDraw donne les mêmes blocs au repli propre à l’éditeur.

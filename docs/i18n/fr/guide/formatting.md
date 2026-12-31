# Mettre le texte en forme

**Format source** met de l’ordre dans le texte du diagramme ouvert. La commande met chaque ligne en retrait selon sa profondeur dans les blocs `{ … }` et égalise les espaces entre les mots, un texte tapé à la main ou collé se lit donc comme le reste.

```
model {
    customer=person "Customer"
  shop = system "Shop" {
  web = container "Web app"   classifier "React"
      }
customer->shop.web "places order"   // the main flow
}
```

devient

```
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
  }
  customer -> shop.web "places order" // the main flow
}
```

La mise en forme est une seule modification, un seul **Undo** (⌘Z ou Ctrl+Z) l’annule donc.

## Où la trouver

| Où                                                | Choisissez                                                                                                                          |
| ------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------- |
| Dans l’application web et l’application de bureau | **Edit ▸ Format source**, ou **Format source** dans le menu **⋯** à côté du titre **Source** ou dans le menu du clic droit du texte |
| Dans VS Code                                      | **Format Document**, qui marche aussi sur les fichiers `.draw`                                                                      |
| Partout                                           | Le raccourci ⇧⌥F (Maj+Alt+F). Dans VS Code sous Linux, c’est Ctrl+Maj+I                                                             |

Ses trois réglages sont dans le menu **⋯** à côté du titre **Source**, et l’application les retient pour tous les diagrammes. Dans VS Code, ouvrez **Settings** et cherchez `diadraw.format`.

| Réglage              | Choix possibles                           | Si vous ne choisissez rien | Dans VS Code                                                     |
| -------------------- | ----------------------------------------- | -------------------------- | ---------------------------------------------------------------- |
| **Indentation**      | 2, 3, 4 ou 8 espaces                      | 2 espaces                  | La taille de tabulation de l’éditeur lui-même, jusqu’à 8 espaces |
| **Wrap properties**  | Never, Longer Than 80, 100 ou 120, Always | Never                      | **Wrap Properties** : `never`, `80`, `100`, `120` ou `always`    |
| **Group statements** | Activé ou désactivé                       | Désactivé                  | **Group Statements**                                             |

## Ce qu’il change

La mise en forme ne change que les espaces et les lignes vides.

| Quoi                                   | Après la mise en forme                                                                                                            |
| -------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------- |
| Une ligne                              | En retrait d’une taille de retrait pour chaque `{` où elle se trouve                                                              |
| Une ligne qui continue une instruction | Un cran de plus que la ligne où commence son instruction                                                                          |
| Un commentaire seul sur sa ligne       | En retrait comme la ligne au-dessous, ou, avant un `}`, comme les instructions du bloc                                            |
| Un `{` en début de ligne               | En retrait comme son instruction                                                                                                  |
| Les mots                               | Séparés d’une espace : une autour de `=` et des flèches, après une virgule et avant un commentaire `//`, aucune avant une virgule |
| La fin d’une ligne                     | Ses espaces disparaissent, sauf après une chaîne qui n’est pas encore fermée                                                      |
| Les lignes vides                       | Deux ou plus n’en font plus qu’une, et celles juste après un `{` ou juste avant un `}` disparaissent                              |

Les lignes qui continuent une instruction sont reconnues dans le texte tel que vous l’avez écrit, selon les [règles des lignes](../dsl/lines.md). Une ligne plus en retrait que celle où commence son instruction reste un cran plus loin, la mise en forme ne fait donc jamais passer une ligne d’une instruction à une autre.

Rien d’autre ne change :

- Les instructions restent dans l’ordre où vous les avez écrites, sauf si vous activez [Group statements](#regrouper-les-instructions).
- Les commentaires restent où ils sont.
- Les lignes ne sont jamais réunies ni coupées, sauf si vous activez [Wrap properties](#les-propriétés-sur-plusieurs-lignes).
- Les lignes à l’intérieur d’une chaîne bloc `"""` se déplacent avec la ligne où elle commence, la description se lit donc de la même façon après.

Un texte qui contient des erreurs est mis en forme aussi. Là où le retrait changerait ce qu’il dit, chaque ligne garde celui que vous lui avez donné.

## La taille du retrait

La taille du retrait est le nombre d’espaces que prend chaque niveau de retrait. La touche **Tab** l’utilise aussi dans le texte :

| Touche                                                 | Dans le texte                                                                                               |
| ------------------------------------------------------ | ----------------------------------------------------------------------------------------------------------- |
| **Tab**                                                | Écrit des espaces jusqu’au prochain cran de retrait, ou met les lignes sélectionnées en retrait d’un niveau |
| **Maj+Tab**                                            | Enlève un niveau                                                                                            |
| **Tab** pendant que la liste de complétion est ouverte | Accepte la proposition sélectionnée                                                                         |
| **Échap**, puis **Tab**                                | Fait sortir le focus du texte                                                                               |

## Les propriétés sur plusieurs lignes

Un élément ou une relation qui a beaucoup de propriétés, comme ceux importés de draw.io, donne une longue ligne de texte. **Wrap properties** met chaque propriété sur sa propre ligne, alignée sous le type après `=`, ou un cran de retrait plus loin pour une relation sans nom :

```
n1_0 = process "1.0"
       tag "blue ellipse"
       prop "drawio.id" "4"
```

| Choix                                                        | Une instruction a une propriété par ligne                                                                    |
| ------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------ |
| **Never**, le réglage par défaut                             | Jamais : les sauts de ligne restent où vous les avez mis                                                     |
| **Longer Than 80**, **Longer Than 100**, **Longer Than 120** | Quand elle dépasserait ce nombre de caractères sur une seule ligne. Une plus courte est remise sur une ligne |
| **Always**                                                   | Quand elle a deux propriétés ou plus. Celle qui n’en a qu’une reste sur une ligne                            |

Seules les déclarations d’éléments et les relations dans `model` sont concernées, rien d’autre. Leurs propriétés sont `classifier`, `tag`, `description`, `prop`, `in`, `on` et les faits propres à leur type, comme `trigger` ou `condition`.

Les lignes de compartiment d’une classe (`attribute …`, `method …`) et les extrémités d’une relation (`source …`, `target …`) ont toujours leurs propres lignes quand ce réglage est actif. Elles vont un cran de retrait plus loin, comme `diadraw format` les écrit, ou s’alignent sur les autres propriétés quand celles-ci passent aussi à la ligne.

Certaines instructions ne passent pas à la ligne comme on pourrait s’y attendre :

- Une instruction garde ses propres sauts de ligne quand un commentaire ou une chaîne bloc `"""` se trouve parmi ses propriétés, et quand les déplacer changerait la façon dont DiaDraw la lit.
- Dans un texte qui contient des erreurs, une erreur peut bloquer ce passage à la ligne dans tout le bloc `model { … }` qu’elle touche, jusqu’à ce qu’elle soit corrigée.
- Un commentaire `//` à la fin d’une instruction ne compte pas dans sa longueur.
- **Never** garde les lignes, mais met chaque propriété passée à la ligne en retrait d’un cran, comme toute ligne qui continue une instruction.

## Regrouper les instructions

**Group statements** range en groupes les instructions de chaque bloc `model { … }`, et du bloc `{ … }` de chaque élément qu’il contient : d’abord les éléments (avec les blocs `group`), puis les relations, puis les scénarios. Une ligne vide sépare deux groupes.

```
model {
  customer = person "Customer"
  customer -> shop "places order"
  shop = system "Shop"
}
```

devient

```
model {
  customer = person "Customer"
  shop = system "Shop"

  customer -> shop "places order"
}
```

Dans un groupe, les instructions gardent l’ordre où vous les avez écrites et les lignes vides que vous avez mises entre elles. Le reste suit ces règles :

- Une instruction emporte ses commentaires : ceux qui la séparent de l’instruction précédente, et un commentaire à la fin de sa dernière ligne.
- Les commentaires après la dernière instruction d’un bloc restent à sa fin.
- Les vues, les styles et les thèmes ne sont pas regroupés, et l’ordre des blocs dans le fichier ne change pas non plus.

Le diagramme reste le même : un bloc garde donc son ordre quand le regrouper changerait le dessin. C’est le cas quand une relation passerait après un élément dont le propre bloc `{ … }` contient des relations : DiaDraw dessine les relations dans l’ordre du texte, la dernière passe donc au-dessus.

Le bloc de l’élément lui-même est tout de même regroupé. Un bloc qui ne peut pas être lu, qui a deux instructions sur une ligne ou dont le `}` suit une instruction sur la même ligne garde aussi son ordre.

## Sur la ligne de commande

`diadraw format` est un autre outil. Il réécrit le fichier dans la seule présentation canonique de DiaDraw, à partir du diagramme lui-même ; il met donc les instructions dans son propre ordre et laisse tomber les commentaires.

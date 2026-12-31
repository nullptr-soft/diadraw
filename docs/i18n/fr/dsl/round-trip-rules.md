# Règles de réécriture

Cinq règles disent comment le texte traverse une modification sur le canevas ou une importation :

| Règle                                                                                 | Ce qu’elle dit                                                                                                                                                                                                                        |
| ------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **1. Une analyse sans perte**                                                         | L’arbre garde les commentaires et les espaces                                                                                                                                                                                         |
| **2. Les modifications de sens deviennent des retouches du texte**                    | Un ajout, un changement de nom ou un rebranchement sur le canevas change le plus petit passage de texte au bon endroit                                                                                                                |
| **3. Les modifications de géométrie deviennent des indications, pas des coordonnées** | Un glissement écrit `pin`, `align` ou `order` (dans une vue en couches, au-delà de la première ou de la dernière couche, `pin … first` ou `last`), sauf pour entrer dans un conteneur ou en sortir, où la disposition place l’élément |
| **4. Les éléments libres vivent aussi dans le texte**                                 | Les notes, les textes, les cadres, les légendes et les flèches entre eux appartiennent à la vue : `note`, `text`, `box`, `legend` et `memo -> api`                                                                                    |
| **5. Des importateurs, pas une compatibilité**                                        | PlantUML, Mermaid, Structurizr et draw.io sont importés dans le modèle. DiaDraw ne lit pas directement leur syntaxe                                                                                                                   |

La suite de ce chapitre dit ce que la deuxième et la troisième règle signifient pour chaque sorte de modification. [Notes et décorations](decorations-and-connectors.md) traite des éléments libres.

## Rebrancher une ligne

Un rebranchement ne réécrit que l’extrémité déplacée. Elle s’écrit comme la référence la plus courte qui mène au nouvel élément depuis l’endroit où la relation est déclarée, ou depuis le niveau supérieur (`.db`) quand aucune autre n’y mène.

Un `route` écrit avec les extrémités de la ligne reçoit les nouvelles, et une relation nommée garde son identifiant et son `route name`. Les identifiants dérivés sont calculés à nouveau, des relations parallèles peuvent donc changer de numéro. Le `from` ou le `to` d’un tracé pour l’extrémité déplacée disparaît, et avec lui un tracé qui ne dit rien d’autre.

[Rebrancher une ligne](../guide/relationships.md#rebrancher-une-ligne), dans le guide d’utilisation, donne les étapes.

## Modifier les propriétés

### Les propriétés d’un élément

Modifier les propriétés d’un élément dans le panneau Properties (type, libellé, `classifier`, `tag`, `description`, `prop`) ne réécrit que les clauses qui ont changé. Son champ **Shape** et les réglages sous **Appearance** modifient le bloc qui le nomme.

| Une valeur qui est | Ce qui lui arrive                                           |
| ------------------ | ----------------------------------------------------------- |
| Changée            | Elle est remplacée là où elle est écrite                    |
| Effacée            | Elle est supprimée                                          |
| Nouvelle           | Elle est ajoutée après la dernière clause de la déclaration |

Les commentaires, l’ordre des clauses et le corps de l’élément restent donc comme ils étaient (voir [Modifier les propriétés sur le canevas](../guide/element-properties.md)).

### Les propriétés d’une relation

Le libellé d’une relation, `classifier`, `->` et son type, `tag` et `prop` se modifient de la même façon. Son style est le bloc qui la nomme, et une ligne sans nom reçoit d’abord un nom (voir [Une ligne nommée pour vous](references-and-diagnostics.md#une-ligne-nommée-pour-vous)).

Un nouveau nom s’écrit `name = ` avant la ligne (et cette écriture disparaît quand vous effacez le nom). Chaque `route` de la ligne suit :

- Un nouveau nom devient aussi celui du tracé.
- Un tracé écrit avec un nom qui disparaît est réécrit avec les extrémités de la ligne.

### Blocs de style et thèmes

Les blocs de style et les thèmes modifiés depuis le canevas fonctionnent de la même façon, entrée par entrée :

| Ce qui est modifié                                   | Ce qui se passe dans le texte               |
| ---------------------------------------------------- | ------------------------------------------- |
| Une valeur changée                                   | Elle est réécrite sur place                 |
| Une clé enlevée                                      | Son entrée est supprimée                    |
| Une nouvelle clé                                     | Elle est ajoutée à la fin de son bloc       |
| Un nouveau bloc ou une nouvelle instruction de thème | Il se place à côté de ceux de la même sorte |

Deux modifications portent sur un thème déclaré dans son ensemble :

- Un nouveau nom ne change que ce mot : dans la déclaration, dans chaque instruction `theme` et dans chaque `extends` qui le nomme. Un nom qu’un `theme` ou un `extends` porte déjà, même si rien ne le déclare, est refusé.
- Supprimer le thème supprime sa déclaration, avec les commentaires à l’intérieur et au bout de sa ligne. Les commentaires au-dessus restent. Chaque `theme` et chaque `extends` qui nommait ce thème nomme alors celui qu’il étend. S’il n’en étend aucun, l’instruction ou la clause disparaît, et une vue qui prendrait alors le thème du document dit `theme default`. Là où il ne reste ensuite aucun thème connu, les instructions que l’instruction supprimée remplaçait disparaissent aussi. Un thème auquel il manque son `}` n’est pas supprimé.

Voir [Styles et thèmes sur le canevas](../guide/styles-and-themes.md).

### Types

Un [type que le document déclare](your-own-kinds.md) se modifie lui aussi entrée par entrée depuis le canevas : une base, une forme, une clé ou un compartiment modifié est réécrit sur place, y compris un compartiment qui change de nom, une entrée retirée est supprimée, et une nouvelle est ajoutée à la fin du bloc du type. Un nouveau type va après les autres.

- Un nouveau nom ne change que ce mot : dans la déclaration, dans les éléments et les lignes du type, dans les types construits sur lui, dans les blocs de style qui le visent et dans les instructions des vues qui choisissent des éléments d’après lui. Un nom que quelque chose dans le texte donne déjà comme type, même si rien ne le déclare, est refusé.
- Supprimer le type supprime sa déclaration, avec les commentaires à l’intérieur et au bout de sa ligne, et les blocs de style qui le visent, y compris ceux d’un thème. Les commentaires au-dessus restent. Les éléments, les lignes et les types qui le nommaient nomment alors sa base, et une ligne d’un type construit sur `relationship` s’écrit comme une ligne ordinaire.
- Un type n’est pas supprimé quand une vue choisit des éléments d’après lui (elle en montrerait alors d’autres), quand des éléments ont des lignes dans un compartiment que lui seul déclare, ou quand des éléments l’ont et qu’il n’est construit sur rien ou l’est sur `note` (ce qu’ils ne peuvent pas devenir).
- Des compartiments dans un nouvel ordre ne sont pas déplacés : le texte est réimprimé en entier, sans ses commentaires.

Voir [Vos propres types dans les propriétés](../guide/styles-and-themes.md#vos-propres-types).

## Modifier les étapes d’un scénario

Les étapes d’un scénario modifiées dans le panneau **Steps** ou sur le canevas d’une vue de séquence ne changent que les lignes de texte des étapes concernées :

- Une étape modifiée est réécrite sur sa ligne, avec son retrait et un commentaire de fin de ligne.
- Une nouvelle étape est une ligne à part.
- Une étape déplacée emmène les commentaires au-dessus d’elle.

Quand le bloc ne met pas chaque étape sur sa propre ligne (par exemple un cadre sur une seule ligne ou un commentaire bloc), il est entièrement réécrit, sans les commentaires à l’intérieur, et l’application le dit. Voir [Modifier les étapes d’un diagramme de séquence](../guide/scenario-steps.md).

Deux modifications portent sur le scénario dans son ensemble :

- Un titre modifié ne change que le texte entre guillemets après `scenario`. Un titre vide, ou identique au nom du scénario, n’est pas écrit.
- Supprimer le scénario supprime sa déclaration et toutes ses vues, avec les commentaires à l’intérieur et au bout de leurs lignes. Les commentaires au-dessus restent. C’est refusé tant que la déclaration contient une erreur ou qu’il manque un `}` à l’une des vues, car elles peuvent alors contenir des lignes que le modèle n’a pas.

## Déplacer un élément dans un autre conteneur

Déplacer un élément dans un autre conteneur sur le canevas coupe sa déclaration et l’écrit en dernier dans le corps du nouveau conteneur, ou dans le bloc du modèle. Le commentaire au bout de sa ligne la suit, de même que les lignes de commentaire, ou le commentaire bloc, juste au-dessus.

### Les références

| Une référence qui                                                                                               | Ce qui lui arrive                                                                                                                                                     |
| --------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Nomme l’élément ou ce qu’il contient, est écrite à l’intérieur de lui, ou serait maintenant masquée par son nom | Elle est réécrite comme la référence la plus courte qui mène à sa cible depuis l’endroit où elle se trouve, ou depuis le niveau supérieur quand aucune autre n’y mène |
| Mène encore à sa cible                                                                                          | Elle reste comme elle est écrite                                                                                                                                      |

Un changement de nom et un nouvel élément réécrivent de la même façon les références que leur nom masquerait.

Quand le texte ne peut pas être changé sur place ainsi (une vue nomme un scénario à l’intérieur de l’élément), le déplacement est refusé au lieu de réécrire tout le fichier. Voir [Déplacer un bloc dans un conteneur](../guide/moving.md#déplacer-un-bloc-dans-un-conteneur).

### Les indications

La disposition place l’élément dans son nouveau conteneur, donc les indications qui le plaçaient avant disparaissent, dans chaque vue qui le dessinait à l’ancien endroit :

- Son `pin`.
- Chaque `pin` entre lui, ou ce qu’il contient, et ce qui est resté.
- Leurs noms dans un `align` ou un `order` qui nomme aussi quelque chose qui est resté.

Les lignes `pin … at` de ce qu’il contient restent, car elles comptent depuis son coin. Seules les lignes qui portent sur lui changent. Les vues de séquence gardent les leurs.

| Une vue `layout fixed`        | Ce qu’elle fait                                                                                                                                                                        |
| ----------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Celle où l’élément est déposé | Épingle l’élément                                                                                                                                                                      |
| Une autre                     | Écrit la taille qu’avait le `pin` de l’élément comme un `size`, et perd les points de pli des lignes entre ce que l’élément contient, qui étaient tracées autour de son ancienne place |

## Une ligne de texte avec une erreur

Une ligne de texte avec une erreur garde son erreur.

- Elle disparaît en entier avec le bloc où elle se trouve (un scénario qui en contient une n’est pas supprimé), ou quand son instruction ne porte que sur ce que la modification supprime ou masque.
- Sinon, seuls des noms y changent : ceux de ce que la modification renomme, déplace, supprime ou masque.

## Modifications refusées

Un déplacement qui ne peut pas s’écrire sur place est refusé, comme dit plus haut. Celles-ci le sont aussi :

- Toute autre modification après laquelle le texte ne dirait pas ce qu’elle fait, comme un élément qui masque le nom d’une ligne dont une vue règle le tracé.
- Dans un texte avec une erreur, une modification qui ne peut se faire qu’en réécrivant tout le fichier. Le message donne la ligne et l’erreur à corriger.
- Dans tout texte, une modification qui ajouterait une erreur.
- Une modification qui changerait quelque chose d’importé, qui ne s’écrit pas dans ce fichier. Le message nomme le fichier qui le déclare (voir [Modèles en plusieurs fichiers](models-in-several-files.md)).

## Le glissement

Glisser un bloc le long de sa propre couche écrit `order` avec les blocs qu’il a dépassés et celui à côté duquel il se trouve maintenant :

- Cela garde les épingles le long du sens de la disposition et les alignements le long de la couche.
- Cela enlève le bloc des autres lignes `order`, et d’un `align` en travers de la couche.
- Le bloc va dans le dernier `order` qui le nommait, quand il y a de la place pour lui.

Voir [Placer par rapport aux voisins](../guide/moving.md#placer-par-rapport-aux-voisins).

Une note, un texte ou une légende, ou un cadre placé en un point, est l’exception. Ils se placent après la disposition, un glissement les épingle donc avec leur propre `at X, Y`, ou attache une note, un texte ou une légende déposés sur un élément (voir [Notes et décorations](decorations-and-connectors.md#sur-le-canevas)).

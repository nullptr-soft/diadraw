# Les tutoriels de l’application

**Help ▸ Tutorials** énumère les tutoriels. Chacun enseigne une chose en quelques petites modifications, en deux minutes environ, dans un diagramme d’exercice à lui. Une barre au bas de la fenêtre donne une tâche à la fois et dit quand elle est faite.

| Tutoriel                  | Ce qu’il enseigne                                                                                 |
| ------------------------- | ------------------------------------------------------------------------------------------------- |
| **Take the tour**         | Le texte et le canevas modifient un même modèle. Commencez ici                                    |
| **One model, many views** | Ajouter une vue, choisir ce qu’elle montre, retirer un bloc d’une seule vue                       |
| **Steer the layout**      | Tourner le flux, placer un bloc par rapport à ses voisins, choisir l’ordre dans une couche        |
| **Lines that say more**   | Donner un libellé à une ligne, changer sa flèche et son apparence, déplacer son extrémité         |
| **Make it yours**         | Colorer un type, donner un style par étiquette, choisir un thème                                  |
| **Tell a story**          | Ouvrir un diagramme de séquence, ajouter un message, mettre les étapes dans l’ordre, les encadrer |

Les tutoriels font partie de l’application : ils n’ont donc pas besoin d’une connexion à internet. VS Code ne les a pas. Une coche dans le menu marque ceux que vous avez suivis jusqu’au bout.

## Faire une étape

Un tutoriel ouvre son diagramme d’exercice à la place de celui que vous avez ouvert et, si celui-ci a des modifications non enregistrées, demande d’abord votre accord.

Un contour marque ce dont parle une étape, comme un mot du texte, un bloc du canevas ou un champ du panneau Properties.

Une étape est faite quand le diagramme montre son résultat : la saisir et la dessiner comptent donc toutes les deux. La barre dit alors ce qui s’est passé et cite le texte qui a été écrit. Chaque tutoriel ci-dessous énumère ce que ses étapes acceptent d’autre.

## La visite

**Help ▸ Tutorials ▸ Take the tour** enseigne DiaDraw en quatre petites modifications. Son diagramme d’exercice est un client, une boutique et un système de paiement.

| Étape                  | Ce que vous faites                              | Ce qu’elle montre                                                             |
| ---------------------- | ----------------------------------------------- | ----------------------------------------------------------------------------- |
| L’écrire               | Changez un nom dans le texte                    | Le texte est le diagramme                                                     |
| Le dessiner            | Faites glisser une ligne d’un bloc à un autre   | Le canevas écrit le texte pour vous                                           |
| Le diriger             | Faites glisser un bloc là où vous le voulez     | La disposition prend votre indication, sous la forme d’une ligne dans une vue |
| Regarder à l’intérieur | Choisissez une autre vue dans la liste des vues | Un modèle peut avoir de nombreuses vues                                       |

La dernière étape de la visite se termine par trois façons de continuer : **Keep drawing** dans le diagramme d’exercice, ouvrir l’un des [exemples](examples.md), ou importer un diagramme d’un autre outil. Un lien au-dessous lance le tutoriel suivant.

### La proposition lors d’une première visite

La première fois que vous ouvrez DiaDraw, la même barre propose la visite. Rien ne démarre de soi-même.

| Vous arrivez                                                                  | La barre montre                                                                   |
| ----------------------------------------------------------------------------- | --------------------------------------------------------------------------------- |
| Sur le diagramme de bienvenue                                                 | Une phrase, **Start the tour**, **Not now** et un bouton de fermeture             |
| Par un lien de partage, ou en ouvrant un fichier avec l’application de bureau | Une seule ligne sous votre diagramme, **Take the tour** et un bouton de fermeture |

**Not now** et le bouton de fermeture ferment tous deux la proposition, et elle ne revient pas. De toute façon, elle ne vient qu’une fois : à votre visite suivante elle a disparu, et **Help ▸ Tutorials ▸ Take the tour** est là à tout moment.

Si vous êtes arrivé par un lien de partage, **Take the tour** demande votre accord avant que le diagramme d’exercice prenne la place du vôtre. Le lien le rouvre.

## Un modèle, plusieurs vues

Ce tutoriel porte sur [ce que montre une vue](what-a-view-shows.md). Son diagramme d’exercice est une boutique faite de trois parties, avec une seule vue qui dessine la boutique comme un seul bloc.

| Étape                           | Ce que vous faites                                                            | Ce qu’elle montre                                     |
| ------------------------------- | ----------------------------------------------------------------------------- | ----------------------------------------------------- |
| Ajouter une vue                 | Tapez une vue de la boutique et choisissez-la dans la liste des vues          | Une deuxième image du même modèle                     |
| Choisir ce qu’elle montre       | Changez le `include **` de la vue en `include *`                              | `include` dit ce que dessine une vue                  |
| Retirer un bloc d’une seule vue | Faites un clic droit sur **Payments** et choisissez **Remove from this view** | Un bloc peut quitter une vue et rester dans le modèle |

### Ce qui compte aussi dans One model, many views

| Étape                           | Se fait aussi par                                                       |
| ------------------------------- | ----------------------------------------------------------------------- |
| Ajouter une vue                 | **Diagram ▸ Open inside**                                               |
| Choisir ce qu’elle montre       | La section **View** du panneau Properties, qui écrit la ligne `include` |
| Retirer un bloc d’une seule vue | La suppression de `payments` dans cette ligne                           |

## Diriger la disposition

Ce tutoriel porte sur les [dispositions](layouts.md) et sur la façon de [placer un bloc par rapport à ses voisins](moving.md#placer-par-rapport-aux-voisins). Son diagramme d’exercice est une boutique dessinée à plat : six blocs dans une seule vue, que DiaDraw dispose.

| Étape                                    | Ce que vous faites                                                                       | Ce qu’elle montre                                                                |
| ---------------------------------------- | ---------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------- |
| Tourner le flux                          | Ajoutez la ligne `layout direction right` à la vue                                       | La vue dit dans quel sens elle va, et DiaDraw place tous les blocs               |
| Placer un bloc par rapport à ses voisins | Maintenez Option (Alt sous Windows et Linux) et faites glisser **Payments** sous **API** | Une ligne qui nomme des blocs reste valable quand le diagramme grandit ou tourne |
| Choisir l’ordre                          | Maintenez la même touche et faites glisser **Cache** au-delà de **Orders**               | `order` dit comment se suivent les blocs d’une même couche                       |

### Ce qui compte aussi dans Steer the layout

| Étape                                    | Se fait aussi par                                                                                                             | Mais pas par                                                           |
| ---------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------- |
| Tourner le flux                          | **Direction**, dans la section **View** du panneau Properties. N’importe quelle direction sauf `down`                         | Une disposition sans direction                                         |
| Placer un bloc par rapport à ses voisins | La saisie de `align api payments`, ou de n’importe quel `align`, `order` ou `pin` à côté d’un bloc ou à une extrémité du flux | Un glissement sans la touche : il écrit `pin … at`, qui donne un point |
| Choisir l’ordre                          | La saisie de `order cache db`. L’étape est faite aussitôt si la deuxième a écrit un `order`                                   |                                                                        |

**Show me** fait chaque glissement comme la tâche le décrit. Là où ce relâchement écrirait une autre ligne que celle dont parle l’étape, comme dans une vue `layout fixed`, il n’écrit rien et la ligne d’état le dit.

## Des lignes qui en disent plus

Ce tutoriel porte sur les [relations](relationships.md) : les lignes entre les blocs. Son diagramme d’exercice est une boutique qui passe d’une ancienne API à une nouvelle, avec un libellé sur chaque ligne.

| Étape                          | Ce que vous faites                                                                             | Ce qu’elle montre                                                   |
| ------------------------------ | ---------------------------------------------------------------------------------------------- | ------------------------------------------------------------------- |
| Dire ce qu’elle fait           | Double-cliquez sur le libellé `uses` et tapez-en un meilleur                                   | Le libellé fait partie de la ligne dans le texte                    |
| Changer sa flèche              | Changez le `->` de `api -> mailer` en `->>` dans le texte                                      | La flèche dit ce que la ligne veut dire                             |
| Lui donner sa propre apparence | Sélectionnez la ligne **writes**, choisissez **Style**, puis **Dotted**                        | Une ligne nommée et un bloc `style` de ce nom gardent son apparence |
| Déplacer son extrémité         | Sélectionnez la ligne **calls** et faites glisser le cercle de sa pointe de flèche sur **API** | Seule l’extrémité change dans le texte                              |

### Ce qui compte aussi dans Lines that say more

| Étape                          | Se fait aussi par                                                                                                                                                          | Mais pas par                             |
| ------------------------------ | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------- |
| Dire ce qu’elle fait           | La saisie dans le texte, **Edit label** dans la barre près d’une ligne sélectionnée, ou **Label** dans le panneau Properties                                               | La suppression du libellé                |
| Changer sa flèche              | N’importe quelle autre flèche, comme `<->`, ou **Arrow** dans le panneau Properties                                                                                        | **Reverse**, qui en fait une autre ligne |
| Lui donner sa propre apparence | N’importe quel [changement de l’apparence d’une ligne](line-styles.md) : une couleur, une épaisseur, une extrémité, ou un bloc `style` pour une ligne que vous avez nommée |                                          |
| Déplacer son extrémité         | [L’une ou l’autre extrémité](reconnecting-lines.md), sur n’importe quel élément, ou la saisie d’un autre nom dans la ligne                                                 |                                          |

Les tâches vous demandent de cliquer sur le libellé d’une ligne parce qu’il est plus facile à atteindre que la ligne elle-même.

Donner un style à une ligne sans nom, c’est deux changements : DiaDraw nomme d’abord la ligne, puis écrit le bloc `style`. L’annulation les reprend un par un.

## À votre façon

Ce tutoriel porte sur les [styles et thèmes](styles-and-themes.md) : l’apparence d’un diagramme. Son diagramme d’exercice est une boutique avec deux bases de données et deux systèmes extérieurs, Bank et Mail. Son texte commence par un bloc `style` pour l’étiquette `external`, que seule Bank porte.

| Étape                        | Ce que vous faites                                                                       | Ce qu’elle montre                                                                 |
| ---------------------------- | ---------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------- |
| Colorer un type              | Ajoutez la ligne `style database { fill teal }` sous le premier bloc                     | Un seul bloc donne un style à tous les éléments d’un type                         |
| Styler d’après une étiquette | Ajoutez `tag "external"` après `"Mail"` dans le texte                                    | Une étiquette donne aux éléments que vous choisissez l’apparence qui va avec elle |
| Choisir un thème             | Sans rien de sélectionné, choisissez un thème dans **Theme**, dans le panneau Properties | Un thème règle tout ce à quoi vous n’avez pas donné de style vous-même            |

### Ce qui compte aussi dans Make it yours

| Étape                        | Se fait aussi par                                                                                                                                                                                                                                                               |
| ---------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Colorer un type              | Un bloc pour n’importe quel type présent dans le diagramme, avec n’importe quelle clé. **Add style block**, sous **Styles** dans le panneau Properties, en écrit un quand rien n’est sélectionné                                                                                |
| Styler d’après une étiquette | N’importe quelle étiquette que nomme un bloc `style`, sur n’importe quel élément, ou l’un des neuf [styles prédéfinis](styles-and-themes.md#styles-prédéfinis), comme `tag "blue"`. **Tags** et les échantillons, sous **Advanced** dans le panneau Properties, en écrivent une |
| Choisir un thème             | N’importe quel thème qui change le dessin, saisi sous la forme `theme sunset` à la première ligne, ou **This view's theme** pour la vue que vous regardez                                                                                                                       |

Un changement que vous ne voyez pas sur le canevas ne compte pas. Si une étape continue d’attendre, c’est peut-être l’un de ceux-ci :

| Étape                        | Ne compte pas                                                                                                  |
| ---------------------------- | -------------------------------------------------------------------------------------------------------------- |
| Colorer un type              | Un bloc pour une étiquette ou pour un seul élément                                                             |
| Colorer un type              | Un bloc qui contient un avertissement, comme une couleur à moitié saisie ou une clé que DiaDraw ne connaît pas |
| Styler d’après une étiquette | Une étiquette à laquelle rien ne donne de style                                                                |
| Styler d’après une étiquette | Une étiquette d’après laquelle la vue choisit des éléments, comme dans `exclude tag "old"`                     |
| Styler d’après une étiquette | Toute étiquette, tant que la vue a une `notation`                                                              |
| Choisir un thème             | Un nom qu’aucun thème ne porte. Saisi dans **Theme**, il crée un nouveau thème vide                            |
| Choisir un thème             | Le retour au thème par défaut en supprimant la ligne                                                           |

**Theme** est sous **General** dans le panneau Properties. Dans une fenêtre peu haute, il faut parfois faire défiler le panneau pour le voir.

## Raconter une histoire

Ce tutoriel porte sur les [diagrammes de séquence](scenario-steps.md) : ce qui se passe entre les blocs, et dans quel ordre. Son diagramme d’exercice est la commande dans une boutique, avec un scénario et deux vues : les blocs et les lignes, et le scénario sous forme de diagramme de séquence. Il manque un message au scénario, et deux y sont dans le mauvais ordre.

| Étape                        | Ce que vous faites                                                                | Ce qu’elle montre                                             |
| ---------------------------- | --------------------------------------------------------------------------------- | ------------------------------------------------------------- |
| Ouvrir l’histoire            | Choisissez **checkout** dans la liste des vues                                    | Une vue peut dessiner un scénario du modèle, étape par étape  |
| Ajouter un message           | Tirez de la ligne en tirets sous **Web app** jusqu’à celle sous **Customer**      | Un message est une étape de plus dans le texte                |
| La mettre dans l’ordre       | Faites glisser le message **confirm order** sous **charge card**                  | Les étapes ont lieu dans l’ordre où elles sont écrites        |
| Encadrer ce qui peut arriver | Tapez `opt "cancelled" { customer -> web "cancel order" }` sous la dernière étape | Un cadre `opt` contient les étapes qui n’ont lieu que parfois |

### Ce qui compte aussi dans Tell a story

| Étape                        | Se fait aussi par                                                                                                                        | Mais pas par                                                        |
| ---------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------- |
| Ajouter un message           | N’importe quel nouveau message entre les participants : dessiné, saisi, ou ajouté dans le panneau **Steps**                              | Un nouveau libellé ou une nouvelle extrémité pour un ancien message |
| La mettre dans l’ordre       | Deux messages quelconques qui échangent leurs places : glissés, déplacés dans le texte, ou avec **↑** et **↓** dans le panneau **Steps** |                                                                     |
| Encadrer ce qui peut arriver | N’importe quel cadre avec une étape dedans, comme `loop` ou `alt`. **Add…** dans le panneau **Steps** en ajoute un vide                  | Un cadre vide                                                       |

Un cadre peut s’étendre sur plusieurs lignes, avec une étape sur chacune. C’est la meilleure forme dans un scénario avec des commentaires. Tant qu’un cadre tient sur une ligne, une modification sur le diagramme ou dans le panneau récrit les étapes, sans les commentaires placés entre elles.

Partez de la ligne en tirets et non du bloc à son sommet : un bloc glisse de côté, ce qui change l’ordre des participants.

Une étape qui a besoin d’un message ou d’un scénario que vous avez supprimé propose **Put it back**. Pour un message, DiaDraw récrit les étapes du scénario, sans les commentaires placés entre elles.

Si vous supprimez le scénario dans le texte et laissez la vue qui le dessine, le texte a une erreur, et l’étape attend que vous annuliez ou supprimiez aussi cette vue.

## La barre des tutoriels

Tous les tutoriels s’expriment par la même barre, et ses boutons font la même chose dans chacun.

### Les boutons de la barre

| Bouton                 | Rôle                                                                                                                                                        |
| ---------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **Show me**            | Fait l’étape pour vous, exactement comme le ferait votre propre modification. Il vous demande d’abord de corriger une erreur dans le texte, s’il y en a une |
| **Skip step**          | Passe à la suite sans faire l’étape                                                                                                                         |
| **Next**               | Passe à la suite une fois l’étape faite. Rien n’avance de soi-même                                                                                          |
| **Put it back**        | Apparaît quand il manque au diagramme une chose dont l’étape a besoin. Il ajoute ce qui manque et garde le reste de votre diagramme                         |
| Le bouton de fermeture | Ferme la barre. Le diagramme d’exercice reste ouvert comme un diagramme ordinaire                                                                           |

Chaque tutoriel, sauf la visite, se termine par **Next tutorial** quand un autre le suit dans la liste, un lien vers la page du guide qui va plus loin, et **Keep drawing**.

**Put it back** ajoute aussi ce qu’aurait produit une étape que vous avez passée, quand une étape suivante en a besoin.

Un tutoriel demande votre accord avant de remplacer un diagramme qui a des modifications non enregistrées, ou qui vient d’un lien de partage. Le reste de l’application fonctionne comme d’habitude pendant un tutoriel, et l’annulation couvre ce que changent ses boutons.

### Quitter et revenir

Si vous fermez la barre, choisir le même tutoriel dans **Help ▸ Tutorials** la ramène à l’étape où vous en étiez, tant que le diagramme d’exercice est encore ouvert. L’application web, et la première fenêtre de l’application de bureau, ramènent aussi la barre à la même étape après un rechargement ou un redémarrage.

Une fois enregistré comme fichier, le diagramme d’exercice est un diagramme à vous. Le tutoriel continue jusqu’à ce que vous le fermiez, et un rechargement ou un redémarrage ne le ramène plus.

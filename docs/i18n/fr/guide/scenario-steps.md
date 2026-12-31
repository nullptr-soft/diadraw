# Modifier les étapes d’un diagramme de séquence

Une vue d’un scénario (`view login of login`) dessine un diagramme de séquence à partir des étapes du scénario ou, avec une disposition en blocs, ses messages comme des lignes numérotées entre des blocs :

```diadraw example
model {
  user = person "User"
  web = container "Web"
  api = container "API"

  login = scenario "Log in" {
    user -> web "Log in"
    alt "valid" {
      web -> api "Check"
      web --> user "Welcome"
    } else "invalid" {
      web --> user "Error"
    }
  }
}

view login of login {
}
```

Tant qu’une telle vue est sur le canevas, le panneau **Steps** énumère ces étapes. Il se trouve dans le panneau Properties, sous les propriétés. Vous y modifiez les étapes, ou bien sur le diagramme ou dans le texte.

## Commencer un diagramme de séquence

Ouvrez la liste des vues au-dessus du canevas, ou **Diagram ▸ Views**, et choisissez **New sequence diagram…**. Donnez un nom au scénario et choisissez **Create**.

- Le scénario s’écrit à la fin du bloc du modèle : `checkout = scenario { web -> db "message" }`.
- Son premier message va d’un élément à un autre de la vue où vous étiez : leurs lignes de vie se voient donc aussitôt.
- Le canevas passe à la vue qui dessine le scénario et qui en prend le nom.
- Une vue de moins de deux blocs donne un scénario sans étapes : ajoutez-les dans le panneau Steps. Les ports et les lignes d’un tableau ne comptent pas comme des blocs.
- Dans un diagramme encore sans éléments, la boîte de dialogue propose d’ajouter une personne et un système avec un premier message.

## Le titre du scénario

Le champ **Scenario title** au-dessus des étapes contient le titre du scénario : le texte entre guillemets après le mot `scenario`. Écrivez-y, puis appuyez sur Retour (Entrée) ou quittez le champ. Échap rétablit le titre.

- Le titre est un nom pour les personnes. **View of**, dans la section **View** des propriétés, énumère le scénario sous ce titre. Le diagramme ne le dessine pas.
- `login = scenario "Log in"` a pour titre `Log in`. La vue et tout le reste du texte l’appellent toujours `login`.
- Videz le champ pour revenir à un scénario sans titre, `login = scenario { … }`. Son propre nom, `login`, en tient alors lieu.
- Un scénario d’un [fichier importé](../dsl/models-in-several-files.md) garde le titre qu’il y a.

## Le panneau Steps

Chaque rangée est une étape, écrite comme dans le texte : `user -> web "Log in"`, `activate web`, `note "retry" over web`.

Les étapes d’un cadre (`alt "card ok"`), de chacune de ses autres sections (`else "declined"`) et d’une corégion (`coregion over web`) sont en retrait sous sa rangée. Les rangées omettent les accolades : le retrait montre ce qui est dans quoi.

| Pour               | Faites ceci                                                                                                         |
| ------------------ | ------------------------------------------------------------------------------------------------------------------- |
| Ajouter une étape  | Choisissez son type dans **Add…**. Elle se met sous la rangée sélectionnée, ou à la fin s’il n’y en a pas           |
| Changer une étape  | Écrivez dans sa rangée, puis appuyez sur Retour (Entrée) ou quittez la rangée. Échap rétablit la rangée             |
| Déplacer une étape | Sélectionnez sa rangée et appuyez sur **↑** ou **↓**. Elle se déplace d’une ligne, avec les étapes qu’elle contient |
| Retirer une étape  | Sélectionnez sa rangée et appuyez sur **Remove**. Les étapes qu’elle contient partent aussi                         |

Deux règles gardent la liste en ordre :

- Un cadre reste un cadre et une section une section : changez son opérateur ou son libellé, pas ce qu’il est.
- Une étape entre dans un cadre quand elle passe sa première ou sa dernière ligne, et en sort de la même façon : quelques appuis la mènent donc n’importe où.

### Ce que propose Add

**Add…** a une entrée pour chaque type d’étape :

| Type          | Entrées                                                                                                                            |
| ------------- | ---------------------------------------------------------------------------------------------------------------------------------- |
| Messages      | Message, Async message, Reply, Named message, Create, Lost message, Found message, Gate in, Gate out                               |
| Lignes de vie | Destroy, Activate, Deactivate, Coregion                                                                                            |
| Marques       | Note, Divider, Delay, Ref, Continuation, State invariant                                                                           |
| Contraintes   | Time constraint, Duration constraint, General ordering                                                                             |
| Cadres        | `alt`, `opt`, `loop`, `par`, `critical`, `break`, `group`, `seq`, `strict`, `neg`, `assert`, `ignore`, `consider`, et else section |

- La nouvelle étape nomme des participants du scénario. Changez-la selon vos besoins.
- **Create** est là tant qu’un élément ne participe pas encore au scénario.
- Les contraintes sont là une fois que le scénario a des messages nommés qu’elles peuvent désigner.
- Une **else section** va dans un cadre : sélectionnez la rangée du cadre ou une étape qui s’y trouve.
- Ajoutée après une étape au milieu d’une section, une section else commence là. Les étapes qui suivent dans cette section passent dans la nouvelle.

### Numéroter les messages

Cliquez sur une partie vide du canevas et cochez **Number the messages** sous **View** dans le panneau Properties. Cela écrit `autonumber` dans la vue, pas dans le scénario : une autre vue du même scénario garde donc ses messages tels quels.

Au même endroit, **Shows** et **Except** choisissent [de qui la vue dessine la ligne de vie](what-a-view-shows.md#choisir-ce-quelle-montre).

## Sur le canevas

Les étapes d’un diagramme de séquence se modifient aussi sur le diagramme :

| Pour                                                  | Faites ceci                                                                                                   |
| ----------------------------------------------------- | ------------------------------------------------------------------------------------------------------------- |
| Sélectionner une étape                                | Cliquez dessus                                                                                                |
| Déplacer une étape                                    | Faites-la glisser vers le haut ou vers le bas. Une ligne montre où elle ira                                   |
| Ajouter un message                                    | Tirez d’une ligne de vie à une autre. Le message s’ajoute à l’endroit où vous avez appuyé                     |
| Donner à un message un autre émetteur ou destinataire | Sélectionnez le message, puis faites glisser la poignée de l’une de ses extrémités sur une autre ligne de vie |
| Retirer une étape                                     | Sélectionnez-la et appuyez sur Suppr (Retour arrière). Les étapes qu’elle contient partent aussi              |
| Annuler la sélection                                  | Appuyez sur Échap                                                                                             |
| Donner une autre place à un participant               | Faites glisser sa tête de côté                                                                                |

- Une étape sélectionnée sur le diagramme l’est aussi dans le panneau Steps, et une rangée sélectionnée dans le panneau est entourée d’un contour sur le diagramme.
- Un message ajouté par glissement se lit `user -> web "message"`. Changez son texte dans le panneau Steps.
- Faire glisser une tête écrit le `order` de la vue avec toutes les lignes de vie dans leur nouvel ordre (voir la [référence du DSL](../dsl/scenarios.md)).

### Où cliquer et faire glisser

On clique sur un message, une note, un séparateur, un délai ou un ref, et on le fait glisser, par son propre dessin. Les autres étapes ont ces prises :

| Vous cliquez ou faites glisser                           | Ce que c’est, et ce que déplace un glissement                                                                 |
| -------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------- |
| Le bord supérieur d’un cadre ou la case de son opérateur | Le cadre. Il se déplace avec toutes les étapes qu’il contient, et jamais en lui-même                          |
| Une ligne `else`                                         | Une section. La ligne se déplace parmi les étapes de son cadre : la section en prend donc plus ou moins       |
| Le bord inférieur d’un cadre                             | La fin du cadre. Elle remonte au-delà des dernières étapes du cadre, ou descend au-delà des étapes au-dessous |
| Une extrémité d’une barre d’activation                   | Son étape `activate` ou `deactivate`                                                                          |
| Un crochet d’une corégion                                | Sa première ou sa dernière ligne                                                                              |

Le bord inférieur d’un cadre n’entre pas dans un autre cadre.

## Supprimer un scénario

Allez à une vue du scénario, ouvrez la liste des vues ou **Diagram ▸ Views**, et choisissez **Remove scenario “…”**. Une question nomme les vues qui partent avec lui : toutes les vues du scénario, car aucune n’a rien à montrer sans lui. Les éléments et les lignes entre eux restent, ainsi que les commentaires au-dessus du scénario ou d’une vue. Un seul **Undo** rétablit le scénario et ses vues.

On ne peut pas supprimer ainsi un scénario dont le texte a une erreur, car il peut contenir des lignes que le diagramme ne montre pas. Ni un scénario dont une vue n’a pas de `}`. Corrigez d’abord l’erreur, ou supprimez-le dans le texte. Un scénario d’un fichier importé se supprime dans ce fichier.

**Remove “…”** dans le même menu ne supprime que la vue. Un scénario sans vue en reçoit [une à lui](../dsl/scenarios.md#un-scénario-quaucune-vue-ne-dessine), que le texte n’écrit pas : le diagramme le montre donc toujours.

## Ce qu’une modification change dans le texte

Chaque modification est un seul changement du texte, qu’un seul **Undo** annule. Elle ne change que les lignes des étapes qu’elle concerne :

- Une étape changée garde son retrait et un commentaire à la fin de sa ligne.
- Une étape déplacée emmène les commentaires au-dessus d’elle.
- Les autres étapes restent telles qu’elles sont écrites.
- Une rangée ne peut pas contenir de commentaire. Écrivez les commentaires dans le texte.

Le bloc d’un scénario ne met pas forcément chaque étape sur sa propre ligne, par exemple quand un cadre est écrit sur une seule. Le bloc est alors récrit, sans les commentaires qu’il contient, et l’application dit qu’elle a remis le texte en forme. Undo rétablit les commentaires.

## Quand une modification n’est pas faite

| Ce qui ne va pas                                                                                 | Ce qui se passe                                                                 |
| ------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------- |
| Le texte ne pourrait pas être relu, par exemple une étape nomme un élément que le modèle n’a pas | La rangée garde ce que vous avez saisi, et la raison s’affiche sous les rangées |
| Le texte du scénario a une erreur                                                                | Le panneau vous demande de la corriger d’abord dans le texte                    |

La syntaxe des étapes est dans la [référence du DSL](../dsl/scenarios.md).

# Grouper des formes

Un groupe est un cadre avec un titre autour de formes qui vont ensemble, comme « Backend » autour d’un service et de sa base de données. Vous en créez un avec ce qui est sélectionné sur le canevas, et il devient un bloc `group` dans le texte.

## Quel cadre utiliser

Trois sortes de cadres se ressemblent et n’ont pas le même sens :

| Cadre                                            | Ce que c’est                                                            | Où on le voit            | Comment en créer un                                                                        |
| ------------------------------------------------ | ----------------------------------------------------------------------- | ------------------------ | ------------------------------------------------------------------------------------------ |
| Un groupe                                        | Des éléments réunis sous un titre, dans le modèle                       | Dans toutes les vues     | Sélectionnez-les et choisissez **Group selection**                                         |
| Un [cadre](annotating-a-view.md) de **Annotate** | Une ligne en tirets autour d’éléments, une remarque sur une seule image | Dans cette vue seulement | **Add shape ▸ Annotate ▸ Box**                                                             |
| Un conteneur, comme un système                   | Un élément à part entière, auquel appartiennent ceux qu’il contient     | Dans toutes les vues     | Ajoutez-le, et [faites-y glisser les autres](moving.md#déplacer-un-bloc-dans-un-conteneur) |

Un groupe n’est pas un élément. Aucune ligne ne peut s’y terminer, et les identifiants des éléments qu’il contient restent les mêmes.

## Créer un groupe

Sélectionnez une ou plusieurs formes et appuyez sur ⌘G (Ctrl+G sous Windows et Linux). **Edit ▸ Group selection**, la barre à côté de plusieurs formes sélectionnées et le menu du clic droit font la même chose. Le nouveau groupe s’appelle « Group », et son titre est ouvert à la saisie : tapez un nom et appuyez sur Entrée.

Les touches agissent sur ce qui est sélectionné sur le canevas. Si vous étiez en train d’écrire dans le panneau de texte ou dans un champ, cliquez d’abord sur le canevas.

```
model {
  web = container "Web"
  // Takes the orders.
  api = container "API"
  mail = container "Mail"
  db = database "Orders"
  api -> db "stores"
}
```

Avec `api` et `db` groupés sous « Backend », ce texte devient

```
model {
  web = container "Web"
  group "Backend" {
    // Takes the orders.
    api = container "API"
    db = database "Orders"
  }
  mail = container "Mail"
  api -> db "stores"
}
```

Le bloc est écrit là où était le premier des éléments, et les autres l’y rejoignent. Chacun emmène ses commentaires : ceux juste au-dessus, et ceux à côté de lui quand il n’y a rien d’autre sur sa ligne.

Le reste du texte ne change pas. Undo annule le titre saisi, puis le groupe.

### Ce qui peut entrer dans un groupe

| Vous sélectionnez                                                | Ce qui se passe                                              |
| ---------------------------------------------------------------- | ------------------------------------------------------------ |
| Des formes d’un même conteneur, ou toutes hors de tout conteneur | Elles sont groupées à cet endroit                            |
| Une seule forme                                                  | Elle reçoit un groupe à elle                                 |
| Une forme et quelque chose à l’intérieur                         | La forme est groupée, avec ce qu’elle contient               |
| Un groupe, seul ou avec des formes à côté                        | Le nouveau groupe l’entoure                                  |
| Toutes les formes d’un groupe, ou certaines                      | Le nouveau groupe est créé à l’intérieur de celui-là         |
| Des formes de conteneurs différents                              | Refusé : un groupe contient des éléments d’un seul conteneur |
| Des formes de groupes différents                                 | Refusé : dégroupez-les d’abord                               |
| Un port, ou une ligne de tableau                                 | Refusé : il reste sur son élément. Sélectionnez l’élément    |
| Une forme que déclare un autre fichier                           | Refusé : modifiez ce fichier                                 |

Quand un groupe est refusé, un message dit pourquoi et rien ne change.

## Faire entrer ou sortir une forme

Faites glisser une forme sur le cadre du groupe, entre les formes qu’il contient ou sur son titre, et relâchez : elle entre dans le groupe. Faites-la glisser hors du cadre, sur une partie vide du canevas, et elle en sort. Pendant le glissement, le cadre où elle entrerait est entouré d’un contour, et le libellé dit `into group Backend` ou `out of group Backend`.

Pour un conteneur, le libellé dit `into Shop`, sans le mot « group ». Une forme du groupe peut devenir un conteneur aussi : avec le pointeur sur `api`, le libellé dit `into api`.

| Vous faites glisser                                                   | Ce qui se passe                                                       |
| --------------------------------------------------------------------- | --------------------------------------------------------------------- |
| Une forme sur le cadre                                                | Elle entre dans le groupe, en dernier dans son bloc                   |
| Une forme d’un conteneur sur un cadre extérieur à celui-ci            | Elle quitte aussi le conteneur, et son identifiant change             |
| Une forme d’un groupe sur le cadre d’un autre                         | Elle change de groupe                                                 |
| Une forme d’un groupe intérieur sur le cadre extérieur                | Elle reste dans le groupe extérieur                                   |
| Une forme hors de son cadre                                           | Elle quitte le groupe, et est écrite juste après le bloc du groupe    |
| Une forme à l’intérieur de son propre cadre                           | Elle se déplace seulement                                             |
| La seule forme dessinée dans un cadre, sur une partie vide du canevas | Elle garde son groupe : le cadre la suit. Utilisez plutôt **Ungroup** |
| Plusieurs formes sélectionnées, ou un groupe par son cadre            | Elles se déplacent ensemble et restent dans leurs groupes             |

Une fois `mail` déposé sur le cadre de « Backend », le texte ci-dessus devient

```
model {
  web = container "Web"
  group "Backend" {
    // Takes the orders.
    api = container "API"
    db = database "Orders"
    mail = container "Mail"
  }
  api -> db "stores"
}
```

La forme emmène ses commentaires, comme quand elle entre dans un conteneur.

Quand la dernière forme d’un groupe va dans un autre groupe ou un conteneur, le groupe vide est retiré. Les commentaires et les lignes écrits dans le bloc restent où ils étaient, de même qu’un bloc qui contient une ligne avec une erreur. Undo rétablit les deux.

Ce qui arrive à la place de la forme dépend de la vue :

| Vue                                                             | La place de la forme                                                                                                        |
| --------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------- |
| Celle où vous faites le glissement, arrangée par sa disposition | La disposition la place, dans le groupe ou à l’extérieur. Son `pin`, et son nom dans un `align` ou un `order`, sont retirés |
| Celle où vous faites le glissement, avec `layout fixed`         | Elle est épinglée là où vous la relâchez                                                                                    |
| Toute autre                                                     | Ses lignes restent. Quand elle change aussi de conteneur, [elles disparaissent](moving.md#où-le-bloc-est-placé)             |

Pour agrandir plutôt le cadre, maintenez Command (Ctrl sous Windows et Linux) pendant le glissement : hors du cadre, la forme garde son groupe, et le cadre grandit avec elle. Un conteneur l’accueille toujours.

## Changer le titre

| Où                    | Comment                                                                                        |
| --------------------- | ---------------------------------------------------------------------------------------------- |
| Sur le canevas        | Double-cliquez sur le titre, ou sélectionnez le groupe et appuyez sur F2                       |
| Le panneau Properties | Sélectionnez le groupe et écrivez dans **Title**                                               |
| Les menus             | **Edit ▸ Edit label** ou **Edit ▸ Rename**, ou un clic droit sur le cadre, puis **Edit title** |

Entrée l’applique et Échap le laisse tel qu’il était. Un groupe a besoin d’un titre : un titre vide n’est donc pas accepté. Deux groupes peuvent avoir le même.

Pour sélectionner un groupe, cliquez sur son titre ou sur son cadre.

## Dégrouper

Sélectionnez un ou plusieurs groupes et appuyez sur ⇧⌘G (Ctrl+Maj+G), ou choisissez **Edit ▸ Ungroup**. Le cadre disparaît et ce qu’il contenait reste, au même endroit dans le texte et sélectionné sur le canevas. Si le groupe était dans un autre, ses formes sont maintenant dans celui-là.

**Delete** est différent : la commande retire du fichier le groupe et tout ce qu’il contient.

## Son effet sur la disposition

Dans une vue qu’arrange la disposition, les formes d’un groupe sont placées les unes à côté des autres : grouper peut donc les déplacer. Dans une vue `layout fixed`, chaque forme épinglée reste à sa place, et le cadre est dessiné autour d’elles.

Il arrive que le cadre ne laisse pas de place à quelque chose que demande la vue : par exemple, à une forme hors du groupe qu’un `pin` ou un `align` garde à côté d’une forme du groupe. La même modification retire alors cette ligne de la vue, et Undo la rétablit avec l’ancien groupement. Il en va de même pour Ungroup.

## Dans VS Code

Dans l’aperçu, un clic droit sur une sélection donne **Group Selection** et **Ungroup**, et un double-clic sur le titre d’un groupe permet de le changer. Ces deux commandes n’y ont pas de raccourci, car VS Code utilise Ctrl+G pour aller à une ligne.

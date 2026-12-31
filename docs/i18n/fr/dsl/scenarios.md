# Scénarios

Un scénario, ce sont les étapes d’une interaction, comme une connexion : qui envoie quel message à qui, et dans quel ordre. Il se trouve dans le modèle à côté des éléments, sous la forme `name = scenario "Title" { … }`. Le titre est facultatif : sans lui, le nom du scénario le remplace.

Une vue `of` ce scénario dessine les étapes comme un diagramme de séquence, ou comme des lignes numérotées entre des blocs (un diagramme dynamique C4). Les mêmes participants peuvent prendre part à de nombreux scénarios, et les relations du modèle restent un résumé de qui parle à qui.

```
model {
  user = person "User"
  web = container "Web"
  api = container "API"

  login = scenario "Log in" {
    user -> web "Log in"          // ->  call, ->> async, --> reply
    activate web
    alt "valid" {
      web --> user "Welcome"
      note "token issued" over web api
    } else "invalid" {
      web --> user "Error"
      note "logged" right of web
    }
    deactivate web
    divider "Later"
    delay "5 minutes"
    ref "Logout" over user web
    loop "every 30 s" { web ->> api "heartbeat" }
  }
}

view login of login {
  autonumber
}
```

## Étapes

Les étapes sont des messages, des activations, des notes, des refs, des séparateurs, des délais et des cadres.

| Étape          | Écrit                                                                                      |
| -------------- | ------------------------------------------------------------------------------------------ |
| Un message     | `user -> web "Log in"` : `->` est un appel, `->>` un message asynchrone, `-->` une réponse |
| Une activation | `activate web`, puis `deactivate web`                                                      |
| Une note       | `note "text" over a b`, `note "text" left of a` ou `note "text" right of a`                |
| Un ref         | `ref "text" over a b`                                                                      |
| Un séparateur  | `divider "Later"`                                                                          |
| Un délai       | `delay "5 minutes"`                                                                        |
| Un cadre       | `alt "valid" { … } else "invalid" { … }`                                                   |

Les notes et les refs placent leur texte en premier. Une note ou un ref dans l’ancien ordre, `note over a b "text"` ou `ref over a b "text"`, est une erreur qui montre l’étape à écrire.

### Cadres

| Cadres                                                                                       | Sections                                       |
| -------------------------------------------------------------------------------------------- | ---------------------------------------------- |
| `alt`, `opt`, `loop`, `par`, `critical`, `break`, `group`, ainsi que `seq` et `strict` d’UML | Des sections `else "label" { … }` facultatives |
| `neg`, `assert`, `ignore` et `consider` d’UML                                                | Une seule section : un `else` est une erreur   |

## D’autres étapes pour les diagrammes de séquence UML

```
sent = user -> web "Log in"          // a named message, for the constraints below
web -> new session "open"            // creates session: its head is drawn at the message
destroy session                      // ends session's lifeline with a cross
web -> lost "ping"                   // a lost message; found -> web "tick" is a found one
[ -> web "call"                      // a gate: in through the frame's left side
web -> ] "reply"                     // and out through its right side
coregion over web { … }              // steps on one lifeline, in any order
continuation "Logged in" over user web
invariant "{balance >= 0}" over web  // a state invariant, on one lifeline
time "{t..t+3}" at sent              // a time constraint on a named message
duration "{0..13}" from sent to got  // a duration constraint between two messages
sent before got                      // a general ordering
```

### Les extrémités d’un message

Un message a un participant à une extrémité au moins.

| Écrit   | Règle               |
| ------- | ------------------- |
| `[`     | Commence un message |
| `]`     | Termine un message  |
| `found` | N’est qu’une source |
| `lost`  | N’est qu’une cible  |

Là où un élément s’appelle `lost` ou `found`, le mot désigne quand même l’extrémité, avec un avertissement. `new` n’est lu comme mot-clé que si un nom le suit sur la même ligne.

### Les noms des messages

- Les noms des messages sont uniques dans leur scénario.
- `time`, `duration` et `before` nomment ses messages ; un autre nom, ou celui d’un élément, est une erreur.
- Un message ne prend pas le nom d’un élément ou d’un scénario de sa portée, car une contrainte le lirait ainsi.
- Supprimer un participant supprime ses messages et les contraintes qui les nomment.

Un message ne peut pas porter le nom d’un mot qui commence une étape : `activate`, `deactivate`, `destroy`, `note`, `divider`, `delay`, `ref`, `coregion`, `continuation`, `invariant`, `time`, `duration`, `autonumber`, l’opérateur d’un cadre, `else` ou `before`.

Une étape qui se termine par un nom (`activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to`, `before`) l’a sur la même ligne.

### L’ordre des étapes

Les étapes sont lues dans l’ordre où elles sont écrites, y compris les branches d’un cadre, même celles de `par` :

- un participant que crée `new` ne prend part à rien avant ce message ;
- un participant que termine `destroy` ne prend part à rien après ;
- deux branches ne peuvent donc pas créer chacune le même participant.

Les messages d’une corégion commencent ou se terminent sur sa ligne de vie.

Enfreindre l’une de ces règles est une erreur qui dit ce qu’il faut déplacer.

## Où se déclare un scénario

Un scénario se déclare dans le bloc du modèle ou dans un élément. Dans un élément, son identifiant est celui de l’élément suivi de son nom (`shop.checkout`), et ses étapes nomment les éléments à partir de là, comme le font les relations de l’élément.

Le nom du scénario fait partie des noms d’éléments ; aucun élément ne peut donc le porter. Le nommer là où un élément est attendu (`include login`, `a -> login`) est une erreur qui dit de le dessiner avec `view … of login`.

## Une vue d’un scénario

C’est la vue qui décide comment les étapes sont dessinées.

### Participants

| La vue              | Dessine                                                                    |
| ------------------- | -------------------------------------------------------------------------- |
| N’a pas d’`include` | Chaque élément que nomment les étapes                                      |
| A un `include`      | Exactement ce qu’il énumère, comme dans toute vue (`include user web api`) |
| A un `exclude`      | Pas celui qu’il nomme, ni aucun de ceux d’un conteneur qu’il nomme         |

Dans une séquence, les étapes d’un participant que la vue ne dessine pas ne sont pas dessinées, avec un avertissement.

### L’ordre des lignes de vie

Les lignes de vie viennent dans l’ordre où les étapes les nomment pour la première fois. `order api web user` les met dans cet ordre : chacune est avancée juste avant la première de celles qui doivent la suivre, et les autres gardent leur ordre.

Comme dans une vue en couches, `order` ordonne deux à deux les noms voisins. Un nom que la vue ne dessine pas y rompt la chaîne, et l’`order` est signalé comme non suivi.

Sans `order`, un `include` dont les noms auraient mis les lignes de vie dans un autre ordre reçoit un avertissement qui montre l’`order` à écrire. C’est l’ordre que donnait autrefois `include`, y compris pour des noms à côté d’un joker ou d’un sélecteur.

```
view authentication of login {
  include user web              // these two, and no other participant
  order web user
}
```

### Numéroter les messages

`autonumber` numérote les messages. Dans une séquence, `autonumber` compte les messages dessinés, `1`, `2`, sans numéros imbriqués. Sur les blocs, les messages sont toujours numérotés : voir [Numéros](#numéros).

### Disposition

Une vue de scénario est dessinée avec `layout sequence`. Elle l’obtient sans instruction `layout`, ou avec une instruction qui ne nomme aucun algorithme. DiaDraw écrit l’algorithme de la vue d’un scénario quand c’en est un autre, `layout layered` compris.

## Un scénario sur des blocs

Avec une disposition de blocs (`layered`, `fixed`, `grid`, …), la vue dessine le scénario sur les blocs, comme les diagrammes dynamiques de C4.

| Partie du scénario             | Est dessinée comme                                                                                          |
| ------------------------------ | ----------------------------------------------------------------------------------------------------------- |
| Élément que nomment les étapes | Un bloc, comme dans toute vue : avec ses ports, et à l’intérieur de son parent quand la vue montre celui-ci |
| Message                        | Une ligne entre deux blocs, avec son numéro et son texte pour libellé                                       |

```
view signin of login {
  layout layered direction right
}
```

### Numéros

Les messages sont numérotés dans l’ordre, `1.`, `2.`. Un cadre ou une corégion prend un numéro et numérote sous celui-ci les messages qu’il contient, à travers toutes ses sections : `3.1`, `3.2`, et les messages d’un cadre à l’intérieur `3.2.1`.

Sur les blocs, les messages sont toujours numérotés ; `autonumber` y donne donc un avertissement.

### Quels messages ont une ligne

La vue ne dessine que ces lignes, pas les relations du modèle. Un `connector` ou un `route` n’y dessine donc rien, avec un avertissement.

| Un message                                                            | Sur les blocs                                                             |
| --------------------------------------------------------------------- | ------------------------------------------------------------------------- |
| Asynchrone (`->>`)                                                    | Une ligne asynchrone                                                      |
| Un appel ou une réponse                                               | Une ligne simple                                                          |
| Vers un élément que la vue ne dessine pas (`exclude bank.api.signin`) | Une ligne vers son ancêtre dessiné le plus proche, comme toute ligne      |
| Avec une extrémité que la vue ne dessine pas du tout                  | Aucune ligne, et un avertissement qui nomme le message et cette extrémité |
| Entre un bloc et lui-même, ou un bloc à l’intérieur                   | Ni ligne ni avertissement, comme pour une ligne qui y serait écrite       |
| Un message perdu, trouvé ou de porte                                  | Aucune ligne : il n’a pas de bloc à une extrémité                         |

Dessiner un message jusqu’à l’ancêtre dessiné le plus proche, c’est ainsi qu’une vue montre moins de détails. Un message sans ligne garde son numéro.

Un message perdu, trouvé ou de porte n’est dessiné que par la séquence, comme les autres étapes : les notes, les activations, les refs, les séparateurs, les délais, les contraintes et les libellés des cadres.

## Un scénario qu’aucune vue ne dessine

Un scénario qu’aucune vue ne dessine reçoit quand même un diagramme : l’application en ajoute une vue, qui porte son nom, avant toutes les autres, y compris la vue par défaut de tout.

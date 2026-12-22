# Vues et scénarios

## Vues et sélecteurs

`include` et `exclude` choisissent ce que montre une vue, avec les sélecteurs des blocs de style :

```
view services {
  include container component      // every container and component
  exclude tag "legacy"             // …but none tagged legacy
}
view people {
  include person tag "customer" shop.web
}
```

- `*` désigne tous les éléments dans la portée de la vue : les enfants de la portée dans une `view … of x`, sinon tous les éléments sauf ceux qui sont dans un élément fermé (un type de bibliothèque marqué `closed`, comme `fc:predefined`) : ses enfants sont sa définition, qu’une `view … of` lui montre, si bien qu’une vue de tout le dessine fermé. Une vue qui en nomme un le montre. Un type (`container`, `c4:browserapp`), une étiquette (`tag "legacy"`) ou les deux (`container tag "legacy"`) choisissent parmi ces mêmes éléments. Un type choisit aussi les types construits sur lui : `include bpmn:task` choisit les tâches utilisateur et les tâches de service, et `include process` les éléments de `kind phase = process`. Une `c4:instance` est choisie telle qu’elle est écrite, par `c4:instance`, un type déclaré sur elle et ses propres étiquettes, bien qu’elle soit dessinée comme l’élément que nomme son `of`.
- Un nom désigne un élément lorsqu’il se résout depuis la portée de la vue (`shop.web`, ou `web` dans `view … of shop`) ; sinon c’est un type, s’il est intégré, fourni par une bibliothèque utilisée ou porté par un élément. Aucun élément ne porte le nom d’un type, donc les deux ne se rencontrent jamais. Tout le reste est une erreur `Unknown element`.
- `**` dans une `view … of x` ajoute à `*` la portée elle-même, dessinée comme un contour autour de ses enfants, et ses voisins : les éléments hors de la portée qui ont une ligne vers ou depuis n’importe quoi à l’intérieur, à toute profondeur et dans les deux sens. Chaque voisin est dessiné tel quel, dans un contour de son parent (un niveau au-dessus, pas plus) ; un voisin de premier niveau est un simple bloc. Les lignes qui n’atteignent qu’un tel contour ne sont pas dessinées. Sans portée, `**` vaut `*`. La seconde étoile désigne les voisins, pas un niveau plus profond : ce qui est dans les enfants reste remonté vers eux.
- `exclude` retire de tout ce que la vue contient, voisins et parents compris, et un parent retiré n’est pas ajouté pour son voisin : `include **` avec `exclude person` laisse de côté les personnes autour d’un système. `exclude **` vaut `exclude *`, avec un avertissement.
- Un type ou une étiquette dans `include` ou `exclude` qui ne sélectionne rien dans la vue donne un avertissement.
- Une vue sans `include` inclut `*`. Une vue avec portée dont l’élément n’a pas d’enfants, et qui ne nomme elle-même aucun élément, donne un avertissement : elle ne montre rien.
- Une vue trace entre deux `c4:instance` d’un même `c4:environment` une ligne pour chaque ligne entre ce dont elles sont `of`, avec son libellé, ses classificateurs, son type, ses étiquettes et son apparence (les blocs qui nomment la ligne aussi). Comme une ligne remontée vers un ancêtre visible, elle est dessinée, pas écrite : renommer ou supprimer la ligne du conteneur change chaque diagramme de déploiement, et une ligne écrite entre les deux blocs est dessinée à la place. Une ligne entre des éléments à l’intérieur de ce dont elles sont `of`, ou une vue qui ne dessine que les nœuds, donne une seule ligne entre deux blocs, la première, comme toute ligne remontée. Une ligne dessinée ne peut pas encore être nommée par `route` ou `connector`.

```
view containers of shop {
  include **          // les conteneurs de la boutique, dans un contour de la boutique, et qui leur parle
}
```

## Scénarios

Un scénario est la suite des étapes d’une interaction, comme une connexion : qui envoie quel message à qui, dans l’ordre. Il se trouve dans le modèle à côté des éléments, sous la forme `name = scenario "Label" { … }`, et une vue `of` ce scénario dessine ses étapes en diagramme de séquence, ou en lignes numérotées entre des blocs (un diagramme dynamique C4). Les mêmes participants peuvent prendre part à plusieurs scénarios, et les relations du modèle restent un résumé de qui parle à qui.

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
  include user web api
  autonumber
}
```

- Les étapes sont des messages, des activations, des notes, des `ref`, des séparateurs, des délais et des cadres. Les cadres sont `alt`, `opt`, `loop`, `par`, `critical`, `break`, `group` et, d’UML, `seq`, `strict`, `neg`, `assert`, `ignore` et `consider`, avec pour chacun des sections facultatives `else "label" { … }`. Les notes et les `ref` donnent leur texte en premier : `note "text" over a b`, `note "text" left of a`, `ref "text" over a b`. Une note ou un `ref` dans l’ancien ordre, `note over a b "text"` ou `ref over a b "text"`, est une erreur qui montre l’étape à écrire.
- D’autres étapes, pour les diagrammes de séquence UML :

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

  Un message a un participant à une extrémité au moins. `[` commence un message et `]` en termine un ; `found` n’est qu’une source et `lost` qu’une cible, et si un élément s’appelle `lost` ou `found`, le mot désigne quand même l’extrémité, avec un avertissement. `new` n’est lu comme mot-clé que si un nom le suit sur la même ligne. Les noms de messages sont uniques dans leur scénario, et `time`, `duration` et `before` nomment des messages de celui-ci ; un autre nom est une erreur. Un message ne prend pas le nom d’un élément ou d’un scénario de sa portée, qu’une contrainte lirait comme tel. Supprimer un participant supprime ses messages et les contraintes qui les nomment. Les étapes se lisent dans l’ordre où elles sont écrites, y compris les branches d’un cadre, celles de `par` comprises. Un participant que `new` crée ne prend aucune part avant ce message, et un participant que `destroy` termine n’en prend plus après ; deux branches ne peuvent donc pas créer chacune le même participant. Les messages d’une corégion commencent ou finissent sur sa ligne de vie. `neg`, `assert`, `ignore` et `consider` ont une seule section, sans `else`. Chacun de ces cas est une erreur qui indique quoi déplacer. Un message ne porte pas le nom d’un mot qui commence une étape : `activate`, `deactivate`, `destroy`, `note`, `divider`, `delay`, `ref`, `coregion`, `continuation`, `invariant`, `time`, `duration`, `autonumber`, l’opérateur d’un cadre, `else` ou `before`. Une étape qui finit par un nom (`activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to`, `before`) l’a sur la même ligne.

- Un scénario se déclare dans le bloc du modèle ou dans un élément. Dans un élément, son identifiant est celui de l’élément suivi de son nom (`shop.checkout`), et ses étapes nomment les éléments à partir de là, comme les relations de l’élément.
- Le nom du scénario fait partie des noms d’éléments : aucun élément ne peut le porter, et l’employer là où un élément est attendu (`include login`, `a -> login`) est une erreur qui indique de le dessiner avec `view … of login`.
- La vue décide de la façon de dessiner les étapes : l’ordre des lignes de vie (les éléments nommés par `include` d’abord, dans cet ordre, puis tout autre élément que nomment les étapes), `exclude` pour écarter un participant (dans une séquence, ses étapes ne sont alors pas dessinées, avec un avertissement) et `autonumber` pour numéroter les messages.
- Une vue d’un scénario est dessinée avec `layout sequence` ; sans instruction `layout`, elle le reçoit. L’imprimeur écrit la disposition de chaque vue d’un scénario, `layout layered` compris.
- Avec une disposition en blocs (`layered`, `fixed`, `grid`, …), la vue dessine le scénario sur les blocs, comme les diagrammes dynamiques de C4 : chaque élément que nomment les étapes est un bloc, dessiné comme dans toute vue (avec ses ports, dans son parent quand la vue montre le parent), et chaque message est une ligne entre deux blocs, avec pour libellé son numéro et son texte. Les messages sont numérotés dans l’ordre, `1.`, `2.` ; un cadre ou une co-région prend un numéro et numérote les messages qu’il contient sous celui-ci, à travers toutes ses sections, `3.1`, `3.2`, et un cadre à l’intérieur `3.2.1`. La vue ne trace que ces lignes, pas les relations du modèle : un `connector` ou une `route` n’y dessine donc rien, avec un avertissement. Un message asynchrone (`->>`) est dessiné comme une ligne asynchrone ; un appel et une réponse comme des lignes simples. Un message vers un élément que la vue ne dessine pas (`exclude bank.api.signin`) est tracé vers son plus proche ancêtre dessiné, comme toute ligne : c’est ainsi qu’une vue prend du recul. Un message sans ligne garde son numéro. Celui dont une extrémité n’est pas du tout dessinée reçoit un avertissement qui le nomme, ainsi que cette extrémité. Celui qui relie un bloc à lui-même ou à un bloc qu’il contient n’a ni ligne ni avertissement, comme une ligne écrite à cet endroit. Un message perdu, trouvé ou de porte n’a pas de bloc à une extrémité : il n’est dessiné que par la séquence, comme les autres étapes (notes, activations, références, séparateurs, délais, contraintes et libellés des cadres). Sur les blocs, les messages sont toujours numérotés, donc `autonumber` y donne un avertissement. (L’`autonumber` d’une séquence compte les messages qu’elle dessine, `1`, `2`, sans hiérarchie.)

  ```
  view signin of login {
    layout layered direction right
  }
  ```

- Un scénario qu’aucune vue ne dessine reçoit quand même un diagramme : l’hôte ajoute une vue à son nom, avant la vue par défaut de tout le modèle.

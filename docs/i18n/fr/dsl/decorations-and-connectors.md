# Notes, décorations et connecteurs

## Notes et décorations

Les notes, les textes libres, les cadres et les légendes appartiennent à une seule vue, pas au modèle. Ils annotent le diagramme sans y ajouter d’éléments : les autres vues du modèle restent épurées.

```
view checkout of shop {
  include *
  layout layered direction right
  text "Checkout, container level" { fontSize 18 bold true }
  note consistency "Orders are eventually consistent" below db
  note "Owned by team Web" left of web
  box pci "PCI scope" around api db
  legend below db
  note "Check the cache TTL"
  note "Draft" at 40, -80 size 160, 60
  note legacy "Legacy: remove in Q3" below db {
    fill "#fee2e2"
    stroke "#dc2626"
  }
}
```

| Objet                                               | Disposition                                                                            |
| --------------------------------------------------- | -------------------------------------------------------------------------------------- |
| `note [name] "text" [anchor] [{ look }]`            | Note adhésive ; un connecteur en tirets la relie à l’élément auquel elle est attachée. |
| `text [name] "text" [anchor] [{ look }]`            | Texte libre, titre ou légende.                                                         |
| `box [name] ["label"] around a b … [{ look }]`      | Cadre arrondi en tirets entourant les blocs des éléments, libellé en haut à gauche.    |
| `box [name] ["label"] at X, Y size W, H [{ look }]` | Cadre à coordonnées fixes.                                                             |
| `legend [name] [anchor] [{ look }]`                 | une clé de ce que la vue dessine (voir plus bas)                                       |

Un ancrage place l’objet par rapport à un élément de la vue (`below`, `above`, `left of` ou `right of`) ou utilise `at X, Y`, avec une taille facultative `size W, H`. Sans ancrage, les textes s’empilent au-dessus du diagramme, et les notes et les légendes en colonne à sa droite. Les décorations sont placées après le calcul de la disposition et ne déplacent donc jamais les éléments : si l’une d’elles devait recouvrir un nœud, un libellé d’arête ou une autre note, elle s’écarterait davantage de son élément. Le texte d’une note revient à la ligne à 200 px.

- Le nom est facultatif et doit être unique dans la vue. Il permet aux opérations d’édition et aux applications hôtes de désigner l’objet (le SVG le porte dans `data-name` ; chaque décoration a un attribut `data-decoration="<index>"` et la classe `dd-decoration dd-note|dd-text|dd-box|dd-legend`).
- L’apparence est un bloc d’entrées `key value`, comme dans un bloc de style, sur la ligne de la décoration ou une par ligne : `fill`, `stroke`, `strokeWidth`, `dashed` (les cadres sont en tirets sauf si `dashed false`), `dashPattern`, `rounded`, `opacity`, `fontColor`, `fontSize`, `bold`, `italic`, `align`, `verticalAlign`. Toute autre clé donne un avertissement et est omise, car une décoration ne la dessine pas ; un `fontStyle` avec le gras ou l’italique donne un avertissement, car une décoration les écrit `bold true` et `italic true` ; le gras et l’italique sont lus ainsi et les autres bits restent `fontStyle`. L’imprimeur garde l’apparence sur la ligne de la décoration tant que celle-ci ne dépasse pas 100 colonnes, et écrit une apparence plus longue à raison d’une clé par ligne. Une décoration sans apparence propre reste sur une ligne. L’apparence de toutes les notes à la fois vient du thème : de sa règle `style note`. Le bloc `style note` du document met en forme les éléments du type `note`, pas ces notes.
- `style "…"` sur une décoration est une erreur qui montre le bloc à écrire à la place (`text "Title" style "fontSize=18;fontStyle=1"` donne `{ fontSize 18 bold true }`), ou qui, si le bloc est aussi présent, demande de supprimer la chaîne. Le bloc montré ne contient que les clés qu’une décoration dessine, donc un `shape=…` dans la chaîne n’est pas repris ; une chaîne sans aucune d’elles (`style "shape=hexagon"`) demande d’être supprimée.
- Supprimer un élément supprime les décorations qui lui sont attachées ou qui l’encadrent.
- `note`, `text`, `box`, `legend` et `around` sont des mots-clés contextuels : des éléments peuvent toujours porter ces noms. Dans une liste de noms, `legend` est toujours un nom (`include api legend db`), car une légende commence sa propre ligne. Un nom de décoration qui est aussi l’identifiant d’un élément donne un avertissement : `note customer "VIP"` est une note libre nommée `customer`, et l’avertissement propose `note "VIP" below customer`, qui l’attache à l’élément. Dans un scénario, `note "…" over …` et `note "…" left of …` sont des étapes, pas des décorations.

### Légende

Une légende est une clé de la vue, construite à partir de ce que la vue dessine : elle n’est donc jamais périmée. Elle n’a pas de texte propre : sous le titre « Legend », elle énumère, chacun avec un échantillon dessiné comme la vue le dessine, dans le thème de la vue et avec les règles de style du document (mais sans la ligne de type C4, que donne le libellé à côté) :

- chaque type d’élément que la vue dessine comme un bloc (un élément dessiné comme la frontière autour de ses enfants n’en est pas un), par son libellé de bibliothèque (`User task`), le type C4 d’un type C4 intégré (`Software System`) ou son nom (`Process`). Une `c4:instance` est listée comme ce dont elle est une instance, sauf si les règles de style de son propre type, ou un type déclaré sur elle, lui donnent une apparence ou une forme propre : `Container instance`, ou `Container replica` pour un `kind replica = c4:instance` ;
- chaque étiquette à laquelle une règle de style donne une apparence propre, avec le type qui la porte : `Software System (external)`, `Container instance (hot)` (ou `Container (hot) instance` quand l’étiquette est sur ce dont elle est une instance, et `Container (hot) instance (hot)` quand elle est sur les deux). Un élément qui porte une telle étiquette est listé là et non sous son type simple, et une étiquette qu’aucune règle ne dessine autrement n’est pas listée ;
- chaque type de ligne (`Inherits`, `Aggregates`) et chaque étiquette de ligne qui a une apparence (`Relationship (async)`), avec une ligne simple (`Relationship`) à côté quand la vue en dessine aussi une.

Dans chacun de ces groupes, les rangées suivent l’ordre dans lequel les éléments et les lignes de la vue sont écrits. Dans une vue d’un scénario, elle liste les types des participants ; les messages ne sont pas encore listés.

Son apparence prend `fill` (le fond du thème sauf indication contraire), `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded` et `opacity` pour son cadre, et `fontColor`, `fontSize` et `italic` pour son texte ; toute autre clé donne un avertissement, et un `fontStyle` n’est lu que pour l’italique. Ses rangées grandissent avec `fontSize`. Une `size` plus petite que ses rangées ne les coupe pas : elles dépassent du cadre. Une légende placée près d’un élément n’a pas de trait en tirets vers lui, et part avec l’élément quand il est supprimé, comme une note ; un nom qui est aussi l’identifiant d’un élément donne un avertissement qui propose `legend below <element>`. Un mot qui commence un ancrage (`below`, `above`, `left`, `right`, `at`) ou une chaîne d’apparence (`style "…"`) n’est jamais le nom d’une légende : `legend left` est donc un ancrage auquel manquent son `of` et son élément.

```
view containers of shop {
  include **
  legend key below db { fontSize 12 }
}
```

## Connecteurs

Une ligne longue, ou une ligne vers une étape qu’une autre vue dessine, peut être dessinée en connecteurs : de petits symboles étiquetés qui disent « continuez au symbole de même étiquette ». Dans le modèle, la ligne reste une seule ligne ; seule cette vue la dessine en deux parties.

```
view main {
  exclude archive
  connector "A" err -> read         // une paire de cercles étiquetés A
  connector "P2" post -> archive    // archive est exclu : un renvoi de page à post
}
```

- `connector "étiquette" ligne` désigne la ligne comme `route` : par ses extrémités, avec `#n` pour la n-ième ligne entre elles, ou par le nom de la relation. L’étiquette est obligatoire : c’est ce que les deux connecteurs d’une paire ont en commun.
- Si la vue montre les deux extrémités, elle dessine une paire : une courte ligne de la source vers un cercle, et d’un second cercle vers la cible ; l’étiquette et les classificateurs vont sur la première partie ; chaque partie dessine l’extrémité qu’elle touche (rôle, multiplicité, qualificatifs et marques comme le losange, la pointe de flèche ou la croix, qu’elles viennent de l’extrémité, d’un style ou du type de la ligne), et rien de l’autre. À son connecteur, une partie répète la pointe de flèche que la ligne a à l’autre extrémité (classique, ouverte ou bloc plein), pour que le sens s’y voie aussi : la partie de `a -> b` à la source entre dans son cercle avec cette pointe, et la partie de `a <-> b` à la cible en sort avec une. Aucune autre marque n’est dessinée à un connecteur : ni losange, ni patte d’oie, ni le triangle creux d’UML. Le test porte sur la forme : un type qui dessine son sens par une autre marque (le `message` de BPMN et sa pointe creuse, une demi-pointe `async`) ne montre pas encore de sens à un connecteur. Si elle n’en montre qu’une, elle y dessine un renvoi de page : un pentagone pointant vers le bas, que sa courte ligne rejoint comme une partie de paire rejoint son cercle.
- Un clic sur un connecteur sélectionne la ligne. Supprimer, renommer ou reconnecter la ligne met ses connecteurs à jour, comme sa `route`.
- Chaque mise en page automatique place les connecteurs comme des nœuds, chacun dans le conteneur et les couloirs de son extrémité. Une mise en page fixe laisse conteneurs et couloirs tels qu’ils sont dessinés et pose chaque connecteur juste à côté d’un côté de son extrémité, en sortant de la source dans le sens de la vue, en entrant dans la cible à contresens et, pour une ligne à un port, en sortant du côté du port ; un connecteur peut alors tomber hors du couloir de son extrémité.
- Le SVG donne aux connecteurs le `data-id` de la ligne et la classe `dd-edge dd-connector`. L’export draw.io les écrit comme des renvois sur la même page ou vers une autre page, chacun avec sa propre ligne courte.
- Une ligne entre des descendants masqués est dessinée entre leurs ancêtres visibles, comme toute ligne, et ses connecteurs aussi.
- Un connecteur est dimensionné pour son étiquette à la taille du thème ; un `fontSize` plus grand venant de l’apparence de la ligne n’y est dessiné qu’aussi grand qu’il y tient.
- Une étiquette désigne un seul endroit où continuer : les lignes qui la partagent doivent aboutir au même élément, tel que la vue le dessine.
- Avertissements : un second `connector` pour la même ligne (le dernier l’emporte), une `route` pour une ligne dessinée en connecteurs, une étiquette vide, une même étiquette pour des lignes qui aboutissent à des éléments différents, et un connecteur que la vue ne peut pas dessiner (aucune extrémité dans la vue ; aucune ligne propre entre ses extrémités, parce que les deux sont dans un même élément, que l’une est dans l’autre ou qu’une autre ligne relie déjà ces deux éléments ; ou la vue d’un scénario).
- Une ligne qui aboutit à une ligne n’a pas d’extrémité à elle pour un connecteur : la vue la dessine entière, avec un avertissement. Une ligne ou un lien (`on`) vers une ligne dessinée en connecteurs va au milieu de sa ligne courte côté source, ou côté cible quand seule la cible est dessinée ; l’export draw.io l’y fait aboutir aussi.
- Ce n’est pas le connecteur UML entre parties ou ports, qui est une ligne de type `uml:connects`.
- `connector` est un mot-clé contextuel : dans une liste, comme `include api connector db`, c’est le nom d’un élément, sauf si une étiquette entre guillemets le suit.

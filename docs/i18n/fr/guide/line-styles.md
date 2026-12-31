# Extrémités et styles de trait

La flèche d’une relation (`->`, `->>`, `<->`) donne l’aspect habituel : une ligne pleine ou en tirets avec une pointe pleine. Dans une notation comme UML ou un modèle entité-association, les extrémités et la ligne elle-même ont un sens, et c’est un style qui les choisit.

```diadraw example
style places { startArrow ERmandOne endArrow ERzeroToMany }
style notifies { dashed true dashPattern "1 3" endArrow open }

model {
  customer = process "Customer"
  order = process "Order"
  places = customer -> order "places"
  notifies = order -> customer "notifies"
}
```

Un type de relation apporte sa notation, comme dans `book -[uml:inherits]-> item` (voir [Types de relations](../dsl/relationship-kinds.md)). Cette page concerne toutes les autres lignes.

## Les choisir dans l’application

Sélectionnez une ligne. Le panneau Properties montre son apparence sous **Connection style**, et chaque réglage y écrit une ou deux clés du style de la ligne.

| Réglage                          | Ce qu’il choisit                                                                                                     | Clé qu’il écrit          |
| -------------------------------- | -------------------------------------------------------------------------------------------------------------------- | ------------------------ |
| **Line**                         | La couleur                                                                                                           | `stroke`                 |
| **Line width**                   | L’épaisseur de la ligne                                                                                              | `strokeWidth`            |
| **Line pattern**                 | Pleine, en tirets, pointillée, tirets courts ou longs, tiret et point, ou tiret et deux points                       | `dashed`, `dashPattern`  |
| **Double line**                  | Deux lignes fines au lieu d’une                                                                                      | `double`                 |
| **Routing**                      | Comment la ligne va d’une extrémité à l’autre (voir [Le tracé](#le-tracé))                                           | `edgeStyle`              |
| **Corners**                      | Vifs, arrondis, ou une courbe lisse par les points de pli                                                            | `rounded`, `curved`      |
| **Source**, **Target**           | L’extrémité de chaque côté, parmi quatre groupes : Arrows, Shapes, Lines et Crow's foot                              | `startArrow`, `endArrow` |
| **Filled start**, **Filled end** | Décochée, un triangle, un losange, un cercle ou un carré est dessiné vide. Affichée une fois cette extrémité choisie | `startFill`, `endFill`   |

Un réglage écrit sa clé dans le bloc de style qui nomme la ligne (`style places { … }`) et laisse le reste de votre texte tel quel. Revenir à la valeur par défaut retire la clé.

Pour cela, une ligne a besoin d’un nom. Une ligne sans nom en reçoit un quand vous lui donnez un style pour la première fois, d’après son libellé ou sinon ses extrémités (`customer_order`), et son `route` suit le nouveau nom. Pour choisir le nom vous-même, tapez-le d’abord dans le champ **Name** sous **Advanced**.

## Les écrire dans le texte

Les mêmes clés vont dans un bloc de style qui nomme la ligne, comme dans l’exemple ci-dessus. Pour donner un style à toutes les lignes d’un type ou d’une étiquette, nommez plutôt le type ou l’étiquette (voir [Styles et thèmes](styles-and-themes.md)) :

```
style relationship async { dashed true dashPattern "1 3" endArrow open }
style relationship tag "legacy" { stroke "#999999" }
```

Une ligne importée de draw.io prend son apparence dans le bloc de son étiquette, comme `style relationship tag "black line" { … }`.

### Les extrémités

`startArrow` et `endArrow` prennent ces valeurs. Ce sont les noms de draw.io : un diagramme importé de draw.io garde donc ses extrémités.

| Valeur                                  | Dessinée comme                   | Usage courant                                       |
| --------------------------------------- | -------------------------------- | --------------------------------------------------- |
| `classic`                               | Flèche                           | Un appel ou une dépendance (l’extrémité par défaut) |
| `block`                                 | Triangle                         | L’héritage UML (vide, `endFill false`)              |
| `open`                                  | Flèche ouverte                   | Une dépendance UML, un message                      |
| `async`, `openAsync`                    | Demi-flèche, demi-flèche ouverte | Un message asynchrone                               |
| `doubleBlock`                           | Double triangle                  | Un flux rapide ou prioritaire                       |
| `diamond`                               | Losange                          | La composition UML (plein), l’agrégation (vide)     |
| `oval`                                  | Cercle                           | Un point de connexion                               |
| `box`                                   | Carré                            | Un port ou un qualificateur                         |
| `circlePlus`                            | Cercle avec un plus              | L’inclusion UML                                     |
| `halfCircle`                            | Réceptacle                       | Une interface requise                               |
| `baseDash`, `dash`, `cross`             | Barre, barre oblique, croix      | Un arrêt, une rupture, un flux interdit             |
| `ERone`, `ERmandOne`, `ERzeroToOne`     | Patte de corbeau : un            | Un, exactement un, zéro ou un                       |
| `ERmany`, `ERoneToMany`, `ERzeroToMany` | Patte de corbeau : plusieurs     | Plusieurs, un ou plusieurs, zéro ou plusieurs       |
| `none`                                  | Rien                             | Une ligne sans direction                            |

Sans `endArrow`, une ligne se termine par une flèche. Sans `startArrow`, elle n’a rien au départ, sauf si elle s’écrit avec `<->`. `startFill false` et `endFill false` rendent une forme vide.

### La ligne

| Clé                 | Effet                                                                                                       |
| ------------------- | ----------------------------------------------------------------------------------------------------------- |
| `dashed true`       | Met la ligne en tirets, comme le fait `->>`                                                                 |
| `dashPattern "1 3"` | Les tirets : `1 3` donne des points, `3 3` des tirets courts, `12 6` des longs, et `8 3 1 3` tiret et point |
| `double true`       | Deux lignes, avec la couleur de fond de la page entre elles                                                 |
| `strokeWidth 2`     | L’épaisseur, 1.25 par défaut                                                                                |
| `stroke "#999999"`  | La couleur                                                                                                  |
| `rounded true`      | Des coins arrondis                                                                                          |
| `curved true`       | Des courbes lisses par les points de pli                                                                    |

Trois d’entre elles dépendent d’autre chose :

- Un `dashPattern` ne se voit que sur une ligne en tirets. Le réglage **Line pattern** de l’application écrit les deux clés.
- `rounded` et `curved` ne se voient que là où une ligne se plie : à angle droit, autour des blocs, le long d’un `route`, ou aux courts segments d’une ligne Straight+.
- L’espace d’une ligne double montre la couleur de la page, même là où la ligne traverse un groupe ou un conteneur coloré.

### Le tracé

`edgeStyle` choisit comment va la ligne. Sans lui, c’est la disposition qui la trace.

| `edgeStyle`           | Dans l’application                      | Comment va la ligne                                                                 |
| --------------------- | --------------------------------------- | ----------------------------------------------------------------------------------- |
| non réglé             | Par défaut                              | Comme la trace la disposition                                                       |
| `none`                | Straight                                | D’un seul trait droit, en passant par ses points de pli                             |
| `perpendicular`       | Straight+ (extrémités perpendiculaires) | Tout droit, entre deux courts segments perpendiculaires aux côtés de ses extrémités |
| `orthogonalEdgeStyle` | Right angles                            | À angles droits                                                                     |

```diadraw example
style direct { edgeStyle none }
style square { edgeStyle perpendicular }
style angled { edgeStyle orthogonalEdgeStyle }

model {
  order = process "Order"
  stock = process "Stock"
  invoice = process "Invoice"
  parcel = process "Parcel"
  direct = order -> stock "Straight"
  square = order -> invoice "Straight+"
  angled = order -> parcel "Right angles"
}

view routing {
  include *
  layout fixed
  pin order at 0, 120
  pin stock at 320, 0
  pin invoice at 320, 190
  pin parcel at 320, 340
}
```

Une ligne Straight+ part tout droit de chaque extrémité sur 16 pixels, puis joint ces deux segments par un trait droit, en passant par les points de pli s’il y en a. D’où part un court segment dépend de l’extrémité :

| L’extrémité est               | D’où part son segment                                                               |
| ----------------------------- | ----------------------------------------------------------------------------------- |
| Sur un bloc                   | Du milieu du côté que croise une ligne allant du centre du bloc à l’autre extrémité |
| Fixée (`route … from … to …`) | Perpendiculairement au côté le plus proche                                          |
| Sur un port                   | Perpendiculairement au côté du port                                                 |

Certaines lignes se dessinent autrement :

- Dans une vue disposée automatiquement, une ligne Straight ou Straight+ est tracée depuis l’endroit où ses extrémités ont été placées et ne contourne pas les autres blocs.
- Une ligne vers elle-même ou vers une ligne de tableau garde son propre tracé.
- Là où le court segment d’un port traverserait le propriétaire du port, la ligne contourne ce propriétaire entre ses segments, sauf si vous lui avez donné des points de pli.
- L’autre extrémité de cette ligne, sur un bloc, prend le côté qu’atteint le détour le plus court, sauf si un `route` fixe cette extrémité ou si le bloc est pivoté.

## Vers draw.io et retour

| Quoi                                           | Exportation vers draw.io                                                                                           | Importation depuis draw.io                                                                   |
| ---------------------------------------------- | ------------------------------------------------------------------------------------------------------------------ | -------------------------------------------------------------------------------------------- |
| Extrémités, `dashPattern`, `curved`, `rounded` | Accompagnent la ligne                                                                                              | Sont reprises                                                                                |
| `double`                                       | Est omis : la ligne double de draw.io est une autre sorte de ligne, sans pointes de flèche                         | La ligne double de draw.io (`shape=link`) est reprise comme `double`, sans pointes de flèche |
| Straight+                                      | Les bouts des courts segments sont écrits comme points de passage : draw.io dessine donc la ligne de la même façon | Les points de passage sont retirés                                                           |

Une ligne double importée de draw.io y repart telle qu’elle est venue, sauf si elle a été importée sans ses propriétés draw.io. Sur une ligne ER, la ligne double de draw.io signifie une participation totale, que dessine la notation ER.

# Bibliothèques de formes

Une bibliothèque est un ensemble nommé et versionné de **formes** (dessins), de **formes composites** (assemblages d’autres formes), de **types** (types d’éléments non intégrés au DSL) et de **fragments** (extraits de source DiaDraw à insérer). Elle contient aussi des **correspondances** avec les noms utilisés par d’autres outils. C’est ainsi qu’on étend DiaDraw : un greffon est une bibliothèque. Les documents nomment les bibliothèques qu’ils utilisent ; les applications hôtes les résolvent. Ni le rendu ni l’importation n’accèdent au réseau.

```
use "c4@^1"
use "aws-icons@^2.1" as aws

style user { shape c4.person }
style fn { shape aws.lambda }

model {
  user = person "User"
  fn = component "Handler" classifier "Node"
  user -> fn
}
```

- `use "<name>[@<range>]" [as <alias>]` précède le modèle. Sans `as`, l’alias est le dernier segment du nom, les caractères non admis étant remplacés par `_` (`@acme/cloud-shapes` → `cloud_shapes`). Chaque alias doit être unique dans le document.
- `shape <alias>.<shape>` désigne une forme simple ou composite de la bibliothèque. Si l’hôte ne peut pas résoudre la référence, il utilise la forme habituelle du type de l’élément ; `diadraw check`, `diadraw render` et l’éditeur émettent un avertissement.
- `<id> = <alias>.<kind>` déclare un élément d’un type ajouté par la bibliothèque (voir [Types d’éléments](#types-déléments)). Un type inconnu est représenté par un bloc et produit le même avertissement.
- Les plages de versions suivent semver : `^1`, `~1.2`, `1.x`, `>=1.2 <2`, `1.2 - 1.6`, `^1 || ^2`, ou des versions exactes.

## Résolution

Pour résoudre un `use`, DiaDraw cherche dans cet ordre :

1. la version fixée par `diadraw-lock.json` pour cette combinaison exacte `name@range` (le fichier de verrouillage le plus proche, dans le dossier du document ou un dossier parent), si elle est en cache ;
2. la version en cache la plus élevée qui satisfait la plage ;
3. la version intégrée la plus élevée qui satisfait la plage.

Le cache se trouve dans `$DIADRAW_CACHE`, à défaut dans `$XDG_CACHE_HOME/diadraw/libraries`, sinon dans `~/.cache/diadraw/libraries`. Il contient une archive JSON par version. Rien n’est téléchargé à cette étape : une bibliothèque absente de tous ces emplacements est signalée comme non installée. L’application web ne dispose que des bibliothèques intégrées.

## Commandes

```bash
diadraw lib init shapes --name team-shapes   # manifest, an example shape and fragment, README
diadraw lib build shapes                     # check and build → shapes/dist/library.json
diadraw lib pack shapes                      # → shapes/dist/team-shapes-0.1.0.ddlib and its integrity
diadraw lib add shapes/dist/team-shapes-0.1.0.ddlib   # install into the cache, pin in diadraw-lock.json
diadraw lib add https://example.com/libs/aws-icons-2.1.0.ddlib
diadraw lib add c4@^1                        # pin a built-in (or cached) library
diadraw lib install                          # make the cache hold everything the lockfile pins
diadraw lib list                             # built-in and installed libraries
diadraw lib build --drawio stencils.min.js --set aws4,flowchart -o libs
```

`add` accepte un dossier de bibliothèque, une archive `.ddlib` ou `.json`, une URL `http(s)` ou le `name[@range]` d’une bibliothèque intégrée ou en cache. La commande affiche la ligne `use` à coller. Seules `add` et `install` utilisent le réseau, uniquement pour les URL fournies à `add` ou inscrites dans le fichier de verrouillage. `install` vérifie chaque archive par rapport à la version fixée et au champ `integrity` du fichier de verrouillage (`sha256-…` du JSON canonique de l’archive).

Le fichier de verrouillage `diadraw-lock.json` est destiné à être versionné :

```json
{
  "lockfileVersion": 1,
  "libraries": {
    "c4@^1": { "version": "1.0.0", "resolved": "builtin", "integrity": "sha256-…" },
    "team-shapes@^0.1.0": {
      "version": "0.1.0",
      "resolved": "libs/team-shapes-0.1.0.ddlib",
      "integrity": "sha256-…"
    }
  }
}
```

`resolved` est un chemin relatif au fichier de verrouillage, une URL, `builtin` ou `cache:<name>@<version>` pour une bibliothèque présente uniquement dans le cache local (que `install` ne peut pas restaurer ailleurs).

## Le manifeste

Le dossier source d’une bibliothèque contient `diadraw-library.json` :

```json
{
  "name": "team-shapes",
  "version": "0.1.0",
  "description": "Shapes for our services",
  "license": "MIT",
  "source": { "kind": "original" },
  "shapes": {
    "gateway": {
      "label": "API gateway",
      "category": "Edge",
      "kind": "component",
      "svg": "shapes/gateway.svg",
      "width": 48,
      "height": 48,
      "keywords": ["api", "ingress"]
    },
    "store": { "label": "Store", "base": "cylinder", "kind": "database" }
  },
  "kinds": {
    "edge": {
      "label": "Edge service",
      "description": "Anything that terminates client traffic",
      "shape": "gateway",
      "stereotype": "edge"
    },
    "topic": { "label": "Topic", "base": "hexagon", "fill": "#fde68a", "stroke": "#b45309" }
  },
  "composites": {
    "gateway_with_store": {
      "width": 120,
      "height": 48,
      "parts": [
        { "shape": "gateway", "x": 0, "y": 0, "width": 48, "height": 48 },
        { "shape": "store", "x": 72, "y": 0, "width": 48, "height": 48 }
      ]
    }
  },
  "fragments": {
    "edge": {
      "label": "Gateway in front of a service",
      "params": [{ "name": "service", "default": "api" }],
      "text": "fragments/edge.draw"
    }
  },
  "mappings": { "drawio": { "mxgraph.team.gateway": "gateway" } },
  "themes": {
    "corporate": {
      "extends": "default",
      "background": "#fafafa",
      "rules": [
        {
          "kind": "system",
          "style": { "fill": "#aa0000", "stroke": "#7a0000", "fontColor": "#ffffff" }
        },
        { "tag": "external", "style": { "fill": "#e5e5e5" } },
        { "target": "relationships", "style": { "stroke": "#4a4a4a" } }
      ]
    }
  },
  "dependencies": { "c4": "^1" }
}
```

| Champ             | Signification                                                                                                                                                                                                                                                                                                                                                                                                                                                       |
| ----------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `name`, `version` | nom au format npm (minuscules, `-._`, préfixe `@scope/` facultatif), version semver                                                                                                                                                                                                                                                                                                                                                                                 |
| `license`         | expression SPDX pour les dessins ; `licenseNotes` pour les conditions supplémentaires                                                                                                                                                                                                                                                                                                                                                                               |
| `source`          | origine des dessins : `original`, `drawio-stencils`, `plantuml-stdlib`, `svg`, `other`, avec `url`, `commit`, `sets`                                                                                                                                                                                                                                                                                                                                                |
| `shapes`          | identifiant → `svg` (chemin ou balisage en ligne) ou `base` (forme de base du moteur de rendu), `label`, `category`, `kind` pour les nouveaux éléments, taille, `keywords`, `style`                                                                                                                                                                                                                                                                                 |
| `composites`      | forme assemblée à partir de `parts`, chacune étant une forme de cette bibliothèque (ou `dep.shape` d’une dépendance) placée dans le cadre de la forme composite                                                                                                                                                                                                                                                                                                     |
| `kinds`           | identifiant → type d’élément : `shape` (forme simple ou composite de cette bibliothèque, ou `dep.shape`) ou `base`, `kind` (le type sur lequel il est construit), `fill`, `stroke`, `fontColor`, `stereotype`, `width` et `height` (sa taille par défaut), `hideName`, `owns`, `closed`, `compartments`, `marks`, `factStyles` et `facts` (voir plus bas), `label`, `description`, `category`, `keywords`, `abstract`, `drawing`, `on`                              |
| `parts`           | identifiant → `svg` : les dessins dont le `drawing` d’un type est composé                                                                                                                                                                                                                                                                                                                                                                                           |
| `renamed`         | `kinds` et `relationships`, chaque ancien identifiant → ce qu’il faut écrire maintenant (`${alias}` désigne l’alias, comme dans `fragments`)                                                                                                                                                                                                                                                                                                                        |
| `fragments`       | source DiaDraw (fichier `.draw` ou texte en ligne) à insérer dans `model { … }` ; `${param}` reçoit un paramètre, `${alias}` l’alias attribué à la bibliothèque                                                                                                                                                                                                                                                                                                     |
| `open`            | accepter tout nom de forme et la dessiner avec `base` (pour les jeux d’icônes dont les noms ne sont pas énumérés)                                                                                                                                                                                                                                                                                                                                                   |
| `mappings`        | pour chaque format (`plantuml`, `plantuml-include`, `plantuml-local`, `structurizr`, `drawio`, `bpmn`), nom externe → identifiant de forme                                                                                                                                                                                                                                                                                                                          |
| `themes`          | identifiant → thème comme dans `theme … { … }` ([dsl.md](dsl.md#vos-propres-thèmes)) : `extends` (thème de cette bibliothèque, thème intégré ou `dep.theme` ; un thème de cette bibliothèque l’emporte sur un thème intégré du même nom, sauf s’il étend son propre nom), clés de thème, `rules` (objets à `target`, `kind`, `tag` et `style`, comme dans le JSON du modèle : un type est intégré, propre à cette bibliothèque et lu sous son alias, ou `dep.kind`) |
| `dependencies`    | bibliothèques sur lesquelles reposent les formes composites, `name` → plage de versions                                                                                                                                                                                                                                                                                                                                                                             |

Le `kind` d’une forme simple ou composite (le type de l’élément que la palette ajoute pour elle) désigne un type propre à la bibliothèque si elle en possède un de ce nom ; sinon, il désigne un type intégré.

## Types d’éléments

Le DSL intègre treize types d’éléments (`person`, `system`, `container`, `component`, `database`, `queue`, `process`, `decision`, `start`, `end`, `note`, `group` et `port`) ; les types UML, BPMN, ER et d’organigramme appartiennent aux bibliothèques intégrées `uml`, `bpmn`, `er` et `flowchart`. Une bibliothèque en ajoute sous `kinds` et les documents les utilisent via son alias :

```
use "team-shapes@^0.1" as team

model {
  lb = team.edge "Load balancer"
  orders = team.topic "Orders"
  lb -> orders
}
```

Le type donne aux éléments leur apparence. Tout le reste (libellés, `classifier`, enfants, ports, relations, vues) fonctionne comme pour n’importe quel élément.

- **Forme.** `shape` utilise un dessin de la bibliothèque (dimensionné et légendé comme une référence `shape`) ; `base` emploie une forme de base du moteur de rendu (`hexagon`, `cylinder`, etc.). La `shape` propre à l’élément prime.
- **Couleurs.** `fill`, `stroke` et `fontColor` sont l’apparence propre du type, comme pour un type déclaré : elles sont dessinées par-dessus les règles du thème (y compris sa règle pour le type ou pour `tag "external"`), et les blocs de style du document par-dessus elles.
- **Construit sur.** `kind` nomme un autre type de la bibliothèque sur lequel celui-ci se construit : ses faits et son apparence s’y appliquent, et les règles de style et `include` de ce type atteignent ses éléments (`style bpmn.event { … }` atteint chaque événement BPMN). Un type `abstract` ne sert que de base : un élément de ce type est une erreur qui énumère les types à écrire.
- **Faits.** `facts` sont ce que ses éléments indiquent d’eux-mêmes (`trigger timer`), comme dans [dsl.md](dsl.md) ; un type construit sur un autre a aussi ses faits.
- **Dessin.** `drawing` compose la notation du type à partir des `parts` de la bibliothèque, selon les faits de ses éléments : `width` et `height` (le cadre), `labelPosition` (`inside` ; sinon le nom est dessous), `row` (`x`, `y` et `step` : où les marqueurs le long d’un bord sont centrés) et `layers`, dessinés dans l’ordre. Le `part` d’un calque nomme une partie, ou avec `{fact}` la partie de la valeur du fait (`marker_{trigger}` est `marker_timer` pour `trigger timer` ; comme le nom d’une partie dit sa valeur jusqu’au `_` suivant, `marker_timer_filled` n’est pas un `marker_{trigger}`) ; `if` ne le dessine que pour ces valeurs, `unlessStyle` pas quand le style de l’élément a cette valeur (`{"gatewayMarker": "0"}` ; une clé activée/désactivée prend `"1"` ou `"0"`, comme dans le style d’un type), et `row: true` le place dans la rangée. `lib build` vérifie que les faits nommés par un calque sont ceux du type ou d’un type sur lequel il est construit.
- **Posé sur un autre élément.** `on: true` dit que ses éléments sont posés sur le bord d’un autre (`bpmn.boundary … on review`) : un élément sans `on` donne un avertissement, de même qu’un élément avec `on` d’un autre type construit sur la même base.
- **Taille.** `width` et `height`, donnés ensemble, sont la taille à laquelle ses éléments sont dessinés quand une vue n’en fixe pas (`size a 40, 40` l’emporte) : la sucette de la bibliothèque `uml` fait 24 × 24.
- **Sans nom.** `hideName: true` dessine ses éléments sans nom sauf si un nom est écrit : un nœud initial de `uml` s’écrit `begin = uml.initial`, et `begin = uml.initial "Start"` affiche Start.
- **Compartiments.** `compartments` liste les compartiments que dessinent ses éléments, dans l’ordre : chacun est un nom (`"slot"`) ou `{ "name", "title", "keepEmpty", "placement" }`. Une ligne s’écrit avec le nom du compartiment (`slot "id = 42"`), et un mot pour lequel le type n’a pas de compartiment est une erreur. `title` intitule le compartiment en italique (`"extension points"`), `keepEmpty: true` le dessine même sans lignes (les attributs d’une classe), et `placement: "corner"` le dessine dans un cadre en tirets dans le coin supérieur droit (les paramètres de modèle d’une classe ; un compartiment au plus). Un nom ne peut pas être celui d’une autre clause (`classifier`, `tag`, `on`, …), un fait d’extrémité (`composite`, …) ni une clé de style (`fill`, …). Voir [Compartiments](dsl.md#compartiments).
- **Fermé.** `closed: true` fait des enfants d’un élément sa définition : une vue de tout (`*`, et là un type ou une étiquette) les laisse de côté et dessine l’élément lui-même, et une `view … of` de l’élément les dessine. Une vue qui en nomme un le montre. Le processus prédéfini de la bibliothèque `flowchart` est fermé : l’organigramme principal dessine l’appel, et une vue de celui-ci le sous-programme.
- **Tables et lignes.** Un type sur la forme de base `table` dessine ses éléments, quand tous leurs enfants sont dessinés en `row`, comme une table : le nom dans un en-tête et chaque enfant dessous comme une ligne, que la mise en page ne place pas comme une boîte à part (une table avec un autre enfant est un conteneur ordinaire ; un port ne compte pas). Un type sur `row` est une telle ligne : son nom sur une ligne, ses classificateurs à droite et une colonne pour ses `marks`, ce que la ligne affiche pour un fait qu’elle énonce (`"marks": { "key": { "text": "PK" } }` affiche `PK` ; une marque sans `text`, `"alternate": {}`, affiche la valeur du fait, `AK1`). Les enfants d’une ligne sont des lignes de la même table, en retrait. Un trait vers une ligne quitte la table par le côté de cette ligne. Aucun des deux n’a de compartiments. L’entité et l’attribut de la bibliothèque `er` sont dessinés ainsi.
- **Ensembles de catégories et arcs exclusifs.** Un type sur la forme de base `category` est dessiné à partir des lignes qui sont `in` ses éléments, comme un cercle entre l’élément qu’elles partagent et leurs autres extrémités (voir [la référence du DSL](dsl.md#ensembles-de-catégories-et-arcs-exclusifs)). Son cercle prend ses marques dans les faits que déclare le type, écrits ou leurs valeurs par défaut : `o` quand `overlap` vaut `overlapping` (sinon `d`), et une tige double quand `complete` vaut `true` ; un type qui ne déclare ni l’un ni l’autre dessine `d` et une tige simple. Un type sur `arc` est dessiné en travers de ses lignes près de l’élément qu’elles partagent et ne prend pas de place dans la mise en page. `category` et `arc` de la bibliothèque `er` sont dessinés ainsi.
- **Rendu des faits.** `factStyles` donne les clés de style qu’un fait ajoute à l’aspect du type quand un élément l’énonce et qu’il n’est pas `false`, sous les blocs de style : `"factStyles": { "key": { "fontStyle": "4" } }` souligne le nom d’un attribut clé. Sous `relationships`, il en va de même pour les traits, et `endArrows` donne la pointe que chaque multiplicité dessine à son extrémité à la place de son texte (`"1..*": { "arrow": "ERoneToMany" }`, une patte d’oie).
- **Faits.** `facts` déclare ce qu’un élément du type peut énoncer (`"key": { "type": "bool", "default": false }`). Un document les écrit comme des clauses (`key true`, `alternate "AK1"`), voir [Faits](#faits) plus bas.
- **Ce qu’il possède.** `owns`, une liste de types de la bibliothèque, est tout ce qu’un élément du type peut contenir (un type construit sur l’un d’eux compte aussi) ; tout autre élément déclaré dedans est une erreur qui montre le `in` à écrire à la place. Le couloir de la bibliothèque `bpmn` a `"owns": ["lane"]` : un couloir possède ses couloirs enfants, et ses nœuds de flux restent dans le bassin et indiquent `in` le couloir. Un élément `in` un tel groupe reçoit un avertissement s’il n’est pas déclaré directement dans le propriétaire du groupe, s’il est dans deux groupes d’un même propriétaire, ou dans un groupe et le groupe qui le contient. Le langage ne vérifie `owns` que pour les bibliothèques intégrées.
- **Stéréotype.** Un élément de ce type ayant des enfants est représenté par un cadre portant le libellé `Name [stereotype]`.
- **Où les trouver.** Le serveur de langage propose les types `alias.` après `=` et signale (à l’emplacement du type) ceux que la bibliothèque ne contient pas ; `diadraw check` et `render` les signalent aussi. La palette web les présente sous _Kinds_ et en ajouter un déclare un élément de ce type.

Les types restent qualifiés dans le modèle (`team.topic`) et sont donc conservés lors de la génération du texte.

Une forme dont l’entrée du manifeste a un `kind` est aussi un type, dessiné avec cette forme : `db = c4.database "Orders"` est une base de données. Un type que la bibliothèque liste sous `renamed` est une erreur qui montre la nouvelle écriture. Le `kind` d’un type nomme le type sur lequel il est construit, intégré ou un autre de la bibliothèque (`"merge": { "kind": "process", "base": "merge" }`) : un bloc de style ou un sélecteur de ce type l’atteint, comme pour un type déclaré, et sans `base` ni `shape` propres il se dessine comme ce type : la `shape` la plus proche en remontant les types sur lesquels il est construit, et le contour le plus proche pour la mise en page et les exports. Comme un type déclaré, il reprend aussi les compartiments des types de la bibliothèque sur lesquels il est construit (avant les siens ; un compartiment qu’il répète garde la place de la base, et `lib build` le signale), et leurs `width` et `height` et `hideName` les plus proches quand il n’en donne pas. Un document peut aussi déclarer ses propres types, sur une base de bibliothèque ou intégrée ([dsl.md](dsl.md#vos-propres-types)).

### Faits

Un type, une forme qui dessine un type, un type de relation et `plainRelationship` peuvent déclarer des `facts` : des clauses que leurs éléments ou leurs lignes écrivent (`trigger message`, [dsl.md](dsl.md#faits-des-types)). Chaque fait est un nom avec les `values` qu’il accepte ou un `type`, plus `default` et `description`, facultatifs :

```json
{
  "name": "team-flows",
  "version": "1.0.0",
  "license": "MIT",
  "kinds": {
    "event": {
      "base": "ellipse",
      "facts": {
        "trigger": {
          "values": ["none", "message", "timer"],
          "default": "none",
          "description": "What starts it"
        },
        "interrupting": { "type": "bool", "default": true }
      }
    },
    "task": {
      "base": "rounded",
      "facts": { "loop": { "values": ["none", "standard"], "default": "none" } }
    },
    "end": { "base": "ellipse" },
    "exchange": {
      "base": "rect",
      "facts": { "party": { "type": "elements" }, "initiator": { "type": "element" } }
    }
  },
  "relationships": {
    "message": { "label": "Message", "facts": { "message": { "type": "element" } } }
  },
  "plainRelationship": {
    "facts": { "condition": { "type": "text" }, "default": { "type": "bool", "default": false } }
  }
}
```

- `type` vaut `bool` (`true` ou `false`), `text` (un texte entre guillemets), `element` ou `elements` (un élément par clause, la clause répétée). Les `values` sont des mots ; un fait a des `values` ou un `type`.
- `default` est l’une des `values`, `true` ou `false` pour un `bool`, une chaîne pour un `text` ; un fait d’élément n’en a pas.
- Le nom d’un fait est un identifiant, pas une clause du langage (`on`, `tag`, `shape`, `style`, `classifier`, `in`, `source`, `compartment`, …), ni un fait d’extrémité (`navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`), ni `attribute` ou `method` (réservés pour la compatibilité), ni une clé de style, d’élément ou de ligne (`fill`, `dashed`, `participant`, …), qui est un aspect. Un fait `elements` a un nom au singulier, puisqu’il s’écrit une fois par élément.
- Un type bâti sur un autre (le `kind` d’une forme, un type déclaré par un document) a les faits de chaque type de sa lignée, le plus proche d’abord.
- Un fait texte et une ligne de compartiment s’écrivent tous deux `name "text"` : aucun type n’a donc un fait et un compartiment du même nom, en comptant les types sur lesquels il est bâti. Ce qu’est une clause vient du type : son fait s’il en déclare un de ce nom, sinon son compartiment.
- `lib build` et `lib add` signalent un fait sans `values` ni `type`, un type inconnu, une valeur listée deux fois, une valeur par défaut que le fait n’accepte pas, le nom d’une clause et celui d’une clé de style, ainsi qu’un fait et un compartiment du même nom dans la lignée d’un type.

`lib build` lit les SVG, les assainit (ni scripts, ni gestionnaires d’événements, ni objets étrangers, ni références externes ; les identifiants reçoivent un préfixe propre à la forme pour éviter tout conflit entre icônes d’une même page), regroupe tout dans une archive (`format: "diadraw-library"`, `formatVersion: 1`) et vérifie que chaque fragment peut être analysé. Un `.ddlib` est cette archive compressée avec gzip.

## Licences

Chaque bibliothèque possède une licence, vérifiée par `lib build`, `lib add` et le générateur des bibliothèques intégrées :

| Statut       | Condition                                                                                                                                                                                                          | Effet                                                 |
| ------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | ----------------------------------------------------- |
| `allowed`    | tous les termes d’une des options figurent sur la liste autorisée (MIT, MIT-0, Apache-2.0, BSD-2/3-Clause, ISC, 0BSD, CC0-1.0, CC-BY-4.0, Unlicense), sans condition supplémentaire ; ou œuvre originale du projet | distribuable avec DiaDraw                             |
| `restricted` | licences autorisées assorties de `licenseNotes`                                                                                                                                                                    | avertissement ; utilisable localement, non distribuée |
| `disallowed` | toutes les options comportent une restriction commerciale, une interdiction de modification ou une licence copyleft (CC-BY-NC/ND, GPL, AGPL, LGPL, SSPL, BUSL)                                                     | échec de `lib build`                                  |
| `unknown`    | tout autre cas                                                                                                                                                                                                     | avertissement                                         |

Seules les bibliothèques `allowed` de `assets/builtin/` sont compilées dans le moteur. Une seule exception : il a été décidé de distribuer les collections de gabarits draw.io avec le statut `restricted` (voir ci-dessous et `docs/decisions.md`).

## Bibliothèques intégrées

Les sources se trouvent dans `assets/builtin/`. La commande `node tools/gen/builtin_libraries.mjs` (après `npm run build -w @diadraw/wasm`) les construit avec le noyau et écrit `src/library/src/builtin_libraries.inc`, que le noyau intègre à la compilation.

- **`c4`** : personne, système logiciel, conteneur, composant, base de données, file d’attente, navigateur web et application mobile, avec une variante externe pour chaque forme qui en possède une dans C4 ; une forme composite « service avec base de données » ; des fragments « contexte du système » et « web, API et base de données ». Correspondances : macros C4-PlantUML (`Person`, `System_Ext`, `ContainerDb`, `ComponentQueue`, etc.) et formes Structurizr (`WebBrowser`, `Cylinder`, `Pipe`, etc.). Dessins originaux.
- **`drawio-*`** : les 204 collections de gabarits draw.io, sous restrictions ; voir [Gabarits draw.io](#gabarits-drawio).
- **`plantuml-aws`, `plantuml-azure`, `plantuml-gcp`, `plantuml-kubernetes`, `plantuml-tupadr3`, `plantuml-office`, `plantuml-cloudinsight`, `plantuml-logos`, `plantuml-material`, `plantuml-elastic`, `plantuml-osa`, `plantuml-cloudogu`, `plantuml-ibm`, `plantuml-archimate`** : les jeux d’icônes de la bibliothèque standard PlantUML, sous forme de bibliothèques ouvertes. Grâce aux correspondances `plantuml-include` et `plantuml-local`, l’importateur PlantUML reconnaît `!include <awslib/…>`, les URL habituelles et les copies intégrées au projet. Une macro d’icône telle que `Lambda(fn, "Handler")` est importée comme `style fn { shape aws.Lambda }` avec `use "plantuml-aws@^1" as aws`. Les icônes elles-mêmes ne sont pas incluses (leurs licences varient) : ces formes sont représentées par des blocs d’icône.
- **`er`** : types entité-association, `entity`, `attribute`, `relationship`, `associative`, `category` et `arc`, et types de relation `relates`, `participates` et `subtype`, avec leurs faits. Dessinés en notation patte d’oie : une entité est une table de ses attributs avec les marques `PK`, `FK` et `AK` et ses clés soulignées, un trait `relates` est en tirets (plein s’il est `identifying`) et la multiplicité de chaque extrémité est une patte d’oie (`"1"`, `"0..1"`, `"1..*"`, `"0..*"`, ainsi que `"*"`, `"N"` et `"M"` ; les autres restent du texte). Un trait vers un attribut quitte sa table par cette ligne. Les types n’ont pas de compartiments : les attributs d’une entité sont des éléments à l’intérieur. Une catégorie est dessinée comme un ensemble de catégories et un arc comme un arc exclusif, à partir des lignes qui sont `in` eux.
- **`bpmn`** : BPMN 2.0, un type par élément : `task`, `usertask`, `servicetask`, `sendtask`, `receivetask`, `manualtask`, `businessruletask`, `scripttask`, `subprocess`, `transaction`, `adhocsubprocess`, `eventsubprocess`, `callactivity`, `start`, `catch`, `throw`, `boundary`, `end`, `exclusive`, `inclusive`, `parallel`, `complex`, `eventbased`, `dataobject`, `datainput`, `dataoutput`, `datastore`, `message`, `annotation`, `group`, `pool`, `lane`, `choreographytask`, `subchoreography`, `callchoreography`, `conversation`, `subconversation`, `callconversation`. Les événements, passerelles et données se construisent sur les types abstraits `event`, `gateway` et `data`, les tâches typées sur `task`. Ce que BPMN dessine comme marqueur est un fait : `trigger`, `interrupting`, `loop`, `compensation`, `calls`, `instantiate`, `parallel`, `collection`, `state`, `multiple`, `party` et `initiator` ; la notation en est composée, en dessins originaux. Types de relations `messageflow`, `association` (avec `towards`), `dataassociation` et `conversationlink`, et les faits `condition "…"` et `default true` d’un `->` simple. Fragments « boucle d’approbation » et « tâche avec délai maximal ». La correspondance `bpmn` indique le type de chaque élément BPMN ; l’import draw.io lit la palette BPMN de draw.io comme ces types (ses marqueurs comme les faits, ses couloirs comme des groupes `in`). Les noms d’avant la version 1.1 figurent sous `renamed`. Générée par `tools/gen/bpmn_library.mjs`.
- **`flowchart`** : les symboles d’organigramme d’Ecma-4, d’ISO 5807 et de la palette draw.io, en 27 types d’éléments (`use "flowchart@^1" as fc`, `read = fc.data "Read record"`). Les opérations `predefined`, `preparation`, `manual`, `auxiliary`, `merge`, `extract`, `collate`, `sort` et `delay` sont construites sur le `process` intégré ; les supports `document`, `documents`, `manualinput`, `card`, `carddeck`, `cardfile`, `papertape`, `tape`, `drum`, `disk`, `internal`, `stored`, `offline` et `display` sur le `data` de la bibliothèque ; s’y ajoutent `parallel`, `loop` et `comment`. `process`, `decision`, `start` et `end` restent intégrés. Ses types de lignes sont `transport` (double pointe), `link` (zigzag), `deferred` (pointillé), `jump` (flèche avec barre) et `annotates` (ligne de commentaire tiretée). Une `loop` est dessinée autour des étapes qu’elle répète, ses enfants, avec ses limites de début et de fin ; un processus `predefined` est `closed`, ses enfants sont sa définition : le diagramme principal le dessine fermé, une vue de lui le sous-programme.

## Gabarits draw.io

Toutes les collections de gabarits de draw.io sont distribuées comme bibliothèques intégrées nommées `drawio-<set>` (`drawio-aws4`, `drawio-azure`, `drawio-cisco19`, `drawio-flowchart`, etc.) : 204 collections et 9 088 formes provenant de draw.io 32.6.9. Utilisez-les comme toute autre bibliothèque :

```
use "drawio-aws4@^32" as aws4

style fn { shape aws4.lambda_function }

model {
  fn = component "Handler"
}
```

**Ces gabarits sont soumis à des restrictions.** draw.io est sous licence Apache-2.0, mais il est interdit, sans autorisation écrite, d’utiliser ses gabarits dans des produits Atlassian ou sur l’Atlassian Marketplace, de les distribuer pour un tel usage ou de les y incorporer. Les collections des fournisseurs (AWS, Azure, GCP, Cisco, IBM, etc.) sont soumises aux conditions de ces derniers concernant les marques. Voir `assets/NOTICE`. `diadraw lib list` et la palette web signalent ces restrictions pour chaque collection.

Les collections sont stockées au format gzip dans `assets/drawio/` et chargées à la demande : une collection n’est lue (hôtes natifs et hôtes WebAssembly disposant d’un système de fichiers fourni par `setFileSystem(fs, { drawio })`) ou récupérée et ajoutée avec `addLibrary` (application web) que lorsqu’un document l’utilise ou que la palette l’ouvre.

L’importateur draw.io dessine les gabarits au moyen de ces bibliothèques, avec les couleurs de remplissage et de contour de la cellule (y compris les tuiles d’icônes de ressources). La conversion suit mxStencil : chemins, rectangles, rectangles arrondis et ellipses, avec remplissage, contour, couleurs, tirets, transparence et sauvegarde/restauration de l’état. Les textes, images et gabarits imbriqués ne sont pas dessinés ; les formes dessinées par du code dans draw.io ne sont pas des gabarits.

Pour régénérer les collections depuis la version fixée (`DRAWIO` dans le script) :

```bash
npm run build -w @diadraw/wasm
node tools/gen/drawio_stencils.mjs                   # downloads the pinned files
node tools/gen/drawio_stencils.mjs --from ../drawio  # or a local checkout
```

`diadraw lib build --drawio <stencils.min.js|set.xml> -o <dir>` permet toujours de convertir d’autres versions ou des collections individuelles en bibliothèques distinctes.

## Où les bibliothèques interviennent

- **Ligne de commande** : `render` et `check` résolvent les bibliothèques du document ; `render` dessine leurs formes.
- **Serveur de langage** : il propose les noms de bibliothèques dans `use "…"`, les formes après `shape` (toutes s’il y en a au plus 400, sinon les alias d’abord) et après les préfixes `alias.`, et les types de bibliothèque après `=`. Dans `model { … }`, il propose les fragments comme extraits à insérer, avec des champs à compléter pour leurs paramètres. Il signale les bibliothèques manquantes et les formes ou types inconnus.
- **Éditeur web** : le bouton **Shapes** ouvre une palette des formes simples et composites, types et fragments des bibliothèques intégrées, avec recherche par nom et mot-clé. Cliquer sur une forme ajoute un élément avec cette forme (et le `use` de la bibliothèque si le document ne l’a pas) en une seule opération annulable ; cliquer sur un fragment insère son texte à la fin du modèle.
- **Thèmes** : `theme alias.name` choisit un thème de bibliothèque ; `RenderOptions.themes` (`LibrarySet::theme_resolver()`) le résout. La ligne de commande et le serveur de langage signalent un thème absent de la bibliothèque.
- **Moteur de rendu** : `RenderOptions.shapes` résout les références aux dessins, qui apparaissent avec leur libellé en dessous ; `RenderOptions.kinds` résout les types de bibliothèque en forme et couleurs. `create_measure(theme, shapes, kinds)` les dimensionne en conséquence. `LibrarySet::renderer()` fournit les deux résolveurs.

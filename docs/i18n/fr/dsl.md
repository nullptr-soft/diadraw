# Le DSL de DiaDraw

Une même grammaire sert à tous les types de diagrammes : un bloc `model`, à la manière de Structurizr, définit les éléments une seule fois, puis des blocs `view` les sélectionnent, les agencent et leur imposent des contraintes. Les fichiers portent l’extension `.draw` et font foi : les différences sont donc faciles à lire et à examiner dans Git.

La grammaire est spécifiée dans [`diadraw.grammar`](diadraw.grammar), en notation Lezer. Elle sert de référence ; rien ne la compile. L’analyseur du noyau (`src/dsl/src/syntax.cpp`) est un analyseur descendant récursif, écrit à la main et tolérant aux erreurs. Il construit l’arbre décrit par cette grammaire, avec les mêmes noms de nœuds. `parse(source)` (`src/dsl/src/lower.cpp`) traduit l’arbre syntaxique en opérations sur le modèle et renvoie le modèle, des diagnostics avec ligne et colonne et une table de correspondance avec le texte source. `print(model)` produit le texte canonique ; pour tout fichier du corpus, le passage par `print` puis `parse` restitue le modèle inchangé.

Ce document est la référence du langage. Pour savoir à quoi servent les fonctionnalités et quand les utiliser, consultez le [guide d’utilisation](guide/README.md). Les principes selon lesquels le langage est conçu sont dans [dsl-principles.md](dsl-principles.md) (en anglais).

## Exemple

```
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db  = database "Orders DB" classifier "Postgres"
  }
  customer -> shop.web "places order"
  shop.web -> shop.db "writes"
}

view checkout of shop {
  include *
  layout layered direction right
  pin shop.db below shop.web    // written by a canvas drag
}
```

`->` trace un trait simple et `<->` un trait avec des pointes aux deux extrémités. Une relation peut aussi dire de quel type elle est, et le type apporte son dessin : `->>` est un flux **asynchrone** (raccourci de `-[async]->`, tracé en tirets), et `book -[uml:inherits]-> item` un héritage, tracé avec le triangle creux de la bibliothèque uml (voir [Types de relations](#types-de-relations)). Dans le modèle, `-->` est une erreur qui indique `->>` et `->` ; dans un scénario, `-->` est une réponse (voir [Scénarios](#scénarios)).

Les mots qu’emploie cette référence :

- Un **élément** est une chose du modèle (`web = container …`) ; le canevas le dessine comme un **bloc**.
- Une **relation** relie deux éléments (`web -> db`) ; le canevas la dessine comme une **ligne**.
- Le **nom** d’un élément est l’identifiant avant `=` (`web`) ; son **libellé** est le texte entre guillemets après le type (`"Web app"`), que montre le canevas. Sans libellé, le nom est affiché, ou, pour un type de bibliothèque qui dessine son propre libellé ([`kindLabel`](libraries.md#types-déléments)), le libellé du type. Son **identifiant** est le chemin de noms à points (`shop.web`), affiché comme Id dans l’inspecteur. Le modèle et le JSON gardent le libellé dans le champ `name`.
- Le **libellé** d’une relation est son texte entre guillemets (`"writes"`) ; son **nom** est l’identifiant facultatif avant `=` (`writes = web -> db`), qui devient son identifiant.
- Un **classificateur** (`classifier "…"`, autant de fois que nécessaire) est une courte ligne à côté du libellé d’un élément : ce qu’il est (`entity`) ou ce avec quoi il est construit (`Postgres`). Ce n’est pas le classificateur d’UML, qui désigne le type d’élément lui-même (une classe, une interface) ; c’est ici la ligne qu’UML appelle stéréotype et C4 technologie. Le dessin du type la montre : une classe ou un objet place `«entity, Java»` au-dessus de son nom, tout autre type `[React, TypeScript]` en dessous, un cadre `Shop [Kubernetes]` à côté, et une relation `[HTTPS]` sous son libellé, ou à sa place quand elle n’en a pas. Les types C4 (`person`, `system`, `container`, `component`, `database`, `queue` et ceux de la [bibliothèque c4](libraries.md#bibliothèques-intégrées)) écrivent d’abord leur type, comme le fait C4 : `[Container: React, TypeScript]`, `Shop [Software System: Kubernetes]`, et `[Software System]` sans classificateur. Un type de bibliothèque peut écrire son libellé en premier de la même façon (`kindLabel`) : `gcp:cloudsql "Orders" classifier "PostgreSQL 15"` affiche `[Cloud SQL: PostgreSQL 15]`. Tout type UML le met entre guillemets, après le mot-clé propre au type s’il en a un : `uml:device "Phone" classifier "iOS"` affiche `«device, iOS»` au-dessus de son nom, et `a -[uml:merges]-> b classifier "deep"` est une flèche en tirets marquée `«merge, deep»`. Un mot-clé auquel UML donne un type propre s’écrit avec ce type, pas comme classificateur : `uml:enumeration`, pas `uml:class … classifier "enumeration"`, et `-[uml:includes]->`, pas `-[uml:depends]-> … classifier "include"`. Un classificateur qui est le mot-clé d’un type UML quelconque, quelle que soit la casse, donne un avertissement qui indique le type à écrire (`uml:node … classifier "device"` est un `uml:device`), et un classificateur qui répète le mot-clé de son propre type (`uml:device … classifier "device"`) un avertissement indiquant que le type le dessine déjà. Un type déclaré sur un type UML est vérifié comme celui-ci.

## Diagrammes à main levée

Les diagrammes dessinés à la main (ou importés de draw.io) conservent leur géométrie dans le texte, et l’apparence de chaque objet est un bloc `style` qui le nomme :

```
style a { fill "#dae8fc" stroke "#6c8ebf" rounded true }
style b { shape rhombus }
style check { endArrow open dashed true edgeStyle orthogonalEdgeStyle }

model {
  a = process "Billing" prop "owner" "Ann"
  b = decision "Paid?"
  check = a -> b "check"
}

view page1 {
  include *
  layout fixed
  pin a at 40, 40 size 120, 60
  pin b at 240, 30 size 100, 80
  route check via 200, 70 200, 70 from 1, 0.5 to 0, 0.5
}
```

- L’apparence se place dans un bloc de style, jamais sur la déclaration : `shape …` ou `style "…"` sur un élément ou une ligne est une erreur qui montre le bloc à écrire, tiré des parties `key=value` ou `key: value` de la chaîne (le `fillColor` de draw.io devient `fill`, et les clés que DiaDraw ne dessine pas sont omises). Un bloc nomme un élément par son identifiant (`style shop.db { shape cylinder }`) et une ligne par son nom ; une ligne doit donc être nommée (`check = a -> b`) avant d’avoir une apparence propre. Renommer ou supprimer l’objet emporte son bloc. Seule exception : un diagramme importé de draw.io, dont les objets portent `prop "drawio.id" "…"`, et l’import écrit chaque apparence une fois, comme bloc d’un tag nommé par sa couleur et sa forme (`style tag "blue ellipse" { … }`), et donne ce tag aux objets ; pour un objet importé, ces blocs, ses blocs de type et d’étiquette et les blocs qui le nomment sont son propre style draw.io. Seul ce qui n’appartient qu’à l’objet reste dans `style "…"` sur la déclaration. Un bloc d’étiquette qu’aucun objet ne porte donne un avertissement. Les fichiers importés auparavant gardent leurs chaînes locales ; un nouvel import écrit les blocs. Un import écrit ses blocs de style en dernier, après le modèle et ses vues, pour que le diagramme vienne en premier. Formater le document les laisse là ; une réécriture du fichier entier dans l’ordre canonique (`diadraw format`, ou une modification sur le canevas qui reformate le fichier) les remet en tête. Importer sans les propriétés draw.io (`--drawio-properties drop`, ou Import Without draw.io Properties dans les applications) omet `drawio.style` et les autres propriétés `drawio.*` et ne garde que `drawio.id` : l’objet a toujours l’aspect qu’il avait dans draw.io, mais l’export écrit un style tiré de son apparence.
- Les clés d’un bloc définissent l’apparence (`key value` dans un bloc, `k=v;k=v` dans le `style "…"` d’un objet importé). Clés des éléments : `fill`, `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded`, `double` (double contour), `opacity` (0–100), `fontColor`, `fontSize`, `fontStyle` (gras 1, italique 2, souligné 4), `align`, `verticalAlign`, `labelPosition`, `verticalLabelPosition`. Clés des relations : `stroke`, `strokeWidth`, `dashed`, `dashPattern` (avec `dashed=1` : `1 3` pour des pointillés, `8 3 1 3` pour un trait mixte, etc.), `double` (deux lignes), `curved`, `rounded` (angles arrondis), `edgeStyle`, `startArrow`, `endArrow`, `startFill`, `endFill`. Les extrémités reprennent les noms de draw.io : `classic`, `block`, `open`, `async`, `openAsync`, `doubleBlock`, `diamond`, `oval`, `box`, `circlePlus`, `halfCircle`, `baseDash`, `dash`, `cross`, `none`, et les extrémités en patte d’oie `ERone`, `ERmandOne`, `ERzeroToOne`, `ERmany`, `ERoneToMany`, `ERzeroToMany`. Avec `startFill=0`/`endFill=0`, la forme est creuse. Un import draw.io doté d’un style propre est dessiné à la manière de draw.io (fond blanc et contour noir par défaut) ; un tel conteneur est représenté par sa propre forme et non par un cadre en tirets. `true` et `false` sont lus comme `1` et `0`, comme dans un bloc de style (`dashed=true`). Les clés inconnues sont conservées, si bien que les styles de draw.io passent tels quels. Une clé qui diffère d’une clé connue d’une ou deux lettres (`fontcolor`, `colour`) donne un avertissement, de même qu’un mot là où une clé attend un nombre (`fontStyle=bold`, `dashed=yes`).
- `prop "key" "value"` enregistre une propriété quelconque (instruction répétable). Les lignes des compartiments et les extrémités d’une ligne sont des clauses à part (voir [Compartiments, extrémités et `on`](#compartiments-extrémités-et-on)).
- `shape` accepte une forme de base : `rect rounded ellipse circle rhombus triangle hexagon octagon cylinder
parallelogram trapezoid document cloud actor person note card step arrow process stadium cube
swimlane folder queue interface text image invisible bar frame module lifeline port delay display
stored internal tape drum documents papertape manualinput manual merge extract collate sort
offline parallel bracket cardfile looplimit table row category arc`. `bar` est une barre pleine, une bifurcation ou une jonction dans les diagrammes d’activité. `category` (le cercle d’un ensemble de catégories) et `arc` (l’arc exclusif de Barker) sont dessinés à partir des lignes qui sont `in` eux (voir [Ensembles de catégories et arcs exclusifs](#ensembles-de-catégories-et-arcs-exclusifs)). `table` dessine son nom dans un en-tête et ses enfants en lignes dessous, et `row` est une telle ligne (une entité ER et ses attributs). De `delay` à `cardfile`, ce sont les contours d’organigramme que dessinent les sortes de la bibliothèque flowchart, chacun nommé comme la sorte qui le dessine (`tape` est la bobine de `fc:tape`, `papertape` la bande de `fc:papertape`), sauf `bracket`, le crochet que `fc:comment` dessine à côté de son texte. `merge` est le triangle de `fc:merge` ; le nœud de fusion UML (`uml:merge`) est un losange, `rhombus`. `looplimit` est la limite de boucle d’un organigramme, une boîte aux coins supérieurs coupés ; avec des enfants, elle est dessinée autour d’eux comme une boucle, la limite de début au-dessus et la limite de fin, aux coins inférieurs coupés, en dessous, avec une ligne de flux de la limite de début vers chaque enfant qu’aucune ligne de la boucle n’atteint, et de chaque enfant qu’aucune ligne de la boucle ne quitte vers la limite de fin. Les lignes vers la boucle arrivent à sa limite de début, celles qui en sortent partent de sa limite de fin. Une ligne entre une `fc:loop` et une étape à l’intérieur est un avertissement, ce flux étant déjà dessiné.
- `layout fixed` respecte exactement chaque `pin … at X, Y size W, H` (les nœuds non épinglés s’alignent en dessous ; le nom d’un conteneur s’écarte d’un enfant épinglé par-dessus, le long de son en-tête ou sous ses enfants). `route a -> b via X, Y … from EX, EY to NX, NY` fixe les points de passage d’une arête ainsi que ses points de sortie et d’entrée (coordonnées relatives au bloc, de 0 à 1). Une ligne à angles droits dont le `from` ou le `to` est sur un côté d’un bloc non pivoté rejoint ce côté à angle droit : si son dernier coude la faisait arriver le long du côté, elle tourne d’abord à 20 pixels du côté. Une ligne draw.io importée (`prop "drawio.id"`) sans `via`, dont le `to` est sur le côté qui fait face à sa source, se coude plutôt à mi-chemin entre les deux blocs, comme le fait draw.io. La ligne se désigne comme les autres indications désignent les éléments : par ses extrémités, résolues dans la portée de la vue (`route a -> b #2` est la deuxième ligne de `a` vers `b`, dans l’ordre de déclaration, une ligne `<->` comptant dans les deux sens) ou par le nom de la relation (`route pay`) ; `print` et les modifications faites sur le canevas écrivent le nom quand la ligne en a un, sinon ses extrémités. L’identifiant entre guillemets (`route "a->b#2"`) était l’ancienne écriture : c’est une erreur qui indique la route à écrire. Sans `from`/`to`, l’arête sort en direction du premier point de passage. Sur le canevas d’une vue fixe, déplacer ou redimensionner un nœud réécrit son `pin … at … size` et déplacer ses points de passage réécrit sa `route` (voir [Dessiner à la main dans les vues fixes](guide/fixed-views.md)).

## Styles et thèmes

`theme` choisit les couleurs du document. Les blocs `style` donnent une apparence commune aux éléments d’un même type, aux objets portant une même étiquette ou à l’ensemble des relations :

```
theme dark

style container {
  fill "#438dd5"
  stroke "#3c7fc0"
}
style tag "external" { fill "#999999" dashed true }
style relationship async { endArrow open }   // every asynchronous flow

model { … }

view checkout of shop {
  include *
  theme default        // this view only
}
```

- Thèmes : `default`, `dark` (fond sombre) et `mono` (noir sur blanc, remplissages gris, pour l’impression), les thèmes clairs `ocean`, `forest`, `sunset`, `lavender`, `sand`, `graphite`, `pastel`, `vivid`, `contrast` (noir sur blanc avec un texte plus grand, pour l’accessibilité) et les thèmes sombres `blueprint`, `midnight`, `aurora`, `ember` et `terminal`. Le `theme` d’une vue prime sur celui du document ; un nom inconnu produit un avertissement et utilise `default` pour le rendu. Sans instruction `theme`, toutes les vues utilisent `default`, exactement comme auparavant.
- Sélecteurs : `*` (tous les éléments), un type (`container`), l’identifiant d’un élément (`shop.db`), `tag "…"`, un type ou un élément et une étiquette (`container tag "legacy"`), `relationship`, un type de relation après lui (`relationship async`, `relationship uml:inherits`), et `relationship` ou un type de relation avec une étiquette (`relationship async tag "legacy"`). Dans un sélecteur, `relationship` et `tag` sont des mots-clés ; aucun type, élément, ligne, scénario ni alias de bibliothèque ne peut donc porter l’un de ces deux noms, et `include` et `exclude` lisent `tag` de la même façon. Un mot veut dire une seule chose, car le nom d’un type n’est pas un identifiant (voir [Sémantique](#sémantique)) : le nom d’un type choisit ce type et tous les types construits sur lui (`style container` atteint `kind store = container`, `style bpmn:task` les tâches utilisateur), et tout autre nom choisit l’élément, la ligne ou le scénario qui le porte. Renommer l’élément renomme le sélecteur. Un renommage que l’annulation ne pourrait pas défaire est refusé : vers le nom d’un bloc qu’aucun élément n’utilise comme type, ou vers un type utilisé alors qu’un bloc nomme l’élément. Les `include` et `exclude` d’une vue acceptent les mêmes sélecteurs d’éléments (voir [Vues et sélecteurs](#vues-et-sélecteurs)). Un type qui n’est ni intégré, ni fourni par une bibliothèque utilisée, ni porté par aucun élément donne un avertissement, car le bloc ne s’applique à rien.
- Chaque ligne d’un bloc a la forme `key value`. Les clés sont celles du style local `style "…"` (voir ci-dessus ; les clés inconnues sont conservées). La valeur est une chaîne, un nombre, un mot ou un nom à points ; `true` et `false` sont enregistrés sous la forme `1` et `0`, comme dans draw.io.
- `shape` dans un bloc d’élément donne la forme que donne une clause `shape` : une forme de base ou `alias:shape` (`style container { shape cylinder }`). La `shape` propre à l’élément l’emporte, et elle l’emporte sur celle de son type. Elle est ignorée, avec un avertissement, dans un bloc `relationship`.
- Par priorité croissante : le thème, l’apparence d’un type déclaré, les blocs `*`, les blocs de type, les blocs d’étiquette, les blocs combinant type et étiquette, les blocs qui nomment l’élément, puis ceux qui ont aussi une étiquette (à priorité égale, le dernier l’emporte), puis le `style "…"` propre d’un import draw.io. Pour un objet importé de draw.io, les rangs à partir des blocs d’étiquette forment son propre style draw.io. La `notation` d’une vue change l’apparence d’un type de bibliothèque dans cette vue, au rang de l’apparence d’un type : au-dessus du thème, sous tous les blocs de style. Une `c4:instance` dessinée comme un autre élément reçoit le style de cet élément, puis celui de ses propres blocs à partir du rang du type (un type déclaré sur elle d’abord, donc au-dessus des blocs `*`). Pour une relation : le thème, les blocs `relationship`, le dessin de son type, dans la notation de la vue si elle en a une (un bloc pour tous les traits laisse donc intact le triangle d’un héritage), les blocs de type, d’étiquette, de type et d’étiquette, les blocs qui nomment le trait, puis le `style "…"` propre d’un import draw.io.
- Un bloc `style` ne modifie que ce qu’il définit : l’élément conserve les autres couleurs du thème et son libellé en gras. Pour les valeurs omises, le style propre d’un objet importé (ses blocs d’étiquette, ses blocs de type et d’étiquette, les blocs qui le nomment et son `style "…"`) utilise toujours l’apparence de draw.io (fond blanc, contour noir). Pour un type doté d’enfants, les blocs modifient le cadre (`fill`, `stroke`, `strokeWidth`, `dashed`, `rounded`, `fontColor`) ; les coins d’un cadre sont arrondis sauf si `rounded` vaut `false`, ou si le type dessine une icône dans le coin et que `rounded` n’est pas défini.
- `style` et `theme` sont des instructions de premier niveau ; `theme` peut aussi figurer dans une vue. Dans `model { … }`, ces mots restent des noms ordinaires et `style "…"` sur un objet importé de draw.io est son propre style.
- `print` écrit d’abord les déclarations de thèmes, puis le thème choisi, puis les blocs dans l’ordre, avec une paire `key value` par ligne.

### Vos propres thèmes

Le document déclare un thème en lui donnant un corps, puis le sélectionne comme un thème intégré :

```
theme brand extends dark {
  background "#101418"
  fontFamily "IBM Plex Sans, sans-serif"
  style * { fill "#1e293b" }
  style person { fill "#08427b" stroke "#052e56" fontColor "#ffffff" }
  style tag "external" { fill "#444444" }
  style relationship { stroke "#9aa5b1" fontColor "#cbd5e1" }
}

theme brand
```

- `extends` désigne un thème intégré, un autre thème déclaré ou un thème de bibliothèque ; sans cette clause, le thème part de `default`. Chaque thème ne change que ce qu’il définit.
- Clés de thème : `background`, `fontFamily`, `fontSize`, `smallFontSize`, `boundary` et `boundaryText` (cadres des conteneurs et des groupes), `surface` (activations, pointes de flèches creuses), `dividerFill`, `labelText` (libellés hors d’une forme). `fontSize` est la taille là où aucune règle n’en fixe ; le `fontSize` d’une règle l’emporte pour ce qu’elle atteint.
- Tout le reste s’écrit en règles `style`, comme celles du document : `style *` pour tout élément, `style person` pour un type (celui d’une bibliothèque aussi, `style uml:class`), `style tag "external"`, `style relationship` pour tout trait et `style relationship uml:inherits` pour un type de relation, chacune suivie au besoin d’une étiquette. `style note` colore aussi les décorations des notes. Un thème sert n’importe quel document : ses règles nomment donc des types et des étiquettes, jamais un élément ni un trait (une erreur), et ne fixent aucune `shape` (une erreur : un thème colore ce que le document dessine). Un type qu’aucun élément, déclaration, bibliothèque ni type intégré ne connaît donne un avertissement, comme dans le document. Les règles d’un thème sont indentées : un `style` en début de ligne termine un thème dont il manque la `}`, comme pour le document.
- Le thème est la couche la plus basse de l’apparence : sous l’apparence d’un type (celle d’un type déclaré ou les couleurs d’un type de bibliothèque) et sous les blocs `style` du document. Dans le thème, les règles s’appliquent dans le même ordre que celles du document (`*`, type, étiquette, type et étiquette ; le type le plus proche d’abord), et les règles d’un thème viennent après celles du thème qu’il étend : à spécificité égale, les siennes l’emportent. Les `fill`, `stroke` et `fontColor` d’un thème sont les couleurs de l’élément, que tout bloc `style` ou l’apparence d’un type remplace ; un libellé dessiné hors de sa forme, sur le canevas (celui d’un bonhomme bâton, d’un acteur ou sous une icône), est en `labelText` sauf si le document fixe `fontColor`.
- `node kind { … }`, `edge` et `edgeText` étaient l’écriture d’avant les règles ; ce sont des erreurs qui indiquent la règle à écrire : `node default` devient `style *`, `node external` `style tag "external"`, `edge` `style relationship { stroke … }` et `edgeText` son `fontColor`.
- Les bibliothèques fournissent aussi des thèmes (voir [Bibliothèques](libraries.md#le-manifeste)) : avec `use "acme-brand@^1" as acme`, `theme acme:corporate` en sélectionne un et `theme mine extends acme:corporate { … }` en dérive un autre.
- Les clés inconnues, les cibles `extends` inconnues, les noms répétés ou réservés aux thèmes intégrés et les cycles de `extends` sont signalés. Si un thème ne peut être résolu, le rendu utilise `default`.

### Vos propres types

Un document déclare un type avec une base, une forme et une apparence, puis déclare des éléments de ce type comme pour n’importe quel type :

```
kind phase = process {
  shape ellipse
  fill "#fef3c7"
  strokeWidth 2
}

model {
  draft = phase "Draft"
  review = phase "In review"
}
```

- `= base` désigne le type dont il est une sorte : un type intégré, celui d’une bibliothèque (`acme:service`) ou un autre type déclaré. Ses éléments sont dessinés comme ceux de la base, dans les couleurs du thème de la base, tant que la déclaration ne dit pas autre chose. Sans base, un type est dessiné comme une boîte aux couleurs par défaut.
- `shape` est la forme de ses éléments quand ils ne fixent pas leur propre `shape` : une forme de base ou le `alias:shape` d’une bibliothèque.
- `compartment name` déclare un compartiment que ses éléments dessinent, dans l’ordre écrit, après ceux de sa base (voir [compartiments](#compartiments)). Ses éléments y ajoutent des lignes par son nom : `compartment risk` permet d’écrire `req = requirement "Login" risk "high"`. Un élément qui a des lignes de compartiment indique ses classificateurs au-dessus de son nom, comme une classe ; sur un type de bibliothèque qui dessine son libellé sous le nom ([`kindLabel`](libraries.md#types-déléments)), il ne dessine donc plus ce libellé. Un type dessiné en `table` ou en `row` ne prend aucune ligne de compartiment (ses lignes sont des éléments à l’intérieur) : un compartiment sur lui est un avertissement, et une ligne dedans une erreur.
- Les autres clés sont celles d’un bloc de style. Elles sont dessinées par-dessus le thème (y compris un `style phase { … }` du thème), et les blocs de style du document par-dessus elles. Les clés d’un type l’emportent sur celles de sa base.
- Un type est construit sur sa base : un bloc de style ou un sélecteur pour un type choisit donc aussi les types construits sur lui. `style process { … }` et `include process` atteignent les phases. De deux blocs pour des types d’une même chaîne, celui du type le plus proche l’emporte : `style phase` sur `style process`.
- `print` écrit les déclarations après les thèmes et avant les blocs de style. Les noms intégrés, les noms en double, les bases qui ne sont pas des types et les types qui sont une sorte d’eux-mêmes sont signalés.

### Types de relations

Le type d’une relation dit ce que signifie le trait et le trace avec le dessin de ce type. Il s’écrit dans la flèche :

```
use "uml@^1" as uml

kind weak = relationship { dashed true dashPattern "2 3" }
kind ping = async { stroke "#7c3aed" }

model {
  book -[uml:inherits]-> item
  library -[uml:composes]-> item "catalogue"
  orders ->> billing "order placed"      // -[async]->
  cache -[weak]-> store
  a <-[ping]-> b                         // both ends
}

style relationship uml:inherits { stroke "#999999" }
```

- `->>` est le type intégré `async`, tracé en tirets. `-[type]->` nomme n’importe quel type : `async`, un type déclaré ou `alias:type` d’une bibliothèque ; `<-[type]->` a des pointes aux deux extrémités, sauf pour un type dont la direction est un fait : une association vers les deux extrémités s’écrit `-[bpmn:association]-> … towards both`, et `<-[bpmn:association]->` donne un avertissement.
- La bibliothèque uml a `associates`, `connects`, `inherits`, `realizes`, `substitutes`, `binds`, `composes`, `aggregates`, `depends`, `requires`, `provides`, `imports`, `merges`, `applies`, `deploys`, `manifests`, `flows`, `extension`, `extends`, `includes`, `annotates`, `transition`, `controlflow`, `objectflow` et `interrupts` ; la bibliothèque bpmn a `messageflow`, `association`, `dataassociation` et `conversationlink` ; la bibliothèque flowchart a `transport`, `link`, `deferred`, `jump` et `annotates`. Les bibliothèques déclarent les leurs sous `relationships` dans leur manifeste (voir [bibliothèques](libraries.md#le-manifeste)).
- Les dépendances à mot-clé de la bibliothèque uml écrivent leur mot-clé sur la ligne : `-[uml:imports]->` dessine «import», comme `-[uml:includes]->` dessine «include» et `-[uml:deploys]->` «deploy». Un `classifier` sur la ligne suit le mot-clé (`-[uml:merges]-> classifier "deep"` dessine «merge, deep») ; un autre mot-clé s’écrit comme un `uml:depends` avec ce classificateur, si bien qu’un import privé est `-[uml:depends]-> classifier "access"`. Un arc d’interruption (`uml:interrupts`) porte un éclair en son milieu.
- `kind nom = relationship { … }` déclare un type de relation propre ; `kind nom = async`, `= uml:depends` ou `= weak` s’appuie sur un autre. Les clés sont celles d’un bloc de style `relationship`, tracées par-dessus le dessin de la base. Un type de relation n’a pas de `shape`.
- Un bloc de style pour un type de relation commence par `relationship` (`style relationship uml:inherits { … }`), et le bloc d’un type atteint les types construits sur lui : `style relationship async` restyle aussi `ping`, sous le bloc propre de `ping`. Le simple `style async` est une erreur qui montre cette écriture, et un type de relation d’une bibliothèque que celle-ci n’a pas est un avertissement qui nomme le plus proche. Le nom d’une ligne reste un sélecteur simple (`style calls { … }`).
- Un type inconnu donne un avertissement, de même qu’un type d’élément dans une flèche ou un type de relation sur un élément. Un type de bibliothèque que sa bibliothèque n’a pas donne un avertissement une fois la bibliothèque résolue.
- Les étiquettes restent des libellés libres : elles ne tiennent plus lieu de sens pour un trait.
- `print` écrit `->>` pour `async`, `-[type]->` pour les autres types et `->` sans type.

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

## Règles lexicales

- Les espaces ne sont pas significatifs ; les instructions ne nécessitent pas de séparateur.
- Commentaires : `// to end of line` et `/* block */`. Les deux sont conservés dans l’arbre syntaxique.
- Identifiants : `[A-Za-z_][A-Za-z0-9_]*`. Les références aux éléments imbriqués utilisent des points : `shop.web`.
- Chaînes : entre guillemets doubles, sur une seule ligne, avec `\` comme caractère d’échappement (`\n` est un saut de ligne). Une **chaîne bloc** s’étend sur plusieurs lignes : elle s’ouvre par `"""` et se termine au `"""` suivant, avec les mêmes échappements. La fin de la ligne après le `"""` ouvrant et la ligne du `"""` fermant sont ignorées si elles sont vides, ainsi que l’indentation commune aux autres lignes, ce qui permet d’indenter le texte avec l’instruction qui l’entoure. Les lignes vides à l’intérieur sont conservées :

  ```
  db = container "Orders DB" description """
    Orders and their lines.

    Archived after two years.
  """
  ```

  Les chaînes blocs s’utilisent partout où une chaîne est permise. `format` écrit une `description` sur plusieurs lignes en chaîne bloc, et toute autre chaîne avec `\n`.

- Nombres : `-?digits(.digits)?`. `#` suivi d’un nombre (`#2`) choisit l’une de plusieurs lignes dans une `route` ou un `connector`.
- Les mots-clés sont contextuels : `use as model view of group classifier shape tag
description style prop include exclude layout direction spacing right left down up pin below
above at size rotate route via from to align horizontally vertically order scenario activate
deactivate note over divider delay ref autonumber alt opt loop par critical break else theme notation relationship extends node
kind text box around compartment multiplicity on source target navigable not composite shared owned
qualifier in new lost found destroy coregion continuation invariant time duration before seq
strict neg assert ignore consider connector` sont des mots-clés là où la grammaire en attend un et des noms ordinaires ailleurs (`layout = container "Layout"` est valable). Une liste de noms (après `include`, `exclude`, `align`, `order` ou `around`) s’arrête à la fin de sa ligne : la ligne suivante commence donc toujours une instruction à part. Si les deux lectures sont possibles sur la ligne, par exemple lorsqu’une liste de sélecteurs est suivie de `layout …`, c’est le mot-clé qui l’emporte, sauf pour le premier nom après `include` ou `exclude`, qui est toujours un nom : `include layout web` désigne les éléments `layout` et `web`.

## Grammaire informelle

```
Document     := (Use | ThemeDef | Theme | KindDef | StyleBlock | ModelBlock | ViewBlock)*

Use          := "use" String ("as" Name)?          // see docs/libraries.md

Theme        := "theme" QName
ThemeDef     := "theme" Name ("extends" QName)? "{" (Name Value | "node" Name "{" (Name Value)* "}")* "}"
KindDef      := "kind" Name ("=" Kind)? "{" ("shape" QName | "compartment" Name | Name Value)* "}"
StyleBlock   := "style" StyleSelector Look
Look         := "{" (Name (String | Number | Ident | QName))* "}"
StyleSelector:= ("*" | "relationship" | Kind | QName) ("tag" String)? | "tag" String   // QName: an element

ModelBlock   := "model" ModelBody
ModelBody    := "{" ModelItem* "}"
ModelItem    := ElementDecl | Relationship | Scenario | Group

ElementDecl  := Name "=" Kind Label? Property* ModelBody?
Kind         := Ident | Alias ":" Ident               // built in, declared, or a library's kind
Relationship := (Name "=")? QName Arrow QName Label? Property*
Arrow        := "->" | "<->" (both ends) | "->>" (async) | "-[" Kind "]->" | "<-[" Kind "]->"
Scenario     := Name "=" "scenario" Label? SeqBody?
Group        := "group" Label ModelBody
Property     := "classifier" String               // repeats, as tag does
              | "shape" QName                      // a base shape, or alias:shape from a library
              | "tag" String
              | "description" String
              | "style" String                     // "key=value;key=value"
              | "prop" String String               // repeatable
              | Name String                        // une ligne du compartiment Name, que le type
                                                   // déclare (attribute, method, slot …) ; se répète
              | "on" QName                         // the element this one is attached to
              | "in" QName+                        // les groupes auxquels il appartient ;
                                                   // après les faits, car il prend les noms qui le suivent
              | End                                // on a line: what it says about one end
              | Name (String | QName)              // un fait que déclare son type de bibliothèque.
                                                   // Name String est le fait du type de ce
                                                   // nom, sinon la ligne de son compartiment,
                                                   // sinon un fait
End          := ("source" | "target") String? EndFact*   // all on the keyword's line
EndFact      := "multiplicity" String | "navigable" | "not" "navigable" | "composite" | "shared"
              | "owned" | "qualifier" String          // qualifier repeats

ViewBlock    := "view" Name ("of" QName)? "{" ViewItem* "}"   // QName: an element or a scenario
ViewItem     := "include" Selector+
              | "exclude" Selector+
              | "layout" Algorithm ("direction" Dir | "spacing" Number)*
              | "pin" QName (Placement QName | "at" Coord ("size" Coord)?)
              | "route" Line ("via" Coord+)? ("from" Coord)? ("to" Coord)?
              | "size" QName Coord                 // width, height in this view
              | "rotate" QName Number              // degrees, clockwise
              | "connector" String Line            // the line drawn as connectors labelled so
              | "align" QName QName+ ("horizontally" | "vertically")?
              | "order" QName QName+
              | "autonumber"                       // in a scenario's view: number the messages
              | "theme" QName
              | "notation" QName                   // a library's notation, alias:name
              | "legend" Name? Anchor? Look?        // a key to what the view draws
              | ("note" | "text") Name? String Anchor? Look?
              | "box" Name? String? ("around" QName+ | "at" Coord "size" Coord) Look?
Selector     := "*" | "**" | QName | QName? "tag" String  // an element, or a kind and a tag
Line         := QName | QName Arrow QName ("#" Number)?  // name, or ends
Algorithm    := Name                               // layered (default), tree, grid, radial, force, fixed, sequence
Dir          := "right" | "left" | "down" | "up"
Placement    := "below" | "above" | "left" "of" | "right" "of"
Coord        := Number "," Number
Anchor       := Placement QName | "at" Coord ("size" Coord)?

SeqBody      := "{" SeqItem* "}"
SeqItem      := (Name "=")? End MessageArrow "new"? End Label?
              | ("activate" | "deactivate" | "destroy") QName
              | "note" Label ("over" QName+ | ("left" | "right") "of" QName)
              | "divider" Label?
              | "delay" Label?
              | "ref" Label "over" QName+
              | "continuation" Label "over" QName+
              | "invariant" Label "over" QName
              | "coregion" "over" QName SeqBody
              | "time" Label "at" Name
              | "duration" Label "from" Name "to" Name
              | Name "before" Name
              | FrameKind Label? SeqBody ("else" Label? SeqBody)*
End          := QName | "lost" | "found" | "[" | "]"
MessageArrow := "->" (call) | "->>" (async) | "-->" (reply)
FrameKind    := "alt" | "opt" | "loop" | "par" | "critical" | "break" | "group"
              | "seq" | "strict" | "neg" | "assert" | "ignore" | "consider"

Label        := String
QName        := Name ("." Name)* | Alias ":" Name    // an element's id, or a library's name
```

## Sémantique

| Syntaxe                                 | Modèle                                                                                            |
| --------------------------------------- | ------------------------------------------------------------------------------------------------- |
| `web = container "Web app"` dans `shop` | élément `shop.web`, type `container`, nom `Web app`, parent `shop`                                |
| sans libellé                            | l’identifiant sert de nom par défaut                                                              |
| `shape`, `description`                  | champs de même nom sur l’élément ou la relation                                                   |
| `classifier`, `tag`                     | les listes `classifiers` et `tags`, dans l’ordre d’écriture                                       |
| `style "k=v;…"`, `prop "k" "v"`         | style et propriétés de l’élément ou de la relation                                                |
| `a -> b "label"`                        | relation d’identifiant `a->b` (`a->b#2`, `#3`, etc. en cas de répétition)                         |
| `pay = a -> b`                          | relation d’identifiant explicite `pay`                                                            |
| `a.http -> b`                           | `http = port` dans `a` : la ligne se termine à ce port, sur le bord de `a` (voir [Ports](#ports)) |
| `group "Build" { … }`                   | groupe ; le champ `group` est défini sur ses éléments                                             |
| `view v of shop`                        | vue limitée aux enfants de `shop`                                                                 |
| `include *`                             | tous les éléments dans la portée ; une vue sans `include` inclut `*`                              |
| `include **`                            | dans `view … of x` : `*`, `x` comme contour et les éléments ayant une ligne vers `x`              |
| `include container tag "x"`             | les éléments dans la portée de ce type portant cette étiquette (`kind:container tag:x`)           |
| `layout …`                              | algorithme, direction et espacement de la vue (`layered` par défaut)                              |
| `pin a below b`                         | `PinHint` avec placement `Below`                                                                  |
| `pin a at 10, 20 size 120, 60`          | `PinAtHint` avec position et taille facultative (placement libre explicite)                       |
| `route a -> b via 1, 2 from … to …`     | `RouteHint` : points de passage, de sortie et d’entrée (entre 0 et 1 sur le bloc)                 |
| `size a 200, 80`                        | `SizeHint` : taille de l’élément dans cette vue, respectée par toutes les dispositions            |
| `rotate a 30`                           | `RotateHint` : rotation de 30° dans le sens horaire autour du centre (feuilles uniquement)        |
| `connector "A" a -> b`                  | `ConnectorHint` : la ligne dessinée en paire de connecteurs, ou en renvoi de page à une extrémité |
| `align a b horizontally`                | `AlignHint` (axe horizontal par défaut)                                                           |
| `order a b c`                           | `OrderHint`                                                                                       |
| `login = scenario "Log in" { … }`       | `model.scenarios[]` : `{ id, name, steps }` ; dans un élément, l’identifiant est `shop.login`     |
| `view v of login`                       | `view.scenario` : la vue dessine le scénario en diagramme de séquence ou sur les blocs            |
| `theme dark`                            | `model.theme` (dans une vue : `view.theme`)                                                       |
| `notation er:chen`                      | `view.notation`                                                                                   |
| `theme brand extends dark { … }`        | `model.themes[]` : `{ name, extends?, …keys, nodes? }`                                            |
| `kind phase = process { … }`            | `model.kinds[]`: `{ name, base?, shape?, style?, compartments? }`                                 |
| `attribute "x"` sous un élément         | une ligne du compartiment `attribute` de l’élément : `compartments[]` : `{ name, lines }`         |
| `style container { fill "#438dd5" }`    | `model.styles[]` : `{ target: 'elements', kind, tag?, style }`                                    |
| `note n "x" right of a`                 | décoration `{ kind: 'note', name: 'n', placement: 'right-of' }`                                   |
| `box "x" around a b`                    | décoration `{ kind: 'box', around: [a, b] }`                                                      |
| `legend below a`                        | décoration `{ kind: 'legend', placement: 'below', reference: a }`                                 |

Le nom d’un type n’est pas un identifiant. Aucun élément, aucune ligne et aucun scénario ne peut porter le nom d’un type, à aucun niveau d’imbrication : un type intégré (`queue`, `decision`, …), `relationship`, `async`, `tag` (qui commence une étiquette dans un sélecteur), un type que le fichier déclare, un type avec lequel un élément ou une ligne est écrit, ou l’alias d’une bibliothèque que le fichier utilise (`uml`). Chaque conflit est une erreur sur le nom, de même qu’une ligne qui porte le nom d’un élément. Un mot dans un sélecteur veut alors dire une seule chose. Les importeurs donnent à un tel élément un autre identifiant (`queue1`).

Les types d’éléments sont des identifiants libres. Tout type non intégré est accepté avec un avertissement ; les bibliothèques en ajoutent d’autres (voir ci-dessous). Le type dit ce qu’est un élément : les blocs de style et les thèmes sélectionnent d’après lui, et l’export BPMN le lit. Treize types sont intégrés, les mots qu’aucune notation ne possède. Chacun dessine une forme qui lui est propre, que `shape` remplace :

| Type                               | Forme      | Type           | Forme     |
| ---------------------------------- | ---------- | -------------- | --------- |
| `person`                           | `person`   | `start`, `end` | `stadium` |
| `system`, `container`, `component` | `rounded`  | `note`         | `note`    |
| `database`                         | `cylinder` | `group`        | `rect`    |
| `queue`                            | `queue`    | `port`         | `port`    |
| `process`                          | `rounded`  |                |           |
| `decision`                         | `rhombus`  |                |           |

Un élément qui a des enfants est dessiné comme une frontière autour d’eux, quelle que soit sa forme, sauf s’il a un `style` local, si sa forme est `frame`, `lifeline` ou `looplimit` (une boucle, dessinée avec ses limites au-dessus et en dessous d’eux), s’il est d’un type UML, qui a son propre dessin (voir plus bas), ou s’il est une `table` dont tous les enfants sont des `row` (une `er:entity` et ses `er:attribute`) : elle les dessine en lignes sous son nom. Sa table place et dimensionne une ligne ; un `pin`, un `size` ou un `rotate` sur une ligne, et un `route` pour un trait vers elle, sont signalés comme ignorés, et faire glisser une ligne sur le canevas ne fait rien. Un port sur la table ne compte pas comme enfant ; un port sur une ligne fait de la table un conteneur ordinaire, car une ligne n’a pas de bord à elle pour lui.

Un type de bibliothèque qui a son propre dessin le dessine dans le coin supérieur gauche de la frontière, le nom à sa suite (le drapeau d’une `aws:region`) ; voir [libraries.md](libraries.md#types-déléments).

Les autres types de C4 et ceux d’UML, de BPMN, d’ER, des organigrammes, d’AWS et de Google Cloud appartiennent à leurs bibliothèques et s’écrivent, comme tout type de bibliothèque, avec l’alias d’une ligne `use` :

| Bibliothèque               | Types d’éléments                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              |
| -------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `use "uml@^1"`             | classificateurs: `uml:class`, `uml:interface`, `uml:datatype`, `uml:enumeration`, `uml:signal`, `uml:component`, `uml:object`, `uml:part`, `uml:association`, `uml:collaboration`, `uml:collaborationuse`; paquetages: `uml:package`, `uml:model`, `uml:profile`, `uml:stereotype`; annotations: `uml:comment`, `uml:constraint`, `uml:generalizationset`; déploiement: `uml:node`, `uml:device`, `uml:executionenvironment`, `uml:artifact`, `uml:deploymentspec`; machines à états: `uml:state`, `uml:region`, `uml:initial`, `uml:final`, `uml:shallowhistory`, `uml:deephistory`, `uml:entrypoint`, `uml:exitpoint`, `uml:junction`, `uml:decision`, `uml:terminate`, `uml:fork`, `uml:join`; activités: `uml:activity`, `uml:action`, `uml:callbehavior`, `uml:sendsignal`, `uml:acceptevent`, `uml:accepttime`, `uml:objectnode`, `uml:parameternode`, `uml:inputpin`, `uml:outputpin`, `uml:flowfinal`, `uml:merge`, `uml:partition`, `uml:interruptible`, `uml:structured`, `uml:expansionregion`, `uml:expansionnode`; cas d’utilisation: `uml:usecase`, `uml:actor` |
| `use "aws@^1"`             | les 302 services d’AWS par catégorie (`aws:lambda`, `aws:s3`, `aws:dynamodb`, `aws:sqs`, `aws:eks`, …, construits sur `database`, `queue`, `container` ou `component`) et 445 ressources (`aws:ec2instance`, `aws:s3bucket`, `aws:iamrole`, …, construites sur le type de leur service) ; d’autres images comme formes (`aws:users`, `aws:internetalt1`, …) ; `aws:service` (fait `category`) ; groupes `aws:cloud`, `aws:region`, `aws:availabilityzone`, `aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`, `aws:autoscalinggroup`, … (construits sur `group`)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    |
| `use "bpmn@^1"`            | `bpmn:task`, `bpmn:usertask`, `bpmn:servicetask`, `bpmn:sendtask`, `bpmn:receivetask`, `bpmn:manualtask`, `bpmn:businessruletask`, `bpmn:scripttask`, `bpmn:subprocess`, `bpmn:transaction`, `bpmn:adhocsubprocess`, `bpmn:eventsubprocess`, `bpmn:callactivity`, `bpmn:start`, `bpmn:catch`, `bpmn:throw`, `bpmn:boundary`, `bpmn:end`, `bpmn:exclusive`, `bpmn:inclusive`, `bpmn:parallel`, `bpmn:complex`, `bpmn:eventbased`, `bpmn:dataobject`, `bpmn:datainput`, `bpmn:dataoutput`, `bpmn:datastore`, `bpmn:message`, `bpmn:annotation`, `bpmn:group`, `bpmn:pool`, `bpmn:lane`, `bpmn:choreographytask`, `bpmn:subchoreography`, `bpmn:callchoreography`, `bpmn:conversation`, `bpmn:subconversation`, `bpmn:callconversation`                                                                                                                                                                                                                                                                                                                                          |
| `use "c4@^1"`              | conteneurs `c4:browserapp`, `c4:mobileapp` (construits sur `container`) ; déploiement `c4:environment`, `c4:node` (fait `instances`), `c4:infrastructure`, `c4:instance` (fait `of`)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          |
| `use "er@^1"`              | `er:entity`, `er:attribute`, `er:relationship`, `er:associative`, `er:category`, `er:arc`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     |
| `use "gcp@^1"`             | les 205 produits de Google Cloud par catégorie (`gcp:cloudrun`, `gcp:cloudsql`, `gcp:bigquery`, `gcp:pubsub`, `gcp:gke`, …, construits sur `database`, `queue`, `container` ou `component`) ; `gcp:product` (fait `category`) ; frontières `gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`, `gcp:instancegroup`, `gcp:pod` (construites sur `group`)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                       |
| `use "flowchart@^1" as fc` | `fc:predefined`, `fc:preparation`, `fc:manual`, `fc:auxiliary`, `fc:merge`, `fc:extract`, `fc:collate`, `fc:sort`, `fc:delay` (construits sur `process`) ; `fc:data` et, construits sur lui, `fc:document`, `fc:documents`, `fc:manualinput`, `fc:card`, `fc:carddeck`, `fc:cardfile`, `fc:papertape`, `fc:tape`, `fc:drum`, `fc:disk`, `fc:internal`, `fc:stored`, `fc:offline`, `fc:display` ; `fc:parallel`, `fc:loop`, `fc:comment`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                       |

Le type, le type de relation, la forme, le thème ou la notation d’une bibliothèque s’écrit `alias:name`, sans espace autour des deux-points (`uml:class`, `-[uml:inherits]->`, `shape c4:database`, `theme acme:corporate`, `notation er:chen`). Un point joint l’identifiant d’un élément (`shop.web`), si bien qu’un nom dit ce qu’il est. L’ancienne graphie avec un point, `uml.class`, est une erreur qui montre la nouvelle, de même que deux-points là où va un élément (`a -> shop:web`), qui indique le point.

Ils apportent leur dessin : une classe ou un objet est une boîte avec les compartiments que déclare son type (voir [Compartiments](#compartiments) ; le nom d’un objet souligné), de même qu’un type de données, une énumération, un signal et un stéréotype, coiffés de leur mot-clé («dataType») ; `uml:initial` et `uml:junction` sont des points, `uml:fork` et `uml:join` sont des barres, pleins dans la couleur du texte du thème ; `uml:final` est un anneau ; une `uml:interface` est une sucette avec son nom en caractères normaux en dessous ; les états historiques sont des cercles marqués H ou H*, un point de sortie et une fin de flot sont des cercles barrés et `uml:terminate` est une croix ; une action d’envoi de signal a une pointe et une action d’acceptation d’événement une encoche, un événement temporel est un sablier et une action d’appel de comportement porte un râteau ; un composant et un artefact ont leur icône, les dispositifs, environnements d’exécution et spécifications de déploiement leur mot-clé ; les broches, points d’entrée et de sortie et une association n-aire ont leur nom en dessous ; les bassins et couloirs sont des couloirs avec leur nom le long du côté gauche, et une partition d’activité un couloir avec son nom en haut. Un `uml:comment` est une note qui fait partie du modèle, reliée à ce qu’elle explique par `-[uml:annotates]->` ; une `note` de vue est une remarque sur une seule image. Un élément d’un type UML qui en contient d’autres est tracé avec le dessin de son type : un paquetage en dossier avec son nom dans l’onglet, un nœud en boîte en trois dimensions, un état en boîte arrondie avec une ligne sous son nom, une activité en boîte arrondie et une région interruptible ou d’expansion en boîte tiretée. Chaque type d’organigramme dessine son symbole (`fc:tape` une bobine, `fc:parallel` deux barres sans nom, `fc:comment` son texte à côté d’un crochet, et une ligne tracée vers lui sur le canevas s’écrit `-[fc:annotates]->` depuis lui), et un type de ligne d’organigramme sa marque (`-[fc:link]->` un zigzag, `-[fc:transport]->` une double pointe de flèche). L’entité de la bibliothèque `er` est une table de ses attributs, et ses types de trait (`-[er:relates]->`, `-[er:participates]->`, `-[er:subtype]->`) dessinent la multiplicité d’une extrémité en patte d’oie au lieu de son texte. Comme les opérations de l’organigramme sont construites sur `process` et ses supports sur `fc:data`, `style process { … }` et `include fc:data` les atteignent tous. `fc:loop` est dessinée autour des étapes qu’elle répète avec ses limites de début et de fin, et `fc:predefined` est une boîte avec une barre de chaque côté, ses enfants étant sa définition. Le dessin suit le nom de la bibliothèque, si bien que `u:class` après `use "uml@^1" as u` dessine aussi une classe. Un nom court comme `class` est un type inconnu, avec un avertissement qui dit quelle bibliothèque l’a.

Les types BPMN sont un par élément BPMN ; ce que BPMN dessine comme marqueur est un fait que l’élément indique : `late = bpmn:boundary "2 jours" on review trigger timer interrupting false`, `review = bpmn:usertask "Vérifier" loop parallel`, `ok -> pay "oui" condition "approuvé"`. La notation en est dessinée. `bpmn:event`, `bpmn:gateway` et `bpmn:data` sont les bases des autres, de sorte que `style bpmn:event { … }` atteint chaque événement ; aucun élément n’en est un. Les noms d’avant cette version (`bpmn:user_task`, `-[bpmn:message]->`, …) sont des erreurs qui montrent quoi écrire maintenant ; dans une règle de style, une déclaration de type ou un sélecteur de vue, elles nomment le type seul et disent comment ses éléments s’écrivent maintenant. Les pointes d’une association sont son fait `towards` (`none`, `target` ou `both`). `gatewayMarker false` dessine un `bpmn:exclusive` sans son X.

Certains types ont aussi une taille à eux, qu’une ligne `size` de la vue remplace : une sucette fait 24 × 24, un acteur 48 × 64 et un nœud final 32 × 32 (un nœud initial est un point de 28 × 28, comme tout cercle sans nom) ; les états historiques font 28 × 28, `uml:decision` et `uml:merge` 40 × 40, une broche 12 × 12 et un point d’entrée ou de sortie 16 × 16. Les nœuds initial et final, le fork, le join, la jonction, `uml:decision`, `uml:merge`, l’état historique, le terminate, la fin de flot et le nœud d’expansion ne dessinent pas de nom sauf si on leur en donne un : `begin = uml:initial` est un point, et `begin = uml:initial "Start"` un point nommé Start.

- Un type écrit comme une forme (`a = cylinder "DB"`) ou avec une autre casse (`Person`) donne un avertissement qui nomme le type qui dessine cette forme (`database`) ou celui qu’il déforme.
- Pour les types dont le contour porte le sens, une `shape` qui leur donne le contour d’un autre de ces types donne un avertissement : `style check { shape person }` pour `check = decision "In stock?"`. Les familles sont la personne (`person`, `actor`), la décision (`rhombus`) et le début et la fin (`stadium`, `circle`, `ellipse`) ; au sein d’une famille toute forme convient (un `start` avec `shape circle`). Un type d’une bibliothèque intégrée apporte son dessin : son contour forme donc une famille à lui seul, sauf s’il appartient à l’une de celles-ci. `style paid { shape person }` pour un `uml:state` donne donc aussi un avertissement ; une bibliothèque lue sur disque n’est pas encore vérifiée. Tout autre type accepte n’importe quelle forme.

Un élément `person` est représenté par un bonhomme bâton avec son nom en dessous. Comme ce nom repose sur le canevas, il prend la couleur `labelText` du thème (`fontColor` dans un style l’emporte, et un `style` local conserve le noir de draw.io). La couleur de remplissage s’applique à la tête ; `style person { fontColor }` dans le thème ne colore le nom que lorsqu’une `shape` représente la personne par un bloc rempli.

L’algorithme de disposition est `layered` (par défaut), `tree`, `grid`, `radial`, `force`, `fixed` ou `sequence` (voir le [guide d’utilisation](guide/layouts.md) pour le rôle de chacun). Tout autre nom est conservé, mais c’est le moteur par couches qui s’exécute, avec un avertissement sur la ligne `layout`.

## Compartiments, extrémités et `on`

Les lignes des compartiments d’un élément, ce qu’une ligne dit de ses extrémités et l’élément auquel est rattaché un événement de bordure sont des clauses du langage : l’éditeur les vérifie, les complète et renomme ce qu’elles désignent :

| Clause               | Sur      | Ce qu’elle dit                                                                                                             |
| -------------------- | -------- | -------------------------------------------------------------------------------------------------------------------------- |
| `<compartiment> "…"` | élément  | une ligne du compartiment que ce mot nomme ; répétable                                                                     |
| `source …`           | relation | son extrémité source : un rôle et les faits de l’extrémité (voir [les extrémités d’une ligne](#les-extrémités-dune-ligne)) |
| `target …`           | relation | son extrémité cible, de même                                                                                               |
| `on <élément>`       | élément  | l’élément ou la ligne auquel celui-ci est rattaché, comme la tâche d’un événement de bordure                               |
| `in <groupe> …`      | les deux | les groupes auxquels il appartient sans y être dessiné                                                                     |

```
use "uml@^1"

model {
  order = uml:class "Order" classifier "entity"
    attribute "id: UUID"
    attribute "total: Money"
    method "place()"
    method "cancel()"
  first = uml:object "first: Order"
    slot "id = 42"
  paid = uml:state "Paid"
    behavior "entry / notify()"
  line = uml:class "OrderLine"
  order -[uml:associates]-> line
    source "order" multiplicity "1" composite qualifier "id: UUID"
    target "lines" multiplicity "1..*" navigable
}
```

### Compartiments

Un type déclare les compartiments que dessinent ses éléments, dans l’ordre, et le mot qui ajoute une ligne à chacun est le nom du compartiment. Les types de la bibliothèque `uml` déclarent ceux-ci :

| Type              | Compartiments, dans l’ordre du dessin                                                                           |
| ----------------- | --------------------------------------------------------------------------------------------------------------- |
| `uml:class`       | `parameter` (paramètres de modèle, dans un cadre en tirets dans le coin supérieur droit), `attribute`, `method` |
| `uml:object`      | `slot`                                                                                                          |
| `uml:interface`   | `attribute`, `method`                                                                                           |
| `uml:datatype`    | `attribute`, `method`                                                                                           |
| `uml:enumeration` | `literal`, `attribute`, `method`                                                                                |
| `uml:signal`      | `attribute`                                                                                                     |
| `uml:stereotype`  | `attribute`                                                                                                     |
| `uml:state`       | `behavior` (entry, do, exit et transitions internes)                                                            |
| `uml:usecase`     | `extension`, intitulé « extension points »                                                                      |

Un type du document déclare les siens avec `compartment name` (voir [vos propres types](#vos-propres-types)), après ceux du type sur lequel il repose, et un type de bibliothèque avec `compartments` dans son manifeste (voir [libraries.md](libraries.md#types-déléments)) :

```
kind requirement = process {
  compartment risk
  compartment verify
}

model {
  login = requirement "Log in" risk "high" verify "by test"
}
```

- Les lignes d’un compartiment sont du texte libre, que DiaDraw dessine sans le lire. Une ligne n’est pas une cible de relation : une partie ou un état imbriqué auquel d’autres se connectent est un élément enfant.
- Les clauses peuvent occuper leurs propres lignes après l’en-tête de la déclaration, comme ci-dessus. Les lignes de chaque compartiment gardent l’ordre dans lequel elles sont écrites, et l’ordre du type est celui du dessin.
- Un élément est dessiné comme un bloc à compartiments quand il a une ligne dans l’un d’eux, ou quand son type en dessine un même vide : une `uml:class`, un `uml:datatype`, un `uml:signal` et un `uml:stereotype` montrent toujours leur compartiment des attributs, une `uml:enumeration` ses littéraux et un `uml:object` ses slots. Un `uml:state` garde ses coins arrondis ; une `uml:interface` avec des opérations est un bloc, et sans elles une sucette.
- Un mot pour lequel le type n’a pas de compartiment est une erreur qui dit lesquels il a, ou quelle clause était voulue (`tech "Go"` sur un conteneur : classifier ?), et la ligne est abandonnée. Le cœur connaît les types intégrés, ceux que le document déclare et ceux des bibliothèques intégrées ; une bibliothèque sur disque est vérifiée par les applications et `diadraw check`, qui signalent de même les lignes de ses types comme des erreurs. Les lignes d’un type que personne ne connaît sont gardées, après l’avertissement du type inconnu.
- Un compartiment ne peut pas porter le nom d’une autre clause (`classifier`, `shape`, `tag`, `description`, `style`, `prop`, `multiplicity`, `on`, `source`, `target`), d’un fait d’extrémité (`navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`), d’un mot qui commence une instruction (`group`, `use`, `model`, `view`, `theme`, `kind`), de `compartment` ni d’une clé de style d’élément (`fill`, …, les clés listées sous [Diagrammes à main levée](#diagrammes-à-main-levée), ainsi que `abstract`, `interface`, `aspect`, `horizontal`, `whiteSpace`, `iconBackground`, `side`), car chacun se lit comme lui-même sur sa propre ligne. Un type qui redéclare un compartiment de sa base reçoit un avertissement.
- Une ligne de relation n’a pas de compartiments : le mot d’un compartiment sur une relation est une erreur.

### `on`

- `on` désigne un élément comme une extrémité de ligne : de la portée la plus intérieure vers l’extérieur, déclaré avant ou après, sur la même ligne que `on`. Il dit à quoi l’élément appartient, pas où il est dessiné : c’est une vue qui le place. Il ne peut désigner ni l’élément lui-même, ni ce qu’il contient, ni un élément qui lui est à son tour rattaché. Supprimer l’élément supprime ce qui lui est rattaché, et le renommer réécrit le `on`. Les lignes des compartiments et `on` appartiennent aux éléments, et `source` et `target` aux lignes ; écrits sur l’autre, ce sont des erreurs.
- L’importateur PlantUML écrit les membres de classe en lignes `attribute` et `method` (ceux d’un objet en `slot`, les valeurs d’une énumération en `literal`), les multiplicités en extrémités, et les stéréotypes comme classificateurs. L’importateur draw.io écrit les lignes d’une boîte de classe (la liste empilée de draw.io avec un membre UML, un séparateur ou un «mot-clé» en en-tête) de la même façon, et son export les réécrit en lignes. Les membres d’un type sans compartiments (`class Dev <<device>> { … }`) sont abandonnés avec une note. La boîte de classe de draw.io a deux sections, donc l’export omet les autres compartiments d’un type (le `parameter` d’une classe, l’`attribute` d’une énumération, le `behavior` d’un état). L’importateur BPMN écrit l’`attachedToRef` d’un événement de bordure comme `on`, et l’export BPMN réécrit `on` en `attachedToRef`.
- `in` est décrit sous [Appartenir à des groupes : `in`](#appartenir-à-des-groupes--in).
- Les clés de propriété qu’elles remplacent (`uml.attributes`, `uml.methods`, `uml.sourceMultiplicity`, `uml.targetMultiplicity`, `bpmn.attachedTo` et `bpmn.attachedToRef`) sont des erreurs qui montrent la clause à écrire.
- De même pour les clés BPMN que les genres et les faits de la bibliothèque bpmn remplacent (`bpmn.type`, `bpmn.loop`, `bpmn.loopType`, `bpmn.eventDefinitions`, `bpmn.parallelMultiple`, `bpmn.isInterrupting`, `bpmn.cancelActivity`, `bpmn.isForCompensation`, `bpmn.triggeredByEvent`, `bpmn.instantiate`, `bpmn.eventGatewayType`, `bpmn.isCollection`, `bpmn.initiatingParticipantRef`, `bpmn.default`, et sur une ligne `bpmn.isDefault`, `bpmn.condition`, `bpmn.associationDirection`) : chaque erreur montre quoi écrire (`loop parallel`, `trigger timer`, `default true`, `condition "approved"`). Le `bpmn.condition` d’un événement conditionnel reste une propriété : c’est ce que nomme le déclencheur de l’événement. Sur un genre de la bibliothèque bpmn qui n’a pas ce fait, l’erreur dit de retirer la clé, sauf le `bpmn.triggeredByEvent "true"` d’un sous-processus ad hoc ou d’une transaction, un attribut BPMN qu’aucun fait ne porte : il est gardé sous la forme `prop "bpmn.attr.triggeredByEvent"`, comme le fait l’import BPMN. Un `bpmn.attr.<name>` gardé est la même erreur là où un fait du genre dit cet attribut sur son type BPMN (l’`isInterrupting` d’un début, le `default` d’une passerelle, l’`associationDirection` d’une association), pour qu’un fait n’ait qu’une écriture, et une erreur là où l’export écrit l’attribut lui-même : depuis la propriété que montre l’erreur (`id` sur tout élément, le `processRef` d’un pool, le `calledElement` d’une activité d’appel, le `dataObjectRef` d’une référence d’objet de données, le `messageRef` d’un flux de messages, sauf si son fait `message` le dit), ou depuis l’élément (`name`, que l’erreur montre comme nom ou comme libellé de la ligne, le `sourceRef` et le `targetRef` d’une ligne, le `categoryValueRef` d’un groupe, aussi sous la forme `prop "bpmn.<name>"`). Le `prop "bpmn.messageRef"` d’un flux de messages à côté de son fait `message` est aussi une erreur. Un attribut du schéma BPMN (`implementation`, `messageRef`, `startQuantity`…) que l’export réécrit depuis `prop "bpmn.<name>"` n’a que cette écriture, comme l’import l’écrit (le `prop "bpmn.messageRef"` d’une tâche d’envoi), et son `bpmn.attr.<name>` est une erreur qui la montre. L’attribut d’un éditeur, celui dont la clé est retirée et celui que l’export lit pour autre chose (le `messageRef` d’un événement, celui de sa définition de message ; `isExecutable`, celui du processus d’un pool) restent `bpmn.attr.<name>`, comme l’import les garde. Une association de données n’a pas de nom en BPMN, donc son libellé n’est pas écrit. Ces règles valent aussi pour les éléments de genres qui ne viennent d’aucune bibliothèque, selon le type BPMN que l’export leur donne (un `group` et un genre déclaré sur lui sont un groupe), sans les règles des faits. Le type d’une ligne simple vient de ses extrémités à l’export, donc son `name`, sous ses deux écritures, est seulement retiré. Le `prop "bpmn.isExecutable"` sans préfixe hors d’un pool, et le `prop "bpmn.messageRef"` d’un événement sans déclencheur message, sont des erreurs qui montrent l’écriture gardée (un déclencheur message est `trigger message`, ou un `trigger multiple` ou `parallelmultiple` dont le `bpmn.triggers` cite message ou ne cite rien), ou `trigger message` pour un événement d’un genre bpmn qui n’écrit aucun déclencheur.

### Des lignes sur des lignes

Une ligne qui a un nom peut être nommée là où l’on nomme un élément : dans le `on` d’un élément, et comme extrémité d’une autre ligne. Une classe d’association UML et une note sur une ligne se placent `on` elle, et une dépendance peut finir sur elle :

```
use "uml@^1"

model {
  student = uml:class "Student"
  course = uml:class "Course"
  enrol = student -[uml:associates]-> course "enrols in"
  enrolment = uml:class "Enrolment" on enrol
    attribute "grade: Grade"
  rule = note "Closes at week 3" on enrol
  audit = uml:class "Audit"
  audit -[uml:depends]-> enrol
}
```

- Seule une ligne déclarée avec un nom (`enrol = …`) peut être nommée, et par ce seul nom : une ligne déclarée dans le bloc d’un élément reste `enrol`, sans le chemin du bloc. Une ligne sans nom n’en a aucun à écrire : donnez-lui-en un d’abord. Le nom d’un élément l’emporte sur celui d’une ligne du même nom. La ligne peut être déclarée avant ou après ce qui la nomme.
- Ce qui est `on` une ligne est dessiné avec un lien en pointillé de son bord au milieu de la ligne, comme UML dessine une classe d’association et l’ancre d’une note. Une ligne qui finit sur une ligne est tracée jusqu’à son milieu comme une ligne à part entière, avec sa flèche. Une note sur une ligne s’écrit donc `on` elle.
- Une ligne ne peut finir ni sur elle-même, ni sur une ligne qui finit à son tour sur elle.
- Une vue dessine le lien, ou la ligne sur une ligne, quand elle montre la ligne et l’autre extrémité.
- Supprimer une ligne supprime les lignes qui finissent sur elle, comme supprimer un élément supprime les lignes qui le touchent. Un élément placé sur elle reste, sur rien. Un élément `on` un élément (un événement de bordure) lui appartient et part avec lui, mais une classe ou une note sur une ligne a ses propres membres et son propre texte, que supprimer une ligne ne doit pas emporter. Renommer la ligne réécrit ce qui la nomme, et une ligne que quelque chose nomme garde un nom.
- L’import draw.io lit le premier arc en pointillé, sans flèche ni libellé, d’une forme vers un arc comme un `on`, et tout autre arc dont une extrémité est un arc comme une ligne sur cette ligne. L’export réécrit les deux comme des arcs.

### Les extrémités d’une ligne

`source` et `target` disent ce qu’une ligne dit de chacune de ses extrémités, comme UML le dit des extrémités d’une association. Le mot-clé prend un rôle facultatif, puis les faits de l’extrémité, dans n’importe quel ordre, tous sur la ligne du mot-clé :

| Fait               | Dit                                                                             | Dessin                                                             |
| ------------------ | ------------------------------------------------------------------------------- | ------------------------------------------------------------------ |
| `"rôle"`           | le rôle que joue l’élément de l’extrémité, juste après le mot-clé               | à côté de l’extrémité                                              |
| `multiplicity "…"` | combien il y en a à l’extrémité : `1`, `0..1`, `1..*`                           | à côté de l’extrémité, en face ; une patte d’oie sur un trait `er` |
| `navigable`        | l’autre extrémité atteint celle-ci                                              | une pointe de flèche ouverte                                       |
| `not navigable`    | elle ne l’atteint pas                                                           | une croix                                                          |
| `composite`        | l’élément de l’extrémité est le tout et possède les parties à l’autre extrémité | un losange plein                                                   |
| `shared`           | l’élément de l’extrémité tient l’autre, qui vit par lui-même                    | un losange vide                                                    |
| `owned`            | l’extrémité appartient à l’élément de l’autre extrémité                         | un point                                                           |
| `qualifier "…"`    | une clé qui choisit l’élément de l’autre extrémité ; répétable                  | une boîte contre l’élément de l’extrémité                          |

- `composite` et `shared` se mettent à l’extrémité du tout, là où le losange est dessiné, et un qualificatif à l’extrémité contre l’élément de laquelle sa boîte est dessinée. Le texte dit ce que voit le lecteur ; un importateur ou un export pour un outil UML, dont le métamodèle place l’agrégation à l’autre extrémité, traduit.
- Le losange, la pointe ou la croix d’une extrémité fait partie de l’apparence de la ligne, comme le dessin de son type : il passe au-dessus de l’apparence du type et du thème, et sous les blocs de style qui nomment la ligne, si bien que `style pay { startArrow none }` l’enlève toujours. Une extrémité qui ne dit rien de la navigabilité ni de l’agrégation garde la pointe que lui donne l’apparence de la ligne.
- Une extrémité s’écrit une fois, avec tous ses faits. Un fait dit deux fois est un avertissement, tout comme une extrémité qui ne dit rien ou un texte vide (`multiplicity ""`) ; `composite` avec `shared`, ou `navigable` avec `not navigable`, est une erreur. Chaque fois, le dernier l’emporte.
- Un fait inachevé (`multiplicity` sans son texte, `not` sans `navigable`), mal écrit, un rôle écrit après les faits ou un fait sans son extrémité (`a -> b composite`) est une erreur qui montre quoi écrire.
- `navigable` a deux écritures parce qu’une extrémité a trois états : elle ne dit rien (l’apparence de la ligne décide), elle est navigable (une pointe) ou elle ne l’est pas (une croix). `not navigable` est le mot d’UML pour le troisième, et `not` ne prend rien d’autre.
- Les faits s’arrêtent à la fin de la ligne du mot-clé, si bien que la ligne suivante commence toujours une clause ou une instruction à elle. `source` et `target` sont des noms ailleurs : seuls sur leur ligne et suivis de `=`, `.` ou d’une flèche, ils commencent une déclaration ou une ligne (`source = queue "In"`, `target -> db`).
- `uml:associates`, de la bibliothèque uml, est une association, dessinée comme une ligne simple. `uml:composes` et `uml:aggregates` sont des associations dont l’extrémité source est préréglée à `composite` ou `shared` : `a -[uml:composes]-> b` dit ce que dit `a -[uml:associates]-> b source composite`. Les faits propres d’une ligne passent devant ceux de son type, avec un avertissement quand l’un contredit le type d’une bibliothèque intégrée (`-[uml:composes]-> … source shared`), et une bibliothèque déclare les extrémités que préréglent ses types dans le champ `ends` de son manifeste (voir [bibliothèques](libraries.md#the-manifest)).
- `<->` dessine une pointe à chaque extrémité et ne dit rien des extrémités ; sur une association, `navigable` dit quelle extrémité l’autre atteint.
- `print` écrit chaque extrémité qui dit quelque chose sur une ligne à elle sous l’en-tête de la ligne, ses faits dans l’ordre du tableau.
- L’ancien `multiplicity "src" "tgt"` sur une ligne est une erreur qui montre les extrémités à écrire (`source multiplicity "1" target multiplicity "*"`) ; ses valeurs sont encore lues, si bien que le dessin reste le temps de corriger le fichier. Une extrémité changée dans l’inspecteur écrit les deux extrémités à sa place.
- L’importateur draw.io lit une ligne comme une `uml:associates` avec extrémités quand elle a un losange ou une croix à une extrémité, ou une multiplicité dans une étiquette à l’une de ses extrémités et aucune pointe sauf une ouverte (les étapes numérotées sur les flèches d’un organigramme restent des étiquettes). Un losange plein est `composite`, un vide `shared`, une croix `not navigable`, une pointe ouverte `navigable`, et une étiquette à l’extrémité, y compris celle de la ligne elle-même telle que la placent les modèles UML de draw.io, est sa multiplicité, sinon son rôle. Les pointes que lisent les extrémités sont alors à elles de les dire, si bien que le style propre de la ligne ne garde que celles qu’aucune extrémité ne lit (une pointe classique, par exemple, écrite là où draw.io la dessine par défaut). Une extrémité qui dit ensuite sa navigabilité ou son agrégation là où ce style fixe encore une autre pointe, ou un remplissage, donne un avertissement, car le style propre de la ligne l’emporte. L’export draw.io réécrit les extrémités en pointes de flèche, par-dessus le style draw.io d’une ligne importée, et en étiquettes aux extrémités.
- L’importateur PlantUML lit de même les associations d’un diagramme de classes : `*--`, `o--`, `x--`, ainsi que `-->` et `--` entre boîtes de classe (classes, objets, types de données, énumérations, signaux et stéréotypes) ou avec une multiplicité, sont des `uml:associates` avec extrémités.
- Sur une page de la palette Entity Relation de draw.io, l’importateur lit plutôt les pattes de corbeau (`ERmandOne`, `ERone`, `ERzeroToOne`, `ERoneToMany`, `ERzeroToMany`, `ERmany`) et les étiquettes d’extrémité de Chen (`1`, `N`, `M`, `(1,1)`) comme les multiplicités de lignes `er:relates` et `er:participates` (voir [bibliothèques](libraries.md#bibliothèques-intégrées)) ; l’export n’écrit pas d’étiquette pour une multiplicité que sa patte de corbeau dessine déjà, et redessine la patte de corbeau d’une extrémité modifiée depuis.

## Ports

Un port est un point du bord d’un élément où des lignes se terminent. C’est un enfant du type intégré `port`, déclaré dans le corps de l’élément sur lequel il se trouve :

```
model {
  api = component "API" {
    http = port
    admin = port "Admin"
  }
  client = container
  client -> api.http "calls"
}
style api.http { side north }
```

- `api.http` désigne le port comme n’importe quel enfant : comme extrémité d’une ligne, dans un sélecteur, un bloc de style ou une indication. Étant un élément, un port a les clauses d’un élément (un `classifier` pour son type, des étiquettes, une description). Un port hors d’un élément, ou doté d’enfants, est une erreur.
- Il est dessiné comme un petit carré à cheval sur le bord de son propriétaire, son nom à l’extérieur, à côté. Le propriétaire reste un bloc : ses ports n’en font pas un conteneur. Une vue qui dessine le propriétaire dessine aussi ses ports, sauf si elle les exclut (`exclude api.http`, ou `exclude port` pour tous) ; une vue qui nomme un port (`include api.http`, `include port`) dessine son propriétaire avec lui. Un port dont la vue exclut le propriétaire, ou ne le dessine que comme contour d’un voisin, est omis, et une ligne vers lui va, comme pour tout enfant, vers un élément que la vue dessine. Dans une séquence, un port n’est une ligne de vie que si une étape le nomme ; nommé seulement dans la vue, il tient lieu de celle de son propriétaire.
- Sa position relève de la présentation, c’est donc une clé de style : `side` (`north`, `south`, `east` ou `west`) place le port sur ce côté, et les lignes qui y arrivent en partent et y entrent par là ; un autre mot donne un avertissement. Sans `side`, un port se place là où sa première ligne rencontre le propriétaire, ou sur le côté ouest s’il n’a pas de ligne. `pin api.http at X, Y` (qu’un glisser sur le canevas écrit) le fait glisser le long de son `side` jusqu’au point le plus proche, ou, sans `side`, au point du bord le plus proche. Les ports d’un même côté restent espacés.
- Un type construit sur `port` donne aussi des ports : `kind socket = port { … }`, ou le type d’une bibliothèque construit sur lui.
- La clause `port http north` qu’il remplace est une erreur qui montre l’enfant à écrire, `http = port`, et le bloc de style de son côté.
- L’importateur PlantUML écrit `port`, `portin` et `portout` dans un composant comme ses ports.

## Appartenir à des groupes : `in`

Certains groupes traversent l’arbre des éléments : les partitions (couloirs) d’une activité, une région interruptible, un ensemble de généralisations. Un élément ou une ligne nomme avec `in` les groupes auxquels il appartient, et reste là où il est déclaré :

```
kind partition = group { shape swimlane }
kind region = group { dashed true }

model {
  finance = partition "Finance"
  logistics = partition "Logistics"
  europe = partition "Europe"
  cancellable = region "Cancellable"

  bill = process "Bill" in finance europe cancellable
  pack = process "Pack" in logistics europe
  bill -> pack in cancellable          // a line is in a group too
}
```

- `in` nomme un groupe ou plusieurs, chacun de la portée la plus intérieure vers l’extérieur, déclaré avant ou après, sur la même ligne que `in`. Un élément comme une ligne peut l’avoir ; c’est une clause, écrite une fois. Sur une ligne, il s’écrit sur l’en-tête, avant les lignes `source` et `target` (écrit sur la ligne d’une extrémité, il termine les faits de cette extrémité). Après le premier groupe, le mot d’une autre clause ou un fait d’extrémité (`tag`, `source`, `shared` …), une ligne de compartiment ou un fait texte termine la liste ; un fait dont la valeur est un mot ou un nom ne la termine pas, donc les faits vont avant `in` ([Faits des types](#faits-des-types)). Ainsi un groupe de premier niveau ainsi nommé vient en premier, et un groupe imbriqué s’écrit avec un chemin à `.` (`p.source`), ou vient en premier quand un élément y prend chacun de ces chemins.
- Un groupe est un élément quelconque sauf un port, et une ligne n’en est jamais un. Ce ne peut être l’élément lui-même, ce qui le contient ni ce qu’il contient ; nommer un groupe deux fois donne un avertissement. Un port n’est dans aucun groupe non plus : il est sur le bord de son propriétaire, donc `in` va sur le propriétaire. Supprimer un groupe le retire de ses membres, et le renommer réécrit leur `in`.
- La façon dont une vue dessine un groupe dépend de sa forme. Dans une vue `layered`, un groupe dessiné en `swimlane` est un couloir : ses membres sont disposés dans sa bande, et les couloirs se placent côte à côte en travers du flux. Quand deux couloirs partagent un membre, ils se croisent et forment une grille : les uns vont en travers du flux, les autres le long, comme les partitions d’une activité en deux dimensions. Quand trois couloirs partagent chacun un membre avec les deux autres, ils ne peuvent pas former une grille : de deux couloirs qui se croisent et iraient dans le même sens, celui déclaré en dernier est dessiné comme un cadre autour de ses membres. Un groupe d’une autre forme est dessiné comme un cadre autour de ses membres, comme une région interruptible, sauf un ensemble de catégories ou un arc exclusif, qui contiennent des lignes (voir plus bas). Dans les dispositions `tree`, `grid`, `radial` et `force`, tout groupe est un cadre autour de ses membres, de même que, dans une vue `fixed`, un groupe qui n’est pas épinglé ; un trait vers un groupe aboutit à son cadre. Un groupe dans un conteneur reste à l’intérieur.
- `in` n’est pas `group "Build" { … }`, qui regroupe les déclarations écrites à l’intérieur.

Les couloirs et les groupes de BPMN sont des groupes de ce genre. Un nœud de flux appartient à son bassin et indique quel couloir le liste ; le changer de couloir modifie donc une clause, pas son identifiant :

```
use "bpmn@^1" as bpmn

model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales"
    billing = bpmn:lane "Billing"
    review = bpmn:usertask "Review order" loop parallel in sales
    charge = bpmn:servicetask "Charge card" in billing audited
    review -> charge
  }
  audited = bpmn:group "Audited"    // un groupe (une valeur de catégorie) rassemble à travers couloirs et bassins
}
```

- Un `bpmn:lane` ne possède que ses couloirs enfants (un couloir imbriqué se déclare dans son couloir). Tout autre élément déclaré dans un couloir est une erreur qui montre le `in` à écrire.
- L’import et l’export BPMN lisent et écrivent les membres d’un couloir comme ses `flowNodeRef`, et ceux d’un groupe comme le `categoryValueRef` de chaque élément de flux qui en fait partie.
- Une appartenance que BPMN ne peut pas exprimer reçoit un avertissement : un couloir d’un autre processus que celui où l’élément est déclaré directement (un autre bassin, le bassin autour de son sous-processus, ou un couloir au niveau supérieur du modèle), deux couloirs d’un même ensemble de couloirs (`in sales billing`), ou un couloir et le couloir qui le contient.
- Une disposition automatique ne dispose pas encore les couloirs imbriqués : le couloir extérieur n’est pas dessiné comme une bande de ses couloirs enfants. Une vue fixe, et tout fichier importé, les dessine là où ils sont épinglés.

### Ensembles de catégories et arcs exclusifs

Deux formes sont dessinées à partir des lignes qui sont `in` elles, et non autour d’éléments : un ensemble de catégories et un arc exclusif. `er:category` et `er:arc` de la bibliothèque er sont dessinés ainsi, et les types propres d’un document peuvent l’être aussi :

```
kind specialization = group { shape category }
kind exclusive = group { shape arc }

model {
  customer = system "Customer"
  individual = system "Person"
  company = system "Company"
  byKind = specialization "kind"
  individual -> customer "P" in byKind
  company -> customer "C" in byKind

  account = system "Account"
  owner = exclusive "owner"
  account -> individual "held by" in owner
  account -> company "held by" in owner
}
```

- Un **ensemble de catégories** (`category`) est un cercle entre l’élément que ses lignes partagent et leurs autres extrémités. Quand les lignes partagent leur cible (une spécialisation : `individual -> customer`), c’est le supertype, dessiné au-dessus du cercle, les sous-types en dessous. Quand elles partagent leur source (une union, la catégorie de l’EER : `vehicleOwner -> individual` et `vehicleOwner -> company`), les supertypes sont au-dessus du cercle, l’unique sous-type en dessous, et le cercle affiche `∪`. Chaque ligne va du cercle à son autre extrémité, et une ligne, la tige, relie le cercle à l’élément partagé. L’élément partagé est celui où se terminent la plupart des lignes de l’ensemble, une cible avant une source ; une ligne de l’ensemble qui ne s’y termine pas est dessinée à part, avec un avertissement, et un ensemble sans lignes est dessiné seul, avec un avertissement. Dans une vue qui omet l’élément partagé, l’ensemble n’a pas de tige et ses lignes vont comme elles sont écrites.
- Le cercle affiche `d` pour un ensemble disjoint et `o` pour un ensemble chevauchant, et la tige est double quand l’ensemble est complet : ce sont les faits `overlap` et `complete` que déclare le type de l’ensemble, comme le fait `er:category` (`byKind = er:category "kind" complete true overlap overlapping` dessine `o` et une tige double). Un fait non écrit prend la valeur par défaut du type, disjoint et partiel pour `er:category`. Un type qui ne déclare ni l’un ni l’autre, comme le type propre d’un document sur `group` avec `shape category`, dessine `d` et une tige simple quoi qu’indique l’ensemble (avec un avertissement : il n’a pas ce fait) ; pour les marques, fondez le type du document sur `er:category`. Le nom de l’ensemble, son discriminant, est écrit à côté du cercle, et l’étiquette d’une ligne est la valeur du discriminant pour son sous-type.
- Un **arc exclusif** (`arc`) est dessiné en travers de ses lignes, près de l’élément où elles se terminent toutes, avec un point sur chacune : pour chaque instance, une des lignes vaut. Il ne prend aucune place dans la mise en page, et son nom n’est pas dessiné. Un arc dont les lignes ne partagent aucun élément, ou qui n’a qu’une ligne, n’est pas dessiné, avec un avertissement.
- Tous deux contiennent des lignes : un élément `in` l’un d’eux, une ligne qui se termine sur un arc et une ligne `in` l’ensemble sur lequel elle se termine reçoivent un avertissement. Un ensemble ou un arc qui contient des éléments est dessiné comme leur conteneur, avec un avertissement.
- Une ligne d’un ensemble peut se terminer sur une ligne de table (`row`) ou un port : la tige se termine alors du côté de cette ligne dans sa table, ou au port. Une ligne d’un ensemble dessinée avec `connector` atteint le cercle par son connecteur, à l’extrémité que partagent les lignes de l’ensemble.
- Dans une vue `fixed`, une ligne d’un ensemble est tracée jusqu’au cercle ou depuis lui, si bien que le `to NX, NY` d’un `route` sur elle (son `from EX, EY` dans une union, dont les lignes partent du cercle) est relatif au bloc du cercle, et la tige est droite.

## Propriétés lues par DiaDraw

`prop "key" "value"` enregistre n’importe quelle clé. `drawio.id` marque un élément importé de draw.io, dont l’apparence est faite de ses blocs d’étiquette, de ses blocs de type et d’étiquette, des blocs qui le nomment et de son propre `style "…"`, et les clés qui commencent par `bpmn.` conservent des détails BPMN pour l’import et l’export BPMN. Parmi elles, tant que les détails d’un déclencheur ne sont pas des faits : `bpmn.triggers` liste ce que combine un événement `trigger multiple` (`"message,timer"`), `bpmn.definitionIds` les identifiants de ses définitions d’événement, et `bpmn.timer`, `bpmn.messageRef` et les autres ce que chacune nomme. Un flux de messages nomme le message qu’il porte avec son fait `message` quand le diagramme dessine ce message, et garde sinon `bpmn.messageRef`. `bpmn.element` dit quel type BPMN était un élément quand son genre en couvre plusieurs (`"implicitThrowEvent"` pour un `bpmn:throw`, `"dataStore"` pour un `bpmn:datastore`) ; un type que le genre ne peut pas être, ou la clé sur un genre qui ne vient pas de la bibliothèque bpmn, donne un avertissement, et c’est le type propre du genre qui est écrit. `bpmn.multiplicity` garde les bornes d’un pool `multiple true` sous la forme `"min..max"` quand elles ne sont pas 2..2 (`"0..10"`, `".."` s’il n’y en a pas), et `bpmn.attr.<name>` tout autre attribut, réécrit tel qu’il était. Sur une ligne importée d’une table Entity Relation de draw.io, `drawio.key` est le texte de sa colonne de clé quand il en dit plus que les faits de la ligne (un `FK1` numéroté ; l’export l’écrit tant qu’il dit les mêmes faits que la ligne, sinon les marques des faits de la ligne, `PK,FK`), et `drawio.keyWidth` et `drawio.nameWidth` les largeurs de ses cellules de clé et de nom ; l’export draw.io réécrit les cellules de la ligne à partir d’elles, et donne à un type ajouté depuis l’import la moitié de la ligne à côté de la clé quand la largeur de nom conservée ne lui laisse pas de place, et au moins un quart de celle-ci sinon. Elles gardent l’apparence draw.io de la ligne ; ce qu’est la ligne (`key true`, `alternate "AK1"`) s’écrit comme ses faits. Sur une forme er importée, un `drawio.style` conservé suit l’élément à l’export : son soulignement, ses tirets, sa double ellipse et son double losange disent ce que l’élément déclare. `drawio.derived "1"` marque un élément que l’import draw.io a créé pour ce que draw.io dessine comme partie d’une autre forme (l’événement de début d’un sous-processus événementiel) ; l’export draw.io l’omet, sauf si une ligne y mène.

## Types d’éléments des bibliothèques

Une bibliothèque peut ajouter des types d’éléments (champ `kinds` de son manifeste, voir [libraries.md](libraries.md#types-déléments)). Le document les désigne par l’alias de la bibliothèque, comme ses formes :

```
use "acme-platform@^1" as acme

model {
  orders = acme:service "Orders" classifier "Go"
  events = acme:topic "Order events"
  jobs = acme:queue "Jobs" {
    worker = component "Worker"
  }
  orders -> events "publishes"
}
```

- Un élément d’un type de bibliothèque est dessiné avec la forme du type (dessin de bibliothèque ou forme de base) et ses couleurs, sauf s’il définit une `shape` ou un `style` propre. S’il a des enfants, il est représenté, comme les types C4, par un cadre dont le libellé indique ses classificateurs, ou à défaut le stéréotype du type (`Jobs [queue]`), avec le dessin du type, s’il en a un, dans le coin. Un type dessiné comme `looplimit` est dessiné comme une boucle autour d’eux, et les enfants d’un type fermé sont sa définition, dessinée seulement dans une vue de lui (voir `*` dans [Vues et sélecteurs](#views-and-selectors)).
- Le type est enregistré tel quel, `acme:topic`, et conservé dans le modèle et le texte produit.
- Si aucun `use` ne déclare l’alias du type, l’analyse produit un avertissement. Si la bibliothèque ne contient pas le type, `diadraw check`, `diadraw render` et l’éditeur le signalent comme une forme inconnue. L’élément prend alors la forme d’un bloc aux couleurs par défaut. Dans les deux cas, le document est quand même traduit en modèle.
- Les types de bibliothèque sont toujours qualifiés ; ils n’entrent donc en conflit ni avec les types intégrés ni entre eux.
- Une bibliothèque qui propose plusieurs notations (`notations` dans le manifeste) laisse une vue dessiner ses types autrement avec `notation alias:nom`, par exemple `notation er:chen`. La notation ne change que le dessin des types de la bibliothèque dans cette vue (forme, taille, clés de style, et si les multiplicités d’une ligne sont dessinées en pattes de corbeau ou écrites en texte), jamais le modèle ; les autres types restent tels quels. Un nom sans alias (`notation chen`) est une erreur, une notation que la bibliothèque n’a pas, un avertissement. Sans `notation`, la vue dessine les types comme la bibliothèque les dessine elle-même. La bibliothèque `er` propose `er:chen` (les attributs en ovales autour de leur entité, une association binaire en losange), `er:idef1x` (zone de clé, points avec P et Z, entités dépendantes arrondies) et `er:barker` (les sous-types dans un surtype sans attributs propres). Une telle notation dessine d’autres boîtes et lignes que le modèle ; l’export draw.io écrit ces pages dans le dessin propre de la bibliothèque. L’import draw.io écrit `notation er:chen` sur une page dessinée avec les losanges et ovales de Chen ou les cercles de spécialisation d’EER, et `notation er:barker` sur une page aux sous-types imbriqués de Barker, quand rien sur la page n’appartient à une autre notation ; un ovale de Chen garde sa place dans draw.io par un `pin`, et un cercle d’EER devient un ensemble de catégories (voir [Ensembles de catégories et arcs exclusifs](#ensembles-de-catégories-et-arcs-exclusifs)).
- Une forme de bibliothèque qui indique quel type d’élément elle dessine (son `kind` dans le manifeste) est aussi un type : `db = team:store "Orders"` dessine la forme, comme `db = database "Orders"` avec `style db { shape team:store }`. Les formes de la bibliothèque c4 n’en indiquent aucun : ce sont des apparences (`style db { shape c4:database }`), et les éléments de C4 sont les types intégrés et ceux de la bibliothèque.
- Un type de bibliothèque que la bibliothèque a renommé est une erreur qui montre la nouvelle écriture, et un type sur lequel d’autres ne font que se construire (`bpmn:event`) une erreur qui énumère les types construits dessus.

## Faits des types

Un type de bibliothèque peut déclarer des faits : des clauses par lesquelles ses éléments (ou ses lignes) disent quelque chose d’eux-mêmes, par exemple ce qui déclenche un événement ou si un flux est le flux par défaut. Un fait s’écrit après la déclaration, comme les autres clauses, avec son nom et une seule valeur :

```
use "team-flows@^1" as flow

model {
  buyer = person
  seller = person
  paid = flow:event "Paid" trigger message
  review = flow:task "Review" loop standard
  late = flow:event "2 days" on review trigger timer interrupting false
  done = flow:end "Done"
  deal = flow:exchange "Deal" party buyer party seller initiator buyer
  review -> paid "rework" condition "missing items"
  review -> done default true
}
```

`team-flows` est l’exemple de manifeste de [libraries.md](libraries.md#faits).

| Type du fait | S’écrit                                         | Exemple                     |
| ------------ | ----------------------------------------------- | --------------------------- |
| valeurs      | un des mots que le type énumère                 | `trigger message`           |
| `bool`       | `true` ou `false`                               | `interrupting false`        |
| `text`       | un texte entre guillemets                       | `condition "missing items"` |
| `element`    | un élément, nommé comme l’extrémité d’une ligne | `initiator buyer`           |
| `elements`   | un élément par clause ; la clause se répète     | `party buyer party seller`  |

- Le manifeste du type dit quels faits il a, et de quel type. Un élément d’un type bâti sur un type de bibliothèque (un type déclaré, ou une forme de bibliothèque qui dessine un type) a aussi les faits de ce type.
- Une ligne sans type (`->` ou `<->`) a les faits de ligne de la bibliothèque d’où vient le type de son élément source (`plainRelationship` dans le manifeste). Une ligne d’un type de bibliothèque (`-[flow:message]->`) a les faits de ce type.
- Un fait que le type ne déclare pas, une valeur qu’il n’accepte pas, un mot là où il attend un texte (ou l’inverse) et un fait à une valeur écrit deux fois sont des avertissements qui énumèrent ce que le type accepte ; l’élément est tout de même traduit, et la première valeur compte. Un élément nommé par un fait et absent du modèle est une erreur, tout comme le nom d’un fait sans valeur en fin de ligne. L’éditeur, `diadraw check` et `render` vérifient les faits d’une bibliothèque sur disque.
- Un fait non écrit a la valeur par défaut du type, si le manifeste en donne une.
- Les clauses peuvent aller sur des lignes à elles sous l’en-tête de la déclaration, plusieurs par ligne (`party buyer party seller`). Une ligne qui se lit comme une instruction en est une : `b person "B"` est une déclaration à qui il manque son `=`, tout comme `b person` quand les faits du type sont connus et qu’aucun ne ressemble à `b`. Un fait garde sa place quand on le modifie, et l’impression écrit les faits après `on` et avant les tags et `in`.
- Un fait dont la valeur est un mot ou un nom va avant un `in` de la même ligne, dont la liste de groupes prendrait sinon ses mots pour des groupes : `a = er:attribute "a" key true in g`. Un fait texte termine la liste, comme une ligne de compartiment. Écrit après, c’est une erreur qui le dit (`` `key` is a fact of er:attribute: write it before `in` ``). Sur une ligne, un fait va sur l’en-tête ou sur une ligne à lui, pas après `source` ou `target`, dont les faits vont jusqu’au bout de leur ligne (`` `identifying` is a fact of the line: write it before `source`, or on a line of its own ``). Une modification qui ajoute un fait le place avant le `in`, et la complétion ne propose aucun fait après `in`.
- Un fait texte se lit comme la ligne d’un compartiment (`alternate "AK1"`). Sur un élément, c’est le fait quand le type déclare un fait de ce nom ; sinon la ligne du compartiment quand le type a ce compartiment, le sien ou celui d’une bibliothèque que l’hôte a passée ; sinon un fait quand le type déclare des faits. Ainsi `alternat "AK1"` mal orthographié est un avertissement qui demande `did you mean alternate?` et cite aussi les compartiments du type. Un type d’une bibliothèque que l’analyseur n’a pas reçue (une liaison qui analyse sans les bibliothèques de son hôte) garde la ligne du compartiment. Une ligne n’a pas de compartiments : c’y est donc un fait, sauf si le mot est celui d’un compartiment et pas un fait de la ligne, ce qui est l’erreur disant que les compartiments appartiennent aux éléments. Une bibliothèque ne donne jamais à un type un fait et un compartiment du même nom, en comptant les types sur lesquels il est bâti, et un type du document qui déclare un compartiment portant le nom d’un fait de sa base est un avertissement.
- Les faits ne sont pas un aspect : aucun fait ne peut porter le nom d’une clé de style, d’élément ou de ligne, et une clé de style écrite comme clause (`fill "#fde68a"`, ou `fill` seul) est l’erreur qui conseille une règle de style.
- Un fait s’écrit comme une clause, pas comme une propriété : `prop "trigger" "timer"` sur un type d’une bibliothèque intégrée qui déclare `trigger` est un avertissement qui montre la clause.
- Un fait d’élément nomme un élément de la portée la plus intérieure vers l’extérieur, comme `on`. Renommer l’élément réécrit le fait ; le supprimer le retire du fait. Cela vaut aussi pour une bibliothèque sur disque quand l’hôte passe ses bibliothèques à l’analyseur, comme le font les éditeurs, le serveur de langage, MCP et la CLI.
- L’inspecteur montre les faits dans le champ _Facts_, une clause `name value` par ligne, avec en dessous ce que le type déclare, et, sous le champ _Facts_ d’un élément, une liste déroulante pour chaque fait de son type qui nomme un élément, qui règle la ligne de ce fait : les autres éléments, ou pour l’`of` d’une `c4:instance` les systèmes, conteneurs, bases de données et files (les types dont elle peut être une instance). La complétion après `of` (ou le nom d’un autre fait de ce genre) propose les mêmes éléments.
- Dans le JSON du modèle, `facts` d’un élément ou d’une ligne est une liste de `{ "name", "values", "valueKind" }`, `valueKind` valant `text` ou `element` et absent pour un mot.

## Références

À moins qu’elle ne soit nommée, une relation tire son identifiant de ses extrémités. Les identifiants dérivés suivent l’arête : déplacer une extrémité change l’identifiant et supprimer la première de deux arêtes parallèles transforme `a->b#2` en `a->b`. Une route désigne une ligne par ses extrémités, `route a -> b #2`, jamais par son identifiant dérivé : renommer un élément renomme aussi ses extrémités dans la route, et reconnecter une ligne sur le canevas réécrit les extrémités de sa route. Nommer l’arête, `pay = a -> b`, lui attribue définitivement l’identifiant `pay` : il survit aux changements d’extrémités et d’ordre et `route pay …` continue de s’appliquer (voir [Identifiants des relations](guide/relationships.md#identifiants-des-relations) dans le guide pour savoir quand nommer une arête). Le nom est utilisé tel quel, quel que soit le lieu de déclaration (le chemin de l’élément englobant n’est pas ajouté en préfixe). Il doit être unique parmi les relations, mais peut reprendre le nom d’un élément. Nommer une arête ne décale pas les identifiants dérivés des autres. `print` écrit un identifiant qui est un nom sous la forme `name = …` ; les identifiants qui ne sont pas des noms (issus de JSON, par exemple) ne peuvent pas être écrits et redeviennent des identifiants dérivés.

Une référence à points est résolue de la portée la plus interne vers l’extérieur : dans `shop { … }`, `web` signifie `shop.web`, et `shop.web` fonctionne partout. Les sélecteurs et indications d’une vue sont résolus de même, relativement à la portée de la vue : `view checkout of shop { pin db below web }` et `view checkout of shop { route web -> db … }` sont donc valables. Un port est un enfant : `api.http` désigne le port `http` de `api` comme n’importe quel enfant.

## Diagnostics

L’analyse ne lève jamais d’exception. L’analyseur se remet seul des erreurs de syntaxe : il marque l’instruction non reconnue, puis saute jusqu’à la fin de son bloc ou jusqu’à la prochaine ligne qui y commence une instruction valide. Le reste du fichier est donc toujours traduit en modèle. Une ligne qui commence une instruction de premier niveau (`view v {`, `style …`) à l’intérieur d’un bloc termine ce bloc : une `}` manquante ne coûte donc qu’un message, et le bloc suivant est toujours analysé.

Chaque erreur de syntaxe dit ce que l’analyseur attendait et ce qu’il a trouvé (`Expected an element kind after =, such as container, found "}"`), et cite le texte sauté une seule fois et en entier (`Unexpected text "Handles orders"`). Une ligne reçoit une seule erreur de syntaxe, pour sa première faute. Les habitudes venues d’autres langages reçoivent une indication : deux-points avant un libellé, commentaires `#`, `fill #fff` et `fill:` dans les blocs de style, virgules dans les listes, `person a "A"` au lieu de `a = person "A"`, `technology` au lieu de `classifier`, trait d’union dans un nom, flèches `<-` et `--`, `a -> b -> c`, `a -> b` hors de `model`, titre de vue, `layout layered right` et cadres terminés par `end`.

Les erreurs de modèle proviennent des opérations du noyau et de la résolution des références. Elles sont signalées sur le passage en cause : éléments inconnus (avec l’élément qu’un nom déforme probablement, ou la façon de le déclarer), relations inconnues dans `route` et `connector`, identifiants en double, un port hors d’un élément ou doté d’enfants, l’ancienne clause `port http north` (l’erreur montre l’enfant à écrire et son bloc de style), noms `use` invalides, alias répétés ou alias `tag` ou `relationship`.

Avertissements, pour les lignes qui sans cela ne feraient rien ou feraient autre chose que ce qu’elles disent :

- un type d’élément inconnu (avec le type probablement voulu, ou celui qui dessine une forme employée comme type), un type de bibliothèque dont aucun `use` ne déclare l’alias, et une `shape` qui contredit son type ;
- une clé de style proche d’une clé connue, un mot là où une clé de style attend un nombre, un bloc de style pour un type qu’aucun élément ne porte, un `side` de port qui n’est pas `north`, `south`, `east` ou `west`, et un `side` dans un bloc pour un élément ou un type qui n’est pas un port ;
- `classifier`, `description`, `shape` ou `style` écrits deux fois sur une même déclaration, et `layout`, `theme` ou `notation` deux fois dans une vue (le dernier l’emporte) ;
- la `notation` d’une vue dont aucun `use` ne déclare l’alias, ou une notation que sa bibliothèque n’a pas ;
- un participant qu’une vue de séquence exclut, `autonumber` dans une vue qui ne dessine aucun scénario et, dans une vue qui dessine son scénario sur les blocs, `autonumber` (toujours numéroté là), un `connector` ou une `route`, et chaque message dont une extrémité n’est pas dessinée par la vue ;
- une vue avec portée qui ne peut rien montrer ;
- un élément fermé avec des enfants (un processus prédéfini) dont aucune vue ne dessine l’intérieur (aucune `view … of` lui, ni aucune vue qui nomme une de ses étapes), et une ligne entre une `fc:loop` et une étape à l’intérieur ;
- un second `connector` pour une ligne dans une vue (le dernier l’emporte), une `route` pour une ligne que la vue dessine en connecteurs, un connecteur à l’étiquette vide ou dont l’étiquette sert déjà à des lignes vers d’autres éléments, un connecteur que la vue ne peut pas dessiner, et un connecteur sur une ligne qui aboutit à une ligne (voir [Connecteurs](#connecteurs)) ;
- `shape` ou `description` sur une relation (ignorés).

Les lignes et colonnes sont numérotées à partir de 1 ; les colonnes comptent les unités de code UTF-16, comme dans les éditeurs. `diadraw check file.draw` affiche les diagnostics sous la forme `file:line:column: error|warning: message`.

## Règles de l’aller-retour

1. **Analyse sans perte.** L’arbre conserve les commentaires et les espaces.
2. **Les modifications sémantiques deviennent des retouches du texte.** Un ajout, un renommage ou une reconnexion sur le canevas modifie la plus petite portion de texte nécessaire, au bon endroit. Une reconnexion ne réécrit que l’extrémité déplacée, avec la référence la plus courte qui désigne le nouvel élément depuis la déclaration de la relation, ainsi que chaque `route` de la ligne, écrite avec ses nouvelles extrémités (une relation nommée garde son identifiant et sa `route nom` ; les identifiants dérivés sont recalculés, ce qui peut renuméroter des arêtes parallèles ; voir le [guide d’utilisation](guide/relationships.md#reconnecter-une-ligne)). Modifier les propriétés d’un élément dans l’inspecteur (type, nom, `classifier`, `shape`, `tag`, `description`, `style`, `prop`) ne réécrit que les clauses concernées : une valeur modifiée est remplacée sur place, une valeur effacée est supprimée et une nouvelle valeur est ajoutée après la dernière clause de la déclaration. Ainsi, les commentaires, l’ordre des clauses et le corps de l’élément sont préservés (voir le [guide d’utilisation](guide/element-properties.md)). Le libellé, `classifier`, la flèche, `tag`, `style` et `prop` d’une relation se modifient de la même manière. Un nouveau nom s’inscrit sous la forme `name = ` devant la ligne (le préfixe est supprimé avec le nom) ; chaque `route` de la ligne suit : un nouveau nom devient celui de la route, et une route par un nom retiré est réécrite avec les extrémités de la ligne. Les blocs de style et les thèmes modifiés depuis le canevas suivent la même règle, entrée par entrée : une valeur modifiée est réécrite sur place, l’entrée d’une clé retirée est supprimée, une nouvelle clé est ajoutée à la fin de son bloc, et les nouveaux blocs et instructions de thème sont placés près des déclarations du même type (voir le [guide](guide/styles-and-themes.md)). Les étapes d’un scénario modifiées depuis le panneau Étapes ne changent que les lignes des étapes concernées : une étape modifiée est réécrite sur sa ligne, avec son indentation et son commentaire de fin de ligne ; une nouvelle étape occupe sa propre ligne, et une étape déplacée emporte les commentaires placés au-dessus d’elle. Si le bloc ne met pas chaque étape sur sa propre ligne (par exemple un cadre sur une ligne ou un commentaire de bloc), il est réécrit en entier, sans les commentaires qu’il contient, et l’application le signale (voir le [guide](../../guide/scenario-steps.md)).
3. **Les modifications géométriques deviennent des indications, pas des coordonnées.** Un déplacement écrit `pin`, `align` ou `order`.
4. **Les annotations libres restent dans le texte.** Notes, textes, cadres et légendes appartiennent à la vue (`note`, `text`, `box`, `legend` ; voir [Notes et décorations](#notes-et-décorations)).
5. **Des importateurs, pas une couche de compatibilité.** PlantUML, Mermaid, Structurizr et draw.io sont importés dans le modèle ; leur syntaxe n’est pas analysée nativement.

## Pièges pour les utilisateurs de Structurizr

- **`*` et `**`.** Dans une `view … of shop`, `include *` ne prend que les enfants de la boutique. `include **` ajoute la boutique comme contour autour d’eux et les éléments hors d’elle qui ont une ligne vers ou depuis n’importe quoi à l’intérieur. La seconde étoile désigne les voisins, pas un niveau plus profond.
- **Un système voisin n’est pas un seul bloc.** Structurizr dessine un système voisin d’une vue de conteneurs comme un seul bloc. DiaDraw dessine le voisin qu’atteint la ligne, un conteneur par exemple, dans un contour de son système.
- **`softwareSystem` est `system`.** Les types intégrés sont `person`, `system`, `container` et `component`, avec `database` et `queue` à côté ; la [bibliothèque c4](libraries.md) en ajoute d’autres.
- **`technology` est un classificateur.** `container "API" classifier "Go"` écrit ce que Structurizr appelle la technologie, sur les éléments comme sur les lignes, et un élément peut en avoir plusieurs.
- **Les formes sont des types.** Les styles `cylinder` et `pipe` de Structurizr sont les types `database` et `queue` : `db = database "Orders"` plutôt qu’un style sur un conteneur étiqueté.
- **Les instances héritent de leurs lignes dans la vue.** Une `c4:instance` prend les lignes de ce dont elle est `of`, tracées entre les instances d’un même `c4:environment` ; il n’y a rien à copier, et une ligne écrite entre deux instances est dessinée à la place des lignes reprises.

L’import Structurizr (voir [Architecture](architecture.md#integrations)) écrit tout cela pour vous, avec `include *` et les voisins nommés un par un.

## Questions ouvertes

Les travaux restant à faire sur le DSL et son édition depuis le canevas sont suivis dans le [carnet de tâches](backlog.md#dsl).

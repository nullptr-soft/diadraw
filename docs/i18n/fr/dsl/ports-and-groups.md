# Ports et groupes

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

- `in` nomme un groupe ou plusieurs, chacun de la portée la plus intérieure vers l’extérieur, déclaré avant ou après, sur la même ligne que `in`. Un élément comme une ligne peut l’avoir ; c’est une clause, écrite une fois. Sur une ligne, il s’écrit sur l’en-tête, avant les lignes `source` et `target` (écrit sur la ligne d’une extrémité, il termine les faits de cette extrémité). Après le premier groupe, le mot d’une autre clause ou un fait d’extrémité (`tag`, `source`, `shared` …), une ligne de compartiment ou un fait texte termine la liste ; un fait dont la valeur est un mot ou un nom ne la termine pas, donc les faits vont avant `in` ([Faits des types](libraries-and-facts.md#faits-des-types)). Ainsi un groupe de premier niveau ainsi nommé vient en premier, et un groupe imbriqué s’écrit avec un chemin à `.` (`p.source`), ou vient en premier quand un élément y prend chacun de ces chemins.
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

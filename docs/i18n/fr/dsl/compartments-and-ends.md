# Compartiments, extrémités et `on`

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

## Compartiments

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

Un type du document déclare les siens avec `compartment name` (voir [vos propres types](styles-and-themes.md#vos-propres-types)), après ceux du type sur lequel il repose, et un type de bibliothèque avec `compartments` dans son manifeste (voir [libraries.md](../libraries.md#types-déléments)) :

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
- Un compartiment ne peut pas porter le nom d’une autre clause (`classifier`, `shape`, `tag`, `description`, `style`, `prop`, `multiplicity`, `on`, `source`, `target`), d’un fait d’extrémité (`navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`), d’un mot qui commence une instruction (`group`, `use`, `model`, `view`, `theme`, `kind`), de `compartment` ni d’une clé de style d’élément (`fill`, …, les clés listées sous [Diagrammes à main levée](freeform.md), ainsi que `abstract`, `interface`, `aspect`, `horizontal`, `whiteSpace`, `iconBackground`, `side`), car chacun se lit comme lui-même sur sa propre ligne. Un type qui redéclare un compartiment de sa base reçoit un avertissement.
- Une ligne de relation n’a pas de compartiments : le mot d’un compartiment sur une relation est une erreur.

## `on`

- `on` désigne un élément comme une extrémité de ligne : de la portée la plus intérieure vers l’extérieur, déclaré avant ou après, sur la même ligne que `on`. Il dit à quoi l’élément appartient, pas où il est dessiné : c’est une vue qui le place. Il ne peut désigner ni l’élément lui-même, ni ce qu’il contient, ni un élément qui lui est à son tour rattaché. Supprimer l’élément supprime ce qui lui est rattaché, et le renommer réécrit le `on`. Les lignes des compartiments et `on` appartiennent aux éléments, et `source` et `target` aux lignes ; écrits sur l’autre, ce sont des erreurs.
- L’importateur PlantUML écrit les membres de classe en lignes `attribute` et `method` (ceux d’un objet en `slot`, les valeurs d’une énumération en `literal`), les multiplicités en extrémités, et les stéréotypes comme classificateurs. L’importateur draw.io écrit les lignes d’une boîte de classe (la liste empilée de draw.io avec un membre UML, un séparateur ou un «mot-clé» en en-tête) de la même façon, et son export les réécrit en lignes. Les membres d’un type sans compartiments (`class Dev <<device>> { … }`) sont abandonnés avec une note. La boîte de classe de draw.io a deux sections, donc l’export omet les autres compartiments d’un type (le `parameter` d’une classe, l’`attribute` d’une énumération, le `behavior` d’un état). L’importateur BPMN écrit l’`attachedToRef` d’un événement de bordure comme `on`, et l’export BPMN réécrit `on` en `attachedToRef`.
- `in` est décrit sous [Appartenir à des groupes : `in`](ports-and-groups.md#appartenir-à-des-groupes--in).
- Les clés de propriété qu’elles remplacent (`uml.attributes`, `uml.methods`, `uml.sourceMultiplicity`, `uml.targetMultiplicity`, `bpmn.attachedTo` et `bpmn.attachedToRef`) sont des erreurs qui montrent la clause à écrire.
- De même pour les clés BPMN que les genres et les faits de la bibliothèque bpmn remplacent (`bpmn.type`, `bpmn.loop`, `bpmn.loopType`, `bpmn.eventDefinitions`, `bpmn.parallelMultiple`, `bpmn.isInterrupting`, `bpmn.cancelActivity`, `bpmn.isForCompensation`, `bpmn.triggeredByEvent`, `bpmn.instantiate`, `bpmn.eventGatewayType`, `bpmn.isCollection`, `bpmn.initiatingParticipantRef`, `bpmn.default`, et sur une ligne `bpmn.isDefault`, `bpmn.condition`, `bpmn.associationDirection`) : chaque erreur montre quoi écrire (`loop parallel`, `trigger timer`, `default true`, `condition "approved"`). Le `bpmn.condition` d’un événement conditionnel reste une propriété : c’est ce que nomme le déclencheur de l’événement. Sur un genre de la bibliothèque bpmn qui n’a pas ce fait, l’erreur dit de retirer la clé, sauf le `bpmn.triggeredByEvent "true"` d’un sous-processus ad hoc ou d’une transaction, un attribut BPMN qu’aucun fait ne porte : il est gardé sous la forme `prop "bpmn.attr.triggeredByEvent"`, comme le fait l’import BPMN. Un `bpmn.attr.<name>` gardé est la même erreur là où un fait du genre dit cet attribut sur son type BPMN (l’`isInterrupting` d’un début, le `default` d’une passerelle, l’`associationDirection` d’une association), pour qu’un fait n’ait qu’une écriture, et une erreur là où l’export écrit l’attribut lui-même : depuis la propriété que montre l’erreur (`id` sur tout élément, le `processRef` d’un pool, le `calledElement` d’une activité d’appel, le `dataObjectRef` d’une référence d’objet de données, le `messageRef` d’un flux de messages, sauf si son fait `message` le dit), ou depuis l’élément (`name`, que l’erreur montre comme nom ou comme libellé de la ligne, le `sourceRef` et le `targetRef` d’une ligne, le `categoryValueRef` d’un groupe, aussi sous la forme `prop "bpmn.<name>"`). Le `prop "bpmn.messageRef"` d’un flux de messages à côté de son fait `message` est aussi une erreur. Un attribut du schéma BPMN (`implementation`, `messageRef`, `startQuantity`…) que l’export réécrit depuis `prop "bpmn.<name>"` n’a que cette écriture, comme l’import l’écrit (le `prop "bpmn.messageRef"` d’une tâche d’envoi), et son `bpmn.attr.<name>` est une erreur qui la montre. L’attribut d’un éditeur, celui dont la clé est retirée et celui que l’export lit pour autre chose (le `messageRef` d’un événement, celui de sa définition de message ; `isExecutable`, celui du processus d’un pool) restent `bpmn.attr.<name>`, comme l’import les garde. Une association de données n’a pas de nom en BPMN, donc son libellé n’est pas écrit. Ces règles valent aussi pour les éléments de genres qui ne viennent d’aucune bibliothèque, selon le type BPMN que l’export leur donne (un `group` et un genre déclaré sur lui sont un groupe), sans les règles des faits. Le type d’une ligne simple vient de ses extrémités à l’export, donc son `name`, sous ses deux écritures, est seulement retiré. Le `prop "bpmn.isExecutable"` sans préfixe hors d’un pool, et le `prop "bpmn.messageRef"` d’un événement sans déclencheur message, sont des erreurs qui montrent l’écriture gardée (un déclencheur message est `trigger message`, ou un `trigger multiple` ou `parallelmultiple` dont le `bpmn.triggers` cite message ou ne cite rien), ou `trigger message` pour un événement d’un genre bpmn qui n’écrit aucun déclencheur.

## Des lignes sur des lignes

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

## Les extrémités d’une ligne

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
- `uml:associates`, de la bibliothèque uml, est une association, dessinée comme une ligne simple. `uml:composes` et `uml:aggregates` sont des associations dont l’extrémité source est préréglée à `composite` ou `shared` : `a -[uml:composes]-> b` dit ce que dit `a -[uml:associates]-> b source composite`. Les faits propres d’une ligne passent devant ceux de son type, avec un avertissement quand l’un contredit le type d’une bibliothèque intégrée (`-[uml:composes]-> … source shared`), et une bibliothèque déclare les extrémités que préréglent ses types dans le champ `ends` de son manifeste (voir [bibliothèques](../libraries.md#the-manifest)).
- `<->` dessine une pointe à chaque extrémité et ne dit rien des extrémités ; sur une association, `navigable` dit quelle extrémité l’autre atteint.
- `print` écrit chaque extrémité qui dit quelque chose sur une ligne à elle sous l’en-tête de la ligne, ses faits dans l’ordre du tableau.
- L’ancien `multiplicity "src" "tgt"` sur une ligne est une erreur qui montre les extrémités à écrire (`source multiplicity "1" target multiplicity "*"`) ; ses valeurs sont encore lues, si bien que le dessin reste le temps de corriger le fichier. Une extrémité changée dans l’inspecteur écrit les deux extrémités à sa place.
- L’importateur draw.io lit une ligne comme une `uml:associates` avec extrémités quand elle a un losange ou une croix à une extrémité, ou une multiplicité dans une étiquette à l’une de ses extrémités et aucune pointe sauf une ouverte (les étapes numérotées sur les flèches d’un organigramme restent des étiquettes). Un losange plein est `composite`, un vide `shared`, une croix `not navigable`, une pointe ouverte `navigable`, et une étiquette à l’extrémité, y compris celle de la ligne elle-même telle que la placent les modèles UML de draw.io, est sa multiplicité, sinon son rôle. Les pointes que lisent les extrémités sont alors à elles de les dire, si bien que le style propre de la ligne ne garde que celles qu’aucune extrémité ne lit (une pointe classique, par exemple, écrite là où draw.io la dessine par défaut). Une extrémité qui dit ensuite sa navigabilité ou son agrégation là où ce style fixe encore une autre pointe, ou un remplissage, donne un avertissement, car le style propre de la ligne l’emporte. L’export draw.io réécrit les extrémités en pointes de flèche, par-dessus le style draw.io d’une ligne importée, et en étiquettes aux extrémités.
- L’importateur PlantUML lit de même les associations d’un diagramme de classes : `*--`, `o--`, `x--`, ainsi que `-->` et `--` entre boîtes de classe (classes, objets, types de données, énumérations, signaux et stéréotypes) ou avec une multiplicité, sont des `uml:associates` avec extrémités.
- Sur une page de la palette Entity Relation de draw.io, l’importateur lit plutôt les pattes de corbeau (`ERmandOne`, `ERone`, `ERzeroToOne`, `ERoneToMany`, `ERzeroToMany`, `ERmany`) et les étiquettes d’extrémité de Chen (`1`, `N`, `M`, `(1,1)`) comme les multiplicités de lignes `er:relates` et `er:participates` (voir [bibliothèques](../libraries.md#bibliothèques-intégrées)) ; l’export n’écrit pas d’étiquette pour une multiplicité que sa patte de corbeau dessine déjà, et redessine la patte de corbeau d’une extrémité modifiée depuis.

# Styles et thèmes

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
- Sélecteurs : `*` (tous les éléments), un type (`container`), l’identifiant d’un élément (`shop.db`), `tag "…"`, un type ou un élément et une étiquette (`container tag "legacy"`), `relationship`, un type de relation après lui (`relationship async`, `relationship uml:inherits`), et `relationship` ou un type de relation avec une étiquette (`relationship async tag "legacy"`). Dans un sélecteur, `relationship` et `tag` sont des mots-clés ; aucun type, élément, ligne, scénario ni alias de bibliothèque ne peut donc porter l’un de ces deux noms, et `include` et `exclude` lisent `tag` de la même façon. Un mot veut dire une seule chose, car le nom d’un type n’est pas un identifiant (voir [Sémantique](semantics.md)) : le nom d’un type choisit ce type et tous les types construits sur lui (`style container` atteint `kind store = container`, `style bpmn:task` les tâches utilisateur), et tout autre nom choisit l’élément, la ligne ou le scénario qui le porte. Renommer l’élément renomme le sélecteur. Un renommage que l’annulation ne pourrait pas défaire est refusé : vers le nom d’un bloc qu’aucun élément n’utilise comme type, ou vers un type utilisé alors qu’un bloc nomme l’élément. Les `include` et `exclude` d’une vue acceptent les mêmes sélecteurs d’éléments (voir [Vues et sélecteurs](views-and-scenarios.md#vues-et-sélecteurs)). Un type qui n’est ni intégré, ni fourni par une bibliothèque utilisée, ni porté par aucun élément donne un avertissement, car le bloc ne s’applique à rien.
- Chaque ligne d’un bloc a la forme `key value`. Les clés sont celles du style local `style "…"` (voir ci-dessus ; les clés inconnues sont conservées). La valeur est une chaîne, un nombre, un mot ou un nom à points ; `true` et `false` sont enregistrés sous la forme `1` et `0`, comme dans draw.io.
- `shape` dans un bloc d’élément donne la forme que donne une clause `shape` : une forme de base ou `alias:shape` (`style container { shape cylinder }`). La `shape` propre à l’élément l’emporte, et elle l’emporte sur celle de son type. Elle est ignorée, avec un avertissement, dans un bloc `relationship`.
- Par priorité croissante : le thème, l’apparence d’un type déclaré, les blocs `*`, les blocs de type, les blocs d’étiquette, les blocs combinant type et étiquette, les blocs qui nomment l’élément, puis ceux qui ont aussi une étiquette (à priorité égale, le dernier l’emporte), puis le `style "…"` propre d’un import draw.io. Pour un objet importé de draw.io, les rangs à partir des blocs d’étiquette forment son propre style draw.io. La `notation` d’une vue change l’apparence d’un type de bibliothèque dans cette vue, au rang de l’apparence d’un type : au-dessus du thème, sous tous les blocs de style. Une `c4:instance` dessinée comme un autre élément reçoit le style de cet élément, puis celui de ses propres blocs à partir du rang du type (un type déclaré sur elle d’abord, donc au-dessus des blocs `*`). Pour une relation : le thème, les blocs `relationship`, le dessin de son type, dans la notation de la vue si elle en a une (un bloc pour tous les traits laisse donc intact le triangle d’un héritage), les blocs de type, d’étiquette, de type et d’étiquette, les blocs qui nomment le trait, puis le `style "…"` propre d’un import draw.io.
- Un bloc `style` ne modifie que ce qu’il définit : l’élément conserve les autres couleurs du thème et son libellé en gras. Pour les valeurs omises, le style propre d’un objet importé (ses blocs d’étiquette, ses blocs de type et d’étiquette, les blocs qui le nomment et son `style "…"`) utilise toujours l’apparence de draw.io (fond blanc, contour noir). Pour un type doté d’enfants, les blocs modifient le cadre (`fill`, `stroke`, `strokeWidth`, `dashed`, `rounded`, `fontColor`) ; les coins d’un cadre sont arrondis sauf si `rounded` vaut `false`, ou si le type dessine une icône dans le coin et que `rounded` n’est pas défini.
- `style` et `theme` sont des instructions de premier niveau ; `theme` peut aussi figurer dans une vue. Dans `model { … }`, ces mots restent des noms ordinaires et `style "…"` sur un objet importé de draw.io est son propre style.
- `print` écrit d’abord les déclarations de thèmes, puis le thème choisi, puis les blocs dans l’ordre, avec une paire `key value` par ligne.

## Vos propres thèmes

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
- Les bibliothèques fournissent aussi des thèmes (voir [Bibliothèques](../libraries.md#le-manifeste)) : avec `use "acme-brand@^1" as acme`, `theme acme:corporate` en sélectionne un et `theme mine extends acme:corporate { … }` en dérive un autre.
- Les clés inconnues, les cibles `extends` inconnues, les noms répétés ou réservés aux thèmes intégrés et les cycles de `extends` sont signalés. Si un thème ne peut être résolu, le rendu utilise `default`.

## Vos propres types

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
- `compartment name` déclare un compartiment que ses éléments dessinent, dans l’ordre écrit, après ceux de sa base (voir [compartiments](compartments-and-ends.md#compartiments)). Ses éléments y ajoutent des lignes par son nom : `compartment risk` permet d’écrire `req = requirement "Login" risk "high"`. Un élément qui a des lignes de compartiment indique ses classificateurs au-dessus de son nom, comme une classe ; sur un type de bibliothèque qui dessine son libellé sous le nom ([`kindLabel`](../libraries.md#types-déléments)), il ne dessine donc plus ce libellé. Un type dessiné en `table` ou en `row` ne prend aucune ligne de compartiment (ses lignes sont des éléments à l’intérieur) : un compartiment sur lui est un avertissement, et une ligne dedans une erreur.
- Les autres clés sont celles d’un bloc de style. Elles sont dessinées par-dessus le thème (y compris un `style phase { … }` du thème), et les blocs de style du document par-dessus elles. Les clés d’un type l’emportent sur celles de sa base.
- Un type est construit sur sa base : un bloc de style ou un sélecteur pour un type choisit donc aussi les types construits sur lui. `style process { … }` et `include process` atteignent les phases. De deux blocs pour des types d’une même chaîne, celui du type le plus proche l’emporte : `style phase` sur `style process`.
- `print` écrit les déclarations après les thèmes et avant les blocs de style. Les noms intégrés, les noms en double, les bases qui ne sont pas des types et les types qui sont une sorte d’eux-mêmes sont signalés.

## Types de relations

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
- La bibliothèque uml a `associates`, `connects`, `inherits`, `realizes`, `substitutes`, `binds`, `composes`, `aggregates`, `depends`, `requires`, `provides`, `imports`, `merges`, `applies`, `deploys`, `manifests`, `flows`, `extension`, `extends`, `includes`, `annotates`, `transition`, `controlflow`, `objectflow` et `interrupts` ; la bibliothèque bpmn a `messageflow`, `association`, `dataassociation` et `conversationlink` ; la bibliothèque flowchart a `transport`, `link`, `deferred`, `jump` et `annotates`. Les bibliothèques déclarent les leurs sous `relationships` dans leur manifeste (voir [bibliothèques](../libraries.md#le-manifeste)).
- Les dépendances à mot-clé de la bibliothèque uml écrivent leur mot-clé sur la ligne : `-[uml:imports]->` dessine «import», comme `-[uml:includes]->` dessine «include» et `-[uml:deploys]->` «deploy». Un `classifier` sur la ligne suit le mot-clé (`-[uml:merges]-> classifier "deep"` dessine «merge, deep») ; un autre mot-clé s’écrit comme un `uml:depends` avec ce classificateur, si bien qu’un import privé est `-[uml:depends]-> classifier "access"`. Un arc d’interruption (`uml:interrupts`) porte un éclair en son milieu.
- `kind nom = relationship { … }` déclare un type de relation propre ; `kind nom = async`, `= uml:depends` ou `= weak` s’appuie sur un autre. Les clés sont celles d’un bloc de style `relationship`, tracées par-dessus le dessin de la base. Un type de relation n’a pas de `shape`.
- Un bloc de style pour un type de relation commence par `relationship` (`style relationship uml:inherits { … }`), et le bloc d’un type atteint les types construits sur lui : `style relationship async` restyle aussi `ping`, sous le bloc propre de `ping`. Le simple `style async` est une erreur qui montre cette écriture, et un type de relation d’une bibliothèque que celle-ci n’a pas est un avertissement qui nomme le plus proche. Le nom d’une ligne reste un sélecteur simple (`style calls { … }`).
- Un type inconnu donne un avertissement, de même qu’un type d’élément dans une flèche ou un type de relation sur un élément. Un type de bibliothèque que sa bibliothèque n’a pas donne un avertissement une fois la bibliothèque résolue.
- Les étiquettes restent des libellés libres : elles ne tiennent plus lieu de sens pour un trait.
- `print` écrit `->>` pour `async`, `-[type]->` pour les autres types et `->` sans type.

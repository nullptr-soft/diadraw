# Identifiants et noms des relations

Chaque relation a un identifiant. Vous ne le voyez jamais sur le diagramme, mais d’autres parties de DiaDraw s’en servent pour désigner une ligne précise. Une ligne que vous nommez garde son identifiant quand ses extrémités changent, et cette page dit quand cela compte.

| Ce qui utilise l’identifiant     | Comment                                                                                                                                                |
| -------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Le tracé fait à la main          | Un `route` dans la vue garde la forme de la ligne et désigne la ligne                                                                                  |
| Les modifications sur le canevas | Sélectionner une ligne, changer son libellé et la supprimer passent par son identifiant, tout comme les changements que le canevas écrit dans le texte |
| Le SVG exporté                   | Chaque ligne est dessinée comme un groupe qui porte son identifiant                                                                                    |
| Les relectures                   | Avec un identifiant stable, une comparaison montre qu’une ligne va maintenant ailleurs, et non qu’une ligne a été retirée et une autre ajoutée         |

Un `route` s’écrit quand vous [faites glisser les points de pli d’une ligne](fixed-views.md#plier-des-lignes) sur le canevas, ou importez un diagramme draw.io. Il désigne la ligne par son nom (`route calls via …`) ou sinon par ses extrémités (`route web -> db via …`), comme `pin` désigne des éléments : voir [Les tracés par nom](#les-tracés-par-nom).

Dans le SVG exporté, une page web, un test ou une feuille de style peut trouver la ligne par son identifiant, par exemple pour mettre en évidence `[data-id="checkout"]` :

```html
<g class="dd-edge" data-id="checkout">…</g>
```

## Les identifiants dérivés

Si vous ne la nommez pas, l’identifiant d’une relation vient de ses extrémités :

| Vous écrivez                            | Son identifiant                           |
| --------------------------------------- | ----------------------------------------- |
| `web -> db`                             | `web->db`                                 |
| `web -> api.http`                       | `web->api.http`                           |
| `web -> db` dans `shop { … }`           | `shop.web->shop.db`                       |
| Une deuxième ligne entre les deux mêmes | `web->db#2`, puis `#3`, et ainsi de suite |

C’est pratique, mais l’identifiant suit les extrémités. Il change quand vous :

- **rebranchez la ligne** : `web -> legacy` devient `web -> api`, et son identifiant passe donc de `web->legacy` à `web->api` ;
- **supprimez une ligne parallèle qui la précède** : avec deux lignes `order -> billing`, supprimer la première renumérote la seconde de `order->billing#2` en `order->billing`.

Un `route` désigne une ligne sans nom par ses extrémités, jamais par cet identifiant, et seulement quand aucune autre ligne ne joint les mêmes extrémités. Une ligne parmi plusieurs parallèles se trace par son nom (voir [Les tracés par nom](#les-tracés-par-nom)). Modifier le texte ne fait donc jamais passer un tracé à une autre ligne.

Ce qui trouve la ligne par son identifiant depuis l’extérieur du fichier, comme dans un SVG exporté, voit le nouvel identifiant.

## Les relations nommées

Mettez un nom et `=` devant une relation pour lui donner un identifiant à elle :

```
model {
  web    = container "Web"
  api    = container "API"
  legacy = container "Legacy API"

  calls = web -> legacy "REST" classifier "HTTPS"
}

view main {
  route calls via 200, 80
}
```

L’identifiant est maintenant `calls`, définitivement. Changez la ligne en `calls = web -> api` et le tracé s’applique toujours.

Vous pouvez aussi nommer une ligne depuis le canevas. Sélectionnez-la et tapez le nom dans **Name**, sous **Advanced** dans Properties, ce qui met ses tracés à jour pour vous. Voir [nommer une relation dans Properties](relationship-properties.md#nommer-une-relation).

Des lignes avec et sans nom peuvent se côtoyer :

```
order -> billing "charge"
refund = order ->> billing "refund"
order -> billing "audit"
```

Celles-ci ont les identifiants `order->billing`, `refund` et `order->billing#2`. Nommer une ligne ne renumérote pas les autres.

### Les règles des noms

| Règle                                        | En pratique                                                                           |
| -------------------------------------------- | ------------------------------------------------------------------------------------- |
| Un nom est un identifiant                    | Des lettres, des chiffres et `_`, sans commencer par un chiffre                       |
| Il est utilisé exactement comme il est écrit | `writes = web -> db` dans `shop { … }` a l’identifiant `writes`, et non `shop.writes` |
| Il est unique parmi les relations            | Un second `x = …` est une erreur                                                      |
| Ce n’est pas l’identifiant d’un élément      | `web = …` est une erreur là où un élément du niveau supérieur est `web`               |
| Ce n’est pas le nom d’un type                | `port`, `queue` ou `group` ne peut pas nommer une ligne                               |
| Les autres mots du langage conviennent       | `layout` ou `view` le peut : la flèche dit à DiaDraw qu’il s’agit d’une relation      |

Un nom peut répéter celui d’un élément à l’intérieur d’un conteneur, comme `enrol` à côté de `shop.enrol`. Dans ce conteneur, le nom désigne alors l’élément : voir [Quand un élément porte ce nom](reconnecting-lines.md#quand-un-élément-porte-ce-nom).

## Les tracés par nom

Un `route` peut désigner sa ligne de deux façons :

```
model {
  shop = system {
    web = container
    db  = database
    api = container
    web -> db "reads"
    web -> api "authenticate"
    submit = web -> api "submit"
  }
}

view main of shop {
  layout fixed
  route web -> db via 200, 80        // the one line from web to db
  route submit via 240, 160          // one of the lines from web to api, by its name
}
```

Les extrémités se lisent dans la portée de la vue, comme dans toute autre indication : `web` dans `view … of shop` est donc `shop.web`. Des extrémités ne désignent une ligne que si aucune autre ne les joint. Chaque ligne de `web` à `db` compte, nommée ou non, et une ligne `<->` compte dans les deux sens.

| Vous écrivez                                       | Ce que vous obtenez                                                              |
| -------------------------------------------------- | -------------------------------------------------------------------------------- |
| `route web -> api`, quand deux lignes les joignent | Une erreur qui vous demande de nommer la ligne voulue et de la tracer par ce nom |
| `route web -> api #2`                              | Une erreur aussi : les lignes ont des noms, pas des numéros                      |
| `route "web->db"`, l’identifiant entre guillemets  | Une erreur qui montre le tracé à écrire. C’était l’ancienne écriture             |
| Un tracé dont la ligne est introuvable             | Une erreur qui le dit, ou qui dit que la ligne va dans l’autre sens              |

Un numéro ne resterait pas avec sa ligne. La deuxième ligne en deviendrait une autre dès qu’on supprimerait une ligne avant elle, et le tracé passerait à celle-ci sans rien dire. Les lignes auxquelles rien ne se réfère n’ont pas besoin de nom.

Renommer un élément renomme aussi ses extrémités dans le tracé, et faire glisser des points de pli sur le canevas garde le début du tracé tel que vous l’avez écrit.

### Ce qu’écrivent le canevas et les importations

Le canevas, `format` et les importations écrivent le nom d’une ligne quand elle en a un, et ses extrémités sinon.

Quand vous faites glisser les points de pli d’une ligne sans nom qui partage ses extrémités avec une autre, le canevas la nomme d’abord. Le nom vient de son libellé (`authenticate = web -> api "authenticate"`) ou sinon de ses extrémités (`web_api`), et le canevas écrit `route authenticate`.

Une importation fait de même pour les lignes parallèles qu’elle trace. Un `connector` désigne sa ligne de la même façon.

## Quand nommer une relation

Nommez une relation quand quelque chose en dehors de la ligne en dépend :

- c’est l’une de plusieurs lignes entre les deux mêmes éléments et un `route` ou un `connector` s’y réfère (DiaDraw exige alors le nom) ;
- une autre ligne s’y termine, ou un élément s’y rattache par `on` (le nom est alors exigé aussi) ;
- vous l’avez tracée à la main, ou comptez le faire ;
- vous pensez la rebrancher quand la conception changera, par exemple pendant la migration d’un service vers un autre ;
- une page, un test ou une feuille de style s’y réfère à travers le SVG exporté.

Si rien de cela ne s’applique, laissez-la sans nom : l’identifiant dérivé suffit, et le texte reste plus court.

## Ce que le rebranchement fait aux identifiants

Quand vous [rebranchez une ligne](reconnecting-lines.md) sur le canevas :

| La ligne                                                   | Ce qui se passe                                                                         |
| ---------------------------------------------------------- | --------------------------------------------------------------------------------------- |
| A un nom                                                   | Elle le garde : `calls = web -> legacy` devient `calls = web -> api`                    |
| N’a pas de nom                                             | Elle prend l’identifiant de ses nouvelles extrémités : `web->legacy` devient `web->api` |
| Est tracée par ses extrémités et gagne une ligne parallèle | Elle prend un nom, et son tracé est réécrit avec ce nom                                 |
| Dans tous les cas                                          | Elle reste sélectionnée, sous son nouvel identifiant                                    |

Le `route calls …` d’une ligne nommée s’applique toujours. Le `route web -> legacy …` d’une ligne sans nom est réécrit en `route web -> api …` : les points de pli restent donc avec la ligne.

Une ligne gagne une parallèle quand une autre est déplacée sur ses extrémités. Si elle était tracée par ses extrémités, comme dans `route order -> billing`, ce tracé ne désignerait alors ni l’une ni l’autre.

La ligne qui a un tracé reçoit donc un nom, `charge = order -> billing "charge"`, et son tracé devient `route charge`. Le tracé ne se retrouve jamais sur l’autre ligne.

### Ce qui reste et ce qui disparaît

Un tracé garde ses points de pli quand sa ligne est rebranchée. Ils étaient dessinés pour les anciennes extrémités : la ligne peut donc maintenant faire un détour. Faites de nouveau glisser les points de pli, ou supprimez la ligne `route` de la vue pour laisser la disposition la tracer.

Quand un tracé d’une [vue fixe](fixed-views.md) dit aussi où l’extrémité déplacée touche son bloc (`from` ou `to`), cette partie disparaît : c’était une place sur le bloc que l’extrémité a quitté.

Les tracés sont le seul endroit où votre texte désigne une ligne sans nom : ils sont donc la seule chose réécrite. Une page, un test ou une feuille de style qui trouve la ligne dans le SVG exporté par `data-id` est en dehors du fichier et n’est pas mis à jour. Nommez la ligne si quelque chose de ce genre en dépend.

## Les identifiants qui ne peuvent pas s’écrire comme des noms

Un modèle peut aussi être chargé depuis du JSON ou construit par un programme, et les identifiants de ses relations peuvent ne pas être des noms valides (`edge-1`, par exemple). Quand un tel modèle est écrit sous forme de texte, ces lignes s’écrivent sans nom : relire le texte leur donne donc des identifiants dérivés.

## Voir aussi

- [Relations](relationships.md) pour les flèches, les ports et les connecteurs.
- [Rebrancher des lignes](reconnecting-lines.md) pour déplacer l’extrémité d’une ligne sur le canevas.
- [Référence du DSL : sémantique](../dsl/semantics.md) pour les règles exactes.
- [Tracés](../dsl/routes.md) pour `route`, et [Diagrammes libres](../dsl/freeform.md) pour les autres indications de disposition.
- [Dessiner à la main dans les vues fixes](fixed-views.md) pour plier des lignes sur le canevas.

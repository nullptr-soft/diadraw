# Relations

Une relation est une ligne entre deux éléments : appel, flux de données ou dépendance. Comme les éléments, les relations sont déclarées une seule fois dans le bloc `model` ; chaque vue montrant leurs deux extrémités les dessine.

```
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db  = container "Orders DB"
    web -> db "writes" classifier "SQL"
  }
  customer -> shop.web "places order"
}
```

## Flèches

| Flèche              | Rendu                                | Usage courant                   |
| ------------------- | ------------------------------------ | ------------------------------- |
| `->`                | trait continu, une pointe            | appel, requête, dépendance      |
| `->>`               | trait en tirets (le type `async`)    | flux asynchrone                 |
| `<->`               | pointes aux deux extrémités          | échange bidirectionnel          |
| `-[uml:inherits]->` | dans la notation du type de relation | ce que le trait signifie en UML |

Le type dans `-[…]->` dit ce que signifie le trait et apporte sa notation : `inherits` de la bibliothèque uml trace un triangle creux, `composes` un losange plein. `->>` est le raccourci de `-[async]->`, et `<-[type]->` a des pointes aux deux extrémités. Voir [Types de relations](../dsl/styles-and-themes.md#types-de-relations). Dans le modèle, `-->` est une erreur : écrivez `->>` pour un flux asynchrone ou `->` pour une flèche simple. Dans un scénario, `-->` est une réponse (voir [Scénarios](../dsl/views-and-scenarios.md#scénarios)).

Après la cible viennent un libellé facultatif et, comme pour les éléments, les clauses `classifier`, `tag`, `style` et `prop` que vous souhaitez. Le diagramme affiche le libellé et les classificateurs sur la ligne.

## Extrémités et styles de trait

La flèche donne à la ligne son apparence habituelle. Pour obtenir une flèche ouverte, un losange, des extrémités en patte d’oie, un trait pointillé, double ou courbe, donnez un style à la relation. Voir [Extrémités et styles de trait](line-styles.md).

## Éléments aux extrémités et ports

Chaque extrémité est un élément, désigné comme vous le feriez depuis le lieu de déclaration de la relation : `web` dans `shop { … }`, `shop.web` partout. Un port est un enfant de type `port` (`api = container { http = port }`) : `api.http` rattache donc la ligne à ce port, un petit carré sur le bord de `api`. Un bloc de style le place sur un côté : `style api.http { side north }` (voir [Ports](../dsl/ports-and-groups.md#ports)).

Pour ajouter un port depuis le canevas, sélectionnez l’élément et choisissez **Édition > Ajouter un port** (dans l’application web, **Port on selected** dans l’onglet **Edit** du ruban). Le nouveau port est écrit dans le corps de l’élément (`port1 = port "New port"`) et sélectionné, pour que l’inspecteur puisse le renommer. Un port ne contient rien : un port ne peut donc pas en recevoir un. L’éditeur de styles d’un port a un **Côté** : le côté de son propriétaire où il se place, ou **D’après sa ligne** pour laisser sa première ligne décider (le côté ouest s’il n’en a pas).

## Reconnecter une ligne

Pour rattacher une ligne à un autre élément ou à un port, cliquez sur la ligne pour la sélectionner. Un petit cercle apparaît à chaque extrémité. Faites-en glisser un sur un autre élément ou un port et relâchez : pendant le déplacement, l’élément ou le port sous le pointeur est mis en évidence. Si vous relâchez dans le vide ou sur un élément déjà touché par la ligne, rien ne change.

Le texte ne change qu’à l’endroit où cette extrémité est écrite :

```
web -> legacy "REST" classifier "HTTPS"  // being migrated
```

devient, après déplacement de la pointe de Legacy API vers API :

```
web -> api "REST" classifier "HTTPS"  // being migrated
```

Le libellé, `classifier`, les étiquettes, les commentaires et la flèche restent intacts. La nouvelle extrémité est écrite sous la forme la plus courte qui désigne l’élément depuis la déclaration de la ligne : `api` dans `shop { … }`, `shop.api` à l’extérieur. Dans les rares cas où aucun nom ne convient (dans `shop`, un `db` de premier niveau est masqué par `shop.db`), le fichier est plutôt reformaté et la ligne d’état le signale.

À savoir :

- **Ports.** Déposer une extrémité sur un port (`api.http`), ou à quelques pixels de lui, rattache la ligne à ce port ; ailleurs sur `api`, elle se rattache à `api` lui-même. Une extrémité sur un port passe de la même façon à un autre port du même élément. La déposer sur l’élément du port conserve le port : pour détacher la ligne du port, modifiez le texte.
- **Les conteneurs comptent aussi.** Déposer la ligne sur le cadre d’un conteneur, à l’écart de ses éléments internes, la relie au conteneur.
- **Pas de boucle sur soi-même.** Vous ne pouvez pas déposer une extrémité sur l’élément qui porte l’autre, ni sur l’un de ses ports.
- **Les lignes dessinées implicitement par une vue ne peuvent pas être reconnectées.** Quand une vue masque un élément, elle rattache ses lignes au plus proche ancêtre visible (relation implicite). Ces lignes n’existent pas sous cette forme dans le texte et n’ont donc pas de poignées. Reconnectez la vraie ligne dans une vue qui montre ses deux extrémités, ou dans le texte.
- **Annuler** (⌘Z ou Ctrl+Z) remet l’extrémité en place dans le texte et sur le canevas, comme pour toute autre modification du canevas.

Le sort de l’identifiant de la ligne et de ce qui le référence dépend de la présence d’un nom. La section suivante explique les identifiants, puis détaille [l’effet de la reconnexion sur les identifiants](#effet-de-la-reconnexion-sur-les-identifiants).

## Dessiner une ligne en connecteurs

Une ligne longue, ou qui traverse tout le diagramme, peut être dessinée à la place comme une paire de petits cercles étiquetés : l’un à la source, où entre une courte ligne, l’autre à la cible, d’où en sort une. Sélectionnez la ligne et choisissez **Édition > Dessiner en connecteurs…** (dans l’application web, **Connectors…** dans l’onglet **Edit** du ruban). Tapez l’étiquette que partagent les deux cercles, par exemple `A` ; la boîte de dialogue en propose une qu’aucun autre connecteur de la vue n’a. La vue reçoit `connector "A" a -> b`, et la `route` que la ligne y avait disparaît, car les connecteurs n’ont pas de points de pliage. Choisir à nouveau la commande change l’étiquette. **Édition > Dessiner en ligne** (dans l’application web, une étiquette vide) la redessine comme une seule ligne.

Les connecteurs appartiennent à la vue : la ligne reste telle quelle dans le modèle et dans toutes les autres vues. Une vue de séquence dessine des étapes, pas des lignes, donc aucun connecteur. Voir [Connecteurs](../dsl/decorations-and-connectors.md#connecteurs).

## Identifiants des relations

Chaque relation possède un identifiant. Il n’apparaît pas sur le diagramme, mais d’autres parties de DiaDraw l’utilisent pour désigner une ligne précise :

- **Tracé manuel.** Lorsque vous [déplacez les points de passage d’une ligne](fixed-views.md#infléchir-les-lignes) sur le canevas ou importez un diagramme draw.io, son tracé est enregistré dans la vue sous la forme d’une `route`, qui désigne la ligne par son nom (`route calls via …`) ou, à défaut, par ses extrémités (`route web -> db via …`), comme `pin` désigne les éléments (voir [Router par nom](#router-par-nom)).
- **Modifications sur le canevas.** La sélection, la modification du libellé et la suppression d’une ligne utilisent son identifiant, tout comme les petites retouches que le canevas écrit dans votre fichier.
- **SVG exporté.** Chaque ligne est dessinée sous la forme `<g class="dd-edge" data-id="<id>">` ; une page web, un test ou une feuille de style peuvent ainsi la retrouver, par exemple pour mettre en évidence `[data-id="checkout"]`.
- **Relecture.** Avec un identifiant stable, une comparaison montre que « cette ligne pointe désormais ailleurs », plutôt qu’une ligne supprimée et une autre ajoutée.

### Identifiants dérivés

Sans nom explicite, la relation tire son identifiant de ses extrémités : `web -> db` donne `web->db`, `web -> api.http` donne `web->api.http` et une deuxième ligne entre les mêmes éléments prend `web->db#2`, puis `#3`, etc.

C’est pratique, mais l’identifiant suit les extrémités. Il change lorsque vous :

- **reconnectez la ligne** : `web -> legacy` devient `web -> api` ; son identifiant passe de `web->legacy` à `web->api` ;
- **supprimez une ligne parallèle antérieure** : avec `order -> billing` et un second `order -> billing`, supprimer le premier renumérote le second de `order->billing#2` en `order->billing`.

Une `route` désigne une ligne sans nom par ses extrémités, pas par cet identifiant : modifier le texte la conserve tant que les extrémités et l’ordre des lignes restent les mêmes. Ce qui retrouve la ligne par son identifiant depuis l’extérieur du fichier, comme le SVG exporté, voit le nouvel identifiant.

### Relations nommées

Faites précéder une relation d’un nom et de `=` pour lui donner son propre identifiant :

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

L’identifiant est maintenant `calls` pour de bon. Modifiez la ligne en `calls = web -> api` : le tracé s’applique toujours. Vous pouvez aussi nommer une ligne depuis le canevas : sélectionnez-la et saisissez son nom dans le champ Name de l’inspecteur, qui met ses routes à jour (voir [Nommer une relation depuis l’inspecteur](element-properties.md#nommer-une-relation-depuis-linspecteur)). Des lignes nommées et sans nom peuvent coexister :

```
order -> billing "charge"
refund = order ->> billing "refund"
order -> billing "audit"
```

Leurs identifiants sont `order->billing`, `refund` et `order->billing#2`. Nommer une ligne ne renumérote pas les autres dans cet exemple.

Règles applicables aux noms :

- Un nom est un identifiant (lettres, chiffres et `_`, sans chiffre initial).
- Il est utilisé tel quel, même à l’intérieur d’un élément : `writes = web -> db` dans `shop { … }` a pour identifiant `writes` et non `shop.writes`.
- Il doit être unique parmi les relations ; un second `x = …` est une erreur. Il peut reprendre le nom d’un élément, car les éléments et les relations ont des identifiants distincts.
- Des mots comme `group` ou `layout` conviennent comme noms ; la flèche indique à DiaDraw que la ligne est une relation. Le nom d’un type, comme `port` ou `queue`, ne convient pas.

### Router par nom

Une `route` peut désigner sa ligne de deux façons :

```
view main of shop {
  layout fixed
  route web -> db via 200, 80        // the line from web to db
  route web -> db #2 via 220, 120    // the second line from web to db
  route calls via 240, 160           // a named relationship
}
```

Les extrémités sont résolues dans la portée de la vue, comme toute autre indication : `web` dans `view … of shop` est donc `shop.web`. `#2` compte les lignes de `web` vers `db` dans l’ordre de déclaration, lignes nommées comprises, et une ligne `<->` compte dans les deux sens. Renommer un élément renomme aussi ses extrémités dans la route, et déplacer les points de passage sur le canevas garde la tête de la route telle que vous l’avez écrite. Une ligne que la route ne trouve pas est une erreur qui indique combien de lignes existent, ou que la ligne va dans l’autre sens. Le canevas écrit le nom d’une ligne quand elle en a un, sinon ses extrémités. L’identifiant entre guillemets, `route "web->db"`, était l’ancienne écriture : c’est une erreur qui indique la route à écrire.

### Quand nommer une relation

Nommez une relation si quelque chose en dehors de sa propre ligne en dépend :

- vous avez dessiné son tracé à la main ou comptez le faire ;
- plusieurs lignes relient les deux mêmes éléments et vous pourriez en supprimer ou en changer l’ordre ;
- vous prévoyez de la reconnecter au fil de la conception, par exemple lors de la migration d’un service à un autre ;
- une page, un test ou une feuille de style la référence dans le SVG exporté.

Sinon, laissez-la sans nom : l’identifiant dérivé convient et le texte reste plus court.

### Effet de la reconnexion sur les identifiants

Lorsque vous reconnectez une ligne sur le canevas :

- **Une ligne nommée garde son nom.** `calls = web -> legacy` devient `calls = web -> api` et `route calls …` s’applique toujours.
- **Une ligne sans nom prend l’identifiant de ses nouvelles extrémités** : `web->legacy` devient `web->api`. Sa `route web -> legacy …` est réécrite en `route web -> api …` ; les points de passage restent donc associés à la ligne.
- **Les lignes parallèles sont renumérotées et leurs routes les suivent.** Avec deux lignes sans nom `order -> billing`, reconnecter la première à `ledger` fait passer la seconde de `order->billing#2` à `order->billing`. La route de la première est réécrite en `route order -> ledger`, et celle de la seconde passe de `route order -> billing #2` à `route order -> billing` : aucun des tracés ne se retrouve sur l’autre ligne. L’inverse vaut aussi : si vous reconnectez une ligne à une paire d’éléments déjà reliée par une ligne déclarée plus loin, cette dernière devient `#2`.
- **La ligne reste sélectionnée**, sous son nouvel identifiant.

Une route conserve ses points de passage après reconnexion de sa ligne. Comme ils ont été placés pour les anciennes extrémités, le tracé peut maintenant faire un détour. Déplacez de nouveau ces points, ou supprimez la ligne `route` de la vue pour laisser l’algorithme calculer le tracé.

Les routes sont les seuls endroits du texte qui désignent une ligne sans nom ; elles seules sont donc réécrites. Une page, un test ou une feuille de style qui retrouve la ligne par `data-id` dans le SVG exporté est externe au fichier et n’est pas mis à jour. Nommez la ligne si quelque chose de ce genre en dépend.

### Identifiants impossibles à écrire comme noms

Un modèle peut aussi être chargé depuis du JSON ou construit par un programme ; ses identifiants de relations ne sont pas forcément des noms valides (`edge-1`, par exemple). Lorsque ce modèle est sérialisé en texte, ces lignes sont écrites sans nom. À la relecture du texte, elles reçoivent donc des identifiants dérivés.

## Voir aussi

- [Référence du DSL : sémantique](../dsl/semantics.md) pour les règles exactes.
- [Diagrammes à main levée](../dsl/freeform.md) pour `route` et les autres indications de disposition.
- [Dessiner à la main dans les vues fixes](fixed-views.md) pour infléchir les lignes sur le canevas.

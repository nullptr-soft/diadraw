# Rebrancher des lignes

Pour diriger une ligne vers autre chose, faites-y glisser l’une de ses extrémités sur le canevas, dans l’application web ou dans l’application de bureau. La ligne garde son libellé, son type et son style, et cette page dit où peut aller une extrémité et ce qui s’écrit.

## Rebrancher une ligne

Pour diriger une ligne vers un autre élément, un autre port ou une autre ligne :

1. Cliquez sur la ligne pour la sélectionner. Un petit cercle apparaît à chacune de ses extrémités.
2. Faites glisser l’un des cercles sur un autre élément, un autre port ou une autre ligne. Ce qui est sous le pointeur est mis en évidence pendant le glissement.
3. Relâchez.

Le texte ne change que là où cette extrémité est écrite :

```
web -> legacy "REST" classifier "HTTPS"  // being migrated
```

devient, une fois la pointe de flèche glissée de Legacy API à API,

```
web -> api "REST" classifier "HTTPS"  // being migrated
```

Le libellé, les classificateurs, les étiquettes, les commentaires et la flèche restent tels quels. Undo (⌘Z, ou Ctrl+Z) remet l’extrémité en place, dans le texte et sur le canevas, comme toute autre modification sur le canevas.

## Où peut aller l’extrémité

| Vous relâchez l’extrémité                                          | Ce qui se passe                                                                                             |
| ------------------------------------------------------------------ | ----------------------------------------------------------------------------------------------------------- |
| Dans un espace vide, ou de nouveau sur ce que la ligne touche déjà | Rien ne change                                                                                              |
| Sur un port (`api.http`), ou à quelques pixels d’un port           | La ligne s’attache à ce port                                                                                |
| Ailleurs sur `api`                                                 | La ligne s’attache à `api` lui-même                                                                         |
| D’un port à un autre port du même élément                          | L’extrémité passe à ce port                                                                                 |
| D’un port à l’élément même du port                                 | L’extrémité garde son port. Pour détacher la ligne du port, modifiez le texte                               |
| Sur le cadre d’un conteneur, loin des éléments qu’il contient      | La ligne se branche au conteneur                                                                            |
| Sur l’élément où est l’autre extrémité, ou sur l’un de ses ports   | Rien : une ligne ne peut pas revenir à son propre élément                                                   |
| Sur une autre ligne                                                | L’extrémité va sur cette ligne : voir [Terminer une ligne sur une ligne](#terminer-une-ligne-sur-une-ligne) |
| Sur son propre bloc, dans une vue `layout fixed`                   | Elle est [fixée sur le bord ou de nouveau libérée](fixed-views.md#où-une-ligne-touche-ses-blocs)            |

## Comment s’écrit la nouvelle extrémité

La nouvelle extrémité s’écrit de la façon la plus courte qui atteint l’élément depuis l’endroit où la ligne est déclarée : `api` dans `shop { … }`, `shop.api` en dehors. Quand aucun nom de ce genre ne fonctionne depuis cet endroit, elle s’écrit depuis le niveau supérieur, `.db`. C’est le cas dans `shop`, où `shop.db` masque un `db` du niveau supérieur (voir [Les références](../dsl/references-and-diagnostics.md#depuis-le-niveau-supérieur)).

Ce qui arrive à l’identifiant de la ligne, et à tout ce qui s’y réfère, dépend de ce qu’elle ait un nom ou non. Voir [Ce que le rebranchement fait aux identifiants](relationship-ids.md#ce-que-le-rebranchement-fait-aux-identifiants).

## Les lignes qu’une vue dessine pour vous

Quand une vue masque un élément, elle dessine ses lignes jusqu’au conteneur visible le plus proche qui l’entoure (une relation implicite). Ces lignes ne sont pas dans votre texte telles qu’elles sont dessinées : elles n’ont donc pas de poignées et ne peuvent pas être rebranchées. Rebranchez la vraie ligne dans une vue qui montre les deux extrémités, ou dans le texte.

## Terminer une ligne sur une ligne

Une dépendance sur une association, ou une vérification sur un appel, se termine sur une ligne et non sur un élément.

| Pour                                                   | Faites ceci                                                                             |
| ------------------------------------------------------ | --------------------------------------------------------------------------------------- |
| Tracer une nouvelle ligne qui se termine sur une ligne | Sélectionnez l’élément d’où elle part et faites glisser sa poignée ronde sur la ligne   |
| La tracer sans glissement                              | Choisissez **Connect** dans la barre près de la sélection, puis cliquez sur la ligne    |
| Déplacer une extrémité d’une ligne existante           | Sélectionnez cette ligne et faites glisser le cercle de son extrémité sur l’autre ligne |

Relâchez quand la ligne sous le pointeur est mise en évidence. Le texte désigne l’extrémité par le nom de la ligne :

```
model {
  web = system "Web app"
  api = system "API"
  audit = system "Audit"
  calls = web -> api "calls"
  audit -> calls "records"
}
```

### Ce que fait le relâchement

| Cas                                                                                                                                | Ce qui se passe                                                                                                                |
| ---------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------ |
| La ligne sur laquelle vous relâchez n’a pas de nom                                                                                 | Elle en reçoit un dans la même modification, et une seule annulation retire ensemble le nom et la nouvelle extrémité           |
| Un élément ou un port est sous le pointeur                                                                                         | L’extrémité y va : un élément l’emporte sur une ligne                                                                          |
| Une ligne à l’intérieur d’un conteneur est dessous                                                                                 | L’extrémité va à la ligne                                                                                                      |
| Le relâchement formerait une boucle                                                                                                | La ligne n’est pas mise en évidence. Une ligne ne peut pas se terminer sur elle-même, ni sur une ligne qui se termine sur elle |
| L’autre extrémité est déjà sur cette ligne                                                                                         | La ligne n’est pas mise en évidence : une ligne n’est pas deux fois sur une même ligne                                         |
| Cette ligne vient d’un `import` d’un autre fichier DiaDraw                                                                         | On ne peut pas s’y terminer d’ici, et le canevas dit quel fichier la déclare                                                   |
| La ligne que vous déplacez est [dessinée sous forme de connecteurs](relationships.md#dessiner-une-ligne-sous-forme-de-connecteurs) | Elle est désormais dessinée en entier, et un avertissement à son `connector` le dit                                            |
| Votre notation dessine comme un bloc la ligne sur laquelle vous relâchez                                                           | Une ligne relâchée sur ce bloc, comme un losange de Chen, se termine sur cette ligne                                           |

Ci-dessus, l’appel s’écrivait `web -> api "calls"` avant le relâchement, puis `calls = ` a été mis devant. Le nom vient du libellé de la ligne (quatre mots au plus) ou sinon de ses extrémités (`web_api`), comme pour une [ligne qui a un tracé](relationship-ids.md#les-tracés-par-nom). Choisissez-en un autre dans **Name**, sous **Advanced** dans Properties.

L’extrémité est dessinée au milieu de la ligne où elle est, où que vous la relâchiez. Elle n’y a pas de place à elle à fixer dans une vue fixe.

### Quand un élément porte ce nom

Partout dans un conteneur qui contient un élément `enrol`, ce nom est celui de l’élément et non celui de la ligne.

| Cas                                                                                                                 | Ce qui se passe                                                                                                    |
| ------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------ |
| Une extrémité d’une ligne déclarée dans le conteneur est relâchée sur la ligne `enrol`                              | Elle ne peut pas y aller. Le canevas le dit, et le texte reste tel quel jusqu’à ce que l’un des deux change de nom |
| Le canevas écrit un `route` ou un `connector`, dans une vue du conteneur, pour une ligne qui se termine sur `enrol` | Aucun des deux ne peut désigner cette ligne par ses extrémités : elle reçoit donc d’abord un nom à elle            |
| La même chose, pour une ligne qu’apporte un `import`                                                                | Elle ne reçoit pas de nom, et le canevas dit pourquoi                                                              |

### Une note ou une classe d’association

Une note sur une ligne, ou une classe d’association UML, n’est pas une ligne sur elle. Écrivez `on` et le nom de la ligne sur l’élément, ou remplissez **Attached to**, sous **Layout** dans ses propriétés. Voir [Des lignes sur des lignes](../dsl/attached-elements.md#lignes-sur-des-lignes).

## Voir aussi

- [Relations](relationships.md) pour les flèches, les ports et les connecteurs.
- [Identifiants et noms des relations](relationship-ids.md) pour ce que `route` et le SVG exporté font d’une ligne rebranchée.
- [Dessiner à la main dans les vues fixes](fixed-views.md) pour fixer l’endroit où une ligne touche son bloc.

# Renommer un élément

Le nom d’un élément est l’identifiant avant `=`, comme `db` dans `db = database "Orders DB"`. Le renommer change ce nom et toutes les références qui y mènent : rien de ce qui désigne l’élément ne se casse donc.

## Comment renommer

| Où                                    | Comment                                                                                             |
| ------------------------------------- | --------------------------------------------------------------------------------------------------- |
| Le panneau Properties                 | Sélectionnez l’élément et tapez le nouveau nom dans **Id**, sous **Advanced**                       |
| Le canevas, sur l’élément sélectionné | Choisissez **Edit ▸ Rename** (F2), et tapez-le dans le champ **Identifier** de la boîte de dialogue |
| Le texte, sur le nom sous le curseur  | **Edit ▸ Rename** (F2) aussi                                                                        |
| VS Code                               | Rename Symbol (F2)                                                                                  |

Renommer `db` en `orders` dans

```
model {
  shop = system "Shop" {
    web = container "Web app"
    db = database "Orders DB"
    web -> db "writes"
  }
}

view main {
  include shop.web shop.db
  pin shop.db below shop.web
}
```

change quatre lignes :

```
    orders = database "Orders DB"
    web -> orders "writes"
  …
  include shop.web shop.orders
  pin shop.orders below shop.web
```

## Ce qui suit le nouveau nom

| Quoi                     | Comment                                                                                                                                                        |
| ------------------------ | -------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Les références           | Les relations, les vues, les `pin`, les `route`, les notes et les séquences sont récrits sur place : les commentaires et la mise en page du texte restent donc |
| Ses enfants              | Ils partent avec lui                                                                                                                                           |
| Son propre bloc de style | Le bloc prend le nouveau nom                                                                                                                                   |
| Son libellé              | Il reste. Un élément sans libellé continue de montrer son identifiant                                                                                          |
| La sélection             | L’élément reste sélectionné sous son nouveau nom                                                                                                               |

Une référence que le nouveau nom masquerait s’écrit depuis le niveau supérieur. Dans `shop`, un `db` du niveau supérieur s’écrit `.db` une fois qu’un enfant de `shop` est renommé `db`.

Le renommage est une seule étape d’annulation.

## Les noms refusés

Un nom qu’un autre élément porte déjà, ou un mot-clé là où s’écrit le nom, est refusé, et la ligne d’état dit pourquoi. Le champ **Id** est entouré de rouge tant qu’il contient un tel nom, et son infobulle dit pourquoi.

## Voir aussi

- Pour changer le texte sur le bloc et garder son nom, modifiez son **Label** dans [Properties](element-properties.md#la-section-general).
- Pour déplacer un élément dans un autre parent, faites-l’y glisser sur le canevas : voir [Déplacer des blocs](moving.md#déplacer-un-bloc-dans-un-conteneur).
- Pour nommer une ligne, voir [Nommer une relation](relationship-properties.md#nommer-une-relation).

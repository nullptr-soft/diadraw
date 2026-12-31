# L’apparence d’un élément

Un élément prend son apparence dans le thème et dans les blocs de style de son type et de ses étiquettes. Son apparence propre va dans le bloc de style qui le nomme, et le panneau Properties écrit ce bloc pour vous.

```diadraw example
style shop.db {
  shape cylinder
  fill "#f5a623"
  strokeWidth 3
}

model {
  shop = system "Shop" {
    web = container "Web app"
    db = container "Orders DB"
    web -> db "writes"
  }
}

view main {
  include shop.web shop.db
}
```

Sélectionnez un élément. **Shape** est sous **General** dans le [panneau Properties](element-properties.md), et le reste de son apparence sous **Appearance**. [Styles et thèmes sur le canevas](styles-and-themes.md#lequel-utiliser-et-quand) dit quand un bloc de style pour un type ou une étiquette convient mieux, et [Extrémités et styles de trait](line-styles.md) traite de l’apparence d’une ligne.

## La forme

**Shape** prend une forme de base comme `cylinder` ou `hexagon`, ou la forme d’une bibliothèque, et écrit `shape …` dans le bloc de l’élément. C’est une liste où choisir, qui accepte aussi un nom saisi : les formes de base et les formes des bibliothèques du document. Vide, c’est la forme propre au type.

## La section Appearance

Chaque réglage écrit une clé du bloc de l’élément et laisse les autres clés telles quelles.

| Groupe                 | Réglages                                                                                                                                         |
| ---------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------ |
| Le bloc                | **Fill**, **Line**, **Line width**, **Line style**, **Rounded**, **Opacity**                                                                     |
| **Text**               | **Text colour**, **Size**, **Style** (gras, italique, souligné), **Kind text**, **Align**, **Vertical**, **Label beside**, **Label above/below** |
| **Port**, pour un port | Son **Side**, et si son **Name** est à l’intérieur ou à l’extérieur de son propriétaire                                                          |

Survolez le titre d’un réglage pour voir sa clé dans le texte, comme `strokeWidth`.

| Pour                                     | Faites ceci                                                                                      |
| ---------------------------------------- | ------------------------------------------------------------------------------------------------ |
| Masquer le type à côté du nom            | Décochez **Kind text** : `[Container: Java]` montre `[Java]`, et le bloc reçoit `kindText false` |
| Donner une valeur à une clé sans réglage | Tapez-la dans **Other**, sous la forme `key=value;…`                                             |
| Retirer le bloc propre à l’élément       | Cliquez sur **Clear style**                                                                      |

### D’où vient une valeur

Chaque clé porte une mention qui dit d’où vient sa valeur :

| Mention      | Source de la valeur                                           |
| ------------ | ------------------------------------------------------------- |
| **Override** | Le bloc propre à l’élément                                    |
| **Kind**     | Un bloc de style pour son type, ou l’apparence propre au type |
| **Tag**      | Un bloc de style pour l’une de ses étiquettes                 |
| **Shared**   | Un autre bloc de style qui s’applique, comme `style *`        |
| **View**     | Le thème que choisit cette vue                                |
| **Theme**    | Le thème du document                                          |

Le bouton à côté du réglage change avec la mention :

| Bouton | Rôle                                                                                      |
| ------ | ----------------------------------------------------------------------------------------- |
| **+**  | Remplace la clé pour cet élément : il ouvre le réglage, et la valeur choisie s’écrit      |
| **↶**  | Retire ce remplacement. Survolez-le d’abord pour voir la valeur à laquelle revient la clé |

Remettre un réglage à sa valeur par défaut retire aussi sa clé.

## Les couleurs

Une couleur que l’élément ne règle pas montre celle avec laquelle le canevas le dessine, marquée **Inherited** : elle vient du thème ou d’un bloc de style. Un bouton de couleur ouvre une palette.

| Dans la palette | Rôle                                                                                                    |
| --------------- | ------------------------------------------------------------------------------------------------------- |
| Un échantillon  | Règle la couleur : des gris du blanc au noir, puis des nuances claires, vives et foncées de dix teintes |
| **Custom…**     | Transforme la palette en sélecteur pour toute autre couleur                                             |
| **Inherited**   | Retire la clé : la couleur vient donc de nouveau du thème ou d’un bloc de style                         |

Choisir les mêmes échantillons garde des couleurs cohérentes d’un élément et d’un diagramme à l’autre.

### Toute autre couleur

| Dans le sélecteur  | Rôle                                                                              |
| ------------------ | --------------------------------------------------------------------------------- |
| Le carré           | Choisit la saturation et la luminosité. Les touches fléchées le déplacent aussi   |
| Le curseur         | Choisit la teinte                                                                 |
| Le champ           | Accepte une couleur hexadécimale, ou un nom de couleur du web comme `forestgreen` |
| **Use**, ou Entrée | Écrit la couleur                                                                  |
| **Back**           | Revient aux échantillons                                                          |

Un nom saisi dans le champ s’écrit comme nom, et le bouton de couleur le montre dans sa couleur.

## Ce qu’écrit le panneau

| Quand                                                | Dans le texte                                                 |
| ---------------------------------------------------- | ------------------------------------------------------------- |
| La première modification de l’apparence de l’élément | Son bloc s’écrit au-dessus du modèle                          |
| Un réglage revient à sa valeur par défaut            | Sa clé est retirée, et le bloc disparaît avec sa dernière clé |
| L’élément est renommé                                | Le bloc suit le nouveau nom                                   |
| L’élément est supprimé                               | Le bloc est supprimé aussi                                    |

Dans un diagramme importé de draw.io, l’importation a écrit chaque apparence une fois, forme comprise, dans le bloc d’une étiquette comme `style tag "blue ellipse" { … }`. Une modification dans le panneau va dans le bloc propre à l’élément, par-dessus.

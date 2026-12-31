# Ports

Un port est un point sur le bord d’un élément où se terminent des lignes. C’est un enfant du type intégré `port`, déclaré dans le corps de l’élément sur lequel il se trouve :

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

Deux chapitres prolongent celui-ci. [Interfaces fournies et requises](provided-and-required-interfaces.md) présente les boules et les réceptacles d’UML, et [L’appartenance à des groupes](belonging-to-groups.md) présente `in`, pour les couloirs et les autres groupes.

## Un port est un élément

- `api.http` désigne le port comme n’importe quel enfant : comme extrémité d’une ligne, dans un sélecteur, un bloc de style ou une indication.
- Étant un élément, un port a les clauses d’un élément : un `classifier` pour son type, des étiquettes, une description.
- Un port hors d’un élément, ou qui a lui-même des enfants, est une erreur.
- Son propriétaire reste un bloc : les ports n’en font pas un [conteneur](containers.md).

## Comment il est dessiné

Un port est dessiné comme un petit carré à cheval sur le bord de son propriétaire, avec son nom à l’extérieur, à côté de lui.

| Écrit                               | Ce qui est dessiné                                                                       |
| ----------------------------------- | ---------------------------------------------------------------------------------------- |
| `style api.http { labelAt inside }` | Le nom à l’intérieur du propriétaire, à côté du port. `outside` est la valeur par défaut |
| Un port de libellé `""`             | Aucun texte à côté de lui, car UML autorise un port sans nom                             |

Quand le nom est à l’intérieur, un propriétaire dont la taille n’est pas écrite s’agrandit pour lui faire de la place ; le nom est mesuré dans la taille de police par défaut du thème.

## Dans une vue

| La vue                                                                 | Ce qu’elle dessine                                                                               |
| ---------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------ |
| Dessine le propriétaire                                                | Ses ports aussi, sauf si elle les exclut : `exclude api.http`, ou `exclude port` pour tous       |
| Nomme un port : `include api.http`, `include port`                     | Le propriétaire du port avec lui                                                                 |
| Exclut le propriétaire, ou ne le dessine que comme contour d’un voisin | Pas le port. Une ligne vers lui va jusqu’à un élément que la vue dessine, comme pour tout enfant |

Dans une séquence, un port n’est une ligne de vie que si une étape le nomme. Nommé seulement dans la vue, il remplace celle de son propriétaire.

## Où se trouve un port

Sa place relève de la présentation : c’est donc une clé de style. `side` (`north`, `south`, `east` ou `west`) met le port de ce côté, et les lignes vers lui en partent et y arrivent. Un autre mot donne un avertissement.

Sans `side`, un port se trouve du côté où sa première ligne rencontre son propriétaire, ou du côté ouest quand il n’a pas de ligne.

- Les ports d’un même côté gardent l’ordre de leur déclaration : le premier est le plus à gauche sur les côtés supérieur et inférieur, et le plus haut sur les côtés gauche et droit.
- Les ports d’un même côté restent séparés les uns des autres.
- `order` énumère des blocs, pas des ports.
- Un port qui a plus de lignes qu’il n’en tient à 2 px d’écart s’allonge le long de son côté, sauf si sa taille est écrite : `size`, ou `pin … at … size` ([Tracés](routes.md#un-faisceau-trop-large-pour-le-côté)).

### Les ports et la disposition

Le flux est la `direction` de la vue, ou du conteneur dans lequel est disposé le propriétaire du port.

| Une ligne                                                                            | Ce que fait la disposition en couches                                                            |
| ------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------ |
| Quitte son port du côté par où sort le flux, ou y entre du côté par où entre le flux | Met les éléments auxquels mènent ces lignes dans le même ordre que les ports, là où elle le peut |
| Est à un port situé d’un autre côté                                                  | Trace la ligne ensuite. La ligne n’ordonne pas les éléments auxquels elle mène                   |

Dans une vue fixed, les ports gardent leur ordre même là où deux lignes se croisent alors ; c’est un `pin` sur un port qui le change.

### Épingler un port

`pin api.http at X, Y` déplace le port, et un glissement sur le canevas en écrit un. Le point se compte à partir du coin supérieur gauche de `api`.

- Avec un `side`, le port se déplace le long de ce côté jusqu’au point le plus proche.
- Sans lui, il se déplace jusqu’au point le plus proche du bord de son propriétaire.
- Les autres ports gardent leur ordre autour de lui.

## Types de port

Un type construit sur `port` crée aussi des ports : `kind socket = port { … }`, dont l’apparence peut dire `labelAt inside` pour tous ses ports, ou un type de bibliothèque construit sur lui. Les broches de la bibliothèque `uml` (`uml:inputpin`, `uml:outputpin`), `uml:entrypoint` et `uml:exitpoint` sont de tels types ; une action avec des broches reste donc le bloc qu’elle est :

```
import "uml"

model {
  ship = uml:action "Ship order" {
    order = uml:inputpin "order"
    parcel = uml:outputpin "parcel"
  }
}
```

Chacun garde le symbole que lui donne son type (le carré d’une broche, le cercle d’un point d’entrée), avec son nom à la place de celui d’un port.

### Une autre forme, et la taille

Un port auquel le document donne un autre `shape`, dans un bloc de style ou dans un type construit sur `port`, est dessiné avec cette forme, à la taille du port ou à celle de son type, et son nom est lui aussi à la place de celui d’un port.

- La forme change l’aspect du port, pas sa taille. Pour l’agrandir, utilisez `size api.http 20, 20` dans une vue.
- Un type de bibliothèque construit sur `port` sans taille contient son nom, comme le dit [Comment un type est dessiné](../libraries/kind-looks.md#taille).

Les clés qui placent le libellé d’une forme (`labelPosition`, `verticalAlign`, `spacingLeft`, …) ne déplacent pas le nom d’un port. Dans une apparence qui nomme un port ou un type de port, elles donnent un avertissement.

## La clause supprimée

La clause `port http north`, que remplace un port enfant, est une erreur. Elle montre l’enfant à écrire, `http = port`, et le bloc de style pour son côté.

## Ce qu’écrivent les importations

| Dans le fichier                                                                                                          | Ce qu’écrit l’importation                                                                               |
| ------------------------------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------- |
| PlantUML : `port`, `portin` et `portout` à l’intérieur d’un composant                                                    | Les ports du composant                                                                                  |
| draw.io : une broche, ou un point d’entrée ou de sortie, sur le bord d’une forme                                         | Un port de cette forme                                                                                  |
| draw.io : une broche, ou un point d’entrée ou de sortie, qui n’est sur le bord d’aucune forme, ou qui contient une forme | Une forme simple, avec un message dans le rapport d’importation                                         |
| draw.io : un petit carré vide (au plus 20 × 20) sur le bord d’une forme                                                  | Le port de cette forme, sur une page UML qui a un composant et n’est pas une page d’états ou d’activité |
| draw.io : un carré avec un nom dedans, sur une telle page                                                                | Un port, seulement sur le bord d’un composant ou d’un bloc d’en-tête «component»                        |
| draw.io : tout autre carré                                                                                               | Une forme simple, sans message                                                                          |

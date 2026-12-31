# Formes et formes composites

Une forme est un dessin avec un identifiant, sous `shapes` dans [le manifeste](manifest.md) :

```json
"shapes": {
  "gateway": {
    "label": "API gateway",
    "category": "Edge",
    "kind": "component",
    "svg": "shapes/gateway.svg",
    "keywords": ["api", "ingress"]
  },
  "queue": { "label": "Queue", "svg": "shapes/queue.svg", "kind": "queue" },
  "store": { "label": "Store", "base": "cylinder", "kind": "database" }
}
```

Un bloc de style donne une forme à un élément :

```
style gw { shape team:gateway }
```

Une forme que la bibliothèque n’a pas est un avertissement. Avec `team:gatway` dans ce bloc :

```text
style gw: no shape "team:gatway" in its library
```

## Les clés d’une forme

| Clé                    | Ce qu’elle dit                                                                                                                                                    |
| ---------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `svg`                  | Le dessin : [Le svg d’une forme](#le-svg-dune-forme)                                                                                                              |
| `base`                 | Une [forme de base](../dsl/base-shapes.md) à dessiner, pour une forme sans dessin à elle                                                                          |
| `viewBox`              | Les coordonnées du dessin, pour un balisage `svg` sans élément `<svg>`                                                                                            |
| `width`, `height`      | La taille du dessin. Sans elles, c’est la taille que donne le SVG                                                                                                 |
| `labelPosition`        | `inside` dessine le nom de l’élément sur le dessin. Toute autre valeur, ou aucune, le met en dessous. Ce n’est pas la clé de style du même nom                    |
| `label`                | Son nom dans une liste de formes. Sans lui, l’identifiant écrit comme un titre, avec des majuscules au début des mots                                             |
| `category`, `keywords` | Le groupe où elle figure dans la liste, et d’autres mots pour la trouver : [L’éditeur web](where-libraries-show-up.md#léditeur-web)                               |
| `kind`                 | Le type de l’élément qu’elle dessine, ce qui fait aussi de la forme un type : [Les types dans le manifeste](kinds.md#formes-qui-sont-des-types-et-types-renommés) |
| `facts`                | Les faits de ce type : [Les faits dans le manifeste](facts.md#où-les-faits-sont-déclarés)                                                                         |

Une forme sans `svg` ni `base` se dessine comme un bloc, et `lib build` en avertit. Il ne signale pas une clé qu’une forme, une forme composite ou une partie n’a pas.

Le `kind` d’une forme nomme un des types de la bibliothèque quand elle en a un de ce nom. Sinon, il nomme un type intégré. Il en va de même pour une forme composite.

## Le svg d’une forme

| Ce que contient `svg`               | Comment il est lu                                                                           |
| ----------------------------------- | ------------------------------------------------------------------------------------------- |
| Du texte avec un élément `<svg`     | Comme le dessin lui-même                                                                    |
| Un autre texte qui commence par `<` | Comme du balisage, placé dans un `<svg>` avec le `viewBox` de la forme, ou avec `0 0 48 48` |
| Tout autre texte                    | Comme le chemin d’un fichier SVG dans le dossier de la bibliothèque                         |

`lib build` lit le dessin, le nettoie et le met dans l’archive ([Archives et nettoyage](bundles.md)). Il s’arrête à un dessin qu’il ne peut pas utiliser :

```text
team-shapes: error: shapes.gateway.svg: Cannot read shapes/gatway.svg
team-shapes: error: shapes.gateway.svg: Not an SVG with a viewBox or size
```

## Une bibliothèque ouverte

Certains jeux d’icônes ont plus de noms qu’un manifeste ne peut en énumérer. `open` accepte tout nom de forme, et dessine chacune comme une seule forme de base :

```json
"open": { "base": "image" }
```

Sans `base`, cette forme est `image`. Une forme que la bibliothèque énumère se dessine toujours selon sa propre entrée.

Les bibliothèques `plantuml-` fournies avec DiaDraw sont ouvertes : chacune accepte les noms d’un des jeux d’icônes de PlantUML. Elles écrivent aussi sous `open` un `kind` que rien ne lit aujourd’hui.

Un nom d’une bibliothèque ouverte est une forme, pas un type. `x = icons:anything "X"` est un avertissement qui dit d’écrire le type et un bloc de style.

## Formes composites

Une forme composite est une forme dessinée à partir d’autres formes. Un document la nomme comme il nomme une forme.

```json
"composites": {
  "gateway_with_queue": {
    "width": 120,
    "height": 48,
    "parts": [
      { "shape": "gateway", "x": 0, "y": 0, "width": 48, "height": 48 },
      { "shape": "queue", "x": 72, "y": 0, "width": 48, "height": 48 }
    ]
  }
}
```

| Clé                             | Ce qu’elle dit                                                                                           |
| ------------------------------- | -------------------------------------------------------------------------------------------------------- |
| `width`, `height`               | Les dimensions de la forme composite. Les deux sont nécessaires                                          |
| `parts`                         | Les formes dont elle se compose, chacune avec `shape`, `x`, `y`, `width` et `height` dans ces dimensions |
| `kind`                          | Le type de l’élément qu’une liste de formes ajoute pour elle                                             |
| `label`, `category`, `keywords` | Comme pour une forme                                                                                     |

Le `shape` d’une partie est une forme de cette bibliothèque, ou `dep:shape` d’une [dépendance](manifest.md#dépendances). Ce ne peut pas être une forme composite. Une forme composite ne peut pas non plus avoir l’identifiant d’une forme.

Une partie a besoin d’une forme avec un `svg`. Une partie dont la forme n’a qu’un `base`, comme le `store` de l’exemple, est omise du dessin, et rien ne le signale.

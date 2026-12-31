# Archives et nettoyage

Une archive est une bibliothèque entière dans un seul fichier JSON : le manifeste, dans lequel sont placés chaque dessin et chaque fragment. `diadraw lib build` écrit l’archive, et le `.ddlib` qu’écrit `diadraw lib pack` est la même archive, compressée avec gzip. [Les commandes diadraw lib](commands.md) présente les deux commandes.

## Ce que fait lib build

1. Elle vérifie le manifeste, et s’arrête à une erreur ([Le manifeste](manifest.md)).
2. Elle lit le SVG de chaque forme et de chaque partie, le nettoie et le place dans l’archive.
3. Elle place le texte de chaque fragment dans l’archive, et vérifie que le fragment s’analyse.
4. Elle vérifie la licence ([Licences](licences.md)).

L’archive commence par `"format": "diadraw-library"` et `"formatVersion": 1`. Les clés du manifeste lui-même suivent.

## Ce que garde le nettoyage

Un fichier SVG peut contenir des scripts et des liens vers d’autres sites. Le nettoyage lit donc chaque dessin selon une liste d’éléments et d’attributs permis, et le réécrit sous une seule forme échappée. Tout ce qui n’est pas sur la liste disparaît.

| Dans le dessin                                                                                          | Ce qui lui arrive                               |
| ------------------------------------------------------------------------------------------------------- | ----------------------------------------------- |
| Formes, groupes, dégradés, motifs, tracés de découpe, masques, marqueurs, texte et primitives de filtre | Conservés                                       |
| Scripts, éléments `<style>`, `foreignObject` et animations                                              | Supprimés, avec ce qu’ils contiennent           |
| Gestionnaires d’événements, comme `onclick`                                                             | Supprimés                                       |
| L’attribut `style`                                                                                      | Ne garde que les propriétés de présentation     |
| Une chaîne CSS entre guillemets                                                                         | Conservée seulement dans une famille de polices |
| Une référence à l’intérieur du dessin : `#id` ou `url(#id)`                                             | Conservée                                       |
| Une image PNG, JPEG, GIF ou WebP incorporée dans une `<image>`                                          | Conservée                                       |
| Toute autre URL                                                                                         | Supprimée                                       |
| Un lien `<a>`                                                                                           | Le lien disparaît, et ce qu’il entoure reste    |

## Identifiants

`lib build` place le nom de la bibliothèque et l’identifiant de la forme devant chaque identifiant du dessin d’une forme. Les identifiants d’une partie reçoivent le nom de la bibliothèque, `part` et l’identifiant de la partie. Deux icônes sur une même page n’entrent donc pas en conflit.

## Nettoyé à nouveau à chaque dessin

Une archive peut venir de n’importe qui, DiaDraw ne suppose donc pas qu’elle a été nettoyée. Il nettoie à nouveau chaque dessin quand il le dessine, sur toutes les plateformes.

| Quoi                            | Quand le dessin est dessiné                                                                 |
| ------------------------------- | ------------------------------------------------------------------------------------------- |
| Les identifiants du dessin      | Reçoivent un second préfixe, `lib-<alias>-<shape>-`                                         |
| Les `colors` de la bibliothèque | Seules des couleurs simples sont conservées : de `#rgb` à `#rrggbbaa`, ou un nom de couleur |

`colors` contient deux listes, `fill` et `stroke` : les couleurs des dessins de la bibliothèque qui représentent le remplissage et le contour d’un élément.

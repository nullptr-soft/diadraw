# Les épingles dans un conteneur

Le point de `pin a.b at X, Y` se compte depuis le coin supérieur gauche du bloc dans lequel `a.b` est dessiné. Il en va ainsi dans toutes les dispositions sauf `sequence`, où un `pin` ne fait rien :

```
model {
  shop = system "Shop" {
    web = container "Web app"
  }
}

view main {
  include *
  pin shop at 200, 100
  pin shop.web at 40, 60
}
```

Ce code dessine `web` 40 à droite du côté gauche de `shop` et 60 sous son haut, en 240, 160. Déplacer `shop`, par son épingle ou par la disposition, emmène `web`, et `web` est tout aussi loin du coin de `shop` quand `shop` n’a pas de `pin`. Un élément qui n’est dans aucun bloc se compte depuis le coin de la page, 0, 0.

## De quel bloc il s’agit

Ce bloc est le conteneur de l’élément, quand la vue le dessine. Quand la vue laisse ce conteneur de côté, l’élément n’est dessiné dans aucun bloc, quel que soit celui où se trouve le conteneur lui-même. Un bloc `group` ne compte pas, ni un groupe auquel l’élément appartient par `in`.

| L’élément                                                                               | Son point se compte depuis                                |
| --------------------------------------------------------------------------------------- | --------------------------------------------------------- |
| Est dessiné hors de son conteneur par une notation, comme `er:chen` dessine un attribut | Le bloc dans lequel il est dessiné, ou le coin de la page |
| Est dans un conteneur pivoté                                                            | L’endroit où est le coin avant que le conteneur ne pivote |
| Est un port                                                                             | Le coin de son propriétaire                               |

Dans une vue `layout fixed`, un [ornement](element-style-keys.md#les-ornements) garde sa place sur son parent quoi que dise son `pin`.

Les points de pli d’un `route`, et le `at X, Y` d’une note, d’un texte ou d’un cadre, se comptent toujours depuis le coin de la page.

## Le coin du conteneur ne bouge pas

Un `pin … at` dans un conteneur laisse le coin du conteneur où il est : le conteneur grandit vers la droite et vers le bas. Un point à gauche ou au-dessus de la marge intérieure du conteneur est gardé tel qu’il est écrit, sur le bord du conteneur ou sur son nom.

Un `pin db left of web` ou `above web`, quand `web` a un point et qu’il n’y a pas de place pour `db` dans la marge, n’est pas suivi, ce qu’un avertissement signale.

Une autre indication peut encore placer un bloc sans point au-delà du côté gauche ou du haut. Le conteneur grandit alors de ce côté, et ce qui est épinglé à l’intérieur suit son coin.

## Ce qui n’a pas d’épingle dans une vue fixe

Dans une vue `layout fixed`, ce qui n’a pas de `pin` se range sur une rangée sous ce qui est épinglé à côté, dans son conteneur ou sur la page. Un conteneur sans `pin` va lui aussi dans cette rangée, avec ce qu’il contient.

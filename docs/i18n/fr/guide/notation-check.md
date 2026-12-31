# Vérifier la notation d’une vue

Un diagramme se lit mieux quand tout y parle une même notation : les personnes, les systèmes et les conteneurs de C4, les classes d’UML et leurs lignes, ou les étapes d’un organigramme. Parfois une forme d’une autre notation est justement ce que vous voulez, et parfois elle s’y glisse par accident.

La vérification de la notation les trouve, et c’est vous qui décidez. Elle est désactivée tant que vous ne l’activez pas.

```diadraw example
import "uml"

model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
  }
  order = uml:class "Order"
}

view context {
  include *
}
```

Ici, la vérification avertit au sujet de `order`, une classe UML dans une vue de types C4 :

```text
"order" is of kind uml:class, but view "context" draws mostly c4 kinds (3 of 4 counted elements)
```

## L’activer

| Où                                                              | Comment                                                                 |
| --------------------------------------------------------------- | ----------------------------------------------------------------------- |
| L’application web et l’application de bureau, une fois          | Choisissez **Edit ▸ Check notation**                                    |
| L’application web et l’application de bureau, pendant la saisie | Cochez **Check notation** dans le menu **⋯** à côté du titre **Source** |
| VS Code                                                         | Activez le réglage `diadraw.checkNotation`                              |
| La ligne de commande                                            | Lancez `diadraw check --lint file.draw`                                 |
| Un agent IA                                                     | Passez `lint: true` à l’outil `check` du [serveur MCP](agents.md)       |

**Edit ▸ Check notation** vérifie le diagramme une fois. Un message au bas du canevas énumère les problèmes du diagramme, dont ceux de la notation, ou dit **No problems**.

La case garde la vérification active pendant la saisie, et l’application la retient pour tous les diagrammes.

## Où s’affichent les avertissements

| Où                                                        | Ce que vous voyez                                                             |
| --------------------------------------------------------- | ----------------------------------------------------------------------------- |
| Le texte, dans l’application avec la case cochée          | Un soulignement ondulé. Survolez-le pour lire l’avertissement                 |
| La [ligne d’état](panels.md#la-ligne-détat-sous-le-texte) | Le décompte, comme `1 warning`. Cliquez dessus pour aller au premier problème |
| VS Code                                                   | L’avertissement à côté des autres problèmes du texte                          |
| La ligne de commande                                      | `file.draw:8:11: warning:` et le message, une ligne pour chacun               |

Un avertissement n’est qu’un conseil. Le diagramme se dessine de la même façon, et `diadraw check --lint` réussit quand même.

## Ce dont elle avertit

Pour chaque vue, la vérification détermine sa notation : la bibliothèque dont viennent la plupart de ses blocs. Elle avertit ensuite de ce qui est d’une autre bibliothèque.

| Elle signale                                              | Par exemple                                          | Le soulignement est sous |
| --------------------------------------------------------- | ---------------------------------------------------- | ------------------------ |
| Un élément d’un type d’une autre bibliothèque             | Une `uml:class` dans une vue de conteneurs           | Le type de l’élément     |
| Une ligne d’un type d’une autre bibliothèque              | `web -[uml:inherits]-> api` entre deux conteneurs    | La flèche de la ligne    |
| Un élément dessiné avec la forme d’une autre bibliothèque | `style order { shape c4:person }` sur une classe UML | L’entrée `shape`         |

Une ligne est vérifiée là où la vue la dessine : entre ses deux extrémités, ou entre les blocs qui les contiennent. Une forme que nomme un type que vous déclarez est vérifiée comme celle d’un bloc de style.

Chaque avertissement nomme toutes les vues où l’élément ou la ligne détonne :

```text
"order" is of kind uml:class, but views "context" and "containers" draw mostly c4 kinds
```

## Comment la notation d’une vue est déterminée

La vérification compte les blocs que dessine une vue selon la bibliothèque d’où viennent leurs types, et prend celle qui en a le plus.

| Type d’un bloc                                                              | Compte comme                                              |
| --------------------------------------------------------------------------- | --------------------------------------------------------- |
| Celui d’une bibliothèque, comme `uml:class`, `er:entity` ou `bpmn:task`     | Cette bibliothèque, quel que soit l’alias de son `import` |
| `person`, `system`, `container` ou `component`                              | `c4`                                                      |
| Un type que vous déclarez, comme `kind service = container { }`             | Ce sur quoi il est bâti, ici `c4`                         |
| `process`, `decision`, `start`, `end`, `group`, `port`, `database`, `queue` | Rien                                                      |
| Un type bâti sur `note`                                                     | Rien                                                      |

Un bloc qui ne compte comme rien est laissé hors du compte, et son type ne reçoit jamais d’avertissement.

Comme la notation vient de ce que dessine la vue, ajouter ou retirer un bloc peut la changer. Une vue de trois conteneurs et deux classes avertit au sujet des classes. Une classe de plus fait une égalité, et une égalité n’avertit de rien.

L’instruction [`notation`](../dsl/notations.md) d’une vue tranche une égalité en faveur de sa bibliothèque. Deux entités et deux classes dans une vue avec `notation er:chen` avertissent au sujet des classes, et l’avertissement dit que c’est l’instruction qui a tranché.

## Ce qui n’est pas vérifié

| Non vérifié                                                | Pourquoi                                                 |
| ---------------------------------------------------------- | -------------------------------------------------------- |
| Un diagramme de séquence                                   | Ses lignes de vie sont tout ce qui participe au scénario |
| Le contour que `include **` dessine autour d’un voisin     | Il montre seulement où se trouve le voisin               |
| Les formes, dans un document avec `theme drawio`           | Une importation de draw.io garde l’apparence de draw.io  |
| Une forme sans l’alias d’une bibliothèque, comme `ellipse` | Elle n’appartient à aucune notation                      |

Le voisin lui-même est compté, et dans un document avec `theme drawio` les types le sont encore.

Un document sans vue est vérifié comme la vue qu’il reçoit par défaut, qu’un avertissement appelle `default`.

## Quand c’est voulu

Quand une forme d’une autre notation est ce que vous voulez, laissez-la. Désactivez la vérification quand vous n’en avez plus besoin : décochez la case, ou le réglage dans VS Code.

# Vider le canevas

**Clear canvas** recommence à zéro le diagramme ouvert. Tout disparaît : éléments, relations, vues, styles et thèmes.

| Où                                           | Comment                                                                                                                  |
| -------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------ |
| L’application web et l’application de bureau | Choisissez **Diagram ▸ Clear canvas…**                                                                                   |
| VS Code                                      | Lancez **DiaDraw: Clear Canvas…** depuis la palette de commandes, ou faites un clic droit sur une partie vide du canevas |

## Ce qui reste

Le texte devient un modèle vide, et le canevas montre son unique vue, vide :

```
model {
}
```

Le fichier reste ouvert sous le même nom : le prochain enregistrement y écrit donc le diagramme vide.

## Quand l’application demande d’abord

| Le diagramme                                                            | Ce qui se passe                      |
| ----------------------------------------------------------------------- | ------------------------------------ |
| A des modifications non enregistrées                                    | L’application demande avant de vider |
| N’a jamais été enregistré dans un fichier ni dans un espace de stockage | L’application demande avant de vider |
| Est enregistré, et rien n’a changé depuis                               | Il est vidé aussitôt                 |
| Est déjà vide                                                           | Il ne se passe rien                  |

Un diagramme de l’application web qui n’a jamais été enregistré compte comme non enregistré : l’application web demande donc à chaque fois.

## Récupérer le diagramme

Vider est une seule modification, comme toute autre. Un seul **Undo** (Ctrl+Z, ou ⌘Z sur Mac) rétablit tout le diagramme, dans le texte et sur le canevas. Le canevas montre alors la première vue du diagramme.

## Quand vous voulez autre chose

| Pour                                         | Utilisez                                                           |
| -------------------------------------------- | ------------------------------------------------------------------ |
| Garder le diagramme et en commencer un autre | **File ▸ New** dans l’application de bureau, qui ouvre une fenêtre |
| Réinitialiser le zoom, pas le diagramme      | **View ▸ Actual size** (Ctrl+0, ou ⌘0)                             |
| Voir tout le diagramme                       | **View ▸ Fit view** (Ctrl+Maj+H, ou ⇧⌘H)                           |

Dans l’application web, **File ▸ New** prend la place du diagramme ouvert, après une question sur les modifications non enregistrées.

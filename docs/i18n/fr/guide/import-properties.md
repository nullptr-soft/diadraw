# Retirer les propriétés d’importation

Une importation garde une partie des données propres à l’autre outil sous forme de propriétés, qui apparaissent dans le texte :

```
api = process "API" prop "drawio.id" "2" prop "drawio.style" "rounded=1;whiteSpace=wrap;html=1;"
```

Si vous continuez à travailler sur le diagramme dans DiaDraw et ne le renvoyez jamais, vous pouvez les enlever.

| Où                                                | Comment                                                                                                                                                  |
| ------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Dans l’application web et l’application de bureau | Choisissez **Diagram ▸ Remove import properties**                                                                                                        |
| Sur la ligne de commande                          | `diadraw strip shop.draw --write`, ou `-o out.draw` pour une copie, qui ne touche pas au fichier ; sans l’un ni l’autre, la commande affiche le résultat |
| Dans un agent IA                                  | L’[outil](agents.md#ce-que-lagent-peut-faire) `strip`, avec `write: true` pour les fichiers                                                              |

Dans les applications, un seul **Undo** (Ctrl+Z, ou ⌘Z sur Mac) les rétablit.

## Ce qui part et ce qui reste

| Disparaît             | Écrites par l’importation de | À quoi elles servent                                                                                                                                            |
| --------------------- | ---------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Toutes les `drawio.*` | draw.io                      | L’exportation vers draw.io en lit la plus grande partie : l’identifiant, le style, le libellé HTML et l’ancrage de chaque cellule. Le calque n’est qu’une trace |
| `structurizr.style`   | Structurizr                  | Une trace des styles de l’élément. L’importation a transformé en apparence ceux qu’elle connaît ; les autres ne sont que là                                     |

Tout le reste demeure tel que vous l’avez écrit, avec ses commentaires : noms, notes, apparences, positions, et les propriétés qui sont vos propres données. Il en va de même pour ces propriétés d’autres importations :

| Reste                             | Écrites par l’importation de | Pourquoi                                            |
| --------------------------------- | ---------------------------- | --------------------------------------------------- |
| `sprite`, `type`, `order`, `tags` | C4-PlantUML                  | Rien ne les distingue des vôtres                    |
| `bpmn.*`                          | BPMN                         | L’[exportation vers BPMN](exporting.md) les réécrit |
| `dmn.id`, `cmmn.id`               | DMN, CMMN                    | Ce sont les identifiants du fichier lui-même        |

Seul le fichier ouvert change. Les autres fichiers qu’il importe gardent les leurs.

## Ce qu’il change

Le diagramme se dessine de la même façon, sauf la ligne de type d’une forme de la palette C4 de draw.io, qui lit encore `drawio.style`.

Une exportation ultérieure vers draw.io donne à chaque cellule un nouvel identifiant et tire son style de son apparence. Ce que seules les données de draw.io disaient est perdu :

- Un stencil revient sous forme de bloc arrondi.
- Un libellé perd les couleurs et les polices de ses parties.
- Un ancrage ou un événement de début ajouté devient une cellule ordinaire.

Sur la ligne de commande, il n’y a pas d’annulation : gardez donc le fichier `.drawio` ou une copie.

Réparez un fichier issu d’[une importation plus ancienne](../dsl/drawio-diagrams.md#un-fichier-dune-importation-plus-ancienne), qui signale une erreur, avant d’en retirer les propriétés. Sans `drawio.id`, cette erreur se multiplie, une pour chaque apparence, et aucune ne dit d’écrire `theme drawio`.

Pour ne pas prendre les propriétés de draw.io dès le départ, voir [Importer sans les propriétés de draw.io](../dsl/drawio-diagrams.md#importer-sans-les-propriétés-drawio).

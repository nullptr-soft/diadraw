# DiaDraw depuis Python

Le paquet Python `diadraw` exécute le même moteur C++ que les applications et la ligne de commande. Un script, un notebook ou une étape de construction peut vérifier, mettre en forme, dessiner et importer des diagrammes sans appeler le programme `diadraw`. Il fonctionne sur macOS, Linux et Windows, avec Python 3.10 ou plus récent.

```python
import diadraw

source = open("shop.draw", encoding="utf-8").read()

for problem in diadraw.check(source, file="shop.draw"):
    print(f"shop.draw:{problem}")  # shop.draw:3:24: error: Unexpected "42"; …

svg = diadraw.render(source, file="shop.draw")  # the first view, as SVG text
png = diadraw.render(source, "checkout", format="png", scale=2)  # bytes
open("shop.drawio", "w").write(diadraw.render(source, format="drawio"))  # every view

mermaid = diadraw.import_diagram(open("flow.mmd").read(), "mermaid")
open("flow.draw", "w").write(mermaid["source"])
```

## Ce que fait chaque appel

Chaque appel correspond à une commande de la ligne de commande :

| Appel            | Commande         | Ce qu’il donne                                                                                                |
| ---------------- | ---------------- | ------------------------------------------------------------------------------------------------------------- |
| `check`          | `diadraw check`  | Tous les problèmes : les erreurs de syntaxe et de modèle, et les bibliothèques qui n’ont pas pu être chargées |
| `format`         | `diadraw format` | Le texte sous sa forme canonique                                                                              |
| `render`         | `diadraw render` | Un diagramme, dans l’un des formats ci-dessous                                                                |
| `import_diagram` | `diadraw import` | Le texte DiaDraw du diagramme d’un autre outil, et ce qui n’a pas pu être repris                              |

Passez le chemin du fichier avec `file=`, pour que les bibliothèques soient cherchées d’après le fichier de verrouillage voisin, comme en ligne de commande.

### Dessiner

`render` dessine la vue que vous nommez, ou la première. `format=` choisit ce qui revient :

| `format=`         | Renvoie | Contenu                                                                    |
| ----------------- | ------- | -------------------------------------------------------------------------- |
| `svg`, par défaut | `str`   | Une vue                                                                    |
| `png`             | `bytes` | Une vue ; `scale=` règle la densité de pixels, au-dessus de 0 et jusqu’à 8 |
| `pdf`             | `bytes` | Une vue                                                                    |
| `drawio`          | `str`   | Toutes les vues, chacune comme une page draw.io                            |
| `bpmn`            | `str`   | BPMN 2.0                                                                   |

### Importer

`import_diagram` lit Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN et CMMN. Nommez le format, ou passez `file_name=` pour qu’il soit deviné d’après le nom et les données. Le résultat est un dictionnaire :

| Clé      | Contenu                                                                       |
| -------- | ----------------------------------------------------------------------------- |
| `source` | Le diagramme en texte DiaDraw                                                 |
| `model`  | Le même diagramme sous forme de modèle                                        |
| `report` | `dropped`, chaque chose qui n’a pas pu être reprise avec sa ligne, et `notes` |

## Erreurs et avertissements

| Ce qui s’est passé                                    | Ce que reçoit Python                                                            |
| ----------------------------------------------------- | ------------------------------------------------------------------------------- |
| `check` a trouvé des problèmes                        | Leur liste ; aucune exception n’est levée                                       |
| `render` ou `format` a reçu un texte avec des erreurs | `diadraw.DiaDrawError`, une `ValueError`, avec les problèmes dans `diagnostics` |
| DiaDraw a laissé quelque chose de côté                | Un `diadraw.DiaDrawWarning`, par le module `warnings` de Python                 |

Chaque problème a `line`, `column`, `severity` et `message`, et s’affiche comme `3:24: error: Unexpected "42"; …`.

DiaDraw laisse de côté une bibliothèque qui n’a pas pu être chargée et une indication que la disposition n’a pas pu respecter. La ligne de commande affiche les mêmes avertissements. Pour s’arrêter dessus, appelez d’abord `warnings.simplefilter("error", diadraw.DiaDrawWarning)`.

## Modifier un diagramme

Deux autres appels sont destinés aux outils qui modifient des diagrammes. `diadraw.Document` contient un modèle avec annulation et rétablissement. `diadraw.update_source` applique une modification au texte et garde vos commentaires et votre mise en page, comme le canevas quand il écrit ses changements :

```python
edit = {"type": "addElement", "element": {"id": "pay", "kind": "system", "name": "Payments"}}
result = diadraw.update_source(source, edit)
open("shop.draw", "w", encoding="utf-8").write(result["source"])
```

## Installer

Le paquet n’est pas sur PyPI. Installez-le depuis le dépôt :

| Depuis                  | Comment                                                                                                   |
| ----------------------- | --------------------------------------------------------------------------------------------------------- |
| Une copie du dépôt      | `pip install .` à sa racine. Il faut CMake, un compilateur C++20 et un accès à github.com                 |
| Un wheel déjà construit | Téléchargez celui de votre plateforme depuis une exécution du workflow `Python` du dépôt, et installez-le |

Toutes les fonctions, et la façon de travailler sur les liaisons, sont dans [bindings/python/README.md](../../bindings/python/README.md).

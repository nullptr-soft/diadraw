# Les faits dans le manifeste

Un fait est une clause qu’un élément ou une ligne indique à son propre sujet, comme `trigger message`. Une bibliothèque dit sous `facts` quels faits acceptent ses types. [Faits des types](../dsl/kind-facts.md), dans la référence du langage, dit comment un document les écrit.

```json
{
  "name": "team-flows",
  "version": "1.0.0",
  "license": "MIT",
  "kinds": {
    "event": {
      "base": "ellipse",
      "facts": {
        "trigger": {
          "values": ["none", "message", "timer"],
          "default": "none",
          "description": "What starts it"
        },
        "interrupting": { "type": "bool", "default": true }
      }
    },
    "task": {
      "base": "rounded",
      "facts": { "loop": { "values": ["none", "standard"], "default": "none" } }
    },
    "end": { "base": "ellipse" },
    "exchange": {
      "base": "rect",
      "facts": { "party": { "type": "elements" }, "initiator": { "type": "element" } }
    }
  },
  "relationships": {
    "message": { "label": "Message", "facts": { "message": { "type": "element" } } }
  },
  "plainRelationship": {
    "facts": { "condition": { "type": "text" }, "default": { "type": "bool", "default": false } }
  }
}
```

## Où les faits sont déclarés

| `facts` sous                             | Déclare les faits                                                                     |
| ---------------------------------------- | ------------------------------------------------------------------------------------- |
| Un type dans `kinds`                     | Des éléments du type                                                                  |
| Une forme dans `shapes` qui est un type  | Des éléments déclarés avec cette forme comme type                                     |
| Un type de relation dans `relationships` | Des lignes de ce type                                                                 |
| `plainRelationship`                      | Des lignes simples (`->` ou `<->`) dont la source est d’un type de cette bibliothèque |

Une forme est un type quand elle a un `kind` et qu’aucun type de `kinds` ne porte son nom. Les faits d’une forme qui n’est pas un type n’atteignent aucun élément, et `lib build` en avertit.

Un type construit sur un autre a les faits de tous les types sur lesquels il est construit, le plus proche d’abord. Cela vaut pour le `kind` d’une forme et pour un type que déclare un document.

## Les clés d’un fait

Chaque fait est un nom et un objet avec ces clés :

| Clé           | Contenu                                                                                                                                                  |
| ------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `values`      | Les mots qu’accepte le fait, sous forme de liste                                                                                                         |
| `type`        | `bool`, `text`, `element` ou `elements`, pour un fait qui n’accepte pas de liste de mots                                                                 |
| `default`     | La valeur d’un fait qu’un élément ou une ligne n’indique pas                                                                                             |
| `description` | Ce que dit le fait. La complétion l’affiche à côté du nom du fait, et le panneau Properties en fait l’infobulle de la liste de choix d’un fait `element` |

Un fait a des `values` ou un `type`, jamais les deux. `default` et `description` sont facultatifs. Ce qu’écrit un document dépend de celui des deux qu’il a :

| Le fait a          | Un document écrit                                       | Son `default`     |
| ------------------ | ------------------------------------------------------- | ----------------- |
| `values`           | Un des mots : `trigger message`                         | Une des `values`  |
| `type: "bool"`     | `true` ou `false` : `interrupting false`                | `true` ou `false` |
| `type: "text"`     | Un texte entre guillemets : `condition "missing items"` | Une chaîne        |
| `type: "element"`  | Un élément : `initiator buyer`                          | Aucun             |
| `type: "elements"` | Un élément par clause : `party buyer party seller`      | Aucun             |

## Les noms qu’un fait ne peut pas avoir

Le nom d’un fait est un identifiant. Ce ne peut pas être un mot que le langage lit déjà autrement :

| Sorte de mot                                 | Mots                                                                                                                          |
| -------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------- |
| Une clause                                   | `classifier`, `shape`, `tag`, `description`, `style`, `prop`, `multiplicity`, `on`, `in`, `source`, `target`, `port`          |
| Un fait d’extrémité                          | `navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`                                                               |
| Un mot qui commence une instruction          | `group`, `use`, `import`, `model`, `view`, `theme`, `kind`                                                                    |
| Le mot propre au bloc de type                | `compartment`                                                                                                                 |
| Le mot qui déclare un scénario               | `scenario`                                                                                                                    |
| Réservé pour la compatibilité                | `attribute`, `method`                                                                                                         |
| Une clé de style d’un élément ou d’une ligne | `fill`, `dashed`, `participant` et les autres : une clé de style est une apparence, et une apparence va dans un bloc de style |

Quatre d’entre eux sont d’anciennes écritures : `shape` et `style` dans une déclaration, `port` comme clause, et `use`. Le langage les lit encore, pour dire ce qu’il faut écrire maintenant.

Donnez à un fait `elements` un nom au singulier, puisqu’un document l’écrit une fois par élément.

## Un fait et un compartiment du même nom

Un fait textuel et une ligne de compartiment s’écrivent tous deux `name "text"`. Aucun type n’a donc un fait et un compartiment du même nom, en comptant les types sur lesquels il est construit.

C’est le type qui décide si une clause est l’un ou l’autre. C’est le fait du type si celui-ci en déclare un de ce nom, sinon son compartiment.

## Ce que signalent lib build et lib add

`lib build` refuse une bibliothèque qui a une faute dans les faits d’un type, d’une forme, d’un type de relation ou de `plainRelationship`. `lib add` fait de même avec le dossier de la bibliothèque, puisqu’il la construit.

| La faute                                                  | Le message                                                                    |
| --------------------------------------------------------- | ----------------------------------------------------------------------------- |
| Ni `values` ni `type`, ou les deux                        | `A fact has either values or a type`                                          |
| Un `type` qui n’est aucun des quatre                      | `A fact's type is bool, text, element or elements`                            |
| Une valeur énumérée deux fois                             | `Value "timer" is listed twice`                                               |
| Une valeur par défaut que le fait n’accepte pas           | `Default "never" is not one of the fact's values`                             |
| Une valeur par défaut sur un fait `element` ou `elements` | `An element fact has no default`                                              |
| Un nom qui est une clause, ou qui est réservé             | `"on" is a clause of every declaration and cannot be a fact`                  |
| Un nom qui est une clé de style                           | `"fill" is a style key, a look written in a style rule, and cannot be a fact` |
| Un fait et un compartiment du même nom                    | `"notes" is a fact of the kind, so it cannot name a compartment too`          |

La forme du dernier message dépend de l’endroit où les deux se rencontrent : pour le fait d’une forme et un compartiment de son type, il dit `"notes" is a compartment of the kind it draws, so it cannot name a fact too`.

Les deux commandes signalent aussi un nom qui n’est pas un identifiant, des valeurs qui ne sont pas une liste de mots et une valeur par défaut du mauvais type.

Pour une archive déjà construite qui a une faute de ce tableau, `lib add` refuse le fichier et nomme la première faute :

```text
lib add: team-flows.json is not a DiaDraw library: kinds.event.facts.trigger.default: Default "never" is not one of the fact's values
```

### Ce dont avertit lib build

Un avertissement n’arrête rien : la bibliothèque est construite, et `lib add` l’ajoute. `lib build` avertit d’une déclaration de faits dans trois cas :

| Le cas                                             | L’avertissement                                                                                                          |
| -------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------ |
| Une clé d’un fait qui n’est aucune des quatre      | `Unknown fact key "note"`                                                                                                |
| Des faits sur une forme qui n’a pas de `kind`      | `A shape with facts needs a kind: without one no element is declared with the shape`                                     |
| Des faits sur une forme qui porte le nom d’un type | `A kind has this shape's name, and the name means the kind, so the shape's facts are not read: declare them on the kind` |

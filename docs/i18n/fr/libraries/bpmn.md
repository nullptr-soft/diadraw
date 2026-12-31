# La bibliothèque bpmn

`import "bpmn"` donne les éléments de BPMN 2.0, un type pour chacun. Ce que BPMN dessine comme un symbole est un fait que l’élément indique : `trigger timer`, `loop parallel`. La version 1.1.0 a 41 types, 4 types de relations et 2 fragments.

```diadraw example
import "bpmn"

model {
  received = bpmn:start "Order received" trigger message
  check = bpmn:usertask "Check stock" loop parallel
  ok = bpmn:exclusive "In stock?"
  ship = bpmn:servicetask "Ship"
  sorry = bpmn:sendtask "Apologise"
  done = bpmn:end "Done"
  received -> check
  check -> ok
  ok -> ship "yes" condition "in stock"
  ok -> sorry "no" default true
  ship -> done
  sorry -> done
}

view process {
  include *
}
```

## Tous les types

[Tous les types de la bibliothèque bpmn](../../assets/builtin/bpmn/diadraw-library.json)

### Tous les types de lignes

[Tous les types de lignes de la bibliothèque bpmn](../../assets/builtin/bpmn/diadraw-library.json#relationships)

## Types

| Groupe             | Types                                                                  |
| ------------------ | ---------------------------------------------------------------------- |
| Activités          | `task`, sept tâches spécialisées construites dessus et `callactivity`  |
| Sous-processus     | `subprocess` et trois types construits dessus, comme `transaction`     |
| Événements         | `start`, `catch`, `throw`, `boundary` et `end`, construits sur `event` |
| Branchements       | Cinq, comme `exclusive` et `parallel`, construits sur `gateway`        |
| Données            | Quatre construits sur `data`, comme `dataobject`, et `message`         |
| Artefacts          | `annotation` et `group`                                                |
| Bandes (swimlanes) | `pool` et `lane`                                                       |
| Chorégraphies      | `choreographytask`, `subchoreography` et `callchoreography`            |
| Conversations      | `conversation` et deux types construits dessus                         |

Ce sont les groupes sous lesquels les applications énumèrent les types. La référence du langage énumère chaque nom, avec les sous-processus parmi les activités ([Types des bibliothèques intégrées](../dsl/built-in-library-kinds.md#bpmn)), et dit ce qui est dessiné à partir de quel fait ([Ce que dessinent les bibliothèques intégrées](../dsl/library-drawings.md#bpmn)).

Un type construit sur un autre en prend les faits, donc un `usertask` a le `loop` d’une tâche. La notation est faite de dessins originaux, composés à partir des 65 parties de la bibliothèque.

`event`, `gateway` et `data` indiquent `abstract: true`. Aucun élément n’est l’un d’eux :

```text
"bpmn:event" is what other kinds are built on; write one of them: bpmn:start, bpmn:catch,
bpmn:throw, bpmn:boundary or bpmn:end
```

## Les faits d’une activité

| Fait           | Valeurs                                      | Dessiné au bas du bloc                                               |
| -------------- | -------------------------------------------- | -------------------------------------------------------------------- |
| `loop`         | `none`, `standard`, `parallel`, `sequential` | Une flèche de boucle, des traits verticaux ou des traits horizontaux |
| `compensation` | `true` ou `false`                            | Un symbole de retour en arrière                                      |

Un `task`, un `subprocess`, un `callactivity` et les types construits dessus acceptent les deux. Les trois types de chorégraphie acceptent `loop`.

`calls` dit ce qu’appelle un type d’appel. La première valeur est celle qu’il a sans ce fait :

| Type               | Valeurs de `calls`                                                            |
| ------------------ | ----------------------------------------------------------------------------- |
| `callactivity`     | `process`, `task`, `usertask`, `manualtask`, `scripttask`, `businessruletask` |
| `callchoreography` | `choreography`, `choreographytask`                                            |
| `callconversation` | `conversation`, `collaboration`                                               |

Un `process`, une `choreography` et une `collaboration` se dessinent avec un plus.

## Les faits d’un événement

`trigger` est le symbole dans l’anneau d’un événement. Chaque type d’événement a ses propres valeurs, et la première est celle qu’il a sans ce fait :

| Type       | Valeurs de `trigger`                                                                                                         |
| ---------- | ---------------------------------------------------------------------------------------------------------------------------- |
| `start`    | `none`, `message`, `timer`, `conditional`, `signal`, `multiple`, `parallelmultiple`, `error`, `escalation`, `compensation`   |
| `catch`    | `message`, `timer`, `conditional`, `link`, `signal`, `multiple`, `parallelmultiple`                                          |
| `throw`    | `none`, `message`, `escalation`, `compensation`, `link`, `signal`, `multiple`                                                |
| `boundary` | `message`, `timer`, `escalation`, `error`, `cancel`, `compensation`, `conditional`, `signal`, `multiple`, `parallelmultiple` |
| `end`      | `none`, `message`, `escalation`, `error`, `cancel`, `compensation`, `signal`, `terminate`, `multiple`                        |

Un `start` et un `boundary` acceptent aussi `interrupting`. Avec `interrupting false`, l’anneau est en tirets.

Un `boundary` s’écrit avec `on` et son activité. Cela dit à quoi il appartient, mais c’est toujours la vue qui le place ([Éléments attachés](../dsl/attached-elements.md)).

## Les autres faits

| Fait                 | Types                                   | Ce qu’il dit                                                        |
| -------------------- | --------------------------------------- | ------------------------------------------------------------------- |
| `instantiate`        | `receivetask`, `eventbased`             | Il démarre une nouvelle instance de processus                       |
| `parallel`           | `eventbased`                            | Un branchement de départ attend tous ses événements                 |
| `collection`         | `dataobject`, `datainput`, `dataoutput` | C’est une collection : trois traits                                 |
| `state`              | `dataobject`, `datainput`, `dataoutput` | Son état, dessiné sous son nom : `[paid]`                           |
| `multiple`           | `pool`                                  | Plusieurs participants d’une même sorte : trois traits              |
| `party`, `initiator` | Les trois types de chorégraphie         | Les pools de ses bandeaux, et celui dont le bandeau n’est pas ombré |

`party` s’écrit une fois pour chaque pool : `party buyer party seller` ([Faits des types](../dsl/kind-facts.md)).

## Lignes

Une `->` simple entre des nœuds de flux est un flux de séquence. La bibliothèque lui donne deux faits ([Lignes simples](relationships.md#lignes-simples)) :

| Fait            | Dessiné comme                                               |
| --------------- | ----------------------------------------------------------- |
| `condition "…"` | Un petit losange au début d’un flux qui part d’une activité |
| `default true`  | Une barre oblique en travers du début du flux               |

Les quatre types de relations :

| Type               | Dessinée comme                                          |
| ------------------ | ------------------------------------------------------- |
| `messageflow`      | En tirets, d’un cercle vide à une pointe de flèche vide |
| `association`      | En pointillé                                            |
| `dataassociation`  | En pointillé, avec une pointe de flèche ouverte         |
| `conversationlink` | Une ligne épaisse                                       |

Deux d’entre eux acceptent un fait :

- Un `messageflow` nomme le `message` qu’il transporte, un `bpmn:message`.
- Une `association` dit `towards none`, `towards target` ou `towards both`, ce qui lui donne ses pointes de flèche. Le type indique `twoWay: "towards both"` ([Faits](relationships.md#faits)).

## Fragments

| Fragment            | Ce qu’il ajoute                                                                                  |
| ------------------- | ------------------------------------------------------------------------------------------------ |
| Approval loop       | Un début par message, une tâche de vérification et un branchement exclusif qui ramène en arrière |
| Task with a timeout | Une tâche utilisateur avec un événement de bordure à minuterie, qui mène à une tâche d’escalade  |

## Importer et exporter

| Quoi                     | Ce que cela fait                                                                                       |
| ------------------------ | ------------------------------------------------------------------------------------------------------ |
| L’importation BPMN       | Écrit ces types et leurs faits, et garde chaque identifiant sous la forme `prop "bpmn.id"`             |
| L’exportation BPMN       | Réécrit les types et les faits sous forme d’éléments et d’attributs de BPMN                            |
| L’importation draw.io    | Lit la palette BPMN de draw.io comme ces types : ses symboles comme des faits, ses couloirs comme `in` |
| La correspondance `bpmn` | Consigne le type pour chacun des 39 types d’éléments de BPMN, comme `userTask`                         |

## Les noms d’avant la version 1.1

Avant la version 1.1, la bibliothèque avait une forme pour chaque symbole, comme `user_task` et `start_event_timer`, et une ligne `message`. Son `renamed` énumère 140 types de ce genre et 2 types de relations, si bien qu’un ancien nom est une erreur qui dit quoi écrire ([Types renommés](manifest.md#types-renommés)) :

```text
"bpmn:user_task" was renamed: write bpmn:usertask
```

[Le code de DiaDraw](../guide/code.md#les-bibliothèques-quun-script-écrit) dit quel script écrit la bibliothèque.

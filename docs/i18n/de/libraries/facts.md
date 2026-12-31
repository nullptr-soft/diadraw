# Fakten im Manifest

Ein Fakt ist eine Angabe, die ein Element oder eine Linie über sich selbst macht, etwa `trigger message`. Eine Bibliothek sagt unter `facts`, welche Fakten ihre Arten annehmen. [Fakten einer Art](../dsl/kind-facts.md) in der Sprachreferenz sagt, wie ein Dokument sie schreibt.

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

## Wo Fakten deklariert werden

| `facts` unter                            | Deklariert die Fakten                                                                |
| ---------------------------------------- | ------------------------------------------------------------------------------------ |
| Einer Art in `kinds`                     | Der Elemente dieser Art                                                              |
| Einer Form in `shapes`, die eine Art ist | Der Elemente, die mit dieser Form als Art deklariert sind                            |
| Einer Beziehungsart in `relationships`   | Der Linien dieser Art                                                                |
| `plainRelationship`                      | Einfacher Linien (`->` oder `<->`), deren Quelle von einer Art dieser Bibliothek ist |

Eine Form ist eine Art, wenn sie `kind` hat und keine Art in `kinds` ihren Namen trägt. Die Fakten einer Form, die keine Art ist, erreichen kein Element, und `lib build` warnt vor ihnen.

Eine Art, die auf einer anderen aufbaut, hat die Fakten aller Arten, auf denen sie aufbaut, die der nächstliegenden zuerst. Das gilt für `kind` einer Form und für eine Art, die ein Dokument deklariert.

## Die Schlüssel eines Fakts

Jeder Fakt ist ein Name und ein Objekt mit diesen Schlüsseln:

| Schlüssel     | Inhalt                                                                                                                                                        |
| ------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `values`      | Die Wörter, die der Fakt annimmt, als Liste                                                                                                                   |
| `type`        | `bool`, `text`, `element` oder `elements`, für einen Fakt, der keine Liste von Wörtern annimmt                                                                |
| `default`     | Der Wert eines Fakts, den ein Element oder eine Linie nicht angibt                                                                                            |
| `description` | Was der Fakt sagt. Die Vervollständigung zeigt es neben dem Namen des Fakts, und der Bereich Properties als Tooltip der Auswahlliste für einen `element`-Fakt |

Ein Fakt hat `values` oder `type`, nie beides. `default` und `description` sind optional. Was ein Dokument schreibt, hängt davon ab, was von beidem er hat:

| Der Fakt hat       | Ein Dokument schreibt                                        | Sein `default`      |
| ------------------ | ------------------------------------------------------------ | ------------------- |
| `values`           | Eines der Wörter: `trigger message`                          | Einer der `values`  |
| `type: "bool"`     | `true` oder `false`: `interrupting false`                    | `true` oder `false` |
| `type: "text"`     | Einen Text in Anführungszeichen: `condition "missing items"` | Eine Zeichenkette   |
| `type: "element"`  | Ein Element: `initiator buyer`                               | Keins               |
| `type: "elements"` | Ein Element pro Angabe: `party buyer party seller`           | Keins               |

## Namen, die ein Fakt nicht haben kann

Der Name eines Fakts ist ein Bezeichner. Er kann kein Wort sein, das die Sprache schon anders liest:

| Worttyp                                           | Wörter                                                                                                                  |
| ------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------- |
| Eine Angabe                                       | `classifier`, `shape`, `tag`, `description`, `style`, `prop`, `multiplicity`, `on`, `in`, `source`, `target`, `port`    |
| Ein Fakt eines Endes                              | `navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`                                                         |
| Ein Wort, das eine Anweisung beginnt              | `group`, `use`, `import`, `model`, `view`, `theme`, `kind`                                                              |
| Das eigene Wort des Artblocks                     | `compartment`                                                                                                           |
| Das Wort, das ein Szenario deklariert             | `scenario`                                                                                                              |
| Aus Kompatibilitätsgründen reserviert             | `attribute`, `method`                                                                                                   |
| Ein Stilschlüssel eines Elements oder einer Linie | `fill`, `dashed`, `participant` und die übrigen: Ein Stilschlüssel ist Aussehen, und Aussehen gehört in einen Stilblock |

Vier davon sind alte Schreibweisen: `shape` und `style` an einer Deklaration, `port` als Angabe und `use`. Die Sprache liest sie noch, um zu sagen, was jetzt zu schreiben ist.

Gib einem `elements`-Fakt einen Namen in der Einzahl, denn ein Dokument schreibt ihn einmal pro Element.

## Ein Fakt und ein Abschnitt mit demselben Namen

Ein Textfakt und die Zeile eines Abschnitts werden beide `name "text"` geschrieben. Deshalb hat keine Art einen Fakt und einen Abschnitt mit demselben Namen, die Arten mitgezählt, auf denen sie aufbaut.

Ob eine Angabe das eine oder das andere ist, entscheidet die Art. Die Angabe ist der Fakt der Art, wenn die Art einen mit diesem Namen deklariert, sonst ihr Abschnitt.

## Was lib build und lib add melden

`lib build` lehnt eine Bibliothek ab, die in den Fakten einer Art, einer Form, einer Beziehungsart oder von `plainRelationship` einen Fehler hat. Ebenso `lib add` mit dem Ordner der Bibliothek, denn es baut sie.

| Der Fehler                                                | Die Meldung                                                                   |
| --------------------------------------------------------- | ----------------------------------------------------------------------------- |
| Weder `values` noch `type` oder beides                    | `A fact has either values or a type`                                          |
| Ein `type`, der keiner der vier ist                       | `A fact's type is bool, text, element or elements`                            |
| Ein Wert, der zweimal aufgeführt ist                      | `Value "timer" is listed twice`                                               |
| Ein Standardwert, den der Fakt nicht annimmt              | `Default "never" is not one of the fact's values`                             |
| Ein Standardwert an einem `element`- oder `elements`-Fakt | `An element fact has no default`                                              |
| Ein Name, der eine Angabe oder reserviert ist             | `"on" is a clause of every declaration and cannot be a fact`                  |
| Ein Name, der ein Stilschlüssel ist                       | `"fill" is a style key, a look written in a style rule, and cannot be a fact` |
| Ein Fakt und ein Abschnitt mit demselben Namen            | `"notes" is a fact of the kind, so it cannot name a compartment too`          |

Der Wortlaut der letzten Meldung hängt davon ab, wo die beiden aufeinandertreffen: Beim Fakt einer Form und einem Abschnitt ihrer Art lautet sie `"notes" is a compartment of the kind it draws, so it cannot name a fact too`.

Beide Befehle melden auch einen Namen, der kein Bezeichner ist, Werte, die keine Liste von Wörtern sind, und einen Standardwert vom falschen Typ.

Bei einem fertig gebauten Bundle mit einem Fehler aus dieser Tabelle lehnt `lib add` die Datei ab und nennt den ersten Fehler:

```text
lib add: team-flows.json is not a DiaDraw library: kinds.event.facts.trigger.default: Default "never" is not one of the fact's values
```

### Wovor lib build warnt

Eine Warnung hält nichts an: Die Bibliothek wird gebaut, und `lib add` fügt sie hinzu. `lib build` warnt bei einer Deklaration von Fakten in drei Fällen:

| Der Fall                                           | Die Warnung                                                                                                              |
| -------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------ |
| Ein Schlüssel eines Fakts, der keiner der vier ist | `Unknown fact key "note"`                                                                                                |
| Fakten an einer Form, die kein `kind` hat          | `A shape with facts needs a kind: without one no element is declared with the shape`                                     |
| Fakten an einer Form mit dem Namen einer Art       | `A kind has this shape's name, and the name means the kind, so the shape's facts are not read: declare them on the kind` |

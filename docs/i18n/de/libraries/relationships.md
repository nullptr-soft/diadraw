# Beziehungsarten im Manifest

Eine Bibliothek fügt unter `relationships` Linienarten hinzu. Ein Dokument schreibt eine davon in einem Pfeil, mit dem Alias der Bibliothek ([Beziehungsarten](../dsl/relationship-kinds.md)):

```json
"relationships": {
  "calls": {
    "label": "Calls",
    "description": "A request that waits for its answer",
    "style": { "endArrow": "block" },
    "facts": { "cached": { "type": "bool", "default": false } },
    "factStyles": { "cached": { "dashed": "1" } }
  }
}
```

```
import "team-shapes@^0.1" as team

model {
  web = system "Web"
  api = system "API"
  web -[team:calls]-> api "orders" cached true
}
```

Die Linie hat eine gefüllte dreieckige Pfeilspitze und ist gestrichelt, weil sie `cached` angibt.

## Die Schlüssel einer Beziehungsart

| Schlüssel                         | Was sie sagen und wo sie erklärt sind                                                                                                             |
| --------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------- |
| `label`, `description`            | Ihr Name dort, wo Linienarten aufgeführt sind, und ein Satz über sie. Ohne `label` die ID wie ein Titel geschrieben, mit großen Anfangsbuchstaben |
| `style`                           | Wie die Linie gezeichnet wird: [Die Zeichnung](#die-zeichnung)                                                                                    |
| `facts`, `factStyles`, `twoWay`   | Was eine Linie angeben kann und was ein Fakt zeichnet: [Fakten](#fakten)                                                                          |
| `ends`                            | Was die Art über ihre beiden Enden sagt: [Vorgegebene Enden](#vorgegebene-enden)                                                                  |
| `endArrows`, `sourceArrows`       | Was eine Multiplizität an einem Ende zeichnet: [Pfeilspitzen für Multiplizitäten](#pfeilspitzen-für-multiplizitäten)                              |
| `row`                             | Der Abschnitt, der das Ziel der Linie nennen kann: [Eine Linie, die auch eine Zeile ist](#eine-linie-die-auch-eine-zeile-ist)                     |
| `connects`                        | Die Elementarten, die sie verbindet: [Auf der Zeichenfläche gezogene Linien](#auf-der-zeichenfläche-gezogene-linien)                              |
| `targetFacts`, `participationEnd` | Was eine Notation anhand der Linie zeichnet: [Was eine Notation liest](#was-eine-notation-liest)                                                  |

Einen Schlüssel, den es nicht kennt, etwa ein vertipptes `styel`, meldet `lib build` an einer Beziehungsart nicht. Es warnt bei einem solchen Schlüssel in `style`, in `facts`, in `connects`, in einem Ende und in der Pfeilspitze eines Endes.

## Die Zeichnung

`style` enthält [Stilschlüssel für Linien](../dsl/line-style-keys.md), jeden mit einer Zeichenkette als Wert: `"style": { "dashed": "1", "endArrow": "none" }`. Ein Stilblock für die Art geht vor: `style relationship team:calls { … }`.

| In `style`                              | Was `lib build` sagt                                            |
| --------------------------------------- | --------------------------------------------------------------- |
| Ein Schlüssel, den eine Linie nicht hat | Eine Warnung                                                    |
| `labelAt`, `align`, `verticalAlign`     | Eine Warnung: Wo eine Beschriftung steht, bestimmt das Dokument |
| Ein Wert, der keine Zeichenkette ist    | Ein Fehler                                                      |

## Fakten

`facts` deklariert, was eine Linie der Art angeben kann, so wie `facts` einer Elementart es für deren Elemente tut ([Fakten im Manifest](facts.md)). Die beiden anderen Schlüssel gehören dazu:

| Schlüssel    | Was er sagt                                                                                             |
| ------------ | ------------------------------------------------------------------------------------------------------- |
| `factStyles` | Die Stilschlüssel, die ein Fakt der Linie hinzufügt, wenn die Linie ihn angibt und er nicht `false` ist |
| `twoWay`     | Die Faktenangabe, die sagt, dass die Linie auf beide Enden zeigt                                        |

`twoWay` ist für eine Art, deren Richtung ein Fakt ist. `association` aus der Bibliothek bpmn hat es:

```json
"association": {
  "twoWay": "towards both",
  "facts": { "towards": { "values": ["none", "target", "both"], "default": "none" } }
}
```

Ein Dokument schreibt dann `-[bpmn:association]-> … towards both`, und `<-[bpmn:association]->` ist eine Warnung, die diese Schreibweise zeigt. `lib build` prüft, ob `twoWay` einen Fakt der Art mit einer Liste `values` und einen dieser Werte nennt.

## Vorgegebene Enden

`ends` sagt, was die Art über ihre Enden `source` und `target` angibt. `composes` aus der Bibliothek uml ist eine Assoziation, deren Quelle das Ganze ist:

```json
"composes": { "ends": { "source": { "aggregation": "composite" } } }
```

| Schlüssel eines Endes | Inhalt                                                   |
| --------------------- | -------------------------------------------------------- |
| `role`                | Die Rolle des Elements an diesem Ende                    |
| `multiplicity`        | Wie viele es an diesem Ende gibt                         |
| `navigable`           | Ob das andere Ende dieses erreicht                       |
| `aggregation`         | `shared` oder `composite`                                |
| `owned`               | Ob das Ende dem Element am anderen Ende gehört           |
| `qualifiers`          | Die Schlüssel, die das Element am anderen Ende auswählen |

Eigene Angaben einer Linie mit `source …` und `target …` gehen vor dem, was ihre Art vorgibt. [Die Enden einer Beziehung](../dsl/relationship-ends.md) sagt, was jeder Fakt bedeutet und wie er gezeichnet wird.

## Pfeilspitzen für Multiplizitäten

`endArrows` sagt, was eine Multiplizität an einem der Enden statt ihres Textes zeichnet. `relates` aus der Bibliothek er zeichnet damit Krähenfüße:

```json
"endArrows": {
  "1": { "arrow": "ERmandOne" },
  "0..*": { "arrow": "ERzeroToMany" }
}
```

Jeder Eintrag ist eine Multiplizität und ein Objekt mit diesen Schlüsseln:

| Schlüssel | Was er sagt                                                                                                        |
| --------- | ------------------------------------------------------------------------------------------------------------------ |
| `arrow`   | Die [Pfeilspitze](../dsl/line-style-keys.md#die-enden), die an einem Ende mit dieser Multiplizität gezeichnet wird |
| `fill`    | `false` zeichnet die Pfeilspitze leer                                                                              |
| `text`    | Was statt der Multiplizität geschrieben wird. `""` schreibt nichts                                                 |

- Ein Eintrag mit `arrow` und ohne `text` schreibt nichts: Die Pfeilspitze sagt es schon.
- Eine Multiplizität ohne Eintrag wird als Text geschrieben.
- Ein Ende mit einer Raute oder einer eigenen Pfeilspitze behält sie, und seine Multiplizität wird als Text geschrieben.
- `sourceArrows` enthält dasselbe für das Quellende und geht dort vor `endArrows`.

Der Bereich Properties bietet in den Feldern der Enden einer Linie die Multiplizitäten an, die eine Pfeilspitze zeichnen.

## Eine Linie, die auch eine Zeile ist

`row` nennt einen Abschnitt der Quelle der Linie, der ebenfalls das Ziel der Linie nennen kann. `provides` aus der Bibliothek uml hat `"row": "provided"`: Eine Komponente kann eine Schnittstelle mit ihrem Namen aufführen und eine Linie zu ihr haben.

| Mit `row`                                                                      | Was geschieht                                                 |
| ------------------------------------------------------------------------------ | ------------------------------------------------------------- |
| Eine Ansicht zeichnet die Linie, und die Quelle führt den Namen des Ziels auf  | Die Zeile wird weggelassen, der Name steht also nur einmal da |
| Die Quelle führt den Namen eines Elements auf, zu dem keine solche Linie führt | Eine Warnung, die die zu schreibende Linie zeigt              |
| Eine Notation zeichnet die Art des Ziels als Zeilen (`listed`)                 | Die Linie wird als Zeile ihrer Quelle gezeichnet              |

Die Warnung gilt einem Namen, den ein Element einer Art dieser Bibliothek schreibt und den ein Element einer Art mit `listed` trägt. `lib build` prüft, ob eine Art der Bibliothek den Abschnitt deklariert. [Bereitgestellte und benötigte Schnittstellen](../dsl/provided-and-required-interfaces.md) zeigt `row` in der Anwendung, und [Was nur eine Notation zeichnet](notation-drawings.md#schnittstellen-als-listen) erklärt `listed`.

## Auf der Zeichenfläche gezogene Linien

`connects` sagt, welche Linie ein Paar von Elementen bekommt, wenn sie auf der Zeichenfläche gezogen wird:

```json
"connects": [{ "source": ["entity", "associative"], "target": ["relationship"] }]
```

- Jedes Paar hat `source`, `target` oder beides, und jede Seite führt Arten auf. Eine weggelassene Seite nimmt jedes Element an.
- Ein Name ist eine Art dieser Bibliothek, wenn sie eine mit diesem Namen hat. Sonst ist er eine eingebaute Art wie `port`.
- Das erste Paar, das beide Enden annimmt, gewinnt, in der Reihenfolge der Bibliotheken und jedes Manifests.
- Ein Paar, das die Enden nur andersherum annimmt, dreht die Linie um.

Eine Linie zwischen Elementen, die kein Paar annimmt, ist eine einfache Linie.

## Was eine Notation liest

Zwei Schlüssel sagen in der eigenen Zeichnung der Bibliothek nichts. Erst eine Notation der Bibliothek zeichnet nach ihnen ([Was nur eine Notation zeichnet](notation-drawings.md)):

| Schlüssel          | Was er sagt                                                                                   |
| ------------------ | --------------------------------------------------------------------------------------------- |
| `targetFacts`      | Ein Fakt, den die Linie ihrem Ziel gibt, wenn sie selbst einen anderen angibt                 |
| `participationEnd` | `source` oder `target`: das Ende, das zählt, an wie vielen Beziehungen eine Entität teilnimmt |

Mit `"targetFacts": { "identifying": "weak" }` aus der Bibliothek er wird das Ziel einer identifizierenden Linie als `weak` gezeichnet. Wie, sagen die `factStyles` einer Notation. `lib build` behandelt einen solchen Fakt als Fakt jeder Art.

`participates` aus der Bibliothek er hat `"participationEnd": "target"`. Eine Notation mit `participation` zeichnet an diesem Ende die Teilnahme nach Chen. Auch der draw.io-Export liest den Schlüssel, für eine Linie, die aus einem draw.io-Import erhalten ist ([ER-Diagramme und draw.io](er-drawio.md#multiplizitäten)).

Der Eintrag einer Notation für eine Beziehungsart kann `style`, `endArrows`, `sourceArrows` und `factStyles` setzen. `participation`, `node` und `nest` gehören nur zu einer Notation, und `lib build` meldet sie an einer Beziehungsart.

## Einfache Linien

`plainRelationship` deklariert die Fakten einer einfachen Linie, `->` oder `<->`, deren Quelle ein Element einer Art dieser Bibliothek ist:

```json
"plainRelationship": {
  "facts": { "condition": { "type": "text" } }
}
```

Ein BPMN-Sequenzfluss ist eine solche Linie: `a -> b condition "paid"`.

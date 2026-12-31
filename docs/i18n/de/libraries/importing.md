# Eine Bibliothek importieren

Ein Dokument nennt jede Bibliothek, die es verwendet, in einer Zeile `import`. Danach schreibt es die Namen der Bibliothek mit ihrem Alias:

```
import "c4"
import "cloud-icons@^2.1" as icons

style gateway { shape icons:gateway }

model {
  web = c4:browserapp "Web shop"
  gateway = component "Gateway"
  web -> gateway
}
```

## Die Zeile import

Ein Import wird als `import "<name>[@<range>]" [as <alias>]` geschrieben. Die Importe stehen vor dem Modell: Einer weiter unten wird auch gelesen, und `diadraw format` verschiebt ihn nach oben.

| Teil         | Was der Teil sagt                                                   |
| ------------ | ------------------------------------------------------------------- |
| `<name>`     | Die Bibliothek, etwa `c4` oder `@acme/cloud-shapes`                 |
| `@<range>`   | Die Versionen, die passen, als [Versionsbereich](#versionsbereiche) |
| `as <alias>` | Der Name, unter dem das Dokument die Namen der Bibliothek schreibt  |

Ohne `as` ist der Alias der letzte Abschnitt des Bibliotheksnamens. Jede Folge von Zeichen, die ein Bezeichner nicht enthalten kann, wird zu einem einzigen `_`. `@acme/cloud-shapes` wird also `cloud_shapes` geschrieben.

Für Aliasse gelten zwei Regeln:

- Ein Alias nennt in einem Dokument eine einzige Bibliothek. Ein zweites `import` mit demselben Alias ist ein Fehler.
- Ein Alias darf nicht `tag` oder `relationship` sein. Das sind Schlüsselwörter eines Selektors, deshalb könnte keine Stilregel die Arten der Bibliothek nennen.

Dasselbe Schlüsselwort liest eine andere Datei des Modells. Eine Zeichenkette, die auf `.draw` endet, nennt eine Datei, jede andere eine Bibliothek: siehe [Modelle in mehreren Dateien](../dsl/models-in-several-files.md).

Die alte Zeile `use` ist ein Fehler, der das `import` zeigt, das du schreiben sollst.

## Die Namen einer Bibliothek in einem Dokument

| Geschrieben               | Wo                                | Was es nennt                                             |
| ------------------------- | --------------------------------- | -------------------------------------------------------- |
| `shape <alias>:<shape>`   | In einem Stilblock                | Eine Form oder eine zusammengesetzte Form der Bibliothek |
| `<id> = <alias>:<kind>`   | Im Modell                         | Eine Elementart, die die Bibliothek hinzufügt            |
| `-[<alias>:<kind>]->`     | In einer Linie des Modells        | Eine Beziehungsart der Bibliothek                        |
| `theme <alias>:<name>`    | Im Dokument oder in einer Ansicht | Ein Design der Bibliothek                                |
| `notation <alias>:<name>` | In einer Ansicht                  | Eine Notation der Bibliothek                             |

Die Sprachreferenz hat zu jedem davon ein Kapitel:

- [Elementarten aus Bibliotheken](../dsl/library-element-kinds.md)
- [Beziehungsarten](../dsl/relationship-kinds.md)
- [Stile und Designs](../dsl/styles-and-themes.md)
- [Notationen](../dsl/notations.md)

Eine Form, die sagt, welche Art sie zeichnet, lässt sich auch als Art schreiben: siehe [Eine Form, die auch eine Art ist](../dsl/library-element-kinds.md#eine-form-die-auch-eine-art-ist).

### Namen, die nicht gefunden werden

Ein Name wird nicht gefunden, wenn seine Bibliothek nicht installiert ist oder keine solche Form oder Art hat. Das Diagramm wird trotzdem gezeichnet:

| Nicht gefunden | Das Element wird gezeichnet als |
| -------------- | ------------------------------- |
| Eine Form      | Die übliche Form seiner Art     |
| Eine Art       | Ein Kasten                      |

Jeder Fall ist eine Warnung in `diadraw check`, in `diadraw render` und im Editor.

## Versionsbereiche

Ein Bereich sagt, welche Versionen der Bibliothek passen. Bereiche folgen semver: `^1`, `~1.2`, `1.x`, `>=1.2 <2`, `1.2 - 1.6`, `^1 || ^2` oder eine genaue Version. Ohne Bereich passt jede Version.

| Die Bibliothek     | Was ihre Version festlegt                                                                                       |
| ------------------ | --------------------------------------------------------------------------------------------------------------- |
| Eingebaut          | Sie kommt mit der App und wird deshalb ohne Bereich geschrieben: `import "uml"`                                 |
| Auf der Festplatte | Die Lockdatei, die [`diadraw lib add`](commands.md) schreibt, legt sie fest, oder ein Bereich, den du schreibst |

Die Apps, die Vervollständigung und die Importer schreiben eine eingebaute Bibliothek immer ohne Bereich. [Eine Bibliothek finden](resolution.md) sagt, welche Version ein Import bekommt.

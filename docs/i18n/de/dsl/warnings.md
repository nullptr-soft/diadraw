# Warnungen

Eine Warnung gilt einer Zeile, die sonst nichts täte oder etwas anderes, als sie sagt. Das Diagramm wird trotzdem gezeichnet. `diadraw check` gibt eine Warnung so aus:

```text
shop.draw:9:11: warning: Unknown style key "fil"; did you mean fill?
```

Unter [Diagnosen](diagnostics.md) stehen die Fehler und wie eine Meldung ihre Zeile und Spalte angibt.

## Arten und Formen

- Eine unbekannte Elementart, mit der Art, die wahrscheinlich gemeint war, oder mit der Art, die eine Form zeichnet, die als Art verwendet wurde.
- Eine Bibliotheksart, deren Alias kein `import` deklariert.
- Eine Art aus einer eingebauten Bibliothek, die ihre Bibliothek nicht hat. Die Warnung zeigt die ähnlichste oder was du statt ihrer Beziehungsart oder ihrer Form schreiben sollst.
- Ein `shape`, das seiner Art widerspricht.

## Schnittstellen

- Eine Linie `uml:provides` oder `uml:requires`, die an etwas anderem als einer Schnittstelle endet.
- Ein Name in der Liste `provided` oder `required` einer Komponente, den eine Schnittstelle trägt, wenn keine Linie dieser Art die beiden verbindet. Die Warnung zeigt die Linie, die du schreiben sollst.

Die Regeln stehen unter [Bereitgestellte und benötigte Schnittstellen](provided-and-required-interfaces.md).

## Stilschlüssel und Farben

- Ein Stilschlüssel, der einem bekannten ähnelt.
- Eine Farbe, die weder hexadezimal noch ein Farbname des Webs ist. Die Warnung zeigt den Namen, der wahrscheinlich gemeint war, das `#`, das ein Hexwert braucht, oder den Namen, vor dem ein `#` steht.
- Ein Farbname in einem Block, der nicht kleingeschrieben ist.
- Ein Wort, wo ein Stilschlüssel eine Zahl erwartet.
- `1` oder `0` in einem Block für einen Schlüssel, der ein- oder ausgeschaltet wird.

## Stilblöcke

- Ein Schlüssel, den eine Notiz, ein Text, ein Rahmen oder ein Pfeil nicht zeichnet.
- Ein Stilblock für eine Art, die kein Element hat und die weder eingebaut noch im Dokument deklariert ist noch aus einer verwendeten Bibliothek kommt.
- Ein Stilblock für einen Tag, den kein Element hat.
- Ein `side` eines Ports, das nicht `north`, `south`, `east` oder `west` ist.
- Ein `side` in einem Block für ein Element oder eine Art, die kein Port ist.

## Eine zweimal geschriebene Angabe

Eine Angabe mit einem einzigen Wert, die zweimal geschrieben ist, ist eine Warnung, und die letzte gültige gewinnt (siehe [Eine zweimal geschriebene Angabe](semantics.md#eine-zweimal-geschriebene-angabe)):

| Wo                                | Was zweimal geschrieben ist                                                                                    |
| --------------------------------- | -------------------------------------------------------------------------------------------------------------- |
| In einer Deklaration              | `description`, `shape`, `style`, `on`, `in` oder ein Schlüssel von `prop`, oder ein Fakt mit einem Wert        |
| In einem Block                    | Ein Schlüssel                                                                                                  |
| In einer Ansicht                  | `layout`, `theme`, `notation` oder `autonumber`                                                                |
| In einer Ansicht, für ein Element | `pin … at`, `size`, `rotate`, `layout of` oder `pin … first` oder `last`                                       |
| In einer Ansicht, für eine Linie  | `route`                                                                                                        |
| Für das Modell                    | Sein Titel oder seine `description`, in derselben ersten Zeile von `model` oder in einem anderen Block `model` |

## Ansichten

- `notation` einer Ansicht, deren Alias kein `import` deklariert oder die ihre Bibliothek nicht hat.
- Eine Ansicht mit einem Umfang, die nichts zeigen kann.
- Ein Element in `include`, das in einem Element liegt, das `exclude` der Ansicht weglässt.
- Eine Art oder ein Tag in `include`, wenn alles davon Gewählte wegfällt und ein Teil nur wegen dem, worin es liegt.

Ein `layout of`, das nichts bewegt, ist auch eine Warnung. Es bewegt nichts:

- In einer Ansicht, deren Layout nicht `layered` ist.
- Für den Umfang der Ansicht selbst. Die Warnung zeigt die Zeile `layout`, die du stattdessen schreiben sollst.
- Für ein Element, das die Ansicht nicht zeichnet oder in dem sie nichts zeichnet.
- Mit einem `spacing`, das zur Ansicht gehört.

Ein `pin … first` oder `last` ist eine Warnung in einer Ansicht, deren Layout nicht `layered` ist, weil sie keine Ebenen hat, und wenn es ein Element zweimal nennt. Wählt ein `tag "…"` in einer von zwei solchen Zeilen ein Element, das auch die andere anheftet, sagt das die spätere Zeile, und sie gewinnt.

Ein `tag "…"` in einem `align` oder in einem `pin … first` oder `last` ist eine Warnung:

- Wenn die Ansicht nichts davon zeichnet, was es auswählt.
- Wenn es zweimal in der Zeile steht oder die Zeile seinen Tag auch ohne die Art hat.
- Wenn alles, was es auswählt, in oder um die anderen Elemente eines `align` liegt.
- Wenn es einem `align` nur ein Element lässt.
- Wenn die Tags in den Zeilen der Ansicht zusammen mehr als 100.000 Elemente auswählen, wobei ein Element für jede Zeile einmal zählt.

## Geschlossene Elemente und Schleifen

- Ein geschlossenes Element mit Kindern (ein vordefinierter Prozess), dessen Inneres keine Ansicht zeichnet: Es gibt weder eine `view … of` dieses Elements noch eine Ansicht, die einen Schritt darin nennt.
- Eine Linie zwischen einem `fc:loop` und einem Schritt darin.

## Importe

- Eine Datei, die von einer Datei zweimal importiert wird.
- Eine Bibliothek, die zwei Dateien in zwei Versionsbereichen verwenden.

## Sequenzansichten und Szenarien

- Ein Teilnehmer, den eine Sequenzansicht ausschließt oder den ihr `include` nicht auswählt.
- Ein `include` in einer solchen Ansicht, das Lebenslinien in einer anderen Reihenfolge aufzählt, als sie gezeichnet werden. Die Warnung zeigt das `order`, das du schreiben sollst.
- `autonumber` in einer Ansicht, die kein Szenario zeichnet.

In einer Ansicht, die ihr Szenario auf den Kästen zeichnet, sind auch das Warnungen:

- `autonumber`, denn dort sind die Nachrichten immer nummeriert.
- Ein `connector` oder ein `route`.
- Jede Nachricht mit einem Ende, das die Ansicht nicht zeichnet.

## Konnektoren

- Ein zweiter `connector` für eine Linie in einer Ansicht. Der letzte gewinnt.
- Ein `route` für eine Linie, die die Ansicht als Konnektoren zeichnet.
- Ein Konnektor mit leerer Beschriftung oder mit einer Beschriftung, die schon Linien zu anderen Elementen haben.
- Ein Konnektor, den die Ansicht nicht zeichnen kann.
- Ein Konnektor bei einer Linie, die an einer Linie endet.

Die Regeln stehen unter [Konnektoren](connectors.md).

## Pfeile

- Ein Pfeil, der an einem Element endet, das die Ansicht nicht zeichnet.
- Derselbe Pfeil, zweimal oder in beiden Richtungen geschrieben, was `{ startArrow classic }` in einem sagt.
- Ein Pfeil von einer Notiz zu dem Element, neben dem sie steht, denn diese Linie ist schon gezeichnet.
- Ein Pfeil zwischen einem Rahmen und einem Element, um das er gezeichnet ist, denn für den Pfeil ist kein Platz.

Die Regeln stehen unter [Pfeile](decoration-arrows.md).

## Beziehungen

`shape` oder `description` bei einer Beziehung wird mit einer Warnung ignoriert.

## Die Notationsprüfung

Auf Wunsch fügt die Notationsprüfung Warnungen hinzu für ein Element, eine Linie oder eine Form, die nicht aus der Bibliothek stammt, aus der die meisten Kästen ihrer Ansicht kommen. Bei Gleichstand entscheidet `notation` der Ansicht.

| Wo                      | Wie du sie startest                     |
| ----------------------- | --------------------------------------- |
| Die Befehlszeile        | `diadraw check --lint`                  |
| Web-App und Desktop-App | **Edit ▸ Check notation**               |
| VS Code                 | Die Einstellung `diadraw.checkNotation` |

Sie ist standardmäßig aus und ändert nichts an der Zeichnung. Siehe [Die Notation einer Ansicht prüfen](../guide/notation-check.md).

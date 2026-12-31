# Name, Beschriftung und Abschnitte einer Art

Vier Schlüssel einer Art sagen, welchen Text ihre Elemente zeigen.

| Schlüssel         | Was er bewirkt                                                              |
| ----------------- | --------------------------------------------------------------------------- |
| `hideName: true`  | Zeichnet ihre Elemente ohne Namen, sofern keiner geschrieben ist            |
| `kindLabel: true` | Zeichnet `label` der Art unter den Namen ihrer Elemente                     |
| `stereotype`      | Beschriftet eine Grenze der Art oder steht als Schlüsselwort über dem Namen |
| `compartments`    | Führt die Abschnitte auf, die ihre Elemente zeichnen                        |

## Kein Name

`hideName: true` zeichnet ihre Elemente ohne Namen, sofern keiner geschrieben ist. Ein Startknoten von `uml` ist `begin = uml:initial`, und `begin = uml:initial "Start"` zeigt Start.

## Die Beschriftung der Art unter dem Namen

`kindLabel: true` zeichnet `label` der Art in der Klassifikatorzeile unter den Namen ihrer Elemente, vor deren Klassifikatoren. `db = gcp:cloudsql "Orders" classifier "PostgreSQL 15"` zeichnet also Orders über `[Cloud SQL: PostgreSQL 15]`.

Ein Element, dessen Name nicht geschrieben ist (`db = gcp:cloudsql`) oder der Beschriftung gleicht, zeichnet die Beschriftung einmal, als seinen Namen.

### Welche Beschriftung gezeichnet wird und wer sie abschalten kann

| Für                                          | Die Beschriftung                                                                 |
| -------------------------------------------- | -------------------------------------------------------------------------------- |
| Eine Bibliotheksart, die darauf aufbaut      | Ihre eigene Beschriftung, sofern sie nicht `kindLabel: false` setzt              |
| Eine Art eines Dokuments, die darauf aufbaut | Die Beschriftung der Bibliotheksart                                              |
| Eine Notation                                | An oder aus in ihrer Zeichnung, wie die Notation es sagt                         |
| Die Elemente, die ein Stilblock erreicht     | An oder aus mit dem ganzen Text der Art: `style gcp:cloudsql { kindText false }` |

[Der Text der Art](../dsl/element-style-keys.md#der-text-der-art) erklärt `kindText`.

### Was die Beschriftung ersetzt

Die Beschriftung tritt neben dem geschriebenen Namen einer Grenze an die Stelle von `stereotype` der Art. Ein Kasten mit Abschnittszeilen zeichnet keine Beschriftung: Er nennt seine Klassifikatoren wie eine Klasse.

`lib build` warnt vor einer Art, die ihre Beschriftung zeichnet, in drei Fällen:

- Sie hat einen Stereotyp, einen eigenen oder den ihrer direkten Grundlage.
- Sie hat Abschnitte, eigene oder die der Arten, auf denen sie aufbaut.
- Sie hat kein eigenes `label`, sodass ihre ID gezeichnet würde, mit großem Anfangsbuchstaben.

Ebenso warnt es vor einer Art, die ihre Beschriftung nur in einer Notation zeichnet, wenn diese sie für die Art oder für eine Art einschaltet, auf der sie aufbaut.

## Stereotyp

| Die Art                           | Wie ihr `stereotype` gezeichnet wird                                                        |
| --------------------------------- | ------------------------------------------------------------------------------------------- |
| Eine Art einer anderen Bibliothek | Ein Element mit Kindern wird als Grenze mit der Beschriftung `Name [stereotype]` gezeichnet |
| Eine Art aus `uml`                | Als ihr Schlüsselwort, `«device»` über dem Namen, mit oder ohne Kinder                      |

## Abschnitte

`compartments` führt der Reihe nach die Abschnitte auf, die ihre Elemente zeichnen. Jeder ist ein Name (`"slot"`) oder ein Objekt mit diesen Schlüsseln:

| Schlüssel             | Was er sagt                                                                                   |
| --------------------- | --------------------------------------------------------------------------------------------- |
| `name`                | Das Wort, mit dem eine Zeile des Abschnitts geschrieben wird: `slot "id = 42"`                |
| `title`               | Die Überschrift des Abschnitts, kursiv: `"extension points"`                                  |
| `keepEmpty: true`     | Zeichnet den Abschnitt auch ohne Zeilen, wie die Attribute einer Klasse                       |
| `placement: "corner"` | Zeichnet ihn in einem gestrichelten Kasten in der rechten oberen Ecke, wie Template-Parameter |

Ein Wort, für das die Art keinen Abschnitt hat, ist ein Fehler. Ein Name kann nicht der einer anderen Angabe (`classifier`, `tag`, `on`, …), eines Linienendfakts (`composite`, …) oder eines Stilschlüssels (`fill`, …) sein.

Eine Art hat höchstens einen Eckabschnitt, die Arten mitgezählt, auf denen sie aufbaut. Die Ecke zeigt nur die Zeilen; `lib build` warnt deshalb bei `title` oder `keepEmpty` dort.

[Die Zeilen schreiben](../dsl/compartments-and-ends.md#die-zeilen-schreiben), im Kapitel der Sprachreferenz über Abschnitte, sagt, wie ein Dokument sie schreibt.

### Abschnitte der Art, auf der sie aufbaut

Eine Art übernimmt die Abschnitte der Bibliotheksarten, auf denen sie aufbaut, vor ihren eigenen, wie eine deklarierte Art. Sie darf einen davon noch einmal aufführen, um ihn zu ändern:

- Der Abschnitt behält den Platz, den ihre Grundlage ihm gegeben hat.
- Was der Eintrag weglässt, bleibt, wie es war, auch die Ecke.
- `"title": ""` entfernt die Überschrift.
- `keepEmpty: false` blendet den Abschnitt aus, wenn er leer ist.

`lib build` warnt bei einem solchen Eintrag, der keine Option angibt.

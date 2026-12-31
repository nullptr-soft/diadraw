# ER-Diagramme und draw.io

Der draw.io-Importer liest die Formen aus der Palette Entity Relation von draw.io als die Arten [der Bibliothek er](er.md). [Der Export](#der-export) schreibt die meisten importierten Formen so, wie sie gezeichnet waren, mit deinen Änderungen.

## Welche Seiten ER-Seiten sind

Der Importer liest Formen nur auf einer ER-Seite so. Eines dieser Anzeichen macht eine Seite dazu:

- Ein Krähenfuß oder eine identifizierende Beziehung.
- Eine schwache oder assoziative Entität.
- Ein Schlüsselattribut oder ein mehrwertiges Attribut.
- Die gestapelte Form Entity der Palette, also eine Liste mit einer Kopfzeile.
- Eine Tabelle, deren Zeilen einen Schlüssel kennzeichnen: `PK`, `FK` oder ein nummeriertes `AK1`.
- Einer der [Kreise von EER](#die-kreise-von-eer), wenn auf der Seite nichts aus einer anderen Bibliothek steht.

Eine Tabelle allein genügt nicht, denn auch Kanban-Boards und T-Diagramme sind Tabellen. Eine unterstrichene oder doppelte Ellipse zählt nur, wenn einfache Linien sie an eine Raute oder einen beschrifteten Kasten binden, denn doppelte Ellipsen werden auch in Flussdiagrammen gezeichnet.

| Auf der Seite steht auch                                                  | Sie wird gelesen als                      |
| ------------------------------------------------------------------------- | ----------------------------------------- |
| UML-Formen, ein Klassenkasten mit Mitgliedern oder ein «keyword»          | UML, und der Import sagt das              |
| Eine doppelte Raute neben einem Terminator und kein anderes ER-Anzeichen  | Ein Flussdiagramm, mit einer Entscheidung |
| Ein Terminator neben jedem anderen ER-Anzeichen außer den Kreisen von EER | Eine ER-Seite                             |

Terminator meint hier jedes Symbol, das nur in Flussdiagrammen gezeichnet wird. Andere Formen auf einer ER-Seite behalten ihre Arten. Die zusammengesetzten Punkte von IDEF1X, eine Seite mit IDEF1X-Tabellen und Bögen werden nicht gelesen.

## Tabellen und Listen

| In draw.io                                                       | Wird gelesen als                                                         |
| ---------------------------------------------------------------- | ------------------------------------------------------------------------ |
| Eine Tabelle mit einer Kopfzeile                                 | `er:entity`                                                              |
| Eine Zeile davon                                                 | Ein `er:attribute`, benannt nach der Namenszelle                         |
| Die Schlüsselspalte einer Zeile                                  | Fakten: `PK` ist `key`, `FK1` ist `foreign`, `AK1` ist `alternate "AK1"` |
| Jede weitere Zelle                                               | Ein Klassifikator des Attributs                                          |
| Eine Zeile der gestapelten Form Entity                           | Ein `er:attribute`                                                       |
| Ein Eintrag einer Form List oder eine Textzelle in einer Tabelle | Ein `er:attribute`                                                       |

Auch das Aussehen des Namens gibt einen Fakt an:

| Der Name ist                                         | Der Fakt       |
| ---------------------------------------------------- | -------------- |
| Unterstrichen                                        | `key true`     |
| Gepunktet unterstrichen                              | `partial true` |
| Gestrichelt, in einer Form List oder einer Textzelle | `derived true` |

Die Zeilen einer Zelle Entity, die mehrere Attribute enthält, haben kein eigenes Aussehen.

Eine Zeile behält den Text ihrer Schlüsselspalte als `prop "drawio.key"`, wenn er mehr sagt als die Fakten der Zeile, zum Beispiel `FK1`.

## Kästen, Rauten und Ellipsen

| In der Notation von Chen                                                        | Wird gelesen als                                               |
| ------------------------------------------------------------------------------- | -------------------------------------------------------------- |
| Ein beschrifteter Kasten mit Linien                                             | `er:entity`                                                    |
| Eine Raute                                                                      | Ein `er:relationship`, mit `identifying`, wenn sie doppelt ist |
| Eine Ellipse, mit einer einfachen Linie an eine Entität oder Beziehung gebunden | Ein `er:attribute` davon                                       |
| Eine Ellipse, an ein Attribut gebunden                                          | Ein Teil dieses Attributs                                      |
| Eine unterstrichene oder gepunktet unterstrichene Ellipse                       | Ein Attribut mit `key` oder mit `partial`                      |
| Eine gestrichelte oder eine doppelte Ellipse                                    | Ein Attribut mit `derived` oder mit `multivalued`              |

- Die einfache Linie, die eine Ellipse bindet, sagt, wem das Attribut gehört, daher wird sie nicht als Linie gelesen.
- Der doppelte Kasten einer schwachen Entität bleibt, wie er gezeichnet ist, und gibt keinen Fakt an, denn eine Entität ist durch ihre identifizierende Beziehung schwach.
- Eine Raute bleibt ein Element, auch wenn nur zwei Entitäten daran teilnehmen, daher geht weder ihr Name noch ein Attribut verloren.

## Linien

| Eine Linie                                                              | Wird gelesen als                                  |
| ----------------------------------------------------------------------- | ------------------------------------------------- |
| Zwischen einer Entität und einer Beziehung                              | `er:participates`, von der Entität zur Beziehung  |
| Zwischen Entitäten oder Attributen oder jede andere mit einem Krähenfuß | `er:relates`, mit der Multiplizität an jedem Ende |

Eine Linie `er:relates` bleibt durchgezogen oder gestrichelt, wie sie gezeichnet ist. `identifying` wird nie erraten, denn Linien in draw.io sind standardmäßig durchgezogen.

### Die Beschriftungen von Chen

Eine Multiplizität sagt, wie viele von ihrem Ende für eines vom anderen teilnehmen. Jede Beschriftung von Chen kommt also an das Ende, das sie zählt, egal wo sie gezeichnet ist:

| Auf die Linie gezeichnet                           | Wird gelesen als                                                                                     |
| -------------------------------------------------- | ---------------------------------------------------------------------------------------------------- |
| Ein Verhältnis: `1`, `N` oder `M`                  | Das Ende bei der Entität, wie geschrieben                                                            |
| Ein Paar: `(1,1)` oder `(4,N)`                     | Das Ende bei der Beziehung, als Bereich: `1` oder `4..*`                                             |
| Eine doppelte Linie                                | Totale Teilnahme: `1..*` am Ende bei der Beziehung, sofern kein Paar es angibt                       |
| Eine einfache Linie                                | Nichts über das Ende bei der Beziehung                                                               |
| Ein Bereich, zum Beispiel `1..N`                   | Das Ende, an dem er steht, als `1..*`                                                                |
| Eine andere Beschriftung am Ende bei der Beziehung | Eine Rolle der Entität oder ein Teil der Beschriftung der Linie. Der Import sagt, wie viele es waren |

## Subtypen

### Die Kreise von EER

Ein kleiner Kreis mit der Beschriftung `d`, `o`, `U` oder `∪` wird als `er:category` gelesen. Er hat einfache oder doppelte Linien zu einem beschrifteten Kasten über sich und zu anderen unter sich, bei einer Vereinigung zu mehreren darüber und einem darunter.

| In draw.io                              | Wird gelesen als                                                                                         |
| --------------------------------------- | -------------------------------------------------------------------------------------------------------- |
| `o` im Kreis                            | `overlap overlapping`                                                                                    |
| Die doppelte Linie zum Supertyp         | `complete true`                                                                                          |
| Die Beschriftung der Linie zum Supertyp | Der Name der Menge. Die anderen Beschriftungen dieser Linie sind die Beschreibung der Menge              |
| Die Linie zu einem Subtyp               | Eine Linie `er:subtype` von ihm zum Supertyp, mit der Menge in `in` und mit ihren eigenen Beschriftungen |
| Das Teilmengenzeichen, `⊂` oder `⊃`     | Nichts Eigenes: Die Art der Linie sagt es. Der Import weist darauf hin                                   |

In einer Vereinigung sind die Rollen vertauscht. Die Linie zum einzigen Subtyp ergibt den Namen der Menge und `complete true`, und jede Linie zu einem Supertyp ist eine Linie `er:subtype`.

Die ID der Menge kommt von ihrem Supertyp oder, bei einer Vereinigung, vom Subtyp, wie in `EMPLOYEESet`.

### Die verschachtelten Kästen von Barker

Ein unbeschrifteter Kasten, der einen beschrifteten `mxgraph.er.anchor` und weitere Kästen enthält, ist ein Supertyp in der Notation von Barker. Er wird als Entität gelesen, benannt nach dieser Form. Jeder Kasten darin ist eine Entität daneben, mit einer Linie `er:subtype` zu ihr.

## Die Notation der Ansicht

| Die Seite hat                                                                                      | Ihre Ansicht bekommt |
| -------------------------------------------------------------------------------------------------- | -------------------- |
| Rauten von Chen, gebundene Ellipsen oder Kreise von EER und nichts aus einer Notation mit Tabellen | `notation er:chen`   |
| Verschachtelte Subtypen nach Barker und keine Tabelle oder Form von Chen                           | `notation er:barker` |

Eine Tabelle, ein Krähenfuß und eine Linie direkt zwischen zwei Entitäten gehören zu einer Notation mit Tabellen. Auf einer Seite in der Notation von Chen behält jedes Attribut seinen Platz als `pin`.

## Der Export

| Die Form                                | In draw.io                                                                                                                                             |
| --------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Importiert aus draw.io                  | So, wie sie gezeichnet war, mit deinen Änderungen, außer den [Ellipsen von Chen](#importierte-formen-von-chen) und den [Subtypen](#subtypen-im-export) |
| Eine Entität oder Beziehung aus DiaDraw | Ein Kasten mit einer Textzeile für jedes Attribut                                                                                                      |
| Eine Linie aus DiaDraw                  | Krähenfüße an ihren Enden oder eine Beschriftung, wie [unten](#multiplizitäten)                                                                        |

Eine Entität, die in DiaDraw geschrieben ist, verliert in draw.io die Typen ihrer Attribute und deren Schlüsselzeichen. Nach dem erneuten Import ist sie ein einfacher Kasten und kein `er:entity`. Auch ein Attribut, das du zu einer importierten Entität hinzufügst, ist eine Textzeile, ohne Typ und Fakten.

Eine Ansicht mit `notation` wird so geschrieben, als hätte sie keine, und der Export [weist darauf hin](notation-drawings.md#der-drawio-export). Importierte Formen behalten ihr eigenes Aussehen, daher kommen Kästen, Rauten und Ellipsen von Chen als solche zurück, außer den Kreisen von EER.

### Die Zeilen einer importierten Tabelle

| Teil der Zeile      | Was geschrieben wird                                                                                            |
| ------------------- | --------------------------------------------------------------------------------------------------------------- |
| Die Schlüsselspalte | Der aus draw.io behaltene Text, solange er dasselbe sagt wie die Fakten der Zeile, sonst deren Zeichen: `PK,FK` |
| Der Name            | Fett und unterstrichen bei einem Schlüssel, wie in der Palette von draw.io                                      |

Fremdschlüssel behalten ihre Nummern.

### Multiplizitäten

Eine in DiaDraw gezeichnete Linie hat an jedem Ende mit einer Multiplizität einen Krähenfuß, auch auf einer Seite in der Notation von Chen. An einer importierten Linie bekommt ein Ende, das mit einem Krähenfuß gezeichnet ist, einen neuen, wenn du seine Multiplizität änderst. Eine Multiplizität an jedem anderen Ende ist eine Beschriftung, ebenso eine, die kein Krähenfuß zeichnet.

- Am Ende bei der Beziehung ist die Beschriftung ein Paar `(min,max)`, damit sie an dasselbe Ende zurückkommt.
- Ein bloßes „viele“, `*` oder `N`, wird dort als `(0,N)` geschrieben und kommt als `0..*` zurück.
- Eine doppelte Linie wird zu einer einfachen, wenn das Minimum dieses Endes nicht mehr 1 oder mehr ist.

### Importierte Formen von Chen

Eine importierte Form von Chen behält ihr Aussehen, und das Aussehen folgt den Fakten, die du änderst:

- Eine Ellipse kommt als Zeile innerhalb ihres Besitzers zurück, ohne ihre Linie, ihren Platz und ihre Größe. Der Kasten des Besitzers wächst, damit sie hineinpasst.
- Die Unterstreichung und die Strichelung einer Ellipse kommen aus ihrem eigenen Stil oder aus ihren Fakten.
- Der zweite Umriss einer doppelten Ellipse oder einer doppelten Raute folgt nur ihrem Fakt.

Eine Ellipse innerhalb ihres Besitzers kennzeichnet keine ER-Seite mehr. Nach dem erneuten Import wird die Seite nur dann so gelesen, wenn sie ein anderes Anzeichen hat, zum Beispiel eine doppelte Raute.

### Subtypen im Export

Kreise von EER und verschachtelte Kästen von Barker werden nicht so geschrieben, wie sie gezeichnet waren:

- Die Menge ist eine Ellipse mit ihrem Namen, und keine Linie endet an ihr. Ihr `complete` und ihr `overlap` gehen verloren.
- Jeder Subtyp ist ein eigener Kasten mit einer einfachen Linie direkt zu seinem Supertyp.

Nach dem erneuten Import wird keines von beiden als Subtypen gelesen. Eine in DiaDraw geschriebene Menge wird genauso exportiert. Von einem `er:arc` bleibt nur der Name, als Text: Sein Bogen und seine Punkte gehen verloren.

### Unterstreichungen und Strichelungen

Die Unterstreichung eines Schlüssels oder Teilschlüssels und die Strichelung eines abgeleiteten Attributs werden nur in Zellen geschrieben, die aus draw.io stammen:

- Beides an einer Ellipse, einer Textzelle, einem Eintrag einer Form List und einer einzeiligen Zelle Entity.
- Nur die Unterstreichung in der Zeile einer Tabelle.

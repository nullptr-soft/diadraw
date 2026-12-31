# Vervollständigen beim Tippen

Während du im Textbereich tippst, bietet eine Liste unter der Schreibmarke an, was dort passt: die Anweisungen, die ein Block annimmt, die Arten und Angaben eines Elements, die Namen der erreichbaren Elemente, die Werte eines Stilschlüssels, die Bibliotheken, die ein `import` nennen kann. Wähle einen Eintrag, und DiaDraw schreibt ihn für dich.

## Probiere es aus

Setze die Schreibmarke in eine leere Zeile innerhalb eines Blocks `model { }`.

1. Tippe `shop =`. Die Liste öffnet sich mit den Arten, die ein Element haben kann.
2. Tippe ein Leerzeichen und `sy`. Die Liste schrumpft auf `system`. Drücke die Eingabetaste, um es zu schreiben.
3. Tippe ` "Shop"` und ein Leerzeichen. Die Liste zeigt die Angaben, die eine Deklaration annimmt.
4. Tippe `de` und drücke Tab. Die Liste schreibt `description`.

Die Zeile lautet jetzt `shop = system "Shop" description`, bereit für die Beschreibung in Anführungszeichen.

## Wann sich die Liste öffnet

Die Liste öffnet sich von selbst, wo etwas passt:

| Nach der Eingabe                    | Zum Beispiel                               | Die Liste zeigt                           |
| ----------------------------------- | ------------------------------------------ | ----------------------------------------- |
| Des ersten Buchstabens eines Wortes | `v` am Anfang der Datei                    | `view`                                    |
| Eines Leerzeichens                  | `shop = system "Shop"` und ein Leerzeichen | Die Angaben, die eine Deklaration annimmt |
| `=`                                 | `shop =`                                   | Die Arten                                 |
| `:`                                 | `uml:`                                     | Die Arten der Bibliothek                  |
| `.`                                 | `shop.`                                    | Die Mitglieder des Elements               |
| `[`                                 | `-[`                                       | Die Linienarten                           |
| Eines öffnenden `"`                 | `import "`                                 | Die Bibliotheken                          |

Um sie selbst zu öffnen, drücke Ctrl+Leertaste oder wähle **Edit ▸ Show completions**. Auf dem Mac öffnet sie auch ⌥Esc.

Direkt nach einem schließenden Anführungszeichen bleibt die Liste geschlossen, die Eingabetaste beendet dort also die Zeile. Tippe ein Leerzeichen, um zu sehen, was folgen kann.

Tippst du weiter, filtert das die Liste, der beste Treffer steht zuerst. Die Liste schließt sich, wenn die Schreibmarke das Wort verlässt, wenn nichts mehr passt und bei Esc. Nach Esc bleibt sie geschlossen, während du das Wort zu Ende tippst, und öffnet sich beim nächsten wieder.

## Die Tasten

| Taste                 | Was sie tut                                                                    |
| --------------------- | ------------------------------------------------------------------------------ |
| ↑ und ↓               | Wählen den Eintrag darüber oder darunter, auch über die Enden der Liste hinweg |
| Bild auf und Bild ab  | Verschieben die Auswahl um eine Seite                                          |
| Eingabetaste oder Tab | Schreibt den ausgewählten Eintrag                                              |
| Esc                   | Schließt die Liste                                                             |

Auch ein Klick auf einen Eintrag schreibt ihn. Ein Eintrag ersetzt das ganze Wort, in dem die Schreibmarke steht, auch den Teil danach.

Solange die Liste offen ist, schreibt die Eingabetaste den ausgewählten Eintrag und beendet die Zeile nicht. Drücke zuerst Esc, um die Zeile zu beenden, wie sie ist.

## Was sie wo anbietet

Neben einem Eintrag sagt die Liste, was er ist: Art und Beschriftung eines Elements, was eine Art aus einer Bibliothek zeichnet, die Version einer Bibliothek und ihr Inhalt.

### In einem Modell

| Wo die Schreibmarke steht                                                    | Was die Liste anbietet                                                                                    |
| ---------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------- |
| Am Anfang einer Zeile                                                        | Die Elemente, um von einem aus eine Linie zu beginnen, `group` und die Fragmente der Bibliotheken         |
| Nach `=`                                                                     | Die eingebauten Arten, deine eigenen und den Alias jeder importierten Bibliothek (`uml:`) für deren Arten |
| Nach einer Art oder in einer Zeile, die unter der Deklaration eingerückt ist | Die noch nicht geschriebenen Angaben, etwa `description`, `tag` und `in`                                  |
| Nach einem Pfeil                                                             | Die Elemente, die die Linie erreichen kann, jedes mit dem kürzesten Namen, der es von dort erreicht       |
| Nach `-[`                                                                    | Die Linienarten: `async` und die der Bibliotheken                                                         |
| Nach einem `.`, der einen Namen beginnt                                      | Die Elemente der obersten Ebene, von dort aus benannt (`.db`)                                             |

Eine Klasse bekommt unter den Angaben auch die Wörter für ihre Abschnitte: `attribute`, `method` und `parameter`.

Ein Fragment ist ein fertiges Stück Diagramm aus einer Bibliothek, etwa `c4:context`. Es schreibt mehrere Zeilen und wählt darin den ersten Namen aus, damit du ihn überschreiben kannst. Die Bibliotheken `bpmn`, `c4`, `cmmn` und `dmn` haben Fragmente.

### In einer Ansicht

| Wo die Schreibmarke steht     | Was die Liste anbietet                                                            |
| ----------------------------- | --------------------------------------------------------------------------------- |
| Am Anfang einer Zeile         | Die Anweisungen einer Ansicht, etwa `include`, `layout` und `theme`               |
| Nach `include` oder `exclude` | Die Elemente, die Arten, `*` und `tag`; nach `include` auch `**`                  |
| Nach `align` oder `pin`       | Die Elemente, die Arten, `tag` und die Wörter, die die Zeile beenden, etwa `last` |
| Nach `layout`                 | Die Layouts und ihre Optionen, `direction` und `spacing`                          |
| Nach `direction`              | `down`, `left`, `right` und `up`                                                  |
| Nach `theme`                  | Die Designs                                                                       |
| Nach `notation`               | Die Notationen der importierten Bibliotheken, etwa `er:chen`                      |

### In einem Stilblock

| Wo die Schreibmarke steht   | Was die Liste anbietet                                                                                                |
| --------------------------- | --------------------------------------------------------------------------------------------------------------------- |
| Nach `style`                | Was ein Block gestalten kann: Elemente und benannte Linien, Arten, `*`, `relationship`, `tag`, `port`                 |
| Am Anfang einer Zeile darin | Die Schlüssel für das, was der Block gestaltet: die eines Kastens (`fill`, `shape`) oder die einer Linie (`endArrow`) |
| Nach einem Schlüssel        | Seine Werte: die Formen nach `shape`, die Linienenden nach `endArrow`                                                 |
| Nach `labelAt`              | `start`, `middle` und `end` für eine Linie; `inside` und `outside` für einen Port                                     |

Zwei Schlüssel werden nur angeboten, wo sie gelten: `side` in einem Block, der Ports gestaltet, und `labelAt` in einem, der Linien oder Ports gestaltet.

### In einem Szenario

| Wo die Schreibmarke steht                    | Was die Liste anbietet                                                             |
| -------------------------------------------- | ---------------------------------------------------------------------------------- |
| Am Anfang eines Schritts                     | Die Teilnehmer, die Rahmen (`alt`, `loop`), die Schrittwörter (`note`) und `found` |
| Nach einem Pfeil                             | Die Teilnehmer, `lost` und `new`                                                   |
| Nach `new`                                   | Die Teilnehmer, die noch nicht mitgewirkt haben                                    |
| Nach `activate`, `deactivate` oder `destroy` | Die Teilnehmer                                                                     |
| Nach `over`, `left of` oder `right of`       | Die Teilnehmer                                                                     |

### In Anführungszeichen

| Wo die Schreibmarke steht | Was die Liste anbietet                                                                |
| ------------------------- | ------------------------------------------------------------------------------------- |
| In `import "…"`           | Die Bibliotheken, jede mit ihrer Version und ihrem Inhalt                             |
| In `tag "…"`              | Die Tags, die der Rest des Dokuments verwendet, dann die Farb-Tags (`grey`, `red`, …) |

Wo DiaDraw einer Bibliothek einen kurzen Alias gibt, schreibt die Wahl der Bibliothek auch den Alias: `import "flowchart" as fc`. Der Alias entfällt, wenn die Zeile schon ein `as` hat und wenn das Dokument die Arten der Bibliothek mit ihrem vollen Namen schreibt (`flowchart:process`).

## Was die Liste weglässt

Die Liste folgt den Regeln der Sprache. Sie lässt weg, was der Text ablehnen oder wovor er warnen würde:

- ein Aussehen in einer Deklaration, etwa `shape`, denn das gehört in einen Stilblock;
- eine Linienart nach `=`;
- nach `new` einen Teilnehmer, der schon mitgewirkt hat;
- eine Schreibweise, die die Sprache abgeschafft hat;
- alles, was eine Anweisung beginnt, in einer Zeile, die unter einer anderen Anweisung eingerückt ist.

Einige Regeln, die von der Reihenfolge der Schritte eines Szenarios abhängen, bleiben den Diagnosen überlassen, etwa wenn ein Teilnehmer genannt wird, den ein Schritt darüber zerstört hat.

## In den anderen Editoren

Die Liste kommt aus einem einzigen Mechanismus im Kern von DiaDraw, deshalb zeigen die Web-App, die Desktop-App und der Editor des Confluence-Makros dieselben Einträge in derselben Reihenfolge. VS Code bekommt sie über den Sprachserver und zeigt sie in seiner eigenen Liste mit seinen eigenen Tasten. Den Entwurf beschreibt [ein Vervollständigungsmechanismus für alle Editoren](../decisions/one-completion-engine-for-every-editor.md).

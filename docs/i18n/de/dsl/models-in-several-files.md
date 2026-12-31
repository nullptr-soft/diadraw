# Modelle in mehreren Dateien

Ein Modell lässt sich auf mehrere Dateien aufteilen. `import` liest eine andere `.draw`-Datei und fügt dieser Datei hinzu, was jene deklariert. So können viele Dateien ein Modell zeichnen, das an einer Stelle gepflegt wird:

```
// people.draw
model {
  customer = person "Customer"
  bank = system "Bank" tag "external"
}
```

```
// checkout.draw
import "people.draw"

model {
  shop = system "Shop"
  customer -> shop "buys from"
  shop -> bank "takes payments"
}

view checkout { include * }
```

## Was eine Importzeile nennt

`import` importiert auch eine Bibliothek (`import "uml"`, siehe [Eine Bibliothek importieren](../libraries/importing.md)). Eine Zeichenkette, die auf `.draw` endet, nennt eine Datei, jede andere eine Bibliothek. Der Pfad einer Datei endet also immer auf `.draw`.

Die Zeichenkette ist der Pfad der Datei vom Ordner der Datei aus, in der sie steht, auf jedem System mit `/` zwischen den Ordnern: `"people.draw"`, `"shared/people.draw"`, `"../model/people.draw"`.

| Geschrieben                               | Ergebnis                                                                                   |
| ----------------------------------------- | ------------------------------------------------------------------------------------------ |
| `as` nach einer Datei                     | Ein Fehler: Die Namen einer Datei werden so verwendet, wie sie dort stehen                 |
| Ein absoluter Pfad, eine URL oder ein `\` | Ein Fehler, damit sich ein Ordner mit Dateien überall öffnen lässt, wo er ausgecheckt wird |

`import` liest hier eine `.draw`-Datei. Eine Datei eines anderen Formats nach DiaDraw zu bringen (draw.io, PlantUML, Mermaid, …) heißt, sie mit den Importern umzuwandeln (siehe [Regeln für das Zurückschreiben](round-trip-rules.md)). Eine `import`-Zeile führt sie nicht aus.

## Was ein Import mitbringt

| Aus der importierten Datei                          | Kommt mit                                        |
| --------------------------------------------------- | ------------------------------------------------ |
| Ihre Importe von Bibliotheken                       | Ja                                               |
| Ihre Arten, Designs und Stilblöcke                  | Ja                                               |
| Ihr Modell: Elemente, Linien, Gruppen und Szenarien | Ja                                               |
| Was die Datei selbst importiert                     | Ja                                               |
| Ihre Ansichten                                      | Nein: Jede Datei zeichnet ihre eigenen Ansichten |
| Das `theme`, das sie wählt                          | Nein                                             |

## Ein gemeinsamer Namensraum

Importierte IDs werden so verwendet, wie sie dort stehen (`customer`, nicht `people.customer`): Die Dateien teilen sich einen Namensraum.

| In zwei Dateien deklariert                                               | Ergebnis                                                                              |
| ------------------------------------------------------------------------ | ------------------------------------------------------------------------------------- |
| Ein Element, eine benannte Linie, ein Szenario, eine Art oder ein Design | Ein Fehler, der die andere Datei nennt                                                |
| Linien ohne Namen zwischen denselben zwei Elementen                      | Sie werden nummeriert, wie in einer einzigen Datei                                    |
| Ein `group "Backend"`                                                    | Zwei Rahmen mit der Beschriftung Backend, wie bei zwei solchen Gruppen in einer Datei |

Gruppen sind keine Namen. In eine Gruppe kommt ein Element in der Datei, die diese Gruppe deklariert.

Ein Name aus einem Import darf keine Art dieser Datei oder eines anderen Imports sein und umgekehrt: Der Fehler sagt, welche Datei was deklariert.

## Bibliotheken in mehreren Dateien

| Zwei Dateien importieren                         | Ergebnis                                     |
| ------------------------------------------------ | -------------------------------------------- |
| Dieselbe Bibliothek unter demselben Alias        | Erlaubt                                      |
| Zwei verschiedene Bibliotheken unter einem Alias | Ein Fehler beim `import`                     |
| Zwei Versionsbereiche einer Bibliothek           | Eine Warnung, die sagt, welcher gelesen wird |

## Stilblöcke

Stilblöcke aus einem Import stehen vor den eigenen der Datei. Setzen beide denselben Schlüssel, gewinnen also die eigenen.

Jede Datei prüft ihre eigenen Stilblöcke gegen das, was sie deklariert und importiert. Um ein Aussehen in einer eigenen Datei zu teilen, schreibe Blöcke für Tags und Arten (`style tag "external" { … }`). Ein Block für ein Element, das erst die importierenden Dateien deklarieren, führt zu einer Warnung, wenn die Datei mit dem Block geöffnet ist, nicht in den Dateien, die sie importieren.

## Einmal gelesene Dateien, Zyklen und Fehler

| Fall                                                                                       | Ergebnis                                            |
| ------------------------------------------------------------------------------------------ | --------------------------------------------------- |
| Eine Datei, die mehrere der Dateien importieren, die ein Dokument importiert               | Sie wird einmal gelesen                             |
| Eine Datei, die eine Datei importiert, die sie wiederum importiert, auch über viele Umwege | Ein Fehler, der die ganze Kette nennt               |
| Eine Datei, die von derselben Datei zweimal importiert wird                                | Eine Warnung                                        |
| Eine Datei, die sich nicht lesen lässt                                                     | Ein Fehler bei ihrem Pfad                           |
| Ein Fehler in einer importierten Datei                                                     | Ein Fehler mit Namen, Zeile und Spalte dieser Datei |
| Eine Warnung in einer importierten Datei                                                   | Sie erscheint, wenn diese Datei geöffnet ist        |
| Ein Import in einem neuen Dokument                                                         | Ein Fehler, bis das Dokument gespeichert ist        |

Der Fehler einer importierten Datei lautet `people.draw:3:5: …`. Ein neues Dokument hat noch keinen Ordner, deshalb sind seine Importe Fehler.

## Auf der Zeichenfläche

Auf der Zeichenfläche kannst du ein importiertes Element in eine Ansicht aufnehmen, anheften, drehen, verbinden, in der Größe ändern und seine Linien führen: Diese Anweisungen stehen in dieser Datei.

Eine Änderung an dem, was der Import deklariert, wird mit einer Meldung abgelehnt, die die zu öffnende Datei nennt. DiaDraw schreibt nie etwas Importiertes in diese Datei. Abgelehnt werden diese Änderungen:

- ein importiertes Element umbenennen oder löschen
- es im Bereich Properties bearbeiten
- ihm ein Kind hinzufügen
- ein Element in eine importierte Gruppe setzen
- einen Stilblock bearbeiten, den der Import mitgebracht hat

## Woher importierte Dateien gelesen werden

Die Web-App liest die importierten Dateien von dort, wo das Diagramm geöffnet wurde:

| Wo das Diagramm geöffnet wurde                        | Woher seine Importe gelesen werden                                                                       |
| ----------------------------------------------------- | -------------------------------------------------------------------------------------------------------- |
| Eine Datei in der Desktop-App                         | Aus dem Ordner der Datei                                                                                 |
| Dieser Browser, Google Drive oder OneDrive            | Aus den anderen Diagrammen dort: `import "people.draw"` findet das Diagramm `people`                     |
| Eine Datei, die einzeln in einem Browser geöffnet ist | Von nirgends: Die Seite darf keinen Ordner dieser Datei lesen, ihre Importe lassen sich also nicht lesen |

Die Apps lesen die importierten Dateien neu, wenn sich eine auf der Festplatte ändert. Der Language Server liest sie bei jeder Bearbeitung.

Manche Werkzeuge bekommen einen Text ohne eine Datei, von der aus sie Importe lesen könnten: das Formatieren einer Zeichenkette über die C-ABI, die Python-Bibliothek und das `parse` des WebAssembly-Moduls. Ein solches Werkzeug meldet die Importe des Textes als Fehler und schreibt die `import`-Zeilen unverändert zurück.

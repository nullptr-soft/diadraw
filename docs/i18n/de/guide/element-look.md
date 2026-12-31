# Das Aussehen eines Elements

Ein Element bekommt sein Aussehen vom Design und von den Stilblöcken für seine Art und seine Tags. Sein eigenes Aussehen steht in dem Stilblock, der es nennt, und der Bereich Properties schreibt diesen Block für dich.

```diadraw example
style shop.db {
  shape cylinder
  fill "#f5a623"
  strokeWidth 3
}

model {
  shop = system "Shop" {
    web = container "Web app"
    db = container "Orders DB"
    web -> db "writes"
  }
}

view main {
  include shop.web shop.db
}
```

Wähle ein Element aus. **Shape** steht unter **General** im [Bereich Properties](element-properties.md), der Rest seines Aussehens unter **Appearance**. [Stile und Designs auf der Zeichenfläche](styles-and-themes.md#was-wann-verwenden) sagt, wann ein Stilblock für eine Art oder einen Tag der bessere Platz ist, und [Linienenden und Linienstile](line-styles.md) behandelt das Aussehen einer Linie.

## Form

**Shape** nimmt eine Grundform wie `cylinder` oder `hexagon` oder die Form einer Bibliothek an und schreibt `shape …` in den Block des Elements. Es ist eine Auswahlliste, die auch einen getippten Namen annimmt: die Grundformen und die Formen aus den Bibliotheken des Dokuments. Leer bedeutet die Form der Art.

## Die Rubrik Appearance

Jede Einstellung schreibt einen Schlüssel im Block des Elements und lässt die übrigen Schlüssel, wie sie sind.

| Gruppe                   | Einstellungen                                                                                                                                       |
| ------------------------ | --------------------------------------------------------------------------------------------------------------------------------------------------- |
| Der Kasten               | **Fill**, **Line**, **Line width**, **Line style**, **Rounded**, **Opacity**                                                                        |
| **Text**                 | **Text colour**, **Size**, **Style** (fett, kursiv, unterstrichen), **Kind text**, **Align**, **Vertical**, **Label beside**, **Label above/below** |
| **Port**, bei einem Port | Seine Seite, **Side**, und ob sein **Name** innerhalb oder außerhalb seines Besitzers steht                                                         |

Zeig auf den Titel einer Einstellung, um ihren Schlüssel im Text zu sehen, etwa `strokeWidth`.

| Ziel                                                      | So geht es                                                                                                         |
| --------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------ |
| Die Art neben dem Namen ausblenden                        | Nimm das Häkchen bei **Kind text** weg: `[Container: Java]` zeigt `[Java]`, und der Block bekommt `kindText false` |
| Einen Schlüssel setzen, für den es keine Einstellung gibt | Tippe ihn bei **Other** ein, als `key=value;…`                                                                     |
| Den eigenen Block des Elements entfernen                  | Klicke auf **Clear style**                                                                                         |

### Woher ein Wert kommt

Jeder Schlüssel trägt einen Vermerk, der sagt, woher sein Wert kommt:

| Vermerk      | Der Wert kommt aus                                             |
| ------------ | -------------------------------------------------------------- |
| **Override** | Dem eigenen Block des Elements                                 |
| **Kind**     | Einem Stilblock für seine Art oder dem Aussehen der Art selbst |
| **Tag**      | Einem Stilblock für einen seiner Tags                          |
| **Shared**   | Einem anderen Stilblock, der gilt, etwa `style *`              |
| **View**     | Dem Design, das diese Ansicht wählt                            |
| **Theme**    | Dem Design des Dokuments                                       |

Die Schaltfläche neben der Einstellung ändert sich mit dem Vermerk:

| Schaltfläche | Wirkung                                                                                                           |
| ------------ | ----------------------------------------------------------------------------------------------------------------- |
| **+**        | Überschreibt den Schlüssel für dieses Element: Sie öffnet die Einstellung, und der gewählte Wert wird geschrieben |
| **↶**        | Nimmt die Überschreibung heraus. Zeig zuerst darauf, um den Wert zu sehen, zu dem der Schlüssel zurückkehrt       |

Eine Einstellung auf ihren Standard zurückzusetzen nimmt ihren Schlüssel ebenfalls heraus.

## Farben

Eine Farbe, die das Element nicht setzt, zeigt die, mit der die Zeichenfläche es zeichnet, mit dem Vermerk **Inherited**: Sie kommt aus dem Design oder aus einem Stilblock. Eine Farbschaltfläche öffnet eine Palette.

| In der Palette | Wirkung                                                                                                |
| -------------- | ------------------------------------------------------------------------------------------------------ |
| Ein Farbfeld   | Setzt die Farbe: Graustufen von Weiß bis Schwarz, dann helle, kräftige und dunkle Töne von zehn Farben |
| **Custom…**    | Macht aus der Palette einen Farbwähler für jede andere Farbe                                           |
| **Inherited**  | Entfernt den Schlüssel, die Farbe kommt also wieder aus dem Design oder einem Stilblock                |

Dieselben Farbfelder zu wählen hält die Farben über Elemente und Diagramme hinweg einheitlich.

### Jede andere Farbe

| Im Farbwähler                 | Wirkung                                                                |
| ----------------------------- | ---------------------------------------------------------------------- |
| Das Quadrat                   | Wählt Sättigung und Helligkeit. Auch die Pfeiltasten bewegen es        |
| Der Schieberegler             | Wählt den Farbton                                                      |
| Das Feld                      | Nimmt eine Hexfarbe an oder den Namen einer Webfarbe wie `forestgreen` |
| **Use** oder die Eingabetaste | Schreibt die Farbe                                                     |
| **Back**                      | Kehrt zu den Farbfeldern zurück                                        |

Ein im Feld getippter Name wird als Name geschrieben, und die Farbschaltfläche zeigt ihn in seiner Farbe.

## Was der Bereich schreibt

| Wann                                            | Im Text                                                                           |
| ----------------------------------------------- | --------------------------------------------------------------------------------- |
| Die erste Änderung am Aussehen des Elements     | Sein Block wird über das Modell geschrieben                                       |
| Eine Einstellung kehrt zu ihrem Standard zurück | Ihr Schlüssel wird entfernt, und mit dem letzten Schlüssel verschwindet der Block |
| Das Element wird umbenannt                      | Der Block folgt dem neuen Namen                                                   |
| Das Element wird gelöscht                       | Der Block wird auch gelöscht                                                      |

In einem aus draw.io importierten Diagramm hat der Import jedes Aussehen einmal geschrieben, samt Form, im Block eines Tags wie `style tag "blue ellipse" { … }`. Eine Änderung im Bereich kommt in den eigenen Block des Elements und geht ihm vor.

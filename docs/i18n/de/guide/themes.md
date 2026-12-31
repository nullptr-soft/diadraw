# Designs auf der Zeichenfläche

Ein **Design** bestimmt den Hintergrund, die Schriften und die Farben, mit denen jede Art beginnt. Du kannst eines der eingebauten Designs für das ganze Dokument oder für eine Ansicht wählen und aus jedem ein eigenes machen. Jede Wahl landet in deinem Text.

```diadraw example
theme blueprint

model {
  customer = person "Customer"
  shop = system "Shop"
  bank = system "Bank" tag "external"
  customer -> shop "orders from"
  shop -> bank "charges cards at"
}
```

Bei [Stile und Designs auf der Zeichenfläche](styles-and-themes.md) geht es um Stilblöcke, die das Aussehen einer Art, eines Tags oder eines einzelnen Elements ändern. Die [DSL-Referenz](../dsl/your-own-themes.md) enthält alle Schlüssel eines Designs.

## Ein Design wählen

Klicke auf eine leere Stelle der Zeichenfläche. Solange nichts ausgewählt ist, zeigt der Bereich Properties das Dokument.

| Ziel                                              | So geht es                                                                          | Im Text                                 |
| ------------------------------------------------- | ----------------------------------------------------------------------------------- | --------------------------------------- |
| Das Design des Dokuments festlegen                | Wähle unter **General** im Feld **Theme** einen Namen oder gib ihn ein              | `theme ocean`                           |
| Zum Design `default` zurückkehren                 | Leere **Theme**                                                                     | Die Anweisung wird entfernt             |
| Dieser Ansicht ein eigenes Design geben           | Wähle unter **Advanced** im Feld **This view's theme** einen Namen oder gib ihn ein | `theme forest` in der Ansicht           |
| Der Ansicht wieder das Design des Dokuments geben | Leere **This view's theme**, das dann **Document default** zeigt                    | Die Anweisung der Ansicht wird entfernt |

Beide Felder nennen die eingebauten Designs und die Designs, die das Dokument deklariert. Das Design einer Bibliothek gibst du mit ihrem Alias ein, wie in `acme:corporate`.

**View ▸ Appearance…** hat eine kürzere Auswahl, **Diagram theme**. **Light** entfernt die `theme`-Anweisung des Dokuments, und **Dark** schreibt `theme dark`. Ein dritter Eintrag zeigt ein anderes Design, wenn das Dokument eines gewählt hat.

### Die Notation dieser Ansicht

**This view's notation**, ebenfalls unter **Advanced**, zeichnet die Arten einer Bibliothek in dieser Ansicht anders: Wählst du `er:chen`, steht `notation er:chen` in der Ansicht. Das Feld nennt die Notationen der Bibliotheken, die das Dokument importiert, und ein leeres zeigt **Library default**. Siehe [Notationen](../dsl/notations.md).

## Eingebaute Designs

Jedes Design legt seinen eigenen Hintergrund fest, ein Diagramm sieht also in einer hellen oder dunklen App und in einer exportierten Datei gleich aus. Jedes Design nach `mono` hält für jede Beschriftung einen Kontrast von mindestens 4,5:1 zu ihrem Untergrund ein.

| Design      | Hintergrund | Aussehen                                                                         |
| ----------- | ----------- | -------------------------------------------------------------------------------- |
| `default`   | hell        | Schiefergrau und Blau, das Design aller Ansichten, bis du ein anderes wählst     |
| `dark`      | dunkel      | Die Standardfarben auf einer dunklen Schieferseite                               |
| `mono`      | hell        | Schwarz auf Weiß mit grauen Füllungen, für den Druck                             |
| `ocean`     | hell        | Cyan und Blaugrün auf einer blassen blauweißen Seite                             |
| `forest`    | hell        | Smaragdgrün auf einer sanften grünweißen Seite                                   |
| `sunset`    | hell        | Warme Orangetöne und Rosé auf einer cremefarbenen Seite                          |
| `lavender`  | hell        | Violett und Lila auf einer fliederweißen Seite                                   |
| `sand`      | hell        | Erdige Brauntöne und Steingrau auf einer warmen beigen Seite                     |
| `graphite`  | hell        | Neutrale Grautöne mit einem himmelblauen Akzent, für technische Dokumente        |
| `pastel`    | hell        | Für jede Art ein anderer sanfter Pastellton, mit dunklem Text                    |
| `vivid`     | hell        | Für jede Art eine andere kräftige Farbe, mit weißem Text                         |
| `contrast`  | hell        | Schwarz auf Weiß mit kräftigen Füllungen und größerem Text, für Barrierefreiheit |
| `blueprint` | dunkel      | Weiße Linien auf Blaupausenblau                                                  |
| `midnight`  | dunkel      | Violett und Fuchsia auf einer fast schwarzen Indigoseite                         |
| `aurora`    | dunkel      | Blaugrün und Violett auf einer dunklen meergrünen Seite                          |
| `ember`     | dunkel      | Orange und Rot auf einer dunkelbraunen Seite                                     |
| `terminal`  | dunkel      | Phosphorgrün auf Schwarz                                                         |
| `drawio`    | hell        | Die Standardwerte von draw.io, Schwarz auf Weiß in Helvetica 12px                |

Ein eigenes Design kann mit jedem von ihnen beginnen: `theme brand extends blueprint { … }`.

### Das draw.io-Design

Ein aus draw.io importiertes Diagramm wählt `drawio`. Darunter sind die Blöcke, die der Import geschrieben hat, das eigene Aussehen jedes Elements, und das Diagramm wird in jeder Ansicht so gezeichnet, wie draw.io es zeichnet. In einer Ansicht ändert `theme drawio` nur deren Farben und Schriften; siehe [Aus draw.io importierte Diagramme](../dsl/drawio-diagrams.md#das-design-drawio).

## Ein eigenes Design

Gib in **Theme** oder **This view's theme** einen Namen ein, den noch kein Design trägt, etwa `night`. DiaDraw deklariert es für dich, ausgehend von dem Design, das es ersetzt, und wählt es aus:

```
theme night extends dark {}

theme night
```

Solange die Ansicht mit einem Design gezeichnet wird, das das Dokument deklariert, zeigt **Advanced** dieses Design als **Theme night** in vier Teilen:

| Teil           | Was es ändert                                                                       |
| -------------- | ----------------------------------------------------------------------------------- |
| **Name**       | Den Namen des Designs, ein Wort, das kein anderes Design trägt                      |
| **Extends**    | Das Design, mit dem es beginnt. Leer bedeutet `default`                             |
| **Theme keys** | Die eigenen Schlüssel des Designs: Hintergrund, Schriften und einige weitere Farben |
| **Rules**      | Die `style`-Regeln des Designs für Arten und Tags                                   |

Eingebaute Designs und Designs aus Bibliotheken lassen sich nicht direkt bearbeiten, und **Advanced** sagt das auch. Lege ein eigenes Design an, das eines von ihnen erweitert. Ein Design aus einer importierten Datei wird in jener Datei umbenannt und entfernt.

### Ein Design umbenennen und entfernen

Um ein Design umzubenennen, gib in **Name** ein anderes Wort ein. Jede Ansicht, jedes andere Design und die `theme`-Anweisung des Dokuments, die es nennen, übernehmen den neuen Namen.

**Remove theme** unter den Regeln nimmt die Deklaration des Designs aus dem Text. Was das Design verwendet hat, bekommt stattdessen das Design, das es erweitert, das Diagramm behält also so viel von seinem Aussehen wie möglich:

| Das entfernte Design          | Es wird ersetzt durch |
| ----------------------------- | --------------------- |
| `night extends dark`          | `dark`                |
| `night`, das keines erweitert | Das Design `default`  |

Der Bereich zeigt das Design, mit dem die Ansicht gezeichnet wird. Um ein anderes umzubenennen oder zu entfernen, wähle es zuerst für die Ansicht. Ein einziges **Undo** nimmt ein Umbenennen oder Entfernen zurück, überall, wo es etwas geändert hat.

### Schlüssel eines Designs

Jeder Schlüssel erscheint mit seinem Namen, etwa **Font family**, **Small text size** und **Boundary text**. Zeige mit der Maus auf einen Namen, um seinen Schlüssel im Text zu sehen, etwa `fontFamily`. Die [DSL-Referenz](../dsl/your-own-themes.md#schlüssel-eines-designs) sagt, was jeder Schlüssel färbt.

| Schlüssel                                 | Seine Einstellung                                                                |
| ----------------------------------------- | -------------------------------------------------------------------------------- |
| Eine Farbe, etwa **Background**           | Ein Farbknopf mit der vorgegebenen Palette und **Custom…** für jede andere Farbe |
| **Font family** und die beiden Textgrößen | Ein Textfeld                                                                     |

Ein Schlüssel, den das Design nicht festlegt, zeigt **Inherited**: Er kommt aus dem Design, das es erweitert. Das **×** neben einem Farbknopf entfernt den Schlüssel, und das Design fällt auf jenen Wert zurück. Schlüssel, die der Bereich nicht nennt, bleiben erhalten.

### Regeln

**Rules** ist eine Liste wie die [Stilblöcke](styles-and-themes.md#stilblöcke) des Dokuments, mit einer Zeile für jede Regel des Designs. Wähle den Selektor einer Zeile oder gib ihn ein, öffne die Zeile mit **▸**, um ihre Schlüssel zu ändern, und entferne sie mit **−**.

| Eine Regel kann nennen                                     | Eine Regel kann nicht                                 |
| ---------------------------------------------------------- | ----------------------------------------------------- |
| `*`, eine Art, ein Tag, `relationship`, eine Beziehungsart | Ein einzelnes Element oder eine einzelne Linie nennen |
| Jeden Stilschlüssel außer `shape`                          | Eine Form festlegen                                   |

Das `fontColor` einer Person färbt ihre Beschriftung nur, wenn eine `shape` sie als gefüllten Kasten zeichnet. Die Beschriftung der Strichfigur liegt auf der Zeichenfläche, wie jede Beschriftung außerhalb ihrer Form (die eines Akteurs, die unter einem Symbol), und wird in `labelText` gezeichnet.

## Das Aussehen der Zeichenfläche

**Appearance** im selben Bereich und der Dialog **View ▸ Appearance…** ändern, wie die Zeichenfläche das Diagramm zeigt:

| Einstellung          | Was sie tut                                                                               | Im Text                       |
| -------------------- | ----------------------------------------------------------------------------------------- | ----------------------------- |
| **Canvas workspace** | Macht die Zeichenfläche um das Diagramm hell oder dunkel oder lässt sie dem Editor folgen | Nichts: Die App merkt es sich |
| **Show kind text**   | Ohne Häkchen schreibt kein Element seine Art neben seinen Namen                           | `style * { kindText false }`  |
| **Preview export**   | Öffnet den Exportdialog                                                                   | Nichts                        |

Ist das Häkchen bei **Show kind text** entfernt, erscheint `[Container: Java]` als `[Java]`. Setzt du es wieder, verschwindet der Block, und ein Stilblock für eine Art oder ein Element kann den Text weiterhin nur für diese ein- oder ausschalten.

Nur das Design und die Stile des Diagramms ändern die Farben einer exportierten Datei. **View ▸ Theme** ist das helle oder dunkle Aussehen der App selbst und ändert kein Diagramm.

Die Felder hier werden so übernommen, wie es die Seite über Stile unter [Eine Änderung übernehmen](styles-and-themes.md#eine-änderung-übernehmen) sagt, und der Text ändert sich so wenig wie möglich: siehe [Was mit deinem Text geschieht](styles-and-themes.md#was-mit-deinem-text-passiert).

# Was ist neu

Was jede Version von DiaDraw gebracht hat, die neueste zuerst, und was in einem Diagramm aus einer älteren Version zu ändern ist.

Die [Web-App](https://nullptr-soft.github.io/diadraw/app/) ist immer die neueste Version. Die Desktop-App und die Befehlszeile stehen auf [der Release-Seite](https://github.com/nullptr-soft/diadraw/releases), auf der nicht jede Version liegt. **Help ▸ About DiaDraw** zeigt deine Version.

## Ein älteres Diagramm öffnen

DiaDraw hat Version 1.0 noch nicht erreicht, seine Sprache ändert sich also noch.

### Was jetzt ein Fehler ist

Der Fehler zeigt, was du schreiben sollst, und der Rest des Diagramms wird weiter gezeichnet. All das kam mit 0.0.27:

| Vorher                                                          | Jetzt                                                                                                                     |
| --------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| `use "uml"`                                                     | `import "uml"`                                                                                                            |
| Mehrere Anweisungen in einer Zeile                              | [Eine Anweisung pro Zeile](../dsl/lines.md#4-eine-anweisung-pro-zeile)                                                    |
| `tag "x"` unter einem Element, nicht eingerückt                 | [Darunter eingerückt](../dsl/lines.md#2-eine-tiefer-eingerückte-zeile-setzt-die-anweisung-fort)                           |
| Ein Element in einer Person, einer Entscheidung oder einem Port | [Daneben](../dsl/what-can-contain-other-elements.md)                                                                      |
| `n = note "…"` im Modell                                        | [Eine Notiz in der Ansicht](annotating-a-view.md)                                                                         |
| Ein `uml`-Pin oder -Eintrittspunkt für sich allein              | [In seiner Aktion oder seinem Zustand](uml.md#pins-eintrittspunkte-und-austrittspunkte)                                   |
| Ein aus draw.io importiertes Diagramm                           | Importiere es noch einmal, oder verschiebe das Aussehen in Stilblöcke unter [`theme drawio`](themes.md#das-drawio-design) |

### Was anders gezeichnet wird

Hier gibt es keine Fehler:

| Seit        | Was                                          | Jetzt                                                                                               |
| ----------- | -------------------------------------------- | --------------------------------------------------------------------------------------------------- |
| 0.0.20      | Ein Element ohne eigene Farbe                | Ist grau statt indigoblau                                                                           |
| 0.0.27      | `exclude shop`                               | Nimmt auch, [was in `shop` steckt](../dsl/views-and-scenarios.md#was-darin-steht-verschwindet-auch) |
| 0.0.27      | `size shop 600, 400` an einem Container      | [Macht ihn mindestens so groß](resize-and-rotate.md#die-größe-eines-containers-ändern)              |
| 0.0.27      | Ein `uml`-Pin in einer Aktion                | [Sitzt am Rand](uml.md#pins-eintrittspunkte-und-austrittspunkte)                                    |
| Nach 0.0.32 | `pin shop.db at 40, 40`                      | [Zählt von der Ecke von `shop`](fixed-views.md#kästen-in-einem-container) aus, nicht von der Seite  |
| Nach 0.0.32 | `rotate shop 90` an einem Container          | [Dreht ihn](resize-and-rotate.md#einen-container-drehen)                                            |
| Nach 0.0.32 | Attribute eines Elements, das andere enthält | [Werden über diesen gezeichnet](../dsl/compartments-and-ends.md#mit-kindern-in-der-ansicht)         |

## Nach 0.0.32

Noch nicht in einer Version mit Nummer.

### Platzieren und gruppieren

| Neu                                                                              | Lies                                                                                                   |
| -------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------ |
| Formen gruppieren, in eine Gruppe hinein und heraus verschieben, Gruppe auflösen | [Formen gruppieren](grouping.md)                                                                       |
| Einen Container samt Inhalt drehen                                               | [Einen Container drehen](resize-and-rotate.md#einen-container-drehen)                                  |
| Formen in dieselbe Ebene setzen oder in die erste oder letzte                    | [Eine Ebene wählen](moving.md#eine-ebene-über-das-menü-wählen)                                         |
| Eine Form im Text nach oben und unten verschieben                                | [Reihenfolge im Text](moving.md#die-reihenfolge-im-text-ändern)                                        |
| Eine Ansicht unter den Ansichten nach oben und unten verschieben                 | [Die Reihenfolge der Ansichten](what-a-view-shows.md#die-reihenfolge-der-ansichten)                    |
| Festlegen, wo eine Linie auf einen Kasten trifft                                 | [Feste Enden](fixed-views.md#wo-eine-linie-auf-ihre-kästen-trifft)                                     |
| Eine Linie an einer anderen Linie enden lassen                                   | [Eine Linie an einer Linie enden lassen](reconnecting-lines.md#eine-linie-an-einer-linie-enden-lassen) |

### Text und Eigenschaften

| Neu                                                                                  | Lies                                                                 |
| ------------------------------------------------------------------------------------ | -------------------------------------------------------------------- |
| Ein Rundgang und fünf Tutorials unter **Help ▸ Tutorials**                           | [Die Tutorials der App](tutorials.md)                                |
| Mehrzeilige Beschriftungen auf der Zeichenfläche und unter **Properties** bearbeiten | [Eigenschaften](element-properties.md)                               |
| Eine Notiz durch Ablegen anheften und unter **Properties** ganz bearbeiten           | [Eine Ansicht mit Anmerkungen versehen](annotating-a-view.md)        |
| Ein Design umbenennen und entfernen                                                  | [Designs](themes.md#ein-design-umbenennen-und-entfernen)             |
| Den Titel eines Szenarios bearbeiten                                                 | [Der Titel des Szenarios](scenario-steps.md#der-titel-des-szenarios) |
| Ein Szenario samt seinen Ansichten entfernen                                         | [Ein Szenario entfernen](scenario-steps.md#ein-szenario-entfernen)   |

Eine Änderung auf der Zeichenfläche erhält jetzt Kommentare und halb getippte Zeilen im Text.

### Sprache, Import und Export

| Neu                                                                     | Lies                                                                                              |
| ----------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------- |
| `align`, `pin … first` und `pin … last` für alle Elemente mit einem Tag | [Hinweise, die nach Tag auswählen](../dsl/semantics.md#hinweise-die-nach-tag-auswählen)           |
| Die Schnittstellen einer Komponente als Liste in ihrem Kasten           | [Schnittstellen als Listen](../dsl/provided-and-required-interfaces.md#schnittstellen-als-listen) |
| Ein PDF ohne den Druckdialog des Browsers exportieren                   | [Exportieren](exporting.md#pdf)                                                                   |
| Die Eigenschaften entfernen, die ein Import hinterlassen hat            | [Importeigenschaften](import-properties.md)                                                       |
| Zustandsdiagramme von PlantUML in der Notation von UML                  | [Import und Export](import-export.md#plantuml)                                                    |

## 0.0.30 bis 0.0.32

29\. Dezember 2026.

- Unter **Properties** wählst du, [was eine Ansicht zeigt](what-a-view-shows.md#wählen-was-sie-zeigt).
- Unter **Properties** stellst du [den Pfeil einer Linie](relationship-properties.md) ein.

## 0.0.29

29\. Dezember 2026. Ein Kasten, der in einen Container verschoben wird, wird [vom Layout platziert](moving.md#wohin-der-kasten-kommt).

## 0.0.27 und 0.0.28

29\. Dezember 2026. Die bisher größte Änderung. Die Desktop-App ist jetzt [die Web-App in einem eigenen Fenster](install.md#die-desktop-app), auf macOS, Linux und Windows, und die älteren Apps für die einzelnen Systeme gibt es nicht mehr.

### Zeichenfläche und VS Code

| Neu                                                                         | Lies                                                                                                 |
| --------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------- |
| Zeichenfläche, **Add shape** und **Properties** in VS Code                  | [DiaDraw in VS Code](vscode.md)                                                                      |
| Notizen, Texte, Rahmen und Legenden in **Add shape**                        | [Hinzufügen](annotating-a-view.md#eine-hinzufügen)                                                   |
| Ein Pfeil von einer Notiz aus                                               | [Einen Pfeil zeichnen](annotating-a-view.md#einen-pfeil-zeichnen)                                    |
| Layout, Richtung und Abstände einer Ansicht unter **Properties** einstellen | [Layouts](layouts.md#das-layout-auf-der-zeichenfläche-einstellen)                                    |
| Eine Form aus einer einzelnen Ansicht nehmen oder zu einer hinzufügen       | [Was eine Ansicht zeigt](what-a-view-shows.md#eine-form-aus-einer-einzelnen-ansicht-entfernen)       |
| Einen Kasten in jedem Kasten ablegen, der einen enthalten kann              | [Einen Kasten in einen Container verschieben](moving.md#einen-kasten-in-einen-container-verschieben) |

### Die Sprache

| Neu                                                                          | Lies                                                             |
| ---------------------------------------------------------------------------- | ---------------------------------------------------------------- |
| Ein Modell in mehreren Dateien                                               | [Modelle in mehreren Dateien](../dsl/models-in-several-files.md) |
| Farben beim Namen, mit einer Warnung bei einem unbekannten                   | [Farben](../dsl/styles-and-themes.md#farben)                     |
| `labelAt`: die Beschriftung einer Linie am Anfang, in der Mitte oder am Ende | [Stilschlüssel für Linien](../dsl/line-style-keys.md)            |
| `kindText`: blendet `[Container]` unter einem Namen aus                      | [Das Aussehen eines Elements](element-look.md)                   |
| Ein Design, das wie draw.io zeichnet, für dessen Importe                     | [Das draw.io-Design](themes.md#das-drawio-design)                |
| Eine Warnung bei einem Hinweis, der sich nicht erfüllen lässt                | [Hinweise gelten weiter](layouts.md#hinweise-gelten-weiter)      |

## 0.0.24 bis 0.0.26

24\. Dezember 2026.

- Ein neues Aussehen für die App und ihre Dialoge und ein einziger Dialog **Export** für eine Ansicht oder alle.
- Ein [Titel und eine Beschreibung](element-properties.md#titel-und-beschreibung-des-modells) für das Modell.
- Linien, die von einem Port ausgehen, kreuzen sich nicht mehr.

## 0.0.20 bis 0.0.23

23\. Dezember 2026.

| Neu                                                               | Lies                                                                                            |
| ----------------------------------------------------------------- | ----------------------------------------------------------------------------------------------- |
| Eine Prüfung, dass eine Ansicht bei einer Notation bleibt         | [Die Notation einer Ansicht prüfen](notation-check.md)                                          |
| Hilfslinien, die einen gezogenen Kasten an den anderen ausrichten | [Hilfslinien](alignment-guides.md)                                                              |
| UML-Schnittstellen als Kugel und Buchse                           | [Eine Buchse mit einer Kugel verbinden](relationships.md#eine-buchse-mit-einer-kugel-verbinden) |
| Ein Sequenzdiagramm aus dem Menü der Ansichten                    | [Die Schritte eines Sequenzdiagramms bearbeiten](scenario-steps.md)                             |
| Gerade Linien                                                     | [Linienführung](line-styles.md#linienführung)                                                   |
| Linien auf derselben Spur, nebeneinander gezeichnet               | [Linien auf einer Spur](../dsl/routes.md#linien-auf-einer-spur)                                 |

## 0.0.17 bis 0.0.19

20\. und 21. Dezember 2026.

| Neu                                                                               | Lies                                                                       |
| --------------------------------------------------------------------------------- | -------------------------------------------------------------------------- |
| Menüleiste und Werkzeugleiste statt eines Menübands                               | [Ein Rundgang durch die App](tour.md)                                      |
| **Add shape** durchsucht alle Bibliotheken und öffnet sich mit Umschalt+A         | [Eine Form hinzufügen](tour.md#eine-form-hinzufügen)                       |
| Der Text markiert, was auf der Zeichenfläche ausgewählt ist, und umgekehrt        | [Ein Diagramm, zwei Seiten](tour.md#ein-diagramm-zwei-seiten)              |
| **Present** zeigt ein Diagramm im Vollbild                                        | [Präsentieren](panels.md#präsentieren)                                     |
| Vordefinierte Stile, die ein Tag anwendet                                         | [Vordefinierte Stile](../dsl/predefined-styles.md)                         |
| Notizen, Texte, Rahmen und Legenden auf der Zeichenfläche verschieben und löschen | [Verschieben](annotating-a-view.md#verschieben-größe-ändern-und-entfernen) |
| Ziehen entlang einer Reihe schreibt ein `order`                                   | [Nach den Nachbarn ausrichten](moving.md#nach-den-nachbarn-ausrichten)     |

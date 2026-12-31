# Die Tutorials der App

**Help ▸ Tutorials** zählt die Tutorials auf. Jedes lehrt eine Sache in ein paar kleinen Änderungen, in etwa zwei Minuten und in einem eigenen Übungsdiagramm. Eine Leiste am unteren Fensterrand stellt eine Aufgabe nach der anderen und sagt, wann sie erledigt ist.

| Tutorial                  | Was es lehrt                                                                                                  |
| ------------------------- | ------------------------------------------------------------------------------------------------------------- |
| **Take the tour**         | Text und Zeichenfläche bearbeiten ein Modell. Fang hier an                                                    |
| **One model, many views** | Eine Ansicht hinzufügen, wählen, was sie zeigt, einen Kasten nur aus einer Ansicht entfernen                  |
| **Steer the layout**      | Die Flussrichtung drehen, einen Kasten nach seinen Nachbarn platzieren, die Reihenfolge in einer Ebene wählen |
| **Lines that say more**   | Eine Linie beschriften, ihren Pfeil und ihr Aussehen ändern, ihr Ende verschieben                             |
| **Make it yours**         | Eine Art einfärben, nach einem Tag gestalten, ein Design wählen                                               |
| **Tell a story**          | Ein Sequenzdiagramm öffnen, eine Nachricht hinzufügen, Schritte ordnen, sie einrahmen                         |

Die Tutorials sind Teil der App und brauchen deshalb keine Internetverbindung. VS Code hat sie nicht. Ein Häkchen im Menü markiert die, die du bis zum Ende durchlaufen hast.

## Einen Schritt erledigen

Ein Tutorial öffnet sein Übungsdiagramm an der Stelle des Diagramms, das du offen hast, und fragt vorher nach, wenn dieses nicht gespeicherte Änderungen hat.

Ein Ring markiert, worum es in einem Schritt geht, etwa ein Wort im Text, einen Kasten auf der Zeichenfläche oder ein Feld im Bereich Properties.

Ein Schritt ist erledigt, wenn das Diagramm sein Ergebnis zeigt. Tippen und Zeichnen zählen also beide. Die Leiste sagt dann, was passiert ist, und zitiert den geschriebenen Text. Bei jedem Tutorial steht unten, was seine Schritte sonst noch gelten lassen.

## Der Rundgang

**Help ▸ Tutorials ▸ Take the tour** lehrt DiaDraw in vier kleinen Änderungen. Sein Übungsdiagramm besteht aus einem Kunden, einem Shop und einem Zahlungssystem.

| Schritt       | Was du tust                                       | Was er zeigt                                                    |
| ------------- | ------------------------------------------------- | --------------------------------------------------------------- |
| Schreiben     | Ändere einen Namen im Text                        | Der Text ist das Diagramm                                       |
| Zeichnen      | Zieh eine Linie von einem Kasten zu einem anderen | Die Zeichenfläche schreibt den Text für dich                    |
| Lenken        | Zieh einen Kasten dorthin, wo du ihn haben willst | Das Layout nimmt deinen Hinweis auf, als Zeile in einer Ansicht |
| Hineinschauen | Wähle in der Ansichtsauswahl eine andere Ansicht  | Ein Modell kann viele Ansichten haben                           |

Der letzte Schritt des Rundgangs endet mit drei Möglichkeiten: **Keep drawing** im Übungsdiagramm, eines der [Beispiele](examples.md) öffnen oder ein Diagramm aus einem anderen Werkzeug importieren. Ein Link darunter startet das nächste Tutorial.

### Das Angebot beim ersten Besuch

Wenn du DiaDraw zum ersten Mal öffnest, bietet dieselbe Leiste den Rundgang an. Nichts beginnt von selbst.

| Du kommst an                                                                | Die Leiste zeigt                                                                        |
| --------------------------------------------------------------------------- | --------------------------------------------------------------------------------------- |
| Beim Begrüßungsdiagramm                                                     | Einen Satz, **Start the tour**, **Not now** und eine Schaltfläche zum Schließen         |
| Über einen geteilten Link oder durch Öffnen einer Datei mit der Desktop-App | Eine Zeile unter deinem Diagramm, **Take the tour** und eine Schaltfläche zum Schließen |

**Not now** und die Schaltfläche zum Schließen beenden beide das Angebot, und es kommt nicht wieder. Es erscheint ohnehin nur einmal: Beim nächsten Besuch ist es weg, und **Help ▸ Tutorials ▸ Take the tour** gibt es jederzeit.

Bist du über einen geteilten Link gekommen, fragt **Take the tour** nach, bevor das Übungsdiagramm an die Stelle jenes Diagramms tritt. Der Link öffnet es wieder.

## Ein Modell, viele Ansichten

In diesem Tutorial geht es darum, [was eine Ansicht zeigt](what-a-view-shows.md). Sein Übungsdiagramm ist ein Shop aus drei Teilen mit einer Ansicht, die den Shop als einen einzigen Kasten zeichnet.

| Schritt                                  | Was du tust                                                                           | Was er zeigt                                                         |
| ---------------------------------------- | ------------------------------------------------------------------------------------- | -------------------------------------------------------------------- |
| Eine Ansicht hinzufügen                  | Tippe eine Ansicht des Shops ein und wähle sie in der Ansichtsauswahl                 | Ein zweites Bild desselben Modells                                   |
| Wählen, was sie zeigt                    | Ändere das `include **` der Ansicht in `include *`                                    | `include` sagt, was eine Ansicht zeichnet                            |
| Einen Kasten aus einer Ansicht entfernen | Klicke mit der rechten Maustaste auf **Payments** und wähle **Remove from this view** | Ein Kasten kann aus einer Ansicht verschwinden und im Modell bleiben |

### Was in One model, many views sonst noch zählt

| Schritt                                  | Geht auch so                                                                |
| ---------------------------------------- | --------------------------------------------------------------------------- |
| Eine Ansicht hinzufügen                  | **Diagram ▸ Open inside**                                                   |
| Wählen, was sie zeigt                    | Die Rubrik **View** im Bereich Properties, die die Zeile `include` schreibt |
| Einen Kasten aus einer Ansicht entfernen | `payments` aus dieser Zeile löschen                                         |

## Das Layout lenken

In diesem Tutorial geht es um [Layouts](layouts.md) und darum, [einen Kasten nach seinen Nachbarn zu platzieren](moving.md#nach-den-nachbarn-ausrichten). Sein Übungsdiagramm ist ein flach gezeichneter Shop: sechs Kästen in einer Ansicht, die DiaDraw anordnet.

| Schritt                                      | Was du tust                                                                             | Was er zeigt                                                                                |
| -------------------------------------------- | --------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------- |
| Die Richtung drehen                          | Füge der Ansicht die Zeile `layout direction right` hinzu                               | Die Ansicht sagt, in welche Richtung sie läuft, und DiaDraw platziert jeden Kasten          |
| Einen Kasten nach seinen Nachbarn platzieren | Halte Option (Alt unter Windows und Linux) gedrückt und zieh **Payments** unter **API** | Eine Zeile, die Kästen nennt, gilt auch dann noch, wenn das Diagramm wächst oder sich dreht |
| Die Reihenfolge wählen                       | Halte dieselbe Taste gedrückt und zieh **Cache** an **Orders** vorbei                   | `order` sagt, wie die Kästen einer Ebene aufeinander folgen                                 |

### Was in Steer the layout sonst noch zählt

| Schritt                                      | Geht auch so                                                                                                                     | Aber nicht so                                                    |
| -------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------- |
| Die Richtung drehen                          | **Direction** in der Rubrik **View** des Bereichs Properties. Jede Richtung außer `down`                                         | Ein Layout ohne Richtung                                         |
| Einen Kasten nach seinen Nachbarn platzieren | `align api payments` eintippen oder ein beliebiges `align`, `order` oder `pin` neben einem Kasten oder an einem Ende des Flusses | Ziehen ohne die Taste: Das schreibt `pin … at`, also einen Punkt |
| Die Reihenfolge wählen                       | `order cache db` eintippen. Der Schritt ist sofort erledigt, wenn der zweite Schritt ein `order` geschrieben hat                 |                                                                  |

**Show me** zieht jeweils so, wie die Aufgabe es beschreibt. Würde das Ablegen eine andere Zeile schreiben als die, um die es im Schritt geht, etwa in einer `layout fixed`-Ansicht, schreibt es nichts, und die Statuszeile sagt das.

## Linien, die mehr sagen

In diesem Tutorial geht es um [Beziehungen](relationships.md), die Linien zwischen den Kästen. Sein Übungsdiagramm ist ein Shop, der von einer alten API auf eine neue umzieht, mit einer Beschriftung an jeder Linie.

| Schritt                        | Was du tust                                                                       | Was er zeigt                                                                        |
| ------------------------------ | --------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------- |
| Sagen, was sie tut             | Doppelklicke auf die Beschriftung `uses` und tippe eine bessere ein               | Die Beschriftung ist im Text Teil der Linie                                         |
| Ihren Pfeil ändern             | Ändere im Text das `->` von `api -> mailer` in `->>`                              | Der Pfeil sagt, wie eine Linie gemeint ist                                          |
| Ihr ein eigenes Aussehen geben | Wähle die Linie **writes** aus, dann **Style** und dann **Dotted**                | Eine benannte Linie und ein `style`-Block mit diesem Namen halten ihr Aussehen fest |
| Ihr Ende verschieben           | Wähle die Linie **calls** aus und zieh den Kreis an ihrer Pfeilspitze auf **API** | Im Text ändert sich nur das Ende                                                    |

### Was in Lines that say more sonst noch zählt

| Schritt                        | Geht auch so                                                                                                                                          | Aber nicht so                                  |
| ------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------- |
| Sagen, was sie tut             | Im Text tippen, **Edit label** in der Leiste neben einer ausgewählten Linie oder **Label** im Bereich Properties                                      | Die Beschriftung löschen                       |
| Ihren Pfeil ändern             | Jeder andere Pfeil, etwa `<->`, oder **Arrow** im Bereich Properties                                                                                  | **Reverse**, denn das ergibt eine andere Linie |
| Ihr ein eigenes Aussehen geben | Jede [Änderung am Aussehen einer Linie](line-styles.md): eine Farbe, eine Breite, ein Ende oder ein `style`-Block für eine Linie, die du benannt hast |                                                |
| Ihr Ende verschieben           | [Jedes der beiden Enden](reconnecting-lines.md), auf einem beliebigen Element, oder ein anderer Name, den du in die Linie tippst                      |                                                |

Die Aufgaben lassen dich auf die Beschriftung einer Linie klicken, weil sie leichter zu treffen ist als die Linie selbst.

Eine Linie ohne Namen zu gestalten erfordert zwei Änderungen: DiaDraw benennt zuerst die Linie und schreibt dann den `style`-Block. Rückgängig nimmt sie einzeln zurück.

## Dein eigener Stil

In diesem Tutorial geht es um [Stile und Designs](styles-and-themes.md), also darum, wie ein Diagramm aussieht. Sein Übungsdiagramm ist ein Shop mit zwei Datenbanken und zwei Systemen außerhalb, Bank und Mail. Sein Text beginnt mit einem `style`-Block für den Tag `external`, den nur Bank hat.

| Schritt                  | Was du tust                                                                       | Was er zeigt                                                                  |
| ------------------------ | --------------------------------------------------------------------------------- | ----------------------------------------------------------------------------- |
| Eine Art einfärben       | Füge unter dem ersten Block die Zeile `style database { fill teal }` ein          | Ein Block gestaltet jedes Element einer Art                                   |
| Nach einem Tag gestalten | Füge im Text `tag "external"` hinter `"Mail"` ein                                 | Ein Tag gibt den Elementen, die du auswählst, das Aussehen, das zu ihm gehört |
| Ein Design wählen        | Wähle, wenn nichts ausgewählt ist, bei **Theme** im Bereich Properties ein Design | Ein Design legt alles fest, was du nicht selbst gestaltet hast                |

### Was in Make it yours sonst noch zählt

| Schritt                  | Geht auch so                                                                                                                                                                                                                                                       |
| ------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Eine Art einfärben       | Ein Block für eine beliebige Art, die im Diagramm vorkommt, mit einem beliebigen Schlüssel. **Add style block** unter **Styles** im Bereich Properties schreibt einen, solange nichts ausgewählt ist                                                               |
| Nach einem Tag gestalten | Jeder Tag, den ein `style`-Block nennt, an einem beliebigen Element, oder einer der neun [vordefinierten Stile](styles-and-themes.md#vordefinierte-stile), etwa `tag "blue"`. **Tags** und die Farbfelder unter **Advanced** im Bereich Properties schreiben einen |
| Ein Design wählen        | Jedes Design, das die Zeichnung ändert, als `theme sunset` in der ersten Zeile getippt, oder **This view's theme** für die Ansicht, die du gerade siehst                                                                                                           |

Eine Änderung, die du auf der Zeichenfläche nicht siehst, zählt nicht. Wartet ein Schritt weiter, kann es eine von diesen sein:

| Schritt                  | Zählt nicht                                                                                                      |
| ------------------------ | ---------------------------------------------------------------------------------------------------------------- |
| Eine Art einfärben       | Ein Block für einen Tag oder für ein einzelnes Element                                                           |
| Eine Art einfärben       | Ein Block mit einer Warnung darin, etwa einer halb getippten Farbe oder einem Schlüssel, den DiaDraw nicht kennt |
| Nach einem Tag gestalten | Ein Tag, den nichts gestaltet                                                                                    |
| Nach einem Tag gestalten | Ein Tag, nach dem die Ansicht Elemente auswählt, wie in `exclude tag "old"`                                      |
| Nach einem Tag gestalten | Jeder Tag, solange die Ansicht eine `notation` hat                                                               |
| Ein Design wählen        | Ein Name, den kein Design hat. Bei **Theme** eingetippt, legt er ein neues, leeres Design an                     |
| Ein Design wählen        | Zum Standarddesign zurückkehren, indem du die Zeile löschst                                                      |

**Theme** steht unter **General** im Bereich Properties. In einem niedrigen Fenster musst du den Bereich vielleicht scrollen, um es zu sehen.

## Eine Geschichte erzählen

In diesem Tutorial geht es um [Sequenzdiagramme](scenario-steps.md): was zwischen den Kästen geschieht und in welcher Reihenfolge. Sein Übungsdiagramm ist der Kaufabschluss eines Shops mit einem Szenario und zwei Ansichten: den Kästen und Linien sowie dem Szenario als Sequenzdiagramm. Im Szenario fehlt eine Nachricht, und zwei stehen in der falschen Reihenfolge.

| Schritt                       | Was du tust                                                                          | Was er zeigt                                                             |
| ----------------------------- | ------------------------------------------------------------------------------------ | ------------------------------------------------------------------------ |
| Die Geschichte öffnen         | Wähle **checkout** in der Ansichtsauswahl                                            | Eine Ansicht kann ein Szenario des Modells zeichnen, Schritt für Schritt |
| Eine Nachricht hinzufügen     | Zieh von der gestrichelten Linie unter **Web app** zu der unter **Customer**         | Eine Nachricht ist ein weiterer Schritt im Text                          |
| Sie einordnen                 | Zieh die Nachricht **confirm order** unter **charge card**                           | Die Schritte geschehen in der Reihenfolge, in der sie geschrieben sind   |
| Einrahmen, was passieren kann | Tippe `opt "cancelled" { customer -> web "cancel order" }` unter den letzten Schritt | Ein `opt`-Rahmen enthält die Schritte, die nur manchmal geschehen        |

### Was in Tell a story sonst noch zählt

| Schritt                       | Geht auch so                                                                                                                   | Aber nicht so                                                      |
| ----------------------------- | ------------------------------------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------ |
| Eine Nachricht hinzufügen     | Jede neue Nachricht zwischen den Beteiligten: gezeichnet, getippt oder im Bereich **Steps** hinzugefügt                        | Eine neue Beschriftung oder ein neues Ende für eine alte Nachricht |
| Sie einordnen                 | Zwei beliebige Nachrichten, die die Plätze tauschen: gezogen, im Text verschoben oder mit **↑** und **↓** im Bereich **Steps** |                                                                    |
| Einrahmen, was passieren kann | Jeder Rahmen mit einem Schritt darin, etwa `loop` oder `alt`. **Add…** im Bereich **Steps** fügt einen leeren hinzu            | Ein leerer Rahmen                                                  |

Ein Rahmen darf sich über mehrere Zeilen erstrecken, mit einem Schritt in jeder. In einem Szenario mit Kommentaren ist das die bessere Form. Solange ein Rahmen in einer Zeile steht, schreibt eine Änderung im Diagramm oder im Bereich die Schritte neu, ohne die Kommentare dazwischen.

Zieh von der gestrichelten Linie und nicht von dem Kasten an ihrem oberen Ende: Ein Kasten lässt sich seitwärts ziehen, was die Reihenfolge der Beteiligten ändert.

Ein Schritt, der eine Nachricht oder ein Szenario braucht, das du gelöscht hast, bietet **Put it back** an. Bei einer Nachricht schreibt DiaDraw die Schritte des Szenarios neu, ohne die Kommentare dazwischen.

Löschst du das Szenario im Text und lässt die Ansicht stehen, die es zeichnet, hat der Text einen Fehler. Der Schritt wartet dann, bis du das zurücknimmst oder auch diese Ansicht löschst.

## Die Tutorial-Leiste

Jedes Tutorial spricht über dieselbe Leiste, und ihre Schaltflächen tun in jedem dasselbe.

### Die Schaltflächen der Leiste

| Schaltfläche                   | Wirkung                                                                                                                                      |
| ------------------------------ | -------------------------------------------------------------------------------------------------------------------------------------------- |
| **Show me**                    | Erledigt den Schritt für dich, genau wie deine eigene Änderung es täte. Gibt es im Text einen Fehler, bittet sie dich zuerst, ihn zu beheben |
| **Skip step**                  | Geht weiter, ohne den Schritt zu erledigen                                                                                                   |
| **Next**                       | Geht weiter, sobald der Schritt erledigt ist. Nichts geht von selbst weiter                                                                  |
| **Put it back**                | Erscheint, wenn im Diagramm etwas fehlt, was der Schritt braucht. Sie ergänzt das Fehlende und behält den Rest deines Diagramms              |
| Die Schaltfläche zum Schließen | Schließt die Leiste. Das Übungsdiagramm bleibt als normales Diagramm offen                                                                   |

Jedes Tutorial außer dem Rundgang endet mit **Next tutorial**, wenn in der Liste noch eines folgt, einem Link zu der Handbuchseite, die mehr dazu sagt, und **Keep drawing**.

**Put it back** ergänzt auch, was ein übersprungener Schritt erzeugt hätte, wenn ein späterer Schritt es braucht.

Ein Tutorial fragt nach, bevor es ein Diagramm ersetzt, das nicht gespeicherte Änderungen hat oder über einen geteilten Link kam. Der Rest der App funktioniert während eines Tutorials wie gewohnt, und Rückgängig umfasst auch, was seine Schaltflächen ändern.

### Aufhören und zurückkommen

Schließt du die Leiste, bringt dasselbe Tutorial unter **Help ▸ Tutorials** sie bei dem Schritt zurück, bei dem du aufgehört hast, solange das Übungsdiagramm noch offen ist. Die Web-App und das erste Fenster der Desktop-App bringen die Leiste auch nach dem Neuladen oder einem Neustart beim selben Schritt zurück.

Sobald du das Übungsdiagramm als Datei speicherst, ist es dein eigenes Diagramm. Das Tutorial läuft weiter, bis du es schließt, und nach dem Neuladen oder einem Neustart kommt es nicht mehr zurück.

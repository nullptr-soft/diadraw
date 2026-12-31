# Linien neu verbinden

Um eine Linie auf etwas anderes zeigen zu lassen, zieh eines ihrer Enden auf der Zeichenfläche dorthin, in der Web-App oder in der Desktop-App. Die Linie behält ihre Beschriftung, ihre Art und ihren Stil. Diese Seite sagt, wohin ein Ende kann und was geschrieben wird.

## Eine Linie neu verbinden

Um eine Linie auf ein anderes Element, einen anderen Port oder eine andere Linie zeigen zu lassen:

1. Klicke auf die Linie, um sie auszuwählen. An jedem ihrer Enden erscheint ein kleiner Kreis.
2. Zieh einen der Kreise auf ein anderes Element, einen anderen Port oder eine andere Linie. Was unter dem Zeiger ist, wird beim Ziehen hervorgehoben.
3. Lass los.

Der Text ändert sich nur dort, wo dieses Ende steht:

```
web -> legacy "REST" classifier "HTTPS"  // being migrated
```

wird, nachdem die Pfeilspitze von Legacy API auf API gezogen wurde, zu

```
web -> api "REST" classifier "HTTPS"  // being migrated
```

Beschriftung, Klassifikatoren, Tags, Kommentare und der Pfeil bleiben, wie sie waren. Undo (⌘Z oder Ctrl+Z) setzt das Ende zurück, im Text und auf der Zeichenfläche, wie jede andere Bearbeitung auf der Zeichenfläche.

## Wohin das Ende kann

| Du legst das Ende ab                                                      | Was geschieht                                                                                                          |
| ------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------- |
| Auf freiem Platz oder wieder dort, wo die Linie schon ansetzt             | Nichts ändert sich                                                                                                     |
| Auf einem Port (`api.http`) oder ein paar Pixel daneben                   | Die Linie setzt an diesem Port an                                                                                      |
| Anderswo auf `api`                                                        | Die Linie setzt an `api` selbst an                                                                                     |
| Von einem Port auf einen anderen Port desselben Elements                  | Das Ende wechselt zu diesem Port                                                                                       |
| Von einem Port auf das Element, zu dem der Port gehört                    | Das Ende behält seinen Port. Um die Linie vom Port zu lösen, bearbeite den Text                                        |
| Auf dem Rahmen eines Containers, abseits der Elemente darin               | Die Linie verbindet sich mit dem Container                                                                             |
| Auf dem Element, an dem das andere Ende sitzt, oder an einem seiner Ports | Nichts: Eine Linie kann nicht zu ihrem eigenen Element zurückführen                                                    |
| Auf einer anderen Linie                                                   | Das Ende kommt an diese Linie: siehe [Eine Linie an einer Linie enden lassen](#eine-linie-an-einer-linie-enden-lassen) |
| Auf dem eigenen Kasten, in einer `layout fixed`-Ansicht                   | Es wird [am Rand festgesetzt oder wieder gelöst](fixed-views.md#wo-eine-linie-auf-ihre-kästen-trifft)                  |

## Wie das neue Ende geschrieben wird

Das neue Ende wird so kurz geschrieben, wie es das Element von der Stelle aus erreicht, an der die Linie deklariert ist: `api` in `shop { … }`, `shop.api` außerhalb. Funktioniert kein solcher Name von dort, wird es von der obersten Ebene aus geschrieben, `.db`. Das ist in `shop` so, wo `shop.db` ein `db` der obersten Ebene verdeckt (siehe [Verweise](../dsl/references-and-diagnostics.md#von-der-obersten-ebene-aus)).

Was mit der ID der Linie und allem passiert, was sich auf sie bezieht, hängt davon ab, ob die Linie einen Namen hat. Siehe [Was neues Verbinden mit IDs macht](relationship-ids.md#was-neues-verbinden-mit-ids-macht).

## Linien, die eine Ansicht für dich zeichnet

Blendet eine Ansicht ein Element aus, zeichnet sie dessen Linien stattdessen zum nächsten sichtbaren Container darum herum (eine implizite Beziehung). Solche Linien stehen nicht so in deinem Text, wie sie gezeichnet sind. Sie haben deshalb keine Griffe und lassen sich nicht neu verbinden. Verbinde die echte Linie in einer Ansicht neu, die beide Enden zeigt, oder im Text.

## Eine Linie an einer Linie enden lassen

Eine Abhängigkeit von einer Assoziation oder eine Prüfung an einem Aufruf endet an einer Linie und nicht an einem Element.

| Ziel                                               | So geht es                                                                             |
| -------------------------------------------------- | -------------------------------------------------------------------------------------- |
| Eine neue Linie zeichnen, die an einer Linie endet | Wähle das Element aus, bei dem sie beginnt, und zieh seinen runden Griff auf die Linie |
| Sie ohne Ziehen zeichnen                           | Wähle **Connect** in der Leiste neben der Auswahl und klicke dann auf die Linie        |
| Ein Ende einer vorhandenen Linie verschieben       | Wähle diese Linie aus und zieh den Kreis an ihrem Ende auf die andere Linie            |

Lass los, wenn die Linie unter dem Zeiger hervorgehoben ist. Der Text nennt das Ende beim Namen der Linie:

```
model {
  web = system "Web app"
  api = system "API"
  audit = system "Audit"
  calls = web -> api "calls"
  audit -> calls "records"
}
```

### Was das Ablegen bewirkt

| Fall                                                                                                                  | Was geschieht                                                                                                               |
| --------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------- |
| Die Linie, auf der du ablegst, hat keinen Namen                                                                       | Sie bekommt in derselben Änderung einen, und einmal Rückgängig nimmt Namen und neues Ende zusammen zurück                   |
| Unter dem Zeiger ist ein Element oder ein Port                                                                        | Das Ende kommt dorthin: Ein Element hat Vorrang vor einer Linie                                                             |
| Unter ihm ist eine Linie in einem Container                                                                           | Das Ende kommt an die Linie                                                                                                 |
| Das Ablegen würde einen Ring bilden                                                                                   | Die Linie wird nicht hervorgehoben. Eine Linie kann nicht an sich selbst enden, auch nicht an einer Linie, die an ihr endet |
| Das andere Ende ist schon an dieser Linie                                                                             | Die Linie wird nicht hervorgehoben: Eine Linie sitzt nicht zweimal an einer Linie                                           |
| Diese Linie kommt aus einem `import` einer anderen DiaDraw-Datei                                                      | Von hier aus kann nichts an ihr enden, und die Zeichenfläche sagt, welche Datei sie deklariert                              |
| Die Linie, die du verschiebst, ist [als Konnektoren gezeichnet](relationships.md#eine-linie-als-konnektoren-zeichnen) | Von da an wird sie ganz gezeichnet, und eine Warnung an ihrem `connector` sagt das                                          |
| Deine Notation zeichnet die Linie, auf der du ablegst, als Kasten                                                     | Eine Linie, die du auf diesem Kasten ablegst, etwa einer Raute nach Chen, endet an jener Linie                              |

Oben war der Aufruf vor dem Ablegen als `web -> api "calls"` geschrieben, und `calls = ` wurde davorgesetzt. Der Name kommt aus der Beschriftung der Linie (höchstens vier Wörter) oder sonst aus ihren Enden (`web_api`), wie bei einer [geführten Linie](relationship-ids.md#linien-beim-namen-führen). Einen anderen wählst du bei **Name** unter **Advanced** in Properties.

Das Ende wird in der Mitte der Linie gezeichnet, an der es sitzt, egal wo du es ablegst. Es hat dort keinen eigenen Platz, den man in einer festen Ansicht festsetzen könnte.

### Wo ein Element diesen Namen hat

Überall in einem Container, der ein Element `enrol` enthält, gehört dieser Name dem Element und nicht der Linie.

| Fall                                                                                                                               | Was geschieht                                                                                                         |
| ---------------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------- |
| Ein Ende einer im Container deklarierten Linie wird auf der Linie `enrol` abgelegt                                                 | Es kann dort nicht hin. Die Zeichenfläche sagt das, und der Text bleibt, bis eines von beiden einen anderen Namen hat |
| Die Zeichenfläche schreibt in einer Ansicht des Containers ein `route` oder einen `connector` für eine Linie, die an `enrol` endet | Keines von beiden kann diese Linie über ihre Enden nennen, also bekommt sie zuerst einen eigenen Namen                |
| Dasselbe bei einer Linie, die ein `import` mitbringt                                                                               | Sie bekommt keinen Namen, und die Zeichenfläche sagt, warum                                                           |

### Eine Notiz oder eine Assoziationsklasse

Eine Notiz zu einer Linie oder eine UML-Assoziationsklasse ist keine Linie an ihr. Schreib `on` und den Namen der Linie an das Element, oder fülle **Attached to** unter **Layout** in seinen Eigenschaften aus. Siehe [Linien an Linien](../dsl/attached-elements.md#linien-auf-linien).

## Siehe auch

- [Beziehungen](relationships.md) für Pfeile, Ports und Konnektoren.
- [IDs und Namen von Beziehungen](relationship-ids.md) dafür, was ein `route` und exportiertes SVG aus einer neu verbundenen Linie machen.
- [Von Hand in festen Ansichten zeichnen](fixed-views.md) dafür, wie du festlegst, wo eine Linie auf ihren Kasten trifft.

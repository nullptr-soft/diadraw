# Ansichten

Eine Ansicht ist ein Bild des Modells. Dieses Kapitel sagt, was eine Ansicht zeigt, und [Schlüsselwörter](keywords.md#anweisungen-einer-ansicht) führt die anderen Anweisungen einer Ansicht auf. Eine Ansicht `of` ein Szenario zeichnet die Schritte des Szenarios: siehe [Szenarien](scenarios.md).

## Ansichten und Selektoren

`include` und `exclude` wählen aus, was eine Ansicht zeigt, mit denselben Selektoren wie Stilblöcke:

```
view services {
  include container component      // every container and component
  exclude tag "legacy"             // …but none tagged legacy
}
view people {
  include person tag "customer" shop.web
}
```

| Selektor                                        | Wählt aus                                                                          |
| ----------------------------------------------- | ---------------------------------------------------------------------------------- |
| `*`                                             | Jedes Element im Umfang der Ansicht                                                |
| `**`                                            | In einer `view … of x` das, was `*` auswählt, den Umfang selbst und seine Nachbarn |
| Ein Name (`shop.web`)                           | Dieses Element                                                                     |
| Eine Art (`container`, `c4:browserapp`)         | Die Elemente dieser Art und der darauf aufbauenden Arten                           |
| Ein Tag (`tag "legacy"`)                        | Die Elemente mit diesem Tag                                                        |
| Eine Art und ein Tag (`container tag "legacy"`) | Die Elemente dieser Art mit diesem Tag                                             |

In `include` wählt eine Art, ein Tag oder beides unter den Elementen aus, die `*` auswählt. `exclude` wählt aus allem aus, was die Ansicht enthält: siehe [Was `exclude` entfernt](#was-exclude-entfernt).

Eine Ansicht kann mehrere `include`- und `exclude`-Zeilen haben, die sich addieren. Eine Ansicht ohne `include` schließt `*` ein.

### Was `*` auswählt

| Die Ansicht         | `*` ist                                                           |
| ------------------- | ----------------------------------------------------------------- |
| Eine `view … of x`  | Die Kinder von `x`, nicht seine Ports, die an seinem Rand sitzen  |
| Jede andere Ansicht | Jedes Element außer dem, was in einem geschlossenen Element steht |

Ein geschlossenes Element ist eines von einer Bibliotheksart mit der Kennzeichnung `closed`, wie `fc:predefined`. Seine Kinder sind seine Definition, die eine `view … of` dieses Elements zeigt, also zeichnet eine Ansicht von allem es geschlossen. Eine Ansicht, die eines davon nennt, zeigt es, und nur die, die sie nennt.

### Arten und Tags

Eine Art wählt auch die darauf aufbauenden Arten aus: `include bpmn:task` wählt die Benutzeraufgaben und die Serviceaufgaben aus, und `include process` die Elemente von `kind phase = process`.

Eine `c4:instance` wird so ausgewählt, wie sie geschrieben ist: durch `c4:instance`, durch eine darauf deklarierte Art und durch ihre eigenen Tags. Gezeichnet wird sie trotzdem als das Element, das ihr `of` nennt.

Ein Name direkt vor `tag "…"` ist dessen Art. Ein Tag ohne Art kommt nach einem Namen also in eine eigene Zeile: `include mail`, dann `include tag "legacy"`.

### Namen

| Ein Name in der Liste                                                                                                                                | Wird gelesen als                                             |
| ---------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------ |
| Lässt sich vom Umfang der Ansicht aus auflösen: `shop.web` oder `web` in `view … of shop`                                                            | Dieses Element                                               |
| Lässt sich nicht auflösen und ist eine Art: eingebaut, unter dem Alias einer verwendeten Bibliothek, in der Datei deklariert oder die eines Elements | Diese Art                                                    |
| Ist eine Art einer nicht importierten Bibliothek (`zz:thing`)                                                                                        | Diese Art, mit einer Warnung, die den nötigen `import` zeigt |
| Alles andere                                                                                                                                         | Ein Fehler `Unknown element`                                 |

Kein Element heißt wie eine Art, also kommen sich die beiden nie in die Quere. Die ID eines Elements mit Doppelpunkt (`shop:web`) ist ein Fehler, der die Schreibweise mit Punkt zeigt.

## Der Umfang und seine Nachbarn

In einer `view … of x` fügt `**` zu `*` hinzu:

| `**` fügt hinzu   | Gezeichnet als                                             |
| ----------------- | ---------------------------------------------------------- |
| Den Umfang selbst | Ein Umriss um seine Kinder                                 |
| Seine Nachbarn    | Jeder als er selbst, in einem Umriss seines Elternelements |

Die Nachbarn sind die Elemente außerhalb des Umfangs mit einer Linie von oder zu ihm oder etwas darin, in jeder Tiefe und in beide Richtungen.

- Ein Nachbar, der ein Port ist, wird als sein Besitzer gezeichnet, ganz und mit seinen Ports.
- Der Umriss eines Elternelements geht eine Ebene nach oben, nicht weiter. Ein Nachbar auf der obersten Ebene ist ein einfacher Kasten.
- Linien, die nur einen solchen Umriss erreichen, werden nicht gezeichnet.
- Der zweite Stern steht für die Nachbarn, nicht für eine tiefere Ebene: Linien zu dem, was in den Kindern des Umfangs steht, führen weiterhin zu diesen Kindern.
- Ohne Umfang ist `**` dasselbe wie `*`.

```
view containers of shop {
  include **          // the shop's containers, in an outline of the shop, and who they talk to
}
```

## Ein Container und was darin steht

`include shop` zeichnet nur den Shop; `*` und die anderen Namen sagen, was außerdem gezeichnet wird. Um den Inhalt eines Containers ohne seinen Rahmen zu zeichnen, lässt du den Container in `include` weg: `include shop.web shop.db`.

## Was `exclude` entfernt

`exclude` entfernt aus allem, was die Ansicht enthält, auch die Nachbarn und deren Elternelemente: `include **` mit `exclude person` lässt die Personen um ein System herum weg. `exclude **` ist `exclude *`, mit einer Warnung.

### Was darin steht, verschwindet auch

Ein Element, das `exclude` auswählt, durch seinen Namen, seine Art, einen Tag oder `*`, nimmt alles mit, was darin steht, egal ob die Ansicht es zeichnen würde.

| Geschrieben      | Lässt weg                                       |
| ---------------- | ----------------------------------------------- |
| `exclude shop`   | Den Shop, seine Container und deren Komponenten |
| `exclude system` | Jedes System mit allem, was es enthält          |

„Darin“ heißt: im Block des Elements geschrieben. Ein Element, das durch `in` zu einer Gruppe gehört, steht nicht in ihr.

### `exclude` gewinnt

`exclude` gewinnt. `include shop.web` mit `exclude shop` zeichnet `shop.web` nicht, und eine Warnung sagt es. Auch eine Art oder ein Tag in `include` bekommt eine, wenn alles wegfällt, was sie auswählen, und ein Teil davon nur deshalb, weil er in etwas Ausgeschlossenem steht.

Was `exclude` selbst auswählt, bekommt keine: `include mail` mit `exclude mail`.

### Der Umfang einer `view … of`

In einer `view … of x` werden `x` und die Elemente, in denen es steht, ohne ihren Inhalt ausgeschlossen, denn um diesen Inhalt geht es in der Ansicht.

| Die Ansicht          | Mit `include **` und | Ergebnis                                                       |
| -------------------- | -------------------- | -------------------------------------------------------------- |
| `view … of shop`     | `exclude shop`       | Die Container und Nachbarn des Shops, ohne seinen Umriss       |
| `view … of shop.api` | `exclude system`     | Keine anderen Systeme; die übrigen Container des Shops bleiben |

## Wenn nichts ausgewählt wird

| Geschrieben                                                                                                          | Warnung                  |
| -------------------------------------------------------------------------------------------------------------------- | ------------------------ |
| Eine Art oder ein Tag in `include`, die in der Ansicht nichts auswählen                                              | Sie fügen nichts hinzu   |
| Eine Art oder ein Tag in `exclude`, die nichts weglassen                                                             | Sie entfernen nichts     |
| Eine Ansicht mit Umfang, in dessen Element nichts oder nur Ports stehen, ohne `**` und ohne selbst genannte Elemente | Die Ansicht zeigt nichts |

## Linien zwischen C4-Instanzen

Eine Ansicht zeichnet zwischen zwei `c4:instance`s in einem `c4:environment` eine Linie für jede Linie zwischen den Elementen, die ihre `of` nennen. Sie hat deren Beschriftung, Klassifikatoren, Art, Tags und Aussehen, auch aus den Blöcken, die jene Linie nennen.

Wie eine Linie, die zu einem sichtbaren Vorfahren angehoben wird, ist sie gezeichnet, nicht geschrieben:

- wenn du die Linie des Containers umbenennst oder entfernst, ändert sich jedes Deployment-Diagramm;
- eine zwischen den beiden Kästen geschriebene Linie wird stattdessen gezeichnet;
- eine gezeichnete Linie lässt sich in `route` oder `connector` noch nicht nennen.

Eine Linie zwischen Elementen in dem, was `of` nennt, oder eine Ansicht, die nur die Knoten zeichnet, ergibt eine Linie zwischen zwei Kästen, die erste, wie bei jeder angehobenen Linie.

## Eine Ansicht eines Szenarios

Eine Ansicht `of` ein Szenario zeichnet die Schritte des Szenarios als Sequenzdiagramm oder als nummerierte Linien zwischen Kästen. [Szenarien](scenarios.md#eine-ansicht-eines-szenarios) beschreibt beides.

# Hilfslinien

Während du einen Kasten ziehst, richtet er sich an den Kästen ringsum aus. Er rastet an einer Linie eines anderen Kastens ein, sobald er höchstens 6 Pixel von ihr entfernt ist:

| Beim gezogenen Kasten                | Rastet am anderen Kasten ein an      |
| ------------------------------------ | ------------------------------------ |
| Linker Rand, Mitte oder rechter Rand | Linker Rand, Mitte oder rechter Rand |
| Oberkante, Mitte oder Unterkante     | Oberkante, Mitte oder Unterkante     |

Zwischen den ausgerichteten Kästen verläuft dann eine dünne rosa Linie, an jedem Ende etwas darüber hinaus. Ein kleines Kreuz markiert, wo jeder Kasten die Linie berührt, du siehst also, an welchen Kästen er ausgerichtet ist.

- Es können mehrere Linien zugleich erscheinen: Ein Kasten, der so breit ist wie der darüber, richtet sich links, in der Mitte und rechts aus.
- Die Reichweite ist auf dem Bildschirm bei jedem Zoom gleich.
- Das Loslassen schreibt die ausgerichtete Position, wie jede Verschiebung (`pin db at 300, 80`). Siehe [Kästen verschieben](moving.md).

## Was sich woran ausrichtet

| Du ziehst                                                             | Wie es sich ausrichtet                                                                 |
| --------------------------------------------------------------------- | -------------------------------------------------------------------------------------- |
| Einen einzelnen Kasten                                                | Mit seinem eigenen Umriss oder, wenn er gedreht ist, mit dem Umriss der gedrehten Form |
| Mehrere ausgewählte Kästen oder eine Gruppe                           | Mit dem Rechteck, das sie alle umschließt                                              |
| Eine Notiz, einen Text, eine Legende oder einen Rahmen mit einem `at` | An den Kästen und den anderen Dekorationen                                             |
| Einen Kasten in seinem Container                                      | Auch an den Rändern des Containers selbst                                              |

- Kästen, die sich zusammen bewegen, richten sich nie aneinander aus.
- Richtest du einen Kasten an den Rändern seines Containers aus, bekommt er denselben Abstand wie seine Nachbarn.
- Ein Kasten richtet sich nie an dem aus, was in ihm steckt.
- An Ports, Tabellenzeilen und Kästen, die am Rand eines anderen oder auf einer Linie gezeichnet sind, wird nichts ausgerichtet. Sie bewegen sich mit dem, wozu sie gehören.

## Wann es keine Hilfslinien gibt

Hilfslinien erscheinen bei jedem einfachen Ziehen in jeder Ansicht, außer hier:

| Das Ziehen                                                       | Was den Kasten stattdessen platziert                                     |
| ---------------------------------------------------------------- | ------------------------------------------------------------------------ |
| Eine Lebenslinie einer Sequenzansicht                            | Die Reihenfolge der Lebenslinien                                         |
| Ein Kasten auf dem Weg in einen Container oder aus ihm heraus    | Das Layout. In einer `layout fixed`-Ansicht erscheinen dafür Hilfslinien |
| Ziehen mit gedrückter Option-Taste (Alt unter Windows und Linux) | Das Layout, das den Kasten nach seinen Nachbarn platziert                |

## Zusammen mit dem Raster

Ist das Raster eingeblendet, gewinnt eine Hilfslinie auf der Achse, auf der sie ausrichtet, und auf der anderen gilt weiter das Raster. Richtest du deinen Kasten an einem aus, der abseits des Rasters liegt, liegt auch deiner auf dieser Achse abseits davon. Siehe [Das Raster](grid.md).

## Hilfslinien ausschalten

Halte beim Ziehen Command (Ctrl unter Windows und Linux) gedrückt, um einen Kasten genau dort abzulegen, wo du loslässt, weder an Hilfslinien noch am Raster ausgerichtet.

Um Hilfslinien dauerhaft auszuschalten, wähle **View ▸ Snap to guides**. Wie das Raster ist das eine Einstellung der App, nicht der Zeichnung: Sie schreibt nichts in deinen Text, und DiaDraw merkt sie sich über einen Neustart hinweg. Hilfslinien sind an, bis du sie ausschaltest.

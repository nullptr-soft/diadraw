# Das Raster

Das Raster hilft dir, Kästen von Hand auszurichten. Es ist hinter dem Diagramm in blassen Punkten gezeichnet, mit einem kräftigeren Punkt bei jedem fünften Schritt. Zoomst du weit heraus, verschwinden zuerst die helleren.

| Ziel                            | So geht es                                                                                                         |
| ------------------------------- | ------------------------------------------------------------------------------------------------------------------ |
| Das Raster ein- oder ausblenden | Wähle **View ▸ Show grid**, drücke ⌘' (Ctrl+') oder nimm die Rasterschaltfläche rechts unten auf der Zeichenfläche |
| Seinen Schritt ändern           | Wähle 5, 10, 20 oder 40 unter **View ▸ Grid spacing**. Das blendet das Raster auch ein                             |

Öffnest du DiaDraw zum ersten Mal, ist das Raster mit einem Schritt von 20 eingeblendet. Danach merkt sich die App deine Wahl, auch über einen Neustart hinweg. Blende das Raster aus, um frei zu ziehen, und wieder ein, um zum selben Schritt zurückzukehren.

Das Raster ist eine Einstellung der App, nicht der Zeichnung. Es zu ändern lässt den Text deines Diagramms und die Positionen darin unberührt.

## Was auf dem Raster landet

Ist das Raster eingeblendet, landet darauf, was du auf der Zeichenfläche tust:

| Was du tust                                                                          | Wo es landet                                          |
| ------------------------------------------------------------------------------------ | ----------------------------------------------------- |
| Einen Kasten verschieben                                                             | Seine linke obere Ecke geht zum nächsten Rasterpunkt  |
| Die Größe eines Kastens in einer `layout fixed`-Ansicht ändern                       | Die Ecke, an der du ziehst, geht zu einem Rasterpunkt |
| Die Größe eines Kastens in einer anderen Ansicht oder eines gedrehten Kastens ändern | Seine Breite und Höhe werden ganze Rasterschritte     |
| Eine Linie in einer `layout fixed`-Ansicht knicken                                   | Der Knickpunkt geht zu einem Rasterpunkt              |
| Das Ende einer Linie an der Seite ihres Kastens entlangziehen                        | Es hält dort an, wo eine Rasterlinie die Seite kreuzt |

Ein verschobener Kasten bekommt Rasterzahlen in seine Zeile: `pin db at 260, 240` bei einem Schritt von 20. In einem Container [zählt der Punkt ab dessen Ecke](moving.md), die Zahlen dort sind also nur dann die des Rasters, wenn auch der Container darauf liegt.

In den Ansichten mit automatischem Layout entscheidet das Layout, wohin ein in der Größe geänderter Kasten kommt, und nur sein `size` wird geschrieben. Deshalb landet dort die Größe auf dem Raster.

Siehe [Kästen verschieben](moving.md) und [Größe ändern und drehen](resize-and-rotate.md).

## Was nicht darauf landet

| Was du tust                                                                | Was geschieht                                                                      |
| -------------------------------------------------------------------------- | ---------------------------------------------------------------------------------- |
| Einen Kasten in eine Linie mit einem anderen bringen                       | Auf dieser Achse gewinnt die [Hilfslinie](alignment-guides.md)                     |
| Einen Kasten in einen anderen Container verschieben                        | Das Layout platziert ihn, außer in einer `layout fixed`-Ansicht                    |
| Die Größe mit gedrückter Umschalttaste ändern, was die Proportionen erhält | Die Größe rastet nicht ein                                                         |
| Einen Kasten drehen                                                        | Er behält seine eigenen Schritte von 15°                                           |
| Mit gedrückter Option-Taste ziehen (Alt unter Windows und Linux)           | Der Kasten wird nach seinen Nachbarn platziert, wie das Layout es für richtig hält |
| Mit gedrückter Command-Taste ziehen (Ctrl unter Windows und Linux)         | Der Kasten landet genau dort, wo du loslässt                                       |

In einer `layout fixed`-Ansicht schreibt das Ziehen mit gedrückter Option-Taste weiterhin `pin … at`. Es legt den Kasten genau dort ab, wo du loslässt, abseits des Rasters.

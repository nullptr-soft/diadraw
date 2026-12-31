# Größe ändern und drehen

Ein Kasten auf der Zeichenfläche lässt sich in jeder Ansicht größer oder kleiner machen und in jeder außer einem Sequenzdiagramm drehen. Jede Änderung ist eine Zeile in der Ansicht und gilt deshalb nur für sie: Dasselbe Element kann in einer Detailansicht groß und in einer Übersicht klein sein.

```diadraw example
model {
  web = container "Web app"
  db = database "Orders"
  web -> db "writes"
}

view checkout {
  include *
  size web 220, 90
  rotate db -15
}
```

| Ziel                                        | So geht es                                                 | Die Ansicht bekommt |
| ------------------------------------------- | ---------------------------------------------------------- | ------------------- |
| Die Größe eines Kastens ändern              | Zieh an einem seiner Eckgriffe                             | `size web 220, 90`  |
| Einem Kasten seine eigene Größe zurückgeben | Doppelklicke auf einen Eckgriff oder wähle **Size to fit** | kein `size` für ihn |
| Einen Kasten drehen                         | Zieh an dem runden Griff bei seiner rechten oberen Ecke    | `rotate db -15`     |

Die Griffe erscheinen, wenn genau ein Kasten ausgewählt ist, in der Web-App und in der Desktop-App.

## Die Größe ändern

Wähle einen Kasten aus, und an jeder Ecke erscheint ein kleiner quadratischer Griff. Zieh an einem: Die gegenüberliegende Ecke bleibt, wo sie ist, und die neue Größe steht beim Ziehen über dem Kasten.

| Während du ziehst          | Was geschieht                                                                                                       |
| -------------------------- | ------------------------------------------------------------------------------------------------------------------- |
| Keine Taste gedrückt       | Die Ecke folgt dem Zeiger. Ist das [Raster](grid.md) eingeblendet, landet sie darauf                                |
| **Umschalttaste** gedrückt | Der Kasten behält seine Proportionen: Breite und Höhe ändern sich zusammen, unabhängig vom Raster                   |
| Der Kasten wird klein      | Er hält bei 10 × 10 an oder bei einem ganzen Rasterschritt, wenn das Raster eingeblendet und der Schritt größer ist |

Mit der Umschalttaste folgt die Größe derjenigen der beiden Richtungen, in der der Zeiger mehr verlangt. Größen sind ganze Zahlen, das Verhältnis bleibt also auf eine Einheit genau erhalten.

### Wo die Größe steht

| Die Ansicht                                                           | Was das Loslassen schreibt                                                                           |
| --------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------- |
| Automatisch angeordnet (`layered`, `tree`, `grid`, `radial`, `force`) | `size web 220, 90`. Das Layout ordnet den Rest darum herum an, der Kasten kann sich also verschieben |
| Ein Sequenzdiagramm                                                   | `size web 220, 90`, die Größe des Kopfes des Teilnehmers                                             |
| Eine [feste Ansicht](fixed-views.md)                                  | Die Größe kommt in die eigene Zeile des Kastens: `pin web at 40, 60 size 220, 90`                    |

### Die Größe eines Containers ändern

Ein Container, also ein Kasten mit anderen Kästen darin, lässt sich in jeder Ansicht in der Größe ändern. Sein `size` ist das Mindeste, was er einnimmt:

- Er wird nie kleiner als seine Kinder samt deren Abstand zum Rand.
- Der Platz, den er gewinnt, kommt rechts und unten hinzu. Die Kinder behalten also ihren Platz unter seinem Namen.
- Eine Größe, die in keiner Richtung über die Kinder hinausgeht, bewirkt nichts.

Die Zeichenfläche hinterlässt keine solche Größe. Machst du einen Container kleiner als seine Kinder, schreibt das keine und entfernt die, die er hatte.

Eine Bearbeitung kann auch dazu führen, dass die Kinder in beiden Richtungen mehr Platz brauchen, als `size` gibt, etwa wenn du einen Kasten hinzufügst oder vergrößerst. Sie nimmt dann das `size` aus der Ansicht, in der du bist, und einmal Rückgängig bringt es zurück.

Eine von dir eingetippte Größe, die nichts bewirkt, wird über der Zeichenfläche genannt, unter den Layouthinweisen, die sich nicht erfüllen ließen. Klicke dort darauf, um zu ihrer Zeile zu kommen.

Ein Container mit einem `pin` in einer festen Ansicht ist die Ausnahme: Er nimmt genau die Größe an, die er bekommt, auch eine kleinere als seine Kinder.

## Einen Kasten an seinen Inhalt anpassen

Um eine Größenänderung zurückzunehmen und einem Kasten die Größe zu geben, die seine Beschriftung und seine Form brauchen, passe ihn an:

| Wo                                               | Was zu tun ist                                                |
| ------------------------------------------------ | ------------------------------------------------------------- |
| Am Kasten                                        | Doppelklicke auf einen seiner Eckgriffe                       |
| Die Menüleiste                                   | **Diagram ▸ Size to fit** (⌥⌘= auf dem Mac, Ctrl+Alt+= sonst) |
| Das Rechtsklickmenü oder **⋯** neben der Auswahl | **Size to fit**                                               |
| Die Leiste neben mehreren ausgewählten Kästen    | **Size to fit**                                               |

Der Befehl wirkt auf alle ausgewählten Kästen zugleich und lässt sich in einem Schritt rückgängig machen.

Das Anpassen nimmt die Größe aus dem Text und schreibt keine neue. Der Kasten folgt von da an seinem Inhalt: Benenne ihn um, und er wächst oder schrumpft mit.

| Der Kasten                                                              | Was sich im Text ändert                                                               |
| ----------------------------------------------------------------------- | ------------------------------------------------------------------------------------- |
| In einer automatisch angeordneten Ansicht oder in einem Sequenzdiagramm | Seine `size`-Zeile verschwindet                                                       |
| In einer festen Ansicht                                                 | Er behält seinen Platz: Aus `pin web at 40, 60 size 220, 90` wird `pin web at 40, 60` |
| Ein Container in einer festen Ansicht                                   | Er behält seinen Platz ebenso und wird so groß, wie sein Inhalt es verlangt           |
| Ein Container in einer anderen Ansicht                                  | Seine `size`-Zeile verschwindet, und er umschließt wieder seine Kinder                |
| Ein Kasten ohne eigene Größe                                            | Nichts: Er passt schon                                                                |

## Drehen

Ein ausgewählter Kasten hat knapp neben seiner rechten oberen Ecke einen runden Griff. Zieh ihn um den Kasten herum: Der Kasten dreht sich so weit, wie der Zeiger um seinen Mittelpunkt wandert, und der Winkel steht beim Ziehen über dem Kasten.

| Was             | Wie er funktioniert                                                                                       |
| --------------- | --------------------------------------------------------------------------------------------------------- |
| Der Winkel      | Rastet bei einem Vielfachen von 15° ein, wenn er weniger als 5° davon entfernt ist, sonst bei ganzen Grad |
| Das Loslassen   | Schreibt `rotate db -15`: Grad im Uhrzeigersinn, ein negativer Winkel dreht also gegen den Uhrzeigersinn  |
| Wieder aufrecht | Drehst du den Kasten auf 0° zurück, wird die Zeile entfernt                                               |

Die Beschriftung dreht sich mit der Form. Linien setzen am gedrehten Umriss an, und automatische Layouts lassen Platz für die gedrehte Form: Ein langer Kasten, der hochkant steht, nimmt also den Platz eines hohen ein.

### Einen Container drehen

Ein Container hat denselben Griff und dreht sich als Ganzes um die Mitte seines Kastens. Das macht `rotate shop 30` mit ihm:

| Teil                                                                | Was damit passiert                                                       |
| ------------------------------------------------------------------- | ------------------------------------------------------------------------ |
| Sein Titel, seine Kinder, deren Ports und die Linien zwischen ihnen | Drehen sich mit ihm. Die Anordnung darin bleibt so, wie sie aufrecht ist |
| Eine Linie zu etwas außerhalb                                       | Führt dorthin, wo das Kind nach der Drehung liegt                        |
| Der Text an Linien sowie Notizen, Texte und Rahmen der Ansicht      | Bleiben aufrecht                                                         |
| Ein Kind mit eigenem `rotate`                                       | Seine Drehung kommt zu der des Containers hinzu                          |

Ein um 30° gedrehtes Kind in einem um 45° gedrehten Container wird mit 75° gezeichnet, und diesen Winkel zeigt sein Griff.

Du kannst den Inhalt weiter anordnen. Ein Kasten folgt dem Zeiger, wenn du ihn ziehst oder seine Größe änderst, auch in den Container hinein und aus ihm heraus, und ebenso die Knicke einer Linie.

Der Text hält fest, wo alles vor der Drehung liegt. Seine Zahlen können sich also in einer anderen Richtung ändern, als der Zeiger geht. Mit gedrückter Option-Taste (Alt) wird ein Kasten nach den Seiten des Containers platziert: In einem um 90° gedrehten Container liegt ein Kasten, den du rechts von einem anderen ablegst, `above` diesem.

### Hinweise in einem gedrehten Container

| Der Hinweis                                                                                | Was damit passiert                                    |
| ------------------------------------------------------------------------------------------ | ----------------------------------------------------- |
| Das `pin … at` eines Kindes                                                                | Sagt, wo das Kind vor der Drehung liegt               |
| Das `via` einer Linie, deren beide Enden darin liegen                                      | Sagt, wo die Linie vor der Drehung knickt             |
| Das `via` einer Linie zu etwas außerhalb                                                   | Sagt, wo die Linie so knickt, wie sie gezeichnet wird |
| Ein `align`, ein `order` oder ein `pin … below …` zwischen etwas darin und etwas außerhalb | Wird nicht erfüllt                                    |

Ein Hinweis, der nicht erfüllt wird, steht über der Zeichenfläche, wie die Größe eines Containers, die nichts bewirkt.

### Was sich nicht drehen lässt

Diese Elemente haben keinen runden Griff, und ein `rotate` an einem davon wird ebenso über der Zeichenfläche genannt:

- ein Teilnehmer eines Sequenzdiagramms;
- eine Lane, eine andere Gruppe, die um das gezeichnet ist, was darin (`in`) liegt, oder ein Bogen quer über Linien;
- ein Port oder eine Tabellenzeile für sich allein;
- ein Element mit anderen darin, das in acht gedrehten steckt.

Exporte nach draw.io und BPMN zeichnen jedes Element aufrecht.

## Was mit deinem Text passiert

| Die Bearbeitung                            | Was geschrieben wird                                                                                            |
| ------------------------------------------ | --------------------------------------------------------------------------------------------------------------- |
| Ein `size` oder `rotate`, das schon da ist | Wird an Ort und Stelle umgeschrieben; ein Kommentar dahinter und der Name, wie du ihn geschrieben hast, bleiben |
| Ein neues `size` oder `rotate`             | Kommt hinter die anderen Zeilen der Ansicht, mit dem vollen Namen des Elements, etwa `shop.web`                 |
| Das Verschieben eines Kastens              | Ändert nie sein `size` oder `rotate`                                                                            |
| Die Zahlen                                 | Größen sind ganze Zahlen. Drehungen haben höchstens ein Zehntelgrad, von -180 bis 180                           |

# Formen gruppieren

Eine Gruppe ist ein Rahmen mit Titel um Formen, die zusammengehören, etwa „Backend“ um einen Dienst und seine Datenbank. Du machst sie aus dem, was auf der Zeichenfläche ausgewählt ist, und im Text wird sie ein `group`-Block.

## Welchen Rahmen du nimmst

Drei Sorten von Rahmen sehen ähnlich aus und bedeuten Verschiedenes:

| Rahmen                                              | Was es ist                                                                  | Wo er zu sehen ist    | Wie du ihn machst                                                                                   |
| --------------------------------------------------- | --------------------------------------------------------------------------- | --------------------- | --------------------------------------------------------------------------------------------------- |
| Eine Gruppe                                         | Elemente, die im Modell unter einem Titel zusammengefasst sind              | In jeder Ansicht      | Wähle sie aus und dann **Group selection**                                                          |
| Ein [Rahmen](annotating-a-view.md) aus **Annotate** | Eine gestrichelte Linie um Elemente, eine Anmerkung zu einem einzelnen Bild | Nur in dieser Ansicht | **Add shape ▸ Annotate ▸ Box**                                                                      |
| Ein Container, etwa ein System                      | Ein eigenes Element, dem die darin gehören                                  | In jeder Ansicht      | Füge ihn hinzu und [zieh die anderen hinein](moving.md#einen-kasten-in-einen-container-verschieben) |

Eine Gruppe ist kein Element. Keine Linie kann an ihr enden, und die IDs der Elemente darin bleiben, wie sie sind.

## Eine Gruppe bilden

Wähle eine oder mehrere Formen aus und drücke ⌘G (Ctrl+G unter Windows und Linux). **Edit ▸ Group selection**, die Leiste neben mehreren ausgewählten Formen und das Rechtsklickmenü tun dasselbe. Die neue Gruppe heißt „Group“, und ihr Titel ist zum Tippen offen: Gib einen Namen ein und drücke die Eingabetaste.

Die Tasten gelten für das, was auf der Zeichenfläche ausgewählt ist. Hast du gerade im Textbereich oder in einem Feld getippt, klicke zuerst auf die Zeichenfläche.

```
model {
  web = container "Web"
  // Takes the orders.
  api = container "API"
  mail = container "Mail"
  db = database "Orders"
  api -> db "stores"
}
```

Sind `api` und `db` als „Backend“ gruppiert, wird daraus

```
model {
  web = container "Web"
  group "Backend" {
    // Takes the orders.
    api = container "API"
    db = database "Orders"
  }
  mail = container "Mail"
  api -> db "stores"
}
```

Der Block wird dort geschrieben, wo das erste der Elemente stand, und die anderen rücken zu ihm auf. Jedes nimmt seine Kommentare mit: die direkt darüber und einen daneben, wenn sonst nichts in seiner Zeile steht.

Der übrige Text bleibt, wie er ist. Undo nimmt zuerst den getippten Titel zurück und dann die Gruppe.

### Was in eine Gruppe kann

| Du wählst aus                                 | Was geschieht                                                     |
| --------------------------------------------- | ----------------------------------------------------------------- |
| Formen in einem Container oder alle in keinem | Sie werden dort gruppiert                                         |
| Eine einzelne Form                            | Sie bekommt eine eigene Gruppe                                    |
| Eine Form und etwas in ihr                    | Die Form wird gruppiert, mit dem, was in ihr steckt               |
| Eine Gruppe, allein oder mit Formen daneben   | Die neue Gruppe kommt darum herum                                 |
| Alle oder einige Formen einer Gruppe          | Die neue Gruppe entsteht innerhalb dieser                         |
| Formen in verschiedenen Containern            | Abgelehnt: Eine Gruppe enthält Elemente eines einzigen Containers |
| Formen in verschiedenen Gruppen               | Abgelehnt: Löse zuerst die Gruppen auf                            |
| Einen Port oder eine Tabellenzeile            | Abgelehnt: Sie bleiben an ihrem Element. Wähle das Element aus    |
| Eine Form, die eine andere Datei deklariert   | Abgelehnt: Ändere jene Datei                                      |

Wird eine Gruppe abgelehnt, sagt eine Meldung, warum, und nichts ändert sich.

## Eine Form hinein- oder herausverschieben

Zieh eine Form auf den Rahmen der Gruppe, zwischen die Formen darin oder auf ihren Titel, und lass los: Sie kommt in die Gruppe. Zieh sie aus dem Rahmen auf die leere Zeichenfläche, und sie verlässt sie. Beim Ziehen ist der Rahmen, in den sie käme, umrandet, und das Schildchen sagt `into group Backend` oder `out of group Backend`.

Bei einem Container sagt das Schildchen `into Shop`, ohne das Wort „group“. Auch eine Form in der Gruppe kann zum Container werden: Steht der Zeiger auf `api`, sagt das Schildchen `into api`.

| Du ziehst                                                                | Was geschieht                                                                  |
| ------------------------------------------------------------------------ | ------------------------------------------------------------------------------ |
| Eine Form auf den Rahmen                                                 | Sie kommt in die Gruppe, als letzte in deren Block                             |
| Eine Form in einem Container auf einen Rahmen außerhalb davon            | Sie verlässt auch den Container, und ihre ID ändert sich                       |
| Eine Form aus einer Gruppe auf den Rahmen einer anderen                  | Sie wechselt die Gruppe                                                        |
| Eine Form aus einer inneren Gruppe auf den äußeren Rahmen                | Sie bleibt in der äußeren Gruppe                                               |
| Eine Form aus ihrem Rahmen heraus                                        | Sie verlässt die Gruppe und wird direkt hinter deren Block geschrieben         |
| Eine Form innerhalb ihres eigenen Rahmens                                | Sie wird nur verschoben                                                        |
| Die einzige in einem Rahmen gezeichnete Form auf die leere Zeichenfläche | Sie behält ihre Gruppe: Der Rahmen kommt mit. Verwende stattdessen **Ungroup** |
| Mehrere ausgewählte Formen oder eine Gruppe an ihrem Rahmen              | Sie bewegen sich zusammen und bleiben in ihren Gruppen                         |

Ziehst du `mail` auf den Rahmen von „Backend“, wird aus dem Text oben

```
model {
  web = container "Web"
  group "Backend" {
    // Takes the orders.
    api = container "API"
    db = database "Orders"
    mail = container "Mail"
  }
  api -> db "stores"
}
```

Die Form nimmt ihre Kommentare mit, wie in einen Container.

Geht die letzte Form einer Gruppe in eine andere Gruppe oder einen Container, wird die leere Gruppe entfernt. Kommentare und Zeilen, die in dem Block stehen, bleiben, wo sie waren, ebenso ein Block, der eine Zeile mit einem Fehler enthält. Undo bringt beides zurück.

Was mit dem Platz der Form passiert, hängt von der Ansicht ab:

| Ansicht                                         | Der Platz der Form                                                                                                           |
| ----------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------- |
| Die, in der du ziehst, mit automatischem Layout | Das Layout platziert sie, in der Gruppe oder außerhalb. Ihr `pin` und ihr Name in einem `align` oder `order` werden entfernt |
| Die, in der du ziehst, mit `layout fixed`       | Sie wird dort angeheftet, wo du loslässt                                                                                     |
| Jede andere                                     | Ihre Zeilen bleiben. Wechselt sie auch den Container, [verschwinden sie](moving.md#wohin-der-kasten-kommt)                   |

Um stattdessen den Rahmen zu vergrößern, halte beim Ziehen Command (Ctrl unter Windows und Linux) gedrückt: Außerhalb des Rahmens behält die Form ihre Gruppe, und der Rahmen wächst mit. Ein Container nimmt sie trotzdem auf.

## Den Titel ändern

| Wo                     | Wie                                                                                                                         |
| ---------------------- | --------------------------------------------------------------------------------------------------------------------------- |
| Auf der Zeichenfläche  | Doppelklicke auf den Titel, oder wähle die Gruppe aus und drücke F2                                                         |
| Der Bereich Properties | Wähle die Gruppe aus und tippe in **Title**                                                                                 |
| Die Menüs              | **Edit ▸ Edit label** oder **Edit ▸ Rename**, oder klicke mit der rechten Maustaste auf den Rahmen und wähle **Edit title** |

Die Eingabetaste übernimmt ihn, und Escape lässt ihn, wie er war. Eine Gruppe braucht einen Titel, ein leerer wird also nicht angenommen. Zwei Gruppen dürfen denselben Titel haben.

Um eine Gruppe auszuwählen, klicke auf ihren Titel oder ihren Rahmen.

## Eine Gruppe auflösen

Wähle eine oder mehrere Gruppen aus und drücke ⇧⌘G (Ctrl+Umschalt+G) oder wähle **Edit ▸ Ungroup**. Der Rahmen verschwindet, und was darin war, bleibt, an derselben Stelle im Text und auf der Zeichenfläche ausgewählt. Steckte die Gruppe in einer anderen, sind ihre Formen jetzt in dieser.

**Delete** ist etwas anderes: Es entfernt die Gruppe und alles darin aus der Datei.

## Was es mit dem Layout macht

In einer Ansicht, die das Layout anordnet, stehen die Formen einer Gruppe nebeneinander, das Gruppieren kann sie also verschieben. In einer `layout fixed`-Ansicht bleibt jede angeheftete Form an ihrem Platz, und der Rahmen wird um sie gezeichnet.

Hin und wieder lässt der Rahmen keinen Platz für etwas, das die Ansicht verlangt, zum Beispiel für eine Form außerhalb der Gruppe, die ein `pin` oder ein `align` neben einer darin hält. Diese Zeile der Ansicht wird dann durch dieselbe Änderung entfernt, und Undo bringt sie mit der alten Gruppierung zurück. Dasselbe gilt für Ungroup.

## In VS Code

Klicke in der Vorschau mit der rechten Maustaste auf eine Auswahl, um **Group Selection** und **Ungroup** zu finden, und doppelklicke auf den Titel einer Gruppe, um ihn zu ändern. Die beiden Befehle haben dort keine Tasten, weil VS Code mit Ctrl+G zu einer Zeile springt.

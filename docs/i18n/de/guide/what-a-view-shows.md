# Was eine Ansicht zeigt

Eine Ansicht zeichnet einen Teil der Elemente in der Datei: die, die ihre Zeile `include` auswählt, ohne die, die ihre Zeile `exclude` wegnimmt ([die Referenz](../dsl/views-and-scenarios.md#ansichten-und-selektoren)). Diese Ansicht zeigt alles außer `mail`:

```diadraw example
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db = database "Orders"
  }
  mail = system "Mail"
  customer -> shop.web "orders"
  shop.web -> shop.db "writes"
  shop.web -> mail "sends"
}

view checkout {
  include *
  exclude mail
}
```

Beide Zeilen schreibt der Bereich Properties, und auch die Zeichenfläche, wenn du eine Form zu einer Ansicht hinzufügst oder daraus entfernst.

## Wählen, was sie zeigt

Klicke auf eine leere Stelle der Zeichenfläche. Der Bereich Properties beginnt mit **View**, also mit der Ansicht, die du gerade siehst:

| Feld                    | Was es auswählt                                                                                           | Was es schreibt     |
| ----------------------- | --------------------------------------------------------------------------------------------------------- | ------------------- |
| **View of**             | Wovon die Ansicht handelt: vom ganzen Diagramm, von einem Element mit etwas darin oder von einem Szenario | Den Namen nach `of` |
| **Shows**               | Was davon zu zeichnen ist: alles oder nur, was du aufzählst                                               | `include`           |
| **List**                | Die Namen, Arten und Tags, die gezeichnet werden. Es ist da, wenn **Shows** auf **Only these** steht      | `include`           |
| **Except**              | Was wegzulassen ist. Es hat Vorrang vor **Shows**, und der Inhalt eines Containers geht mit               | `exclude`           |
| **Number the messages** | Nummern an den Nachrichten. Es ist bei einem Sequenzdiagramm da                                           | `autonumber`        |

Jedes schreibt seine eigene Zeile und lässt den Rest der Ansicht, wie du ihn geschrieben hast, und Undo nimmt es zurück:

```
view checkout of shop {     // was: view checkout
  include container mail    // Only these: container, mail
  exclude tag "old"         // Except: tag "old"
}
```

### Das Feld Shows

Was zur Wahl steht, hängt davon ab, wovon die Ansicht handelt:

| Wovon die Ansicht handelt | Erste Wahl            | Weitere                                 |
| ------------------------- | --------------------- | --------------------------------------- |
| Vom ganzen Diagramm       | **Everything**        | **Only these**                          |
| Von einem Element         | **What is inside**    | **With its neighbours**, **Only these** |
| Von einem Szenario        | **Every participant** | **Only these**                          |

**With its neighbours** schreibt `include **`. Das zeichnet den Rahmen des Elements und das, wohin seine Linien führen.

### Die Listen

**List** und **Except** werden gleich ausgefüllt:

| Ziel                          | So geht es                                                                                             |
| ----------------------------- | ------------------------------------------------------------------------------------------------------ |
| Einen Eintrag hinzufügen      | Tippe einen Namen, eine Art oder einen Tag ein und drücke die Eingabetaste, oder wähle einen Vorschlag |
| Mehrere auf einmal hinzufügen | Trenne sie mit Kommas                                                                                  |
| Einen Eintrag wegnehmen       | Klicke auf sein ×                                                                                      |
| Den letzten Eintrag wegnehmen | Drücke im leeren Feld die Rücktaste                                                                    |

Ein Eintrag wird geschrieben wie im Text: `shop.web`, `container`, `tag "old"`, `container tag "old"`.

- Ein Name, der nichts bezeichnet, bleibt im Feld, und eine Meldung sagt, warum.
- Ebenso eine andere Schreibweise für etwas, das schon auf der Liste steht, etwa `db` für `shop.db`.
- Eine leere Liste wird nicht geschrieben. Wählst du **Only these**, ändert sich die Ansicht, sobald du etwas hinzufügst.
- Nimmst du den letzten Eintrag weg, gilt wieder die erste Wahl bei **Shows**.

### Ändern, wovon die Ansicht handelt

**View of** kann mehr ändern als den Namen nach `of`. Es sorgt dafür, dass die Namen in der Ansicht dieselben Elemente meinen:

- Ein Name, der von dort ein anderes Element oder keines finden würde, wird umgeschrieben. `web` in einer `view … of shop` wird zu `shop.web`, wenn die Ansicht vom ganzen Diagramm handelt.
- Ein Name, der nichts gefunden hat, bleibt, wie er ist, und findet sein Element jetzt vielleicht.
- Hat ein Element dort den Namen einer Linie, die die Routen der Ansicht verwenden, wird die Änderung mit einer Meldung abgelehnt, die beide nennt.

Ein Szenario wird als Sequenz gezeichnet und alles andere in Ebenen. Wird die Ansicht zu einer Szenarioansicht oder hört sie auf, eine zu sein, verschwinden manche ihrer Zeilen:

| In der Ansicht                                                               | Was geschieht                                                                              |
| ---------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------ |
| Das übliche Layout der alten Sorte, mit Richtung und Abstand in seiner Zeile | Verschwindet                                                                               |
| Ein Layout einer anderen Sorte, etwa `layout tree`                           | Bleibt                                                                                     |
| `include *`                                                                  | Verschwindet, wenn die Ansicht zu der eines Szenarios wird, damit sie die Teilnehmer zeigt |
| `autonumber`                                                                 | Verschwindet, wenn die Ansicht nicht mehr die eines Szenarios ist                          |
| Eine Liste von Namen, Arten und Tags                                         | Bleibt                                                                                     |

## Eine Form hinzufügen

Alles, was du hinzufügst, kommt in die Datei, und die Ansicht, die du gerade siehst, zeigt es: eine Form oder Vorlage aus **Add shape**, einen Port oder eine Schnittstelle und was du einfügst oder duplizierst. Was sich dadurch in der Ansicht ändert, hängt von ihren Zeilen ab:

| Die Ansicht                                      | Was das Hinzufügen einer Form in ihr ändert        |
| ------------------------------------------------ | -------------------------------------------------- |
| Zeigt alles: `include *` oder gar kein `include` | Nichts                                             |
| Zählt ihre Elemente auf                          | Der neue Name kommt ans Ende ihrer Zeile `include` |

```
view checkout {
  include customer shop payments   // the main parts
}
```

Hier wurde `payments` auf der Zeichenfläche hinzugefügt. Die anderen Ansichten behalten ihre Zeilen, eine, die ihre Elemente aufzählt, zeigt die neue Form also nicht.

Zwei Sorten von Ansichten zeigen vielleicht nicht, was du hinzufügst. Die Form steht trotzdem in der Datei, und eine Meldung sagt, dass die Ansicht sie nicht zeigt:

- Eine Ansicht, deren Zeile `exclude` die Form wegnimmt, etwa `exclude database` bei einer Datenbank. `exclude` hat immer Vorrang vor `include`, die Zeichenfläche lässt es also, wie es ist.
- Ein Sequenzdiagramm ohne `include`. Es zeichnet eine Lebenslinie für jeden Teilnehmer, den seine Schritte nennen, ein neues Element erscheint also, sobald ein Schritt es nennt.

## Eine Form aus einer einzelnen Ansicht entfernen

Wähle eine oder mehrere Formen aus und dann **Edit ▸ Remove from this view**, oder klicke mit der rechten Maustaste darauf und wähle dort denselben Befehl. Sie verlassen nur diese Ansicht: Die Datei behält die Elemente und ihre Linien, und die anderen Ansichten auch. **Delete** entfernt eine Form aus der ganzen Datei.

| Was die Form in die Ansicht bringt       | Was das Entfernen schreibt                                        |
| ---------------------------------------- | ----------------------------------------------------------------- |
| Ihr Name in der Zeile `include`          | Der Name verschwindet aus der Zeile                               |
| Etwas anderes, etwa `*` oder eine Art    | Ihr Name kommt zu `exclude`                                       |
| Die letzten Namen in der Zeile `include` | Sie bleiben in `include` und werden auch in `exclude` geschrieben |

```
view overview {
  include *
  exclude audit legacy   // removed on the canvas: `legacy` was added to the line
}
```

Eine Zeile `include` bleibt nie leer, denn eine Ansicht ohne sie zeigt alles. Deshalb bleiben die letzten Namen darin (bei einem Container nur sein eigener) und kommen auch in `exclude`, was die Ansicht leer lässt.

Auch eine Art oder ein Tag in `include` bleibt. War alles, was sie auswählen, in dem enthalten, was du entfernt hast, sagt eine Warnung, dass sie jetzt nichts beitragen.

### Container und ihre Teile

- Der Inhalt eines Containers geht mit ihm: `exclude shop` lässt `shop` und alle seine Teile weg, auch die, die du später hinzufügst.
- Entfernst du nur einen Teil, bleibt der Container. Eine Linie dieses Teils wird dann zum Container gezeichnet.
- In einer Ansicht eines einzelnen Elements (`view … of shop`) nimmt der Name dieses Elements nur seinen Umriss weg. Entfernst du den Umriss samt Inhalt, wird jeder Teil genannt.

### Was sonst noch aus der Ansicht verschwindet

Auch was diese Ansicht über die Form sagt, verschwindet:

- ihre Zeilen `pin`, `size` und `rotate`
- ein `pin`, das eine andere Form neben sie setzt
- die Routen ihrer Linien
- ihr Name in einem `align` oder einem `order`
- die Notizen neben ihr

Für die Linien einer entfernten Form gelten diese Regeln:

- Eine Linie, die [als Konnektoren](../dsl/connectors.md) gezeichnet ist, bleibt, solange eines ihrer Enden bleibt, als Verweis auf das, was die Ansicht weglässt.
- Eine Linie allein lässt sich nicht aus einer Ansicht entfernen: Sie wird immer gezeichnet, wenn ihre beiden Enden es werden.
- In einem Sequenzdiagramm verschwindet die Lebenslinie mit den Nachrichten zu ihr und von ihr. Das Szenario hat diese Schritte weiterhin, eine Warnung sagt also, dass diese Ansicht sie weglässt.

## Sie zurückholen

Undo bringt die Form dorthin zurück, wo sie war. Später nimmst du die Listen unter **View** im Bereich Properties oder bearbeitest den Text:

| Wo der Name der Form steht | So holst du die Form zurück                                         |
| -------------------------- | ------------------------------------------------------------------- |
| In **Except** (`exclude`)  | Nimm ihn heraus. Das bringt auch ihre Teile zurück                  |
| Nicht in **Except**        | Setze ihn wieder in **List** (`include`), mit den Namen ihrer Teile |

Ein Name in beiden Listen wird nicht gezeigt, denn `exclude` hat Vorrang. Auch ein Teil eines Containers nicht, den `exclude` nennt: Eine Warnung sagt das, wenn `include` den Teil nennt.

## Die Reihenfolge der Ansichten

Die Ansichtsauswahl über der Zeichenfläche und **Diagram ▸ Views** zählen die Ansichten in der Reihenfolge des Textes auf. Mit der ersten öffnet sich ein Diagramm, und dieselbe Ansicht entsteht auf der Befehlszeile, im Python-Paket und in Markdown, wenn du keine nennst. [Präsentieren](panels.md#präsentieren) geht die Ansichten in dieser Reihenfolge durch, und die Seiten einer draw.io-Datei folgen ihr.

Um diese Reihenfolge zu ändern, wähle die Ansicht und dann **Move “…” up** oder **Move “…” down** in einer der beiden Listen, oder zieh sie in der Ansichtsauswahl mit der Maus an ihren Platz. Eine Linie zeigt, wohin sie kommt. In VS Code stehen beide Befehle in **Switch View…** und in der Befehlspalette.

Verschiebst du `people` in diesem Text nach oben:

```diadraw
// Everything there is.
view all {
  include *
}

// Who uses the shop.
view people {
  include person
}
```

ergibt sich dieser:

```diadraw
// Who uses the shop.
view people {
  include person
}

// Everything there is.
view all {
  include *
}
```

Die Kommentare direkt über der Ansicht kommen mit. Eine Leerzeile nach einem Kommentar zur ganzen Datei hält diesen an seinem Platz. Alles andere bleibt, wo es ist, und jede Ansicht zeichnet, was sie vorher gezeichnet hat.

Ein [Szenario, das keine Ansicht zeichnet](../dsl/scenarios.md#ein-szenario-das-keine-ansicht-zeichnet), bekommt eine Ansicht, die nicht im Text steht. Sie steht vor den anderen in der Liste und bleibt dort, das Diagramm öffnet sich also mit ihr, egal welche Ansicht im Text die erste ist. Um ihr einen Platz unter den anderen zu geben, schreib `view login of login { }` für das Szenario `login`.

# UML-Diagramme auf der Zeichenfläche zeichnen

Die Bibliothek uml enthält die Elementarten von UML, von Klassen und Komponenten bis zu Zuständen, Aktivitäten und Verteilungsknoten, insgesamt 55, und die Linienarten von UML. In der Web-App und in der Desktop-App fügst du sie hinzu, füllst ihre Abschnitte und wählst, was jede Linie bedeutet, in Add shape und Properties.

```diadraw example
import "uml"

model {
  order = uml:class "Order"
    attribute "id: UUID"
    attribute "total: Money"
    method "place()"
  line = uml:class "OrderLine"
  payable = uml:interface "Payable"
  remark = uml:comment "Totals are in euro"
  order -[uml:composes]-> line
  order -[uml:provides]-> payable
  remark -[uml:annotates]-> order
}

view main {
  include *
}
```

| Ziel                                             | So geht es                                                              |
| ------------------------------------------------ | ----------------------------------------------------------------------- |
| Ein Element hinzufügen                           | Wähle es in **Add shape** unter **UML**                                 |
| Einen Pin oder Punkt an einen Rand setzen        | Wähle das Element aus und dann den Pin oder Punkt                       |
| Ein Element in ein anderes setzen                | Öffne den Besitzer mit **Diagram ▸ Open inside** und füge es dort hinzu |
| Die Abschnitte einer Klasse füllen               | Schreibe sie in **Compartments** im Bereich Properties                  |
| Wählen, was eine Linie bedeutet                  | Wähle ihr **Kind** im Bereich Properties                                |
| Einen Kommentar oder eine Einschränkung anheften | Zieh eine Linie davon weg und gib ihr die Art `uml:annotates`           |

[Arten der eingebauten Bibliotheken](../dsl/built-in-library-kinds.md#uml) nennt die Arten, und [Was die eingebauten Bibliotheken zeichnen](../dsl/library-drawings.md#uml) sagt, was jede zeichnet.

## Ein UML-Element hinzufügen

**Add shape** führt die Bibliothek unter **UML** in acht Gruppen auf. [Ein Symbol hinzufügen](flowcharts.md#ein-symbol-hinzufügen) beschreibt die Liste selbst.

| Gruppe        | Arten                                                                                                                                                                                                                                                                                 |
| ------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Classifiers   | Klasse, Objekt, Schnittstelle, Datentyp, Aufzählung, Signal, Komponente, Part, n-äre Assoziation, Kollaboration und ihre Verwendung                                                                                                                                                   |
| Use cases     | Anwendungsfall, Akteur                                                                                                                                                                                                                                                                |
| States        | Zustand, Region, flache und tiefe Historie, Ein- und Austrittspunkte, Kreuzung, Terminator                                                                                                                                                                                            |
| Control nodes | Start- und Endknoten, Gabelung, Vereinigung, Entscheidung, Zusammenführung, Ablaufende                                                                                                                                                                                                |
| Packages      | Paket, Modell, Profil, Stereotyp                                                                                                                                                                                                                                                      |
| Annotation    | Kommentar, Einschränkung, Generalisierungsmenge                                                                                                                                                                                                                                       |
| Deployment    | Knoten, Gerät, Ausführungsumgebung, Artefakt, Einsatzspezifikation                                                                                                                                                                                                                    |
| Activities    | Aktivität, Aktion, Verhaltensaufruf, Aktionen für Signalsendung, Ereignisempfang und Zeitereignis, Objekt- und Aktivitätsparameterknoten, Eingabe- und Ausgabepins, Aktivitätsbereich, Unterbrechungsbereich, strukturierter Aktivitätsknoten, Expansionsbereich und Expansionsknoten |

Klicke auf eine Art, um sie hinzuzufügen. Die erste bringt `import "uml"` mit, und Undo nimmt beides in zwei Schritten zurück:

```
import "uml"

model {
  enumeration1 = uml:enumeration "New enumeration"
}
```

| Die Art                                                                                        | Wie das neue Element heißt                                    |
| ---------------------------------------------------------------------------------------------- | ------------------------------------------------------------- |
| Die meisten Arten                                                                              | Nach seiner Art: „New accept event action“                    |
| Eine Art, die keinen Namen zeichnet: ein Start- oder Endknoten, eine Gabelung oder Vereinigung | Gar nicht: `initial1 = uml:initial` zeichnet nur seinen Punkt |

Ein Dokument, das die Bibliothek unter einem eigenen Namen importiert, behält ihn: Mit `import "uml" as u` ist eine neue Klasse `u:class`.

## Pins, Eintrittspunkte und Austrittspunkte

Ein Pin und ein Ein- oder Austrittspunkt sitzen am Rand eines Elements. Wähle deshalb zuerst die Aktion oder den Zustand aus und dann den Pin oder Punkt. Er kommt an das ausgewählte Element:

```
pay = uml:action "Pay" {
  inputpin1 = uml:inputpin "New input pin"
}
```

Ist nichts ausgewählt, wird nichts hinzugefügt, und die App bittet dich, das Element auszuwählen.

## Elemente in anderen

So setzt du ein Element in ein anderes, etwa einen Zustand in eine Region oder eine Aktion in eine Aktivität:

1. Wähle den Besitzer aus.
2. Wähle **Diagram ▸ Open inside**. Die Zeichenfläche zeigt die Ansicht des Besitzers.
3. Füge das Element dort mit **Add shape** hinzu.

[Schritte in einer Schleife](flowcharts.md#schritte-in-einer-schleife-oder-einem-vordefinierten-prozess) sagt mehr über diese Ansicht. Die Ein- und Austrittspunkte eines Zustands sitzen an dem Rand, in dessen Innerem du bist. Die Ansicht dieses Zustands zeichnet sie deshalb nicht.

## Arten und Abschnitte

Alle drei sind Felder im Bereich [Properties](panels.md#der-bereich-properties):

| Was du änderst                      | Wähle aus   | Das Feld                             |
| ----------------------------------- | ----------- | ------------------------------------ |
| Die Art eines Elements              | Das Element | **Kind**, unter **General**          |
| Attribute und Methoden einer Klasse | Die Klasse  | **Compartments**, unter **Advanced** |
| Die Art einer Linie                 | Die Linie   | **Kind**, unter **Advanced**         |

In **Compartments** ist jede Zeile eine Zeile eines Abschnitts und beginnt mit dem Wort des Abschnitts:

| In Compartments      | Was geschrieben wird   |
| -------------------- | ---------------------- |
| `attribute id: UUID` | `attribute "id: UUID"` |
| `method place()`     | `method "place()"`     |
| `provided IOrders`   | `provided "IOrders"`   |

Eine Komponente nimmt `provided` und `required` an, die Namen der Schnittstellen, die sie bereitstellt und benötigt. [Abschnitte](../dsl/compartments-and-ends.md#die-abschnitte-einer-art) nennt die Wörter jeder Art. Ein Name, den auch eine Linie zu einer Schnittstelle nennt, wird nur einmal gezeichnet, als Kugel oder Buchse, und folgt der Schnittstelle, wenn du sie umbenennst.

**Kind** bietet bei einer Linie die 25 Linienarten der Bibliothek an, darunter `uml:inherits`, `uml:includes` und `uml:transition`.

## Linien zu einer Schnittstelle

Eine Linie zwischen einer Schnittstelle und einer Klasse, einer Komponente oder einem anderen Element, das sie bereitstellen kann, wird so geschrieben, dass dieses Element sie bereitstellt:

```
order -[uml:provides]-> payable
```

**Diagram ▸ Add provided interface** und **Add required interface** fügen die Schnittstelle und ihre Linie in einem Schritt hinzu. Den Rest erklärt [Enden und Ports](relationships.md#endpunkte-und-ports).

Um die Schnittstellen einer Komponente als Listen in ihrem Kasten statt als Kugeln und Buchsen zu zeigen, setze [**This view's notation**](themes.md#die-notation-dieser-ansicht) auf `uml:interfacelists`. Eine Schnittstelle, die mehr als ihren Namen sagt, etwa eine mit Operationen oder eine, die ein Port bereitstellt, [bleibt gezeichnet](../dsl/provided-and-required-interfaces.md#eine-schnittstelle-die-gezeichnet-bleibt).

## Einen Kommentar oder eine Einschränkung anheften

Zieh eine Linie vom Kommentar oder von der Einschränkung zu dem, worum es geht. Setze dann **Kind** der Linie auf `uml:annotates`, das sie gestrichelt und ohne Pfeilspitze zeichnet:

```
remark -[uml:annotates]-> order
```

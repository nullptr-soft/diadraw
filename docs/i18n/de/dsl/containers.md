# Container und Verschachtelung

Ein **Container** ist keine Elementart: Er ist jedes Element, in dem andere Elemente deklariert sind. Schreib nach einem Element einen Rumpf in geschweiften Klammern, und die Elemente darin sind seine **Kinder**; das Element ist ihr **Elternelement**.

```
model {
  shop = system "Shop" {
    web = container "Web app"
    api = container "API" {
      orders = component "Orders"
    }
  }
  pay = queue "Payments" {        // a queue can hold elements too
    retry = process "Retry"
  }
  alice = person "Alice" {
    phone = component "Phone"     // error: "alice" (person) can't contain other elements
  }
  shop.api.orders -> pay "publishes"
}
```

## Welche Elemente Container sein können

Ein Element kann ein Container sein, wenn seine Art andere enthalten kann, unabhängig von seiner Form: `shop`, `shop.api` und `pay` oben sind Container.

| Die Art                                                                                                                                                                                                                                                                     | Kann sie Elemente enthalten?                                            |
| --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------- |
| `person`, `decision`, `start`, `end` oder `port`                                                                                                                                                                                                                            | Nein                                                                    |
| Eine Bibliotheksart, deren Manifest `canContain: false` sagt: ein Akteur oder eine Aktion aus UML, eine Aufgabe oder ein Ereignis aus BPMN, die meisten Flussdiagrammsymbole ([die ganze Liste](../libraries/kind-contents.md#in-den-mit-diadraw-gelieferten-bibliotheken)) | Nein                                                                    |
| Eine Art auf der Grundlage einer dieser Arten                                                                                                                                                                                                                               | Nein, sofern ihre Bibliothek es nicht erlaubt. Eine Portart kann es nie |
| Jede andere Art                                                                                                                                                                                                                                                             | Ja                                                                      |

Ein anderes Element als ein Port, das in einem Element deklariert ist, das keine enthalten kann, ist ein Fehler und wird weggelassen. Eine dort geschriebene Linie oder ein Szenario ist kein Element und bleibt. Siehe [Was andere Elemente enthalten kann](what-can-contain-other-elements.md).

### Nicht die C4-Art `container`

Die C4-Art `container` (`web = container "Web app"`) ist etwas anderes: ein abgerundeter Kasten mit der Angabe `[Container]`, der nichts damit zu tun hat, Elemente zu enthalten. Ein `container` ohne Kinder ist ein gewöhnlicher Kasten, und ein `system` mit Kindern ist ein Container.

### Elternelemente und IDs

Du kannst so tief verschachteln wie nötig. Ein Element hat genau ein Elternelement oder auf der obersten Ebene des `model`-Blocks keines. Seine ID ist der Pfad der Namen von oben, durch Punkte getrennt: `shop.api.orders`.

In `shop` bezeichnet `api` `shop.api` und `api.orders` `shop.api.orders`. Wie ein Name aufgelöst wird, steht unter [Verweise](references-and-diagnostics.md#ein-element-bezeichnen).

Ein Kind wird im Rumpf seines Elternelements deklariert. Um ein Element zum Kind eines anderen zu machen, verschiebst du seine Deklaration in dessen Rumpf und änderst die Verweise darauf auf die neue ID, wie es [die Zeichenfläche](#auf-der-zeichenfläche) für dich tut.

### Arten, die ihren Inhalt beschränken

Eine Bibliotheksart kann beschränken, was in ihr stehen darf ([`owns`](../libraries/kind-contents.md#was-eine-art-besitzt)). Eine `bpmn:lane` enthält nur Lanes, und ein darin deklarierter Flussknoten ist ein Fehler, der das richtige `in` zeigt.

## Wie ein Container gezeichnet wird

Wo eine Ansicht seine Kinder zeichnet, wird ein Element als Grenze um sie herum gezeichnet, egal welche Form es ohne Kinder hat. Sein Name und sein Typ oder Klassifikator stehen in der linken oberen Ecke: `Shop [Software System]`.

Einige Formen und Arten behalten um ihre Kinder herum ihre eigene Zeichnung:

- ein `frame`, ein `lifeline` oder ein `looplimit`;
- ein `octagon` oder ein `folder`, den ihm eine Art gibt (`cmmn:stage`);
- eine UML-Art;
- ein Element mit Abschnittszeilen, die es über seinen Kindern zeigt ([Abschnitte](compartments-and-ends.md));
- ein Element mit eigenem Aussehen im Design `drawio`;
- eine `table`, deren Kinder alle `row`s sind: Sie zeichnet sie als Zeilen unter ihrem Namen. Die Kinder einer Zeile sind selbst Zeilen, darunter eingerückt.

Eine Kategoriemenge oder ein exklusiver Bogen enthält Linien, keine Elemente. `er:category` und `er:arc` aus der Bibliothek er können keine anderen Elemente enthalten. Die eigene Art eines Dokuments, die wie eine davon gezeichnet wird und Elemente enthält, wird als deren Container gezeichnet, mit einer Warnung ([Kategoriemengen und exklusive Bögen](category-sets-and-exclusive-arcs.md)).

[Grenzen](boundaries.md) nennt die ganze Regel.

### Aussehen und Größe

Ein Stilblock für einen Container ändert das Aussehen seiner Grenze (`fill`, `stroke`, `strokeWidth`, `dashed`, `rounded`, `fontColor`); siehe [Stile und Designs](styles-and-themes.md#der-rahmen-eines-containers).

Seine Größe ergibt sich aus seinen Kindern: Das Layout legt die Grenze um sie herum. `size` in einer Ansicht ist die kleinste Größe, die er einnimmt. In einer `fixed`-Ansicht angeheftet, hat er genau die angegebene Größe ([Größe ändern](../guide/resize-and-rotate.md)).

## In einer Ansicht

| Die Ansicht                                | Zeichnet                                                                                                                             |
| ------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------ |
| Hat keinen Umfang                          | Jedes Element in der Grenze seines Elternelements                                                                                    |
| Ist eine `view … of shop`                  | Die Kinder von `shop`, jedes als Kasten, aber nicht `shop` selbst. Linien zu dem, was in ihnen steht, werden bis zu ihnen gezeichnet |
| Ist eine `view … of shop` mit `include **` | Diese Kinder, `shop` als Umriss um sie herum und die Elemente außerhalb, die eine Linie von oder zu ihm oder etwas darin haben       |

Siehe [Ansichten und Selektoren](views-and-scenarios.md#ansichten-und-selektoren).

### Ein Kind, das die Ansicht weglässt

Wenn eine Ansicht ein Kind weglässt, wird eine Linie zu ihm bis zum nächsten Vorfahren gezeichnet, den die Ansicht zeichnet: `shop.api.orders -> pay` oben beginnt bei `shop` in einer Ansicht, die `shop` zeichnet, aber nicht seinen Inhalt. So zeigt eine Ansicht weniger Einzelheiten.

### Einen Container ausschließen

| Geschrieben                              | Lässt weg                                                          |
| ---------------------------------------- | ------------------------------------------------------------------ |
| `exclude shop`                           | `shop` und alles darin                                             |
| `exclude shop` in einer `view … of shop` | Nur seinen Umriss                                                  |
| `exclude` und der Name einer Gruppe      | Die Gruppe. Ihre Mitglieder (`in`) stehen nicht in ihr und bleiben |

Siehe [Was `exclude` entfernt](views-and-scenarios.md#was-exclude-entfernt).

### Layout

Die automatischen Layouts ordnen zuerst das Innere jedes Containers an und setzen den Container dann als einen Kasten zwischen seine Nachbarn. In einer `layered`-Ansicht gibt `layout of shop direction right` den Kindern eines Containers eine eigene Flussrichtung. Siehe [Layouts](../guide/layouts.md#container).

### Geschlossene Arten

Die Kinder einer geschlossenen Art sind ihre Definition: Der vordefinierte Prozess der Bibliothek flowchart ist eine solche. Eine Ansicht von allem zeichnet das Element geschlossen, und eine `view … of` dieses Elements zeichnet seine Kinder. Eine Ansicht, die eines davon nennt, zeigt es.

## Elternelement, Kind und Zugehörigkeit

Ein Element steht auf drei Arten in Beziehung zu den Elementen um es herum. Nur die erste ergibt einen Container.

|                                   | Elternelement und Kind                                           | Mitglied einer Gruppe (`in`)                                                                                                     | In einem `group "…" { … }`-Block                      |
| --------------------------------- | ---------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------- |
| Geschrieben als                   | das Kind, deklariert im Rumpf des Elternelements                 | `in` und der Name der Gruppe in der Zeile des Mitglieds                                                                          | die Deklaration, geschrieben im Block                 |
| Wie viele                         | höchstens ein Elternelement                                      | so viele Gruppen wie nötig                                                                                                       | der innerste Block (Blöcke lassen sich verschachteln) |
| Die andere Seite ist              | ein Element, dessen Art andere enthalten kann                    | bei einem Element eines, dessen Art andere enthalten kann; bei einer Linie jedes Element außer einem Port                        | ein Rahmen mit Beschriftung, kein Element             |
| Die ID                            | der Pfad des Elternelements und der Name des Kindes (`shop.web`) | unverändert (`bill` bleibt `bill`)                                                                                               | unverändert                                           |
| Eine Linie                        | ist nie ein Kind                                                 | kann Mitglied sein (`bill -> pack in cancellable`)                                                                               | steht nie darin                                       |
| In einer Ansicht, die es weglässt | seine Linien werden bis zu seinem Elternelement gezeichnet       | seine Linien werden bis zu seinem Elternelement gezeichnet, nicht bis zur Gruppe                                                 | dasselbe                                              |
| Gezeichnet als                    | eine Grenze um die Kinder                                        | je nach Form der Gruppe: eine Lane, ein Rahmen um ihre Mitglieder oder die Zeichen einer Menge oder eines Bogens an ihren Linien | ein Rahmen um das, was darin steht                    |

### Elternelement und Kind bedeuten Besitz

Das Kind ist Teil seines Elternelements:

- seine ID beginnt mit der des Elternelements;
- eine Ansicht des Elternelements zeichnet es;
- wird die Deklaration des Elternelements verschoben, kommt es mit;
- wird das Elternelement gelöscht, wird auch das Kind gelöscht.

Das ist die Hierarchie des Modells: ein System und seine Container, ein Pool und seine Aufgaben.

### Zugehörigkeit verläuft quer zur Hierarchie

Ein Element bleibt dort, wo es deklariert ist, und nennt die Gruppen, zu denen es gehört: `bill = process "Bill" in finance europe` steht in zwei Lanes und ist weiterhin das Kind des Elements, in dem es deklariert ist.

Die Gruppe eines Elements ist eines, dessen Art andere enthalten kann, die einer Linie jedes Element außer einem Port.

Eine Gruppe ist ein gewöhnliches Element, hat also Linien und, wenn ihre Art es erlaubt, Kinder. Sie kann aber weder ihr eigenes Mitglied sein noch es enthalten oder in ihm enthalten sein.

Wird die Gruppe entfernt, verschwindet sie aus dem `in` ihrer Mitglieder; wird sie umbenannt, wird es angepasst. Siehe [Zugehörigkeit zu Gruppen](belonging-to-groups.md).

### Ein `group "…" { … }`-Block

Der Block fasst die darin geschriebenen Deklarationen unter einer Beschriftung zusammen, als Rahmen um sie herum. Er ist kein Element: Er hat keine ID, keine Linie kann an ihm enden, und zwei Blöcke mit derselben Beschriftung sind zwei Rahmen. Die Elemente darin behalten das Elternelement, das sie ohne ihn hätten.

Auf der Zeichenfläche schreibt **Group selection** einen solchen Block, und **Ungroup** entfernt ihn. Wenn du eine Form auf den Rahmen oder von ihm weg ziehst, wandert ihre Deklaration in den Block oder aus ihm heraus: siehe [Formen gruppieren](../guide/grouping.md).

### Ein Port

Ein Port ist ein Kind des Elements, an dem er sitzt, aber er ist nicht darin enthalten. Er sitzt am Rand seines Besitzers, und der bleibt ein Kasten und wird kein Container.

Also kann jedes Element außer einem Port Ports haben, auch eines, das keine anderen enthalten kann: eine Person oder eine UML-Aktion mit ihren Pins (`uml:inputpin`, `uml:outputpin`), die Ports sind, ebenso wie `uml:entrypoint` und `uml:exitpoint`. Siehe [Ports](ports-and-groups.md).

## Auf der Zeichenfläche

Beide Apps schreiben denselben Text.

### Ein Element in ein anderes verschieben

| Ziel                                      | So geht es                                                                                    | Während du ziehst                                               |
| ----------------------------------------- | --------------------------------------------------------------------------------------------- | --------------------------------------------------------------- |
| Einen Kasten in einen anderen verschieben | Zieh ihn über den Kasten, in den es soll, und lass los                                        | Jener Kasten bekommt einen Umriss, und deiner zeigt `into Shop` |
| Einen Kasten herausholen                  | Zieh ihn aus dem Container, in dem er gezeichnet ist, auf eine leere Stelle der Zeichenfläche | Deiner zeigt `out of Shop`                                      |

Die Deklaration des Kastens wandert in den neuen Rumpf, und jeder Verweis folgt seiner neuen ID. [Einen Kasten in einen Container verschieben](../guide/moving.md#einen-kasten-in-einen-container-verschieben) sagt, wo er landet, was mit seinen Zeilen `pin`, `align` und `order` geschieht und was nichts aufnimmt.

Die Zeichenfläche lehnt es ab, einem Container eine Art zu geben, die keine anderen enthalten kann.

### Ein Kind hinzufügen

Wähle das Element aus und dann **Diagram ▸ Open inside**. Das zeigt die `view … of` des Elements und schreibt sie beim ersten Mal. Was **Add shape** dort erzeugt, entsteht also im Element.

Der Befehl ist ausgegraut, wenn das Element keine anderen enthalten kann, es sei denn, es gibt schon eine Ansicht davon.

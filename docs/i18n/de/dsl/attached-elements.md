# Angehängte Elemente und Linien auf Linien

`on` hängt ein Element an ein anderes Element oder an eine Linie an: ein angeheftetes Ereignis an seine Aufgabe, eine Assoziationsklasse oder eine Notiz an eine Linie. Auch eine Linie kann auf einer Linie enden.

## `on`

```
import "bpmn"

model {
  review = bpmn:task "Review"
  late = bpmn:boundary "Late" on review trigger timer
}
```

`on` bezeichnet ein Element wie das Ende einer Linie: vom innersten Umfang nach außen, davor oder danach deklariert. Der Name steht in derselben Zeile wie `on`.

Es sagt, wozu das Element gehört, nicht, wo es gezeichnet wird: Den Platz bestimmt weiterhin eine Ansicht. Wird das genannte Element entfernt, wird auch entfernt, was an ihm hängt; wird es umbenannt, wird das `on` angepasst.

`on` kann nicht bezeichnen:

- das Element selbst;
- was das Element enthält;
- ein Element, das seinerseits an ihm hängt.

`on` und Abschnittszeilen gehören zu Elementen, `source` und `target` zu Linien. Am jeweils anderen geschrieben, sind sie ein Fehler.

## Linien auf Linien

Eine Linie mit einem Namen kann überall genannt werden, wo ein Element genannt werden kann: im `on` eines Elements und als Ende einer anderen Linie. Eine UML-Assoziationsklasse und eine Notiz zu einer Linie sind `on` dieser Linie, und eine Abhängigkeit kann an ihr enden:

```
import "uml"

model {
  student = uml:class "Student"
  course = uml:class "Course"
  enrol = student -[uml:associates]-> course "enrols in"
  enrolment = uml:class "Enrolment" on enrol
    attribute "grade: Grade"
  rule = uml:comment "Closes at week 3" on enrol
  audit = uml:class "Audit"
  audit -[uml:depends]-> enrol
}
```

### Die Linie benennen

Nur eine mit Namen deklarierte Linie (`enrol = …`) kann genannt werden, und nur mit diesem Namen: Eine im Block eines Elements deklarierte Linie heißt trotzdem `enrol`, ohne den Pfad des Blocks. Die Linie darf vor oder nach der Stelle deklariert sein, an der sie genannt wird, in derselben Datei.

Eine Linie ohne Namen hat keinen, den man schreiben könnte, also gib ihr zuerst einen. Die Zeichenfläche tut das, wenn du [eine Linie auf ihr ablegst](../guide/relationships.md#eine-linie-an-einer-linie-enden-lassen).

Der Name eines Elements gewinnt gegen den gleichen Namen einer Linie. Eine Linie kann nicht so heißen wie ein Element auf der obersten Ebene des Modells: Das ist ein Fehler.

Eine Linie kann nicht auf sich selbst enden, auch nicht auf einer Linie, die ihrerseits auf ihr endet.

### Wie das gezeichnet wird

| Geschrieben                           | Gezeichnet                                                             |
| ------------------------------------- | ---------------------------------------------------------------------- |
| Ein Element `on` einer Linie          | Eine gestrichelte Verbindung vom Rand des Elements zur Mitte der Linie |
| Eine Linie, die auf einer Linie endet | Eine eigene Linie zur Mitte der anderen Linie, mit ihrer Pfeilspitze   |

Mit der gestrichelten Verbindung zeichnet UML eine Assoziationsklasse und die Verankerung einer Notiz, also schreibst du eine Notiz zu einer Linie als `on` dieser Linie. Eine Ansicht zeichnet die Verbindung oder die Linie auf einer Linie, wenn sie sowohl die Linie als auch das andere Ende zeigt.

### Entfernen und umbenennen

- Wird eine Linie entfernt, werden auch die Linien entfernt, die auf ihr enden, so wie mit einem Element die Linien entfernt werden, die es berühren.
- Ein Element an der Linie bleibt, an nichts angehängt.
- Wird die Linie umbenannt, werden die Stellen angepasst, an denen sie genannt wird, und eine Linie, die irgendwo genannt wird, behält einen Namen.

Ein Element `on` einem Element (ein angeheftetes Ereignis) gehört zu ihm und verschwindet mit ihm. Eine Klasse oder Notiz an einer Linie hat eigene Member und eigenen Text, die mit einer entfernten Linie nicht verloren gehen sollen.

## Was die Importe und Exporte schreiben

| Format  | Was gelesen und geschrieben wird                                                                                                     |
| ------- | ------------------------------------------------------------------------------------------------------------------------------------ |
| BPMN    | Der Import schreibt `attachedToRef` eines angehefteten Ereignisses als `on`, und der Export schreibt `on` als `attachedToRef` zurück |
| CMMN    | Der Import schreibt ein Eintritts- oder Austrittskriterium als `on` seines Planelements                                              |
| draw.io | Der Import liest die erste gestrichelte Kante ohne Pfeil und Beschriftung, die von einer Form zu einer Kante führt, als `on`         |
| draw.io | Jede andere Kante, deren Ende eine Kante ist, liest er als Linie auf dieser Linie. Der Export schreibt beide als Kanten zurück       |

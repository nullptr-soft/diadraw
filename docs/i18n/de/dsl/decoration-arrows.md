# Pfeile zu und von Dekorationen

Ein Pfeil ist eine Linie von einer Notiz, einem Text, einem Rahmen oder einer Legende zu einem Element oder zu einer anderen davon: eine Notiz, die auf das Element zeigt, das sie erklärt, eine Erläuterung, die auf einen Rahmen zeigt, zwei verbundene Notizen. Wie die Dekorationen, die er verbindet, gehört er zur Ansicht, und das Modell und seine Exporte wissen nichts von ihm.

```
view checkout of shop {
  include *
  note memo "Eventually consistent" below db
  text title "Checkout"
  memo -> api                                        // a note to an element
  memo -> web                                        // and to another: one arrow each
  title -> memo { dashed false startArrow classic }  // two decorations, a head at each end
  plain = title -> db { endArrow none }              // a plain line, with a name
}
```

## Einen Pfeil schreiben

Einen Pfeil schreibst du in der Ansicht so wie eine Beziehung im Modell, ohne Schlüsselwort: `memo -> api`, oder mit Namen `plain = title -> db`. Eine Anweisung der Ansicht, die mit einem Namen und `->` beginnt, ist ein Pfeil. Er kann in eingerückten Zeilen unter der ersten weitergehen, wie jede Anweisung.

### Seine Enden

- Jedes Ende ist der Name einer Dekoration der Ansicht oder ein Element, das die Ansicht zeichnet.
- Mindestens ein Ende ist eine Dekoration: Zwischen zwei Elementen schreibst du die Beziehung im Modell.
- Eine Dekoration braucht einen Namen, um ein Ende zu sein. Der Name darf unter dem Pfeil stehen, denn die Anweisungen der Ansicht können in beliebiger Reihenfolge kommen.
- Der Name einer Dekoration geht der gleichlautenden ID eines Elements vor; die Warnung dazu steht dort, wo die Dekoration geschrieben ist.
- Ein Element an einem Ende kann von der obersten Ebene aus angegeben werden, als `.db`, wie bei einer Beziehung.
- Mit dem Punkt erreicht ein Pfeil ein Element, das so heißt wie eine Dekoration: `t -> .memo`.

Der Pfeil kann einen Namen haben (`plain = title -> db`), wie jede Dekoration, ist aber selbst nie ein Ende. Der Name eines Pfeils verdeckt nie ein Element mit derselben ID.

### Seine Spitzen

Ein Pfeil wird nur mit `->` geschrieben, was an seinem Ende eine Spitze zeichnet. `startArrow` und `endArrow` in seinem Aussehen stellen die Spitzen ein. Die anderen Pfeile der Sprache sind hier Fehler:

| Geschrieben            | Der Fehler zeigt                                                      |
| ---------------------- | --------------------------------------------------------------------- |
| `<->`                  | `{ startArrow classic }`                                              |
| `->>` oder `-[kind]->` | das Aussehen, das die Spitzen einstellt, denn ein Pfeil hat keine Art |

## Wie er gezeichnet wird

Ein Pfeil wird nach dem Layout und nach den anderen Dekorationen gezeichnet und verschiebt daher nie ein Element. Er ist eine gerade Linie zwischen den Umrissen seiner Enden, entlang der Linie zwischen ihren Mitten. Er wird über den Elementen gezeichnet, in der Rahmenfarbe des Designs und gestrichelt wie die Linie einer Notiz.

Sein Aussehen nimmt `stroke`, `strokeWidth`, `dashed` (`dashed false` für eine durchgezogene Linie), `dashPattern`, `opacity`, `startArrow` und `endArrow` an (dieselben Spitzen wie bei einer Linie, `none` für keine). Jeder andere Schlüssel führt zu einer Warnung und wird weggelassen.

Das SVG gibt einem Pfeil die Klasse `dd-decoration dd-arrow` und seinen Index `data-decoration`. Der draw.io-Export lässt Pfeile vorerst weg.

## Warnungen und Fehler

| Geschrieben                                                                            | Was geschieht                                                                       |
| -------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------- |
| Ein Ende, das eine Beziehung oder einen anderen Pfeil nennt                            | Ein Fehler                                                                          |
| Derselbe Pfeil zweimal                                                                 | Eine Warnung                                                                        |
| Ein Pfeil, der schon in der anderen Richtung geschrieben ist (`b -> a` nach `a -> b`)  | Eine Warnung: Für eine Spitze an jedem Ende gib dem ersten `{ startArrow classic }` |
| Ein Pfeil zwischen einer Notiz und dem Element, neben dem sie steht                    | Eine Warnung: Dort zeichnet die Notiz schon ihre gestrichelte Linie                 |
| Ein Pfeil zwischen einem Rahmen und einem Element, um das dieser Rahmen gezeichnet ist | Eine Warnung: Für den Pfeil ist dort kein Platz                                     |
| Ein Ende an einem Element, das die Ansicht nicht zeichnet                              | Eine Warnung, und der Pfeil wird nicht gezeichnet                                   |

## Auf der Zeichenfläche

- Ein Klick in der Nähe der Linie eines Pfeils wählt ihn aus, und Entf entfernt ihn.
- Ein ausgewählter Pfeil hat an jedem Ende einen Griff: Zieh ihn auf ein Element oder eine andere Dekoration, um dieses Ende dorthin zu versetzen.
- Eine ausgewählte Notiz, ein Text, ein Rahmen oder eine Legende hat rechts einen Griff: Zieh ihn auf ein Element oder eine andere Dekoration, um einen Pfeil dorthin zu zeichnen.
- Zieh den Griff eines Elements auf eine Dekoration, um einen Pfeil vom Element aus zu zeichnen.

### Wenn ein Ende einen Namen bekommt, umbenannt oder entfernt wird

- Eine Dekoration ohne Namen bekommt einen (`note1`, `text1`), wenn sie zu einem Ende wird.
- Mit einer Dekoration werden auch die Pfeile entfernt, die an ihr enden.
- Wenn du eine Dekoration in Properties umbenennst, werden die Enden ihrer Pfeile mit umbenannt. Eine Dekoration behält einen Namen, solange ein Pfeil an ihr endet.
- Mit einem Element werden auch die Pfeile entfernt, die an ihm enden oder an einer Dekoration, die daran angehängt ist oder es umrahmt.

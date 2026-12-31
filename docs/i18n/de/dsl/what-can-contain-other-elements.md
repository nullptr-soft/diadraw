# Was andere Elemente enthalten kann

Der Rumpf eines Elements deklariert, was das Element enthält, aber nicht jedes Element kann andere enthalten: Eine Person, eine Entscheidung oder eine Aufgabe ist ein einzelnes Ding. Das sagt seine Art. Ein Element im Rumpf eines Elements zu deklarieren, das keine enthalten kann, ist ein Fehler, der dieses Element weglässt und auch das, was in dessen eigenen Klammern steht:

```
model {
  alice = person "Alice" {
    phone = component "Phone"   // error: "alice" (person) can't contain other elements
  }
}
```

## Die Arten, die es nicht können

| Art                                                          | Kann es andere Elemente enthalten?                                                               |
| ------------------------------------------------------------ | ------------------------------------------------------------------------------------------------ |
| `person`, `decision`, `start`, `end`                         | Nein                                                                                             |
| Eine Bibliotheksart, deren Manifest `canContain: false` sagt | Nein                                                                                             |
| Eine Art auf der Grundlage einer dieser Arten                | Nein, sofern ihr eigenes Manifest es nicht erlaubt. `kind buyer = person { }` kann es auch nicht |

[Was die Elemente einer Art enthalten können](../libraries/kind-contents.md#in-den-mit-diadraw-gelieferten-bibliotheken) führt die aus den Bibliotheken auf, die mit DiaDraw kommen.

## Was die Regel umfasst

- Ein Port ist nicht enthalten: Er sitzt am Rand seines Besitzers. Jedes Element außer einem Port kann also [Ports](ports-and-groups.md) haben, auch eine Person.
- Was für den Rumpf gilt, gilt auch für [`in`](belonging-to-groups.md): Ein Element kann nicht `in` einem sein, das keine anderen enthalten kann.
- Eine Linie oder ein Szenario im Rumpf ist kein Element und kann also dort bleiben.
- Die Importe schreiben eine Form, die in einem solchen Element gezeichnet ist, neben das Element, in denselben Container und an dieselbe Stelle der Seite, und nennen diese Formen in einer Meldung zum Import.

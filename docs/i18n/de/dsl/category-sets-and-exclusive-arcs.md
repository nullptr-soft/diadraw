# Kategoriemengen und exklusive Bögen

Zwei Formen werden aus den Linien gezeichnet, die [`in`](belonging-to-groups.md) ihnen sind, statt um Elemente herum: eine Kategoriemenge und ein exklusiver Bogen. `er:category` und `er:arc` aus der Bibliothek er werden so gezeichnet, und auch die eigenen Arten eines Dokuments können es:

```
kind specialization = group { shape category }
kind exclusive = group { shape arc }

model {
  customer = system "Customer"
  individual = system "Person"
  company = system "Company"
  byKind = specialization "kind"
  individual -> customer "P" in byKind
  company -> customer "C" in byKind

  account = system "Account"
  owner = exclusive "owner"
  account -> individual "held by" in owner
  account -> company "held by" in owner
}
```

## Eine Kategoriemenge

Eine **Kategoriemenge** (`category`) ist ein Kreis zwischen dem gemeinsamen Element ihrer Linien und deren anderen Enden:

| Die Linien haben gemeinsam                                                                                    | Was gezeichnet wird                                                      |
| ------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------ |
| Ihr Ziel, eine Spezialisierung: `individual -> customer`                                                      | Der Supertyp über dem Kreis, die Subtypen darunter                       |
| Ihre Quelle, eine Vereinigung (die Kategorie in EER): `vehicleOwner -> individual`, `vehicleOwner -> company` | Die Supertypen über dem Kreis, der eine Subtyp darunter und `∪` im Kreis |

Jede Linie verläuft zwischen dem Kreis und ihrem anderen Ende, und eine Linie, der Stamm, verbindet den Kreis mit dem gemeinsamen Element. Das gemeinsame Element ist das, an dem die meisten Linien der Menge enden, wobei ein Ziel vor einer Quelle kommt.

| Wann                                                    | Was gezeichnet wird                                                      |
| ------------------------------------------------------- | ------------------------------------------------------------------------ |
| Eine Linie der Menge endet nicht am gemeinsamen Element | Diese Linie für sich, mit einer Warnung                                  |
| Die Menge hat keine Linien                              | Die Menge allein, mit einer Warnung                                      |
| Die Ansicht lässt das gemeinsame Element weg            | Kein Stamm, und die Linien der Menge verlaufen, wie sie geschrieben sind |

### Disjunkt, überlappend und vollständig

Der Kreis zeigt `d` für eine disjunkte und `o` für eine überlappende Menge, und der Stamm ist doppelt, wenn die Menge vollständig ist. Das sind die Fakten `overlap` und `complete`, die die Art der Menge deklariert, wie es `er:category` aus der Bibliothek er tut:

```
byKind = er:category "kind" complete true overlap overlapping   // draws o and a double stem
```

- Ein nicht geschriebener Fakt nimmt den Standardwert der Art an, bei `er:category` disjunkt und partiell.
- Eine Art, die keinen von beiden deklariert, zeichnet `d` und einen einfachen Stamm, egal was die Menge angibt, mit einer Warnung, dass sie keinen solchen Fakt hat.
- Die Art eines Dokuments auf der Grundlage von `group` mit `shape category` ist eine solche. Für die Zeichen baust du sie auf `er:category` auf.
- Der Name der Menge, ihr Diskriminator, steht neben dem Kreis. Die Beschriftung einer Linie ist der Wert des Diskriminators für ihren Subtyp.

## Ein exklusiver Bogen

Ein **exklusiver Bogen** (`arc`) wird quer über seine Linien gezeichnet, nahe dem Element, an dem sie alle enden, mit einem Punkt auf jeder: Für jede Instanz gilt eine der Linien. Er braucht im Layout keinen Platz, und sein Name wird nicht gezeichnet.

Ein Bogen, dessen Linien kein gemeinsames Element haben oder der nur eine Linie hat, wird nicht gezeichnet, mit einer Warnung.

## Beide enthalten Linien

| Geschrieben                                                                            | Was geschieht                                                               |
| -------------------------------------------------------------------------------------- | --------------------------------------------------------------------------- |
| Eine Linie, die an einem Bogen endet                                                   | Eine Warnung                                                                |
| Eine Linie `in` der Menge, an der sie endet                                            | Eine Warnung                                                                |
| Ein Element in einer `er:category` oder einem `er:arc` oder `in` ihnen                 | Ein Fehler: Sie können keine anderen Elemente enthalten                     |
| Dasselbe bei einer eigenen Art auf einer anderen Grundlage, die eine dieser Formen hat | Eine Warnung. Enthält sie Elemente, wird sie als deren Container gezeichnet |

## Zeilen, Ports und Konnektoren

- Eine Linie einer Menge kann an einer Zeile oder einem Port enden. Der Stamm endet dann an der Seite der Tabelle, an der diese Zeile liegt, oder am Port.
- Eine mit `connector` gezeichnete Linie einer Menge erreicht den Kreis mit ihrem Konnektor am gemeinsamen Ende der Linien.

## In einer festen Ansicht

In einer `fixed`-Ansicht verläuft eine Linie einer Menge zum Kreis oder von ihm weg. Deshalb ist `to NX, NY` in einem `route` für eine solche Linie relativ zum Kasten des Kreises. In einer Vereinigung, deren Linien am Kreis beginnen, ist es `from EX, EY` der Route.

Der Stamm wird gerade gezeichnet.

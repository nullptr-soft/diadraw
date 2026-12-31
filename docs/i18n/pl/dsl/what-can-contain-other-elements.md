# Co może zawierać inne elementy

Treść elementu deklaruje, co on zawiera, ale nie każdy element może zawierać inne: osoba, decyzja czy zadanie to jedna rzecz. Mówi o tym jego rodzaj. Zadeklarowanie elementu w treści takiego, który nie może ich zawierać, to błąd, który pomija ten element i zawartość jego własnych nawiasów:

```
model {
  alice = person "Alice" {
    phone = component "Phone"   // error: "alice" (person) can't contain other elements
  }
}
```

## Rodzaje, które nie mogą

| Rodzaj                                                        | Czy może zawierać inne elementy?                                                         |
| ------------------------------------------------------------- | ---------------------------------------------------------------------------------------- |
| `person`, `decision`, `start`, `end`                          | Nie                                                                                      |
| Rodzaj z biblioteki, której manifest mówi `canContain: false` | Nie                                                                                      |
| Rodzaj zbudowany na jednym z nich                             | Nie, chyba że jego własny manifest mówi, że może. `kind buyer = person { }` też nie może |

[Co mogą zawierać elementy rodzaju](../libraries/kind-contents.md#w-bibliotekach-dostarczanych-z-diadraw) wymienia te z bibliotek dołączonych do DiaDraw.

## Co obejmuje zasada

- Port nie jest zawarty w elemencie: leży na krawędzi właściciela. Dlatego [porty](ports-and-groups.md) może mieć każdy element oprócz portu, także osoba.
- Co dotyczy treści, dotyczy też [`in`](belonging-to-groups.md): element nie może być `in` w takim, który nie może zawierać innych.
- Linia lub scenariusz zapisane w treści nie są elementem, więc mogą tam zostać.
- Importy zapisują kształt narysowany wewnątrz takiego elementu obok niego, w tym samym kontenerze i w tym samym miejscu strony, i wymieniają te kształty w komunikacie z importu.

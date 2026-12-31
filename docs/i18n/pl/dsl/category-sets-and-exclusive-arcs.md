# Zbiory kategorii i łuki wykluczające

Dwa kształty są rysowane z linii, które należą do nich przez [`in`](belonging-to-groups.md), a nie wokół elementów: zbiór kategorii i łuk wykluczający. Tak rysowane są `er:category` i `er:arc` z biblioteki er, a mogą być też własne rodzaje dokumentu:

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

## Zbiór kategorii

**Zbiór kategorii** (`category`) to okrąg między elementem wspólnym dla jego linii a ich drugimi końcami:

| Wspólny element linii                                                                             | Co jest rysowane                                          |
| ------------------------------------------------------------------------------------------------- | --------------------------------------------------------- |
| Ich cel, czyli specjalizacja: `individual -> customer`                                            | Nadtyp nad okręgiem, a podtypy pod nim                    |
| Ich źródło, czyli unia (kategoria w EER): `vehicleOwner -> individual`, `vehicleOwner -> company` | Nadtypy nad okręgiem, jeden podtyp pod nim i `∪` w okręgu |

Każda linia biegnie między okręgiem a swoim drugim końcem, a jedna linia, trzon, łączy okrąg ze wspólnym elementem. Wspólny element to ten, na którym kończy się najwięcej linii zbioru, przy czym cel ma pierwszeństwo przed źródłem.

| Kiedy                                                | Co jest rysowane                                        |
| ---------------------------------------------------- | ------------------------------------------------------- |
| Linia w zbiorze nie kończy się na wspólnym elemencie | Ta linia osobno, z ostrzeżeniem                         |
| Zbiór nie ma linii                                   | Sam zbiór, z ostrzeżeniem                               |
| Widok pomija wspólny element                         | Brak trzonu, a linie zbioru biegną tak, jak je zapisano |

### Rozłączny, nakładający się i kompletny

Okrąg pokazuje `d` dla zbioru rozłącznego i `o` dla nakładającego się, a trzon jest podwójny, gdy zbiór jest kompletny. To fakty `overlap` i `complete`, które deklaruje rodzaj zbioru, tak jak `er:category` z biblioteki er:

```
byKind = er:category "kind" complete true overlap overlapping   // draws o and a double stem
```

- Fakt, którego nie zapisano, przyjmuje wartość domyślną rodzaju; dla `er:category` to zbiór rozłączny i częściowy.
- Rodzaj, który nie deklaruje żadnego z nich, rysuje `d` i pojedynczy trzon niezależnie od tego, co podaje zbiór, z ostrzeżeniem, że nie ma takiego faktu.
- Takim rodzajem jest rodzaj dokumentu zbudowany na `group` z `shape category`. Aby mieć te znaki, zbuduj go na `er:category`.
- Nazwa zbioru, czyli jego dyskryminator, jest zapisana obok okręgu. Etykieta linii to wartość dyskryminatora dla jej podtypu.

## Łuk wykluczający

**Łuk wykluczający** (`arc`) jest rysowany w poprzek swoich linii, blisko elementu, na którym wszystkie się kończą, z kropką na każdej: dla każdego wystąpienia obowiązuje jedna z tych linii. Nie zajmuje miejsca w układzie, a jego nazwa nie jest rysowana.

Łuk, którego linie nie mają wspólnego elementu albo który ma tylko jedną linię, nie jest rysowany, z ostrzeżeniem.

## Oba zawierają linie

| Zapis                                                                            | Co się dzieje                                                           |
| -------------------------------------------------------------------------------- | ----------------------------------------------------------------------- |
| Linia, która kończy się na łuku                                                  | Ostrzeżenie                                                             |
| Linia `in` zbiorze, na którym się kończy                                         | Ostrzeżenie                                                             |
| Element w środku `er:category` lub `er:arc` albo `in` nich                       | Błąd: nie mogą zawierać innych elementów                                |
| To samo dla własnego rodzaju na innej podstawie, który ma jeden z tych kształtów | Ostrzeżenie. Taki z elementami w środku jest rysowany jako ich kontener |

## Wiersze, porty i łączniki

- Linia w zbiorze może kończyć się na wierszu lub na porcie. Trzon kończy się wtedy przy tej stronie tabeli, przy której jest wiersz, albo na porcie.
- Linia w zbiorze rysowana przez `connector` dochodzi do okręgu swoim łącznikiem na końcu wspólnym dla linii zbioru.

## W widoku o stałym układzie

W widoku `fixed` linia w zbiorze biegnie do okręgu lub od niego. Dlatego `to NX, NY` w `route` takiej linii odnosi się do prostokąta okręgu. W unii, której linie zaczynają się przy okręgu, jest to `from EX, EY` trasy.

Trzon jest rysowany prosto.

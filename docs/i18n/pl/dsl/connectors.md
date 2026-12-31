# Łączniki

Długą linię albo linię do kroku, który rysuje inny widok, można zamiast tego narysować jako łączniki: małe podpisane symbole, które mówią „idź dalej od tego z tą samą etykietą”. W modelu linia pozostaje jedną linią; tylko ten widok rysuje ją w dwóch częściach.

```
view main {
  exclude archive
  connector "A" err -> read         // a pair of circles labelled A
  connector "P2" post -> archive    // archive is left out: an off-page connector at post
}
```

## Pisanie łącznika

`connector "label" line` podaje swoją linię tak jak `route`: przez jej końce, gdy nie łączy ich żadna inna linia (`connector "A" a -> b`), albo przez nazwę relacji (`connector "A" retry`). Etykieta jest wymagana; to ona łączy dwa łączniki pary.

Jedna etykieta oznacza jedno miejsce, od którego idzie się dalej: linie ze wspólną etykietą muszą kończyć się na tym samym elemencie narysowanym w widoku.

`connector` to kontekstowe słowo kluczowe: na liście, jak w `include api connector db`, jest nazwą elementu, bo lista kończy się razem ze swoim wierszem.

To nie jest łącznik z UML między częściami lub portami, czyli linia rodzaju `uml:connects`.

## Co rysuje widok

| Widok pokazuje               | Rysuje                                                                         |
| ---------------------------- | ------------------------------------------------------------------------------ |
| Oba końce linii              | Parę: krótką linię od źródła do okręgu i od drugiego okręgu do celu            |
| Jeden koniec, a drugi pomija | Łącznik do innej strony przy końcu, który pokazuje: pięciokąt skierowany w dół |

Łącznik do innej strony ma etykietę linii na swojej krótkiej linii, która dochodzi do pięciokąta tak, jak część pary dochodzi do swojego okręgu.

Linia między ukrytymi potomkami jest rysowana między ich widocznymi przodkami, jak każda linia, i tak samo jej łączniki.

Rozmiar łącznika jest dobierany do etykiety w rozmiarze tekstu z motywu. Większy `fontSize` z wyglądu linii jest rysowany w łączniku tylko tak duży, jak się w nim mieści.

### Co pokazuje każda część pary

- Etykieta i klasyfikatory linii trafiają na pierwszą część.
- Każda część rysuje koniec, którego dotyka, z jego rolą, licznością, kwalifikatorami i znakami, a nic z drugiego końca.
- Znak to romb, grot lub krzyżyk, bez względu na to, czy pochodzi z końca, ze stylu, czy z rodzaju linii.

Przy swoim łączniku część powtarza grot, który linia ma na drugim końcu (klasyczny, otwarty lub wypełniony blokowy), więc i tam widać, w którą stronę biegnie linia:

| Linia     | Część            | Przy swoim okręgu                |
| --------- | ---------------- | -------------------------------- |
| `a -> b`  | od strony źródła | dochodzi do niego z grotem linii |
| `a <-> b` | od strony celu   | wychodzi z niego z grotem        |

Przy łączniku nie jest rysowany żaden inny znak: ani romb, ani kurza stopka, ani pusty trójkąt z UML.

Liczy się kształt znaku. Dlatego rodzaj, którego kierunek pokazuje inny znak, na razie nie pokazuje przy łączniku kierunku: `bpmn:messageflow` z BPMN z pustym grotem albo grot w postaci połowy strzałki `async`.

## Gdzie są umieszczane łączniki

Każdy układ automatyczny rozmieszcza łączniki tak jak węzły, każdy w kontenerze i torach swojego końca.

Układ stały zostawia kontenery i tory takie, jak są narysowane, i umieszcza każdy łącznik tuż przy boku jego końca:

- od źródła w kierunku widoku, a do celu przeciwnie do niego;
- od boku portu, gdy linia jest przy porcie.

Dlatego łącznik może tam wypaść poza torem swojego końca.

## Łączniki są częścią linii

- Kliknięcie łącznika zaznacza linię.
- SVG nadaje łącznikom `data-id` linii i klasę `dd-edge dd-connector`.
- Eksport do draw.io zapisuje je jako odnośniki draw.io na tej samej i do innej strony, każdy z własną krótką linią.
- Usunięcie linii usuwa jej łączniki.
- Zmiana nazwy lub przełączenie linii przepisuje linię podaną w łączniku, tak jak w trasie.

## Ostrzeżenia

| Zapis                                                            | Ostrzeżenie                                      |
| ---------------------------------------------------------------- | ------------------------------------------------ |
| Drugi `connector` dla tej samej linii                            | Wygrywa ostatni                                  |
| `route` dla linii, którą widok rysuje jako łączniki              | Linia nie ma własnej trasy, którą można by zgiąć |
| Pusta etykieta                                                   | Prosi o etykietę                                 |
| Jedna etykieta dla linii, które kończą się na różnych elementach | Prosi o inną etykietę                            |
| Łącznik, którego widok nie może narysować                        | Mówi, że łącznik niczego nie rysuje              |

Widok nie może narysować łącznika, gdy:

- żaden koniec linii nie jest w widoku;
- widok nie rysuje między jej końcami osobnej linii: oba są wewnątrz jednego elementu, jeden jest wewnątrz drugiego albo te same dwa elementy łączy już inna linia;
- widok jest widokiem scenariusza, który rysuje kroki.

## Linie, które kończą się na linii

Linia, która kończy się na linii, nie ma tam własnego końca dla łącznika: widok rysuje ją w całości, z ostrzeżeniem.

Linia lub łącze (`on`) do linii rysowanej jako łączniki prowadzi do środka jej krótkiej linii przy źródle albo przy celu, gdy narysowany jest tylko cel. Eksport do draw.io też kończy ją na tej krótkiej linii.

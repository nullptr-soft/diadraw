# Biblioteka cmmn

`import "cmmn"` daje rodzaje modeli spraw CMMN 1.1. To, co CMMN rysuje jako dekorator, jest faktem, który podaje element planu: `required true`, `manual true`. Wersja 1.0.0 ma 16 rodzajów, 3 rodzaje relacji i jeden fragment.

```diadraw example
import "cmmn"

model {
  claim = cmmn:caseplan "Claim" {
    review = cmmn:humantask "Review claim"
    call = cmmn:humantask "Call the customer" discretionary true blocking false
    pay = cmmn:processtask "Pay claim" required true manual true
    closed = cmmn:milestone "Claim closed"
    form = cmmn:casefileitem "Claim form"
  }
  claim.review -[cmmn:planning]-> claim.call
}

view case {
  include *
  layout direction right
}
```

## Wszystkie rodzaje

[Wszystkie rodzaje biblioteki cmmn](../../assets/builtin/cmmn/diadraw-library.json)

### Wszystkie rodzaje linii

[Wszystkie rodzaje linii biblioteki cmmn](../../assets/builtin/cmmn/diadraw-library.json#relationships)

## Rodzaje

| Rodzaj                            | Jak jest rysowany                            |
| --------------------------------- | -------------------------------------------- |
| `caseplan`                        | Prostokąt z nazwą sprawy na zakładce nad nim |
| `stage`                           | Prostokąt ze ściętymi narożnikami            |
| `planfragment`                    | Kreskowany zaokrąglony prostokąt             |
| `task`                            | Zaokrąglony prostokąt                        |
| `milestone`                       | Prostokąt z zaokrąglonymi końcami            |
| `eventlistener`                   | Podwójny okrąg                               |
| `casefileitem`                    | Kartka z zagiętym narożnikiem                |
| `entrycriterion`, `exitcriterion` | Pusty romb i wypełniony romb                 |
| `annotation`                      | Jego tekst obok otwartego nawiasu            |

Sześć dalszych rodzajów jest zbudowanych na `task` lub na `eventlistener`, każdy z własnym znakiem:

| Rodzaj               | Jak jest rysowany                                      |
| -------------------- | ------------------------------------------------------ |
| `humantask`          | Zadanie z postacią albo z dłonią przy `blocking false` |
| `processtask`        | Zadanie z szewronem                                    |
| `casetask`           | Zadanie z teczką                                       |
| `decisiontask`       | Zadanie z tabelą                                       |
| `timereventlistener` | Nasłuch zdarzeń z zegarem                              |
| `usereventlistener`  | Nasłuch zdarzeń z postacią                             |

Kryterium zapisuje się z `on` i elementem planu, którego ono pilnuje. To mówi, do czego ono należy, ale i tak umieszcza je widok ([Przyłączone elementy](../dsl/attached-elements.md)).

## Fakty

| Fakt            | Co go podaje                    | Jak jest rysowany         |
| --------------- | ------------------------------- | ------------------------- |
| `discretionary` | Zadanie lub etap                | Kreskowany obrys          |
| `required`      | Zadanie, etap lub kamień milowy | `!`                       |
| `repetition`    | Zadanie, etap lub kamień milowy | `#`                       |
| `manual`        | Zadanie lub etap                | Trójkąt odtwarzania       |
| `autocomplete`  | Etap lub plan sprawy            | Jeszcze nie jest rysowany |
| `blocking`      | Zadanie dla człowieka           | `false` rysuje dłoń       |
| `condition "…"` | Kryterium                       | Nie jest rysowany         |

Zadanie to tutaj `task` lub zbudowany na nim rodzaj. Zadanie i kamień milowy rysują swoje dekoratory. Etap i plan sprawy jeszcze ich nie rysują, więc `required`, `repetition` i `manual` niczego na etapie nie pokazują.

## Linie

| Rodzaj        | Jak jest rysowana | Od czego do czego                                                        |
| ------------- | ----------------- | ------------------------------------------------------------------------ |
| `onpart`      | Z kresek i kropek | Od elementu planu lub elementu akt sprawy do kryterium, które on wyzwala |
| `planning`    | Kreskowana        | Od zadania dla człowieka do uznaniowego elementu, który ono oferuje      |
| `association` | Kropkowana        | Od adnotacji do tego, czego ona dotyczy                                  |

Żadna z nich nie ma grotu. `onpart` podaje w `event` zdarzenie, na które czeka. Tutaj płatność zaczyna się, gdy zakończy się sprawdzenie:

```
reviewed = cmmn:entrycriterion on pay
review -[cmmn:onpart]-> reviewed event complete
```

`event` przyjmuje standardowe zdarzenia CMMN: `complete`, `occur`, `start`, `terminate` i 19 innych.

## Fragment

„Task started by another” dodaje dwa zadania dla człowieka. Drugie ma kryterium wejścia, które pierwsze wyzwala, gdy się zakończy.

## Import

Import CMMN zapisuje te rodzaje, z identyfikatorem każdego elementu jako `prop "cmmn.id"`:

- Dekorator jest zapisywany jako swój fakt, na przykład `blocking false`.
- Kryterium strażnika (sentry) jest zapisywane z `on` i swoim elementem planu, a każda z jego części „on” jako linia `onpart` ze swoim `event`.

DiaDraw nie ma eksportu do CMMN.

[Kod DiaDraw](../guide/code.md#biblioteki-które-zapisuje-skrypt) mówi, który skrypt zapisuje tę bibliotekę.

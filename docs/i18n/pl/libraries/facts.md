# Fakty w manifeście

Fakt to klauzula, którą element lub linia podaje o sobie, na przykład `trigger message`. Biblioteka mówi pod `facts`, które fakty przyjmują jej rodzaje. Jak dokument je zapisuje, mówi strona [Fakty rodzajów](../dsl/kind-facts.md) w dokumentacji języka.

```json
{
  "name": "team-flows",
  "version": "1.0.0",
  "license": "MIT",
  "kinds": {
    "event": {
      "base": "ellipse",
      "facts": {
        "trigger": {
          "values": ["none", "message", "timer"],
          "default": "none",
          "description": "What starts it"
        },
        "interrupting": { "type": "bool", "default": true }
      }
    },
    "task": {
      "base": "rounded",
      "facts": { "loop": { "values": ["none", "standard"], "default": "none" } }
    },
    "end": { "base": "ellipse" },
    "exchange": {
      "base": "rect",
      "facts": { "party": { "type": "elements" }, "initiator": { "type": "element" } }
    }
  },
  "relationships": {
    "message": { "label": "Message", "facts": { "message": { "type": "element" } } }
  },
  "plainRelationship": {
    "facts": { "condition": { "type": "text" }, "default": { "type": "bool", "default": false } }
  }
}
```

## Gdzie deklaruje się fakty

| `facts` pod                               | Deklaruje fakty                                                            |
| ----------------------------------------- | -------------------------------------------------------------------------- |
| Rodzajem w `kinds`                        | Elementów tego rodzaju                                                     |
| Kształtem w `shapes`, który jest rodzajem | Elementów zadeklarowanych z tym kształtem jako rodzajem                    |
| Rodzajem relacji w `relationships`        | Linii tego rodzaju                                                         |
| `plainRelationship`                       | Zwykłych linii (`->` lub `<->`), których źródło ma rodzaj z tej biblioteki |

Kształt jest rodzajem, gdy ma `kind`, a żaden rodzaj w `kinds` nie nosi jego nazwy. Fakty kształtu, który nie jest rodzajem, nie docierają do żadnego elementu i `lib build` przed nimi ostrzega.

Rodzaj zbudowany na innym ma fakty każdego rodzaju, na którym jest zbudowany, od najbliższego. Dotyczy to `kind` kształtu i rodzaju zadeklarowanego w dokumencie.

## Klucze faktu

Każdy fakt to nazwa i obiekt z tymi kluczami:

| Klucz         | Zawartość                                                                                                              |
| ------------- | ---------------------------------------------------------------------------------------------------------------------- |
| `values`      | Słowa, które przyjmuje fakt, jako lista                                                                                |
| `type`        | `bool`, `text`, `element` lub `elements`, dla faktu, który nie przyjmuje listy słów                                    |
| `default`     | Wartość faktu, którego element lub linia nie podaje                                                                    |
| `description` | Co mówi fakt. Podpowiedzi pokazują to obok nazwy faktu, a panel Properties jako dymek listy wyboru dla faktu `element` |

Fakt ma `values` albo `type`, nigdy jedno i drugie. `default` i `description` są opcjonalne. To, co zapisuje dokument, zależy od tego, które z tych dwóch fakt ma:

| Fakt ma            | Dokument zapisuje                                     | Jego `default`     |
| ------------------ | ----------------------------------------------------- | ------------------ |
| `values`           | Jedno ze słów: `trigger message`                      | Jedno z `values`   |
| `type: "bool"`     | `true` lub `false`: `interrupting false`              | `true` lub `false` |
| `type: "text"`     | Tekst w cudzysłowie: `condition "missing items"`      | Ciąg               |
| `type: "element"`  | Element: `initiator buyer`                            | Brak               |
| `type: "elements"` | Jeden element na klauzulę: `party buyer party seller` | Brak               |

## Nazwy, których fakt mieć nie może

Nazwa faktu to identyfikator. Nie może to być słowo, które język odczytuje już inaczej:

| Rodzaj słowa                      | Słowa                                                                                                                |
| --------------------------------- | -------------------------------------------------------------------------------------------------------------------- |
| Klauzula                          | `classifier`, `shape`, `tag`, `description`, `style`, `prop`, `multiplicity`, `on`, `in`, `source`, `target`, `port` |
| Fakt o końcu linii                | `navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`                                                      |
| Słowo, które zaczyna instrukcję   | `group`, `use`, `import`, `model`, `view`, `theme`, `kind`                                                           |
| Słowo samego bloku rodzaju        | `compartment`                                                                                                        |
| Słowo, które deklaruje scenariusz | `scenario`                                                                                                           |
| Zarezerwowane dla zgodności       | `attribute`, `method`                                                                                                |
| Klucz stylu elementu lub linii    | `fill`, `dashed`, `participant` i pozostałe: klucz stylu to wygląd, a wygląd należy do bloku stylu                   |

Cztery z nich to dawne zapisy: `shape` i `style` w deklaracji, `port` jako klauzula i `use`. Język nadal je odczytuje, żeby powiedzieć, co teraz pisać.

Faktowi `elements` nadaj nazwę w liczbie pojedynczej, bo dokument zapisuje go raz dla każdego elementu.

## Fakt i przegródka o tej samej nazwie

Fakt tekstowy i wiersz przegródki zapisuje się tak samo: `name "text"`. Dlatego żaden rodzaj nie ma faktu i przegródki o tej samej nazwie, licząc też rodzaje, na których jest zbudowany.

O tym, którą z tych dwóch rzeczy jest klauzula, decyduje rodzaj. To fakt rodzaju, jeśli rodzaj deklaruje fakt o tej nazwie, a w innym razie jego przegródka.

## Co zgłaszają lib build i lib add

`lib build` odrzuca bibliotekę z błędem w faktach rodzaju, kształtu, rodzaju relacji lub `plainRelationship`. Tak samo robi `lib add` z folderem biblioteki, bo go buduje.

| Błąd                                                  | Komunikat                                                                     |
| ----------------------------------------------------- | ----------------------------------------------------------------------------- |
| Ani `values`, ani `type`, albo jedno i drugie         | `A fact has either values or a type`                                          |
| `type`, który nie jest żadnym z czterech              | `A fact's type is bool, text, element or elements`                            |
| Wartość wymieniona dwa razy                           | `Value "timer" is listed twice`                                               |
| Wartość domyślna, której fakt nie przyjmuje           | `Default "never" is not one of the fact's values`                             |
| Wartość domyślna przy fakcie `element` lub `elements` | `An element fact has no default`                                              |
| Nazwa, która jest klauzulą albo jest zarezerwowana    | `"on" is a clause of every declaration and cannot be a fact`                  |
| Nazwa, która jest kluczem stylu                       | `"fill" is a style key, a look written in a style rule, and cannot be a fact` |
| Fakt i przegródka o tej samej nazwie                  | `"notes" is a fact of the kind, so it cannot name a compartment too`          |

Treść ostatniego komunikatu zależy od tego, gdzie spotykają się te dwie rzeczy: fakt kształtu i przegródka jego rodzaju dają `"notes" is a compartment of the kind it draws, so it cannot name a fact too`.

Oba polecenia zgłaszają też nazwę, która nie jest identyfikatorem, wartości, które nie są listą słów, i wartość domyślną niewłaściwego typu.

Przy gotowej paczce z błędem z tej tabeli `lib add` odrzuca plik i podaje pierwszy błąd:

```text
lib add: team-flows.json is not a DiaDraw library: kinds.event.facts.trigger.default: Default "never" is not one of the fact's values
```

### Przed czym ostrzega lib build

Ostrzeżenie niczego nie zatrzymuje: biblioteka jest budowana, a `lib add` ją dodaje. `lib build` ostrzega przy deklaracji faktów w trzech przypadkach:

| Przypadek                                     | Ostrzeżenie                                                                                                              |
| --------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------ |
| Klucz faktu, który nie jest żadnym z czterech | `Unknown fact key "note"`                                                                                                |
| Fakty przy kształcie, który nie ma `kind`     | `A shape with facts needs a kind: without one no element is declared with the shape`                                     |
| Fakty przy kształcie o nazwie rodzaju         | `A kind has this shape's name, and the name means the kind, so the shape's facts are not read: declare them on the kind` |

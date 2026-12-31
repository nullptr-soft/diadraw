# Scenariusze

Scenariusz to kroki jednej interakcji, na przykład logowania: kto wysyła jaki komunikat do kogo i w jakiej kolejności. Leży w modelu obok elementów, zapisany jako `name = scenario "Title" { … }`. Tytuł jest opcjonalny: bez niego zastępuje go nazwa scenariusza.

Widok `of` scenariusz rysuje kroki jako diagram sekwencji albo jako numerowane linie między prostokątami (diagram dynamiczny C4). Ci sami uczestnicy mogą brać udział w wielu scenariuszach, a relacje modelu pozostają streszczeniem tego, kto z kim się komunikuje.

```
model {
  user = person "User"
  web = container "Web"
  api = container "API"

  login = scenario "Log in" {
    user -> web "Log in"          // ->  call, ->> async, --> reply
    activate web
    alt "valid" {
      web --> user "Welcome"
      note "token issued" over web api
    } else "invalid" {
      web --> user "Error"
      note "logged" right of web
    }
    deactivate web
    divider "Later"
    delay "5 minutes"
    ref "Logout" over user web
    loop "every 30 s" { web ->> api "heartbeat" }
  }
}

view login of login {
  autonumber
}
```

## Kroki

Kroki to komunikaty, aktywacje, notatki, refy, przekładki, opóźnienia i ramki.

| Krok       | Zapis                                                                                      |
| ---------- | ------------------------------------------------------------------------------------------ |
| Komunikat  | `user -> web "Log in"`: `->` to wywołanie, `->>` komunikat asynchroniczny, `-->` odpowiedź |
| Aktywacja  | `activate web`, a potem `deactivate web`                                                   |
| Notatka    | `note "text" over a b`, `note "text" left of a` lub `note "text" right of a`               |
| Ref        | `ref "text" over a b`                                                                      |
| Przekładka | `divider "Later"`                                                                          |
| Opóźnienie | `delay "5 minutes"`                                                                        |
| Ramka      | `alt "valid" { … } else "invalid" { … }`                                                   |

W notatkach i refach tekst stoi na początku. Notatka lub ref w dawnej kolejności, `note over a b "text"` lub `ref over a b "text"`, to błąd, który pokazuje krok do zapisania.

### Ramki

| Ramki                                                                                 | Części                                 |
| ------------------------------------------------------------------------------------- | -------------------------------------- |
| `alt`, `opt`, `loop`, `par`, `critical`, `break`, `group` oraz `seq` i `strict` z UML | Opcjonalne części `else "label" { … }` |
| `neg`, `assert`, `ignore` i `consider` z UML                                          | Jedna część: `else` to błąd            |

## Dodatkowe kroki diagramów sekwencji UML

```
sent = user -> web "Log in"          // a named message, for the constraints below
web -> new session "open"            // creates session: its head is drawn at the message
destroy session                      // ends session's lifeline with a cross
web -> lost "ping"                   // a lost message; found -> web "tick" is a found one
[ -> web "call"                      // a gate: in through the frame's left side
web -> ] "reply"                     // and out through its right side
coregion over web { … }              // steps on one lifeline, in any order
continuation "Logged in" over user web
invariant "{balance >= 0}" over web  // a state invariant, on one lifeline
time "{t..t+3}" at sent              // a time constraint on a named message
duration "{0..13}" from sent to got  // a duration constraint between two messages
sent before got                      // a general ordering
```

### Końce komunikatu

Komunikat ma uczestnika przynajmniej na jednym końcu.

| Zapis   | Zasada             |
| ------- | ------------------ |
| `[`     | Zaczyna komunikat  |
| `]`     | Kończy komunikat   |
| `found` | Jest tylko źródłem |
| `lost`  | Jest tylko celem   |

Tam, gdzie jakiś element nazywa się `lost` lub `found`, słowo i tak oznacza koniec, z ostrzeżeniem. `new` jest słowem kluczowym tylko wtedy, gdy po nim w tym samym wierszu stoi nazwa.

### Nazwy komunikatów

- Nazwy komunikatów są w scenariuszu niepowtarzalne.
- `time`, `duration` i `before` wskazują jego komunikaty; inna nazwa lub nazwa elementu to błąd.
- Komunikat nie może mieć nazwy elementu lub scenariusza ze swojego zakresu, bo ograniczenie odczytałoby ją właśnie tak.
- Usunięcie uczestnika usuwa jego komunikaty i ograniczenia, które je wymieniają.

Komunikat nie może nazywać się jak słowo, które zaczyna krok: `activate`, `deactivate`, `destroy`, `note`, `divider`, `delay`, `ref`, `coregion`, `continuation`, `invariant`, `time`, `duration`, `autonumber`, operator ramki, `else` lub `before`.

Krok, który kończy się nazwą (`activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to`, `before`), ma ją w tym samym wierszu.

### Kolejność kroków

Kroki są czytane w kolejności zapisu, także w gałęziach ramki, również `par`:

- uczestnik, którego tworzy `new`, nie bierze udziału w niczym przed tym komunikatem;
- uczestnik, którego kończy `destroy`, nie bierze udziału w niczym po nim;
- dwie gałęzie nie mogą więc każda z osobna utworzyć tego samego uczestnika.

Komunikaty koregionu zaczynają się lub kończą na jego linii życia.

Złamanie jednej z tych zasad to błąd, który mówi, co przenieść.

## Gdzie deklaruje się scenariusz

Scenariusz deklaruje się w bloku modelu lub w elemencie. W elemencie jego identyfikatorem jest identyfikator elementu i nazwa scenariusza (`shop.checkout`), a jego kroki nazywają elementy z tego miejsca, tak jak relacje elementu.

Nazwa scenariusza należy do tych samych nazw co nazwy elementów, więc żaden element nie może jej mieć. Podanie jej tam, gdzie oczekiwany jest element (`include login`, `a -> login`), to błąd, który radzi narysować scenariusz przez `view … of login`.

## Widok scenariusza

O tym, jak rysowane są kroki, decyduje widok.

### Uczestnicy

| Widok            | Rysuje                                                                                           |
| ---------------- | ------------------------------------------------------------------------------------------------ |
| Nie ma `include` | Każdy element, który wymieniają kroki                                                            |
| Ma `include`     | Dokładnie to, co wymienia, jak w każdym widoku (`include user web api`)                          |
| Ma `exclude`     | Wszystko oprócz elementu, który wymienia, albo oprócz wszystkich wewnątrz wymienionego kontenera |

W sekwencji kroki uczestnika, którego widok nie rysuje, nie są rysowane, z ostrzeżeniem.

### Kolejność linii życia

Linie życia idą w kolejności, w jakiej kroki wymieniają je po raz pierwszy. `order api web user` ustawia je w tej kolejności: każda jest przesuwana do przodu, tuż przed pierwszą z tych, które mają stać po niej, a pozostałe zachowują swoją kolejność.

Tak jak w widoku warstwowym, `order` ustala kolejność każdych dwóch sąsiednich nazw. Nazwa, której widok nie rysuje, przerywa tam łańcuch, a `order` jest zgłaszane jako niespełnione.

Bez `order` instrukcja `include`, której nazwy ustawiłyby linie życia w innej kolejności, dostaje ostrzeżenie, które pokazuje `order` do zapisania. To kolejność, którą dawniej dawało `include`, także dla nazw obok symbolu wieloznacznego lub selektora.

```
view authentication of login {
  include user web              // these two, and no other participant
  order web user
}
```

### Numerowanie komunikatów

`autonumber` numeruje komunikaty. W sekwencji `autonumber` liczy te, które są rysowane, `1`, `2`, bez zagłębień. Na prostokątach komunikaty są zawsze numerowane: zobacz [Numery](#numery).

### Układ

Widok scenariusza jest rysowany z `layout sequence`. Dostaje go bez instrukcji `layout` albo z taką, która nie podaje algorytmu. DiaDraw zapisuje algorytm widoku scenariusza, gdy jest inny, także `layout layered`.

## Scenariusz na prostokątach

W układzie z prostokątami (`layered`, `fixed`, `grid`, …) widok rysuje scenariusz na prostokątach, tak jak diagramy dynamiczne C4.

| Część scenariusza               | Jest rysowana jako                                                                          |
| ------------------------------- | ------------------------------------------------------------------------------------------- |
| Element, który wymieniają kroki | Prostokąt, jak w każdym widoku: ze swoimi portami i wewnątrz rodzica, gdy widok go pokazuje |
| Komunikat                       | Linia między dwoma prostokątami, podpisana numerem i tekstem                                |

```
view signin of login {
  layout layered direction right
}
```

### Numery

Komunikaty są numerowane po kolei, `1.`, `2.`. Ramka lub koregion dostaje jeden numer, a komunikaty w środku numery pod nim, kolejno przez wszystkie części: `3.1`, `3.2`, a komunikaty ramki w jej wnętrzu `3.2.1`.

Na prostokątach komunikaty są zawsze numerowane, więc `autonumber` daje tam ostrzeżenie.

### Które komunikaty mają linię

Widok rysuje tylko te linie, a nie relacje modelu. Dlatego `connector` ani `route` niczego w nim nie rysuje i daje ostrzeżenie.

| Komunikat                                                         | Na prostokątach                                               |
| ----------------------------------------------------------------- | ------------------------------------------------------------- |
| Asynchroniczny (`->>`)                                            | Linia asynchroniczna                                          |
| Wywołanie lub odpowiedź                                           | Zwykła linia                                                  |
| Do elementu, którego widok nie rysuje (`exclude bank.api.signin`) | Linia do najbliższego rysowanego przodka, jak każda linia     |
| Z końcem, którego widok w ogóle nie rysuje                        | Brak linii i ostrzeżenie, które podaje komunikat i ten koniec |
| Między prostokątem a nim samym lub prostokątem w jego wnętrzu     | Brak linii i ostrzeżenia, tak jak przy zapisanej tam linii    |
| Utracony, znaleziony lub z bramy                                  | Brak linii: na jednym końcu nie ma prostokąta                 |

Rysowanie komunikatu do najbliższego rysowanego przodka to sposób, w jaki widok pokazuje mniej szczegółów. Komunikat bez linii zachowuje swój numer.

Komunikat utracony, znaleziony lub z bramy rysuje tylko sekwencja, tak samo jak pozostałe kroki: notatki, aktywacje, refy, przekładki, opóźnienia, ograniczenia i etykiety ramek.

## Scenariusz, którego nie rysuje żaden widok

Scenariusz, którego nie rysuje żaden widok, i tak dostaje diagram: aplikacja dodaje jego widok, nazwany tak jak on, przed wszystkimi innymi widokami, także przed domyślnym widokiem wszystkiego.

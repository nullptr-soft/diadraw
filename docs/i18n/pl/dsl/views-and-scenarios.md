# Widoki i scenariusze

## Widoki i selektory

`include` i `exclude` wybierają, co pokazuje widok, za pomocą tych samych selektorów co bloki stylów:

```
view services {
  include container component      // every container and component
  exclude tag "legacy"             // …but none tagged legacy
}
view people {
  include person tag "customer" shop.web
}
```

- `*` oznacza każdy element w zakresie widoku: w `view … of x` elementy podrzędne zakresu, w pozostałych widokach wszystkie elementy poza tymi wewnątrz elementu zamkniętego (rodzaju z biblioteki oznaczonego `closed`, jak `fc:predefined`): jego elementy podrzędne są jego definicją, którą pokazuje `view … of` ten element, więc widok wszystkiego rysuje go zamkniętym. Widok, który nazywa jeden z nich, go pokazuje. Rodzaj (`container`, `c4:browserapp`), znacznik (`tag "legacy"`) lub oba naraz (`container tag "legacy"`) wybierają spośród tych samych elementów. Rodzaj wybiera też rodzaje na nim zbudowane: `include bpmn:task` wybiera zadania użytkownika i zadania usługowe, a `include process` elementy rodzaju `kind phase = process`. `c4:instance` jest wybierana tak, jak jest zapisana: przez `c4:instance`, rodzaj zadeklarowany na niej i jej własne znaczniki, choć jest rysowana jako element wskazany przez jej `of`.
- Nazwa oznacza element, jeśli da się ją rozwiązać z zakresu widoku (`shop.web` lub `web` w `view … of shop`); w przeciwnym razie oznacza rodzaj, o ile jest wbudowany, pochodzi z używanej biblioteki lub ma go któryś element. Żaden element nie nosi nazwy rodzaju, więc te dwa przypadki nigdy się nie spotykają. Wszystko inne jest błędem `Unknown element`.
- `**` w `view … of x` dodaje do `*` sam zakres, rysowany jako obrys wokół jego elementów podrzędnych, oraz jego sąsiadów: elementy spoza zakresu, które mają linię do czegokolwiek w nim lub od czegokolwiek w nim, na dowolnej głębokości i w obu kierunkach. Każdy sąsiad jest rysowany jako on sam, w obrysie swojego rodzica (o jeden poziom wyżej i nie dalej); sąsiad najwyższego poziomu to zwykły prostokąt. Linie, które sięgają tylko takiego obrysu, nie są rysowane. Bez zakresu `**` oznacza `*`. Druga gwiazdka oznacza sąsiadów, a nie głębszy poziom: to, co jest w elementach podrzędnych, nadal jest podnoszone do nich.
- `exclude` usuwa z wszystkiego, co zawiera widok, także z sąsiadów i ich rodziców, a usunięty rodzic nie jest dodawany dla swojego sąsiada: `include **` z `exclude person` pomija osoby wokół systemu. `exclude **` oznacza `exclude *` i daje ostrzeżenie.
- Rodzaj lub znacznik w `include` albo `exclude`, który niczego w widoku nie wybiera, daje ostrzeżenie.
- Widok bez `include` uwzględnia `*`. Widok z zakresem, którego element nie ma elementów podrzędnych i który sam nie wskazuje żadnego elementu, daje ostrzeżenie: nic nie pokazuje.
- Widok rysuje między dwiema `c4:instance` w jednym `c4:environment` linię dla każdej linii między tym, czego są `of`, z jej etykietą, klasyfikatorami, rodzajem, znacznikami i wyglądem (także z bloków, które nazywają tę linię). Jak linia przeniesiona do widocznego przodka jest rysowana, a nie zapisywana: zmiana nazwy lub usunięcie linii kontenera zmienia każdy diagram wdrożenia, a linia zapisana między dwoma elementami jest rysowana zamiast niej. Linia między elementami wewnątrz tego, czego są `of`, albo widok, który rysuje tylko węzły, daje jedną linię między dwoma elementami, pierwszą, jak każda przeniesiona linia. Rysowanej linii nie można jeszcze wskazać w `route` ani `connector`.

```
view containers of shop {
  include **          // kontenery sklepu w obrysie sklepu i ci, którzy z nimi rozmawiają
}
```

## Scenariusze

Scenariusz to kroki jednej interakcji, na przykład logowania: kto wysyła jaki komunikat do kogo, po kolei. Znajduje się w modelu obok elementów, jako `name = scenario "Label" { … }`, a widok `of` tego scenariusza rysuje jego kroki jako diagram sekwencji albo jako ponumerowane linie między elementami (diagram dynamiczny C4). Ci sami uczestnicy mogą brać udział w wielu scenariuszach, a relacje w modelu nadal podsumowują, kto z kim się komunikuje.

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
  include user web api
  autonumber
}
```

- Kroki to komunikaty, aktywacje, notatki, `ref`, separatory, opóźnienia i ramki. Dostępne ramki to `alt`, `opt`, `loop`, `par`, `critical`, `break`, `group` oraz z UML `seq`, `strict`, `neg`, `assert`, `ignore` i `consider`; każda może zawierać opcjonalne sekcje `else "label" { … }`. Notatki i `ref` podają tekst na początku: `note "text" over a b`, `note "text" left of a`, `ref "text" over a b`. Notatka lub `ref` w dawnej kolejności, `note over a b "text"` lub `ref over a b "text"`, jest błędem, który pokazuje krok do zapisania.
- Kolejne kroki, dla diagramów sekwencji UML:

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

  Komunikat ma uczestnika co najmniej na jednym końcu. `[` zaczyna komunikat, a `]` go kończy; `found` jest tylko źródłem, a `lost` tylko celem, a jeśli element nazywa się `lost` lub `found`, słowo i tak oznacza koniec, z ostrzeżeniem. `new` jest słowem kluczowym tylko wtedy, gdy w tym samym wierszu następuje po nim nazwa. Nazwy komunikatów są unikalne w scenariuszu, a `time`, `duration` i `before` wskazują jego komunikaty; inna nazwa jest błędem. Komunikat nie nosi nazwy elementu ani scenariusza ze swojego zasięgu, którą ograniczenie odczytałoby jako je. Usunięcie uczestnika usuwa jego komunikaty i ograniczenia, które je wskazują. Kroki czyta się w kolejności zapisu, także gałęzie ramki, łącznie z gałęziami `par`. Uczestnik tworzony przez `new` nie bierze udziału przed tym komunikatem, a kończony przez `destroy` — po nim; dwie gałęzie nie mogą więc obie tworzyć tego samego uczestnika. Komunikaty koregionu zaczynają się lub kończą na jego linii życia. `neg`, `assert`, `ignore` i `consider` mają jedną sekcję, bez `else`. Każdy z tych przypadków jest błędem, który mówi, co przenieść. Komunikat nie nosi nazwy słowa, od którego zaczyna się krok: `activate`, `deactivate`, `destroy`, `note`, `divider`, `delay`, `ref`, `coregion`, `continuation`, `invariant`, `time`, `duration`, `autonumber`, operatora ramki, `else` ani `before`. Krok, który kończy się nazwą (`activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to`, `before`), ma ją w tym samym wierszu.

- Scenariusz deklaruje się w bloku modelu lub w elemencie. W elemencie jego identyfikator to identyfikator elementu i nazwa scenariusza (`shop.checkout`), a kroki wskazują elementy z tego miejsca, tak jak relacje elementu.
- Nazwa scenariusza należy do nazw elementów: żaden element nie może jej mieć, a użycie jej tam, gdzie oczekiwany jest element (`include login`, `a -> login`), jest błędem, który podpowiada, by narysować go przez `view … of login`.
- Widok decyduje, jak kroki są rysowane: o kolejności linii życia (najpierw elementy z `include`, w tej kolejności, potem każdy inny element wskazany w krokach), o `exclude`, które pomija uczestnika (w sekwencji jego kroki nie są wtedy rysowane, z ostrzeżeniem), oraz o `autonumber`, które numeruje komunikaty.
- Widok scenariusza jest rysowany z `layout sequence`; bez instrukcji `layout` dostaje go. Drukarka zapisuje układ każdego widoku scenariusza, także `layout layered`.
- Z układem elementów (`layered`, `fixed`, `grid`, …) widok rysuje scenariusz na elementach, tak jak diagramy dynamiczne C4: każdy element wskazany w krokach jest prostokątem, rysowanym jak w każdym widoku (z portami, wewnątrz rodzica, gdy widok pokazuje rodzica), a każdy komunikat to linia między dwoma elementami z etykietą złożoną z numeru i tekstu. Komunikaty są numerowane po kolei, `1.`, `2.`; ramka lub koregion bierze jeden numer i numeruje komunikaty w środku pod nim, przez wszystkie swoje sekcje, `3.1`, `3.2`, a ramkę w środku `3.2.1`. Widok rysuje tylko te linie, nie relacje modelu, więc `connector` lub `route` niczego w nim nie rysuje, z ostrzeżeniem. Komunikat asynchroniczny (`->>`) jest rysowany jako linia asynchroniczna, wywołanie i odpowiedź jako zwykłe linie. Komunikat do elementu, którego widok nie rysuje (`exclude bank.api.signin`), prowadzi, jak każda linia, do najbliższego rysowanego przodka: tak widok się oddala. Komunikat bez linii zachowuje numer. Ten, którego końca widok w ogóle nie rysuje, dostaje ostrzeżenie wskazujące go i ten koniec. Ten między elementem a nim samym lub elementem w jego wnętrzu nie dostaje ani linii, ani ostrzeżenia, tak jak zapisana tam linia. Komunikat zgubiony, znaleziony lub przez bramę nie ma elementu na jednym końcu, więc rysuje go tylko sekwencja, tak jak inne kroki: notatki, aktywacje, odwołania, separatory, opóźnienia, ograniczenia i etykiety ramek. Na elementach komunikaty są zawsze numerowane, więc `autonumber` daje tam ostrzeżenie. (`autonumber` sekwencji liczy komunikaty, które rysuje, `1`, `2`, bez hierarchii.)

  ```
  view signin of login {
    layout layered direction right
  }
  ```

- Scenariusz, którego nie rysuje żaden widok, i tak dostaje diagram: host dodaje widok nazwany jak scenariusz, przed domyślnym widokiem całości.

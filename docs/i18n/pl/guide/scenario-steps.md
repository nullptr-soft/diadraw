# Edycja kroków diagramu sekwencji

Widok scenariusza (`view login of login`) rysuje z jego kroków diagram sekwencji albo, przy układzie z prostokątami, jego komunikaty jako numerowane linie między prostokątami:

```diadraw example
model {
  user = person "User"
  web = container "Web"
  api = container "API"

  login = scenario "Log in" {
    user -> web "Log in"
    alt "valid" {
      web -> api "Check"
      web --> user "Welcome"
    } else "invalid" {
      web --> user "Error"
    }
  }
}

view login of login {
}
```

Gdy taki widok jest na płótnie, panel **Steps** wymienia te kroki. Znajduje się w panelu Properties, pod właściwościami. Kroki zmieniasz tam, na diagramie albo w tekście.

## Nowy diagram sekwencji

Otwórz listę widoków nad płótnem albo **Diagram ▸ Views** i wybierz **New sequence diagram…**. Podaj nazwę scenariusza i wybierz **Create**.

- Scenariusz jest zapisywany na końcu bloku modelu: `checkout = scenario { web -> db "message" }`.
- Jego pierwszy komunikat biegnie między dwoma elementami oglądanego dotąd widoku, więc od razu widać ich linie życia.
- Płótno przechodzi do widoku, który rysuje scenariusz i nosi jego nazwę.
- Widok z mniej niż dwoma prostokątami daje scenariusz bez kroków: dodaj je w panelu Steps. Porty i wiersze tabeli nie liczą się jako prostokąty.
- W diagramie, który nie ma jeszcze elementów, okno dialogowe proponuje dodanie osoby i systemu z pierwszym komunikatem.

## Tytuł scenariusza

Pole **Scenario title** nad krokami zawiera tytuł scenariusza: tekst w cudzysłowie po słowie `scenario`. Wpisz go, a potem naciśnij Return (Enter) albo opuść pole. Escape przywraca tytuł.

- Tytuł to nazwa dla ludzi. Pod nią scenariusz jest na liście **View of** w sekcji **View** właściwości. Diagram go nie rysuje.
- `login = scenario "Log in"` ma tytuł `Log in`. Widok i wszystko inne w tekście nadal używa nazwy `login`.
- Wyczyść pole, aby wrócić do scenariusza bez tytułu, `login = scenario { … }`. Zastępuje go wtedy jego własna nazwa, `login`.
- Scenariusz z [importowanego pliku](../dsl/models-in-several-files.md) zachowuje tytuł, który ma w tym pliku.

## Panel Steps

Każda pozycja to jeden krok, zapisany tak jak w tekście: `user -> web "Log in"`, `activate web`, `note "retry" over web`.

Kroki ramki (`alt "card ok"`), każdej z jej dalszych części (`else "declined"`) i koregionu (`coregion over web`) są wcięte pod jej pozycją. W pozycjach nie ma nawiasów klamrowych: wcięcie pokazuje, co jest w czym.

| Aby            | Zrób to                                                                                                |
| -------------- | ------------------------------------------------------------------------------------------------------ |
| Dodać krok     | Wybierz jego rodzaj w **Add…**. Trafia pod wybraną pozycję albo na koniec, gdy żadna nie jest wybrana  |
| Zmienić krok   | Pisz w jego pozycji, a potem naciśnij Return (Enter) albo ją opuść. Escape przywraca pozycję           |
| Przenieść krok | Wybierz jego pozycję i naciśnij **↑** lub **↓**. Przesuwa się o jeden wiersz, razem z krokami w środku |
| Usunąć krok    | Wybierz jego pozycję i naciśnij **Remove**. Znikają też kroki w środku                                 |

Porządku pilnują dwie reguły:

- Ramka zostaje ramką, a część częścią: zmieniaj jej operator lub etykietę, nie to, czym jest.
- Krok wchodzi do ramki, gdy mija jej pierwszy lub ostatni wiersz, i tak samo z niej wychodzi, więc kilka naciśnięć przenosi go w dowolne miejsce.

### Co jest w Add

**Add…** ma po jednej pozycji na każdy rodzaj kroku:

| Rodzaj       | Pozycje                                                                                                                          |
| ------------ | -------------------------------------------------------------------------------------------------------------------------------- |
| Komunikaty   | Message, Async message, Reply, Named message, Create, Lost message, Found message, Gate in, Gate out                             |
| Linie życia  | Destroy, Activate, Deactivate, Coregion                                                                                          |
| Znaki        | Note, Divider, Delay, Ref, Continuation, State invariant                                                                         |
| Ograniczenia | Time constraint, Duration constraint, General ordering                                                                           |
| Ramki        | `alt`, `opt`, `loop`, `par`, `critical`, `break`, `group`, `seq`, `strict`, `neg`, `assert`, `ignore`, `consider` i else section |

- Nowy krok podaje uczestników tego scenariusza. Zmień go na taki, jakiego potrzebujesz.
- **Create** jest dostępne, gdy jakiś element nie bierze jeszcze udziału w scenariuszu.
- Ograniczenia są dostępne, gdy scenariusz ma nazwane komunikaty, które mogą wskazać.
- **else section** trafia do ramki: wybierz pozycję ramki albo krok w niej.
- Dodana po kroku w środku części, nowa część else zaczyna się w tym miejscu. Kroki, które w tej części są niżej, przechodzą do nowej.

### Numerowanie komunikatów

Kliknij puste miejsce płótna i zaznacz **Number the messages** w sekcji **View** panelu Properties. Zapisuje to `autonumber` w widoku, a nie w scenariuszu, więc inny widok tego samego scenariusza zachowuje swoje komunikaty bez zmian.

Tam też **Shows** i **Except** wybierają, [czyje linie życia rysuje widok](what-a-view-shows.md#wybór-tego-co-pokazuje).

## Na płótnie

Kroki diagramu sekwencji zmienia się także na diagramie:

| Aby                                          | Zrób to                                                                                   |
| -------------------------------------------- | ----------------------------------------------------------------------------------------- |
| Zaznaczyć krok                               | Kliknij go                                                                                |
| Przenieść krok                               | Przeciągnij go w górę lub w dół. Linia pokazuje, dokąd trafi                              |
| Dodać komunikat                              | Przeciągnij od jednej linii życia do drugiej. Komunikat pojawia się w miejscu naciśnięcia |
| Dać komunikatowi innego nadawcę lub odbiorcę | Zaznacz komunikat, a potem przeciągnij uchwyt na jednym z jego końców na inną linię życia |
| Usunąć krok                                  | Zaznacz go i naciśnij Delete (Backspace). Znikają też kroki w środku                      |
| Usunąć zaznaczenie                           | Naciśnij Escape                                                                           |
| Dać uczestnikowi inne miejsce                | Przeciągnij jego nagłówek w bok                                                           |

- Krok zaznaczony na diagramie jest też zaznaczony w panelu Steps, a pozycja wybrana w panelu ma obrys na diagramie.
- Komunikat dodany przez przeciągnięcie brzmi `user -> web "message"`. Jego tekst zmienisz w panelu Steps.
- Przeciągnięcie nagłówka zapisuje `order` widoku ze wszystkimi liniami życia w nowej kolejności (zobacz [opis języka DSL](../dsl/scenarios.md)).

### Gdzie klikać i przeciągać

Komunikat, notatkę, przekładkę, opóźnienie i ref klika się i przeciąga za ich rysunek. Pozostałe kroki mają takie uchwyty:

| Klikasz lub przeciągasz                        | Co to jest i co przenosi przeciągnięcie                                                         |
| ---------------------------------------------- | ----------------------------------------------------------------------------------------------- |
| Górną krawędź ramki lub znacznik jej operatora | Ramka. Przesuwa się ze wszystkimi krokami w środku, a nigdy do siebie samej                     |
| Linię `else`                                   | Część. Linia przesuwa się między krokami swojej ramki, więc część obejmuje ich więcej lub mniej |
| Dolną krawędź ramki                            | Koniec ramki. Przesuwa się w górę przez ostatnie kroki ramki albo w dół przez kroki pod nią     |
| Koniec paska aktywacji                         | Jego krok `activate` lub `deactivate`                                                           |
| Nawias koregionu                               | Jego pierwszy lub ostatni wiersz                                                                |

Dolna krawędź ramki nie wchodzi do innej ramki.

## Usuwanie scenariusza

Przejdź do widoku scenariusza, otwórz listę widoków albo **Diagram ▸ Views** i wybierz **Remove scenario “…”**. Pytanie wymienia widoki, które znikną razem z nim: wszystkie widoki tego scenariusza, bo bez niego żaden nie ma czego pokazać. Zostają elementy i linie między nimi, a także komentarze nad scenariuszem lub widokiem. Jedno **Undo** przywraca scenariusz i jego widoki.

Scenariusza z błędem w tekście nie da się usunąć w ten sposób, bo może zawierać wiersze, których diagram nie pokazuje. Tak samo scenariusza z widokiem, któremu brakuje `}`. Najpierw popraw błąd albo usuń scenariusz w tekście. Scenariusz z importowanego pliku usuwa się w tym pliku.

**Remove “…”** w tym samym menu usuwa tylko widok. Scenariusz bez widoku dostaje [własny](../dsl/scenarios.md#scenariusz-którego-nie-rysuje-żaden-widok), którego nie ma w tekście, więc diagram nadal go pokazuje.

## Co zmiana robi z tekstem

Każda edycja to jedna zmiana tekstu, więc jedno **Undo** ją cofa. Zmienia tylko wiersze kroków, których dotyczy:

- Zmieniony krok zachowuje wcięcie i komentarz na końcu wiersza.
- Przeniesiony krok zabiera ze sobą komentarze nad nim.
- Pozostałe kroki zostają tak, jak są zapisane.
- Pozycja nie może zawierać komentarza. Komentarze pisz w tekście.

Blok scenariusza może nie mieć każdego kroku w osobnym wierszu, na przykład gdy ramka jest zapisana w jednym. Wtedy blok jest zapisywany od nowa, bez komentarzy w środku, a aplikacja mówi, że zmieniła formatowanie tekstu. Undo przywraca komentarze.

## Gdy zmiana nie dochodzi do skutku

| Co jest nie tak                                                                          | Co się dzieje                                                     |
| ---------------------------------------------------------------------------------------- | ----------------------------------------------------------------- |
| Tekstu nie dałoby się odczytać, na przykład krok podaje element, którego nie ma w modelu | Pozycja zachowuje to, co wpisano, a pod pozycjami widać przyczynę |
| Tekst scenariusza ma błąd                                                                | Panel prosi o poprawienie go najpierw w tekście                   |

Składnia kroków jest w [opisie języka DSL](../dsl/scenarios.md).

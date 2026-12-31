# Co pokazuje widok

Widok rysuje część elementów z pliku: te, które wybiera jego wiersz `include`, bez tych, które odejmuje wiersz `exclude` ([dokumentacja](../dsl/views-and-scenarios.md#widoki-i-selektory)). Ten widok pokazuje wszystko oprócz `mail`:

```diadraw example
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db = database "Orders"
  }
  mail = system "Mail"
  customer -> shop.web "orders"
  shop.web -> shop.db "writes"
  shop.web -> mail "sends"
}

view checkout {
  include *
  exclude mail
}
```

Oba wiersze zapisuje panel Properties, a także płótno, gdy dodajesz kształt do widoku lub go z niego usuwasz.

## Wybór tego, co pokazuje

Kliknij pustą część płótna. Panel Properties zaczyna się od **View**, czyli od widoku, na który patrzysz:

| Pole                    | Co wybiera                                                                                   | Co zapisuje   |
| ----------------------- | -------------------------------------------------------------------------------------------- | ------------- |
| **View of**             | O czym jest widok: o całym diagramie, o jednym elemencie z czymś w środku albo o scenariuszu | Nazwę po `of` |
| **Shows**               | Co z tego narysować: wszystko albo tylko to, co wymienisz                                    | `include`     |
| **List**                | Nazwy, rodzaje i znaczniki do narysowania. Jest, gdy **Shows** ma wartość **Only these**     | `include`     |
| **Except**              | Co pominąć. Ma pierwszeństwo przed **Shows** i obejmuje też to, co jest w kontenerze         | `exclude`     |
| **Number the messages** | Numery przy komunikatach. Jest dla diagramu sekwencji                                        | `autonumber`  |

Każde pole zapisuje własny wiersz i zostawia resztę widoku bez zmian, a Undo to cofa:

```
view checkout of shop {     // was: view checkout
  include container mail    // Only these: container, mail
  exclude tag "old"         // Except: tag "old"
}
```

### Pole Shows

Możliwości zależą od tego, o czym jest widok:

| O czym jest widok | Pierwsza możliwość    | Pozostałe                               |
| ----------------- | --------------------- | --------------------------------------- |
| O całym diagramie | **Everything**        | **Only these**                          |
| O elemencie       | **What is inside**    | **With its neighbours**, **Only these** |
| O scenariuszu     | **Every participant** | **Only these**                          |

**With its neighbours** zapisuje `include **`, co rysuje ramkę elementu i to, do czego prowadzą jego linie.

### Listy

**List** i **Except** wypełnia się tak samo:

| Aby                     | Zrób to                                                                   |
| ----------------------- | ------------------------------------------------------------------------- |
| Dodać pozycję           | Wpisz nazwę, rodzaj lub znacznik i naciśnij Enter albo wybierz podpowiedź |
| Dodać kilka naraz       | Rozdziel je przecinkami                                                   |
| Usunąć pozycję          | Kliknij jej ×                                                             |
| Usunąć ostatnią pozycję | Naciśnij Backspace w pustym polu                                          |

Pozycję zapisuje się tak jak w tekście: `shop.web`, `container`, `tag "old"`, `container tag "old"`.

- Nazwa, której nic nie nosi, zostaje w polu, a komunikat mówi dlaczego.
- Zostaje też inny zapis tego, co już jest na liście, na przykład `db` zamiast `shop.db`.
- Pusta lista nie jest zapisywana. Wybór **Only these** zmienia widok dopiero wtedy, gdy coś dodasz.
- Usunięcie ostatniej pozycji wraca do pierwszej możliwości w **Shows**.

### Zmiana tego, o czym jest widok

**View of** może zmienić więcej niż nazwę po `of`. Pilnuje, żeby nazwy w widoku nadal oznaczały te same elementy:

- Nazwa, która stamtąd wskazałaby inny element albo żadnego, jest przepisywana. `web` w `view … of shop` staje się `shop.web`, gdy widok dotyczy całego diagramu.
- Nazwa, która niczego nie wskazywała, zostaje bez zmian i może teraz znaleźć swój element.
- Gdy jakiś element ma tam nazwę linii, której używają trasy widoku, zmiana jest odrzucana, a komunikat wymienia jedno i drugie.

Scenariusz jest rysowany jako sekwencja, a wszystko inne w warstwach. Gdy widok zaczyna lub przestaje dotyczyć scenariusza, znikają niektóre z jego wierszy:

| W widoku                                                                         | Co się dzieje                                                             |
| -------------------------------------------------------------------------------- | ------------------------------------------------------------------------- |
| Zwykły układ poprzedniego rodzaju, razem z kierunkiem i odstępami w jego wierszu | Znika                                                                     |
| Układ innego rodzaju, na przykład `layout tree`                                  | Zostaje                                                                   |
| `include *`                                                                      | Znika, gdy widok zaczyna dotyczyć scenariusza, żeby pokazywał uczestników |
| `autonumber`                                                                     | Znika, gdy widok przestaje dotyczyć scenariusza                           |
| Lista nazw, rodzajów i znaczników                                                | Zostaje                                                                   |

## Dodawanie kształtu

Wszystko, co dodajesz, trafia do pliku, a pokazuje to widok, na który patrzysz: kształt lub szablon z **Add shape**, port albo interfejs i to, co wklejasz lub powielasz. To, co zmienia się przez to w widoku, zależy od jego wierszy:

| Widok                                              | Co zmienia w nim dodanie kształtu             |
| -------------------------------------------------- | --------------------------------------------- |
| Pokazuje wszystko: `include *` albo brak `include` | Nic                                           |
| Wymienia swoje elementy                            | Nowa nazwa trafia na koniec wiersza `include` |

```
view checkout {
  include customer shop payments   // the main parts
}
```

Tutaj na płótnie dodano `payments`. Pozostałe widoki zachowują swoje wiersze, więc widok, który wymienia elementy, nie pokazuje nowego kształtu.

Dwa rodzaje widoków mogą nie pokazać tego, co dodasz. Kształt i tak jest w pliku, a komunikat mówi, że widok go nie pokazuje:

- Widok, którego wiersz `exclude` pomija kształt, na przykład `exclude database` bazę danych. `exclude` zawsze ma pierwszeństwo przed `include`, więc płótno zostawia go bez zmian.
- Diagram sekwencji bez `include`. Rysuje linię życia dla każdego uczestnika, którego wymieniają kroki, więc nowy element pojawia się dopiero, gdy wymieni go jakiś krok.

## Usuwanie kształtu z jednego widoku

Zaznacz jeden lub więcej kształtów i wybierz **Edit ▸ Remove from this view** albo kliknij je prawym przyciskiem i wybierz to polecenie z menu. Znikają tylko z tego widoku: elementy i ich linie zostają w pliku i w innych widokach. **Delete** usuwa kształt z całego pliku.

| Co sprowadza kształt do widoku         | Co zapisuje usunięcie                                 |
| -------------------------------------- | ----------------------------------------------------- |
| Jego nazwa w wierszu `include`         | Nazwa znika z wiersza                                 |
| Coś innego, na przykład `*` lub rodzaj | Jego nazwa trafia do `exclude`                        |
| Ostatnie nazwy w wierszu `include`     | Zostają w `include` i są zapisywane także w `exclude` |

```
view overview {
  include *
  exclude audit legacy   // removed on the canvas: `legacy` was added to the line
}
```

Wiersz `include` nigdy nie zostaje pusty, bo widok bez niego pokazuje wszystko. Dlatego ostatnie nazwy zostają w nim (dla kontenera tylko jego własna) i trafiają też do `exclude`, co daje pusty widok.

Rodzaj lub znacznik w `include` też zostaje. Gdy wszystko, co wybiera, było w tym, co usunięto, ostrzeżenie mówi, że teraz niczego nie dodaje.

### Kontenery i ich części

- To, co jest w kontenerze, znika razem z nim: `exclude shop` pomija `shop` i wszystkie jego części, także te, które dodasz do niego później.
- Usunięcie samej części zostawia kontener. Linia tej części jest wtedy rysowana do kontenera.
- W widoku jednego elementu (`view … of shop`) nazwa tego elementu usuwa tylko jego obrys. Usunięcie obrysu razem z zawartością wymienia każdą część.

### Co jeszcze znika z widoku

Znika też to, co widok mówi o kształcie:

- jego wiersze `pin`, `size` i `rotate`
- `pin`, który ustawia obok niego inny kształt
- trasy jego linii
- jego nazwa w `align` lub `order`
- notatki obok niego

Linie usuniętego kształtu podlegają takim zasadom:

- Linia rysowana [jako łączniki](../dsl/connectors.md) zostaje, dopóki jest jeden z jej końców, jako łącznik do tego, co widok pomija.
- Samej linii nie da się usunąć z widoku: jest rysowana zawsze, gdy są w nim oba jej końce.
- W diagramie sekwencji linia życia znika razem z komunikatami do niej i od niej. Scenariusz nadal ma te kroki, więc ostrzeżenie mówi, że ten widok je pomija.

## Przywracanie kształtu

Undo przywraca kształt na dawne miejsce. Później użyj list pod **View** w panelu Properties albo zmień tekst:

| Gdzie jest nazwa kształtu | Aby przywrócić kształt                                             |
| ------------------------- | ------------------------------------------------------------------ |
| W **Except** (`exclude`)  | Usuń ją stamtąd. To przywraca też jego części                      |
| Nie ma jej w **Except**   | Dodaj ją znów do **List** (`include`), razem z nazwami jego części |

Nazwa, która jest na obu listach, nie jest pokazywana, bo `exclude` ma pierwszeństwo. Podobnie część kontenera, który wymienia `exclude`: gdy `include` wymienia tę część, mówi o tym ostrzeżenie.

## Kolejność widoków

Lista widoków nad płótnem i **Diagram ▸ Views** wymieniają widoki w kolejności z tekstu. Pierwszy jest tym, na którym otwiera się diagram, i tym, który rysują wiersz poleceń, pakiet dla Pythona i Markdown, gdy nie podasz widoku. [Prezentowanie](panels.md#prezentacja) przechodzi przez widoki w tej kolejności, a plik draw.io ma w niej strony.

Aby zmienić tę kolejność, wybierz widok, a potem **Move “…” up** lub **Move “…” down** na dowolnej z tych list albo przeciągnij go myszą na miejsce na liście nad płótnem. Linia pokazuje, dokąd trafi. W VS Code oba polecenia są w **Switch View…** i w palecie poleceń.

Przesunięcie `people` w górę w tym tekście:

```diadraw
// Everything there is.
view all {
  include *
}

// Who uses the shop.
view people {
  include person
}
```

daje taki:

```diadraw
// Who uses the shop.
view people {
  include person
}

// Everything there is.
view all {
  include *
}
```

Idą z nim komentarze tuż nad widokiem. Pusty wiersz po komentarzu o całym pliku zostawia go na miejscu. Wszystko inne zostaje tam, gdzie jest, a każdy widok rysuje to, co przedtem.

[Scenariusz, którego nie rysuje żaden widok](../dsl/scenarios.md#scenariusz-którego-nie-rysuje-żaden-widok), dostaje widok, którego nie ma w tekście. Jest on na liście przed pozostałymi i tam zostaje, więc diagram otwiera się na nim, bez względu na to, który widok jest pierwszy w tekście. Aby dać mu miejsce wśród innych, napisz `view login of login { }` dla scenariusza `login`.

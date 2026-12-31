# Właściwości relacji na płótnie

Relacja to więcej niż strzałka z etykietą. Rodzaj wybiera notację, każdy koniec może mieć rolę i liczność, a znaczniki, klasyfikatory i właściwości mówią o niej jeszcze więcej:

```diadraw example
import "uml"

model {
  order = uml:class "Order"
  line = uml:class "OrderLine"
  order -[uml:associates]-> line
    source "order" multiplicity "1"
    target "lines" multiplicity "1..*" navigable
}

view main {
  include order line
  layout layered direction right spacing 150
}
```

Wszystko to możesz wpisać w tekście albo zaznaczyć linię na płótnie i wypełnić pola. [Panel Properties](panels.md#panel-properties) pokazuje wtedy relację. Jego tytułem jest etykieta linii, a gdy jej nie ma, linia w takim zapisie jak w tekście, na przykład `web -> db`.

Strona [Edycja właściwości na płótnie](element-properties.md) opisuje pola elementu oraz to, jak zmiana pola [jest zatwierdzana](element-properties.md#zatwierdzanie-zmian) i [trafia do tekstu](element-properties.md#co-dzieje-się-z-tekstem).

## Cztery sekcje

| Sekcja               | Zawartość                                                           | Na początku |
| -------------------- | ------------------------------------------------------------------- | ----------- |
| **General**          | Dwa końce, etykieta i strzałka                                      | Otwarta     |
| **Connection style** | Własny wygląd linii                                                 | Otwarta     |
| **Ends**             | Rola, liczność i znaki każdego końca                                | Zwinięta    |
| **Advanced**         | Rodzaj, nazwa, grupy, klasyfikatory, znaczniki, fakty i właściwości | Zwinięta    |

## Sekcja General

| Pole             | Co zapisuje            | Jak je wypełnić                                                                                                 |
| ---------------- | ---------------------- | --------------------------------------------------------------------------------------------------------------- |
| **From**, **To** | Nic                    | Pokazują oba końce. Aby zmienić któryś, [przeciągnij go](reconnecting-lines.md#jak-przełączyć-linię) na płótnie |
| **Label**        | Etykietę w cudzysłowie | Dowolny tekst. Shift+Enter zaczyna nowy wiersz. Gdy pole jest puste, linia nie ma etykiety                      |
| **Arrow**        | `->` lub `<->`         | **One way** albo **Both ways** z grotem na każdym końcu                                                         |

Wybór strzałki działa od razu. Zachowuje rodzaj linii, więc `->>` staje się `<-[async]->`, i wszystko inne, co jest przy linii.

Własny styl linii może ukrywać grot przy źródle, przez `startArrow none`. Mówi o tym wtedy uwaga pod **Arrow**, a jej przycisk **Use automatic marker** usuwa ten klucz.

## Sekcja Connection style

Pola w tej sekcji zapisują blok stylu, który wymienia linię. Opisuje je strona [Zakończenia i style linii](line-styles.md#wybieranie-ich-w-aplikacji).

Linia musi mieć nazwę, żeby mieć blok stylu. Nadanie stylu linii bez nazwy najpierw ją nazywa, tak jak DiaDraw nazywa linię, której potrzebuje trasa:

| Co ma linia                  | Jej nazwa                                     |
| ---------------------------- | --------------------------------------------- |
| Etykietę                     | Najwyżej cztery jej słowa: `writes_orders_to` |
| Brak etykiety                | Jej końce: `a_b`                              |
| Nazwę, która jest już zajęta | Ta sama nazwa z `2`, `3`, … na końcu          |

`route` linii używa nowej nazwy. Aby wybrać ją samodzielnie, wpisz najpierw własną w polu **Name**. Dopóki blok stylu wymienia linię, nie da się wyczyścić **Name**, a wiersz stanu mówi dlaczego.

## Sekcja Ends

Każdy koniec ma sześć pól. Oto pola źródła, a pola celu zapisują to samo w `target`.

| Pole                    | Co zapisuje                     | Jak je wypełnić                                                                 |
| ----------------------- | ------------------------------- | ------------------------------------------------------------------------------- |
| **Source role**         | `source "…"`                    | Rola, którą pełni źródło, na przykład `owner`                                   |
| **Source multiplicity** | `source multiplicity "…"`       | Tekst przy tym końcu, na przykład `1` lub `0..*`                                |
| **Source navigable**    | `navigable` lub `not navigable` | Wybierz jedno: otwarty grot, krzyżyk albo **unspecified**                       |
| **Source aggregation**  | `shared` lub `composite`        | Wybierz jedno: pusty lub wypełniony romb przy tym końcu albo **unspecified**    |
| **Source owned**        | `owned`                         | **owned (dot)** rysuje kropkę własności, a **unspecified** niczego nie zapisuje |
| **Source qualifiers**   | Jeden `qualifier "…"` w wierszu | Po jednym w wierszu, na przykład `id: UUID`                                     |

Wybór z listy działa od razu, a pozostałe pola zatwierdza się tak jak pola elementu. Pusta rola lub liczność zostawia ten koniec bez opisu.

Listy pokazują tylko to, co zapisuje sama linia, a nie to, co ustawia jej rodzaj. `uml:composes` ustawia przy źródle kompozycję, a **Source aggregation** nadal pokazuje **unspecified**. Ustawienie rodzaju może też dotyczyć własności końca, który pokazuje **unspecified**.

## Sekcja Advanced

**Advanced** zaczyna się od [gotowych stylów](styles-and-themes.md#gotowe-style), tak jak dla elementu.

| Pole                   | Co zapisuje                       | Jak je wypełnić                                                                                              |
| ---------------------- | --------------------------------- | ------------------------------------------------------------------------------------------------------------ |
| **Kind**               | Rodzaj w strzałce                 | `async`, `uml:inherits`, …, z listy pola. Gdy jest puste, linia nie ma rodzaju                               |
| **Name (optional id)** | `name =` przed linią              | Identyfikator, na przykład `checkout`. Gdy jest puste, pokazuje na szaro identyfikator wyprowadzony z końców |
| **In groups**          | `in …`                            | Pełne identyfikatory grup, do których należy linia, po przecinku                                             |
| **Classifiers**        | Po jednym `classifier "…"`        | [Plakietki](element-properties.md#plakietki-i-wiersze), na przykład `HTTPS` i `JSON`                         |
| **Tags**               | Po jednym `tag "…"`               | Plakietki, na przykład `async` i `legacy`                                                                    |
| **Facts**              | Po jednej klauzuli `name value`   | Po jednym w wierszu, fakty deklarowane przez rodzaj linii, na przykład `identifying true`                    |
| **Properties**         | Po jednym `prop "…" "…"` na klucz | Wiersz dla każdego klucza                                                                                    |

Podpowiedź pod **Facts** wymienia fakty rodzaju linii. `bpmn:association` podaje tam kierunek: `towards both`.

## Nadawanie relacji nazwy

**Name** to identyfikator relacji, jeśli go nadano, a gdy identyfikator jest wyprowadzony z końców, pole jest puste (zobacz [Relacje z nazwą](relationship-ids.md#relacje-z-nazwą)).

| Ty               | Tekst                             |
| ---------------- | --------------------------------- |
| Wpiszesz nazwę   | Przed linią pojawia się `name = ` |
| Wyczyścisz nazwę | Znika ono                         |

Linia pozostaje zaznaczona pod nowym identyfikatorem. Jej `route` używa nowej nazwy, a gdy nazwę wyczyścisz, końców linii, więc ręczne punkty zgięcia zostają. Nazwanie linii w

```
model {
  …
  web -> db "writes"
}

view main {
  route web -> db via 200, 80
}
```

`calls` zmienia dwa miejsca:

```
  calls = web -> db "writes"
  …
  route calls via 200, 80
```

Nadanie lub usunięcie nazwy może zmienić wyprowadzone identyfikatory innych linii między tymi samymi elementami, bo ich `#2`, `#3` liczą poprzednie linie bez nazwy. Żadna trasa ich nie używa, więc nic, co poprowadzono ręcznie, nie traci trasy.

### Nazwy, których nie można nadać

Gdy w polu jest nazwa, której nie można przyjąć, ma ono czerwoną obwódkę, a wiersz stanu mówi dlaczego.

| Czego nie można                                                                                                                                                   | Dlaczego                                           |
| ----------------------------------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------- |
| Nadać nazwy, która nie jest identyfikatorem albo którą ma już inna relacja                                                                                        | Nazwa to jedno słowo i wskazuje jedną linię        |
| Wyczyścić nazwy linii, którą widok prowadzi po trasie lub rysuje jako łączniki, gdy te same końce łączą też inne linie                                            | Trasa nie mogłaby powiedzieć, o którą linię chodzi |
| Wyczyścić nazwy takiej linii, gdy kończy się ona na linii nazwanej tak jak [element wewnątrz kontenera widoku](reconnecting-lines.md#gdy-tę-nazwę-ma-też-element) | Z tego samego powodu                               |
| Nadać linii takiej nazwy, gdy widok prowadzi po trasie lub łączy linię bez nazwy, która się na niej kończy                                                        | Najpierw nazwij tę drugą linię                     |
| Wyczyścić nazwy, gdy linię wymienia blok stylu                                                                                                                    | Linia zachowuje nazwę, dopóki ma styl              |

## Warto wiedzieć

| O czym                           | Co wiedzieć                                                                                                                             |
| -------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------- |
| Jedna linia naraz                | Gdy zaznaczono kilka rzeczy, panel mówi tylko, ile ich jest. Dwukrotne kliknięcie linii nadal otwiera jej etykietę do edycji na miejscu |
| `shape` i `description`          | Relacje je pomijają. Panel ich nie proponuje, a tekst pokazuje przy nich ostrzeżenie                                                    |
| Zmiana nazwy lub usunięcie linii | Jej własny blok stylu zmienia się lub znika razem z nią                                                                                 |
| Gdzie to działa                  | Aplikacja internetowa i aplikacja na komputer                                                                                           |

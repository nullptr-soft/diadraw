# Przegródki, końce i `on`

Wiersze w przegródkach elementu, to, co linia mówi o swoich końcach, i element, do którego jest przypięte zdarzenie brzegowe, to klauzule języka, więc edytor je sprawdza, podpowiada i przemianowuje to, co wskazują:

| Klauzula           | W       | Co oznacza                                                                         |
| ------------------ | ------- | ---------------------------------------------------------------------------------- |
| `<przegródka> "…"` | element | jeden wiersz przegródki, którą nazywa to słowo; może występować wielokrotnie       |
| `source …`         | relacja | jej koniec źródłowy: rola i fakty końca (zob. [Końce linii](#końce-linii))         |
| `target …`         | relacja | jej koniec docelowy, tak samo                                                      |
| `on <element>`     | element | element lub linia, do których ten jest przypięty, np. zadanie zdarzenia brzegowego |
| `in <grupa> …`     | oba     | grupy, do których należy, nie będąc w nich rysowany                                |

```
use "uml@^1"

model {
  order = uml:class "Order" classifier "entity"
    attribute "id: UUID"
    attribute "total: Money"
    method "place()"
    method "cancel()"
  first = uml:object "first: Order"
    slot "id = 42"
  paid = uml:state "Paid"
    behavior "entry / notify()"
  line = uml:class "OrderLine"
  order -[uml:associates]-> line
    source "order" multiplicity "1" composite qualifier "id: UUID"
    target "lines" multiplicity "1..*" navigable
}
```

## Przegródki

Rodzaj deklaruje przegródki, które rysują jego elementy, w kolejności, a słowo dodające wiersz do każdej z nich to nazwa przegródki. Rodzaje biblioteki `uml` deklarują te:

| Rodzaj            | Przegródki, w kolejności rysowania                                                                |
| ----------------- | ------------------------------------------------------------------------------------------------- |
| `uml:class`       | `parameter` (parametry szablonu, w przerywanej ramce w prawym górnym rogu), `attribute`, `method` |
| `uml:object`      | `slot`                                                                                            |
| `uml:interface`   | `attribute`, `method`                                                                             |
| `uml:datatype`    | `attribute`, `method`                                                                             |
| `uml:enumeration` | `literal`, `attribute`, `method`                                                                  |
| `uml:signal`      | `attribute`                                                                                       |
| `uml:stereotype`  | `attribute`                                                                                       |
| `uml:state`       | `behavior` (entry, do, exit i przejścia wewnętrzne)                                               |
| `uml:usecase`     | `extension`, z nagłówkiem „extension points”                                                      |

Rodzaj zadeklarowany w dokumencie deklaruje własne przez `compartment name` (zob. [własne rodzaje](styles-and-themes.md#własne-rodzaje)), po przegródkach rodzaju, na którym się opiera, a rodzaj z biblioteki przez `compartments` w manifeście (zob. [libraries.md](../libraries.md#rodzaje-elementów)):

```
kind requirement = process {
  compartment risk
  compartment verify
}

model {
  login = requirement "Log in" risk "high" verify "by test"
}
```

- Wiersze przegródki to wolny tekst, który DiaDraw rysuje, ale nie czyta. Wiersz nie jest celem relacji: część albo zagnieżdżony stan, z którym łączą się inne elementy, jest elementem podrzędnym.
- Klauzule mogą stać w osobnych wierszach po nagłówku deklaracji, jak wyżej. Wiersze każdej przegródki zachowują kolejność zapisu, a kolejność rodzaju jest kolejnością rysowania.
- Element jest rysowany jako prostokąt z przegródkami, gdy ma wiersz w którejś z nich albo gdy jego rodzaj rysuje ją nawet pustą: `uml:class`, `uml:datatype`, `uml:signal` i `uml:stereotype` zawsze pokazują przegródkę atrybutów, `uml:enumeration` swoje literały, a `uml:object` swoje sloty. `uml:state` zachowuje zaokrąglone rogi; `uml:interface` z operacjami jest prostokątem, a bez nich lizakiem.
- Słowo, dla którego rodzaj nie ma przegródki, jest błędem, który mówi, jakie przegródki rodzaj ma albo o którą klauzulę chodziło (`tech "Go"` w kontenerze: classifier?), a wiersz jest pomijany. Rdzeń zna rodzaje wbudowane, zadeklarowane w dokumencie i rodzaje bibliotek wbudowanych; bibliotekę na dysku sprawdzają aplikacje i `diadraw check`, które tak samo zgłaszają wiersze jej rodzajów jako błędy. Wiersze rodzaju, którego nikt nie zna, są zachowywane, po ostrzeżeniu o nieznanym rodzaju.
- Przegródka nie może nosić nazwy innej klauzuli (`classifier`, `shape`, `tag`, `description`, `style`, `prop`, `multiplicity`, `on`, `source`, `target`), faktu końca (`navigable`, `not`, `composite`, `shared`, `owned`, `qualifier`), słowa rozpoczynającego instrukcję (`group`, `use`, `model`, `view`, `theme`, `kind`), `compartment` ani klucza stylu elementu (`fill`, …, klucze wymienione w [Diagramy swobodne](freeform.md) oraz `abstract`, `interface`, `aspect`, `horizontal`, `whiteSpace`, `iconBackground`, `side`), bo każde z nich w osobnym wierszu czyta się jako ono samo. Rodzaj, który ponownie deklaruje przegródkę swojej bazy, dostaje ostrzeżenie.
- Relacja nie ma przegródek: słowo przegródki w relacji jest błędem.

## `on`

- `on` wskazuje element tak jak koniec linii: od najbliższego zakresu na zewnątrz, zadeklarowany wcześniej lub później, w tym samym wierszu co `on`. Mówi, do czego element należy, a nie gdzie jest rysowany: umieszcza go widok. Nie może wskazywać samego elementu, tego, co on zawiera, ani elementu, który z kolei jest przypięty do niego. Usunięcie elementu usuwa to, co jest do niego przypięte, a zmiana jego nazwy przepisuje `on`. Wiersze przegródek i `on` należą do elementów, a `source` i `target` do linii; zapisane przy niewłaściwym są błędem.
- Import z PlantUML zapisuje składniki klas jako wiersze `attribute` i `method` (składniki obiektu jako `slot`, wartości wyliczenia jako `literal`), liczności jako końce, a stereotypy jako klasyfikatory. Import z draw.io zapisuje wiersze ramki klasy (stosowej listy draw.io ze składnikiem UML, separatorem lub «słowem kluczowym» w nagłówku) tak samo, a eksport zapisuje je z powrotem jako wiersze. Składniki rodzaju bez przegródek (`class Dev <<device>> { … }`) są pomijane z uwagą. Ramka klasy draw.io ma dwie sekcje, więc eksport pomija pozostałe przegródki rodzaju (`parameter` klasy, `attribute` wyliczenia, `behavior` stanu). Import BPMN zapisuje `attachedToRef` zdarzenia brzegowego jako `on`, a eksport BPMN zapisuje `on` z powrotem jako `attachedToRef`.
- `in` opisuje [Przynależność do grup: `in`](ports-and-groups.md#przynależność-do-grup-in).
- Klucze właściwości, które te klauzule zastępują (`uml.attributes`, `uml.methods`, `uml.sourceMultiplicity`, `uml.targetMultiplicity`, `bpmn.attachedTo` i `bpmn.attachedToRef`), są błędami, które pokazują klauzulę do zapisania.
- Podobnie klucze BPMN, które zastępują rodzaje i fakty biblioteki bpmn (`bpmn.type`, `bpmn.loop`, `bpmn.loopType`, `bpmn.eventDefinitions`, `bpmn.parallelMultiple`, `bpmn.isInterrupting`, `bpmn.cancelActivity`, `bpmn.isForCompensation`, `bpmn.triggeredByEvent`, `bpmn.instantiate`, `bpmn.eventGatewayType`, `bpmn.isCollection`, `bpmn.initiatingParticipantRef`, `bpmn.default`, a na linii `bpmn.isDefault`, `bpmn.condition`, `bpmn.associationDirection`): każdy błąd pokazuje, co zapisać (`loop parallel`, `trigger timer`, `default true`, `condition "approved"`). `bpmn.condition` zdarzenia warunkowego pozostaje właściwością: to jest to, co nazywa wyzwalacz zdarzenia. Przy rodzaju biblioteki bpmn, który nie ma takiego faktu, błąd mówi, by usunąć klucz, z wyjątkiem `bpmn.triggeredByEvent "true"` podprocesu ad hoc lub transakcji, atrybutu BPMN, którego nie przechowuje żaden fakt: zachowuje się go jako `prop "bpmn.attr.triggeredByEvent"`, tak jak robi to import BPMN. Zachowany `bpmn.attr.<name>` to ten sam błąd tam, gdzie fakt rodzaju mówi ten atrybut przy jego typie BPMN (`isInterrupting` zdarzenia początkowego, `default` bramki, `associationDirection` asocjacji), aby fakt miał jeden zapis, oraz błąd tam, gdzie eksport sam zapisuje atrybut: z właściwości, którą pokazuje błąd (`id` przy każdym elemencie, `processRef` puli, `calledElement` czynności wywołania, `dataObjectRef` odwołania do obiektu danych, `messageRef` przepływu komunikatów, chyba że mówi go jego fakt `message`), albo z samego elementu (`name`, który błąd pokazuje jako nazwę lub etykietę linii, `sourceRef` i `targetRef` linii, `categoryValueRef` grupy, także jako `prop "bpmn.<name>"`). `prop "bpmn.messageRef"` przepływu komunikatów obok jego faktu `message` to także błąd. Atrybut schematu BPMN (`implementation`, `messageRef`, `startQuantity`…), który eksport zapisuje z powrotem z `prop "bpmn.<name>"`, ma tylko ten zapis, tak jak zapisuje go import (`prop "bpmn.messageRef"` zadania wysłania), a jego `bpmn.attr.<name>` to błąd, który go pokazuje. Atrybut dostawcy, atrybut o wycofanym kluczu i atrybut, który eksport czyta do czegoś innego (`messageRef` zdarzenia, należący do definicji komunikatu; `isExecutable`, należący do procesu puli), pozostają `bpmn.attr.<name>`, tak jak zachowuje je import. Asocjacja danych nie ma w BPMN nazwy, więc jej etykieta nie jest zapisywana. Te zasady obowiązują też elementy rodzajów spoza bibliotek, według typu BPMN, który nadaje im eksport (`group` i rodzaj na nim zadeklarowany to grupa), bez zasad faktów. Typ zwykłej linii wynika przy eksporcie z jej końców, więc jej `name` w obu zapisach jest tylko usuwany. `prop "bpmn.isExecutable"` bez przedrostka poza pulą oraz `prop "bpmn.messageRef"` zdarzenia bez wyzwalacza komunikatu to błędy, które pokazują zachowany zapis (wyzwalacz komunikatu to `trigger message` albo `trigger multiple` lub `parallelmultiple`, którego `bpmn.triggers` wymienia message lub nic), albo `trigger message` dla zdarzenia rodzaju bpmn, które nie zapisuje wyzwalacza.

## Linie na liniach

Linię, która ma nazwę, można wskazać tam, gdzie wskazuje się element: w `on` elementu i jako koniec innej linii. Klasa asocjacyjna UML i notatka o linii siedzą `on` niej, a zależność może się na niej kończyć:

```
use "uml@^1"

model {
  student = uml:class "Student"
  course = uml:class "Course"
  enrol = student -[uml:associates]-> course "enrols in"
  enrolment = uml:class "Enrolment" on enrol
    attribute "grade: Grade"
  rule = note "Closes at week 3" on enrol
  audit = uml:class "Audit"
  audit -[uml:depends]-> enrol
}
```

- Wskazać można tylko linię zadeklarowaną z nazwą (`enrol = …`), i tylko tą nazwą: linia zadeklarowana w bloku elementu to nadal `enrol`, bez ścieżki bloku. Linia bez nazwy nie ma czego zapisać, więc najpierw ją nazwij. Nazwa elementu ma pierwszeństwo przed taką samą nazwą linii. Linia może być zadeklarowana przed tym, co ją wskazuje, albo po nim.
- To, co jest `on` linii, jest rysowane z przerywanym łącznikiem od swojej krawędzi do środka linii, tak jak UML rysuje klasę asocjacyjną i kotwicę notatki. Linia, która kończy się na linii, jest prowadzona do jej środka jako osobna linia, z grotem. Notatkę o linii zapisuje się więc `on` niej.
- Linia nie może kończyć się na sobie ani na linii, która z kolei kończy się na niej.
- Widok rysuje łącznik albo linię na linii, gdy pokazuje tę linię i drugi koniec.
- Usunięcie linii usuwa linie, które się na niej kończą, tak jak usunięcie elementu usuwa linie, które go dotykają. Element na niej zostaje, na niczym. Element `on` elementu (zdarzenie brzegowe) należy do niego i znika razem z nim, ale klasa czy notatka na linii ma własne składniki i tekst, których usunięcie linii nie powinno zabierać. Zmiana nazwy linii przepisuje to, co ją wskazuje, a linia, którą coś wskazuje, zachowuje nazwę.
- Import z draw.io czyta pierwszą przerywaną krawędź bez strzałek i etykiety od kształtu do krawędzi jako `on`, a każdą inną krawędź, której końcem jest krawędź, jako linię na tej linii. Eksport zapisuje oba z powrotem jako krawędzie.

## Końce linii

`source` i `target` mówią, co linia mówi o każdym ze swoich końców, tak jak UML mówi o końcach asocjacji. Po słowie kluczowym stoi opcjonalna rola, a potem fakty końca, w dowolnej kolejności, wszystkie w wierszu słowa kluczowego:

| Fakt               | Mówi                                                                       | Rysunek                                           |
| ------------------ | -------------------------------------------------------------------------- | ------------------------------------------------- |
| `"rola"`           | rolę, jaką gra element na tym końcu, zaraz po słowie kluczowym             | obok końca                                        |
| `multiplicity "…"` | ile ich jest na tym końcu: `1`, `0..1`, `1..*`                             | obok końca, naprzeciw; kurza stopka na linii `er` |
| `navigable`        | drugi koniec sięga tego                                                    | otwarty grot                                      |
| `not navigable`    | nie sięga                                                                  | krzyżyk                                           |
| `composite`        | element na tym końcu to całość, do której należą części na drugim końcu    | wypełniony romb                                   |
| `shared`           | element na tym końcu trzyma drugi, który żyje sam                          | pusty romb                                        |
| `owned`            | koniec należy do elementu na drugim końcu                                  | kropka                                            |
| `qualifier "…"`    | klucz, który wybiera element na drugim końcu; może występować wielokrotnie | prostokąt przy elemencie końca                    |

- `composite` i `shared` stoją przy końcu całości, gdzie rysowany jest romb, a kwalifikator przy końcu, przy którego elemencie rysowany jest jego prostokąt. Tekst mówi to, co widzi czytelnik; import lub eksport dla narzędzia UML, którego metamodel trzyma agregację na drugim końcu, to tłumaczy.
- Romb, grot lub krzyżyk końca należy do wyglądu linii, tak jak rysunek jej rodzaju: leży nad wyglądem rodzaju i motywem, a pod blokami stylu, które nazywają linię, więc `style pay { startArrow none }` nadal go usuwa. Koniec, który nie mówi nic o nawigowalności ani agregacji, zachowuje grot z wyglądu linii.
- Koniec pisze się raz, ze wszystkimi faktami. Fakt podany dwa razy to ostrzeżenie, tak samo jak koniec, który nic nie mówi, albo pusty tekst (`multiplicity ""`); `composite` razem z `shared` albo `navigable` razem z `not navigable` to błąd. Za każdym razem wygrywa ostatni.
- Urwany fakt (`multiplicity` bez tekstu, `not` bez `navigable`), błędnie napisany, rola zapisana po faktach albo fakt bez swojego końca (`a -> b composite`) to błąd, który pokazuje, co napisać.
- `navigable` ma dwie pisownie, bo koniec ma trzy stany: nic nie mówi (decyduje wygląd linii), jest nawigowalny (grot) albo nie jest (krzyżyk). `not navigable` to słowo samego UML na trzeci, a `not` nie przyjmuje niczego innego.
- Fakty kończą się z wierszem słowa kluczowego, więc następny wiersz zawsze zaczyna własną klauzulę lub instrukcję. `source` i `target` są gdzie indziej nazwami: w osobnym wierszu, a po nich `=`, `.` lub strzałka, zaczynają deklarację lub linię (`source = queue "In"`, `target -> db`).
- `uml:associates` z biblioteki uml to asocjacja, rysowana jako zwykła linia. `uml:composes` i `uml:aggregates` to asocjacje, których koniec źródłowy jest z góry ustawiony na `composite` lub `shared`: `a -[uml:composes]-> b` mówi to samo, co `a -[uml:associates]-> b source composite`. Własne fakty linii mają pierwszeństwo przed faktami jej rodzaju, z ostrzeżeniem, gdy któryś przeczy rodzajowi wbudowanej biblioteki (`-[uml:composes]-> … source shared`), a biblioteka podaje końce ustawione przez swoje rodzaje w polu `ends` manifestu (zob. [biblioteki](../libraries.md#the-manifest)).
- `<->` rysuje grot na każdym końcu i nic nie mówi o końcach; na asocjacji `navigable` mówi, którego końca sięga drugi.
- `print` zapisuje każdy koniec, który coś mówi, w osobnym wierszu pod nagłówkiem linii, a jego fakty w kolejności z tabeli.
- Stare `multiplicity "src" "tgt"` przy linii jest błędem, który pokazuje końce do zapisania (`source multiplicity "1" target multiplicity "*"`); jego wartości są nadal czytane, więc rysunek zostaje, dopóki plik nie zostanie poprawiony. Koniec zmieniony w inspektorze zapisuje oba końce na jego miejscu.
- Import z draw.io czyta linię jako `uml:associates` z końcami, gdy ma romb lub krzyżyk na końcu albo liczność w etykiecie przy jednym z końców i żadnego grotu poza otwartym (numerowane kroki na strzałkach schematu blokowego zostają etykietami). Wypełniony romb to `composite`, pusty `shared`, krzyżyk `not navigable`, otwarty grot `navigable`, a etykieta przy końcu, także własna etykieta linii, tak jak umieszczają ją szablony UML draw.io, to jego liczność, a w przeciwnym razie jego rola. Groty, które czytają końce, mówią wtedy końce, więc własny styl linii zachowuje tylko te, których nie czyta żaden koniec (np. klasyczny, wypisany tam, gdzie draw.io rysuje go domyślnie). Koniec, który później mówi o nawigowalności lub agregacji tam, gdzie ten styl wciąż ustawia inny grot lub wypełnienie, daje ostrzeżenie, bo własny styl linii wygrywa. Eksport do draw.io zapisuje końce z powrotem jako groty, ponad stylem draw.io zaimportowanej linii, i jako etykiety przy końcach.
- Import z PlantUML czyta asocjacje diagramu klas tak samo: `*--`, `o--`, `x--` oraz `-->` i `--` między prostokątami klas (klasami, obiektami, typami danych, wyliczeniami, sygnałami i stereotypami) albo z licznością to `uml:associates` z końcami.
- Na stronie z paletą Entity Relation z draw.io import czyta zamiast tego kurze łapki (`ERmandOne`, `ERone`, `ERzeroToOne`, `ERoneToMany`, `ERzeroToMany`, `ERmany`) i etykiety Chena przy końcach (`1`, `N`, `M`, `(1,1)`) jako liczności linii `er:relates` i `er:participates` (zob. [biblioteki](../libraries.md#biblioteki-wbudowane)); eksport nie zapisuje etykiety dla liczności, którą jej kurza łapka już rysuje, i na nowo rysuje kurzą łapkę końca zmienionego od tamtej pory.

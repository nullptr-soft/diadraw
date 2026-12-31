# Reguły leksykalne i gramatyka

## Wiersze i instrukcje

DiaDraw czyta tekst wierszami: o tym, gdzie kończy się instrukcja, decydują wiersze, nigdy słowa, które następują dalej. Wiersz czyta się tak samo bez względu na to, co jest wokół niego, czy napisane ręcznie, czy przez płótno.

W tej części mowa o wierszach tekstu; linie to relacje, które rysuje płótno. [Wiersze i instrukcje](lines.md) objaśniają każdą regułę przykładami i pokazują błędy, które daje.

| Reguła | W skrócie                                                                                         |
| ------ | ------------------------------------------------------------------------------------------------- |
| 1      | Instrukcja kończy się ze swoim wierszem                                                           |
| 2      | Wiersz wcięty głębiej niż ten, w którym zaczyna się instrukcja, jest jej dalszym ciągiem          |
| 3      | `{` otwiera blok, którego wiersze są osobnymi instrukcjami                                        |
| 4      | Wiersz mieści jedną instrukcję                                                                    |
| 5      | Ciąg blokowy to jeden ciąg                                                                        |
| 6      | Lista nazw, fakty końca linii, krok zakończony nazwą i nazwa po `on` kończą się ze swoim wierszem |

### 1. Instrukcja kończy się ze swoim wierszem

Pusty wiersz albo wiersz z samymi komentarzami nie jest instrukcją i żadnej nie kończy.

### 2. Głębszy wiersz ciągnie instrukcję dalej

Wiersz wcięty głębiej niż ten, w którym zaczyna się instrukcja, jest jej dalszym ciągiem. Każdy inny wiersz zaczyna własną instrukcję.

```
loan -[uml:associates]-> item "of"
  source multiplicity "0..*" qualifier "copy: Int"
  target navigable
order = uml:class "Order"
  attribute "id: UUID"
```

Tabulator i spacja liczą się po jednej kolumnie, więc tabulator, który edytor rysuje szerzej niż dwie spacje, to nadal jedna kolumna. Używaj we wcięciach jednego albo drugiego: błąd dotyczący wcięcia mówi, gdy wiersze, które porównuje, je mieszają.

Te wiersze w złym miejscu dają błąd, który mówi, jak je poprawić:

| Zapis                                                                                              | Błąd każe                            |
| -------------------------------------------------------------------------------------------------- | ------------------------------------ |
| Klauzula deklaracji lub relacji napisana pod nią bez wcięcia, przez co staje się osobną instrukcją | Dodać jej wcięcie                    |
| Wiersz wcięty pod instrukcją, który nie jest jej dalszym ciągiem                                   | Napisać go z wcięciem tej instrukcji |

### 3. Bloki

`{` otwiera blok. Wiersze bloku aż do pasującego `}` są osobnymi instrukcjami, bez względu na wcięcie.

| `{` stoi                     | Co robi                                                                                                                 |
| ---------------------------- | ----------------------------------------------------------------------------------------------------------------------- |
| W wierszu swojej instrukcji  | Otwiera blok tej instrukcji                                                                                             |
| Na początku osobnego wiersza | Ciągnie instrukcję powyżej, przy dowolnym wcięciu. Płótno zapisuje go tak, gdy wiersz instrukcji kończy się komentarzem |

Instrukcja napisana po `{` w tym samym wierszu kończy się z tym wierszem (`model { a = person }`), chyba że następny wiersz zaczyna się od `{`. Wiersz wcięty pod nią jest osobną instrukcją.

Bloki można zagnieżdżać najwyżej na 500 poziomów, licząc blok `model`. Głębszy to błąd, a jego zawartość jest pomijana. Zmiana na płótnie, która zagnieździłaby blok głębiej, jest odrzucana.

### 4. Jedna instrukcja w wierszu

Wiersz mieści jedną instrukcję. Druga instrukcja w tym samym wierszu to błąd. Jedynym wyjątkiem jest wygląd: jego wpisy to pary `key value`, więc kilka może stać w jednym wierszu (`style tag "x" { fill "#ffffff" dashed true }`).

Wygląd to blok `style` lub `kind`, `{ … }` dekoracji albo wpisy bloku `theme`. Reguły `style` motywu są instrukcjami, po jednej w wierszu.

### 5. Ciąg blokowy to jeden ciąg

Ciąg blokowy zapisuje się jako `"""` … `"""`. Wiersze wewnątrz niego nie są wierszami instrukcji.

### 6. Co kończy się ze swoim wierszem

Wewnątrz instrukcji te jej części kończą się ze swoim wierszem. Wiersz, który ciągnie instrukcję dalej, zaczyna następną klauzulę. [Co kończy się ze swoim wierszem](line-ends.md) pokazuje przykłady, błędy i to, co robi `over`, gdy w jego wierszu nie ma nazwy.

| Co kończy się ze swoim wierszem | Które                                                                                  |
| ------------------------------- | -------------------------------------------------------------------------------------- |
| Lista nazw                      | Ta po `include`, `exclude`, `align`, `order`, `around`, `over` lub `in`                |
| Fakty końca linii               | Te po `source` lub `target`                                                            |
| Krok zakończony nazwą           | `activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to`, `… before …` |
| Nazwa                           | Ta po `on`                                                                             |

Każde słowo po `include` lub `exclude` w tym samym wierszu jest nazwą albo selektorem `tag "…"`, który [łączy się z nazwą przed nim](views-and-scenarios.md#widoki-i-selektory).

Dlatego `include api layout web` wymienia trzy elementy, jeśli model ma element `layout`. Jeśli go nie ma, błąd o nieznanej nazwie mówi, żeby zacząć `layout` w osobnym wierszu.

Pozostałe listy kończą się też na własnych słowach w tym samym wierszu:

| Lista po | Kończy się na                                                                                    |
| -------- | ------------------------------------------------------------------------------------------------ |
| `align`  | `horizontally` lub `vertically`                                                                  |
| `around` | `style`, [usuniętym zapisie](keywords.md#usunięte-zapisy) czytanym tylko ze względu na jego błąd |
| `in`     | Słowie następnej klauzuli                                                                        |

### Formatowanie

[Format source](../guide/formatting.md), w VS Code Format Document, nigdy nie przenosi wiersza z jednej instrukcji do innej.

| Wiersz                                        | Jego wcięcie                                                                   |
| --------------------------------------------- | ------------------------------------------------------------------------------ |
| Ciągnie instrukcję dalej                      | O krok głębiej niż instrukcja                                                  |
| Ciągnie instrukcję dalej i zaczyna się od `{` | Takie jak instrukcji                                                           |
| Jest komentarzem w osobnym wierszu            | Takie jak instrukcji z wiersza poniżej, a przed `}` takie jak instrukcji bloku |

## Reguły leksykalne

| W tekście           | Reguła                                                                                                                                       |
| ------------------- | -------------------------------------------------------------------------------------------------------------------------------------------- |
| Spacje i tabulatory | Wewnątrz wiersza rozdzielają słowa i poza tym nic nie znaczą, z wyjątkiem spacji przed nazwą z `.` na początku                               |
| Podziały wierszy    | Podlegają, razem z wcięciem na początku wiersza, [regułom wierszy](#wiersze-i-instrukcje)                                                    |
| Komentarze          | `// to end of line` i `/* block */`. Oba są zachowane w drzewie składni                                                                      |
| Identyfikatory      | `[A-Za-z_][A-Za-z0-9_]*`. Do zagnieżdżonych elementów odwołujesz się przez kropki: `shop.web`                                                |
| Ciągi               | W podwójnym cudzysłowie, z sekwencjami `\` (`\n` to podział wiersza), w jednym wierszu. [Ciąg blokowy](#ciągi-blokowe) zajmuje kilka wierszy |
| Liczby              | `-?digits(.digits)?`                                                                                                                         |
| Słowa kluczowe      | [Kontekstowe](#kontekstowe-słowa-kluczowe): słowa kluczowe tam, gdzie gramatyka ich oczekuje, a zwykłe nazwy gdzie indziej                   |

`.` przed nazwą każe czytać ją od najwyższego poziomu, gdziekolwiek stoi: `.db` (zobacz [Odwołania](references-and-diagnostics.md#od-najwyższego-poziomu)). Dlatego spacja ma tam znaczenie: `g.db` to jedna nazwa, a `g .db` dwie, z których druga jest czytana od najwyższego poziomu.

### Ciągi blokowe

**Ciąg blokowy** zajmuje kilka wierszy: otwiera go `"""`, a kończy następne `"""`, z tymi samymi sekwencjami. Jego tekst można wciąć razem z instrukcją wokół:

| Część ciągu blokowego                | Co się z nią dzieje        |
| ------------------------------------ | -------------------------- |
| Koniec wiersza po otwierającym `"""` | Znika, gdy jest pusty      |
| Wiersz zamykającego `"""`            | Znika, gdy jest pusty      |
| Wcięcie wspólne dla wierszy tekstu   | Znika                      |
| Puste wiersze wewnątrz               | Zostają jako puste wiersze |

```
db = container "Orders DB" description """
  Orders and their lines.

  Archived after two years.
"""
```

Ciągu blokowego można użyć wszędzie tam, gdzie zwykłego. `diadraw format` zapisuje `description` w kilku wierszach jako ciąg blokowy, a każdy inny ciąg z `\n`.

### Kontekstowe słowa kluczowe

Słowa kluczowe zależą od kontekstu: słowa z listy [Słowa kluczowe](keywords.md) są nimi tam, gdzie gramatyka ich oczekuje, a gdzie indziej są zwykłymi nazwami (`layout = container "Layout"` jest poprawne).

Usunięte słowa są czytane tylko po to, by zgłosić, co napisać zamiast nich. Należą do nich:

| Usunięte                                      | Czytane tylko po to, by podać  |
| --------------------------------------------- | ------------------------------ |
| Klauzula `port` i jej `north south east west` | Dziecko, które trzeba napisać  |
| `use`                                         | `import`, który trzeba napisać |

Lista nazw kończy się ze swoim wierszem, a wiersz mieści jedną instrukcję. Dlatego każde słowo listy jest nazwą, z wyjątkiem słowa, które ją kończy: `include layout web` wymienia elementy `layout` i `web`.

Chodzi o listy po `include`, `exclude`, `align`, `order`, `around`, `over` i `in` oraz po `pin`, gdy jego wiersz kończy się na `first` lub `last`.

Listę kończy oś po `align`, `first` lub `last` po `pin` albo słowo klauzuli po `in` lub `around`.

Lista po `include` lub `exclude` przyjmuje też `*`, `**` i selektory `tag "…"`, a lista po `align` oraz w `pin … first` lub `last` selektory `tag "…"`.

Słowo, które zaczyna klauzulę, jest klauzulą wszędzie tam, gdzie instrukcja ciągnie się dalej. Dotyczy to `source`, `target`, `on`, `in` i faktów końca linii:

| Wiersz                    | Czyta je jako                 |
| ------------------------- | ----------------------------- |
| Ciągnie deklarację dalej  | Klauzule, zawsze              |
| Zaczyna osobną instrukcję | Nazwy, jak w `source = queue` |

## Gramatyka (nieformalnie)

```
Document     := (Use | Import | ThemeDef | Theme | KindDef | StyleBlock | ModelBlock | ViewBlock)*

Import       := "import" String ("as" Name)?       // a library (docs/libraries.md), or a file
                                                   // when String ends in .draw (no "as"), see below
Use          := "use" String ("as" Name)?          // removed: read only for the error that
                                                   // shows the import to write

Theme        := "theme" QName
ThemeDef     := "theme" Name ("extends" QName)? "{" (Name Value | StyleBlock)* "}"   // "node" Name
                                                   // "{" … "}": removed, read for its error
KindDef      := "kind" Name ("=" Kind)? "{" ("shape" QName | Compartment | Name Value)* "}"
Compartment  := "compartment" Name Label? ("{" CompartmentOption* "}")?   // Label is its title
CompartmentOption := "keepEmpty" ("true" | "false") | "placement" "corner"
StyleBlock   := "style" StyleSelector Look
Look         := "{" (Name (String | Number | Ident | QName))* "}"
StyleSelector:= ("*" | "relationship" | Kind | QName) ("tag" String)? | "tag" String   // QName: an element

ModelBlock   := "model" Label? ("description" String)* ModelBody   // the model's title and description
ModelBody    := "{" ModelItem* "}"
ModelItem    := ElementDecl | Relationship | Scenario | Group

ElementDecl  := Name "=" Kind Label? Property* ModelBody?
Kind         := Ident | Alias ":" Ident               // built in, declared, or a library's kind
Relationship := (Name "=")? QName Arrow QName Label? Property*
Arrow        := "->" | "<->" (both ends) | "->>" (async) | "-[" Kind "]->" | "<-[" Kind "]->"
Scenario     := Name "=" "scenario" Label? SeqBody?
Group        := "group" Label ModelBody
Property     := "classifier" String               // repeats, as tag does
              | "shape" QName                      // removed: read only for the error that shows
                                                   // the style block to write
              | "tag" String
              | "description" String
              | "style" String                     // removed, as shape is
              | "prop" String String               // repeatable
              | Name String                        // a line of the compartment Name, which the kind
                                                   // declares (attribute, method, slot …); repeats
              | "on" QName                         // the element this one is attached to
              | "in" QName+                        // the groups this one belongs to; after
                                                   // the facts, as it takes the names after it
              | End                                // on a line: what it says about one end
              | Name (String | QName)              // a fact its library kind declares; see below.
                                                   // Name String is the kind's fact of that
                                                   // name, else its compartment's line, else a
                                                   // fact (see Kind facts)
End          := ("source" | "target") String? EndFact*   // all on the keyword's line
EndFact      := "multiplicity" String | "navigable" | "not" "navigable" | "composite" | "shared"
              | "owned" | "qualifier" String          // qualifier repeats

ViewBlock    := "view" Name ("of" QName)? "{" ViewItem* "}"   // QName: an element or a scenario
ViewItem     := "include" Selector+
              | "exclude" Selector+
              | "layout" Algorithm ("direction" Dir | "spacing" Number)*
              | "layout" "of" QName "direction" Dir    // a container's children, in a layered view
              | "pin" QName (Placement QName | "at" Coord Size?)
              | "pin" Listed+ ("first" | "last")   // the word ends the line
              | "route" Line ("via" Coord+)? ("from" Coord)? ("to" Coord)?
              | "size" QName Coord                 // width, height in this view
              | "rotate" QName Number              // degrees, clockwise
              | "connector" String Line            // the line drawn as connectors labelled so
              | "align" (TagSelector | Listed Listed+) ("horizontally" | "vertically")?  // none: across the flow
              | "order" QName QName+
              | "autonumber"                       // in a scenario's view: number the messages
              | "theme" QName
              | "notation" QName                   // a library's notation, alias:name
              | ("note" | "text") Name? String Anchor? Size? Look?
              | "box" Name? String? ("around" QName+ | "at" Coord Size) Look?
              | "legend" Name? Anchor? Size? Look?  // a key to what the view draws
              | (Name "=")? QName "->" QName Look?  // a line from a decoration
Selector     := "*" | "**" | QName | TagSelector  // an element or a kind
TagSelector  := QName? "tag" String               // a kind and a tag, or a tag
Listed       := QName | TagSelector               // an element, not a kind
Line         := QName | QName Arrow QName ("#" Number)?  // name, or ends
Algorithm    := Name                               // layered (default), tree, grid, radial, force, fixed, sequence
Dir          := "right" | "left" | "down" | "up"
Placement    := "below" | "above" | "left" "of" | "right" "of"
Coord        := Number "," Number
Anchor       := Placement QName | "at" Coord
Size         := "size" Coord                       // width, height

SeqBody      := "{" SeqItem* "}"
SeqItem      := (Name "=")? End MessageArrow "new"? End Label?
              | ("activate" | "deactivate" | "destroy") QName
              | "note" Label ("over" QName+ | ("left" | "right") "of" QName)
              | "divider" Label?
              | "delay" Label?
              | "ref" Label "over" QName+
              | "continuation" Label "over" QName+
              | "invariant" Label "over" QName
              | "coregion" "over" QName SeqBody
              | "time" Label "at" Name
              | "duration" Label "from" Name "to" Name
              | Name "before" Name
              | FrameKind Label? SeqBody ("else" Label? SeqBody)*
End          := QName | "lost" | "found" | "[" | "]"
MessageArrow := "->" (call) | "->>" (async) | "-->" (reply)
FrameKind    := "alt" | "opt" | "loop" | "par" | "critical" | "break" | "group"
              | "seq" | "strict" | "neg" | "assert" | "ignore" | "consider"

Label        := String
QName        := Name ("." Name)* | Alias ":" Name    // an element's id, or a library's name
```

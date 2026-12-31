# Die Bibliothek uml

`import "uml"` gibt dir die Arten von Elementen und Beziehungen von UML, mit ihrer Notation. Version 1.1.0 hat 55 Arten von Elementen, 25 Arten von Beziehungen und eine Notation.

```diadraw example
import "uml"

model {
  item = uml:class "Item"
  book = uml:class "Book"
  library = uml:class "Library"
  loans = uml:interface "Loans"
  desk = uml:component "Desk"
  book -[uml:inherits]-> item
  library -[uml:composes]-> item "catalogue"
  library -[uml:provides]-> loans
  desk -[uml:requires]-> loans
  desk -[uml:imports]-> library
}

view classes {
  include *
}
```

## Alle Arten

[Alle Arten der Bibliothek uml](../../assets/builtin/uml/diadraw-library.json)

### Alle Arten von Linien

[Alle Arten von Linien der Bibliothek uml](../../assets/builtin/uml/diadraw-library.json#relationships)

## Elementarten

Die Arten stehen in acht Gruppen, unter denen die Apps sie auflisten:

| Gruppe          | Arten | Zum Beispiel                                     |
| --------------- | ----- | ------------------------------------------------ |
| Klassifikatoren | 11    | `class`, `interface`, `enumeration`, `component` |
| Anwendungsfälle | 2     | `usecase`, `actor`                               |
| Zustände        | 8     | `state`, `region`, `deephistory`, `junction`     |
| Kontrollknoten  | 7     | `initial`, `final`, `fork`, `decision`           |
| Pakete          | 4     | `package`, `model`, `profile`, `stereotype`      |
| Anmerkungen     | 3     | `comment`, `constraint`, `generalizationset`     |
| Deployment      | 5     | `node`, `device`, `artifact`                     |
| Aktivitäten     | 15    | `action`, `acceptevent`, `inputpin`, `partition` |

Die Sprachreferenz führt jeden Namen auf, mit den Kontrollknoten bei Zustandsautomaten und Aktivitäten ([Arten der eingebauten Bibliotheken](../dsl/built-in-library-kinds.md#uml)). Sie sagt auch, wie jede Art gezeichnet wird ([Was die eingebauten Bibliotheken zeichnen](../dsl/library-drawings.md#uml)).

## Was die Arten angeben

Keine Art dieser Bibliothek hat einen Fakt. Neben dem Aussehen gibt der Eintrag einer Art an:

| Schlüssel      | Arten | Was er angibt                                                                                       |
| -------------- | ----- | --------------------------------------------------------------------------------------------------- |
| `compartments` | 10    | Die Zeilen einer Klasse, eines Objekts, einer Aufzählung, einer Komponente und sechs weiterer Arten |
| `stereotype`   | 10    | Das Schlüsselwort über dem Namen: «enumeration», «device», «artifact»                               |
| `hideName`     | 12    | Kein Name an einem kleinen Symbol wie `initial`, `fork` und `junction`                              |
| `kind`         | 4     | `entrypoint`, `exitpoint`, `inputpin` und `outputpin` bauen auf `port` auf                          |
| `canContain`   | 27    | `false`: Eine Aktion, ein Kommentar oder ein Anwendungsfall enthält kein anderes Element            |

Drei Kapitel beschreiben diese Schlüssel:

- [Arten im Manifest](kinds.md): `kind`.
- [Name, Beschriftung und Abschnitte einer Art](kind-text.md): `compartments`, `stereotype` und `hideName`.
- [Was die Elemente einer Art enthalten können](kind-contents.md): `canContain`.

## Beziehungsarten

Eine Linie nennt ihre Art in eckigen Klammern: `book -[uml:inherits]-> item`. Die Strukturlinien:

| Art          | Gezeichnet als                                                                                          |
| ------------ | ------------------------------------------------------------------------------------------------------- |
| `inherits`   | Ein leeres Dreieck am Ziel                                                                              |
| `realizes`   | Eine gestrichelte Linie mit einem leeren Dreieck                                                        |
| `associates` | Eine einfache Linie. Jedes Ende kann seine Rolle, seine Multiplizität und seine Navigierbarkeit angeben |
| `composes`   | Eine Assoziation mit einer gefüllten Raute an der Quelle, dem Ganzen                                    |
| `aggregates` | Eine Assoziation mit einer leeren Raute an der Quelle                                                   |
| `connects`   | Eine einfache Linie zwischen zwei Teilen oder Ports                                                     |
| `provides`   | Eine einfache Linie zur Kugel der Schnittstelle                                                         |
| `requires`   | Eine einfache Linie zur Buchse der Schnittstelle                                                        |
| `extension`  | Ein gefülltes Dreieck am Ziel, von einem Stereotyp zu seiner Metaklasse                                 |

Zu einer Schnittstelle, die als Kasten gezeichnet ist, ist `provides` eine gestrichelte Linie mit einem leeren Dreieck und `requires` eine gestrichelte Linie mit einer offenen Pfeilspitze.

Die Abhängigkeiten sind gestrichelt, mit einer offenen Pfeilspitze. Alle außer `depends` zeichnen ein Schlüsselwort:

| Art           | Schlüsselwort | Von wo nach wo                                         |
| ------------- | ------------- | ------------------------------------------------------ |
| `depends`     | Keins         | Von einem Element zu dem, das es verwendet             |
| `substitutes` | «substitute»  | Von einem Klassifikator zu dem, den er ersetzen kann   |
| `binds`       | «bind»        | Von einem Element zu dem Template, das es ausfüllt     |
| `imports`     | «import»      | Von einem Namensraum zu dem, dessen Namen er übernimmt |
| `merges`      | «merge»       | Von einem Paket zu dem, dessen Inhalt es übernimmt     |
| `applies`     | «apply»       | Von einem Paket zu einem Profil                        |
| `deploys`     | «deploy»      | Von einem Artefakt zu seinem Knoten                    |
| `manifests`   | «manifest»    | Von einem Artefakt zu dem, wovon es eine Form ist      |
| `flows`       | «flow»        | Von einer Informationsquelle zu ihrem Ziel             |
| `extends`     | «extend»      | Von einem Anwendungsfall zu dem, den er erweitert      |
| `includes`    | «include»     | Von einem Anwendungsfall zu dem, den er immer ausführt |

Die übrigen gehören zu Verhalten und Kommentaren:

| Art           | Gezeichnet als                                                                          |
| ------------- | --------------------------------------------------------------------------------------- |
| `transition`  | Eine offene Pfeilspitze, zwischen Zuständen                                             |
| `controlflow` | Eine offene Pfeilspitze, zwischen Aktionen                                              |
| `objectflow`  | Eine offene Pfeilspitze, für Objekte, die zwischen Aktionen weitergegeben werden        |
| `interrupts`  | Eine offene Pfeilspitze und ein Blitz quer über der Linie                               |
| `annotates`   | Eine gestrichelte Linie ohne Pfeilspitzen, von einem Kommentar oder einer Einschränkung |

### Was das Manifest über sie sagt

| Art                      | Schlüssel  | Was er angibt                                                                             |
| ------------------------ | ---------- | ----------------------------------------------------------------------------------------- |
| `composes`, `aggregates` | `ends`     | Die Aggregation an der Quelle, `composite` oder `shared`                                  |
| `provides`, `requires`   | `row`      | Die Zeile einer Komponente, der die Linie entspricht                                      |
| `provides`               | `connects` | Eine Linie, die auf der Zeichenfläche zu einer Schnittstelle gezogen wird, ist `provides` |

Das `connects` von `provides` nimmt eine Linie an, die von einer Klasse, einer Komponente, einem Teil, einem Port, einem Knoten, einem Gerät, einer Ausführungsumgebung oder einem Artefakt ausgeht. Die Seite [Beziehungsarten im Manifest](relationships.md) beschreibt diese Schlüssel.

## Die Notation

`uml:interfacelists` zeichnet die Schnittstellen einer Komponente als zwei Listen von Namen in ihrem Kasten statt als Kugeln und Buchsen. Eine Ansicht wählt sie mit `notation uml:interfacelists`, wie es die Seite [Bereitgestellte und benötigte Schnittstellen](../dsl/provided-and-required-interfaces.md#schnittstellen-als-listen) beschreibt.

Im Manifest gibt die Notation `listed: true` für `interface` an ([Was nur eine Notation zeichnet](notation-drawings.md#schnittstellen-als-listen)).

## Importer

Die Importer für PlantUML, Mermaid und draw.io schreiben diese Arten, zusammen mit der Zeile `import "uml"`.

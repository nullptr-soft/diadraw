# C4-Diagramme

Das C4-Modell beschreibt Software auf vier Ebenen, von den Menschen rund um ein System bis hinunter zu seinen Komponenten. In DiaDraw sind alle Ebenen ein einziges Modell. Ein Kasten enthält, was in ihm steckt, und jede Ebene ist eine Ansicht.

```diadraw example
model {
  client = person "Customer"
  bank = system "Internet banking" {
    web = container "Web app" classifier "React"
    api = container "API" classifier "Java"
    db = database "Accounts" classifier "PostgreSQL"
  }
  mail = system "E-mail" tag "external"

  client -> bank.web "uses"
  bank.web -> bank.api "calls" classifier "JSON/HTTPS"
  bank.api -> bank.db "reads and writes"
  bank.api -> mail "sends e-mail"
}

view context {
  include client bank mail
}

view containers of bank {
  include **
  layout direction right
}
```

Du zeichnest nie eine Linie zweimal. Die Kontextansicht zeigt den Kunden mit der Bank verbunden, weil der Kunde mit etwas in ihrem Inneren verbunden ist.

## Die Kästen

| Was du zeichnest                       | Schreibe                                                            |
| -------------------------------------- | ------------------------------------------------------------------- |
| Eine Person                            | `client = person "Customer"`                                        |
| Ein Softwaresystem                     | `bank = system "Internet banking"`                                  |
| Ein Container                          | `api = container "API" classifier "Java"`, innerhalb seines Systems |
| Eine Komponente                        | `login = component "Sign-in"`, innerhalb ihres Containers           |
| Eine Datenbank oder eine Warteschlange | `db = database "Accounts"`, `jobs = queue "Jobs"`                   |
| Etwas außerhalb deines Systems         | `tag "external"` nach seinem Namen. Es wird dann grau gezeichnet    |
| Wozu es da ist                         | `description "Shows the balance"` nach seinem Namen                 |

`classifier` ist die Technologie. Nichts davon braucht eine Bibliothek.

## Die Ansichten

| C4-Diagramm   | Die Ansicht                                                                               |
| ------------- | ----------------------------------------------------------------------------------------- |
| Systemkontext | `view context { include client bank mail }`                                               |
| Container     | `view containers of bank { include ** }`                                                  |
| Komponenten   | `view components of bank.api { include ** }`                                              |
| Dynamisch     | Ein [Szenario auf Kästen](../dsl/scenarios.md#ein-szenario-auf-kästen)                    |
| Deployment    | Die Arten [der Bibliothek c4](../libraries/c4.md): Umgebungen, Knoten und laufende Kopien |

`of bank` zeichnet das Innere der Bank. `include **` ergänzt die Personen und Systeme, mit denen sie spricht, und `include *` lässt sie weg. Weitere Wege, den Inhalt einer Ansicht zu wählen, stehen unter [Ansichten](../dsl/views-and-scenarios.md).

## Auf der Zeichenfläche

| Ziel                                                    | So geht es                                                                |
| ------------------------------------------------------- | ------------------------------------------------------------------------- |
| Eine Person, ein System oder einen Container hinzufügen | **Add shape**. Sie gehören zu den gängigen Formen                         |
| Einen Container in ein System setzen                    | Wähle am System **Diagram ▸ Open inside** und füge ihn dort hinzu         |
| Die Technologie angeben                                 | Wähle das Element aus und fülle **Classifiers** im Bereich Properties aus |
| Einen Kasten in einen anderen verschieben               | Zieh ihn hinein. Siehe [Kästen verschieben](moving.md)                    |
| Zu einer anderen Ansicht wechseln                       | Die Liste der Ansichten über der Zeichenfläche                            |

## Weiter

- Unter **File ▸ Examples… ▸ C4** gibt es [vier Diagramme](examples.md#c4) für den Anfang.
- Eine App im Browser, eine App auf dem Telefon und ein Deployment haben eigene Zeichnungen in [der Bibliothek c4](../libraries/c4.md).
- [Import und Export](import-export.md) liest Structurizr und C4-PlantUML.

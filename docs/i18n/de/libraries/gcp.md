# Die Bibliothek gcp

`import "gcp"` gibt dir die Produkte von Google Cloud als Arten, gezeichnet mit den Symbolen von Google: `db = gcp:cloudsql "Orders"`. Sie hat eine Art für jedes der 205 Produkte im Leitfaden „Google Cloud product icons“ von Google (Mai 2026), sieben Arten für Grenzen und ein Design.

```diadraw example
import "gcp"

model {
  shop = gcp:project "shop-prod" {
    eu = gcp:region "europe-west1" {
      web = gcp:cloudrun "Storefront"
      db = gcp:cloudsql "Orders" classifier "PostgreSQL 15"
      events = gcp:pubsub "Order events"
    }
    bq = gcp:bigquery "Analytics"
  }

  shop.eu.web -> shop.eu.db
  shop.eu.web -> shop.eu.events "order placed"
  shop.eu.events -> shop.bq tag "secondary"
}

view shop {
  include *
  layout direction right
  theme gcp:google
}
```

## Alle Arten

Die Arten stehen in den Gruppen, unter denen **Add shape** sie auflistet.

[Alle Arten der Bibliothek gcp](../../assets/builtin/gcp/diadraw-library.json)

## Produkte

Die ID einer Art ist der Name des Produkts in Kleinbuchstaben, ohne Leerzeichen und Satzzeichen und ohne „Google“ oder „Google Cloud“ am Anfang: `gcp:cloudrun`, `gcp:bigquery`, `gcp:pubsub`, `gcp:spanner`. Sieben lange Namen sind gekürzt, sechs davon so, wie Google sie abkürzt:

| Art                | Produkt                                        |
| ------------------ | ---------------------------------------------- |
| `gcp:gke`          | Google Kubernetes Engine                       |
| `gcp:iam`          | Identity and Access Management                 |
| `gcp:kms`          | Key Management Service                         |
| `gcp:vpc`          | Virtual Private Cloud                          |
| `gcp:secops`       | Google Security Operations                     |
| `gcp:managedad`    | Managed Service For Microsoft Active Directory |
| `gcp:fleetrouting` | Cloud Optimization AI Fleet Routing API        |

In der App listet **Add shape** die Produkte unter den Kategorien von Google auf, zum Beispiel Databases und Networking.

### Worauf ein Produkt aufbaut

Jedes Produkt baut auf einer eingebauten Art auf, daher erreichen `include database` und `style container` es:

| Aufbauend auf | Produkte                                                                                |
| ------------- | --------------------------------------------------------------------------------------- |
| `database`    | 21 Datenspeicher, zum Beispiel Cloud SQL, Spanner, BigQuery und Cloud Storage           |
| `queue`       | Pub/Sub und Cloud Tasks                                                                 |
| `container`   | 19, die deinen Code ausführen, zum Beispiel Compute Engine, Cloud Run, GKE und Dataflow |
| `component`   | Die übrigen 163                                                                         |

### Wie ein Produkt gezeichnet wird

Ein Produkt wird als Symbol von Google gezeichnet, mit dem Namen darunter.

| Was                                  | Wie es gezeichnet wird                                                  |
| ------------------------------------ | ----------------------------------------------------------------------- |
| Eines der 19 Kernprodukte von Google | Sein eigenes vierfarbiges Symbol                                        |
| Jedes andere Produkt                 | Das zweifarbige Symbol seiner Kategorie, wie im Symbolsystem von Google |
| Das Produkt, unter dem Namen         | Vor den Klassifikatoren: Orders über `[Cloud SQL: PostgreSQL 15]`       |
| Ein Produkt ohne Namen               | Das Produkt, einmal: `db = gcp:cloudsql` zeichnet Cloud SQL             |

Ein Name, der nur die ID des Elements oder das Produkt wiederholt, zählt als kein Name. Den Klassifikator bestimmst weiterhin du: `classifier "PostgreSQL 15"`. Die Zeile unter dem Namen ist die Beschriftung der Art, die die Seite [Name, Beschriftung und Abschnitte einer Art](kind-text.md#die-beschriftung-der-art-unter-dem-namen) beschreibt.

### Ein Produkt, das die Bibliothek nicht aufführt

Für ein solches Produkt gibt es `gcp:product`. Sein Klassifikator benennt es, und sein Fakt `category` wählt das Symbol:

```
nat = gcp:product "Edge" classifier "Cloud NAT" category networking
```

`category` nimmt eine der 26 Kategorie-IDs von Google an, zum Beispiel `networking` oder `databases`. Ohne den Fakt ist die Kategorie `other`, die eine schlichte, für DiaDraw gestaltete Kachel zeichnet.

## Grenzen

Sieben Arten bauen auf `group` auf und sind so gefüllt, wie die Zonenpalette von Google sie füllt: `gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`, `gcp:instancegroup` und `gcp:pod`. Eine Grenze enthält, was in ihr geschrieben ist, und was sie mit `in` nennt.

Ein VPC-Netzwerk oder ein GKE-Cluster wird als das entsprechende Produkt mit Kindern geschrieben. Es wird als Grenze gezeichnet, wie jedes Element mit Kindern:

- In ihrer Ecke steht das Symbol des Produkts.
- Ihr Titel ist der Name, dann das Produkt und seine Klassifikatoren: `Prod [Google Kubernetes Engine]`.
- Die Größe ihres Rahmens richtet sich nach dem Inhalt und nicht nach dem Titel, daher kann ein langer Titel darüber hinausragen.

Was nicht zu Google Cloud gehört, ist eine eingebaute Art:

| Was                 | Geschrieben als             |
| ------------------- | --------------------------- |
| Ein Nutzer          | `person`                    |
| Ein externes System | `system … tag "external"`   |
| Ein Rechenzentrum   | `group … tag "on-premises"` |

## Das Design

`theme gcp:google`, in einer Ansicht oder für das ganze Dokument, zeichnet in den Farben von Google. Seine Linien sind blau, und ein Tag ändert das Aussehen einer Linie:

| Tag           | Die Linie |
| ------------- | --------- |
| `"secondary"` | Grau      |
| `"success"`   | Grün      |
| `"failure"`   | Rot       |
| `"optional"`  | Gepunktet |

Das Design gibt auch einem externen System seine Füllung.

## Was die Importe schreiben

### PlantUML

Der PlantUML-Importer liest die Makros von drei Symbolsätzen als Produkte: `gcp1` und `gcp2026` der Standardbibliothek und das ältere gcp-icons.

- `CloudRun(api, "API")` wird als `api = gcp:cloudrun "API"` geschrieben.
- Ein drittes Argument ist der Klassifikator: `Cloud_SQL(db, "Orders", "PostgreSQL")` ergibt `classifier "PostgreSQL"`. Eines, das nur den Namen des Produkts wiederholt, wird weggelassen.
- Ein Produkt, das Google eingestellt hat, zum Beispiel `CloudTestLab`, wird als `gcp:product` mit seiner Kategorie geschrieben, mit dem alten Namen als Klassifikator.
- Ein Kategoriesymbol, zum Beispiel `Networking`, wird als `gcp:product` mit dieser Kategorie geschrieben.

### Structurizr

Ein Element mit einem Tag aus einem der beiden Google-Cloud-Designs von Structurizr wird als die Art dieses Produkts gelesen, und der Tag wird weggelassen. Der Tag heißt in einem Design `Google Cloud Platform - Cloud Run` und im anderen `Google Cloud - Cloud Run`. Auch eine Technologie, die nur den Namen des Produkts wiederholt, wird weggelassen.

Drei Dinge bleiben, wie sie sind, und behalten den Tag:

- Eine Person bleibt eine `person`.
- Eine Instanz bleibt eine Instanz dessen, wovon sie es war.
- Ein Deployment-Knoten, der in `instances` die Zahl seiner Instanzen angibt, bleibt ein `c4:node`.

### draw.io

Der draw.io-Importer liest die Symbole und Zonen der Google-Cloud-Paletten von draw.io als die Arten dieser Bibliothek, auf einer Seite, die eine ihrer Formen zeichnet:

- Das Symbol eines Produkts ist das Produkt: `shape=mxgraph.gcp3.cloudsql` ist ein `gcp:cloudsql`.
- Das Symbol einer Kategorie ist das Produkt, das seine Beschriftung nennt: Docs über Firestore ist ein `gcp:firestore`. Steht kein Produkt in der Beschriftung, ist es ein `gcp:product` mit dieser Kategorie.
- Ein blasser Kasten ohne Umriss ist die Grenze, für die seine Füllung steht, zum Beispiel eine `gcp:region`.
- Eine Linie, die so gezeichnet ist, wie das Design einen Tag zeichnet, bekommt diesen Tag: Eine graue Linie bekommt `tag "secondary"`.

Der draw.io-Export schreibt die Arten als Google-Cloud-Symbole und -Zonen von draw.io zurück. Er lässt den Klassifikator eines Produkts und die Farben des Designs für Linien weg. Die ganze Zuordnung steht auf der Seite [Die Google-Cloud-Formen von draw.io werden als die Arten gcp gelesen](../decisions/drawios-google-cloud-shapes-are-read-as-the-gcp-kinds.md).

### Die eingestellte Bibliothek plantuml-gcp

`plantuml-gcp` zeichnete die Google-Cloud-Namen von PlantUML als Kästen mit Symbol. Diese Bibliothek hat sie abgelöst, und ein `import "plantuml-gcp@…"` bekommt eine Warnung, die sagt, dass du `import "gcp"` schreiben sollst.

## Lizenz und Quelle

Die Symbole gehören Google und sind so, wie Google sie für Diagramme veröffentlicht. Sie haben keine eigene Lizenz, daher ist die Lizenz der Bibliothek `LicenseRef-Google-Cloud-Icons`, die die Lizenzprüfung nur für diese Bibliothek erlaubt ([Die zwei Ausnahmen für Anbieter](licences.md#die-zwei-ausnahmen-für-anbieter)). Einzelheiten stehen in `assets/builtin/gcp/NOTICE`.

[Der Code von DiaDraw](../guide/code.md#bibliotheken-die-ein-skript-schreibt) sagt, welche Skripte die Bibliothek schreiben.

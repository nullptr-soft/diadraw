# Biblioteka gcp

`import "gcp"` daje produkty Google Cloud jako rodzaje, rysowane ikonami Google: `db = gcp:cloudsql "Orders"`. Ma rodzaj dla każdego z 205 produktów z przewodnika Google „Google Cloud product icons” (maj 2026), siedem rodzajów granic i motyw.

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

## Wszystkie rodzaje

Rodzaje są w grupach, pod którymi wymienia je **Add shape**.

[Wszystkie rodzaje biblioteki gcp](../../assets/builtin/gcp/diadraw-library.json)

## Produkty

Identyfikator rodzaju to nazwa produktu małymi literami, bez spacji i znaków przestankowych i bez „Google” lub „Google Cloud” na początku: `gcp:cloudrun`, `gcp:bigquery`, `gcp:pubsub`, `gcp:spanner`. Siedem długich nazw jest skróconych, z czego sześć tak, jak skraca je Google:

| Rodzaj             | Produkt                                        |
| ------------------ | ---------------------------------------------- |
| `gcp:gke`          | Google Kubernetes Engine                       |
| `gcp:iam`          | Identity and Access Management                 |
| `gcp:kms`          | Key Management Service                         |
| `gcp:vpc`          | Virtual Private Cloud                          |
| `gcp:secops`       | Google Security Operations                     |
| `gcp:managedad`    | Managed Service For Microsoft Active Directory |
| `gcp:fleetrouting` | Cloud Optimization AI Fleet Routing API        |

**Add shape** w aplikacji wymienia produkty pod kategoriami Google, na przykład Databases i Networking.

### Na czym zbudowany jest produkt

Każdy produkt jest zbudowany na wbudowanym rodzaju, więc `include database` i `style container` do niego sięgają:

| Zbudowane na | Produkty                                                                              |
| ------------ | ------------------------------------------------------------------------------------- |
| `database`   | 21 magazynów danych, na przykład Cloud SQL, Spanner, BigQuery i Cloud Storage         |
| `queue`      | Pub/Sub i Cloud Tasks                                                                 |
| `container`  | 19, które uruchamiają Twój kod, na przykład Compute Engine, Cloud Run, GKE i Dataflow |
| `component`  | Pozostałe 163                                                                         |

### Jak jest rysowany produkt

Produkt jest rysowany jako ikona Google z nazwą pod spodem.

| Co                                   | Jak jest rysowane                                                |
| ------------------------------------ | ---------------------------------------------------------------- |
| Jeden z 19 głównych produktów Google | Jego własna czterokolorowa ikona                                 |
| Każdy inny produkt                   | Dwukolorowa ikona jego kategorii, zgodnie z systemem ikon Google |
| Produkt, pod nazwą                   | Przed klasyfikatorami: Orders nad `[Cloud SQL: PostgreSQL 15]`   |
| Produkt bez nazwy                    | Produkt, jeden raz: `db = gcp:cloudsql` rysuje Cloud SQL         |

Nazwa, która tylko powtarza identyfikator elementu lub produkt, liczy się jako jej brak. Klasyfikator nadal wybierasz Ty: `classifier "PostgreSQL 15"`. Wiersz pod nazwą to etykieta rodzaju, którą opisuje strona [Nazwa, etykieta i przegródki rodzaju](kind-text.md#etykieta-rodzaju-pod-nazwą).

### Produkt, którego biblioteka nie wymienia

Dla takiego produktu jest `gcp:product`. Nazywa go klasyfikator, a jego fakt `category` wybiera ikonę:

```
nat = gcp:product "Edge" classifier "Cloud NAT" category networking
```

`category` przyjmuje jeden z 26 identyfikatorów kategorii Google, na przykład `networking` lub `databases`. Bez tego faktu kategorią jest `other`, która rysuje zwykły kafelek zaprojektowany dla DiaDraw.

## Granice

Siedem rodzajów jest zbudowanych na `group` i ma wypełnienia z palety stref Google: `gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`, `gcp:instancegroup` i `gcp:pod`. Granica zawiera to, co zapisano w jej wnętrzu, i to, co wskazuje ją w `in`.

Sieć VPC lub klaster GKE zapisuje się jako odpowiedni produkt z dziećmi. Jest on rysowany jako granica, tak jak każdy element z dziećmi:

- W jej rogu jest ikona produktu.
- Jej tytuł to nazwa, a potem produkt i jego klasyfikatory: `Prod [Google Kubernetes Engine]`.
- Rozmiar jej ramki wynika z zawartości, a nie z tytułu, więc długi tytuł może poza nią wystawać.

To, co nie należy do Google Cloud, ma rodzaj wbudowany:

| Co                | Zapisane jako               |
| ----------------- | --------------------------- |
| Użytkownik        | `person`                    |
| System zewnętrzny | `system … tag "external"`   |
| Centrum danych    | `group … tag "on-premises"` |

## Motyw

`theme gcp:google`, w widoku lub dla całego dokumentu, rysuje w kolorach Google. Linie są niebieskie, a znacznik zmienia wygląd linii:

| Znacznik      | Linia      |
| ------------- | ---------- |
| `"secondary"` | Szara      |
| `"success"`   | Zielona    |
| `"failure"`   | Czerwona   |
| `"optional"`  | Kropkowana |

Motyw nadaje też wypełnienie systemowi zewnętrznemu.

## Co zapisują importy

### PlantUML

Importer PlantUML odczytuje jako produkty makra trzech zestawów ikon: `gcp1` i `gcp2026` z biblioteki standardowej oraz starszego gcp-icons.

- `CloudRun(api, "API")` zapisuje się jako `api = gcp:cloudrun "API"`.
- Trzeci argument to klasyfikator: `Cloud_SQL(db, "Orders", "PostgreSQL")` daje `classifier "PostgreSQL"`. Argument, który tylko powtarza nazwę produktu, jest pomijany.
- Produkt, który Google wycofał, na przykład `CloudTestLab`, jest zapisywany jako `gcp:product` ze swoją kategorią i z dawną nazwą jako klasyfikatorem.
- Ikona kategorii, na przykład `Networking`, jest zapisywana jako `gcp:product` z tą kategorią.

### Structurizr

Element ze znacznikiem z jednego z dwóch motywów Google Cloud w Structurizr jest odczytywany jako rodzaj tego produktu, a znacznik jest pomijany. W jednym motywie znacznik to `Google Cloud Platform - Cloud Run`, a w drugim `Google Cloud - Cloud Run`. Pomijana jest też technologia, która tylko powtarza nazwę produktu.

Trzy rzeczy pozostają bez zmian i zachowują znacznik:

- Osoba pozostaje `person`.
- Instancja pozostaje instancją tego, czego była.
- Węzeł wdrożenia, który podaje w `instances` liczbę swoich instancji, pozostaje `c4:node`.

### draw.io

Importer draw.io odczytuje ikony i strefy z palet Google Cloud w draw.io jako rodzaje tej biblioteki, na stronie, która rysuje jeden z ich kształtów:

- Ikona produktu to ten produkt: `shape=mxgraph.gcp3.cloudsql` to `gcp:cloudsql`.
- Ikona kategorii to produkt, który wymienia jej etykieta: Docs nad Firestore to `gcp:firestore`. Gdy w etykiecie nie ma produktu, jest to `gcp:product` z tą kategorią.
- Jasny prostokąt bez obrysu to granica, którą oznacza jego wypełnienie, na przykład `gcp:region`.
- Linia narysowana tak, jak motyw rysuje dany znacznik, dostaje ten znacznik: szara linia dostaje `tag "secondary"`.

Eksport do draw.io zapisuje te rodzaje z powrotem jako ikony i strefy Google Cloud z draw.io. Pomija klasyfikator produktu i kolory linii z motywu. Całe odwzorowanie zawiera strona [Kształty Google Cloud z draw.io są odczytywane jako rodzaje gcp](../decisions/drawios-google-cloud-shapes-are-read-as-the-gcp-kinds.md).

### Wycofana biblioteka plantuml-gcp

`plantuml-gcp` rysowała nazwy Google Cloud z PlantUML jako prostokąty z ikoną. Zastąpiła ją ta biblioteka, a `import "plantuml-gcp@…"` dostaje ostrzeżenie, które mówi, żeby napisać `import "gcp"`.

## Licencja i źródło

Ikony należą do Google i są takie, jakie Google publikuje do diagramów. Nie mają własnej licencji, więc licencją biblioteki jest `LicenseRef-Google-Cloud-Icons`, na którą kontrola licencji zezwala tylko dla tej biblioteki ([Dwa wyjątki dla dostawców](licences.md#dwa-wyjątki-dla-dostawców)). Szczegóły są w pliku `assets/builtin/gcp/NOTICE`.

[Kod DiaDraw](../guide/code.md#biblioteki-które-zapisuje-skrypt) mówi, które skrypty zapisują tę bibliotekę.

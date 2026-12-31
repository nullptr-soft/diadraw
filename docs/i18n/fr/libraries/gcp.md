# La bibliothèque gcp

`import "gcp"` donne les produits de Google Cloud comme des types, dessinés avec les icônes de Google : `db = gcp:cloudsql "Orders"`. Elle a un type pour chacun des 205 produits du guide de Google « Google Cloud product icons » (mai 2026), sept types de frontières et un thème.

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

## Tous les types

Les types sont dans les groupes sous lesquels **Add shape** les énumère.

[Tous les types de la bibliothèque gcp](../../assets/builtin/gcp/diadraw-library.json)

## Produits

L’identifiant d’un type est le nom du produit en minuscules, sans espaces ni ponctuation et sans « Google » ou « Google Cloud » au début : `gcp:cloudrun`, `gcp:bigquery`, `gcp:pubsub`, `gcp:spanner`. Sept noms longs sont raccourcis, dont six comme Google les abrège :

| Type               | Produit                                        |
| ------------------ | ---------------------------------------------- |
| `gcp:gke`          | Google Kubernetes Engine                       |
| `gcp:iam`          | Identity and Access Management                 |
| `gcp:kms`          | Key Management Service                         |
| `gcp:vpc`          | Virtual Private Cloud                          |
| `gcp:secops`       | Google Security Operations                     |
| `gcp:managedad`    | Managed Service For Microsoft Active Directory |
| `gcp:fleetrouting` | Cloud Optimization AI Fleet Routing API        |

Dans l’application, **Add shape** énumère les produits sous les catégories de Google, comme Databases et Networking.

### Sur quoi un produit est construit

Chaque produit est construit sur un type intégré, donc `include database` et `style container` l’atteignent :

| Construit sur | Produits                                                                      |
| ------------- | ----------------------------------------------------------------------------- |
| `database`    | 21 magasins de données, comme Cloud SQL, Spanner, BigQuery et Cloud Storage   |
| `queue`       | Pub/Sub et Cloud Tasks                                                        |
| `container`   | 19 qui exécutent votre code, comme Compute Engine, Cloud Run, GKE et Dataflow |
| `component`   | Les 163 autres                                                                |

### Comment un produit est dessiné

Un produit se dessine comme l’icône de Google avec son nom dessous.

| Quoi                                      | Comment c’est dessiné                                                              |
| ----------------------------------------- | ---------------------------------------------------------------------------------- |
| L’un des 19 produits principaux de Google | Sa propre icône en quatre couleurs                                                 |
| Tout autre produit                        | L’icône en deux couleurs de sa catégorie, comme dans le système d’icônes de Google |
| Le produit, sous le nom                   | Devant les classificateurs : Orders au-dessus de `[Cloud SQL: PostgreSQL 15]`      |
| Un produit sans nom                       | Le produit, une seule fois : `db = gcp:cloudsql` dessine Cloud SQL                 |

Un nom qui ne fait que répéter l’identifiant de l’élément ou le produit compte comme une absence de nom. Le classificateur reste votre choix : `classifier "PostgreSQL 15"`. La ligne de texte sous le nom est le libellé du type, que décrit la page [Le nom, le libellé et les compartiments d’un type](kind-text.md#le-libellé-du-type-sous-le-nom).

### Un produit que la bibliothèque n’énumère pas

`gcp:product` est fait pour un tel produit. Son classificateur le nomme, et son fait `category` choisit l’icône :

```
nat = gcp:product "Edge" classifier "Cloud NAT" category networking
```

`category` accepte l’un des 26 identifiants de catégorie de Google, comme `networking` ou `databases`. Sans ce fait, la catégorie est `other`, qui dessine une tuile simple propre à DiaDraw.

## Frontières

Sept types sont construits sur `group` et remplis comme les remplit la palette de zones de Google : `gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`, `gcp:instancegroup` et `gcp:pod`. Une frontière contient ce qui est écrit à l’intérieur et ce qui la nomme avec `in`.

Un réseau VPC ou un cluster GKE s’écrit comme le produit correspondant, avec des enfants. Il se dessine comme une frontière, comme tout élément qui a des enfants :

- Dans son coin se trouve l’icône du produit.
- Son titre est le nom, puis le produit et ses classificateurs : `Prod [Google Kubernetes Engine]`.
- La taille de son cadre dépend de ce qu’il contient, et non de son titre, un long titre peut donc en dépasser.

Ce qui n’est pas de Google Cloud est un type intégré :

| Quoi                 | S’écrit                     |
| -------------------- | --------------------------- |
| Un utilisateur       | `person`                    |
| Un système externe   | `system … tag "external"`   |
| Un centre de données | `group … tag "on-premises"` |

## Le thème

`theme gcp:google`, dans une vue ou pour tout le document, dessine avec les couleurs de Google. Ses lignes sont bleues, et une étiquette change l’apparence d’une ligne :

| Étiquette     | La ligne     |
| ------------- | ------------ |
| `"secondary"` | Grise        |
| `"success"`   | Verte        |
| `"failure"`   | Rouge        |
| `"optional"`  | En pointillé |

Le thème donne aussi son remplissage à un système externe.

## Ce qu’écrivent les importations

### PlantUML

L’importateur PlantUML lit comme des produits les macros de trois jeux d’icônes : `gcp1` et `gcp2026` de la bibliothèque standard, et l’ancien gcp-icons.

- `CloudRun(api, "API")` devient `api = gcp:cloudrun "API"`.
- Un troisième argument est le classificateur : `Cloud_SQL(db, "Orders", "PostgreSQL")` donne `classifier "PostgreSQL"`. Un argument qui ne fait que répéter le nom du produit est abandonné.
- Un produit que Google a retiré, comme `CloudTestLab`, s’écrit comme un `gcp:product` avec sa catégorie, et l’ancien nom comme classificateur.
- Une icône de catégorie, comme `Networking`, s’écrit comme un `gcp:product` avec cette catégorie.

### Structurizr

Un élément qui a une étiquette de l’un des deux thèmes Google Cloud de Structurizr est lu comme le type de ce produit, et l’étiquette est abandonnée. L’étiquette est `Google Cloud Platform - Cloud Run` dans un thème et `Google Cloud - Cloud Run` dans l’autre. Une technologie qui ne fait que répéter le nom du produit est abandonnée aussi.

Trois choses restent telles quelles et gardent l’étiquette :

- Une personne reste une `person`.
- Une instance reste une instance de ce dont elle l’était.
- Un nœud de déploiement qui dit combien il a d’`instances` reste un `c4:node`.

### draw.io

L’importateur draw.io lit les icônes et les zones des palettes Google Cloud de draw.io comme les types de cette bibliothèque, sur une page qui dessine l’une de leurs formes :

- L’icône d’un produit est ce produit : `shape=mxgraph.gcp3.cloudsql` est un `gcp:cloudsql`.
- L’icône d’une catégorie est le produit que nomme son libellé : Docs au-dessus de Firestore est un `gcp:firestore`. Sans produit dans le libellé, c’est un `gcp:product` avec cette catégorie.
- Un bloc pâle sans contour est la frontière que désigne son remplissage, comme un `gcp:region`.
- Une ligne dessinée comme le thème dessine une étiquette reçoit cette étiquette : une ligne grise reçoit `tag "secondary"`.

L’exportation draw.io réécrit les types sous forme d’icônes et de zones Google Cloud de draw.io. Elle laisse de côté le classificateur d’un produit et les couleurs du thème pour les lignes. La page [Les formes Google Cloud de draw.io sont lues comme les types gcp](../decisions/drawios-google-cloud-shapes-are-read-as-the-gcp-kinds.md) donne toute la correspondance.

### La bibliothèque retirée plantuml-gcp

`plantuml-gcp` dessinait les noms Google Cloud de PlantUML comme des blocs avec une icône. Elle a été retirée au profit de cette bibliothèque, et un `import "plantuml-gcp@…"` reçoit un avertissement qui dit d’écrire `import "gcp"`.

## Licence et source

Les icônes sont celles de Google, telles que Google les publie pour les diagrammes. Elles n’ont pas de licence propre, la licence de la bibliothèque est donc `LicenseRef-Google-Cloud-Icons`, que le contrôle des licences ne permet que pour cette bibliothèque ([Les deux exceptions pour des fournisseurs](licences.md#les-deux-exceptions-pour-des-fournisseurs)). Le fichier `assets/builtin/gcp/NOTICE` donne les détails.

[Le code de DiaDraw](../guide/code.md#les-bibliothèques-quun-script-écrit) dit quels scripts écrivent la bibliothèque.

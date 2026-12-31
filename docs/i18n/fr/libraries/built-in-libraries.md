# Bibliothèques intégrées

DiaDraw est fourni avec 21 bibliothèques. Un document en importe une par son nom ([Importer une bibliothèque](importing.md)) :

```
import "uml"
import "flowchart" as fc
```

| Bibliothèque               | Ce qu’elle a                                                                                                                                   |
| -------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------- |
| `c4`                       | Les types du modèle C4 qui ne sont pas intégrés : [La bibliothèque c4](c4.md)                                                                  |
| `uml`                      | Les types d’éléments et de relations d’UML : [La bibliothèque uml](uml.md)                                                                     |
| `bpmn`                     | Les éléments de BPMN 2.0, un type pour chacun, avec leurs marques comme faits : [La bibliothèque bpmn](bpmn.md)                                |
| `dmn`                      | Les diagrammes d’exigences de décision de DMN : [La bibliothèque dmn](dmn.md)                                                                  |
| `cmmn`                     | Les modèles de cas de CMMN 1.1 : [La bibliothèque cmmn](cmmn.md)                                                                               |
| `er`                       | Les types entité-association, dessinés en notation à patte de corbeau ou dans l’une de trois autres : [La bibliothèque er](er.md)              |
| `flowchart`                | Les symboles d’organigramme d’Ecma-4, d’ISO 5807 et de draw.io : [La bibliothèque flowchart](flowchart.md)                                     |
| `aws`                      | Les services et les ressources d’AWS sous forme de types, dessinés avec les icônes d’AWS : [La bibliothèque aws](aws.md)                       |
| `gcp`                      | Les produits de Google Cloud sous forme de types, dessinés avec les icônes de Google : [La bibliothèque gcp](gcp.md)                           |
| Douze nommées `plantuml-…` | Les jeux d’icônes de la bibliothèque standard de PlantUML, sous forme de noms : [Les jeux d’icônes de PlantUML](#les-jeux-dicônes-de-plantuml) |

Sur le site web, la page d’une bibliothèque montre une image de chaque type qu’un document peut écrire.

Les 204 jeux de gabarits de draw.io sont aussi des bibliothèques, nommées `drawio-…`. Leur licence impose des restrictions, et ils ne sont pas fournis : DiaDraw ne les lit que dans une copie que vous lui indiquez ([Gabarits de draw.io](drawio-stencils.md)).

## Les jeux d’icônes de PlantUML

Douze bibliothèques portent les noms des jeux d’icônes de la bibliothèque standard de PlantUML :

| Bibliothèque            | Jeu d’icônes                                                             |
| ----------------------- | ------------------------------------------------------------------------ |
| `plantuml-azure`        | Azure (Azure-PlantUML)                                                   |
| `plantuml-kubernetes`   | Kubernetes (kubernetes-PlantUML)                                         |
| `plantuml-tupadr3`      | Polices d’icônes : Font Awesome, Devicons, Govicons, Weather et Material |
| `plantuml-office`       | Office                                                                   |
| `plantuml-cloudinsight` | Cloudinsight                                                             |
| `plantuml-logos`        | Logos Gilbarbara                                                         |
| `plantuml-material`     | Icônes Material Design                                                   |
| `plantuml-elastic`      | Elastic                                                                  |
| `plantuml-osa`          | Open Security Architecture                                               |
| `plantuml-cloudogu`     | Cloudogu                                                                 |
| `plantuml-ibm`          | IBM                                                                      |
| `plantuml-archimate`    | ArchiMate                                                                |

Chacune est une bibliothèque ouverte, qui accepte tout nom de forme ([Formes et formes composites](shapes.md#une-bibliothèque-ouverte)). Les icônes elles-mêmes ne sont pas incluses, car leurs licences varient. Une telle forme est donc dessinée comme un bloc sans icône.

L’importateur PlantUML écrit ces bibliothèques. Une macro d’icône comme `AzureFunction(fn, "Handler")` est importée comme un élément avec une forme :

```
import "plantuml-azure" as azure

model {
  fn = component "Handler" prop "icon" "AzureFunction" prop "iconLibrary" "azure"
}

style fn {
  shape "azure:AzureFunction"
}
```

L’importateur reconnaît un jeu aux correspondances de la bibliothèque :

| Correspondance     | Ce qu’elle reconnaît                                               | Dans                               |
| ------------------ | ------------------------------------------------------------------ | ---------------------------------- |
| `plantuml-include` | `!include <azure/…>` et les URL habituelles                        | Les douze                          |
| `plantuml-local`   | Une copie incluse dans le projet, d’après les noms de ses fichiers | `azure`, `kubernetes` et `tupadr3` |

[Le code de DiaDraw](../guide/code.md#comment-sont-construites-les-bibliothèques-intégrées) dit comment ces bibliothèques sont construites, pour qui en modifie une.

# Exemples

L’application web, l’application de bureau et VS Code contiennent ces dix-sept diagrammes, à ouvrir, à lire et à modifier. Sur le site, chacun est dessiné ici, avec un lien qui l’ouvre dans l’application web.

Pour en ouvrir un depuis votre application :

| Où                                           | Comment                                                          |
| -------------------------------------------- | ---------------------------------------------------------------- |
| L’application web et l’application de bureau | Choisissez **File ▸ Examples…**, puis un exemple                 |
| VS Code                                      | Lancez **DiaDraw: Open Example…** depuis la palette de commandes |

Un exemple s’ouvre comme un nouveau document, si bien que vos changements ne touchent pas l’exemple lui-même. Dans l’application web et l’application de bureau, il prend la place du diagramme ouvert, et l’application demande d’abord si celui-ci a des changements non enregistrés. L’annulation ne ramène pas l’ancien.

## BPMN

### Traitement d’une commande (Order process)

Un pool avec deux couloirs, des branchements exclusifs et parallèles, et un minuteur sur le bord d’une tâche.

[Traitement d’une commande](../../corpus/bpmn-01-order-process.draw)

### Traitement d’un sinistre (Claim collaboration)

Deux pools qui échangent des messages, un branchement qui attend un événement, un entrepôt de données et une annotation de texte.

[Traitement d’un sinistre](../../corpus/bpmn-02-claim-collaboration.draw)

## C4

### Paiement en boutique (Shop checkout)

Une vitrine et ses services, chaque bloc placé à la main. Une deuxième vue montre l’intérieur de l’API de paiement.

[Paiement en boutique](../../src/apps/web/src/checkout.draw)

### Banque (Banking)

Le contexte système d’une banque en ligne. Une deuxième vue montre ses conteneurs.

[Banque](../../corpus/c4-02-banking.draw)

### Plateforme d’événements (Event platform)

Des services autour d’un bus d’événements. Une deuxième vue ajoute les rapports.

[Plateforme d’événements](../../corpus/c4-03-event-platform.draw)

### Notes libres (Freeform notes)

Une note à sa propre place, et une ligne avec une flèche aux deux bouts.

[Notes libres](../../corpus/c4-04-freeform-notes.draw)

## ER

### Entreprise (Company)

Un modèle en quatre notations, une vue pour chacune : pattes de corbeau, comme ici, Chen, IDEF1X et Barker.

[Entreprise](../../corpus/er-01-company.draw)

## Organigramme

### Connexion (Login)

Une décision, et une boucle pour un nouvel essai.

[Connexion](../../corpus/flow-01-login.draw)

### Exécution d’une commande (Order fulfilment)

Des branches menées en parallèle, puis leur réunion.

[Exécution d’une commande](../../corpus/flow-02-order-fulfilment.draw)

### Pipeline CI (CI pipeline)

Des groupes pour les étapes d’un pipeline. L’application web s’ouvre sur cet exemple la première fois, sous le nom **Welcome**, et ensuite sur votre dernier diagramme.

[Pipeline CI](../../corpus/flow-03-ci-pipeline.draw)

### Ticket d’assistance (Support ticket)

Plusieurs décisions, une boucle vers la file d’attente, et deux types déclarés dans le fichier.

[Ticket d’assistance](../../corpus/flow-04-support-ticket.draw)

## UML

### Bibliothèque en diagramme de classes (Class library)

Des attributs et des opérations, une interface, une classe abstraite, et les lignes entre les classes avec leurs multiplicités.

[Bibliothèque en diagramme de classes](../../corpus/uml-01-class-library.draw)

### Séquence d’un paiement (Sequence checkout)

Des messages et des réponses, des cadres `loop` et `alt`, un message asynchrone et une note.

[Séquence d’un paiement](../../corpus/uml-02-sequence-checkout.draw)

### Activité : une commande (Activity order)

Une décision et sa fusion, une bifurcation et une jonction.

[Activité : une commande](../../corpus/uml-03-activity-order.draw)

### États d’une commande (State order)

Des transitions avec événements, gardes et actions, et un état qui contient d’autres états.

[États d’une commande](../../corpus/uml-04-state-order.draw)

### Cas d’utilisation d’une boutique (Use case shop)

Des acteurs, un `system` comme frontière autour des cas d’utilisation, «include» et «extend», et un acteur qui est un cas particulier d’un autre.

[Cas d’utilisation d’une boutique](../../corpus/uml-05-use-case-shop.draw)

### Composants d’une boutique (Component shop)

Des composants, avec les interfaces qu’ils fournissent en boules et celles qu’ils demandent en prises.

[Composants d’une boutique](../../corpus/uml-06-component-shop.draw)

## Dessinez le vôtre

[C4](c4-diagrams.md), [les organigrammes](flowcharts.md), [les diagrammes de séquence](sequence-diagrams.md), [UML](uml.md), [ER](er-diagrams.md) et [BPMN](bpmn-diagrams.md) ont chacun une page qui dit comment dessiner un tel diagramme. Les exemples sont des fichiers `.draw` du dossier `corpus/` du dépôt, sauf **Shop checkout**, dont les applications ont leur propre version.

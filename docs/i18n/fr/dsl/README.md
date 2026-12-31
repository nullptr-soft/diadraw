# Le DSL de DiaDraw

Une seule grammaire pour tous les types de diagrammes : un bloc `model` à la manière de Structurizr, qui définit chaque chose une fois, et des blocs `view` qui en choisissent les éléments, les disposent et les contraignent. Les fichiers portent l’extension `.draw` et sont la source de vérité : les différences entre diagrammes se lisent et se relisent donc bien dans git.

Ceci est la référence. Pour savoir à quoi servent les fonctions et quand les utiliser, voyez le [guide de l’éditeur](../guide/README.md). Les principes selon lesquels le langage est conçu se trouvent dans [dsl-principles.md](../dsl-principles.md).

## Exemple

```
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db  = database "Orders DB" classifier "Postgres"
  }
  customer -> shop.web "places order"
  shop.web -> shop.db "writes"
}

view checkout of shop {
  include *
  layout direction right
  pin shop.db below shop.web    // written by a canvas drag
}
```

### Les flèches

| Flèche              | Ce que c’est                                                                                                              |
| ------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| `->`                | Une ligne simple, avec une pointe de flèche à sa cible                                                                    |
| `<->`               | Une ligne avec des pointes de flèche aux deux extrémités                                                                  |
| `->>`               | Un flux **asynchrone**, dessiné en tirets. C’est l’abrégé de `-[async]->`                                                 |
| `-[uml:inherits]->` | Un héritage, dessiné avec le triangle vide de la bibliothèque uml                                                         |
| `-->`               | Dans le modèle, une erreur qui nomme `->>` et `->`. Dans un scénario, une réponse : voir [Scénarios](scenarios.md#étapes) |

Une relation peut dire de quel type elle est, comme le font `->>` et `book -[uml:inherits]-> item`, et le type apporte son dessin. Voir [Types de relations](relationship-kinds.md#écrire-le-type).

## Les mots qu’emploie cette référence

| Mot                            | Signification                                                                                                                                 | Exemple              |
| ------------------------------ | --------------------------------------------------------------------------------------------------------------------------------------------- | -------------------- |
| Un **élément**                 | Une chose du modèle. Le canevas le dessine comme un **bloc**                                                                                  | `web = container …`  |
| Un **conteneur**               | Tout élément dans lequel d’autres éléments, ses **enfants**, sont déclarés. Ce n’est pas le type `container` de C4                            | `shop`               |
| Une **relation**               | Elle relie deux éléments. Le canevas la dessine comme une **ligne**                                                                           | `web -> db`          |
| Le **nom** d’un élément        | L’identifiant avant `=`                                                                                                                       | `web`                |
| Le **libellé** d’un élément    | Le texte entre guillemets après le type, que montre le canevas                                                                                | `"Web app"`          |
| L’**identifiant** d’un élément | Le chemin de noms à points, que le panneau Properties montre comme **Id**                                                                     | `shop.web`           |
| Le **libellé** d’une relation  | Son texte entre guillemets                                                                                                                    | `"writes"`           |
| Le **nom** d’une relation      | L’identifiant facultatif avant `=`, qui devient celui de la relation                                                                          | `writes = web -> db` |
| Un **classificateur**          | Une courte ligne à côté du libellé d’un élément, qui dit ce qu’il est ou avec quoi il est construit. Voir [Classificateurs](#classificateurs) | `classifier "React"` |

Là où une vue dessine les enfants d’un conteneur, le conteneur se dessine comme une frontière autour d’eux. Voir [Conteneurs et imbrication](containers.md#comment-un-conteneur-est-dessiné).

### Un élément sans libellé

| L’élément a                              | Le canevas montre  |
| ---------------------------------------- | ------------------ |
| Un libellé : `web = container "Web app"` | Le libellé         |
| Pas de libellé : `web = container`       | Le nom, `web`      |
| Un libellé vide : `web = container ""`   | Ni libellé, ni nom |

Trois cas diffèrent, que le libellé manque ou soit vide :

| L’élément                                                                                                                              | Il montre                                              |
| -------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------ |
| Est d’un type de bibliothèque qui dessine le libellé du type ([`kindLabel`](../libraries/kind-text.md#le-libellé-du-type-sous-le-nom)) | Le libellé du type : `gcp:cloudsql` montre `Cloud SQL` |
| Est un `c4:instance`                                                                                                                   | Le libellé de ce que désigne son `of`                  |
| Est d’un type qui cache son nom ([`hideName`](../libraries/kind-text.md#sans-nom)), comme `uml:initial`                                | Aucun texte                                            |

## Classificateurs

Un classificateur est une courte ligne à côté du libellé d’un élément, qui dit ce qu’est l’élément (`entity`) ou avec quoi il est construit (`Postgres`). Écrivez `classifier "…"` autant de fois que nécessaire.

Ce n’est pas le classificateur d’UML, qui est le type d’élément lui-même (une classe, une interface). Ici, c’est la ligne qu’UML appelle un stéréotype et C4 une technologie.

Le dessin du type le montre :

| Sur                                       | Le classificateur est dessiné                                                | Il ressemble à        |
| ----------------------------------------- | ---------------------------------------------------------------------------- | --------------------- |
| Un type UML, comme une classe ou un objet | Au-dessus de son libellé, entre guillemets « ». Voir [Types UML](#types-uml) | `«entity, Java»`      |
| Tout autre type                           | Sous son libellé                                                             | `[React, TypeScript]` |
| Une frontière de tout autre type          | À côté de son libellé                                                        | `Shop [Kubernetes]`   |
| Une relation                              | Sous son libellé, ou à sa place quand elle n’en a pas                        | `[HTTPS]`             |

Certains types ne dessinent pas de classificateur. Parmi eux, une tâche ou un sous-processus BPMN, une tâche CMMN, une décision DMN, un `uml:actor` et une `uml:interface` sans attributs ni méthodes.

### Les types qui écrivent d’abord leur type

Les types de C4 écrivent d’abord leur type, comme le fait C4. Ce sont `person`, `system`, `container`, `component`, `database`, `queue` et les types de la [bibliothèque c4](../libraries/c4.md).

| Écrit                                                                  | Dessiné                              |
| ---------------------------------------------------------------------- | ------------------------------------ |
| `web = container "Web app" classifier "React" classifier "TypeScript"` | `[Container: React, TypeScript]`     |
| `shop = system "Shop" classifier "Kubernetes" { … }`                   | `Shop [Software System: Kubernetes]` |
| `billing = system "Billing"`, sans classificateur                      | `[Software System]`                  |
| `orders = gcp:cloudsql "Orders" classifier "PostgreSQL 15"`            | `[Cloud SQL: PostgreSQL 15]`         |

La dernière ligne du tableau est un type de bibliothèque qui écrit de même d’abord son libellé (`kindLabel`). `kindText false` dans un bloc de style supprime le texte du type ([Le texte du type](element-style-keys.md#le-texte-du-type)).

### Types UML

Un type UML dessine ses classificateurs entre guillemets « », après le mot-clé propre au type quand il en a un :

| Écrit                                         | Dessiné                                      |
| --------------------------------------------- | -------------------------------------------- |
| `phone = uml:device "Phone" classifier "iOS"` | `«device, iOS»` au-dessus de son libellé     |
| `a -[uml:merges]-> b classifier "deep"`       | Une flèche en tirets marquée `«merge, deep»` |

Un mot-clé auquel UML donne son propre type s’écrit avec ce type, pas comme un classificateur :

| Écrivez             | Et non                                    |
| ------------------- | ----------------------------------------- |
| `uml:enumeration`   | `uml:class … classifier "enumeration"`    |
| `-[uml:includes]->` | `-[uml:depends]-> … classifier "include"` |

Deux avertissements repèrent un tel classificateur. Un type déclaré sur un type UML est vérifié comme celui-ci.

| Le classificateur                                                                                    | L’avertissement                           |
| ---------------------------------------------------------------------------------------------------- | ----------------------------------------- |
| Est le mot-clé d’un type UML quelconque, quelle que soit la casse : `uml:node … classifier "device"` | Montre le type à écrire, ici `uml:device` |
| Répète le mot-clé de son propre type : `uml:device … classifier "device"`                            | Dit que le type le dessine déjà           |

## Chapitres

### Syntaxe et sens

- [Règles lexicales et grammaire](syntax.md) : lignes et instructions, espaces, commentaires, identifiants, chaînes, nombres et mots-clés, et la grammaire informelle.
- [Lignes et instructions](lines.md) : où finit une instruction, comment la continuer sur plusieurs lignes, les blocs, et les erreurs quand une ligne est au mauvais endroit, avec des exemples.
- [Ce qui finit avec sa ligne](line-ends.md) : les listes de noms, les faits d’une extrémité et les étapes qui finissent par un nom, avec des exemples et leurs erreurs.
- [Mots-clés](keywords.md) : tous les mots-clés, où ils sont lus comme tels, ce qu’ils font et le chapitre qui les explique.
- [Les références](references-and-diagnostics.md) : ce qu’est l’identifiant d’une relation, comment un tracé nomme sa ligne, et comment un nom trouve son élément.
- [Sémantique](semantics.md) : ce que signifie chaque instruction, la disposition, et ce qui se passe quand une clause est écrite deux fois.

### Éléments

- [Types d’éléments](element-kinds.md) : les types intégrés, ce que peut être le nom d’un type, et les avertissements pour un type ou une forme qui ne convient pas.
- [Vos propres types](your-own-kinds.md) : un type d’élément que déclare un document, avec sa base, sa forme, son apparence et ses compartiments.
- [Conteneurs et imbrication](containers.md) : quels éléments peuvent en contenir d’autres, comment une vue dessine et dispose un conteneur, ce qui n’en est pas un (les ports et les groupes), et l’imbrication sur le canevas.
- [Ce qui peut contenir d’autres éléments](what-can-contain-other-elements.md) : les types dont les éléments n’en contiennent pas d’autres.
- [Frontières](boundaries.md) : comment se dessine un élément qui a des enfants, sa taille, et ce qu’il a dans son coin.
- [Compartiments](compartments-and-ends.md) : les lignes de texte qu’un élément énumère dans son bloc, comme les attributs d’une classe, et comment un type déclare ses compartiments.

### Ports, éléments attachés et groupes

- [Ports](ports-and-groups.md) : les points au bord d’un élément où finissent des lignes, avec leur côté, leur ordre et leurs types.
- [Éléments attachés et lignes sur des lignes](attached-elements.md) : `on`, qui attache un élément à un autre ou à une ligne, et les lignes qui finissent sur une ligne.
- [L’appartenance à des groupes](belonging-to-groups.md) : `in`, pour les couloirs, les régions et les autres groupes qui traversent l’arbre des éléments.
- [Ensembles de catégories et arcs exclusifs](category-sets-and-exclusive-arcs.md) : deux formes dessinées à partir des lignes qui en font partie.

### Relations

- [Types de relations](relationship-kinds.md) : ce que signifie une ligne, les types qu’apportent les bibliothèques et les vôtres.
- [Les extrémités d’une relation](relationship-ends.md) : ce que `source` et `target` disent de chaque extrémité : un rôle, une multiplicité, la navigabilité, l’agrégation et les qualificateurs.
- [Interfaces fournies et requises](provided-and-required-interfaces.md) : les boules et les réceptacles d’UML, dessinés à partir des lignes vers une interface, ou des listes de noms dans le bloc d’un composant.

### Vues et scénarios

- [Vues](views-and-scenarios.md) : les vues d’un modèle et ce qu’elles incluent.
- [Scénarios](scenarios.md) : les scénarios et leurs étapes, dessinés en diagrammes de séquence ou sur des blocs.
- [Notations](notations.md) : `notation er:chen`, ce qu’une notation change dans une vue, et ce que dessinent les notations des bibliothèques ER et UML.
- [Notes et décorations](decorations-and-connectors.md) : les notes, le texte libre, les cadres et les légendes, qui appartiennent à une vue et l’annotent.
- [Flèches vers et depuis les décorations](decoration-arrows.md) : une ligne d’une note, d’un texte, d’un cadre ou d’une légende vers un élément ou vers une autre décoration.

### Épingles, éléments pivotés, tracés et connecteurs

- [Diagrammes libres](freeform.md) : les diagrammes dessinés à la main, qui gardent leur géométrie et leur apparence dans le texte.
- [Les épingles dans un conteneur](pins-inside-a-container.md) : à partir d’où compte le point d’un `pin … at`.
- [Éléments pivotés](turned-elements.md) : ce que `rotate` fait pivoter, et quelles indications il met de côté.
- [Tracés](routes.md) : les plis et les extrémités d’une ligne dans une vue fixe, et les lignes sur une même voie.
- [Connecteurs](connectors.md) : dessiner une longue ligne comme une paire de connecteurs avec libellé, ou comme un connecteur de renvoi vers une autre page.

### Styles, thèmes et formes

- [Styles et thèmes](styles-and-themes.md) : les thèmes, les blocs de style, leurs sélecteurs et leurs valeurs, et les couleurs.
- [Quel style l’emporte](which-style-wins.md) : l’ordre dans lequel s’appliquent les thèmes, les types et les blocs de style.
- [Styles prédéfinis](predefined-styles.md) : les étiquettes de couleur que possède chaque thème, et leurs échantillons.
- [Vos propres thèmes](your-own-themes.md) : un thème que déclare un document, avec ses clés et ses règles.
- [Clés de style des éléments](element-style-keys.md) : les clés de l’apparence d’un élément.
- [Clés de style des lignes](line-style-keys.md) : les clés d’une ligne, ses extrémités et l’endroit où se place son libellé.
- [Formes de base](base-shapes.md) : ce qu’accepte `shape`.

### Bibliothèques et modèles en plusieurs fichiers

- [Types d’éléments des bibliothèques](library-element-kinds.md) : les types qu’ajoute une bibliothèque, comme `acme:topic`, comment leurs éléments se dessinent, et ce qui est signalé.
- [Types des bibliothèques intégrées](built-in-library-kinds.md) : les types de C4, UML, BPMN, CMMN, DMN, ER, des organigrammes, d’AWS et de Google Cloud, et comment s’écrit le nom d’une bibliothèque.
- [Ce que dessinent les bibliothèques intégrées](library-drawings.md) : le dessin de chaque type de bibliothèque, et les tailles propres à certains.
- [Faits des types](kind-facts.md) : les clauses que déclare un type de bibliothèque, comme `trigger timer` : leurs types de valeurs, où elles s’écrivent, et ce qui est signalé.
- [Modèles en plusieurs fichiers](models-in-several-files.md) : `import "people.draw"`, ce qu’apporte une importation, les noms que partagent les fichiers, et d’où les applications lisent les fichiers importés.

### Propriétés et autres outils

- [Les propriétés que lit DiaDraw](libraries-and-facts.md) : les clés `drawio.` et `bpmn.` de `prop` que lit DiaDraw, et ce que conserve chacune.
- [Clés de propriétés supprimées](removed-property-keys.md) : les clés de propriétés `uml.` et `bpmn.` qui sont maintenant des clauses, des types et des faits, et comment s’écrit un attribut BPMN.
- [Diagrammes importés de draw.io](drawio-diagrams.md) : le thème `drawio`, et ce qu’écrit une importation.
- [Pièges pour les utilisateurs de Structurizr](gotchas-for-structurizr-users.md) : ce qui a le même aspect et un autre sens.

### Diagnostics et réécriture

- [Diagnostics](diagnostics.md) : comment une erreur est signalée, et les erreurs.
- [Avertissements](warnings.md) : les lignes qui ne feraient rien, ou autre chose que ce qu’elles disent, et la vérification de la notation.
- [Règles de réécriture](round-trip-rules.md) : comment une modification sur le canevas change le texte.

La [grammaire](../diadraw.grammar) est écrite à titre de référence. [Le code de DiaDraw](../guide/code.md#comment-le-texte-est-lu) dit comment le texte est lu, pour les personnes qui y travaillent.

<!-- repository-only -->

_Cette référence a été écrite avec l’IA. Vous avez trouvé une erreur ? [Dites-le-nous](https://github.com/nullptr-soft/diadraw/issues/new?template=feedback.yml)._

<!-- /repository-only -->

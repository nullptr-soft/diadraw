# Le DSL de DiaDraw

Une même grammaire sert à tous les types de diagrammes : un bloc `model`, à la manière de Structurizr, définit les éléments une seule fois, puis des blocs `view` les sélectionnent, les agencent et leur imposent des contraintes. Les fichiers portent l’extension `.draw` et font foi : les différences sont donc faciles à lire et à examiner dans Git.

La grammaire est spécifiée dans [`diadraw.grammar`](../diadraw.grammar), en notation Lezer. Elle sert de référence ; rien ne la compile. L’analyseur du noyau (`src/dsl/src/syntax.cpp`) est un analyseur descendant récursif, écrit à la main et tolérant aux erreurs. Il construit l’arbre décrit par cette grammaire, avec les mêmes noms de nœuds. `parse(source)` (`src/dsl/src/lower.cpp`) traduit l’arbre syntaxique en opérations sur le modèle et renvoie le modèle, des diagnostics avec ligne et colonne et une table de correspondance avec le texte source. `print(model)` produit le texte canonique ; pour tout fichier du corpus, le passage par `print` puis `parse` restitue le modèle inchangé.

Ce document est la référence du langage. Pour savoir à quoi servent les fonctionnalités et quand les utiliser, consultez le [guide d’utilisation](../guide/README.md). Les principes selon lesquels le langage est conçu sont dans [dsl-principles.md](../dsl-principles.md) (en anglais).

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
  layout layered direction right
  pin shop.db below shop.web    // written by a canvas drag
}
```

`->` trace un trait simple et `<->` un trait avec des pointes aux deux extrémités. Une relation peut aussi dire de quel type elle est, et le type apporte son dessin : `->>` est un flux **asynchrone** (raccourci de `-[async]->`, tracé en tirets), et `book -[uml:inherits]-> item` un héritage, tracé avec le triangle creux de la bibliothèque uml (voir [Types de relations](styles-and-themes.md#types-de-relations)). Dans le modèle, `-->` est une erreur qui indique `->>` et `->` ; dans un scénario, `-->` est une réponse (voir [Scénarios](views-and-scenarios.md#scénarios)).

Les mots qu’emploie cette référence :

- Un **élément** est une chose du modèle (`web = container …`) ; le canevas le dessine comme un **bloc**.
- Une **relation** relie deux éléments (`web -> db`) ; le canevas la dessine comme une **ligne**.
- Le **nom** d’un élément est l’identifiant avant `=` (`web`) ; son **libellé** est le texte entre guillemets après le type (`"Web app"`), que montre le canevas. Sans libellé, le nom est affiché, ou, pour un type de bibliothèque qui dessine son propre libellé ([`kindLabel`](../libraries.md#types-déléments)), le libellé du type. Son **identifiant** est le chemin de noms à points (`shop.web`), affiché comme Id dans l’inspecteur. Le modèle et le JSON gardent le libellé dans le champ `name`.
- Le **libellé** d’une relation est son texte entre guillemets (`"writes"`) ; son **nom** est l’identifiant facultatif avant `=` (`writes = web -> db`), qui devient son identifiant.
- Un **classificateur** (`classifier "…"`, autant de fois que nécessaire) est une courte ligne à côté du libellé d’un élément : ce qu’il est (`entity`) ou ce avec quoi il est construit (`Postgres`). Ce n’est pas le classificateur d’UML, qui désigne le type d’élément lui-même (une classe, une interface) ; c’est ici la ligne qu’UML appelle stéréotype et C4 technologie. Le dessin du type la montre : une classe ou un objet place `«entity, Java»` au-dessus de son nom, tout autre type `[React, TypeScript]` en dessous, un cadre `Shop [Kubernetes]` à côté, et une relation `[HTTPS]` sous son libellé, ou à sa place quand elle n’en a pas. Les types C4 (`person`, `system`, `container`, `component`, `database`, `queue` et ceux de la [bibliothèque c4](../libraries.md#bibliothèques-intégrées)) écrivent d’abord leur type, comme le fait C4 : `[Container: React, TypeScript]`, `Shop [Software System: Kubernetes]`, et `[Software System]` sans classificateur. Un type de bibliothèque peut écrire son libellé en premier de la même façon (`kindLabel`) : `gcp:cloudsql "Orders" classifier "PostgreSQL 15"` affiche `[Cloud SQL: PostgreSQL 15]`. Tout type UML le met entre guillemets, après le mot-clé propre au type s’il en a un : `uml:device "Phone" classifier "iOS"` affiche `«device, iOS»` au-dessus de son nom, et `a -[uml:merges]-> b classifier "deep"` est une flèche en tirets marquée `«merge, deep»`. Un mot-clé auquel UML donne un type propre s’écrit avec ce type, pas comme classificateur : `uml:enumeration`, pas `uml:class … classifier "enumeration"`, et `-[uml:includes]->`, pas `-[uml:depends]-> … classifier "include"`. Un classificateur qui est le mot-clé d’un type UML quelconque, quelle que soit la casse, donne un avertissement qui indique le type à écrire (`uml:node … classifier "device"` est un `uml:device`), et un classificateur qui répète le mot-clé de son propre type (`uml:device … classifier "device"`) un avertissement indiquant que le type le dessine déjà. Un type déclaré sur un type UML est vérifié comme celui-ci.

## Chapitres

- [Diagrammes à main levée](freeform.md): les diagrammes dessinés à la main ou importés de draw.io, qui gardent leur géométrie et leur apparence dans le texte.
- [Styles et thèmes](styles-and-themes.md): les blocs de style, les styles prédéfinis, vos propres thèmes et sortes, et les sortes de relations.
- [Vues et scénarios](views-and-scenarios.md): les vues d’un modèle et ce qu’elles incluent, et les scénarios dessinés en diagrammes de séquence.
- [Notes, décorations et connecteurs](decorations-and-connectors.md): les notes, légendes et autres décorations, et une longue ligne dessinée comme une paire de connecteurs.
- [Règles lexicales et grammaire](syntax.md): espaces, commentaires, identifiants, chaînes, nombres et mots-clés, et la grammaire informelle.
- [Sémantique](semantics.md): ce que signifie chaque instruction, et ce qui se passe quand une clause est écrite deux fois.
- [Compartiments, extrémités et `on`](compartments-and-ends.md): les compartiments, `on`, les lignes sur des lignes et les extrémités d’une ligne.
- [Ports et groupes](ports-and-groups.md): les ports, les interfaces fournies et requises, et les groupes, ensembles de catégories et arcs exclusifs.
- [Propriétés, sortes des bibliothèques et faits des sortes](libraries-and-facts.md): les propriétés que DiaDraw lit, les sortes des bibliothèques, les notations et les faits des sortes.
- [Références, diagnostics et aller-retour](references-and-diagnostics.md): comment on désigne une ligne, les diagnostics, les règles d’aller-retour et les pièges pour les utilisateurs de Structurizr.

## Questions ouvertes

Les travaux restant à faire sur le DSL et son édition depuis le canevas sont suivis dans le [carnet de tâches](../backlog.md#dsl).

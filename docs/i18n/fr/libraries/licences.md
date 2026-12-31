# Licences

Chaque bibliothèque nomme la licence de ses dessins dans `license`, sous forme d’expression SPDX. `lib build`, `lib add` et le générateur des bibliothèques intégrées la lisent et donnent à la bibliothèque un statut :

| Statut       | Cas                                                                | Ce qui se passe                                                 |
| ------------ | ------------------------------------------------------------------ | --------------------------------------------------------------- |
| `allowed`    | Une licence de la liste des licences permises, sans `licenseNotes` | La bibliothèque peut être fournie avec DiaDraw                  |
| `restricted` | Une licence de la liste des licences permises, avec `licenseNotes` | Un avertissement : convient à un usage local, n’est pas fournie |
| `disallowed` | Une des licences non permises, listées plus bas                    | `lib build` échoue                                              |
| `unknown`    | Tout le reste                                                      | Un avertissement : convient à un usage local, n’est pas fournie |

`licenseNotes` contient des conditions qui vont au-delà de la licence. Un manifeste sans `license` est une erreur.

`lib add` avec le dossier d’une bibliothèque la construit, elle échoue donc aussi sur une licence `disallowed`. Une archive déjà construite est ajoutée, avec un avertissement.

## La liste des licences permises

Ces licences sont permises : `MIT`, `MIT-0`, `Apache-2.0`, `BSD-2-Clause`, `BSD-3-Clause`, `ISC`, `0BSD`, `CC0-1.0`, `CC-BY-4.0` et `Unlicense`.

Une bibliothèque dont le manifeste dit `"license": "UNLICENSED"` et `"source": { "kind": "original" }` est permise aussi. La vérification la lit comme une œuvre originale de ce projet.

## Les licences non permises

Une licence est `disallowed` quand son nom commence par l’un de ceux-ci :

| Ce que fait la licence                                | Début du nom                          |
| ----------------------------------------------------- | ------------------------------------- |
| Interdit l’usage commercial                           | `CC-BY-NC`                            |
| Interdit les copies modifiées                         | `CC-BY-ND`                            |
| Est copyleft, ou limite qui peut exécuter le logiciel | `GPL`, `AGPL`, `LGPL`, `SSPL`, `BUSL` |
| Ne donne aucune licence                               | `proprietary`                         |

## Expressions avec AND et OR

`OR` sépare des possibilités, et `AND` réunit les termes d’une même possibilité. La casse ne compte pas, et un `+` à la fin d’un nom est ignoré.

| Statut       | L’expression                                                              | Exemple               |
| ------------ | ------------------------------------------------------------------------- | --------------------- |
| `allowed`    | Tous les termes d’une possibilité sont sur la liste des licences permises | `GPL-3.0-only OR MIT` |
| `disallowed` | Chaque possibilité a un terme non permis                                  | `MIT AND GPL-2.0`     |
| `unknown`    | Ni l’un ni l’autre                                                        | `MPL-2.0`             |

« Non permis » désigne ici l’un des noms du tableau ci-dessus, et non tout nom absent de la liste des licences permises.

## Les deux exceptions pour des fournisseurs

AWS et Google publient leurs icônes pour les diagrammes sans licence propre, et les bibliothèques intégrées les fournissent telles que publiées. Deux noms de licence sont donc `allowed`, chacun pour une seule bibliothèque intégrée :

| Nom de la licence                   | Permise pour                          |
| ----------------------------------- | ------------------------------------- |
| `LicenseRef-AWS-Architecture-Icons` | `aws` : [La bibliothèque aws](aws.md) |
| `LicenseRef-Google-Cloud-Icons`     | `gcp` : [La bibliothèque gcp](gcp.md) |

Le manifeste doit avoir le nom de cette bibliothèque, la page du fournisseur comme source et aucune condition supplémentaire. Dans toute autre bibliothèque, les deux noms sont `unknown`.

## Ce qui est fourni avec DiaDraw

Seules les bibliothèques `allowed` de `assets/builtin/` entrent dans les bibliothèques intégrées.

Les jeux de gabarits de draw.io sont `restricted` et ne sont pas fournis du tout. [Gabarits de draw.io](drawio-stencils.md) dit comment les construire vous-même. La note de décision [draw.io stencils are not shipped](../decisions/drawio-stencils-are-not-shipped.md) (en anglais) dit pourquoi.

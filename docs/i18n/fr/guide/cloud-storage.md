# Google Drive et OneDrive

DiaDraw ouvre et enregistre des diagrammes dans Google Drive et OneDrive, dans l’application web et dans l’application de bureau sur macOS, Linux et Windows. Un diagramme enregistré depuis une application s’ouvre dans les autres, car toutes utilisent le même emplacement dans chaque service.

## Où un diagramme peut se trouver

**File ▸ Open…** et **File ▸ Save as…** montrent une tuile pour chaque emplacement :

| Emplacement       | Contenu                                                                                                  |
| ----------------- | -------------------------------------------------------------------------------------------------------- |
| **This browser**  | Les diagrammes dans le stockage du navigateur lui-même. Effacer les données du site les supprime         |
| **This computer** | Un fichier `.draw` sur le disque. La tuile s’appelle **This tablet** ou **This phone** sur ces appareils |
| **Google Drive**  | Les fichiers `.draw` de My Drive (Mon Drive), après connexion                                            |
| **OneDrive**      | Les fichiers `.draw` du dossier **Apps › DiaDraw**, après connexion                                      |
| **URL**           | L’adresse web d’un fichier `.draw`, ou un lien de partage. Dans **Open…** seulement                      |

## Se connecter

Choisissez **Google Drive** ou **OneDrive** dans l’une des deux boîtes de dialogue, puis **Sign in to Google Drive** (ou **Sign in to OneDrive**). La page de connexion du service s’ouvre : dans une fenêtre surgissante dans l’application web, dans votre navigateur dans l’application de bureau. **Sign out** apparaît ensuite à la place.

| Application           | Combien de temps dure la connexion                                                                         |
| --------------------- | ---------------------------------------------------------------------------------------------------------- |
| Application web       | Le temps de l’onglet du navigateur. Après un rechargement vous restez connecté ; fermer l’onglet y met fin |
| Application de bureau | Jusqu’à la fermeture de la fenêtre. Chaque fenêtre se connecte séparément                                  |

## Ouvrir un diagramme

1. Choisissez **File ▸ Open…** puis l’emplacement.
2. Sous **Saved diagrams**, cliquez sur le nom du diagramme. Le plus récent est en premier.

Le diagramme remplace celui que vous modifiez, **Open…** vous interroge donc d’abord sur les modifications non enregistrées.

Dans l’application de bureau, **Open…** ne montre cette boîte de dialogue que dans une nouvelle fenêtre intacte. Dans une fenêtre qui contient déjà un diagramme, la commande choisit un fichier `.draw` sur le disque pour une nouvelle fenêtre. Pour y ouvrir un diagramme depuis un service, choisissez donc d’abord **File ▸ New**.

## Enregistrer un diagramme

1. Choisissez **File ▸ Save as…**.
2. Tapez le **Diagram name** et choisissez l’emplacement sous **Save to**.
3. Choisissez **Save**.

Le bouton affiche **Replace** quand l’emplacement contient déjà un diagramme de ce nom, et DiaDraw demande avant d’écraser un autre diagramme.

Ensuite, **File ▸ Save** (Ctrl+S, ⌘S sur Mac) enregistre dans le même diagramme à cet emplacement. Si la connexion a expiré entre-temps, la boîte de dialogue **Save as** s’ouvre sur ce service. Reconnectez-vous, puis enregistrez encore une fois.

## Renommer et supprimer

Dans **File ▸ Open…**, chaque diagramme de la liste a deux boutons :

| Bouton     | Ce qu’il fait                                                                                       |
| ---------- | --------------------------------------------------------------------------------------------------- |
| **Rename** | Transforme le nom en champ. Appuyez sur Entrée pour renommer, ou sur Échap pour garder l’ancien nom |
| **Delete** | Demande d’abord, puis met le diagramme dans la corbeille du service, d’où il peut être restauré     |

C’est la corbeille de Google Drive ou celle de OneDrive. **This browser** n’en a pas, un diagramme supprimé là est donc perdu.

Supprimer le diagramme ouvert laisse son texte dans l’éditeur, non enregistré.

## Partager une copie par lien

1. Choisissez **File ▸ Share link**.
2. Choisissez **Copy link**, et envoyez le lien.

Toute personne qui a le lien peut ouvrir une copie dans l’application web. Le lien contient tout le texte source, y compris les commentaires, les autres vues et les modifications non enregistrées. Les modifications ultérieures restent dans votre propre document.

DiaDraw crée le lien sur votre appareil, vous pouvez donc partager un fichier local sans vous connecter. Si le texte source dépasse 8 MiB, ou si une messagerie coupe un long lien, envoyez plutôt le fichier `.draw`.

## Où vont les diagrammes, et ce que DiaDraw peut voir

DiaDraw demande à chaque service l’accès le plus réduit qu’il propose :

| Service      | Ce que DiaDraw peut voir                                       | Où les diagrammes sont enregistrés                |
| ------------ | -------------------------------------------------------------- | ------------------------------------------------- |
| Google Drive | Seulement les fichiers que DiaDraw a lui-même créés ou ouverts | `<name>.draw` à la racine de My Drive (Mon Drive) |
| OneDrive     | Seulement le dossier propre à DiaDraw dans votre espace        | `<name>.draw` dans le dossier **Apps › DiaDraw**  |

DiaDraw ne peut donc pas lire vos autres fichiers. Les deux autorisations se nomment `drive.file` et `Files.ReadWrite.AppFolder`.

Dans OneDrive, les fichiers `.draw` que vous copiez vous-même dans **Apps › DiaDraw** apparaissent aussi dans DiaDraw. Dans Google Drive, seuls les fichiers enregistrés par DiaDraw y apparaissent.

## S’il est dit que DiaDraw n’est pas configuré

Une copie que quelqu’un a construite à partir du code source peut afficher « This copy of DiaDraw is not set up for Google Drive. » (ou OneDrive) à la place du bouton de connexion. La personne qui l’a construite peut [configurer les deux services](../cloud-storage-setup.md).

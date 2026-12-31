# Google Drive und OneDrive

DiaDraw öffnet und speichert Diagramme in Google Drive und OneDrive, in der Web-App und in der Desktop-App unter macOS, Linux und Windows. Ein Diagramm, das du in einer App gespeichert hast, lässt sich in den anderen öffnen, denn alle verwenden in jedem Dienst denselben Ort.

## Wo ein Diagramm liegen kann

**File ▸ Open…** und **File ▸ Save as…** zeigen eine Kachel für jeden Ort:

| Ort               | Inhalt                                                                                                                |
| ----------------- | --------------------------------------------------------------------------------------------------------------------- |
| **This browser**  | Diagramme im Speicher des Browsers selbst. Löschst du die Websitedaten, sind sie weg                                  |
| **This computer** | Eine `.draw`-Datei auf der Festplatte. Auf Tablets und Telefonen heißt die Kachel **This tablet** oder **This phone** |
| **Google Drive**  | `.draw`-Dateien in My Drive (Meine Ablage), nach einer Anmeldung                                                      |
| **OneDrive**      | `.draw`-Dateien im Ordner **Apps › DiaDraw**, nach einer Anmeldung                                                    |
| **URL**           | Die Webadresse einer `.draw`-Datei oder ein Link zum Teilen. Nur in **Open…**                                         |

## Anmelden

Wähle in einem der beiden Dialoge **Google Drive** oder **OneDrive** und dann **Sign in to Google Drive** (oder **Sign in to OneDrive**). Die eigene Anmeldeseite des Dienstes öffnet sich: in der Web-App in einem Pop-up, in der Desktop-App in deinem Browser. An derselben Stelle erscheint danach **Sign out**.

| App         | Wie lange die Anmeldung gilt                                                                            |
| ----------- | ------------------------------------------------------------------------------------------------------- |
| Web-App     | So lange wie der Browser-Tab. Nach einem Neuladen bleibst du angemeldet; schließt du den Tab, endet sie |
| Desktop-App | Bis sich das Fenster schließt. Jedes Fenster meldet sich selbst an                                      |

## Ein Diagramm öffnen

1. Wähle **File ▸ Open…** und dann den Ort.
2. Klicke unter **Saved diagrams** auf den Namen des Diagramms. Das neueste steht oben.

Das Diagramm ersetzt das, das du gerade bearbeitest, deshalb fragt **Open…** zuerst nach ungespeicherten Änderungen.

In der Desktop-App zeigt **Open…** diesen Dialog nur in einem neuen, unberührten Fenster. In einem Fenster, das schon ein Diagramm enthält, wählt der Befehl eine `.draw`-Datei von der Festplatte für ein neues Fenster. Um dort ein Diagramm aus einem Dienst zu öffnen, wähle also zuerst **File ▸ New**.

## Ein Diagramm speichern

1. Wähle **File ▸ Save as…**.
2. Gib den **Diagram name** ein und wähle unter **Save to** den Ort.
3. Wähle **Save**.

Auf der Schaltfläche steht **Replace**, wenn es an dem Ort schon ein Diagramm mit diesem Namen gibt, und DiaDraw fragt, bevor es ein anderes Diagramm überschreibt.

Von da an speichert **File ▸ Save** (Ctrl+S, ⌘S auf dem Mac) in dasselbe Diagramm an diesem Ort. Ist die Anmeldung bis dahin abgelaufen, öffnet sich der Dialog **Save as** bei diesem Dienst. Melde dich wieder an und speichere dann noch einmal.

## Umbenennen und löschen

In **File ▸ Open…** hat jedes Diagramm in der Liste zwei Schaltflächen:

| Schaltfläche | Was sie tut                                                                                                         |
| ------------ | ------------------------------------------------------------------------------------------------------------------- |
| **Rename**   | Macht aus dem Namen ein Feld. Drücke die Eingabetaste, um umzubenennen, oder Escape, um den alten Namen zu behalten |
| **Delete**   | Fragt zuerst und verschiebt das Diagramm dann in den Papierkorb des Dienstes, wo es sich wiederherstellen lässt     |

Das ist der Papierkorb von Google Drive oder der von OneDrive. **This browser** hat keinen, ein dort gelöschtes Diagramm ist also weg.

Löschst du das geöffnete Diagramm, bleibt sein Text ungespeichert im Editor.

## Eine Kopie per Link teilen

1. Wähle **File ▸ Share link**.
2. Wähle **Copy link** und verschicke den Link.

Wer den Link hat, kann eine Kopie in der Web-App öffnen. Der Link enthält den gesamten Quelltext, auch Kommentare, andere Ansichten und ungespeicherte Änderungen. Spätere Änderungen bleiben in deinem eigenen Dokument.

DiaDraw erstellt den Link auf deinem Gerät, du kannst also eine lokale Datei ohne Anmeldung teilen. Ist der Quelltext größer als 8 MiB oder schneidet eine Messenger-App einen langen Link ab, schicke stattdessen die `.draw`-Datei.

## Wohin Diagramme kommen und was DiaDraw sehen kann

DiaDraw bittet jeden Dienst um den geringsten Zugriff, den er anbietet:

| Dienst       | Was DiaDraw sehen kann                                         | Wo Diagramme gespeichert werden                                  |
| ------------ | -------------------------------------------------------------- | ---------------------------------------------------------------- |
| Google Drive | Nur die Dateien, die DiaDraw selbst erstellt oder geöffnet hat | `<name>.draw` auf der obersten Ebene von My Drive (Meine Ablage) |
| OneDrive     | Nur den eigenen Ordner von DiaDraw in deinem Speicher          | `<name>.draw` im Ordner **Apps › DiaDraw**                       |

DiaDraw kann deine anderen Dateien also nicht lesen. Die beiden Berechtigungen heißen `drive.file` und `Files.ReadWrite.AppFolder`.

In OneDrive erscheinen in DiaDraw auch `.draw`-Dateien, die du selbst nach **Apps › DiaDraw** kopierst. In Google Drive erscheinen nur die Dateien, die DiaDraw gespeichert hat.

## Wenn es heißt, dass DiaDraw nicht eingerichtet ist

Eine Kopie, die jemand aus dem Quellcode gebaut hat, zeigt statt der Anmeldeschaltfläche vielleicht „This copy of DiaDraw is not set up for Google Drive.“ (oder OneDrive). Wer sie gebaut hat, kann [die beiden Dienste einrichten](../cloud-storage-setup.md).

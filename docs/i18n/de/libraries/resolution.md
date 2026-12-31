# Eine Bibliothek finden

Zu jedem `import` muss DiaDraw die Bibliothek finden, die es nennt. Es sucht an drei Stellen, in dieser Reihenfolge, und nimmt die erste, die eine passende Version hat:

| Reihenfolge | Wo es sucht                  | Welche Version es nimmt                                             |
| ----------- | ---------------------------- | ------------------------------------------------------------------- |
| 1           | Die Lockdatei                | Die, die `diadraw-lock.json` für genau dieses `name@range` festlegt |
| 2           | Der Cache                    | Die höchste, die in den Bereich fällt                               |
| 3           | Die eingebauten Bibliotheken | Die höchste, die in den Bereich fällt                               |

Nichts davon benutzt das Netz.

## Die Lockdatei

Die Lockdatei ist die nächstgelegene `diadraw-lock.json`: im Ordner des Dokuments oder in einem Ordner darüber. [`diadraw lib add`](commands.md) schreibt sie.

Eine Festlegung gilt für das `name@range`, wie es das Dokument schreibt, und nur, solange der Cache oder die eingebauten Bibliotheken die festgelegte Version haben. Nimm eine Lockdatei, die `team-shapes@^0.1.0` auf 0.1.0 festlegt, und einen Cache, der auch 0.1.1 hat:

| Das Dokument importiert | Es bekommt | Weil                                                   |
| ----------------------- | ---------- | ------------------------------------------------------ |
| `team-shapes@^0.1.0`    | 0.1.0      | Die Lockdatei legt dieses `name@range` fest            |
| `team-shapes@^0.1`      | 0.1.1      | Dafür ist nichts festgelegt, also die höchste im Cache |

## Der Cache

Der Cache ist ein Ordner, der ein JSON-Bundle pro Version einer Bibliothek enthält. Er ist `$DIADRAW_CACHE`, sonst `$XDG_CACHE_HOME/diadraw/libraries`, sonst `~/.cache/diadraw/libraries`.

`diadraw lib add` und `diadraw lib install` füllen ihn, und `diadraw lib list` zeigt, was er enthält: siehe [Die Befehle von diadraw lib](commands.md).

## Eine Bibliothek, die nicht gefunden wird

Eine Bibliothek, die an keiner der drei Stellen ist, wird nicht heruntergeladen, ebenso wenig eine, deren Datei dort nicht lesbar ist. Das Dokument bekommt eine Warnung, die sagt, was du ausführen sollst:

| Der Fall                                                            | Die Warnung                                                                                                                                       |
| ------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------- |
| Es ist keine Version der Bibliothek da                              | Library nope is not installed; run `diadraw lib add nope@^1`                                                                                      |
| Es sind Versionen da, aber keine fällt in den Bereich               | No installed version of c4 matches ^2 (have 1.0.0); run `diadraw lib add`                                                                         |
| Eine Version fällt in den Bereich, aber ihre Datei ist nicht lesbar | Version 0.1.0 of team-shapes is installed, but DiaDraw cannot read its file; add the library again from its folder or file with `diadraw lib add` |

Der Rest des Dokuments wird so gezeichnet, wie es unter [Namen, die nicht gefunden werden](importing.md#namen-die-nicht-gefunden-werden) steht.

## Welche Apps die Lockdatei und den Cache lesen

| Die App                                                        | Die Bibliotheken, die sie hat                           |
| -------------------------------------------------------------- | ------------------------------------------------------- |
| Die CLI                                                        | Die aus der Lockdatei und dem Cache und die eingebauten |
| Die VS-Code-Erweiterung, ihre Vorschau und ihr Language Server | Dieselben                                               |
| Web-App und Desktop-App                                        | Die eingebauten                                         |

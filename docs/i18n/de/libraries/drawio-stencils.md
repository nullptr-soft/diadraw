# draw.io-Schablonen

draw.io hält die meisten seiner Symbole in etwa 200 **Schablonensätzen**: AWS, Azure, Cisco, Flussdiagramm-Formen und mehr. DiaDraw liefert sie nicht mit, weil [ihre Lizenz](#was-die-lizenz-erlaubt) einschränkt, wo sie verwendet werden dürfen. Eine eigene Kopie kannst du wie jede Bibliothek verwenden.

Ein Satz ist eine Bibliothek mit dem Namen `drawio-<set>`, etwa `drawio-aws4` oder `drawio-cisco19`:

```
import "drawio-aws4@^32" as aws4

style fn { shape aws4:lambda_function }

model {
  fn = component "Handler"
}
```

Für die meisten AWS-Symbole und für die aktuellen Produkte von Google Cloud brauchst du keinen Satz. Die eingebauten Bibliotheken [aws](aws.md) und [gcp](gcp.md) haben sie, und der Import aus draw.io schreibt diese.

## Was die Lizenz erlaubt

draw.io steht unter der Apache-Lizenz 2.0, und seine Schablonen haben eine weitere Einschränkung. Ohne schriftliche Erlaubnis dürfen weder sie noch die Bibliotheken, in die du sie umwandelst, in diesen Produkten verwendet, in sie eingebaut oder zur Verwendung mit ihnen verbreitet werden:

- Produkte von Atlassian,
- Produkte aus dem Marktplatz oder dem Plugin-Ökosystem von Atlassian.

Die Einschränkung gilt nicht für die Diagramme, die du erstellst und exportierst. Die Symbole von AWS, Azure, Cisco und anderen Anbietern unterliegen außerdem deren Markenbedingungen. Den vollen Text enthält `assets/NOTICE` im Repository von DiaDraw.

## Zwei Wege, die Sätze zu verwenden

|                                                                 | Alle Sätze, in einem Ordner            | Einige Sätze, von dir umgewandelt |
| --------------------------------------------------------------- | -------------------------------------- | --------------------------------- |
| Du brauchst                                                     | Eine Kopie des Repositorys von DiaDraw | Die Schablonendatei von draw.io   |
| Version von draw.io                                             | 32.6.9                                 | Die deiner Kopie                  |
| [Der Import aus draw.io](#aus-drawio-importieren) verwendet sie | Ja                                     | Nein                              |

Beide funktionieren in der CLI, in VS Code und in den Paketen für Python und Node.js. Die Web-App und die Desktop-App haben nur die eingebauten Bibliotheken und können die Sätze deshalb nicht verwenden.

### Alle Sätze, in einem Ordner

Der Ordner `assets/drawio/` im Repository von DiaDraw hat 204 Sätze mit 9.088 Formen. Er ist zum Bauen und Testen von DiaDraw da. Setze `DIADRAW_DRAWIO` auf deine Kopie davon:

```bash
export DIADRAW_DRAWIO=~/diadraw/assets/drawio
diadraw lib list
```

`lib list` listet dann jeden Satz auf. Gemeint ist der Ordner, der `index.json.gz` und `sets/` enthält.

Um einen Satz von da an ohne die Variable zu verwenden, füge ihn auf jedem Computer einmal hinzu, während die Variable gesetzt ist:

```bash
diadraw lib add "drawio-aws4@^32"
```

Ein Programm, das `@diadraw/wasm` verwendet, übergibt den Ordner an `setFileSystem(fs, { drawio: '…' })`. Das genügt zum Zeichnen von Dokumenten. Sein `importDiagram` braucht `loadDrawioIndex` und `stencils: true`.

### Einige Sätze, von dir umgewandelt

Die Schablonendatei von draw.io ist `src/main/webapp/js/stencils.min.js` in seinem Repository, `github.com/jgraph/drawio`. Wandle die Sätze um, die du willst, und füge jeden hinzu:

```bash
diadraw lib build --drawio stencils.min.js --set cisco19,azure -o libs
diadraw lib add libs/drawio-cisco19-1.0.0.json
```

- [`lib add`](commands.md) gibt die Zeile `import` für dein Dokument aus.
- Eine einzelne Datei ergibt Version 1.0.0, zu der `^32` nicht passt. In einer Kopie des Repositorys von draw.io ergibt `stencils.min.js` die Version von draw.io.
- Ohne `--set` wird jeder Satz umgewandelt.
- Statt `stencils.min.js` geht auch die `.xml`-Datei eines einzelnen Satzes.

Der Text einer Schablone, ihre Bilder und andere Schablonen darin werden nicht gezeichnet. Formen, die draw.io per Code zeichnet, sind keine Schablonen, deshalb hat sie kein Satz.

## Aus draw.io importieren

Der Import in der CLI und in den Paketen für Python und Node.js verwendet den Ordner mit den Sätzen für die Symbole von draw.io:

| Das Symbol                                     | Mit dem Ordner                         | Ohne den Ordner                                         |
| ---------------------------------------------- | -------------------------------------- | ------------------------------------------------------- |
| Eines, das die Bibliothek `aws` oder `gcp` hat | Die Art aus dieser Bibliothek          | Dasselbe                                                |
| Ein anderes, das ein Satz hat                  | Die Schablone, in den Farben der Zelle | Ein einfacher Kasten mit Symbol in den Farben der Zelle |
| Eines, das kein Satz hat                       | Ein einfacher Kasten mit Symbol        | Dasselbe                                                |

Flussdiagramm-Symbole und Grundformen wie Rechtecke werden in beiden Fällen zu DiaDraws eigenen Formen.

Das Dokument importiert dann die Sätze, die es verwendet, mit `^32`. Wer es zeichnet, braucht sie ebenfalls aus dem Ordner: Ein Satz, den du selbst umwandelst, nimmt die Farben der Zelle nicht an.

Der Import in VS Code, in der Web-App und in der Desktop-App arbeitet immer so wie ohne den Ordner.

[Der Code von DiaDraw](../guide/code.md#die-schablonen-von-drawio) sagt, wie der Ordner `assets/drawio/` neu erstellt wird.

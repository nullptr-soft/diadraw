# Diagramy w Confluence

DiaDraw dla Confluence Cloud dodaje do stron Confluence makro **DiaDraw diagram**. Tekst diagramu piszesz w edytorze makra, a strona pokazuje diagram. Tekst jest zapisany w makrze, więc każdy, kto może edytować stronę, może otworzyć diagram i go zmienić.

Diagram rysuje się w przeglądarce czytelnika, tym samym silnikiem co w aplikacjach. Jest to aplikacja Atlassian Forge bez własnego serwera: tekst diagramu zostaje w Twojej witrynie Confluence.

```diadraw render
model {
  author = person "Author"
  confluence = system "Confluence page" {
    macro = container "DiaDraw macro" classifier "Forge app"
    core = container "DiaDraw core" classifier "WebAssembly"
  }
  author -> confluence.macro "writes the text"
  confluence.macro -> confluence.core "draws it in the browser"
}

view page of confluence {
  include *
  layout direction right
}
```

## Dodawanie diagramu

1. Otwórz stronę do edycji, wpisz `/diadraw` i wybierz **DiaDraw diagram**. Edytor otwiera się z małym przykładem.
2. Zastąp przykład swoim diagramem. Tekst jest po lewej, a rysunek po prawej zmienia się podczas pisania.
3. Wybierz **View** do pokazania, gdy tekst ma więcej niż jeden widok, oraz **Theme**.
4. Naciśnij **Save** albo Ctrl+S (⌘S na Macu). **Cancel** zostawia makro bez zmian.

Aby później zmienić diagram, zaznacz makro w edytorze strony i naciśnij jego przycisk **Edit**.

## Edytor

Panel tekstu jest taki sam jak w aplikacji internetowej, z numerami wierszy i kolorami składni, więc pracuje się w nim tak samo:

| Aby                       | Zrób to                                                                                                                |
| ------------------------- | ---------------------------------------------------------------------------------------------------------------------- |
| Zobaczyć, co jest nie tak | Błędy są podkreślone w tekście i wymienione pod nim z wierszem i kolumną. Kliknij błąd na liście, aby do niego przejść |
| Dokończyć słowo           | Pisz dalej: [uzupełnianie](completion.md) proponuje to, co pasuje                                                      |
| Znaleźć tekst             | Ctrl+F albo ⌘F na Macu                                                                                                 |
| Uporządkować tekst        | **Format source**, Shift+Alt+F. Jego [ustawienia](formatting.md) są w menu **⋯** obok **Source**                       |
| Zwinąć blok               | Kliknij `⌄` na marginesie jego pierwszego wiersza (zobacz [Zwijanie bloków w tekście](folding.md))                     |

Dopóki tekst ma błędy, rysunek pozostaje taki, jaki był ostatnio, tylko przygaszony. W ciemnym motywie strony ciemny jest też panel tekstu.

## Wybór motywu

Lista **Theme** zawiera [motywy wbudowane](themes.md#wbudowane-motywy) i motywy zadeklarowane w Twoim tekście. Nie ma własnego ustawienia: zmienia tekst, więc to tekst pozostaje pełnym opisem diagramu.

| Co wybierasz                              | Co dzieje się w tekście                                         |
| ----------------------------------------- | --------------------------------------------------------------- |
| Motyw                                     | Pojawia się wiersz `theme`, taki sam, jaki można wpisać ręcznie |
| `default`                                 | Wiersz `theme` znika                                            |
| Motyw, gdy widok ma własny wiersz `theme` | Zmienia się ten wiersz                                          |

## Import diagramów Mermaid, PlantUML i innych

**Import…** zamienia diagram z innego narzędzia na tekst DiaDraw. Odczytuje Mermaid, PlantUML, DSL Structurizr, draw.io, BPMN 2.0, DMN i CMMN 1.1.

1. Naciśnij **Import…**.
2. Wklej diagram albo wybierz plik. Ustaw **Format**; dla pliku edytor wybiera go na podstawie nazwy.
3. Naciśnij **Import**.

Import zastępuje tekst w edytorze, a Ctrl+Z przywraca poprzedni. To, czego nie udało się przenieść, jest wymienione pod edytorem, więc możesz dodać to ręcznie. To szybki sposób na przeniesienie diagramów z makr Mermaid lub PlantUML do DiaDraw.

## Zapisywanie diagramu jako obrazu

Najedź na diagram na stronie, a w jego rogu pojawią się dwa przyciski. **SVG** i **PNG** zapisują diagram jako plik o nazwie widoku. PNG jest dwa razy większy od diagramu, żeby był ostry na slajdach.

## Eksport strony

Eksport Confluence do PDF i Worda nie może uruchomić aplikacji. Makro pokazuje w nim tekst diagramu jako blok kodu, pod słowami **DiaDraw diagram**. Gdy eksport ma pokazywać rysunek, zapisz diagram jako SVG lub PNG i dołącz go do strony.

## Publikowanie diagramów z repozytorium

Gdy Twoje diagramy są plikami `.draw` w repozytorium, publikuj je na stronie zamiast wklejać do makr. Narzędzie rysuje każdy widok każdego pliku jako SVG i dołącza go do strony:

| Plik ma                  | Nazwa załącznika                                    |
| ------------------------ | --------------------------------------------------- |
| Jeden widok albo żadnego | `checkout.svg`                                      |
| Kilka widoków            | `checkout-<view>.svg`, po jednym dla każdego widoku |

Ponowna publikacja dodaje nową wersję każdego załącznika, którego rysunek się zmienił, a pozostałe pomija, więc obrazy na stronie nadążają za repozytorium.

Wstaw załącznik na stronę raz, a następne publikacje zaktualizują go w tym samym miejscu. Użyj wyboru obrazów w Confluence albo dodaj `--insert`, a obraz każdego nowego załącznika pojawi się na końcu strony.

### Z terminala

Gdy repozytorium jest zbudowane (zobacz [README aplikacji](../../src/apps/confluence/README.md)):

```bash
export CONFLUENCE_BASE_URL=https://example.atlassian.net
export CONFLUENCE_EMAIL=you@example.com
export CONFLUENCE_API_TOKEN=…   # from id.atlassian.com, Security, API tokens
node path/to/diadraw/src/apps/confluence/dist/cli.js publish docs/diagrams/*.draw --page 123456 --insert
```

| Opcja           | Do czego służy                                                       |
| --------------- | -------------------------------------------------------------------- |
| `--page <id>`   | Strona, do której dołączyć pliki: liczba w jej adresie, po `/pages/` |
| `--view <name>` | Publikuje tylko ten widok; powtórz opcję dla kilku                   |
| `--insert`      | Dodaje obraz każdego nowego załącznika na końcu strony               |
| `--dry-run`     | Rysuje pliki i wypisuje załączniki bez łączenia się z Confluence     |

Plik z błędami zatrzymuje publikację i je wypisuje, tak jak `diadraw check`. Witrynę i konto można też podać jako `--base-url` i `--email`. Token jest czytany tylko z `CONFLUENCE_API_TOKEN`, więc nie trafia do historii powłoki.

### W GitHub Actions

Akcja `DiaDraw to Confluence` robi to samo przy każdym wypchnięciu zmian. Konto i jego token API trzymaj w sekretach repozytorium:

```yaml
name: Diagrams to Confluence
on:
  push:
    branches: [main]
    paths: ['docs/diagrams/**']
jobs:
  publish:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - uses: nullptr-soft/diadraw/src/apps/confluence@main
        with:
          files: docs/diagrams/**/*.draw
          page-id: '123456'
          base-url: https://example.atlassian.net
          email: ${{ secrets.CONFLUENCE_EMAIL }}
          api-token: ${{ secrets.CONFLUENCE_API_TOKEN }}
```

Dwa kolejne wejścia odpowiadają opcjom z terminala: `views`, lista nazw widoków oddzielonych spacjami, oraz `insert: 'true'`.

Akcja buduje silnik DiaDraw przy każdym uruchomieniu, co trwa kilka minut, dopóki silnik nie zostanie opublikowany jako pakiet.

## Instalacja aplikacji

Aplikacji nie ma jeszcze w Atlassian Marketplace. Administrator witryny instaluje ją z repozytorium DiaDraw narzędziem wiersza poleceń Forge; kroki opisuje [src/apps/confluence/README.md](../../src/apps/confluence/README.md).

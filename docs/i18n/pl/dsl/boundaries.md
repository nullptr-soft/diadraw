# Granice

Element z dziećmi jest rysowany jako granica wokół nich, niezależnie od kształtu:

```
model {
  shop = system "Shop" {
    web = container "Web app"
    orders = database "Orders"
  }
}
```

`shop` to prostokąt z linią kreskowaną wokół `web` i `orders`, ze swoją nazwą na górze. Co może zawierać inne elementy, mówi strona [Kontenery i zagnieżdżanie](containers.md).

## Co jest rysowane inaczej

Te elementy nie są rysowane jako granica:

| Element z dziećmi, który                                                                | Jest rysowany jako                                                           |
| --------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------- |
| Ma własny wygląd w motywie `drawio`                                                     | Ten wygląd                                                                   |
| Ma kształt `frame`, `lifeline` lub `swimlane`                                           | Ten kształt                                                                  |
| Ma kształt `looplimit`                                                                  | Pętla z ograniczeniami nad dziećmi i pod nimi                                |
| Jest rodzaju z UML, który zawiera inne elementy we własnym rysunku: pakiet, węzeł, stan | [Rysunek jego rodzaju](library-drawings.md#rodzaje-uml-które-zawierają-inne) |
| Ma wiersze przegródek                                                                   | Ramka z nimi pod nazwą (zobacz [Przegródki](compartments-and-ends.md))       |
| Ma kształt `octagon` lub `folder`, nadany przez jeden z jego rodzajów                   | Ten kształt, który zachowuje wokół dzieci                                    |
| Jest `table`, której wszystkie dzieci to `row` lub porty                                | Tabela, z dziećmi jako wierszami pod nazwą                                   |

Rodzaj, który nadaje `octagon` lub `folder`, pochodzi z biblioteki, jak `cmmn:stage` i `cmmn:caseplan`, albo z dokumentu. Teczka z prostokątną zakładką ma swoją nazwę w zakładce.

`octagon` lub `folder` nadany tylko przez blok stylu rysuje granicę, tak jak `hexagon` lub `cylinder` z bloku stylu.

## Tabela i jej wiersze

`table`, której wszystkie dzieci to wiersze, to na przykład `er:entity` i jej `er:attribute`. Tabela sama ustala miejsce i rozmiar wiersza:

- `pin`, `size` lub `rotate` dla wiersza oraz `route` dla linii do niego są zgłaszane jako zignorowane.
- Przeciąganie wiersza na płótnie nic nie robi.

Port na wierszu czyni z tabeli zwykły kontener, bo wiersz nie ma dla niego własnej krawędzi.

## Rozmiar kontenera

`size` w widoku dla elementu z dziećmi to najmniejszy rozmiar, jaki zajmuje jego prostokąt.

- Nigdy nie jest mniejszy niż jego dzieci z odstępem wokół nich ani niż [jego tytuł](#jak-szeroka-jest-granica).
- Dodatkowe miejsce powstaje po prawej i na dole, więc dzieci zachowują swoje miejsce pod nazwą.
- `size`, który w żadnym kierunku nie przekracza tego rozmiaru, nic nie robi i jest zgłaszany jako zignorowany.

Kontener przypięty w widoku fixed ma dokładnie podany rozmiar: z przypięcia, a jeśli tam go nie ma, ze swojego `size`, nawet mniejszy niż jego dzieci. Bez żadnego z nich jest tak duży, jak wymagają dzieci.

## Co jest w rogu

| Granica dla                                   | Pokazuje                                                              | Gdzie                |
| --------------------------------------------- | --------------------------------------------------------------------- | -------------------- |
| Rodzaju z biblioteki, który ma własny rysunek | Ten rysunek z nazwą za nim: flagę dla `aws:region`                    | W lewym górnym rogu  |
| Elementu bez takiego rysunku                  | Miniaturę kształtu, jaki element miałby sam, w jego własnych kolorach | W prawym górnym rogu |

Rysunek rodzaju z biblioteki jest pomijany, gdy element ma wiersze przegródek (zobacz [Jak rysowany jest rodzaj](../libraries/kind-looks.md#element-z-dziećmi)).

Miniatura to walec dla `database`, leżący walec dla `queue`, `hexagon` lub `cloud` z bloku stylu albo prostokąt klasy UML z przegródką nazwy.

Zwykły prostokąt (`system`, `container`) nie ma miniatury, bo sama granica już nim jest. Nie ma jej też kształt, który obramowuje, opisuje lub zastępuje inne: tekst, obraz, osoba, tabela, która zawiera nie tylko wiersze.

Miniatura jest pomijana, gdy się nie mieści: w prostokącie zbyt wąskim lub zbyt niskim, by stanęła obok tytułu, albo gdy dziecko sięga do wiersza nagłówka.

## Jak szeroka jest granica

Granica bez rysunku rodzaju z biblioteki oraz własny rysunek rodzaju z UML są co najmniej tak szerokie jak ich tytuł, z miniaturą lub ikoną w rogu (dla `uml:component`) obok niego, jeśli ją mają.

Tytuł to nazwa i wiersz słowa kluczowego, bez tekstu rodzaju przy `kindText false`.

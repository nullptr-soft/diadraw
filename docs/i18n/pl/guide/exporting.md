# Eksport diagramu

**File ▸ Export** zapisuje diagram jako SVG, PNG, PDF, draw.io lub BPMN. Okno pokazuje bieżący widok i pyta o trzy rzeczy:

| Pyta o        | Co wiedzieć                                                                                  |
| ------------- | -------------------------------------------------------------------------------------------- |
| **File name** | Na początku jest to nazwa diagramu. Wpisz nazwę bez rozszerzenia; format dodaje własne       |
| **Format**    | SVG i PNG mieszczą jeden widok. PDF, draw.io i BPMN mają po stronie na każdy dołączony widok |
| **Include**   | Bieżący widok albo wszystkie widoki                                                          |

Wszystkie widoki jako SVG lub PNG dają po jednym pliku na widok. Jego nazwa to nazwa pliku, łącznik i widok: `shop-Containers.svg`, `shop-Components.svg`.

## Dokąd trafiają pliki

| Aplikacja             | Jeden plik                              | Kilka plików                                          |
| --------------------- | --------------------------------------- | ----------------------------------------------------- |
| Aplikacja internetowa | Pobiera go przeglądarka                 | Przeglądarka pobiera każdy z nich                     |
| Aplikacja na komputer | Otwiera się okno zapisu z wpisaną nazwą | Wybierasz folder; aplikacja pyta, zanim zastąpi pliki |

## PDF

Każda strona ma rozmiar swojego widoku i pozostaje ostra przy każdym powiększeniu. Tekst ma czcionkę, której diagram używa na płótnie, i można go zaznaczać, przeszukiwać i kopiować.

Kilka rzeczy trafia do pliku jako obrazy, w rozdzielczości 288 punktów na cal, bo PDF nie może ich zawierać jako rysunków lub tekstu:

- nazwy po chińsku, japońsku, koreańsku, arabsku lub hebrajsku oraz emoji
- tekst we własnej czcionce (`fontFamily`) innej niż Helvetica i Arial
- kształty z bibliotek i importowane obrazy z gradientami, cieniami lub zdjęciami

Wyglądają tak jak na płótnie, ale ich tekstu nie da się zaznaczyć.

## draw.io

Komponent UML, który wymienia swoje interfejsy, staje się w draw.io klasą z wierszem na każdą nazwę. Taka klasa nie może zawierać innych elementów, więc komponent z elementami w środku jest eksportowany bez tych list. Aplikacja mówi o tym po eksporcie.

Widok, którego notacja rysuje elementy modelu w innych miejscach, na przykład `er:chen` lub `uml:interfacelists`, jest eksportowany tak, jak jego biblioteka rysuje go bez tej notacji. Aplikacja mówi także o tym.

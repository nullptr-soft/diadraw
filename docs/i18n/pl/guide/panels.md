# Ukrywanie tekstu i właściwości

Aplikacja internetowa i aplikacja na komputer pokazują tekst po lewej, płótno pośrodku, a panel Properties po prawej. Ukryj jedną ze stron, aby dać płótnu całe okno, na przykład do prezentacji diagramu albo do rysowania na małym ekranie.

Na Macu naciskaj ⌘ tam, gdzie ta strona podaje Ctrl, i ⌥ tam, gdzie podaje Alt.

## Tekst i płótno

Przełącznik pośrodku górnego paska decyduje, co pokazuje okno. Te same trzy możliwości ma **View ▸ Workspace**.

| Obszar roboczy | Okno pokazuje     |
| -------------- | ----------------- |
| **Source**     | Sam tekst         |
| **Split**      | Tekst obok płótna |
| **Canvas**     | Samo płótno       |

Ctrl+B ukrywa tekst i pokazuje go ponownie: ze **Split** lub **Source** przechodzi do **Canvas**, a z **Canvas** do **Split**.

W trybie **Split** przeciągnij granicę między tekstem a płótnem, aby zmienić szerokość tekstu. Po ukryciu tekst wraca z tą samą szerokością.

Ukryty panel tekstu nadal działa. Diagram dalej jest rysowany z tekstu, więc zmiana na płótnie do niego trafia, a Undo ją cofa. Jeśli przy ukrywaniu kursor był w tekście, klawisze trafiają do płótna.

## Panel Properties

Panel pokazuje właściwości tego, co jest zaznaczone na płótnie. Gdy nic nie jest zaznaczone, pokazuje właściwości diagramu i widoku. Zaznaczenie czegoś nie otwiera panelu.

| Aby                     | Zrób to                                                                                                             |
| ----------------------- | ------------------------------------------------------------------------------------------------------------------- |
| Pokazać lub ukryć panel | Wybierz **View ▸ Properties**, naciśnij Ctrl+Alt+B albo użyj przycisku Properties na prawym końcu paska nad płótnem |
| Zamknąć go              | Kliknij × w jego nagłówku                                                                                           |
| Zmienić jego szerokość  | Przeciągnij jego granicę z płótnem                                                                                  |
| Zostawić go otwartym    | Kliknij pinezkę w jego nagłówku albo wybierz **View ▸ Pin Properties**                                              |

Pinezka decyduje, co z panelem robi Escape na płótnie lub kliknięcie pustego płótna:

| Pinezka   | Panel                                                    |
| --------- | -------------------------------------------------------- |
| Wyłączona | Zamyka się                                               |
| Włączona  | Zostaje otwarty i pokazuje właściwości diagramu i widoku |

- Okno o szerokości co najmniej 1400 pikseli otwiera się z pokazanym i przypiętym panelem. Węższe otwiera się z zamkniętym panelem.
- Przypięty panel, który zamkniesz, jest nadal przypięty, gdy go znów otworzysz.
- **View ▸ Pin Properties** jest dostępne, gdy panel jest pokazany.

## Co zachowuje okno

Każde okno ma własny obszar roboczy, szerokości paneli i pinezkę. Nic z tego nie jest zapisywane w tekście diagramu. Okno otwarte lub wczytane ponownie znów zaczyna od **Split**, z początkowymi szerokościami paneli.

Okno węższe niż 980 pikseli jest ułożone dla małego ekranu:

- **Split** umieszcza płótno nad tekstem.
- Panel Properties otwiera się na płótnie i nie ma pinezki.
- Menu są pod przyciskiem ☰ w lewym górnym rogu.

## Prezentacja

Wybierz **View ▸ Present**, kliknij przycisk Present w prawym górnym rogu albo naciśnij Ctrl+Enter. Widok wypełnia ekran, powiększony lub pomniejszony tak, by się zmieścił, z małym paskiem pod spodem. Pasek podaje nazwę widoku i jego miejsce wśród widoków, na przykład `2 / 3`.

| Aby                                 | Zrób to                                                                 |
| ----------------------------------- | ----------------------------------------------------------------------- |
| Przejść do następnego widoku        | Naciśnij →, Page Down lub spację albo kliknij na pasku strzałkę w prawo |
| Przejść do poprzedniego widoku      | Naciśnij ← lub Page Up albo kliknij na pasku strzałkę w lewo            |
| Powiększyć lub pomniejszyć          | Naciśnij + lub - albo kliknij **+** lub **−** na pasku                  |
| Zmienić powiększenie przy wskaźniku | Przytrzymaj Ctrl i przewijaj albo rozsuń lub zsuń palce na gładziku     |
| Przesunąć powiększony widok         | Przeciągnij go albo przewiń                                             |
| Znów dopasować widok do ekranu      | Naciśnij 0 albo kliknij na pasku poziom powiększenia                    |
| Zakończyć prezentację               | Naciśnij Escape albo kliknij **Exit** na pasku                          |

Po ostatnim widoku następuje pierwszy, a każdy widok zaczyna dopasowany do ekranu. Działają też klawisze powiększenia z edytora. Po zakończeniu wracasz do edycji widoku, który był na ekranie, a prezentacja niczego nie zmienia w tekście.

## Gdzie leży diagram

Gdy aplikacja otwiera diagram albo gdy wybierasz inny widok, widać cały widok:

- Diagram większy niż płótno jest pomniejszany tak, by się zmieścił.
- Mniejszy jest rysowany w skali 100%.
- Jeden i drugi zostaje pośrodku płótna, gdy zmienia się rozmiar okna lub paneli.

Powiększenie ustawia się w lewym dolnym rogu płótna, a te same polecenia ma menu **View**.

| Kontrolka          | Co robi                                                                  | Klawisze        |
| ------------------ | ------------------------------------------------------------------------ | --------------- |
| **−** i **+**      | Pomniejszają i powiększają                                               | Ctrl+- i Ctrl+= |
| Wartość procentowa | Wraca do 100%                                                            | Ctrl+0          |
| **Fit view**       | Dopasowuje widok i utrzymuje dopasowanie, gdy zmienia się rozmiar płótna | Ctrl+Shift+H    |

Ręczna zmiana powiększenia wyłącza **Fit view**, a widok zachowuje potem swoje powiększenie. Przewijanie z klawiszem Ctrl oraz rozsuwanie lub zsuwanie palców na gładziku zmieniają powiększenie przy wskaźniku.

## Wiersz stanu pod tekstem

| Część             | Co pokazuje                                                     |
| ----------------- | --------------------------------------------------------------- |
| Po lewej, licznik | **No problems** albo błędy i ostrzeżenia: `1 error, 2 warnings` |
| Po prawej, kursor | Jego wiersz i kolumnę: `Ln 3, Col 19`                           |

Kliknij licznik, aby zaznaczyć w tekście pierwszy błąd albo, gdy błędów nie ma, pierwsze ostrzeżenie.

## Z tekstu na płótno

Kliknij w tekście prawym przyciskiem i wybierz **Reveal on canvas**:

| Klikasz prawym przyciskiem                 | Reveal on canvas                                |
| ------------------------------------------ | ----------------------------------------------- |
| Deklarację elementu                        | Zaznacza element na płótnie i przewija do niego |
| Zapis linii                                | Zaznacza linię                                  |
| Deklarację widoku, na przykład `view ci {` | Pokazuje ten widok                              |

Gdy widok na ekranie nie rysuje tego elementu lub linii, aplikacja o tym mówi i niczego nie zaznacza.

## Tekst i płótno wskazują się nawzajem

Każda strona pokazuje, gdzie jesteś w drugiej:

| Gdy                                                      | Druga strona                                              |
| -------------------------------------------------------- | --------------------------------------------------------- |
| Zaznaczasz na płótnie kształty lub linie                 | Tekst oznacza każdą deklarację odcieniem i paskiem z boku |
| Zaznaczasz na płótnie jeden kształt                      | Kursor przechodzi też do nazwy kształtu w tekście         |
| Ustawiasz kursor w deklaracji elementu lub zapisie linii | Płótno obrysowuje ten kształt lub linię                   |
| Wskazujesz nazwę elementu w dowolnym miejscu tekstu      | Płótno lekko zabarwia ten kształt                         |
| Zmieniasz coś na płótnie                                 | Zapisane wiersze podświetlają się na chwilę w tekście     |

Obrys nie jest zaznaczeniem: klawisze płótna nadal działają na to, co jest na nim zaznaczone. Nic z tego nie dopisuje niczego do tekstu.

# Google Drive i OneDrive

DiaDraw otwiera i zapisuje diagramy w Google Drive i OneDrive, w aplikacji internetowej i w aplikacji na komputer w systemach macOS, Linux i Windows. Diagram zapisany w jednej aplikacji otwiera się w pozostałych, bo wszystkie używają w każdej usłudze tego samego miejsca.

## Gdzie może być diagram

**File ▸ Open…** i **File ▸ Save as…** pokazują po kafelku na każde miejsce:

| Miejsce           | Zawartość                                                                                            |
| ----------------- | ---------------------------------------------------------------------------------------------------- |
| **This browser**  | Diagramy w pamięci samej przeglądarki. Wyczyszczenie danych witryny je usuwa                         |
| **This computer** | Plik `.draw` na dysku. Na tablecie i telefonie kafelek nazywa się **This tablet** lub **This phone** |
| **Google Drive**  | Pliki `.draw` w My Drive (Mój dysk), po zalogowaniu                                                  |
| **OneDrive**      | Pliki `.draw` w folderze **Apps › DiaDraw**, po zalogowaniu                                          |
| **URL**           | Adres pliku `.draw` w sieci albo link do udostępnionego diagramu. Tylko w **Open…**                  |

## Logowanie

Wybierz **Google Drive** lub **OneDrive** w jednym z tych okien, a potem **Sign in to Google Drive** (lub **Sign in to OneDrive**). Otwiera się strona logowania samej usługi: w aplikacji internetowej w wyskakującym oknie, a w aplikacji na komputer w przeglądarce. W tym miejscu pojawia się potem **Sign out**.

| Aplikacja             | Jak długo trwa zalogowanie                                                                     |
| --------------------- | ---------------------------------------------------------------------------------------------- |
| Aplikacja internetowa | Tak długo jak karta przeglądarki. Ponowne wczytanie nie wylogowuje; kończy je zamknięcie karty |
| Aplikacja na komputer | Do zamknięcia okna. Każde okno loguje się osobno                                               |

## Otwieranie diagramu

1. Wybierz **File ▸ Open…**, a potem miejsce.
2. W części **Saved diagrams** kliknij nazwę diagramu. Najnowszy jest pierwszy.

Diagram zastępuje ten, nad którym pracujesz, więc **Open…** najpierw pyta o niezapisane zmiany.

W aplikacji na komputer **Open…** pokazuje to okno tylko w nowym, nietkniętym oknie. W oknie, które ma już diagram, wybiera się plik `.draw` z dysku do nowego okna. Aby więc otworzyć tam diagram z usługi, najpierw wybierz **File ▸ New**.

## Zapisywanie diagramu

1. Wybierz **File ▸ Save as…**.
2. Wpisz **Diagram name** i wybierz miejsce w części **Save to**.
3. Wybierz **Save**.

Gdy w tym miejscu jest już diagram o tej nazwie, przycisk ma napis **Replace**, a DiaDraw pyta, zanim nadpisze inny diagram.

Od tej chwili **File ▸ Save** (Ctrl+S, ⌘S na Macu) zapisuje ten sam diagram w tym samym miejscu. Jeśli zalogowanie w tym czasie wygasło, okno **Save as** otwiera się na tej usłudze. Zaloguj się ponownie i zapisz jeszcze raz.

## Zmiana nazwy i usuwanie

W **File ▸ Open…** każdy diagram na liście ma dwa przyciski:

| Przycisk   | Co robi                                                                                |
| ---------- | -------------------------------------------------------------------------------------- |
| **Rename** | Zamienia nazwę w pole. Naciśnij Enter, aby ją zmienić, albo Escape, aby zostawić starą |
| **Delete** | Najpierw pyta, a potem przenosi diagram do kosza usługi, skąd można go przywrócić      |

To kosz Google Drive albo kosz OneDrive. **This browser** nie ma kosza, więc usunięty stamtąd diagram znika na dobre.

Usunięcie otwartego diagramu zostawia jego tekst w edytorze, niezapisany.

## Udostępnianie kopii przez link

1. Wybierz **File ▸ Share link**.
2. Wybierz **Copy link** i wyślij link.

Każdy, kto ma link, może otworzyć kopię w aplikacji internetowej. Link zawiera całe źródło, razem z komentarzami, innymi widokami i niezapisanymi zmianami. Późniejsze zmiany zostają w Twoim własnym dokumencie.

DiaDraw tworzy link na Twoim urządzeniu, więc plik lokalny możesz udostępnić bez logowania. Jeśli źródło ma ponad 8 MiB albo komunikator obcina długi link, wyślij zamiast tego plik `.draw`.

## Dokąd trafiają diagramy i co widzi DiaDraw

DiaDraw prosi każdą usługę o najmniejszy dostęp, jaki ona oferuje:

| Usługa       | Co widzi DiaDraw                                     | Gdzie zapisywane są diagramy                         |
| ------------ | ---------------------------------------------------- | ---------------------------------------------------- |
| Google Drive | Tylko pliki, które utworzył lub otworzył sam DiaDraw | `<name>.draw` w katalogu głównym My Drive (Mój dysk) |
| OneDrive     | Tylko własny folder DiaDraw na Twoim dysku           | `<name>.draw` w folderze **Apps › DiaDraw**          |

DiaDraw nie może więc czytać Twoich innych plików. Te dwa uprawnienia nazywają się `drive.file` i `Files.ReadWrite.AppFolder`.

W OneDrive DiaDraw pokazuje też pliki `.draw`, które samodzielnie skopiujesz do **Apps › DiaDraw**. W Google Drive tylko te, które zapisał DiaDraw.

## Gdy pojawia się informacja, że DiaDraw nie jest skonfigurowany

Kopia, którą ktoś zbudował ze źródeł, może zamiast przycisku logowania pokazywać „This copy of DiaDraw is not set up for Google Drive.” (lub OneDrive). Osoba, która ją zbudowała, może [skonfigurować obie usługi](../cloud-storage-setup.md).

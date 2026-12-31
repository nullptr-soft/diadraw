# Instalacja DiaDraw

Aby rysować, nie musisz niczego instalować: [aplikacja internetowa](https://nullptr-soft.github.io/diadraw/app/) działa w przeglądarce, bez konta. Zainstaluj DiaDraw, jeśli chcesz mieć osobne okno, używać go w skryptach lub we własnym programie.

| Chcesz                                                        | Wybierz                                                                    |
| ------------------------------------------------------------- | -------------------------------------------------------------------------- |
| Rysować w przeglądarce                                        | [Aplikację internetową](https://nullptr-soft.github.io/diadraw/app/)       |
| Aplikacji, która otwiera pliki `.draw` dwukrotnym kliknięciem | [Aplikację na komputer](#aplikacja-na-komputer)                            |
| Sprawdzać, renderować i konwertować diagramy w skryptach i CI | [Wiersz poleceń](#wiersz-poleceń)                                          |
| Zlecić rysowanie agentowi AI                                  | [Wiersz poleceń](#wiersz-poleceń), a potem [skonfiguruj agenta](agents.md) |
| Edytować pliki `.draw` w VS Code                              | [Rozszerzenie do VS Code](vscode.md), zbudowane [ze źródeł](#ze-źródeł)    |
| Pokazywać diagramy w witrynie pisanej w Markdownie            | [Wtyczki do Markdowna](#ze-źródeł)                                         |
| Używać DiaDraw z Pythona, Node.js lub Rusta                   | [Pakiety](#ze-źródeł)                                                      |

Aplikacja na komputer i narzędzie wiersza poleceń są na [stronie wydań](https://github.com/nullptr-soft/diadraw/releases), w części **Assets** najnowszego wydania. Plik `SHA256SUMS` obok nich zawiera ich sumy kontrolne.

Wymagają macOS 13.3 lub nowszego, 64-bitowego systemu Windows albo Linuksa co najmniej tak nowego jak Ubuntu 24.04, na 64-bitowym komputerze z procesorem Intel lub AMD.

## Aplikacja na komputer

To aplikacja internetowa we własnym oknie, z menu i oknami plików Twojego systemu.

| Twój system                               | Plik do pobrania                  |
| ----------------------------------------- | --------------------------------- |
| macOS, Apple silicon lub Intel            | `DiaDraw-…-macos-universal.dmg`   |
| Windows, tylko dla Ciebie                 | `DiaDraw-…-windows-x64-setup.exe` |
| Windows, dla wszystkich na tym komputerze | `DiaDraw-…-windows-x64.msi`       |
| Debian i Ubuntu                           | `DiaDraw-…-linux-x86_64.deb`      |
| Fedora i openSUSE                         | `DiaDraw-…-linux-x86_64.rpm`      |
| Inny Linux                                | `DiaDraw-…-linux-x86_64.AppImage` |

### W systemie macOS

Otwórz plik `.dmg` i przeciągnij DiaDraw do folderu **Aplikacje** (Applications).

Jeśli macOS odmówi otwarcia aplikacji, bo nie może jej sprawdzić, otwórz **Ustawienia systemowe ▸ Prywatność i ochrona** (System Settings ▸ Privacy & Security), znajdź komunikat o DiaDraw i wybierz **Otwórz mimo to** (Open Anyway).

### W systemie Windows

Uruchom instalator. Jeśli Windows pokaże niebieskie okno **System Windows ochronił ten komputer** (Windows protected your PC), wybierz **Więcej informacji** (More info), a potem **Uruchom mimo to** (Run anyway).

### W systemie Linux

Zainstaluj pobrany pakiet:

```bash
sudo apt install ./DiaDraw-*-linux-x86_64.deb      # Debian and Ubuntu
sudo dnf install ./DiaDraw-*-linux-x86_64.rpm      # Fedora
sudo zypper install ./DiaDraw-*-linux-x86_64.rpm   # openSUSE
```

AppImage nie wymaga instalacji. Nadaj mu prawo do wykonywania i uruchom go:

```bash
chmod +x DiaDraw-*-linux-x86_64.AppImage
./DiaDraw-*-linux-x86_64.AppImage
```

## Wiersz poleceń

`diadraw` to jeden program, w archiwum razem z licencją:

| Twój system                    | Plik do pobrania                    |
| ------------------------------ | ----------------------------------- |
| macOS, Apple silicon lub Intel | `diadraw-…-cli-macos-universal.zip` |
| Windows                        | `diadraw-…-cli-windows-x64.zip`     |
| Linux                          | `diadraw-…-cli-linux-x86_64.tar.gz` |

1. Rozpakuj archiwum.
2. Umieść `diadraw` (`diadraw.exe` w systemie Windows) w folderze wymienionym w `PATH`, na przykład `/usr/local/bin`.
3. Sprawdź w nowym terminalu, czy działa:

   ```bash
   diadraw --version
   ```

Jeśli macOS odmówi jego uruchomienia, wybierz **Otwórz mimo to** (Open Anyway) w oknie **Ustawienia systemowe ▸ Prywatność i ochrona** (System Settings ▸ Privacy & Security), tak jak dla [aplikacji](#w-systemie-macos), i uruchom go jeszcze raz.

Polecenia opisuje strona [Wiersz poleceń](command-line.md).

## Aktualizacja

Nic nie aktualizuje się samo. Aplikacja internetowa jest zawsze w najnowszej wersji. Dla aplikacji na komputer i wiersza poleceń pobierz najnowsze wydanie i zainstaluj je w miejsce starego.

**Help ▸ About DiaDraw** pokazuje wersję Twojej aplikacji. Strona [Co nowego](releases.md) wymienia, co dodała każda wersja i co zmienić w starszym diagramie.

## Ze źródeł

Tych jeszcze nie można pobrać. Każdy z nich buduje się z kopii [repozytorium DiaDraw](https://github.com/nullptr-soft/diadraw):

| Co                       | Jak                                                            |
| ------------------------ | -------------------------------------------------------------- |
| Rozszerzenie do VS Code  | [Jego README](../../src/apps/vscode/README.md#develop)         |
| Pakiet dla Pythona       | [DiaDraw w Pythonie](python.md#instalacja)                     |
| Pakiet dla Node.js       | [Jego README](../../bindings/node/README.md)                   |
| Pakiet (crate) dla Rusta | [Jego README](../../bindings/rust/README.md#building)          |
| Aplikacja dla Confluence | [Diagramy w Confluence](confluence.md#instalacja-aplikacji)    |
| Wtyczki do Markdowna     | [Diagramy w Markdownie](markdown.md#podczas-budowania-witryny) |

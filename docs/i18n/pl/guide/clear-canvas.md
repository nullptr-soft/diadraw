# Czyszczenie płótna

**Clear canvas** zaczyna otwarty diagram od nowa. Znika wszystko: elementy, relacje, widoki, style i motywy.

| Gdzie                                         | Jak                                                                                              |
| --------------------------------------------- | ------------------------------------------------------------------------------------------------ |
| Aplikacja internetowa i aplikacja na komputer | Wybierz **Diagram ▸ Clear canvas…**                                                              |
| VS Code                                       | Uruchom **DiaDraw: Clear Canvas…** z palety poleceń albo kliknij prawym przyciskiem puste płótno |

## Co zostaje

Tekst staje się pustym modelem, a płótno pokazuje jego jedyny, pusty widok:

```
model {
}
```

Plik pozostaje otwarty pod tą samą nazwą, więc następny zapis zastąpi jego treść pustym diagramem.

## Kiedy aplikacja najpierw pyta

| Diagram                                                        | Co się dzieje                       |
| -------------------------------------------------------------- | ----------------------------------- |
| Ma niezapisane zmiany                                          | Aplikacja pyta przed wyczyszczeniem |
| Nigdy nie został zapisany w pliku ani w miejscu przechowywania | Aplikacja pyta przed wyczyszczeniem |
| Jest zapisany i nic się od tego czasu nie zmieniło             | Jest czyszczony od razu             |
| Jest już pusty                                                 | Nic się nie dzieje                  |

Diagram w aplikacji internetowej, którego nigdy nie zapisano, liczy się jako niezapisany, więc aplikacja pyta o niego za każdym razem.

## Przywracanie diagramu

Czyszczenie to jedna zmiana, jak każda inna. Jedno **Undo** (Ctrl+Z lub ⌘Z na Macu) przywraca cały diagram, w tekście i na płótnie. Płótno pokazuje potem pierwszy widok diagramu.

## Gdy chcesz czegoś innego

| Aby                                    | Użyj                                                       |
| -------------------------------------- | ---------------------------------------------------------- |
| Zostawić diagram i zacząć nowy         | **File ▸ New** w aplikacji na komputer (otwiera nowe okno) |
| Przywrócić powiększenie, a nie diagram | **View ▸ Actual size** (Ctrl+0 lub ⌘0)                     |
| Zobaczyć cały diagram                  | **View ▸ Fit view** (Ctrl+Shift+H lub ⇧⌘H)                 |

W aplikacji internetowej **File ▸ New** zajmuje miejsce otwartego diagramu, po pytaniu o niezapisane zmiany.

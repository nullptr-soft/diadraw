# Grupowanie kształtów

Grupa to ramka z tytułem wokół kształtów, które do siebie należą, na przykład „Backend” wokół usługi i jej bazy danych. Tworzysz ją z tego, co zaznaczone na płótnie, a w tekście staje się blokiem `group`.

## Której ramki użyć

Trzy rodzaje ramek wyglądają podobnie, a znaczą co innego:

| Ramka                                        | Czym jest                                                 | Gdzie ją widać     | Jak ją zrobić                                                                               |
| -------------------------------------------- | --------------------------------------------------------- | ------------------ | ------------------------------------------------------------------------------------------- |
| Grupa                                        | Elementy zebrane pod wspólnym tytułem, w modelu           | W każdym widoku    | Zaznacz je i wybierz **Group selection**                                                    |
| [Ramka](annotating-a-view.md) z **Annotate** | Kreskowana linia wokół elementów, uwaga do jednego obrazu | Tylko w tym widoku | **Add shape ▸ Annotate ▸ Box**                                                              |
| Kontener, na przykład system                 | Osobny element, do którego należą te w środku             | W każdym widoku    | Dodaj go i [przeciągnij do niego pozostałe](moving.md#przenoszenie-prostokąta-do-kontenera) |

Grupa nie jest elementem. Żadna linia nie może się na niej kończyć, a identyfikatory jej elementów się nie zmieniają.

## Tworzenie grupy

Zaznacz jeden lub więcej kształtów i naciśnij ⌘G (Ctrl+G w systemach Windows i Linux). To samo robią **Edit ▸ Group selection**, pasek obok kilku zaznaczonych kształtów i menu prawego przycisku. Nowa grupa nazywa się „Group”, a jej tytuł jest otwarty do pisania: wpisz nazwę i naciśnij Enter.

Klawisze dotyczą tego, co zaznaczone na płótnie. Jeśli piszesz w panelu tekstu lub w polu, kliknij najpierw płótno.

```
model {
  web = container "Web"
  // Takes the orders.
  api = container "API"
  mail = container "Mail"
  db = database "Orders"
  api -> db "stores"
}
```

Po zgrupowaniu `api` i `db` jako „Backend” ten tekst zmienia się w

```
model {
  web = container "Web"
  group "Backend" {
    // Takes the orders.
    api = container "API"
    db = database "Orders"
  }
  mail = container "Mail"
  api -> db "stores"
}
```

Blok jest zapisywany tam, gdzie był pierwszy z elementów, a pozostałe przenoszą się do niego. Każdy zabiera swoje komentarze: te tuż nad nim i te obok niego, jeśli w wierszu nie ma nic więcej.

Reszta tekstu zostaje bez zmian. Undo cofa najpierw wpisany tytuł, a potem grupę.

### Co może być w grupie

| Zaznaczasz                                                   | Co się dzieje                                       |
| ------------------------------------------------------------ | --------------------------------------------------- |
| Kształty w jednym kontenerze albo wszystkie poza kontenerami | Są grupowane tam, gdzie są                          |
| Jeden kształt                                                | Dostaje własną grupę                                |
| Kształt i coś w nim                                          | Grupowany jest kształt razem z zawartością          |
| Grupę, samą lub z kształtami obok                            | Nowa grupa ją otacza                                |
| Wszystkie lub niektóre kształty w grupie                     | Nowa grupa powstaje wewnątrz tamtej                 |
| Kształty w różnych kontenerach                               | Odmowa: grupa mieści elementy jednego kontenera     |
| Kształty w różnych grupach                                   | Odmowa: najpierw je rozgrupuj                       |
| Port lub wiersz tabeli                                       | Odmowa: zostaje na swoim elemencie. Zaznacz element |
| Kształt zadeklarowany w innym pliku                          | Odmowa: zmień tamten plik                           |

Gdy grupy nie da się utworzyć, komunikat mówi dlaczego i nic się nie zmienia.

## Przenoszenie kształtu do grupy i z grupy

Przeciągnij kształt na ramkę grupy, między kształty w niej albo na jej tytuł, i puść: dołącza do grupy. Przeciągnij go poza ramkę, na puste płótno, a z niej wychodzi. Podczas przeciągania ramka, do której by trafił, ma obrys, a etykieta mówi `into group Backend` lub `out of group Backend`.

Przy kontenerze etykieta mówi `into Shop`, bez słowa „group”. Kształt w grupie też może stać się kontenerem: ze wskaźnikiem na `api` etykieta mówi `into api`.

| Przeciągasz                                       | Co się dzieje                                                       |
| ------------------------------------------------- | ------------------------------------------------------------------- |
| Kształt na ramkę                                  | Dołącza do grupy, jako ostatni w jej bloku                          |
| Kształt w kontenerze na ramkę poza nim            | Wychodzi też z kontenera i zmienia się jego identyfikator           |
| Kształt z jednej grupy na ramkę innej             | Zmienia grupę                                                       |
| Kształt z grupy wewnętrznej na ramkę zewnętrznej  | Zostaje w grupie zewnętrznej                                        |
| Kształt poza swoją ramkę                          | Wychodzi z grupy i jest zapisywany tuż za jej blokiem               |
| Kształt w obrębie własnej ramki                   | Tylko się przesuwa                                                  |
| Jedyny kształt narysowany w ramce na puste płótno | Zostaje w grupie: ramka idzie za nim. Użyj zamiast tego **Ungroup** |
| Kilka zaznaczonych kształtów albo grupę za ramkę  | Przesuwają się razem i zostają w swoich grupach                     |

Po przeciągnięciu `mail` na ramkę „Backend” powyższy tekst zmienia się w

```
model {
  web = container "Web"
  group "Backend" {
    // Takes the orders.
    api = container "API"
    db = database "Orders"
    mail = container "Mail"
  }
  api -> db "stores"
}
```

Kształt zabiera swoje komentarze, tak jak do kontenera.

Gdy ostatni kształt grupy trafia do innej grupy lub do kontenera, pusta grupa jest usuwana. Komentarze i wiersze zapisane w bloku zostają na miejscu, podobnie jak blok, w którym jest wiersz z błędem. Undo przywraca jedno i drugie.

To, co dzieje się z miejscem kształtu, zależy od widoku:

| Widok                                                | Miejsce kształtu                                                                                            |
| ---------------------------------------------------- | ----------------------------------------------------------------------------------------------------------- |
| Ten, w którym przeciągasz, rozmieszczany przez układ | Kształt umieszcza układ, w grupie lub poza nią. Jego `pin` oraz jego nazwa w `align` lub `order` są usuwane |
| Ten, w którym przeciągasz, z `layout fixed`          | Jest przypinany tam, gdzie go puścisz                                                                       |
| Każdy inny                                           | Jego wiersze zostają. Gdy zmienia też kontener, [znikają](moving.md#gdzie-trafia-prostokąt)                 |

Aby zamiast tego powiększyć ramkę, trzymaj podczas przeciągania Command (Ctrl w systemach Windows i Linux): poza ramką kształt zostaje w grupie, a ramka rośnie razem z nim. Kontener nadal go przyjmuje.

## Zmiana tytułu

| Gdzie            | Jak                                                                                                        |
| ---------------- | ---------------------------------------------------------------------------------------------------------- |
| Na płótnie       | Kliknij dwukrotnie tytuł albo zaznacz grupę i naciśnij F2                                                  |
| Panel Properties | Zaznacz grupę i wpisz tekst w **Title**                                                                    |
| Menu             | **Edit ▸ Edit label** lub **Edit ▸ Rename** albo kliknij ramkę prawym przyciskiem i wybierz **Edit title** |

Enter zatwierdza, a Escape zostawia tytuł bez zmian. Grupa musi mieć tytuł, więc pusty nie zostanie przyjęty. Dwie grupy mogą mieć ten sam tytuł.

Aby zaznaczyć grupę, kliknij jej tytuł lub ramkę.

## Rozgrupowanie

Zaznacz jedną lub więcej grup i naciśnij ⇧⌘G (Ctrl+Shift+G) albo wybierz **Edit ▸ Ungroup**. Ramka znika, a jej zawartość zostaje, w tym samym miejscu tekstu i zaznaczona na płótnie. Jeśli grupa była w innej, jej kształty są teraz w tamtej.

**Delete** działa inaczej: usuwa z pliku grupę i wszystko, co w niej jest.

## Co grupa robi z układem

W widoku rozmieszczanym przez układ kształty grupy stoją obok siebie, więc grupowanie może je przesunąć. W widoku `layout fixed` każdy przypięty kształt zostaje na miejscu, a ramka jest rysowana wokół nich.

Czasem ramka nie zostawia miejsca na coś, o co prosi widok, na przykład na kształt spoza grupy, który `pin` lub `align` trzyma obok kształtu w grupie. Ta sama zmiana usuwa wtedy ten wiersz widoku, a Undo przywraca go razem z poprzednim grupowaniem. Tak samo jest przy Ungroup.

## W VS Code

W podglądzie kliknij zaznaczenie prawym przyciskiem, aby znaleźć **Group Selection** i **Ungroup**, a tytuł grupy kliknij dwukrotnie, aby go zmienić. Te dwa polecenia nie mają tam klawiszy, bo VS Code używa Ctrl+G do przechodzenia do wiersza.

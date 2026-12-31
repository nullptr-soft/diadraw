# Przykłady

Aplikacja internetowa, aplikacja na komputer i VS Code zawierają te siedemnaście diagramów, które możesz otworzyć, przeczytać i zmienić. Na tej stronie każdy jest narysowany, z linkiem, który otwiera go w aplikacji internetowej.

Aby otworzyć przykład w aplikacji, której używasz:

| Gdzie                                         | Jak                                                 |
| --------------------------------------------- | --------------------------------------------------- |
| Aplikacja internetowa i aplikacja na komputer | Wybierz **File ▸ Examples…**, a potem przykład      |
| VS Code                                       | Uruchom **DiaDraw: Open Example…** z palety poleceń |

Przykład otwiera się jako nowy dokument, więc Twoje zmiany nie dotykają samego przykładu. W aplikacji internetowej i w aplikacji na komputer zajmuje miejsce otwartego diagramu, a aplikacja najpierw pyta, jeśli są w nim niezapisane zmiany. Cofnięcie nie przywraca poprzedniego diagramu.

## BPMN

### Proces zamówienia (Order process)

Jedna pula z dwoma torami, bramki wykluczające i równoległe oraz licznik czasu na krawędzi zadania.

[Proces zamówienia](../../corpus/bpmn-01-order-process.draw)

### Obsługa roszczenia (Claim collaboration)

Dwie pule wymieniające komunikaty, bramka czekająca na zdarzenie, magazyn danych i adnotacja tekstowa.

[Obsługa roszczenia](../../corpus/bpmn-02-claim-collaboration.draw)

## C4

### Zakupy w sklepie (Shop checkout)

Witryna sklepu i jej usługi, każdy prostokąt ustawiony ręcznie. Drugi widok pokazuje wnętrze API zakupów.

[Zakupy w sklepie](../../src/apps/web/src/checkout.draw)

### Bankowość (Banking)

Kontekst systemu banku internetowego. Drugi widok pokazuje jego kontenery.

[Bankowość](../../corpus/c4-02-banking.draw)

### Platforma zdarzeń (Event platform)

Usługi wokół szyny zdarzeń. Drugi widok dodaje raportowanie.

[Platforma zdarzeń](../../corpus/c4-03-event-platform.draw)

### Swobodne notatki (Freeform notes)

Notatka we własnym miejscu i linia ze strzałkami na obu końcach.

[Swobodne notatki](../../corpus/c4-04-freeform-notes.draw)

## ER

### Firma (Company)

Jeden model w czterech notacjach, każda we własnym widoku: kurza stopka, jak tutaj, Chen, IDEF1X i Barker.

[Firma](../../corpus/er-01-company.draw)

## Schemat blokowy

### Logowanie (Login)

Jedna decyzja i pętla do kolejnej próby.

[Logowanie](../../corpus/flow-01-login.draw)

### Realizacja zamówienia (Order fulfilment)

Gałęzie wykonywane równolegle i ich połączenie.

[Realizacja zamówienia](../../corpus/flow-02-order-fulfilment.draw)

### Potok CI (CI pipeline)

Grupy dla etapów potoku. Aplikacja internetowa otwiera ten przykład za pierwszym razem, jako **Welcome**, a później Twój ostatni diagram.

[Potok CI](../../corpus/flow-03-ci-pipeline.draw)

### Zgłoszenie do pomocy technicznej (Support ticket)

Kilka decyzji, pętla z powrotem do kolejki i dwa rodzaje zadeklarowane w pliku.

[Zgłoszenie do pomocy technicznej](../../corpus/flow-04-support-ticket.draw)

## UML

### Biblioteka jako diagram klas (Class library)

Atrybuty i operacje, interfejs, klasa abstrakcyjna oraz linie między klasami z licznościami.

[Biblioteka jako diagram klas](../../corpus/uml-01-class-library.draw)

### Sekwencja zakupów (Sequence checkout)

Komunikaty i odpowiedzi, ramki `loop` i `alt`, komunikat asynchroniczny i notatka.

[Sekwencja zakupów](../../corpus/uml-02-sequence-checkout.draw)

### Aktywność: zamówienie (Activity order)

Decyzja i jej scalenie, rozwidlenie i złączenie.

[Aktywność: zamówienie](../../corpus/uml-03-activity-order.draw)

### Stany zamówienia (State order)

Przejścia ze zdarzeniami, warunkami i akcjami oraz stan z innymi stanami w środku.

[Stany zamówienia](../../corpus/uml-04-state-order.draw)

### Przypadki użycia sklepu (Use case shop)

Aktorzy, `system` jako granica wokół przypadków użycia, «include» i «extend» oraz aktor, który jest szczególnym przypadkiem innego.

[Przypadki użycia sklepu](../../corpus/uml-05-use-case-shop.draw)

### Komponenty sklepu (Component shop)

Komponenty z interfejsami: udostępniane narysowane jako kulki, wymagane jako gniazda.

[Komponenty sklepu](../../corpus/uml-06-component-shop.draw)

## Narysuj własny

[C4](c4-diagrams.md), [schematy blokowe](flowcharts.md), [diagramy sekwencji](sequence-diagrams.md), [UML](uml.md), [ER](er-diagrams.md) i [BPMN](bpmn-diagrams.md) mają własne strony, które mówią, jak rysuje się taki diagram. Przykłady to pliki `.draw` w folderze `corpus/` repozytorium, z wyjątkiem **Shop checkout**, którego aplikacje mają własną wersję.

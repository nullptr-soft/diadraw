# Signaler un bogue et donner son avis

Deux formulaires mènent aux personnes qui font DiaDraw : l’un pour un bogue, l’autre pour tout le reste.

| Vous avez                                                           | Choisissez                |
| ------------------------------------------------------------------- | ------------------------- |
| Quelque chose qui ne fonctionne pas comme il devrait                | **Help ▸ Report a bug…**  |
| Une idée, un souhait ou quelque chose qui pourrait être plus simple | **Help ▸ Give feedback…** |

Les deux se trouvent dans le menu Help de l’application web et de l’application de bureau. Dans VS Code, lancez **DiaDraw: Report a Bug…** ou **DiaDraw: Give Feedback…** depuis la palette de commandes.

Sans l’application, ouvrez vous-même le [formulaire de bogue](https://github.com/nullptr-soft/diadraw/issues/new?template=bug_report.yml) ou le [formulaire d’avis](https://github.com/nullptr-soft/diadraw/issues/new?template=feedback.yml). Le site propose aussi **Donner un avis** en haut de chaque page.

## Ce qui s’ouvre

Chacun ouvre dans votre navigateur un nouveau ticket sur le GitHub de DiaDraw. Il faut un compte GitHub pour l’envoyer.

Le formulaire de bogue demande ce qui s’est passé, les étapes pour le reproduire et le diagramme. Le formulaire d’avis demande votre avis. Les deux se terminent par trois champs que l’application remplit pour vous :

| Champ            | Rempli avec                                                   |
| ---------------- | ------------------------------------------------------------- |
| App              | L’application web, l’application de bureau ou VS Code         |
| DiaDraw version  | La version que vous utilisez, comme `0.0.32`                  |
| Operating system | Votre système et votre navigateur, comme `Linux · Chrome 159` |

Le site et les deux liens ci-dessus ne remplissent rien, car ils ne savent pas quelle application vous utilisez.

## Ce qui est envoyé

Rien ne quitte l’application avant que vous envoyiez le formulaire sur GitHub, et votre diagramme n’est jamais joint.

Si le problème dépend du diagramme, collez dans le formulaire le plus petit texte `.draw` qui le montre, et laissez de côté ce que vous ne voudriez pas partager.

# Procédure d'essai sur la VM : version 2.0.0-alpha.1 et suivantes

Objectif : valider la découverte de Zorro et l'inventaire natif **en lecture seule**
(priorité 1 de l'état de reprise). Aucune commande de cette version ne clique, ne saisit
ou ne modifie quoi que ce soit dans Zorro.

## 1. Récupérer l'exécutable

Deux possibilités :
- **GitHub Actions** : dépôt > onglet *Actions* > dernière exécution réussie de *Build*
  > artefact `AutomateZorro-x64-...` (un ZIP contenant `AutomateZorro.exe`) ;
- **Visual Studio 2022** : ouvrir `AutomateZorro.sln`, configuration `Release | x64`,
  *Générer*. L'exe est produit dans `bin\x64\Release\`.

L'exe est autonome : runtime C++ lié statiquement, pas de redistribuable à installer.
Le copier, par exemple, dans `M:\Sources\AutomateZorro\`.

## 2. Essais sans Zorro (moteur)

Dans une invite **cmd.exe** :

```bat
AutomateZorro.exe -version
AutomateZorro.exe -help
AutomateZorro.exe -dry-run -find -wait 2 -inspect
AutomateZorro.exe -wiat 2
AutomateZorro.exe -on-error ask -process Inexistant -find -version
```

Résultats attendus : version affichée ; aide ; plan de 3 actions sans exécution ;
erreur « Commande inconnue… Vouliez-vous dire -wait ? » ; question
[R]éessayer/[C]ontinuer/[A]rrêter après l'échec de `-find`.
Après chaque commande, `echo %ERRORLEVEL%` affiche le code de sortie (voir docs/Syntaxe.md).

## 3. Essais avec Zorro64 ouvert (compte démo de préférence)

Dans la même session Windows que Zorro, au même niveau de privilèges (si Zorro est
lancé « en tant qu'administrateur », lancer aussi cmd en administrateur) :

```bat
AutomateZorro.exe -find
AutomateZorro.exe -status
AutomateZorro.exe -inspect
```

`-inspect` écrit trois fichiers `Logs\AutomateZorro-Inspect-<date>-<ms>-p<PID>.json/.csv/.txt`.
Chaque exécution écrit aussi un journal `Logs\AutomateZorro-<date>.log`.

## 4. Vérifications

Dans les fichiers produits :

- [ ] Fenêtre, PID et titre corrects ; nombre de contrôles cohérent avec les 37 enfants vus par UIA.
- [ ] **Les IDs 1000 et 1001 affichent `<masqué>` dans les trois fichiers, la console et le journal.**
      Le TXT indique combien d'identifiants de connexion ont été trouvés : 2 attendus (Login, code secret).
      D'autres contrôles d'ID 1001 peuvent apparaître sous une ComboBox : ce sont les zones d'édition
      internes des listes modifiables (ID attribué par Windows), signalées comme telles et masquées par défaut.
- [ ] **Les Static 1007 et 1026 (fonction inconnue) et l'Edit 1025 :** vérifier qu'aucun n'affiche un
      numéro de compte, un solde ou un nom d'utilisateur. Ces Static sont lus en clair. Me le signaler si c'est le cas,
      avant de m'envoyer les fichiers.
- [ ] Les ComboBox (1017, 1003, 1031, 1027, 1023) donnent le bon élément sélectionné et la liste des éléments.
- [ ] Les TrackBars (1053, 1041, 1043, 1050) donnent plage et position cohérentes avec l'écran.
- [ ] Les Edit 1054, 1044, 1048, 1051 donnent les valeurs affichées de Period et Slider1-3.
- [ ] `erreursLecture` vaut 0. Sinon, noter le message (délai, accès refusé…).
- [ ] Zorro n'a pas réagi : aucun changement de stratégie, d'actif ou de curseur.

## 5. Me renvoyer

- le `.txt` et le `.json` de `-inspect`, et la sortie de `-status`, **après avoir vérifié
  qu'aucune donnée de connexion n'y figure** ;
- tout écart constaté, avec une capture d'écran de Zorro au même moment si possible.

Ne pas déposer ces fichiers dans le dépôt GitHub, qui est public.

## Résultat du 16/12/2026 (version 2.0.0-alpha.2, Zorro64 3.11)

Essai réalisé par le demandeur : `-find`, `-status`, `-inspect`.

- Fenêtre trouvée (classe `#32770`), sans élévation ni d'un côté ni de l'autre.
- 37 contrôles enfants, **aucune erreur de lecture** ; tous les Control IDs de la cartographie confirmés.
- IDs 1000 et 1001 masqués et jamais lus ; Status (1002) et 1025 masqués par défaut.
- 1007 et 1026 : images (`SS_BITMAP`), sans texte, donc rien de sensible.
- Account (1003) contient `Demo` et `Real` : il sert de source au type de compte.
- Zorro n'a pas réagi : aucune sélection ni valeur modifiée.

Les fichiers produits ne sont pas versionnés (dépôt public) : ils contiennent la liste des
scripts du demandeur.

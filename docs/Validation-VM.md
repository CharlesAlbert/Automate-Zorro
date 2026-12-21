# Procédure d'essai sur la VM : version 2.0.0-alpha.1 et suivantes

Objectif : valider la découverte de Zorro et l'inventaire natif **en lecture seule**
(priorité 1 de l'état de reprise). Aucune commande de cette version ne clique, ne saisit
ou ne modifie quoi que ce soit dans Zorro.

## 1. Récupérer l'exécutable

Deux possibilités :
- **GitHub Actions** : dépôt > onglet *Actions* > dernière exécution réussie de *Build*
  > artefact `AutomateZorro-x64-...` (un ZIP contenant `AutomateZorro.exe`) ;
- **Visual Studio 2022 ou 2026** : ouvrir `AutomateZorro.sln`, configuration `Release | x64`,
  *Générer*. L'exe est produit dans `bin\x64\Release\`.

L'exe de la CI (VS 2022, outils v143) et celui compilé sur la VM (VS 2026, v145) ne sortent
pas des mêmes outils. `-version` affiche le compilateur, par exemple
« AutomateZorro 2.0.0-alpha.8 (MSVC 19.44.35211) » : le noter avec chaque résultat d'essai.
Après ouverture puis fermeture de la solution dans VS 2026, `git status` ne doit montrer
aucun fichier modifié (ni `.vcxproj` ni `.sln`).

L'exe est autonome : runtime C++ lié statiquement, pas de redistribuable à installer.
Le copier, par exemple, dans `M:\Sources\AutomateZorro\`.

**Premier préalable de toute procédure ci-dessous** : lancer `-version` avec l'exe même qui servira
à l'essai et vérifier la version attendue par la procédure. Une copie faite ailleurs que dans
`bin\x64\Release\` n'est pas mise à jour par la compilation (piège rencontré le 20/12/2026).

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

## Essai des réglages réversibles (version 2.0.0-alpha.4)

Ces commandes **modifient** l'interface de Zorro. Avant l'essai :
- passer la liste **Account sur Demo** à la main (lors de l'inventaire, elle était sur Real) ;
- noter le script, l'actif et les curseurs en cours pour pouvoir les remettre ;
- aucun script ne doit tourner.

Dans cmd.exe (sous PowerShell, ajouter `--%` juste après `.\AutomateZorro.exe`), remplacer `<script>` et `<actif>` par des entrées réelles des listes
(données par `-status` ou `-inspect`) :

```bat
AutomateZorro.exe -dry-run -select <script> -asset <actif> -slider 1, 50
AutomateZorro.exe -select "[New Script]"
AutomateZorro.exe -slider 1, 500
AutomateZorro.exe -status -select <script> -status
AutomateZorro.exe -select <script>
AutomateZorro.exe -asset <actif> -status
AutomateZorro.exe -slider 1, 50 -status
```

Résultats attendus :
1. plan de 3 actions marquées « agit sur Zorro », rien n'est modifié ;
2. refus dès la validation (entrée spéciale), code 3, rien n'est modifié ;
3. refus « hors de la plage » si le script courant n'a pas de curseur aussi large, code 2 ;
4. le script change dans Zorro ; le second `-status` le confirme ;
5. « déjà sur … : rien à faire » ;
6. l'actif change ;
7. le curseur se déplace, la valeur affichée est journalisée.

À observer dans Zorro et à me signaler :
- [ ] après `-select`, Zorro réagit **comme après un choix à la souris** (libellés des
      curseurs mis à jour, message éventuel dans la fenêtre) ;
- [ ] la fenêtre de messages ne montre **pas de chargement ou de compilation en double** après `-select`
      (seul `CBN_SELCHANGE` est envoyé ; si Zorro ne réagit pas du tout, me le signaler) ;
- [ ] en cliquant **Test** à la main ensuite, Zorro lance bien le script choisi par l'automate,
      et non le précédent ;
- [ ] après `-slider`, la valeur affichée correspond à la position (ou noter la relation
      position/valeur) et le script en tient compte au Test suivant ;
- [ ] aucun dialogue ne s'est ouvert, aucune commande de la liste Action n'a été lancée ;
- [ ] pendant un Test lancé à la main, `-select <script>` est refusé (« Zorro semble occupé ») :
      noter le libellé affiché par le bouton Test pendant le calcul.

## Résultat du 16/12/2026 (version 2.0.0-alpha.4, Zorro64 3.11)

Essai réalisé par le demandeur sous PowerShell (avec `--%`), compte Demo : toutes les
commandes de la procédure ci-dessus ont donné le résultat attendu.

- `-dry-run` : plan de 3 actions « agit sur Zorro », rien d'exécuté.
- `-select "[New Script]"` refusé dès la validation ; `-slider 1, 500` refusé (hors plage).
- `-select CA_Swing_SRD` : Script passé de « CA_Screener_SRD_Rejeu » à « CA_Swing_SRD »,
  relecture conforme ; second appel : « rien à faire ».
- `-asset` et `-slider 1, 50` : changement effectué et confirmé par `-status`.
- Zorro réagit comme après un choix à la souris (seule la notification `CBN_SELCHANGE`
  est envoyée) ; Test lancé à la main ensuite sur le script choisi ; `-select` refusé
  pendant un Test (« Zorro semble occupé »).

## Essai de Period (version 2.0.0-alpha.5)

Mêmes précautions : **Account sur Demo**, aucun script en cours, noter la valeur de Period.
Sous PowerShell, garder `--%`.

```powershell
.\AutomateZorro.exe --% -status -period-scale -status
.\AutomateZorro.exe --% -period 60
```

Résultats attendus :
1. `-period-scale` parcourt les positions 1 à 19, affiche la valeur de chacune, puis remet
   Period à sa valeur d'origine ; les deux `-status` montrent la même valeur de Period ;
2. `-period 60` est refusé : « échelle du curseur Period non relevée » (normal à ce stade).

À me renvoyer : la ligne « Échelle (positions 1..19) : … » du journal. Je l'inscrirai dans le
programme ; `-period` sera alors utilisable et sera essayé dans un second temps.

À observer : aucun dialogue ne s'ouvre ; la fenêtre de messages ne montre pas d'erreur
pendant le relevé.

### Résultat du relevé (16/12/2026, Zorro64 3.11)

`-period-scale` : « Échelle (positions 1..19) : 1, 2, 3, 4, 5, 10, 15, 20, 30, 45, 60, 90,
120, 180, 240, 360, 480, 720, 1440 ». Cohérent avec l'inventaire (position 11 -> 60).
Échelle inscrite dans `ValidatedPeriodScale()`.

### Essai de -period (échelle inscrite)

```powershell
.\AutomateZorro.exe --% -status -period 240 -status
.\AutomateZorro.exe --% -period 240
.\AutomateZorro.exe --% -period 25
.\AutomateZorro.exe --% -period 60 -status
```

Résultats attendus : Period passe à 240 (le second `-status` le montre) ; « déjà à 240 :
rien à faire » ; refus de 25 avec la liste des valeurs possibles ; retour à 60.

### Résultat de l'essai de -period (16/12/2026, Zorro64 3.11)

Essai réalisé par le demandeur (compte Demo, PowerShell avec `--%`) : les quatre commandes
ont donné le résultat attendu (passage à 240 confirmé par `-status`, « rien à faire »,
refus de 25 avec la liste des valeurs, retour à 60).

## Essai de -test et -train (version 2.0.0-alpha.6)

Précautions : **Account sur Demo**, aucun script en cours. Choisir un script court à tester
(quelques secondes à quelques minutes). `-train` réécrit les paramètres entraînés du script :
ne l'essayer que sur un script dont les paramètres peuvent être perdus (ou après sauvegarde du
dossier `Data` de Zorro).

```powershell
.\AutomateZorro.exe --% -dry-run -test 600 -train 1800
.\AutomateZorro.exe --% -select <script court> -test 600
.\AutomateZorro.exe --% -test 5
```

Résultats attendus :
1. plan de 2 actions, rien n'est lancé ;
2. le Test démarre dans Zorro ; à la fin, « Test terminé en N s » et les lignes de la fenêtre de
   messages dans la console et le journal, identiques à celles affichées par Zorro ;
3. avec un script plus long que 5 s : « toujours en cours après 5 s : calcul NON interrompu » ;
   le Test continue dans Zorro jusqu'à sa fin.

Puis, pendant un Test lancé à la main : `-test` doit être refusé (« Zorro semble occupé »).
Noter le libellé affiché par le bouton Test pendant le calcul.

Enfin, `-train` : sans `.ini`, il doit être refusé (« aucun fichier de configuration »).
Pour l'essayer, créer un `AutomateZorro.ini` dans le dossier courant autorisant seulement un
script dont les paramètres peuvent être perdus :

```ini
[Train]
Train=Oui
Script=<script d'essai>
```

puis `-select <script d'essai> -train 1800`, à observer de la même façon ; `-train` sur un
autre script doit être refusé (« aucune section [Train] ne correspond »).

À me signaler : les lignes journalisées correspondent-elles à la fenêtre de messages (ni en
moins, ni en double) ? Un dialogue s'est-il ouvert ? Des lignes « Nouvelle fenêtre de Zorro
… ignorée » sont-elles apparues (classe et titre) ? Au premier lancement d'un script (compilation),
`-test` a-t-il bien attendu la fin réelle du calcul ?

### Premier essai de -test (16/12/2026, Zorro64 3.11, compte Demo)

- `-test 60` sur CA_Swing_SRD : clic, fin détectée en 9 s, 14 lignes de messages journalisées ;
  échec à cause de `Error 047: AC no 2024 history` alors que le backtest a continué (2025..2026)
  jusqu'au résultat. Décision du demandeur : clé `ErreursTolerees` dans le `.ini`, avec `047`.
- `-test 5` : « toujours en cours après 5 s : calcul NON interrompu », conforme.

- `-train 60` sur CA_Swing_SRD, autorisé par `[Train] Train=Oui` (ligne 1 du `.ini`) : autorisation
  et avertissement journalisés, fin détectée en 9 s, 11 lignes ; même échec sur Error 047.
- `-train 5` : « toujours en cours après 5 s : calcul NON interrompu », conforme.

À refaire avec `ErreursTolerees=047` dans `[AutomateZorro]` : `-test 60` et `-train 60` doivent
réussir, la ligne Error 047 apparaissant en avertissement « erreur tolérée ».

### Essai de -test et -train avec ErreursTolerees=047 (16/12/2026)

`-select CA_Swing_SRD -test 60 -train 60`, compte Demo : les trois actions réussissent.
Test terminé en 10 s (14 lignes), Train terminé en 3 s (11 lignes), chacun avec
« 1 erreur(s) tolérée(s) » : la ligne Error 047 est journalisée en avertissement.

Libellé du bouton Test pendant un calcul (constat du demandeur) : **« Stop »**. Il confirme le
garde-fou « Zorro occupé » (bouton hors de son libellé de repos) et le suivi de -test/-train.

## Essai de -scenario, -results et -action (version 2.0.0-alpha.7)

Précautions habituelles : **Account sur Demo**, aucun script en cours.

1. Scénario. Créer `Comparaison.txt` dans le dossier courant :

   ```text
   # Comparaison de deux périodes
   -results Essais.csv -on-error continue
   -select CA_Swing_SRD
   -period 60 -test 120
   -period 240 -test 120
   -period 60
   ```

   ```powershell
   .\AutomateZorro.exe --% -dry-run -scenario Comparaison.txt
   .\AutomateZorro.exe --% -scenario Comparaison.txt
   ```

   Attendu : plan de 8 actions (les lignes 2 et 4 et 5 en portent deux chacune) avec « [Comparaison.txt ligne N] » ; puis deux Tests, chacun
   suivi de « Résultat : Profit …, PF … » et « Résultat ajouté à Essais.csv ».

2. Ouvrir `Essais.csv` dans le tableur : 2 lignes, colonnes séparées, nombres reconnus
   (virgule décimale), Period 60 puis 240.

3. Action. Sans `ActionsAutorisees`, `-action Chart` doit être refusé. Ajouter dans
   `[AutomateZorro]` : `ActionsAutorisees=Chart`, puis :

   ```powershell
   .\AutomateZorro.exe --% -action Chart
   ```

   Attendu : la commande Chart de Zorro s'exécute ; « Action Chart terminé » ou, si Zorro
   n'affiche rien dans les messages, « Action Chart lancée, sans suivi » (avertissement, code 0).
   Noter ce qui s'ouvre (fenêtre, classe signalée au journal) et les lignes de messages.
   `Download` ou `History` peuvent être essayés ensuite de la même façon, avec un délai.

### Résultat de l'essai (16/12/2026, version 2.0.0-alpha.7, Zorro64 3.11, compte Demo)

- `-dry-run -scenario Comparaison.txt` : plan de 8 actions, chacune suivie de
  « [Comparaison.txt ligne N] » ; la configuration affichée tient compte de ErreursTolerees=047.
- `-scenario Comparaison.txt` : 8 actions réussies. « rien à faire » pour -select et le
  premier -period 60 (déjà réglés) ; Period 60 → 240 puis retour à 60. Chaque Test a duré
  9 s puis 3 s, avec 14 lignes de messages, l'erreur 047 tolérée, la ligne « Résultat : »
  complète et « Résultat ajouté à Essais.csv ».
- `Essais.csv` : en-tête et 2 lignes conformes (Period 60 puis 240, nombres en virgule
  décimale, perte rangée en Profit négatif -325).
- Les deux Tests donnent exactement les mêmes chiffres en 60 et en 240 : `CA_Swing_SRD` ne
  suit pas le réglage Period de la fenêtre (son source fixe BarPeriod à 60,
  vérifié par le demandeur).
  L'essai décisif ci-dessous montre que `-period` est bien pris en compte par Zorro pour le
  calcul.
- `-action Chart`, avec `ActionsAutorisees=Chart` : sélection faite, aucune ligne de message
  ni calcul en 5 s, d'où l'avertissement puis « OK : Action Chart lancée, sans suivi »
  (code 0). Ce comportement est celui décidé pour une action sans trace.

### Essai décisif de -period

1. Chercher `BarPeriod =` dans le source de `CA_Swing_SRD` (`.cpp`). S'il y figure, la
   première cause est la bonne.
2. Étalon, à la souris d'abord : compiler `tools/Zorro/AZ_Period.cpp` en DLL dans
   `Strategy`, comme vos autres scripts, le choisir dans Script, régler Period à 240 à la souris, cliquer Test et lire la ligne
   « AZ_Period : BarPeriod … ». Si elle donne 240, le script est probant : passer à l'étape 3.
   Si elle donne 60, le script ne voit pas le réglage depuis main() : me le signaler, je
   fournirai une variante avec run().
3. Avec l'outil :

   ```powershell
   .\AutomateZorro.exe --% -select AZ_Period -period 240 -test 30 -period 60 -test 30
   ```

   Attendu : « AZ_Period : BarPeriod 240 » puis « AZ_Period : BarPeriod 60 ». Si la souris
   donnait 240 et que l'outil donne 60, la notification envoyée par `-period` ne suffit pas
   et sera revue.

### Résultat de l'essai décisif (16/12/2026, Zorro64 3.11, compte Demo)

`AZ_Period.cpp` compilé en DLL par le demandeur, Period déjà à 240 dans la fenêtre :

```text
.\AutomateZorro.exe --% -select AZ_Period -period 240 -test 30 -period 60 -test 30
[3/5] -test 30   ->  AZ_Period : BarPeriod 240   (Test terminé en 4 s)
[4/5] -period 60 ->  Period : 240 (position 15) -> 60 (position 11)
[5/5] -test 30   ->  AZ_Period : BarPeriod 60    (Test terminé en 4 s)
```

Le réglage de la fenêtre est vu par le script dès `main()`, et le déplacement fait par
`-period` (240 vers 60) est repris par Zorro pour le Test suivant : **-period est validé pour
le calcul**. Les chiffres identiques de `CA_Swing_SRD` viennent donc du script : le
demandeur a vérifié que son source fixe BarPeriod à 60, ce qui l'emporte sur le réglage
Period de la fenêtre. Exe utilisé : 2.0.0-alpha.7 (avant l'affichage du
compilateur par `-version`).

### Version 2.0.0-alpha.8 compilée sur la VM (16/12/2026)

- Compilée avec VS 2026 sans reciblage : après ouverture puis fermeture de la solution,
  `git status` ne montre ni `.sln` ni `.vcxproj` modifié.
- `-version` : « AutomateZorro 2.0.0-alpha.8 (MSVC 19.52.37029) » (outils v145).

## Essai du rapport complet et de -archive (version 2.0.0-alpha.9)

Précautions habituelles : **Account sur Demo**, aucun script en cours. Utiliser un **nouveau**
fichier CSV (les colonnes ont changé : un ancien `Essais.csv` est refusé).

```powershell
.\AutomateZorro.exe --% -archive Archives -results Rapport.csv -select CA_Swing_SRD -period 60 -test 120 -period 240 -test 120 -period 60
```

Attendu :

1. Pour chaque Test : « Rapport lu : …\Log\CA_Swing_SRD.txt (… valeur(s)) », puis « Archivé
   dans Archives\AAAAMMJJ-HHMMSS_test_CA_Swing_SRD_AC_P60 : n fichier(s) (CA_Swing_SRD.txt…) ».
2. `Rapport.csv` dans le tableur : 2 lignes ; `Bar_period` vaut « 1 hour » dans les deux
   (le script fixe BarPeriod à 60), `Version_Zorro` « 3.112 », `Gain_brut_$`, `Commission_$`,
   `Sortino`… remplis ; colonne `Archive` avec le chemin du sous-dossier.
3. Dans chaque sous-dossier : `contexte.txt` et les fichiers du script réécrits par le Test,
   pas ceux du Test précédent restés intacts.
4. Facultatif, avec un script qui ne passe aucun trade (comme `CA_Controle_Stoch`) :
   « Rapport lu … » puis « (rapport sans statistiques de trades : aucun trade pendant le
   Test ?) » ; seules les premières colonnes du rapport sont remplies.

Le dossier `Archives` et les CSV restent sur la VM : ne pas les versionner.

### Résultat de l'essai (16/12/2026, version 2.0.0-alpha.9, Zorro 3.112, compte Demo)

- Premier essai : rapport « non mis à jour » et archives réduites à `contexte.txt`. Zorro64.exe
  est dans `<Zorro>\Zorro64\`, qui n'a pas de dossier `Log` ; Zorro écrit dans `<Zorro>\Log`.
  Corrigé : `Log` et `Data` sont cherchés dans le dossier de l'exe et dans son parent.
- Second essai, même commande : « Dossiers de Zorro surveillés : <Zorro>\Log ». Pour chaque
  Test (Period 60 puis 240) : « Rapport lu : <Zorro>\Log\CA_Swing_SRD.txt (33 valeur(s)) »,
  puis « Archivé dans Archives\AAAAMMJJ-HHMMSS_test_CA_Swing_SRD_AC_P60 : 2 fichier(s)
  (CA_Swing_SRD.htm, CA_Swing_SRD.txt) » ; 8 actions réussies, 2 lignes dans le CSV.

## Essai de -sweep, -expect, -wait-idle, -account, -launch et -status JSON (version 2.0.0-alpha.10)

Précautions habituelles : **Account sur Demo**, aucun script en cours.

1. Plan d'un balayage, sans rien exécuter :

   ```powershell
   .\AutomateZorro.exe --% -dry-run -select CA_Swing_SRD -sweep slider1, 10..30/10 -test 120 -end-sweep
   ```

   Attendu : 7 actions, dont trois paires `-slider 1, …` / `-test 120` suivies de
   `[balayage slider1=10]`, `=20`, `=30`.
2. Balayage réel, avec seuils et état JSON. `AZ_Period` donne un Test court ; Slider1 ne lui
   sert à rien, l'essai porte sur l'enchaînement :

   ```powershell
   .\AutomateZorro.exe --% -wait-idle 30 -select AZ_Period -results Balayage.csv -sweep period, 60, 240 -test 60 -expect Duree_s<60 -end-sweep -period 60 -status Etat.json
   ```

   Attendu : « Zorro déjà au repos » ; deux Tests (« BarPeriod 60 » puis « 240 ») ; après
   chacun « 1 seuil(s) respecté(s) » ; `Balayage.csv` avec 2 lignes ; `Etat.json` lisible,
   `auRepos` vrai, `compte` « Demo ». `AZ_Period` ne passe aucun trade : l'avertissement
   « Rapport de Zorro non mis à jour » est normal.
3. Seuil non respecté (code de sortie attendu : 2) :

   ```powershell
   .\AutomateZorro.exe --% -select CA_Swing_SRD -test 120 -expect PF>1
   echo $LASTEXITCODE
   ```

   Attendu : « PF>1 : PF vaut 0.89, NON respecté », puis arrêt, `2`.
4. Compte : `-account Demo` (« déjà sur Demo : rien à faire ») ; `-account Real` refusé
   (« seuls les comptes de démo… ») **sans rien modifier** (vérifier dans Zorro).
5. Lancement : Zorro ouvert, `-launch "<chemin>\Zorro64.exe"` → « déjà lancé : rien à faire » ;
   `-launch C:\Windows\System32\cmd.exe` refusé (code 3).
   Puis fermer Zorro à la main et relancer la même commande : Zorro démarre, « Zorro lancé
   (PID …) en … s, au repos » ; vérifier dans Zorro que rien d'autre n'a été lancé.

### Résultat de l'essai (16/12/2026, version 2.0.0-alpha.10, Zorro 3.112, compte Demo)

Les 5 étapes sont conformes :

1. Plan : 7 actions, repères `[balayage slider1=10]`, `=20`, `=30`.
2. « Zorro déjà au repos » ; deux Tests de 4 s (« BarPeriod 60 » puis « 240 ») ; après chacun
   « Duree_s vaut 4, respecté » ; retour de Period à 60 ; `Etat.json` valide (`versionValidee`
   vrai, `compte` Demo, `auRepos` vrai, `occupation` null, nombre de lignes de messages seul).
3. CA_Swing_SRD : rapport lu (33 valeurs), « PF vaut 0.89, NON respecté », arrêt, code 2.
4. `-account Demo` : rien à faire ; `-account Real` refusé, code 2, compte resté sur Demo.
5. Zorro ouvert : « déjà lancé (PID …) : rien à faire » ; `cmd.exe` refusé dès l'analyse
   (code 3) ; Zorro fermé : « Zorro lancé (PID …) en 1 s, au repos », dossier de travail
   `<Zorro>` ; rien d'autre lancé.

## Essai de -trade et -stop, étape 1 : Demo, script sans ordre (version 2.0.0-alpha.11)

**Avant chaque essai -trade** (étapes 1, 2a, 2b, 3) : ouvrir `CA-Zorro.ini` du pilote, lire la
ligne `AllowOrderPlacement` et la **recopier dans le compte rendu**. Pour les étapes 1 et 2a, elle
doit valoir `AllowOrderPlacement=0` : sinon, ne pas lancer l'essai. Le compte Demo de Zorro ne
protège de rien avec CA-Bourse (le pilote se connecte au compte réel).

Précautions : **Account sur Demo**, broker CA-Bourse, Zorro au repos. Script :
`CA_AssetsCA_Verification` (ne passe aucun ordre). Dans le dossier d'essai, `AutomateZorro.ini`
doit contenir une section qui accorde **Demo seulement** à ce script :

```ini
[Trade]
Trade=Demo
Script=CA_AssetsCA_Verification
Broker=CA-Bourse
```

1. Refus avant toute action (aucun clic) :

   ```powershell
   .\AutomateZorro.exe --% -dry-run -trade CA_AssetsCA_Verification, CA-Bourse
   .\AutomateZorro.exe --% -dry-run -trade CA_Swing_SRD, CA-Bourse
   .\AutomateZorro.exe --% -trade CA_AssetsCA_Verification, CA-Bourse -select CA_Swing_SRD
   ```

   Attendu : le premier affiche le droit (`Trade=Demo`) et réussit ; le deuxième est refusé
   (« aucune section [Trade] ne correspond », code 3) ; le troisième est refusé (« interdit
   après -trade », code 3).
2. Double clé : Zorro sur un **autre** script (ex. `AZ_Period`), puis :

   ```powershell
   .\AutomateZorro.exe --% -trade CA_AssetsCA_Verification, CA-Bourse
   ```

   Attendu : « double clé : Zorro affiche le script « AZ_Period »… », Trade **non cliqué**.
3. Session complète, fin naturelle :

   ```powershell
   .\AutomateZorro.exe --% -select CA_AssetsCA_Verification -trade CA_AssetsCA_Verification, CA-Bourse, 180
   ```

   Attendu : « Autorisation Trade : section [Trade] ligne … : Trade=Demo … ordre autorisé » ;
   « Clic sur Trade envoyé » ; messages : nombre seul plus la ligne `Trade: …` ; selon la durée
   du script, « session Trade démarrée » ou « session Trade terminée d'elle-même ».
4. Session arrêtée par -stop : relancer l'étape 3 avec le délai par défaut (60 s), puis, pendant
   la session :

   ```powershell
   .\AutomateZorro.exe -status etat-trade.json
   .\AutomateZorro.exe -select AZ_Period
   .\AutomateZorro.exe -stop garder
   ```

   Attendu : `etat-trade.json` avec `"activite": "trade"`, `"auRepos": false` et
   `"versionValidee": true` (noter le titre `fenetre` pendant la session) ; `-select`
   refusé (« le bouton Trade affiche « Stop » ») ; `-stop garder` :
   « Dialogue « Stop trading? » : réponse Oui (IDYES) », puis « session Trade arrêtée
   (confirmation Oui), déconnexion du broker confirmée ». Un second `-stop garder` : « rien à
   faire ».
5. Garde-fou du script : `-select CA_Swing_SRD`, ajouter une section `[Trade]` `Trade=Demo`
   pour CA_Swing_SRD, puis `-trade CA_Swing_SRD, CA-Bourse`. Attendu : échec (« session
   terminée sans avoir démarré » ou dialogue laissé à l'humain), aucun ordre. Retirer ensuite
   la section.

Pour le diagnostic, ajouter `-verbose` à l'étape 3 : le journal compare les handles de la
fenêtre, des messages et du bouton Trade avant le clic et après le suivi.

Ne jamais commiter `Log\<script>_demo.log` ni les archives d'une session Trade.

### Résultat de l'étape 1 (17/12/2026, version 2.0.0-alpha.11, Zorro 3.112, compte Demo)

Les 5 essais sont conformes :

1. `-dry-run -trade CA_AssetsCA_Verification, CA-Bourse` : droit `Trade=Demo` affiché ;
   `CA_Swing_SRD` sans section : refus avant toute action (code 3) ; `-select` après `-trade` :
   refus (code 3). Sous PowerShell, `--%` est indispensable (sinon un seul paramètre reçu).
2. Zorro sur `AZ_Period` : refus par la double clé, Trade non cliqué.
3. Premier essai avec un exe intermédiaire : Zorro ne répond pas pendant la connexion du plugin,
   le suivi concluait trop tôt (corrigé : tolérance de 20 s, fenêtre relue, handles inchangés
   constatés). Ensuite : suivi de 60 s, « session démarrée, en attente de la première barre » ;
   suivi de 180 s, « session terminée d'elle-même en 97 s », sans erreur. Zorro attend la première
   barre 1 à 2 minutes la nuit (marché fermé, BarPeriod = 1).
4. Pendant la session : `-status` donne `activite` trade, `auRepos` faux, `versionValidee` vrai
   (titre « Zorro64 3.11 - CA_AssetsCA_Verification Demo ») ; `-select` refusé (liste Script
   désactivée par Zorro pendant le Trade) ; `-stop garder` : « Stop trading? » répondu Oui
   (IDYES), « session Trade arrêtée (confirmation Oui), déconnexion du broker confirmée ».
5. `CA_Swing_SRD` autorisé temporairement : son garde-fou arrête le script, `-trade` échoue
   (« session Trade terminée sans avoir démarré », 13 s), aucun ordre.

## Essai de -trade et -stop, étape 2a : trade fantôme, aucun ordre

**Avant chaque essai -trade** (étapes 1, 2a, 2b, 3) : ouvrir `CA-Zorro.ini` du pilote, lire la
ligne `AllowOrderPlacement` et la **recopier dans le compte rendu**. Pour les étapes 1 et 2a, elle
doit valoir `AllowOrderPlacement=0` : sinon, ne pas lancer l'essai. Le compte Demo de Zorro ne
protège de rien avec CA-Bourse (le pilote se connecte au compte réel).

But : observer le ou les dialogues de Zorro au Stop **quand un trade est ouvert** (texte exact,
titre, boutons), avant de coder la réponse de `-stop garder|fermer`.

Précautions :
- **Le compte Demo ne protège de rien** avec CA-Bourse (le pilote se connecte au compte réel) :
  vérifier que `CA-Zorro.ini` contient `AllowOrderPlacement=0` (le plugin refuse alors tout ordre
  avant la banque).
- Script : `tools/Zorro/AZ_Phantom.cpp`, compilé en DLL dans `Strategy`. Il n'ouvre qu'un trade
  **fantôme** (`TR_PHANTOM`), jamais envoyé au broker. Possible marché fermé.
- `AutomateZorro.ini` du dossier d'essai :

  ```ini
  [Trade]
  Trade=Demo
  Script=AZ_Phantom
  Broker=CA-Bourse
  ```

1. **À la souris d'abord.** Sélectionner `AZ_Phantom`, Account sur Demo, cliquer Trade. Attendre
   « [AZ_Phantom] trade fantome ouvert … » (prix sans signification marché fermé) (après la première barre, 1 à 2 minutes la
   nuit). Si « ouverture refusee par Zorro … » se répète, noter le message et arrêter : Zorro
   refuse peut-être d'ouvrir un trade quand l'actif est « Closed », et l'essai devra se faire en
   séance. Cliquer Stop, puis **pour chaque dialogue** : capture d'écran (titre, texte, boutons).
   À la question sur la fermeture des trades, répondre **Oui** ; à « Stop trading? », Oui.
2. **Réponse Non.** Recommencer, mais répondre **Non** à la question de fermeture, puis Oui à
   « Stop trading? ». Noter ce que deviennent le trade et les messages. Relancer Trade : le script
   doit écrire « trade(s) fantome(s) repris de la session precedente » (Zorro recharge les trades ouverts), sans
   en ouvrir un autre. Cliquer Stop et répondre Oui partout pour le fermer.
3. **Par AutomateZorro, comportement actuel.** Avec un trade fantôme ouvert :

   ```powershell
   .\AutomateZorro.exe --% -select AZ_Phantom -trade AZ_Phantom, CA-Bourse, 180
   .\AutomateZorro.exe -stop garder
   ```

   Attendu aujourd'hui : `-stop` ne connaît pas encore le dialogue sur les trades : « dialogue
   inattendu … aucune réponse envoyée », échec. Répondre à la main (Oui, puis Oui).
   Après observation, `-stop` saura y répondre (garder → Non, fermer → Oui) et cette étape sera
   refaite.

Si le script écrit « !!! TRADE REEL OUVERT » ou « !!! LE TRADE OUVERT N'EST PAS FANTOME » :
il s'arrête sans toucher au trade ; **arrêter l'essai**. Si Zorro demande alors s'il faut fermer
les trades, répondre **Non** (fermer enverrait un vrai ordre). Vérifier le compte sur le site de
la banque et prévenir.

Si le dialogue sur les trades n'apparaît pas pour un trade fantôme, l'étape 2b (vrai ordre en
attente, en séance) ne se fera que sur décision explicite du demandeur.

### Résultat de l'étape 2a (17/12/2026, Zorro 3.11.2, compte Demo, `AZ_Phantom`)

1. Trade fantôme ouvert : `{FR0013227113::I00101} Long 1@103.60`. Au Stop, **seul « Stop
   trading? »** (Oui / Non) ; après Oui, `[Stop]` puis `Logout.. ok`, sans fermeture du trade.
2. Relancé : `{…} resumed - lots 1`, et « 1 trade(s) fantome(s) repris de la session precedente :
   aucun nouveau trade ». Zorro conserve le trade fantôme d'une session à l'autre.
3. `-select AZ_Phantom` pendant la session : refusé (liste Script désactivée par Zorro), comme
   attendu ; `-stop garder` : « Stop trading? » répondu Oui, session arrêtée, déconnexion
   confirmée.

Le trade fantôme reste enregistré par Zorro : sans effet chez le broker. Le dialogue de fermeture
des trades n'est pas apparu ; voir `docs/Trade.md`.

## Essai de -broker (version 2.0.0-alpha.14)

Précautions : Zorro au repos, Account sur Demo. Noter d'abord les brokers de la liste Broker
(avec `-status`) et le broker affiché.

1. **À la souris d'abord** : choisir un autre broker dans la liste, puis revenir au broker
   d'origine. Noter : les messages apparus dans la fenêtre de Zorro ; la liste **Account**
   (son contenu, liste déroulée, et l'entrée choisie) ; la liste **Script**. Si un dialogue
   s'ouvre, ou si Zorro se connecte : s'arrêter et prévenir.
2. Par AutomateZorro, `<autre>` étant un autre broker de la liste :

   ```powershell
   .\AutomateZorro.exe --% -broker <autre> -status
   .\AutomateZorro.exe --% -broker CA-Bourse -broker CA-Bourse
   .\AutomateZorro.exe --% -broker CA-Bours
   ```

   Attendu : « Broker = « <autre> » ; observé 3 s : Account « Demo » et Script inchangés,
   aucun dialogue ; N nouvelle(s) ligne(s) de messages », puis le retour sur CA-Bourse et « Broker déjà sur « CA-Bourse » : rien à
   faire » ; le dernier échoue avec une suggestion, sans rien modifier.

### Résultat de l'étape 1 de -broker (17/12/2026, Zorro 3.11.2)

À la souris : changer de broker modifie le contenu de la liste Broker et **absolument rien
d'autre** (aucun message, Account et Script inchangés, aucun dialogue).

### Résultat de l'essai de -broker par l'outil (17/12/2026, version 2.0.0-alpha.14)

`-broker Offline` : changement, puis observation de 3 s : Account « Demo » et Script inchangés,
aucun dialogue, aucun message. Retour sur `CA-Bourse`, puis « déjà sur CA-Bourse : rien à
faire ». `-broker CA-Bours` : échec avec la suggestion « CA-Bourse », rien modifié.

## Essai de -trade et -stop, étape 2b : VRAI ordre en attente (décision du demandeur, 17/12/2026)

**Cet essai passe un vrai ordre à la banque.** But : voir si Zorro demande de fermer les trades
au Stop quand un vrai trade est en attente (il ne l'a pas demandé pour un trade fantôme).
L'essai se fait **entièrement à la souris** : AutomateZorro n'intervient pas, aucune section
`[Trade]` n'est ajoutée.

Préparation :
1. **En séance** (9 h 05 – 17 h 25, heure de Paris, lundi-vendredi) et **bourse ouverte ce
   jour-là** (le script ne connaît pas les jours fériés d'Euronext).
2. `tools/Zorro/AZ_Ordre.cpp` : passer `ESSAI_AUTORISE` à 1 **localement**, compiler en DLL dans
   `Strategy`. Ne jamais commiter cette modification. Le témoin `Data\AZ_Ordre.envoye` ne doit pas
   exister (sinon le script quitte sans rien faire).
3. `CA-Zorro.ini` : passer `AllowOrderPlacement` à 1 **pour cet essai seulement**. Recopier la ligne
   dans le compte rendu.

Ce qu'en dit le développeur du pilote CA-Bourse (17/12/2026) :
- sans choix, l'ordre partirait sur le compte principal (celui du login). `AZ_Ordre` choisit le
  compte **CTO_CA** (choix du demandeur) et le règlement **au comptant** (CPT) par deux commandes du
  pilote, à l'ouverture du script ; refusées, le script quitte sans ordre. L'annulation au Stop se
  fait sur le compte où l'ordre a été passé ;
- si un fichier `History\AssetsCTO_CA.csv` ou un `ListeActifs=` dans `[CA_COMPTE_CTO_CA]` existe,
  SOI doit y figurer (sinon refus local, rien envoyé) ;
- la banque le reçoit avec une validité **« jour » (GFD)**, même en GTC dans Zorro : non annulé,
  il **tombe le soir** ; risque résiduel : exécution si SOI perd environ 20 % dans la journée ;
- le pilote envoie **toujours** une validité jour (GFD) : TR_GTC ne change que son comportement
  vis-à-vis de Zorro (identifiant rendu tout de suite, trade en attente) ; −20 % : aucun rejet
  constaté lors de ses recettes. Si la banque refusait l'écart : **ne rien improviser sur la VM** ;
  rapprocher la limite (−10 %) augmente le risque d'exécution et demande une **nouvelle décision**
  du demandeur, puis un nouvel essai (témoin supprimé seulement sur cette décision) ;
- un premier refus « cours incohérent » est normal : le pilote apprend le pas de cotation et
  refait **un** envoi calé au pas inférieur ;
- à la fermeture d'un trade dont l'ordre n'est pas exécuté, le pilote **annule** l'ordre à la
  banque, sans ordre de clôture (`CA_EXIT_PENDING_CANCELLED … annulation=ok`) ; en cas d'échec
  (`annulation=ECHEC`), annuler sur le site.

Déroulement, **à la souris** :
1. Sélectionner `AZ_Ordre`, cliquer Trade. Attendu : « [AZ_Ordre] ACHAT LIMITE 10 x FR0013227113
   a … », puis une ligne sur l'état de l'ordre.
   Attendu aussi, au démarrage : « compte des ordres CTO_CA, reglement CPT : acceptes par le
   pilote ». Sinon le script quitte sans ordre.
   Noter dans le compte rendu la ligne « etat Zorro du trade : TradeIsPending=… TradeIsOpen=… » et
   le **chemin réel du témoin** `AZ_Ordre.envoye` (attendu dans `<Zorro>\Data`, non vérifié).
2. **Sur le site de la banque**, avant tout autre geste : l'ordre d'achat limité apparaît.
   - **En attente (non exécuté)** : passer à l'étape 3.
   - **Exécuté** (position réelle de 10 SOI) : **ne pas cliquer Stop**. Un Oui à une question de
     fermeture vendrait les 10 SOI. Le demandeur décide d'abord : garder la position (Stop, puis
     **Non** à la question de fermeture) ou la vendre (Stop, puis Oui).
3. Cliquer Stop. **Capture de chaque dialogue** (titre, texte, boutons). Ordre en attente : à une
   question sur la fermeture des trades, répondre **Oui** (le pilote annule l'ordre à la banque) ;
   à « Stop trading? », Oui. Noter les messages de Zorro jusqu'à `Logout`.
4. **Sur le site** : l'ordre est **« Annulé »**. Sinon, l'annuler à la main.
5. Relever `Plugin64\CA-Zorro-Ordres.log` : `CA_ORDER_ACCOUNT name=CTO_CA`,
   `CA_SETTLEMENT_OVERRIDE CPT`, `CA_ASSET_COMPTANT … compte=CTO_CA reglement=CPT comptant=1`,
   `CA_ORDER_PLACED … reglement=CPT … type=GTC`, puis `CA_EXIT_PENDING_CANCELLED` s'il y a eu
   fermeture. Le pilote n'a **aucune commande qui lit** le compte courant : la preuve du compte est
   `CA_ORDER_ROUTED asset=FR0013227113 account=CTO_CA` (absente si le compte principal est déjà
   CTO_CA). Une ligne `BROKER_LOGIN` ou `CA_ACCOUNT_SELECTED` **entre** le dernier
   `CA_ORDER_ACCOUNT name=CTO_CA` et `CA_ORDER_PLACED` signalerait une reconnexion : vérifier alors
   le compte de l'ordre sur le site. Ne pas commiter ce journal ; le développeur du pilote peut
   relire les lignes `CA_ORDER_*`, sans numéro de compte.

Fin d'essai, dans tous les cas :
- **supprimer la DLL d'`AZ_Ordre` de `Strategy` (obligatoire)** : la DLL compilée avec la valeur 1
  reste armée ; puis remettre `ESSAI_AUTORISE` à 0 dans le source ;
- `AllowOrderPlacement=0` dans `CA-Zorro.ini`, ligne recopiée dans le compte rendu ;
- sur le site : **aucun ordre en cours et aucune position SOI** (sauf décision de garder) ;
- dans Zorro : aucun trade résiduel d'`AZ_Ordre` (fichier `.trd` du script dans `Data`), sinon il
  serait rechargé au prochain lancement ;
- garder le témoin `Data\AZ_Ordre.envoye` tant qu'aucun nouvel essai n'est décidé.

### Résultat de l'étape 2b (17/12/2026, Zorro 3.11.2, `AZ_Ordre`, pilote CA-Bourse)

- Ordre d'achat limite de 10 SOI (FR0013227113) à 89,56, compte CTO_CA, règlement CPT, GTC dans
  Zorro : transmis et **en attente** sur le site de la banque.
- Zorro l'affiche `Long 0@89.56` ; le script relève `TradeIsPending=0 TradeIsOpen=1` : un ordre
  limite transmis non exécuté est « ouvert » pour Zorro.
- Au Stop (souris) : dialogue « Zorro64 », **« Close open trades? »**, Oui/Non ; Oui ; puis
  « Stop trading? », Oui/Non ; Oui.
- Le pilote a reçu une demande d'annulation (`CA_ORDER_CANCEL … ok=1`) ; sur le site, l'ordre est
  **annulé**. Le mécanisme interne de Zorro n'est pas observé.
- Témoin `Data\AZ_Ordre.envoye` écrit (conservé).
- Fin d'essai confirmée par le demandeur : **DLL d'`AZ_Ordre` supprimée de `Strategy`** ; `AllowOrderPlacement=0` remis dans `CA-Zorro.ini` ;
  `Data\AZ_Ordre.trd` supprimé, Zorro fermé ; ordre vu sur le compte CTO_CA sur le site.
- Conclusion (relecteur et développeur du pilote) : essai probant ; décision du demandeur : rétablir
  `-stop fermer` (2.0.0-alpha.15).

## Essai de -stop (version 2.0.0-alpha.15)

Sans ordre réel (aucune session ou trade fantôme seul), à faire en premier :

```bat
AutomateZorro.exe -version
AutomateZorro.exe -dry-run -stop fermer
AutomateZorro.exe -dry-run -stop fermer, 0
```

Attendu : `2.0.0-alpha.15`, code 0, puis code 3 (délai invalide).

Avec `AZ_Phantom` en Trade (étape 2a, aucun ordre) :
- `-stop fermer` **sans** section `[Trade]` `Trade=Real` pour `AZ_Phantom` : refusé avant tout clic
  (droit Real exigé, même en Demo).
- `-stop garder` : « Stop trading? » répondu Oui ; aucune question de fermeture attendue.

**`-stop fermer` avec un trade réel : validé par l'outil à l'étape 2c (voir son résultat) ; `-stop garder` avec un trade réel : validé à l'essai B du 21/12/2026.**

## Étape 2c (décision du demandeur, 17/12/2026) : -stop fermer par l'outil, trace `compte=` du pilote

**Nouvel ordre réel.** Un seul ordre, en attente, non exécutable, annulé par `-stop fermer`. Il sert
à deux validations :
- AutomateZorro : réponse de l'outil à « Close open trades? » (Oui), puis à « Stop trading? » ;
- pilote CA-Bourse : nouvelle trace `compte=<nom>` (PR CA-Zorro 20, non fusionnée) sur
  `CA_ORDER_PLACED` et `CA_ORDER_CANCEL`. Les ordres envoyés ne changent pas.

### Préalables, dans cet ordre

1. **AutomateZorro 2.0.0-alpha.15** (PR 20 fusionnée) compilé sur la VM : `-version` donne
   `2.0.0-alpha.15`, et les essais sans ordre de la section « Essai de -stop (version
   2.0.0-alpha.15) » sont conformes.
2. **Pilote de la PR** : sur le poste de développement, compiler la DLL x64 depuis la branche
   `claude/wizardly-euler-bq2r9i` (commit `44a0553`), **sans aucune modification locale**.
3. Sur la VM : installer cette DLL et faire passer `banc_zorro` **entièrement vert avant l'ordre
   réel**.
4. La ligne `BUILD id=V3.50.2 commit=44a0553 compiled=… arch=x64`, écrite à chaque connexion dans la
   **trace IT_FINANCE** du pilote (fichier de `TraceFile` dans `CA-Zorro.ini`, `CA-Zorro-ITF.log` par
   défaut, en pratique à côté de Zorro ; **pas** dans `CA-Zorro-Ordres.log`), prouve que c'est la DLL
   de la PR. Elle n'est écrite qu'avec `[IT_FINANCE] Trace=1` (ou plus) : le passer à 1 pour l'essai
   si besoin, en notant sa valeur d'origine. Seul `commit=44a0553` **sans suffixe** est accepté.
   **Pas de ligne `BUILD`, ou `commit=44a0553+modifie`** (compilée avec des fichiers modifiés) **ou
   tout autre suffixe** : **arrêt, pas d'ordre**.
5. **En séance** (9 h 05 – 17 h 25, heure de Paris, lundi-vendredi), **bourse ouverte ce jour-là**.
6. `AZ_Ordre` : supprimer le témoin `Data\AZ_Ordre.envoye` (la décision de 2c l'autorise), garder
   une copie ailleurs si voulu ; vérifier que `Data\AZ_Ordre.trd` n'existe pas ; passer
   `ESSAI_AUTORISE` à 1 **localement**, compiler la DLL dans `Strategy` (ne jamais commiter).
7. `CA-Zorro.ini` : `AllowOrderPlacement=1` **pour cet essai seulement** (ligne recopiée).
8. `AutomateZorro.ini` : section temporaire, exigée par `-stop fermer` (droit Real, même en Demo) :

   ```ini
   [Trade]
   Trade=Real
   Script=AZ_Ordre
   Broker=CA-Bourse
   ```

   Contrôle sans effet : `AutomateZorro.exe -dry-run -stop fermer, 120` → code 0.

### Déroulement

**Règle d'arrêt** : au premier écart (message, dialogue ou trace inattendu), on n'improvise pas et on
ne relance rien : annuler l'ordre sur le site si besoin, puis fin d'essai complète.

1. Lancer `AZ_Ordre` en Trade **à la souris**, comme en 2b (pas `-trade` : seul `-stop fermer` est à
   valider). Attendu :
   « compte des ordres CTO_CA, reglement CPT : acceptes par le pilote », puis « ACHAT LIMITE 10 x
   FR0013227113 a … » et la ligne « etat Zorro du trade … ».
2. **Sur le site** : l'ordre d'achat limité est **en attente** sur CTO_CA.
   **Exécuté** : ne rien lancer ; le demandeur décide (un Oui vendrait les 10 SOI).
3. `AutomateZorro.exe -stop fermer, 120` (délai porté à 120 s : le Stop inclut l'annulation chez le
   broker). Attendu dans la console et le journal :
   « Dialogue « Close open trades? » : réponse Oui (IDYES), fermeture demandée à Zorro. »,
   « Dialogue « Stop trading? » : réponse Oui (IDYES). », puis un succès « session Trade arrêtée …
   fermeture des trades demandée à Zorro (Oui à « Close open trades? ») : vérifier chez le broker ».
   Si l'outil échoue alors que le dialogue est **exactement** « Close open trades? » : le noter
   (défaut de l'outil), puis répondre Oui à la souris si l'ordre est **en attente**. **Tout autre
   dialogue** : capture, **aucune réponse**, le demandeur décide.
4. **Sur le site** : l'ordre est **« Annulé »**. Sinon, l'annuler à la main.
5. Relever pour le développeur du pilote :
   - dans la trace IT_FINANCE : **uniquement** la ligne `BUILD … commit=44a0553 …` ; ne transmettre ni
     recopier le reste de ce fichier (il peut contenir des réponses de la banque et des identifiants) ;
   - dans `Plugin64\CA-Zorro-Ordres.log` (journal d'audit, écrit même avec `Trace=0`, il fait foi ;
     ces lignes figurent aussi dans la trace IT_FINANCE) :
   - `CA_ORDER_PLACED … reglement=CPT compte=CTO_CA` ;
   - `CA_ORDER_CANCEL id=… ok=1 compte=CTO_CA reponse=…` (ou `… ok=1 compte=CTO_CA (annulation de
     tous les ordres)`, également valable).
   Vérifier que `compte=` donne le **nom** CTO_CA et qu'**aucun numéro de compte** n'apparaît ; si un
   numéro apparaît, le signaler **sans le recopier**. Ne commiter aucun de ces journaux.

### Fin d'essai, dans tous les cas

- **supprimer la DLL d'`AZ_Ordre` de `Strategy` (obligatoire)** ; `ESSAI_AUTORISE` à 0 ;
- `AllowOrderPlacement=0` dans `CA-Zorro.ini`, ligne recopiée ; `[IT_FINANCE] Trace` remis à sa
  valeur d'origine s'il a été changé ;
- retirer la section `[Trade]` d'`AZ_Ordre` d'`AutomateZorro.ini` ;
- Zorro fermé : supprimer `Data\AZ_Ordre.trd` ;
- sur le site : aucun ordre en cours, aucune position SOI ;
- remettre la DLL du pilote de la version validée (V3.50.2) si celle de la PR ne doit pas rester ;
- garder le nouveau témoin `Data\AZ_Ordre.envoye`.

### Résultat de l'étape 2c (17/12/2026, AutomateZorro 2.0.0-alpha.15, pilote CA-Bourse 44a0553)

- Préalables conformes : `-version` 2.0.0-alpha.15 (MSVC 19.52) ; `banc_zorro` vert (49 PASS,
  0 échec) ; `BUILD id=V3.50.2 commit=44a0553 compiled=Dec 17 2026 14:24:57 arch=x64` (sans suffixe) ;
  `-dry-run -stop fermer` et `-dry-run -stop fermer, 120` → 0, `-dry-run -stop fermer, 0` → 3.
- `AZ_Ordre` lancé à la souris (liste Account sur Real) : ordre d'achat limite 10 x FR0013227113 à
  89,28, CPT, compte CTO_CA, GTC, **en attente** sur le site.
- Incident sans conséquence : `.\AutomateZorro.exe -stop fermer, 120` lancé sous **PowerShell** sans
  `--%` est refusé à l'analyse (« 'fermer 120' : garder ou fermer attendu »), **aucune action** :
  PowerShell retire la virgule. Relancé avec `--%`.
- `.\AutomateZorro.exe --% -stop fermer, 120` : droit `[Trade]` ligne 20 `Trade=Real` (compte Real) ;
  clic sur Stop ; « Close open trades? » : **Oui (IDYES)** ; « Stop trading? » : **Oui (IDYES)** ;
  2 lignes de messages (non recopiées) ; « session Trade arrêtée (confirmation Oui), déconnexion du
  broker confirmée ; fermeture des trades demandée à Zorro (Oui à « Close open trades? ») : vérifier
  chez le broker ». Code 0.
- Journal d'audit du pilote : `CA_ORDER_PLACED id=… reglement=CPT compte=CTO_CA type=GTC` à 14:03:01Z,
  puis `CA_ORDER_CANCEL id=… ok=1 compte=CTO_CA` à 14:06:55Z (une seconde après le Stop) ; aucun
  numéro de compte. Ordre **annulé** chez CA-Bourse (confirmé par le demandeur).
- Fin d'essai confirmée par le demandeur : DLL d'`AZ_Ordre` supprimée ; `AllowOrderPlacement=0` ;
  `Trace` remis à sa valeur d'origine ; section `[Trade]` d'`AZ_Ordre` retirée ; `.trd` supprimé,
  Zorro fermé ; aucun ordre ni position chez la banque.
- Titre de la fenêtre et `-status` relevés seulement **après** la session (Zorro au repos :
  « Zorro64 3.11 - AZ_Ordre », Account Real) : à relever **pendant** la session à l'étape 3.
- Conclusion : `-stop fermer` avec un ordre réel en attente : **validé par l'outil** (2.0.0-alpha.15, étape 2c) ; vente d'une position exécutée : **non observée**. Trace `compte=` du pilote validée par son développeur.

## Étape 3 réduite (décision du demandeur, 20/12/2026) : compte Real, aucun ordre, marché fermé

But : `-trade` et `-stop` avec la liste Account sur **Real**, sans aucun ordre ; relever le titre
et `-status` **pendant** la session ; voir le message de `-stop fermer` sans question de fermeture.

### Préalables, Zorro fermé

1. `CA_AssetsCA_Verification` : confirmer **d'après son source** qu'il n'appelle ni `enterLong`,
   `enterShort`, `exitLong`, `exitShort`, ni `exitTrade`, et qu'il n'appelle pas `quit()` pendant la
   session (sinon c) et d) ne testent rien).
2. Aucun fichier `Data\CA_AssetsCA_Verification*.trd`.
3. **Sur le site : aucun ordre en attente**, sur aucun compte. `-stop fermer` répond Oui sans
   demander, et `AllowOrderPlacement=0` ne bloque pas les annulations (voir `docs/Trade.md`).
4. `CA-Zorro.ini` : `AllowOrderPlacement=0`, ligne recopiée.
Un point non conforme : arrêt, le demandeur décide.

### Déroulement

Zorro ouvert, au repos, broker CA-Bourse, **Account sur Real à la souris** (`-account` refuse Real).
Sous PowerShell, garder `--%`.

- a) Avec la section existante `Trade=Demo` pour ce script :
  `-select CA_AssetsCA_Verification -trade CA_AssetsCA_Verification, CA-Bourse` → refus avant clic.
  Relever le **texte** : il doit citer le compte réel (liste Account « Real »), pas `DemoNonFiable`
  (qui refuse déjà `Trade=Demo` pour CA-Bourse quel que soit le compte) ; sinon a) ne prouve rien.
- b) Ajouter une section temporaire `Trade=Real`, `Script=CA_AssetsCA_Verification`,
  `Broker=CA-Bourse`, puis `-trade-limit demo -trade CA_AssetsCA_Verification, CA-Bourse` → refus.
- c) `-trade CA_AssetsCA_Verification, CA-Bourse, 60 -status etat-real.json -stop garder` : relever
  la ligne `Trade: …`, le titre (`fenetre`) et `versionValidee` ; attendu : seul « Stop trading? ».
- d) `-trade CA_AssetsCA_Verification, CA-Bourse, 60 -stop fermer` : attendu « aucune question de
  fermeture posée par Zorro … : rien n'a été fermé ».
- Une question « Close open trades? » imprévue est un écart : la signaler, ne rien relancer.
- Si `-stop` refuse pour une version non validée : arrêt à la souris (Stop, Non à une éventuelle
  question de fermeture, Oui à « Stop trading? ») et relever le titre exact pour corriger son
  décodage.
- Session terminée d'elle-même avant `-stop` (« rien à faire ») : c'est un **écart**. Noter le
  message de fin et la cause, **ne pas relancer en boucle**. Si le script s'arrête de lui-même par
  conception, en choisir un autre qui reste en séance sans ordre (par exemple `AZ_Phantom`, trade
  fantôme), sur décision du demandeur.

### Fin

Retirer la section `Trade=Real`, remettre Account sur Demo.

### Constats du premier essai (20/12/2026, 2.0.0-alpha.15, pilote V3.50.3 annoncée)

- `CA_AssetsCA_Verification` écarté : son source fait `quit("Verification terminee.")` dès la première
  barre ; remplacé par `AZ_Phantom` (décision du demandeur). `AllowOrderPlacement=0` recopié.
- a) et b) : refus avant toute action, **mais par le contrôle d'avance** de `-trade`, qui refuse
  `Trade=Demo` pour un broker de `DemoNonFiable` **sans lire la liste Account** (message alors trompeur,
  reformulé en 2.0.0-alpha.16). Ils ne prouvent rien sur la lecture du compte. La section de la ligne 15
  avait été passée en `Trade=Real` au lieu d'ajouter une section temporaire : à remettre à `Trade=Demo`.
- Une session `AZ_Phantom` a été lancée **à la souris** entre b) et c) (clic sur Trade, confirmé par le
  demandeur) : trade fantôme `{…} Long 1@115.70` ouvert, dimanche. c) et d) ont alors été refusés avant
  tout clic (« le bouton Trade affiche « Stop » … Trade refusé ») : comportement attendu. La session a
  ensuite été arrêtée hors de l'outil.
- `-status` au repos : « Account : Real (type : réel) ».

### Procédure corrigée

**a) facultatif : refus au clic, avec le broker Offline** (pas dans `DemoNonFiable`, aucune
connexion). **Non fait : jugé non nécessaire par le demandeur (20/12/2026)** ; procédure gardée pour
mémoire :
1. Vérifier à la souris que la liste Account propose Real avec le broker Offline ; mettre Account sur
   Real. `-status` doit donner « Broker : Offline » et « Account : Real ».
2. Section temporaire **ajoutée à la fin du fichier** (la dernière section qui correspond l'emporte) :
   `Trade=Demo`, `Script=AZ_Phantom`, `Broker=Offline`. Contrôle à blanc :
   `-dry-run -select AZ_Phantom -trade AZ_Phantom, Offline` → 0, avec la mention `Trade=Demo`.
3. `-select AZ_Phantom -trade AZ_Phantom, Offline` : attendu un refus **avant clic** citant la liste
   Account « Real » ou le type réel ; le bouton Trade reste « Trade » et le nombre de messages ne change
   pas.
4. Si Trade est cliqué quand même (défaut de lecture) : arrêt par `-stop garder` ou à la souris, ne rien
   relancer.
5. Fin : retirer la section, remettre Broker et Account comme avant.

**Avant le nouvel essai** : la ligne 15 (`AZ_Phantom`) est remise à `Trade=Demo`, confirmé par le
demandeur et consigné.

**c) et d)** ensuite, sur CA-Bourse, avec une section **temporaire** `Trade=Real` pour `AZ_Phantom`,
**ajoutée à la fin du fichier** ; contrôle à blanc `-dry-run -trade AZ_Phantom, CA-Bourse` → 0, avec
la mention `Trade=Real`. Si la DLL du pilote a changé depuis 2c (V3.50.3), relever la ligne `BUILD`
avant c) et d), qui se connectent au compte réel.
`-status` doit donner « Account : Real » juste avant ; `Data\AZ_Phantom.trd` copié puis supprimé, Zorro
fermé ; **aucun clic manuel** sur Trade. Les anciens a) et b) restent utiles comme contrôles du refus
d'avance (message « compte de Zorro non lu » depuis 2.0.0-alpha.16).

### Résultat de l'étape 3 réduite (20/12/2026, Zorro 3.11.2, CA-Bourse, Account Real, `AZ_Phantom`)

- c) `-trade AZ_Phantom, CA-Bourse, 60 -status etat-real.json -stop garder` : « Autorisation Trade :
  section [Trade] ligne 15 : Trade=Real ; compte réel : ordre autorisé (liste Account « Real ») » ;
  clic sur Trade (compte Real) ; session démarrée (ligne `Trade: AZ_Phantom FR0013227113 2026-12-20`) ;
  `-status` **pendant la session** : titre « Zorro64 3.11 - AZ_Phantom Real », Account Real (type réel),
  Test et Train inactifs ; `-stop garder` : seul « Stop trading? », Oui, déconnexion confirmée.
- d) `-trade AZ_Phantom, CA-Bourse, 60 -stop fermer` : droit « Real exigé quel que soit le compte ;
  liste Account « Real » » ; seul « Stop trading? », Oui ; « aucune question de fermeture posée par
  Zorro (…) : rien n'a été fermé ». Code 0.
- Le trade fantôme **n'a pas été ouvert** (Stop avant la première barre) : le message de `fermer` sans
  question a été vu avec une session **sans aucun trade** ; le cas « trade fantôme seul » a été revu
  ensuite (section suivante) : validé.
- Établi : au clic, la liste Account est lue « Real » ; le titre d'une session Real se termine par
  « Real » ; `-stop` agit (version reconnue). Chemin de **refus au clic** (droit Demo, compte Real) :
  non vu en situation, couvert par les tests unitaires ; test Offline jugé non nécessaire par le
  demandeur (20/12/2026).
- Écarts de procédure : a) Offline et contrôles à blanc non faits ; droit pris sur la ligne 15 passée en
  `Trade=Real`, et non sur une section temporaire. Ligne 15 remise à `Trade=Demo`, vérifiée par
  `-dry-run -trade AZ_Phantom, CA-Bourse` (refus d'avance, code 3 ; exécutable encore en alpha.15,
  ancien libellé du refus).
- `etat-real.json` (pendant la session c) : `"versionValidee": true`.
- `Data\AZ_Phantom.trd` : supprimé avant le lancement de Zorro (d'après le souvenir du demandeur), puis
  supprimé de nouveau, Zorro fermé, après l'essai.

### `-stop fermer` avec un trade fantôme seul (20/12/2026, 2.0.0-alpha.15, Account Real)

- `AllowOrderPlacement=0` recopié ; droit pris sur la ligne 15 passée en `Trade=Real` (écart répété).
- `-select AZ_Phantom -trade AZ_Phantom, CA-Bourse, 60` (18:54:25, heure de Paris) : `Trade=Real`,
  liste Account « Real », session démarrée.
- Messages de Zorro (capture du demandeur) : `[1: Sun 26-12-20 17:56]`, `{FR0013227113::I00101} Long
  1@115.70 at 17:56:00`, « [AZ_Phantom] trade fantome ouvert », puis `[Stop] at 17:56` et `Logout.. ok`
  (heures UTC) : le trade fantôme était **ouvert avant le Stop**.
- `-stop fermer, 120` (18:56:33) : seul « Stop trading? », Oui ; « aucune question de fermeture posée
  par Zorro (…) : rien n'a été fermé ». Comportement de l'étape 2a confirmé par l'outil.
- **Décision du demandeur (20/12/2026)** : la ligne 15 reste à `Trade=Demo` pour `AZ_Phantom` ; chaque
  essai ajoute une **section temporaire** `Trade=Real` à la fin du fichier, retirée ensuite. Ligne 15
  remise à `Trade=Demo`, vérifiée par `-dry-run -trade AZ_Phantom, CA-Bourse` (refus d'avance).
- Après l'essai (20/12/2026) : Zorro fermé, `Data\AZ_Phantom.trd` supprimé (le trade fantôme était
  resté ouvert) ; confirmé par le demandeur.
- Passage en 2.0.0-alpha.16 : `-version` affiche `AutomateZorro 2.0.0-alpha.16 (MSVC 19.52.37029)`.
  Piège rencontré : la compilation écrit `bin\x64\Release\AutomateZorro.exe` ; une copie de test
  ailleurs (dossier d'essais) n'est **pas** mise à jour par Visual Studio : la recopier, puis vérifier
  `-version` avant chaque essai.

## Essais B puis A (décision du demandeur, 20/12/2026, à faire le 21/12/2026, marché ouvert)

Les deux derniers points ouverts de `-stop` :
- **B** : `-stop garder` avec un trade réel : ordre d'achat limité **en attente** (`AZ_Ordre`
  inchangé), réponse **Non** à « Close open trades? », l'ordre reste chez la banque ;
- **A** : `-stop fermer` sur une **position exécutée** (`AZ_Position`, nouveau) : achat exécuté tout
  de suite, puis vente de clôture **au marché** par le pilote au Stop. **Coût réel** : frais d'achat
  et de vente, plus l'écart entre les deux prix. Ordre de grandeur des frais : celui de la grille
  tarifaire de la banque pour deux ordres d'environ 750 € (non connue de l'outil : la consulter
  avant de décider) ; l'écart entre l'achat (limite au plus 1 % au-dessus du cours) et une vente
  au marché quelques minutes plus tard dépend du mouvement du cours.

B d'abord (sans exécution, rien n'est acheté), A ensuite. Les deux sessions sont lancées par
`-trade` : cela valide aussi l'étape 3 complète (compte Real, **ordre réel**).

Faits donnés par le développeur du pilote (code de V3.50.3, non observés sur la VM sauf mention) :
- clôture au Stop : limite passée par Zorro ; **0 = ordre au marché** (que Zorro passe 0 au Stop
  quand le script a remis `OrderLimit` à 0 est une **hypothèse à observer** ; une limite non nulle
  dans `CA_CLOSE_PLACED` est un écart à noter : vente plafonnée à la position, mais peut-être non
  exécutée) (`CA_CLOSE_PLACED …
  limite=0.000000`) ; compte et règlement **de l'achat**, lus dans le registre du pilote (rien à
  redonner avant le Stop) ; quantité plafonnée à la position relue à la banque ;
- juste après un achat, la position à la banque peut être en retard : le pilote écrit alors
  `CA_CLOSE_REPORTEE`, **ne vend pas**, rend 0 à Zorro (suite côté Zorro non établie). D'où
  l'attente de la position sur le site avant le Stop ;
- `AllowOrderPlacement=1` exigé pour **toute** vente de clôture (sinon `CA_CLOSE_FAILED`) ; les
  annulations n'en dépendent pas ;
- un ordre « jour » non exécuté pendant l'attente du pilote (30 s par défaut) est annulé
  (`CA_ORDER_TIMEOUT_CANCEL`) et Zorro n'ouvre pas de trade ;
- un ordre annulé sur le site est vu « ANNULE » à la relecture suivante ; **ne jamais éditer** le
  registre `.tsv` du pilote ;
- version du pilote : **V3.50.3** (dernière) ;
- `DureeGTCSec` vaut 0 par défaut (illimitée) : le pilote n'annule jamais lui-même un GTC, qui vit
  chez la banque jusqu'au soir (validité jour) ; une durée dépassée donnerait `CA_GTC_EXPIRED` ;
- `TR_GTC` suffit : Zorro transmet `SET_ORDERTYPE` (`type=GTC` dans `CA_ORDER_PLACED`) ;
- exécution partielle possible pour l'ordre « jour » de A (`CA_ORDER_TIMEOUT_CANCEL … execute=x/y`) :
  le trade et la vente de clôture portent alors sur x titres ; sans `TR_GTC`, la clôture au marché
  est attendue 30 s (`CA_CLOSE_FILLED`) au lieu d'être laissée en carnet (`CA_CLOSE_GTC_PENDING`).

### Préalables communs, dans cet ordre

1. `-version` avec l'exe même de l'essai : `2.0.0-alpha.16`.
2. Pilote CA-Bourse **V3.50.3** installé ; `banc_zorro` vert.
3. **En séance** (9 h 05 – 17 h 25, heure de Paris), **bourse ouverte ce jour-là**.
4. Zorro fermé : ni `Data\AZ_Ordre.trd` ni `Data\AZ_Position.trd`.
5. Sur le site : aucun ordre en cours, aucune position SOI sur CTO_CA ; liquidités suffisantes
   sur CTO_CA pour A (au plus 1000 € plus les frais).
6. `CA-Zorro.ini` : `AllowOrderPlacement=1` **pour ces essais seulement**, Stop compris (ligne
   recopiée). `DureeGTCSec` absent ou à 0 ; aucun `brokerCommand(CA_Bourse_DureeGTC)` dans les
   scripts.
7. `AutomateZorro.ini` : la ligne 15 reste `Trade=Demo` ; section **temporaire** ajoutée **à la fin**
   du fichier, une par essai (décision B du 20/12/2026), retirée ensuite.

**Règle d'arrêt** : au premier écart (message, dialogue ou trace inattendu), on n'improvise pas et on
ne relance rien : le demandeur décide ; annuler l'ordre ou vendre la position sur le site si besoin,
puis fin d'essai complète.

**Aucun clic dans Zorro pendant tout l'essai** : seules les commandes de l'outil listées ici. En cas
de doute, ne rien faire et prévenir. Un Stop à la souris n'essaie pas l'outil ; en A, il vendrait au
marché (Oui) ou laisserait une position ouverte (Non). Le 21/12/2026, un premier essai B a été
interrompu ainsi (Stop cliqué à 11:00 au lieu de `-stop garder`) : ordre annulé sur le site, B à
refaire.

### Essai B : `-stop garder` avec un ordre réel en attente

1. `AZ_Ordre` : supprimer le témoin `Data\AZ_Ordre.envoye` ; passer `ESSAI_AUTORISE` à 1
   **localement**, compiler la DLL dans `Strategy` (ne jamais commiter).
2. Section temporaire :

   ```ini
   [Trade]
   Trade=Real
   Script=AZ_Ordre
   Broker=CA-Bourse
   ```

   Contrôle sans effet : `AutomateZorro.exe -dry-run -trade AZ_Ordre, CA-Bourse` → code 0.
3. Zorro ouvert, puis `AutomateZorro.exe -trade AZ_Ordre, CA-Bourse, 60`. Attendu : session
   démarrée (liste Account « Real »), puis dans les messages de Zorro « compte des ordres CTO_CA,
   reglement CPT : acceptes par le pilote », « ACHAT LIMITE 10 x FR0013227113 a … » et la ligne
   « etat Zorro du trade … ». Relever `-status` (titre de la fenêtre).
4. **Sur le site** : l'ordre est **en attente** sur CTO_CA. **Exécuté** : arrêt, ne pas lancer
   `-stop garder` ; le demandeur décide.
5. `AutomateZorro.exe -stop garder, 120`. Attendu : « Close open trades? » répondu **Non**, puis
   « Stop trading? » répondu Oui ; succès indiquant que les trades sont gardés. Code 0.
6. **Sur le site** : l'ordre est **toujours en attente** (attendu). Puis l'**annuler sur le site
   sans délai** (il reste sinon chez la banque jusqu'au soir) et vérifier « Annulé ».
7. Relever dans `Plugin64\CA-Zorro-Ordres.log` : `CA_ORDER_PLACED … compte=CTO_CA type=GTC` (`type=GTC`
   est le type côté Zorro ; la banque reçoit une validité jour : pas une fausse alerte) et
   l'absence de `CA_ORDER_CANCEL` et de `CA_GTC_EXPIRED` pendant le Stop. Ne rien commiter de ce journal.
8. Fermer Zorro, supprimer `Data\AZ_Ordre.trd` ; supprimer la DLL d'`AZ_Ordre`, `ESSAI_AUTORISE` à
   0 ; retirer la section temporaire.

### Essai A : `-stop fermer` sur une position exécutée

1. `AZ_Position` : vérifier que le témoin `Data\AZ_Position.envoye` n'existe pas ; passer
   `ESSAI_AUTORISE` à 1 **localement**, compiler la DLL dans `Strategy` (ne jamais commiter).
2. Section temporaire, comme en B avec `Script=AZ_Position` ; contrôle
   `AutomateZorro.exe -dry-run -trade AZ_Position, CA-Bourse` → code 0, et
   `AutomateZorro.exe -dry-run -stop fermer, 120` → code 0.
3. Zorro ouvert, puis `AutomateZorro.exe -trade AZ_Position, CA-Bourse, 60`. Attendu dans les
   messages de Zorro : « ACHAT LIMITE n x FR0013227113 a … », puis, sous 30 s environ,
   « trade ouvert selon Zorro (… lot(s) a …) : VERIFIER l'execution SUR LE SITE » (noter le nombre
   de lots : exécution partielle possible). Si « ordre non execute dans l'attente du pilote … » :
   fin d'essai ; le demandeur décide d'un nouvel essai.
   **Dans tous les cas**, y compris « ordre non execute … » : vérifier sur le site le portefeuille
   CTO_CA. Une exécution juste avant l'annulation peut laisser une **position SOI que Zorro ne
   connaît pas** (aucun trade ouvert, ou moins de lots que de titres) : `-stop fermer` ne la
   vendrait pas. Toute position SOI non connue de Zorro se vend **à la main**, sur décision du
   demandeur.
4. **Sur le site** : attendre que les **SOI achetées apparaissent dans le portefeuille CTO_CA** (quelques
   minutes), avant tout Stop.
5. `AutomateZorro.exe -stop fermer, 120`. Attendu : « Close open trades? » répondu Oui,
   « Stop trading? » répondu Oui ; « fermeture des trades demandée à Zorro … : vérifier chez le
   broker ». Code 0. **Tout autre dialogue** : capture, aucune réponse, le demandeur décide.
6. **Sur le site** : la vente est **exécutée**, plus aucune position SOI.
   **Conduite à tenir** si `CA_CLOSE_REPORTEE` (ou `FAILED`, `UNKNOWN`) apparaît, ou si le site
   montre encore une position SOI après `-stop fermer` : **ne rien relancer** ; vendre à la main
   sur décision du demandeur ; puis, Zorro fermé, supprimer `Data\AZ_Position.trd` pour que Zorro
   ne recharge pas un trade déjà soldé.
7. Relever dans `Plugin64\CA-Zorro-Ordres.log` : `CA_ORDER_PLACED … compte=CTO_CA type=jour …` (sans
   `CA_ORDER_TIMEOUT_CANCEL`), `CA_CLOSE_PLACED … limite=0.000000 … compte=CTO_CA` (à observer :
   une limite non nulle est un écart à noter), puis
   `CA_CLOSE_FILLED … reste_ouvert=0`. Exécution partielle de l'achat : `CA_ORDER_TIMEOUT_CANCEL …
   execute=x/y`, puis une vente de x titres (attendu, pas un écart). Toute autre ligne `CA_CLOSE_…` (`REPORTEE`, `FAILED`,
   `UNKNOWN`, `PLAFONNE`, `SANS_PLAFOND`) : la noter, ainsi que ce qu'a affiché Zorro. Vérifier
   qu'aucun numéro de compte n'apparaît ; si oui, le signaler **sans le recopier**.
8. Fermer Zorro, supprimer `Data\AZ_Position.trd` ; supprimer la DLL d'`AZ_Position`,
   `ESSAI_AUTORISE` à 0 ; retirer la section temporaire.

### Fin des essais, dans tous les cas

- `AllowOrderPlacement=0` dans `CA-Zorro.ini`, ligne recopiée ;
- aucune DLL d'`AZ_Ordre` ni d'`AZ_Position` dans `Strategy` ; section `AZ_Phantom` en
  `Trade=Demo`, aucune section temporaire. **Contrôle obligatoire, sortie complète transmise** (une
  simple confirmation ne suffit pas) : `-dry-run -trade AZ_Phantom, CA-Bourse` doit montrer la
  section `AZ_Phantom` en `Trade=Demo` et le refus d'avance de `DemoNonFiable` (« Trade=Real
  nécessaire ») ; « aucune section ne correspond » signifie que la section manque ;
- sur le site : aucun ordre en cours, aucune position SOI ;
- garder les témoins `Data\AZ_Ordre.envoye` et `Data\AZ_Position.envoye`.

### Résultat des essais B et A (21/12/2026, AutomateZorro 2.0.0-alpha.16, pilote CA-Bourse V3.50.3, Account Real)

Préalables confirmés par le demandeur (`-version` 2.0.0-alpha.16, `banc_zorro` vert, `DureeGTCSec`
à 0, `AllowOrderPlacement=1`, site sans ordre ni position SOI).

**Essai B, premier passage (11:00)** : interrompu par un Stop **cliqué** au lieu de `-stop garder`
(trade Zorro `L00033`, achat limité de 10 SOI à 94.20, annulé ensuite sur le site) : l'outil n'a pas été essayé. D'où
la règle « aucun clic dans Zorro pendant l'essai ». Autre écart, la veille : une copie de test de
  l'exe non mise à jour (voir plus haut, passage en alpha.16).

**Essai B, second passage : conforme.**
- `-trade AZ_Ordre, CA-Bourse, 60` : droit `Trade=Real` (section temporaire, ligne 20), liste
  Account « Real », session démarrée, code 0.
- Messages de Zorro : « ACHAT LIMITE 10 x FR0013227113 a 94.28 (cours 117.85, montant 942.80 EUR),
  GTC, compte CTO_CA, CPT », `{FR0013227113::L00034} Long 0@94.28 go at 11:15:01`,
  `TradeIsPending=0 TradeIsOpen=1`.
- `-stop garder` : « Dialogue « Close open trades? » : réponse Non (IDNO), trades conservés par
  Zorro. », « Dialogue « Stop trading? » : réponse Oui (IDYES). », succès « … trades conservés … un
  ordre en attente reste chez le broker selon sa validité ». Code 0. `[Stop] at 11:16`,
  `Logout.. ok`.
- Site : l'ordre est **resté en attente** après le Stop ; annulé ensuite sur le site par le demandeur.
- Journal du pilote : `CA_ORDER_PLACED id=100034 … quantite=10 limite=94.280000 reglement=CPT
  compte=CTO_CA type=GTC frais_estimes=1.13 …` seulement ; ni `CA_ORDER_CANCEL` ni `CA_GTC_EXPIRED`
  au Stop. `type=GTC` reflète la demande du script (`TR_GTC`, transmis par Zorro) ; la validité
  transmise à la banque reste « jour » (développeur du pilote) : pas de contradiction avec Trade.md.

**Essai A : conforme.**
- **Écart de procédure** : le droit a été posé en réécrivant la ligne 15 (section `AZ_Phantom`
  `Trade=Demo` remplacée par `AZ_Position` `Trade=Real`, devenue la dernière section) au lieu
  d'ajouter une section temporaire en fin de fichier (décision du 20/12/2026). Sans effet sur
  l'essai ; ligne 15 à rétablir.
- `-trade AZ_Position, CA-Bourse, 60` : droit `Trade=Real` (ligne 15), liste Account « Real »,
  session démarrée.
- Messages de Zorro : « ACHAT LIMITE 6 x FR0013227113 a 118.38 (cours 117.20, montant max 710.28
  EUR), jour, compte CTO_CA », `{FR0013227113::L00035} Long 6@117.25 o at 11:36:00`, « trade
  ouvert selon Zorro (TradeIsOpen=1 TradeIsPending=0, 6 lot(s) a 117.25) ».
- Site : les 6 SOI visibles dans le portefeuille CTO_CA **avant** le Stop.
- `-stop fermer, 120` : droit « Real exigé quel que soit le compte » (ligne 15), « Dialogue « Close
  open trades? » : réponse Oui (IDYES), fermeture demandée à Zorro. », « Dialogue « Stop trading? »
  : réponse Oui (IDYES). », succès « … fermeture des trades demandée à Zorro … : vérifier chez le
  broker ». **Code de sortie 0** (`$LASTEXITCODE`).
- Messages de Zorro : `[Stop] at 11:38`, `{FR0013227113::L00035} Sell 6@117.35: +0.60`,
  `Logout.. ok`.
- Journal du pilote (aucun numéro de compte) :
  - `CA_ORDER_PLACED id=100035 … sens=A quantite=6 limite=118.350000 reglement=CPT compte=CTO_CA
    type=jour … frais_estimes=0.99` : limite calée par le pilote au pas inférieur (118.38 demandée,
    affichée par `AZ_Position` avant arrondi ; 118.35 transmise : sans danger pour un achat), sans
    `CA_ORDER_TIMEOUT_CANCEL` ;
  - `CA_CLOSE_PLACED trade=100035 ordre=100036 quantite=6 limite=0.000000 reglement=CPT
    compte=CTO_CA frais_estimes=0.99` : « limite 0 = marché » **observé une fois** (vente exécutée
    6/6 au cours, 117.35) ;
  - `CA_CLOSE_FILLED trade=100035 ordre=100036 impute=6 execute=6/6 prix=117.350000
    reste_ouvert=0` ; aucun `CA_CLOSE_REPORTEE`.
- Site : ordre d'achat et ordre de vente visibles, plus aucun ordre en carnet ; **aucune SOI au
  portefeuille CTO_CA** (confirmé par le demandeur). Type de l'ordre de vente et net réel affichés
  par le site : non relevés.
- Coût : +0,60 € brut ; frais estimés par le pilote 0,99 € par ordre (1,13 € pour l'ordre de B,
  montant plus élevé) ; net estimé ≈ −1,38 € (net réel non relevé).

**Fin des essais, confirmée par le demandeur point par point (21/12/2026)** :
- [x] B : DLL d'`AZ_Ordre` supprimée, `ESSAI_AUTORISE` à 0, `Data\AZ_Ordre.trd` supprimé Zorro
  fermé, section temporaire retirée ;
- [x] A : DLL d'`AZ_Position` supprimée, `ESSAI_AUTORISE` à 0, `Data\AZ_Position.trd` supprimé
  Zorro fermé, section `AZ_Position` (`Trade=Real`) retirée ;
- [x] ligne 15 rétablie en `Trade=Demo`, `Script=AZ_Phantom`, `Broker=CA-Bourse` ; contrôle
  `-dry-run -trade AZ_Phantom, CA-Bourse` refusé d'avance (confirmé, sortie non transmise) ;
  **Note du 21/12/2026, après la fusion de la PR 31** : section `AZ_Phantom`/`Demo` constatée
  **absente** (contrôle `-dry-run -trade AZ_Phantom, CA-Bourse` avec la beta.1 : « aucune section
  [Trade] ne correspond à script=AZ_Phantom, broker=CA-Bourse : ordres refusés ») ; la case
  ci-dessus était donc fausse. Sans risque : aucune section `Trade=Real` ne restait. Section
  rétablie le même jour, **ligne 15** ; contrôle (sortie transmise) : « section [Trade] ligne 15 :
  Trade=Demo ; Trade=Demo ne suffit jamais pour le broker CA-Bourse de DemoNonFiable (ligne 4) :
  Trade=Real nécessaire (refus d'avance, compte de Zorro non lu) ». Depuis, la sortie du contrôle
  est exigée (voir « Fin des essais, dans tous les cas »).
- [x] `AllowOrderPlacement=0` recopié dans `CA-Zorro.ini` ;
- [x] site : aucun ordre en cours, aucune position SOI ;
- [x] témoins `Data\AZ_Ordre.envoye` et `Data\AZ_Position.envoye` gardés.

**Conclusion** : `-stop garder` (Non) et `-stop fermer` (Oui) sont validés par l'outil avec des
trades réels : ordre en attente conservé (B), ordre en attente annulé (2c), position exécutée
vendue au marché (A). La validation de `-trade`/`-stop` sur la VM est terminée.

### Contrôle de la 2.0.0-beta.1 (21/12/2026, aucun changement de code)

- `-version` : « AutomateZorro 2.0.0-beta.1 (MSVC 19.52.37029) », exe recompilé et recopié dans le
  dossier d'essais.
- `-dry-run -trade AZ_Phantom, CA-Bourse` : refus d'avance de `DemoNonFiable` (ligne 15,
  `Trade=Demo`), identique à l'alpha.16. Aucun ordre.
- **Exe de la release** `v2.0.0-beta.1` (publiée par le workflow Release sur le tag posé sur
  `87ca835`, fusion de la PR 33), téléchargé et contrôlé sur la VM :
  - empreinte `Get-FileHash` : `64d58804…176a9`, identique à la ligne `AutomateZorro.exe` de
    `SHA256SUMS.txt` de la release ;
  - `-version` : « AutomateZorro 2.0.0-beta.1 (MSVC 19.52.37032) » (outils de GitHub Actions,
    Visual Studio 2026 ; l'exe compilé sur la VM affiche 19.52.37029) ;
  - `-dry-run -trade AZ_Phantom, CA-Bourse` : même refus d'avance de `DemoNonFiable` (ligne 15,
    `Trade=Demo`). Aucun ordre.
- `banc_zorro` n'est pas un outil d'AutomateZorro mais le banc d'essai du pilote CA-Bourse : sans
  objet ici (pilote inchangé, V3.50.3).


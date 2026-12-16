# Zorro-Automate — état de reprise technique

**Date de l'état : 16 décembre 2026**  
**Projet :** automatisation de l'interface graphique de Zorro64 depuis une ligne de commande, au moyen de PowerShell et d'API Windows.  
**Environnement cible connu :** VM Windows 10, session utilisateur interactive, Zorro64 64 bits.  
**État global :** phase d'inspection de l'interface terminée partiellement ; moteur d'automatisation et actions métier non encore implémentés.

---

## 1. Objectif fonctionnel

Construire un automate générique nommé **Zorro-Automate**, capable de piloter Zorro64 comme le ferait un utilisateur à travers son interface graphique.

Le besoin exprimé par le demandeur :

- chaque action réalisable dans l'interface Zorro64 doit pouvoir être demandée par une option de ligne de commande ;
- la forme d'une action est `-nom_option param_1, param_2, ..., param_n` ;
- une ligne de commande peut contenir autant d'actions que nécessaire ;
- les actions sont exécutées dans l'ordre exact où elles apparaissent ;
- l'exécution est séquentielle : l'action suivante ne commence qu'après vérification de la fin de l'action courante ;
- le comportement en cas d'erreur doit être configurable ;
- le séparateur des paramètres est la virgule.

L'automate doit être générique : il ne doit dépendre ni de CA-Zorro ni d'une stratégie particulière.

## 2. Décisions déjà validées par le demandeur

| Sujet | Décision validée |
|---|---|
| Politique d'erreur | Configurable |
| Séparateur des paramètres | Virgule |
| Ordonnancement | Séquentiel, dans l'ordre de la ligne de commande |
| Périmètre | Tout ce qu'un utilisateur peut faire dans l'interface graphique Zorro64 |
| Technologie principale | PowerShell sous Windows 10 |

Les modes `stop`, `continue` et `ask` ont été proposés pour la politique d'erreur. Ils constituent une proposition de conception cohérente, mais le détail de leur sémantique reste à finaliser avec le demandeur.

## 3. Environnement et contexte d'exécution

- Exécutable Zorro connu dans le contexte du projet : `%USERPROFILE%\Zorro\Zorro64\Zorro64.exe` (chemin exact à confirmer sur la VM au moment du lancement).
- Processus attendu : `Zorro64.exe` / nom de processus `Zorro64`.
- Cible d'exécution : VM Windows 10, dans la même session interactive que la fenêtre Zorro64.
- Shell testé : **Windows PowerShell 5.1** (`powershell.exe`).
- Le projet PowerShell a été travaillé depuis un lecteur M: partagé ; chemin observé : `M:\Sources\PowerShell\Automate-Zorro\Zorro-Automate-V1`.
- La fenêtre observée est une fenêtre Win32 de classe `#32770`.

L'automate ne doit pas être conçu comme un service Windows en arrière-plan : la manipulation clavier/souris et certains contrôles graphiques nécessitent une session graphique interactive et déverrouillée. Il faut exécuter l'automate avec un niveau de privilèges compatible avec Zorro64.

## 4. Historique des livrables et essais

### 4.1 Zorro-Automate V1 — inspecteur UI Automation

Archive : `Zorro-Automate-V1.zip`.

Contenu :
- `README.txt`
- `Diagnostics/Inspect-Zorro.ps1`

Le script est un outil de diagnostic en lecture seule. Il ne clique pas, ne saisit aucune donnée et ne modifie aucun paramètre Zorro.

Trois corrections successives ont été apportées pendant les essais :

1. calcul du répertoire de sortie après le bloc `param`, avec repli sur `$PSCommandPath`, pour éviter que `$PSScriptRoot` soit vide lors de l'évaluation de la valeur par défaut ;
2. détection de la fenêtre par énumération Win32 `EnumWindows`, sans dépendre de `Get-Process.MainWindowHandle` ;
3. conversion explicite des collections génériques via `.ToArray()` pour éviter l'exception `System.ArgumentException` du binder dynamique de Windows PowerShell 5.1 lors de la construction du rapport.

### 4.2 Inspection UIA réellement exécutée

Archive fournie par le demandeur : `Zorro64-UIA-20261215-203617.zip`.

Elle contient un CSV, un JSON et un rapport TXT produits le **15 décembre 2026 à 20:36:17**.

Résultats confirmés par le rapport :

- processus : `Zorro64` ;
- PID observé : `12712` ;
- titre de fenêtre : `Zorro64 3.11 - CA_Screener_SRD_Rejeu` ;
- HWND observé : `1183232` ;
- classe de fenêtre : `#32770` ;
- framework : `Win32` ;
- 38 éléments recensés, fenêtre racine incluse ;
- inventaire non tronqué ;
- aucun avertissement dans le rapport.

**Important :** le PID et le HWND sont des valeurs d'une exécution particulière. Ils doivent être redétectés à chaque lancement et ne doivent jamais être codés en dur.

L'arbre UI Automation montre que la fenêtre principale et ses enfants sont visibles par UIA, mais les contrôles enfants ne présentent pas de patterns UIA renseignés dans le rapport. La fenêtre racine expose `TransformPattern` et `WindowPattern`. Cela justifie l'exploration d'une voie Win32 native pour les interactions usuelles, tout en conservant UIA comme outil complémentaire d'inspection.

### 4.3 Zorro-Automate V1.1 — inspecteur Win32 natif

Archive : `Zorro-Automate-V1.1.zip`.

Contenu constaté dans l'archive :
- `README.txt` ;
- `Diagnostics/Inspect-Zorro.ps1` (inspecteur UIA précédent conservé) ;
- `Diagnostics/Inspect-Zorro-Native.ps1` (nouvel inspecteur natif).

L'inspecteur natif est conçu en lecture seule et utilise notamment :
- `EnumWindows` et `GetWindowThreadProcessId` pour identifier la fenêtre ;
- `EnumChildWindows` pour énumérer les contrôles descendants ;
- `GetDlgCtrlID`, `GetClassName`, `GetWindowText`, `GetWindowRect`, `IsWindowVisible`, `IsWindowEnabled` ;
- messages `CB_*` pour compter et lire les éléments des ComboBox ;
- messages `TBM_*` pour lire les plages et positions des TrackBars.

Le script prévoit des sorties JSON, CSV et TXT dans `Logs`. Il masque les textes des contrôles d'identifiants 1000 et 1001 et n'exporte pas le contenu du ListBox par défaut.

**Statut :** le code est présent dans l'archive, mais aucun rapport de son exécution n'a encore été reçu ni validé. Ne pas présenter V1.1 Native comme testé sur la VM.

SHA-256 de l'archive V1.1 actuellement disponible :

`362bd60ee8f7ec7ea66041729d521542df27bd02fd43288e9581d11bd19ee477`

## 5. Cartographie UIA des principaux contrôles

Les identifiants ci-dessous proviennent du rapport UIA fourni, et non d'une supposition visuelle.

| Élément | Classe Win32 observée | Control ID / AutomationId | Remarques |
|---|---|---:|---|
| Broker | `ComboBox` | 1017 | Le rapport UIA affiche CA-Bourse comme nom du contrôle |
| Account | `ComboBox` | 1003 | Le rapport UIA affiche Real |
| Login | `Edit` | 1000 | **Donnée sensible : ne jamais journaliser le texte** |
| Code secret | `Edit` | 1001 | **Donnée sensible : ne jamais lire/exporter le texte** |
| Status | `Edit` | 1002 | À traiter séparément des champs d'identification |
| Script | `ComboBox` | 1031 | La capture UIA indique CA_Screener_SRD_Rejeu |
| Asset | `ComboBox` | 1027 | Nom UIA de l'élément dans ce rapport : `AC` ; à vérifier via l'inspecteur natif |
| Action | `ComboBox` | 1023 | Nom UIA vide dans ce rapport |
| Period — TrackBar | `msctls_trackbar32` | 1053 | Curseur de période |
| Period — Edit associé | `Edit` | 1054 | Valeur visible dans le rapport UIA : 1440 |
| Slider1 — libellé | `Static` | 1061 |  |
| Slider1 — TrackBar | `msctls_trackbar32` | 1041 |  |
| Slider1 — Edit associé | `Edit` | 1044 |  |
| Slider2 — libellé | `Static` | 1063 |  |
| Slider2 — TrackBar | `msctls_trackbar32` | 1043 |  |
| Slider2 — Edit associé | `Edit` | 1048 |  |
| Slider3 — libellé | `Static` | 1064 |  |
| Slider3 — TrackBar | `msctls_trackbar32` | 1050 |  |
| Slider3 — Edit associé | `Edit` | 1051 |  |
| Help | `Button` | 1018 |  |
| Edit | `Button` | 1065 | Ouvre l'éditeur de stratégie |
| Test | `Button` | 1016 |  |
| Train | `Button` | 1019 |  |
| Trade | `Button` | 1062 | Opération potentiellement réelle selon le compte |
| Result | `Button` | 1015 | Son état activé doit être vérifié dynamiquement |
| Contrôle supplémentaire | `Edit` | 1025 | Fonction exacte à identifier |
| Journal / liste | `ListBox` | 1028 | Contenu non exporté par l'inspecteur natif par défaut |
| Contrôles supplémentaires | `Static` | 1007, 1026 | Fonction exacte à identifier |

La capture d'écran initiale montre un autre état de l'interface : titre `Zorro64 3.11 - CA_Swing_SRD_Evaluation`, broker CA-Bourse, compte Real, stratégie `CA_Swing_SRD_Evaluation`, actif `AUD/USD`, Period 60 et Slider1–3 à 0. Le rapport UIA ultérieur correspond à `CA_Screener_SRD_Rejeu`. **Ce sont deux observations prises à des moments/états différents ; ne pas fusionner leurs valeurs comme si elles provenaient de la même inspection.**

## 6. Réserve de sécurité à corriger en priorité

La lecture effective du JSON/CSV de l'inspection UIA révèle que le contenu du contrôle `Edit` d'identifiant **1000** (champ Login) a été exporté dans le rapport, alors que le README de V1 indique que les champs d'identification ne sont pas exportés.

Conséquences :

1. Ne pas transmettre le ZIP d'inspection UIA brut à un tiers sans nettoyage/redaction préalable.
2. Corriger `Inspect-Zorro.ps1` pour masquer le contenu des contrôles 1000 et 1001 **avant** la création des objets exportés (JSON, CSV et TXT).
3. Prévoir une stratégie de masquage par défaut des champs de saisie potentiellement sensibles, avec liste blanche explicite pour les champs non sensibles si nécessaire.
4. Vérifier également que les journaux de l'automate ne capturent jamais les valeurs Login/code secret, les chaînes de saisie ou les contenus sensibles des dialogues.

L'inspecteur natif V1.1 contient déjà une redaction par Control ID 1000 et 1001, mais il faut confirmer que le masquage fonctionne dans les trois formats de sortie et qu'aucune donnée sensible ne transite dans les erreurs ou les traces.

## 7. Architecture cible recommandée

Séparer strictement le moteur générique des adaptateurs Zorro et des actions concrètes.

```text
Zorro-Automate/
  Zorro-Automate.cmd              # Lanceur à concevoir
  Zorro-Automate.ps1              # Entrée / orchestration
  Engine/
    Parser.ps1                    # Analyse syntaxique
    Registry.ps1                  # Déclaration des commandes
    Executor.ps1                  # Exécution séquentielle
    StateManager.ps1              # État observé de Zorro
    ErrorManager.ps1              # Politique stop/continue/ask
    Logger.ps1                    # Journalisation avec redaction
  Win32/
    NativeMethods.ps1             # P/Invoke et constantes Win32
    WindowDiscovery.ps1           # Détection fenêtres/processus
    Controls.ps1                  # ComboBox, Edit, Button, TrackBar, ListBox
    KeyboardMouse.ps1             # Fallback clavier/souris
  Actions/
    Process.ps1                   # open/close/restart
    Window.ps1                    # activation, minimisation, etc.
    Strategy.ps1                  # sélection stratégie, paramètres
    Execution.ps1                 # Test/Train/Trade/Stop
    Menus.ps1                     # menus et commandes
    Dialogs.ps1                   # dialogues et confirmations
    Diagnostics.ps1               # inspect, screenshot, status
  Scenarios/
  Logs/
  Screenshots/
  Tests/
```

Chaque action devrait définir au minimum :
- nom et aide ;
- nombre/type de paramètres ;
- préconditions ;
- procédure d'exécution ;
- condition de validation ;
- timeout ;
- résultat structuré ;
- informations de diagnostic en cas d'échec.

L'architecture proposée est une cible, pas une structure déjà livrée.

## 8. Stratégie d'interaction technique

Privilégier la méthode la plus robuste disponible, avec plusieurs niveaux :

1. **Win32 natif** pour les contrôles standards identifiés (`ComboBox`, `Edit`, `Button`, `TrackBar`, `ListBox`).
2. **UI Automation** lorsqu'un contrôle expose réellement des patterns utiles ou pour inspecter les fenêtres secondaires.
3. **Clavier/souris simulés** en fallback pour les éléments custom, menus, dialogues ou éditeurs non accessibles autrement.

Pistes Win32 à valider par expérimentation :
- ComboBox : `CB_GETCOUNT`, `CB_GETCURSEL`, `CB_GETLBTEXTLEN`, `CB_GETLBTEXT`, puis sélection via `CB_SETCURSEL` ; vérifier si Zorro exige aussi la notification parent `WM_COMMAND/CBN_SELCHANGE`.
- Edit : lire/écrire via messages adaptés (`WM_GETTEXT`, `WM_SETTEXT`) ; vérifier les notifications et la prise en compte effective par Zorro.
- Button : `BM_CLICK`, puis validation de l'effet réel et de l'état de l'application.
- TrackBar : `TBM_GETRANGEMIN`, `TBM_GETRANGEMAX`, `TBM_GETPOS`, `TBM_SETPOS` ; vérifier si un `WM_HSCROLL`/`WM_VSCROLL` est requis pour reproduire une manipulation utilisateur.
- ListBox : messages `LB_*`, avec attention aux données potentiellement sensibles dans les journaux.

Points techniques impératifs :
- ne jamais coder en dur les HWND ou PID ; les redétecter à chaque session ;
- vérifier les Control IDs à chaque version de Zorro et sur les fenêtres secondaires ;
- utiliser des appels avec timeout (`SendMessageTimeout` ou équivalent) quand un message synchrone peut bloquer ;
- gérer les limites UIPI/privilèges et la session interactive ;
- valider la réaction de l'application : une modification visuelle du contrôle ne prouve pas toujours que Zorro a reçu la notification métier correspondante ;
- ne pas utiliser de coordonnées écran comme méthode normale ; les garder en dernier recours.

## 9. Spécification du parseur — points à stabiliser

La grammaire souhaitée est une séquence de commandes :

```text
-open -wait-ready 30 -select "CA_Screener_SRD_Rejeu" -test -wait 5 -screenshot "result.png"
```

Le découpage des paramètres utilise les virgules au niveau supérieur, en ignorant les virgules incluses dans une chaîne entre guillemets. Les chaînes avec espaces ou virgules doivent être protégées par des guillemets.

Avant implémentation, fixer les règles suivantes :
- une nouvelle commande commence par un token `-nom_option` hors guillemets ;
- règles d'échappement des guillemets et antislashs ;
- traitement des nombres négatifs qui commencent eux aussi par `-` ;
- paramètres positionnels et paramètres facultatifs ;
- nombre fixe ou variable de paramètres ;
- répétition autorisée d'une même commande ;
- insensibilité éventuelle à la casse ;
- options de configuration du moteur (`on-error`, timeout, verbose, dry-run) et leur portée.

**Risque spécifique PowerShell :** PowerShell traite normalement les tokens `-xxx` comme des paramètres de script. Comme l'automate veut utiliser ces mêmes tokens comme son propre langage et préserver leur ordre, le mode de transmission brut des arguments doit être conçu et testé. Ne pas supposer qu'un simple `param()` PowerShell préservera automatiquement la ligne de commande personnalisée. Étudier un lanceur `.cmd` qui transmet la séquence brute comme une chaîne, ou un petit lanceur natif si la conservation fidèle des guillemets/arguments l'exige.

Autres exigences du parseur/exécuteur :
- analyser et valider toute la séquence avant la première action ;
- signaler une option inconnue et la position exacte ;
- conserver l'ordre et les doublons ;
- produire un mode `-dry-run` qui affiche la séquence sans agir ;
- exécuter une action à la fois et vérifier son résultat avant la suivante.

## 10. Catalogue fonctionnel envisagé

Les noms ci-dessous sont des propositions de commandes et ne sont pas encore implémentés.

| Domaine | Options envisagées |
|---|---|
| Processus | `-open`, `-close`, `-restart`, `-wait-ready`, `-wait-process` |
| Fenêtre | `-activate`, `-minimize`, `-maximize`, `-restore`, `-inspect`, `-screenshot` |
| Stratégie | `-select`, `-reload`, `-edit`, `-save`, `-compile` |
| Paramètres | `-asset`, `-action`, `-period`, `-slider <index>, <value>`, `-set-parameter` |
| Exécution | `-test`, `-train`, `-trade`, `-stop`, `-pause`, `-resume`, `-wait-result` |
| Interface générique | `-menu`, `-menu-item`, `-click`, `-double-click`, `-keypress`, `-type`, `-dialog`, `-confirm`, `-cancel` |
| Diagnostic | `-status`, `-log`, `-assert`, `-report`, `-help`, `-version`, `-dry-run` |

Ces options doivent être considérées comme un catalogue de travail ; leur sémantique et leurs paramètres doivent être documentés avant de les déclarer stables.

## 11. Protection des opérations de trading

La capture initiale montre `Account = Real` et le bouton `Trade` visible. L'automate doit pouvoir piloter toutes les fonctionnalités, mais il doit empêcher un déclenchement accidentel d'une opération réelle.

Recommandations :
- `-trade` doit être protégé par une autorisation explicite, distincte du simple fait que le bouton existe ;
- ne jamais lancer `Trade` pendant les tests initiaux ;
- utiliser un compte de démonstration ou un environnement sans risque pour valider les actions ;
- vérifier le compte et le broker sélectionnés avant toute action sensible ;
- ne jamais considérer `IsEnabled` ou l'apparence visuelle d'un bouton comme seule preuve que l'opération est sûre.

## 12. Prochaines étapes recommandées

### Priorité 0 — confidentialité

- Corriger l'inspecteur UIA V1 afin que le Login (ID 1000) et le code secret (ID 1001) soient masqués avant toute exportation.
- Vérifier les exports CSV, JSON, TXT et les messages d'erreur.
- Ne pas redistribuer le ZIP de rapport UIA brut sans redaction.

### Priorité 1 — valider V1.1 Native

- Exécuter `Diagnostics/Inspect-Zorro-Native.ps1` sur la VM dans Windows PowerShell 5.1 64 bits, avec Zorro64 ouvert dans la même session.
- Récupérer les trois sorties JSON/CSV/TXT.
- Vérifier l'inventaire, les identifiants, les états, les valeurs des ComboBox et les plages/positions des TrackBars.
- Confirmer que les champs sensibles sont masqués dans tous les fichiers.
- Corriger le script si nécessaire avant de l'utiliser comme base de l'automate.

### Priorité 2 — fiabiliser la découverte de fenêtres et de contrôles

- gérer plusieurs instances de Zorro64 ;
- identifier les fenêtres secondaires (éditeur, résultats, boîtes de dialogue) ;
- reconstruire l'inventaire à chaque démarrage ;
- créer un mapping par version et vérifier les contrôles inconnus.

### Priorité 3 — prototype d'actions en lecture/écriture sans risque

Commencer par les actions réversibles sur un compte démo :
- lire état courant ;
- sélectionner une stratégie ;
- sélectionner un actif ;
- sélectionner une action ;
- régler Period et Slider1–3 ;
- relire et valider toutes les valeurs après modification.

Tester les notifications Windows nécessaires pour que Zorro prenne effectivement en compte les modifications.

### Priorité 4 — moteur générique

- implémenter parser, registre et exécuteur ;
- préserver strictement ordre et répétitions ;
- implémenter politique d'erreur configurable ;
- timeouts, vérification post-action, journaux et captures d'échec ;
- scénarios de commandes enregistrés dans des fichiers.

### Priorité 5 — opérations d'exécution et interface complète

- boutons Test/Train/Trade/Stop ;
- arrêt et attente de fin ;
- menus, éditeur, résultats, fenêtres secondaires, dialogues ;
- clavier/souris en fallback ;
- protection dédiée pour les opérations réelles.

## 13. Ce qui n'est PAS encore fait / validé

À la date de cet état :

- aucun parseur des options personnalisées n'est livré ;
- aucun exécuteur séquentiel générique n'est livré ;
- aucun registre opérationnel des commandes n'est livré ;
- aucune commande `-open`, `-select`, `-test`, `-trade`, `-stop`, etc. n'est implémentée ;
- aucune manipulation Win32 (clic, sélection, saisie, déplacement de curseur) n'a été validée sur Zorro64 ;
- l'inspecteur natif V1.1 n'a pas encore fourni de rapport d'exécution vérifié ;
- l'ouverture/fermeture de Zorro, l'éditeur, les résultats et les dialogues secondaires restent à inspecter ;
- la compatibilité des Control IDs avec d'autres versions de Zorro n'est pas établie.

La livraison actuelle est donc un **socle de diagnostic**, pas encore un automate utilisable en production.

## 14. Consigne de reprise au développeur

Reprendre à partir de l'archive `Zorro-Automate-V1.1.zip`, lire les deux inspecteurs et leur README, puis examiner le rapport `Zorro64-UIA-20261215-203617.zip` (après redaction des données de connexion). Ne pas réécrire les éléments de diagnostic déjà corrigés sans raison démontrée.

La première tâche concrète est double : **corriger la fuite de l'identifiant de connexion dans l'ancien rapport UIA, puis faire exécuter et valider l'inspecteur Win32 natif V1.1**. Seulement après cela, commencer les actions réelles, d'abord sur des contrôles réversibles et un compte démo.

Le demandeur souhaite une progression fondée sur les fichiers, journaux et résultats réellement fournis : éviter de répéter des essais déjà validés, de réinventer des mécanismes existants ou de demander à nouveau des informations déjà présentes dans cet état.

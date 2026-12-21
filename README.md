# AutomateZorro

Pilotage de l'interface graphique de **Zorro64** depuis la ligne de commande, sous Windows 10.
Chaque action réalisable dans l'interface doit devenir une commande `-nom p1, p2, ...`.
Les commandes s'enchaînent sur une même ligne et s'exécutent une à une, dans l'ordre,
avec une politique d'erreur configurable.

```bat
AutomateZorro.exe -on-error stop -find -status -inspect
```

> **État : 2.0.0-beta.1. Diagnostic, réglages, `-test`, `-train`, `-scenario`, `-results`
> (rapport complet), `-archive`, `-action`, `-sweep`, `-expect`, `-wait-idle`, `-account`,
> `-launch`, `-status fichier.json`, `-trade` (Demo et Real) et `-stop` (`garder`, `fermer` avec un ordre en attente
> ou une position exécutée, ordres réels) validés sur la VM.**
> `-select`, `-asset`, `-slider` et `-period` modifient l'interface de Zorro (sans clic) et relisent
> le résultat. `-test` et `-train` cliquent sur le bouton et attendent la fin du calcul.
> `-trade` démarre une session Trade (ordres potentiellement réels) : droit `[Trade]` du `.ini`
> obligatoire, double clé script/broker, voir [docs/Trade.md](docs/Trade.md).

## Commandes disponibles

| Commande | Rôle |
|---|---|
| `-help [commande]`, `-version` | Aide, version |
| `-dry-run`, `-verbose`, `-log-dir <dir>` | Simulation (avec la configuration effective), détails, répertoire des journaux |
| `-config <fichier>`, `-trade-limit non\|demo\|real` | Fichier .ini explicite ; restriction du droit de passer des ordres |
| `-process <nom>`, `-pid <n>` | Choix du processus / de l'instance Zorro |
| `-on-error stop\|continue\|ask`, `-timeout <s>` | Politique d'erreur, délai par défaut (positionnels) |
| `-wait <s>` | Pause |
| `-find` | Localise la fenêtre principale de Zorro |
| `-status [fichier.json]` | État des contrôles connus ; avec un fichier, aussi en JSON |
| `-launch <Zorro64.exe> [, s]` | Démarre Zorro (sans paramètre) s'il n'est pas ouvert, attend son repos |
| `-wait-idle [s]` | Attend que Zorro soit au repos |
| `-inspect [dir]` | Inventaire complet JSON/CSV/TXT, données sensibles masquées |
| `-select <script>` | Choisit le script (entrées `[Change Folder]`, `[New Script]` refusées) |
| `-asset <actif>` | Choisit l'actif |
| `-broker <broker>` | Choisit le broker ; Zorro observé 3 s (Account, Script, dialogues) |
| `-account <compte>` | Choisit le compte : comptes de démo seulement |
| `-slider <1\|2\|3>, <position>` | Place un des curseurs Slider1-3 |
| `-period <valeur>` | Règle Period sur une valeur affichée (ex. 60), d'après l'échelle validée |
| `-period-scale` | Relève l'échelle du curseur Period, puis le remet en place |
| `-test [s]`, `-train [s]` | Clique sur Test / Train, attend la fin, journalise les messages de Zorro |
| `-results <fichier.csv>` | Ajoute le résultat chiffré et le rapport complet de chaque calcul suivant au CSV |
| `-archive <dossier>` | Copie les fichiers écrits par Zorro pendant chaque calcul suivant |
| `-expect <condition>…` | Seuils sur le calcul précédent (ex. `PF>1, DD<50`) : échec sinon |
| `-trade <script>, <broker> [, s]` | Démarre une session Trade (droit `[Trade]` du `.ini`, double clé), suit le démarrage |
| `-stop garder\|fermer [, s]` | Arrête la session Trade ; répond Non (garder) ou Oui (fermer, droit Real) à « Close open trades? » |
| `-action <élément> [, s]` | Lance un élément de la liste Action (History, Download…) autorisé dans le `.ini` |
| `-scenario <fichier>` | Insère à sa place les commandes d'un fichier texte |
| `-sweep <réglage>, <valeurs> … -end-sweep` | Répète un bloc pour chaque valeur de period, slider1-3 ou asset |

Grammaire complète : [docs/Syntaxe.md](docs/Syntaxe.md).
Configuration (`<nom de l'exe>.ini` du dossier courant, droits `[Trade]`) :
[docs/Configuration.md](docs/Configuration.md).
Procédure d'essai : [docs/Validation-VM.md](docs/Validation-VM.md).

## Compilation

- **Visual Studio 2022 ou 2026** (outils par défaut de l'IDE : v143 ou v145, SDK Windows
  10/11 ; aucun reciblage demandé) : ouvrir `AutomateZorro.sln`,
  `Release | x64`, Générer. Sortie : `bin\x64\Release\AutomateZorro.exe`.
- **GitHub Actions** : chaque push compile, lance les tests unitaires et des tests
  de fumée, puis publie l'exe en artefact (onglet *Actions*).

Une seule plate-forme : **x64**, comme Zorro64. Runtime C++ statique : l'exe ne demande
aucun redistribuable sur la VM.

## Organisation

```text
AutomateZorro.sln
src/
  main.cpp                 Point d'entrée : lit la ligne brute (GetCommandLineW)
  Engine/                  Moteur indépendant de Windows (testé sous Windows et Linux)
    CommandLine            Analyse de la séquence -cmd p1, p2 ...
    Registry               Déclaration des commandes (syntaxe, aide, validation, exécution)
    Executor               Validation complète, puis exécution séquentielle + politique d'erreur
    Logger, Json, Text     Journal (console + fichier), JSON/CSV, utilitaires
  WinApi/                  Appels à l'API Windows (dite « Win32 », y compris en 64 bits)
    WindowDiscovery        Processus, fenêtres, contrôles enfants
    Controls               Lecture Edit/ComboBox/TrackBar/ListBox via SendMessageTimeout
    System                 Console, temps, chemins, élévation
  Zorro/                   Spécificités Zorro64 : Control IDs, confidentialité, fenêtre cible
  Actions/                 Commandes : moteur, diagnostic Zorro
tests/                     Tests unitaires (analyseur, exécuteur, JSON)
tools/Diagnostics/         Inspecteurs PowerShell hérités de V1.1 (corrigés)
docs/                      État de reprise, syntaxe, procédure d'essai
```

## Confidentialité et sécurité

- Les champs **Login (1000)** et **code secret (1001)** ne reçoivent **aucun** message de
  lecture. Les autres zones de saisie sont masquées par défaut (liste blanche explicite),
  et le contenu de la liste des messages n'est pas lu par `-inspect` et `-status` (nombre de
  lignes seulement). `-test` et `-train` lisent et journalisent les lignes **ajoutées pendant le
  calcul** (autorisation du demandeur du 16/12/2026) : le journal peut donc contenir des noms de
  scripts, d'actifs et des résultats ; il reste hors du dépôt.
- Les paramètres des commandes déclarées sensibles ne sont jamais journalisés, y compris dans les
  messages d'erreur de syntaxe : l'extrait de la ligne affiché les remplace par `<masqué>`, et
  rien n'est recopié au-delà d'une erreur d'analyse.
- **Aucun secret sur la ligne de commande.** Elle reste lisible par la session (Gestionnaire des
  tâches, WMI, journaux d'audit, fichiers .bat). La future connexion lira le mot de passe dans le
  Gestionnaire d'identification Windows (`CredReadW`) ou le demandera par une saisie masquée.
- Les répertoires `Logs/` et `Screenshots/` sont exclus du dépôt.
- `-trade` exige une autorisation explicite (`[Trade]`), une double clé script/broker, et vérifie le compte (docs/Trade.md).

## Releases

Une release est créée par GitHub Actions (`.github/workflows/release.yml`) quand un tag `v*` est
poussé. Le workflow vérifie que le tag désigne un commit de `main`, que les notes
`docs/releases/<tag>.md` existent et que `-version` affiche la version du tag. Il compile l'exe,
lance les tests unitaires et les tests de fumée (`tools/ci/fumee.ps1`, comme la CI), puis publie :
- l'archive binaire `AutomateZorro-<version>-x64.zip` (`AutomateZorro.exe`, `AutomateZorro.pdb` et
  `SHA256SUMS.txt`, empreintes de l'exe et du pdb pour les contrôler une fois extraits) ;
- son empreinte `AutomateZorro-<version>-x64.zip.sha256` ;
- les archives des sources, ajoutées par GitHub (zip et tar.gz).

Contrôle sous Windows : `Get-FileHash .\AutomateZorro-<version>-x64.zip -Algorithm SHA256` doit donner
l'empreinte du fichier `.sha256`. La `v2.0.0-beta.1`, publiée avant ce format, garde ses trois fichiers séparés
(`AutomateZorro.exe`, `AutomateZorro.pdb`, `SHA256SUMS.txt`). Les versions `-alpha`, `-beta` et `-rc` sont publiées en pré-release.

## Historique

- **V1 / V1.1** (PowerShell, développeur initial) : inspecteurs UIA et Win32. Voir
  [docs/Etat-Reprise-2026-12-16.md](docs/Etat-Reprise-2026-12-16.md) et [tools/](tools/README.md).
- **2.0.0-beta.1** : aucun changement de code par rapport à l'alpha.16. Marque la fin de la
  validation sur la VM : toutes les commandes prévues, dont `-trade` (Demo et Real) et `-stop`
  (`garder` et `fermer`, avec des ordres réels : essais 2c, B et A), sont validées.
- **2.0.0-alpha.16** : message du refus d'avance de `-trade` pour un broker de `DemoNonFiable`
  reformulé (le compte de Zorro n'est pas lu à ce stade).
- **2.0.0-alpha.15** : `-stop fermer` rétabli (Oui à « Close open trades? », observé avec un
  ordre réel en attente ; droit `Trade=Real` exigé ; résultat à vérifier chez le broker).
- **2.0.0-alpha.14** : `-broker` (liste Broker ; Account, Script et dialogues surveillés 3 s).
- **2.0.0-alpha.13** : clé `DemoNonFiable` (compte Demo traité comme réel pour les brokers
  listés, comme CA-Bourse).
- **2.0.0-alpha.12** : `-stop fermer` refusé (Zorro 3.11 ne propose pas de fermer les trades au
  Stop) ; script d'essai `AZ_Phantom` (trade fantôme) ; le compte Demo n'est pas une protection.
- **2.0.0-alpha.11** : `-trade` (double clé, droit `[Trade]`, suivi du démarrage, aucun
  dialogue répondu) et `-stop garder|fermer` ; `activite` dans `-status fichier.json`.
- **2.0.0-alpha.10** : balayages (`-sweep … -end-sweep`), seuils (`-expect`), `-wait-idle`,
  `-account` (démo seulement), `-launch`, état en JSON (`-status fichier.json`).
- **2.0.0-alpha.9** : rapport complet de Zorro dans `-results` (30 colonnes) et `-archive`.
- **2.0.0-alpha.8** : compilateur affiché par `-version` ; projets compilables avec VS 2022 ou 2026.
- **2.0.0-alpha.7** : fichiers de scénario (`-scenario`), résultat chiffré des calculs et fichier
  CSV (`-results`), liste Action protégée par `ActionsAutorisees` (`-action`).
- **2.0.0-alpha.6** : `-test` et `-train` (clic, suivi jusqu'à la fin, lignes de messages
  ajoutées pendant le calcul journalisées, erreurs « Error » détectées, jamais d'arrêt forcé) ;
  délai par défaut 600 s (`RunTimeout`) ; `-train` soumis aux sections `[Train]` du `.ini`.
- **2.0.0-alpha.5** : `-period` (valeur convertie en position, relue, position d'origine rétablie
  en cas d'écart) et `-period-scale` pour relever l'échelle sur la VM.
- **2.0.0-alpha.4** : réglages réversibles `-select`, `-asset`, `-slider`, avec garde-fous
  (Zorro au repos, contrôle visible et actif, entrées spéciales refusées) et relecture.
- **2.0.0-alpha.3** : inventaire validé sur la VM ; type de compte lu dans la liste Account ;
  critère de compte retiré des sections `[Trade]`.
- **2.0.0-alpha.2** : configuration `.ini` (analyseur UTF-8 strict, options, sections `[Trade]`),
  `-config`, `-trade-limit`, configuration effective dans `-dry-run`.
- **2.0.0-alpha.1** (C++) : passage à une solution Visual C++ ; moteur complet
  (analyse, validation, exécution, politique d'erreur, journal) ; `-find`, `-status`, `-inspect`.

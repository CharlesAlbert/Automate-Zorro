# Configuration : fichier .ini

> Statut : version 2.0.0-alpha.2. Exigences du demandeur reçues et précisées le 16/12/2026
> par l'intermédiaire du relecteur. La lecture du fichier et le calcul du droit de passer des ordres sont implémentés
> et testés. La commande `-trade` les applique depuis la version 2.0.0-alpha.11 (docs/Trade.md).

## Emplacement et nom

- Le fichier est cherché dans le **dossier courant** au lancement (celui de l'invite de
  commande, ou le dossier « Démarrer dans » d'un raccourci ou d'une tâche planifiée), **pas**
  dans le dossier de l'exécutable. Chaque stratégie peut ainsi avoir son propre fichier dans son
  dossier.
- Son nom est celui de l'exécutable (obtenu par `GetModuleFileNameW`), avec `.ini` à la place de
  `.exe` : `AutomateZorro.exe` lit `AutomateZorro.ini`, et un exécutable renommé `Strat1.exe`
  lit `Strat1.ini`.
- `-config <fichier>` désigne un autre fichier, qui doit alors exister. Ce fichier peut accorder
  des droits `[Trade]`, y compris `Real` : désigner un fichier est un acte délibéré (décision du
  demandeur).
- Le chemin du fichier lu, ou « aucun fichier », est inscrit au journal à chaque exécution.
- `-dry-run` affiche la configuration effective et l'origine de chaque valeur.

**Sans fichier, AutomateZorro fonctionne normalement mais ne passera aucun ordre.**

## Format

- Texte **UTF-8** (avec ou sans BOM). Un fichier enregistré en ANSI est refusé dès qu'il
  contient un caractère accentué.
- `; commentaire` ou `# commentaire` sur une ligne à part. Pas de commentaire en fin de ligne :
  `;` après une valeur fait partie de la valeur.
- `[Section]`, puis des lignes `Clé=Valeur`. Les noms de sections et de clés sont insensibles à
  la casse ; les espaces autour de `=` sont ignorés.
- **Au moindre doute, refus** : une ligne mal formée, une section ou une clé inconnue, une valeur
  invalide, une clé répétée dans une section, un élément de liste vide… Le fichier est alors
  rejeté en entier, et AutomateZorro **ne s'exécute pas** (code de sortie 5), avec le numéro de
  chaque ligne en faute.
- **Aucun secret** dans ce fichier (mot de passe, code secret).

## Section [AutomateZorro] : options de fonctionnement (facultative, unique)

| Clé | Valeurs | Équivalent en ligne de commande |
|---|---|---|
| `OnError` | `stop`, `continue`, `ask` | `-on-error` |
| `Timeout` | secondes, point décimal | `-timeout` |
| `RunTimeout` | secondes (défaut 600) : délai de `-test`/`-train` sans paramètre | paramètre de `-test`/`-train` |
| `ErreursTolerees` | codes d'erreur Zorro séparés par des virgules (ex. `047`) ; défaut : aucun | — |
| `ActionsAutorisees` | éléments de la liste Action que `-action` peut lancer (ex. `History, Download`) ; défaut : aucun | — |
| `DemoNonFiable` | brokers dont le compte Demo n'est pas fiable (ex. `CA-Bourse`) : leur compte Demo est **traité comme réel** ; défaut : aucun | — |
| `LogDir` | répertoire | `-log-dir` |
| `Process` | nom du processus Zorro | `-process` |

Priorité : valeurs par défaut < `.ini` < ligne de commande. `OnError` et `Timeout` fixent la
valeur de départ : un `-on-error` ou un `-timeout` de la séquence s'applique à partir de sa
position.

## Sections [Trade] : droit de passer des ordres (facultatives, répétables)

| Clé | Rôle |
|---|---|
| `Trade` | **Obligatoire.** `Non`, `Demo` ou `Real` |
| `Script` / `Scripts` | Liste de scripts, séparés par des virgules |
| `Broker` / `Brokers` | Liste de brokers |

Il n'y a **pas de critère de compte** : les comptes ne sont pas visibles dans Zorro, seulement
dans les scripts. `Compte=` / `Comptes=` sont refusés avec un message explicite (décision du
demandeur du 16/12/2026).

- Une liste **absente** signifie « tous ». Une liste vide (`Script=`) est une erreur.
- Les sections sont lues **dans l'ordre du fichier**. Juste avant un ordre, AutomateZorro lira
  dans Zorro le script et le broker affichés. Chaque section qui correspond à ces deux
  valeurs **remplace** le droit courant : **la dernière section qui correspond gagne**. Droit
  initial : `Non`.
- Si le script ou le broker lu dans Zorro est vide ou illisible, l'ordre est refusé,
  même si une section ne pose aucune condition sur cette entité.
- Les noms sont comparés sans tenir compte des majuscules, sans joker ; les espaces autour des
  virgules sont ignorés.
- **Droit et type de compte :** `Real` autorise les comptes démo et réels ; `Demo` autorise
  seulement les comptes démo ; `Non` n'autorise rien. Le type est lu dans la liste **Account**
  de Zorro : `Demo` → démo, `Real` → réel. **Toute autre valeur, ou une valeur illisible, est
  traitée comme réelle**, donc refusée par `Trade=Demo`.
- **Le type de compte n'est pas une protection technique :** Zorro transmet seulement Demo/Real au
  plugin, qui peut l'ignorer. Le pilote CA-Bourse l'ignore et se connecte au compte réel même en
  Demo ; seul son réglage `AllowOrderPlacement` empêche les ordres. Voir `docs/Trade.md`.
- **`DemoNonFiable`** (section `[AutomateZorro]`, décision du demandeur du 17/12/2026) : pour les
  brokers listés, un compte `Demo` est **traité comme réel**. `Trade=Demo` ne suffit donc jamais
  pour eux : seul `Trade=Real` autorise un `-trade`, choix conscient. Avec `Trade=Demo` et un
  broker de la liste, `-trade` est refusé dès l'analyse (code 3, y compris en `-dry-run`).
  Ce refus d'avance ne lit **pas** le compte affiché par Zorro (message « refus d'avance, compte de
  Zorro non lu ») : il ne prouve rien sur la lecture de la liste Account, contrôlée seulement au clic.
  Comparaison exacte, insensible à la casse ; liste vide ou élément vide : fichier invalide.
  Recommandé : `DemoNonFiable=CA-Bourse`.
- La ligne de commande ne peut que **restreindre** ce droit : `-trade-limit non|demo|real`.
  Elle ne peut jamais l'élargir. **Exception : `-config`**, qui choisit le fichier lu sans modifier
  les droits qu'il contient.

Exemple, d'après le demandeur :

```ini
[Trade]
Trade=Real
Script=CA_Screener_SRD_Rejeu
Broker=CA-Bourse,ITF_Finance
; ce script, sur ces brokers

[Trade]
Trade=Non
Script=CA_Screener_SRD_Rejeu
Broker=ITF_Finance
; retire le droit sur ITF_Finance
```

Résultat : `CA_Screener_SRD_Rejeu` sur `CA-Bourse` → `Real` ; sur `ITF_Finance`
→ `Non` ; tout autre script → `Non`. Un fichier complet commenté : `docs/AutomateZorro.exemple.ini`.

## Sections [Train] : autorisation d'entraîner (facultatives, répétables)

`-train` réécrit les paramètres entraînés du script, donc le comportement des ordres réels
suivants. Il exige une autorisation, sur le même principe que `[Trade]` :

| Clé | Valeurs |
|---|---|
| `Train` (obligatoire) | `Non` ou `Oui` |
| `Script` / `Scripts` (facultative) | liste séparée par des virgules ; absente = tous |

Les sections sont lues dans l'ordre du fichier, la dernière qui correspond au script affiché
dans Zorro (relu juste avant le clic) gagne ; défaut : `Non`. Sans fichier, ou sans section
`[Train]` : `-train` est refusé. `-test` n'a besoin d'aucune autorisation.

```ini
[Train]
Train=Oui
; tous les scripts...

[Train]
Train=Non
Scripts=CA_Screener_SRD_Rejeu, CA_Swing_SRD
; ...sauf les scripts tradés en réel
```

## Décisions du demandeur (16/12/2026)

| Question | Décision |
|---|---|
| Noms des clés de liste | `Script`/`Scripts`, `Broker`/`Brokers` synonymes ; toute autre clé est refusée (les deux formes dans une même section : erreur) |
| Critère de compte | Supprimé : les comptes ne sont visibles que dans les scripts |
| Type de compte | Lu dans la liste Account : `Demo` ou `Real` ; autre valeur = indéterminé |
| `Trade=Real` et comptes démo | `Real` couvre `Demo` |
| Type de compte incertain | Traité comme réel |
| Comparaison des noms | Insensible à la casse, sans joker, espaces autour des virgules ignorés |
| Liste vide `Script=`, section sans `Trade=` | Erreur : fichier refusé, motif au journal |
| « Dossier d'exécution » | Dossier courant au lancement |
| Fichier invalide | AutomateZorro ne s'exécute pas du tout (code 5), pas seulement le trading |
| `-config` | Conservé : le fichier désigné peut accorder des droits, y compris `Real` (acte délibéré) |
| Délai par défaut de `-test`/`-train` | 600 s, clé `RunTimeout` |
| Protection de `-train` | Autorisation dans le `.ini`, sections `[Train]` |
| Liste Action | `-action` seulement pour les éléments listés dans `ActionsAutorisees` (défaut : aucun) ; sans `.ini` : refus ; délai facultatif `-action <élément>, <secondes>` |
| Action sans réaction visible en 5 s | Statut « lancée, sans suivi » (avertissement, colonne Statut du CSV), code de sortie 0 |
| `-config` dans un scénario | Interdit : ligne de commande seulement |
| Archivage `-archive` incomplet ou impossible | Simple avertissement : le calcul garde son issue, son statut CSV et le code de sortie ; la colonne `Archive` indique `(incomplète)` ou `ÉCHEC : <motif>` |
| Erreurs Zorro non bloquantes (ex. `Error 047` : historique d'une année absent) | Toute ligne « Error » fait échouer `-test`/`-train`, sauf les codes listés dans `ErreursTolerees` (journalisés en avertissement) |

Plus aucun point ouvert sur la configuration.

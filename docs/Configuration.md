# Configuration : fichier .ini

> Statut : version 2.0.0-alpha.2. Exigences du demandeur reçues et précisées le 16/12/2026
> par l'intermédiaire du relecteur. La lecture du fichier et le calcul du droit de passer des ordres sont implémentés
> et testés. **La commande `-trade` elle-même n'existe pas encore.**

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
| `Compte` / `Comptes` | Liste de comptes |

- Une liste **absente** signifie « tous ». Une liste vide (`Script=`) est une erreur.
- Les sections sont lues **dans l'ordre du fichier**. Juste avant un ordre, AutomateZorro lira
  dans Zorro le script, le broker et le compte affichés. Chaque section qui correspond à ces trois
  valeurs **remplace** le droit courant : **la dernière section qui correspond gagne**. Droit
  initial : `Non`.
- Si le script, le broker ou le compte lu dans Zorro est vide ou illisible, l'ordre est refusé,
  même si une section ne pose aucune condition sur cette entité.
- Les noms sont comparés sans tenir compte des majuscules, sans joker ; les espaces autour des
  virgules sont ignorés.
- **Droit et type de compte :** `Real` autorise les comptes démo et réels ; `Demo` autorise
  seulement les comptes démo ; `Non` n'autorise rien. **Un compte dont le type ne peut pas être
  déterminé avec certitude est traité comme réel**, donc refusé par `Trade=Demo`.
- La ligne de commande ne peut que **restreindre** ce droit : `-trade-limit non|demo|real`.
  Elle ne peut jamais l'élargir. **Exception : `-config`**, qui choisit le fichier lu sans modifier
  les droits qu'il contient.

Exemple, d'après le demandeur :

```ini
[Trade]
Trade=Real
Script=CA_Screener_SRD_Rejeu
Broker=CA-Bourse,ITF_Finance
Comptes=CTO_CA,PEA_CA
; ce script, sur ces brokers et ces comptes

[Trade]
Trade=Non
Script=CA_Screener_SRD_Rejeu
Broker=ITF_Finance
; retire le droit sur ITF_Finance
```

Résultat : `CA_Screener_SRD_Rejeu` sur `CA-Bourse` avec `CTO_CA` → `Real` ; sur `ITF_Finance`
→ `Non` ; tout autre script → `Non`. Un fichier complet commenté : `docs/AutomateZorro.exemple.ini`.

## Décisions du demandeur (16/12/2026)

| Question | Décision |
|---|---|
| Noms des clés de liste | `Script`/`Scripts`, `Broker`/`Brokers`, `Compte`/`Comptes` synonymes ; toute autre clé est refusée (les deux formes dans une même section : erreur) |
| `Trade=Real` et comptes démo | `Real` couvre `Demo` |
| Type de compte incertain | Traité comme réel |
| Comparaison des noms | Insensible à la casse, sans joker, espaces autour des virgules ignorés |
| Liste vide `Script=`, section sans `Trade=` | Erreur : fichier refusé, motif au journal |
| « Dossier d'exécution » | Dossier courant au lancement |
| Fichier invalide | AutomateZorro ne s'exécute pas du tout (code 5), pas seulement le trading |
| `-config` | Conservé : le fichier désigné peut accorder des droits, y compris `Real` (acte délibéré) |

## Point encore ouvert

| Question | Choix provisoire |
|---|---|
| Comment savoir qu'un compte est réel ? | À établir avec l'inventaire `-inspect` sur la VM ; d'ici là, tout compte est « indéterminé », donc traité comme réel |

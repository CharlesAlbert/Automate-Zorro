# Spécification de -trade et -stop

> Statut : décisions du demandeur des 16 et 17/12/2026, observations sur la VM du 17/12/2026.
> **Implémenté en 2.0.0-alpha.11** ; étapes 1, 2a, 2b et 2c validées sur la VM. 2.0.0-alpha.12 : `-stop
> fermer` refusé ; **2.0.0-alpha.15 : `-stop fermer` rétabli** après l'observation de « Close open
> trades? » à l'étape 2b (voir « Dialogue au Stop avec des trades ouverts »).
> `-stop fermer` avec un ordre réel en attente : **validé par l'outil** (2.0.0-alpha.15, étape 2c) ; vente d'une position exécutée : **validée par l'outil** (2.0.0-alpha.16, essai A du 21/12/2026, vente au marché).

## Principe

`-trade` démarre une session Trade de Zorro, donc potentiellement des **ordres réels**. Au
moindre doute, l'outil refuse. L'apparence ou l'état actif du bouton Trade n'est jamais une
preuve suffisante.

## -trade

```bat
AutomateZorro.exe -trade CA_Screener_SRD_Rejeu, CA-Bourse [, secondes]
```

- **Double clé** (décision 2) : le script et le broker attendus sont répétés sur la ligne de
  commande. Juste avant le clic, l'outil relit le script et le broker affichés par Zorro ; s'ils
  ne correspondent pas exactement, ou s'ils sont vides ou illisibles, refus. Comparaison
  **exacte** après suppression des espaces de bord, majuscules indifférentes, sans
  correspondance partielle ni joker : `CA` ne correspond pas à `CA_Screener_SRD_Rejeu`
  (cas couvert par un test).
- **Relecture au plus près du clic** : script, broker, type de compte et droit sont relus
  immédiatement avant l'envoi du clic ; aucune autre commande ne s'intercale.
- **Droit** : celui des sections `[Trade]` du `.ini` (voir Configuration.md), calculé sur le
  script et le broker relus, restreint par `-trade-limit`. Sans fichier, refus.
- **Compte** : type lu dans la liste Account juste avant le clic ; `Trade=Demo` n'autorise que
  `Demo` ; une valeur autre ou illisible est traitée comme réelle.
- Mêmes garde-fous que `-test` : version de Zorro validée, Zorro au repos, bouton visible et
  actif.
- **Suivi du démarrage** (décision 1, option b) : après le clic, l'outil surveille pendant
  `secondes` (défaut à fixer après observation) que la session démarre (libellé du bouton,
  messages de Zorro, absence d'erreur), puis **rend la main en laissant Zorro trader**. Une
  erreur de Zorro pendant ce délai fait échouer `-trade`, sans rien arrêter.
- **Erreurs tolérées** : la clé `ErreursTolerees` du `.ini`, décidée pour `-test`/`-train`,
  s'applique aussi au suivi de `-trade` : une ligne `Error` dont le code y figure ne fait pas
  échouer `-trade`, mais reste affichée.
- **Bouton Trade illisible** pendant le suivi (Zorro qui ne répond pas, par exemple pendant la
  connexion du plugin au broker) : toléré moins de 20 s ; au-delà, ou encore illisible à la fin
  du suivi : échec « état du bouton
  Trade illisible », jamais un succès, rien n'est arrêté.
- **Aucune réponse à un dialogue** : pendant le suivi, l'outil ne répond jamais à un dialogue
  de Zorro (confirmation de compte réel, erreur de connexion…). Un dialogue (classe `#32770`)
  fait échouer `-trade` ; il est laissé à l'humain et rien n'est arrêté.
- **Compte relu après le démarrage** : à la fin du suivi, le type de compte est relu ; s'il a
  changé, erreur au journal et échec de `-trade`, sans rien arrêter.
- **Zorro occupé pendant toute la session** : le libellé du bouton Trade pendant une session
  fait partie des libellés « hors repos ». Toute autre exécution qui agit sur Zorro
  (`-select`, `-period`, `-test`…) est donc refusée tant que la session Trade dure ; une autre
  exécution ne peut pas changer le script en plein trading.
- Le journal indique le script, le broker, le compte et son type, la règle `[Trade]` appliquée
  (ligne du `.ini`) et l'éventuelle restriction `-trade-limit`. Jamais le login ni le code
  secret.
- `-dry-run` affiche ce qui serait fait, avec le droit calculé sur les valeurs de la ligne de
  commande ; aucun clic.

## -stop

```bat
AutomateZorro.exe -stop garder|fermer [, secondes]
```

- Arrête la session Trade en cours (décision 3, option b). Le paramètre est **obligatoire** et
  n'a pas de valeur par défaut : `garder` laisse les positions ouvertes chez le broker,
  `fermer` demande à Zorro de les fermer (refusé de la 2.0.0-alpha.12 à la 2.0.0-alpha.14,
  rétabli en 2.0.0-alpha.15).
- L'outil répond au dialogue « Close open trades? » de Zorro selon ce paramètre : `fermer` → Oui,
  `garder` → Non ; puis Oui à « Stop trading? ». Chaque dialogue est reconnu par son texte exact et
  ses deux boutons Oui/Non, une seule fois et dans cet ordre. Tout autre dialogue : **aucune
  réponse**, échec, le dialogue est laissé à l'humain.
- **`fermer` peut envoyer des ordres réels** : annulation d'un ordre en attente (prouvée à l'étape
  2b), et vente au marché d'une position exécutée (prouvée à l'essai A : `CA_CLOSE_PLACED … limite=0.000000`). Le résultat dit
  « fermeture demandée à Zorro ; vérifier chez le broker », jamais « fermé ». Si Zorro ne pose pas
  la question : « aucune question de fermeture posée par Zorro (posée seulement avec des trades réels, d'après les essais 2a et 2b) : rien n'a été fermé ». Que Zorro ne la pose qu'avec des trades réels est déduit des seules
  étapes 2a (trade fantôme : pas de question) et 2b (ordre réel : question).
- **Portée d'une fermeture avec CA-Bourse** (d'après le code du pilote, réponse de son développeur
  du 20/12/2026) : ce que fait un Oui dépend du plugin, pas d'AutomateZorro. Le pilote CA-Bourse ne
  lit pas le `.trd` de Zorro, seulement son propre registre d'ordres (celui du compte principal de la
  connexion), qui ne contient **que les ordres envoyés par le pilote** : un ordre passé à la main sur
  le site n'y est jamais inscrit et ne peut pas être annulé par `fermer`. En revanche, si Zorro
  demande l'annulation de **tous** les ordres (variante non observée), le pilote annule **tous les
  ordres encore en attente de ce registre**, chacun sur son compte, y compris ceux d'autres scripts
  ou sessions de ce compte principal. `AllowOrderPlacement=0` bloque les nouveaux ordres (achat,
  vente, clôture d'une position : `CA_CLOSE_FAILED`), **pas les annulations**.
- `-stop fermer` avec un ordre réel en attente : **validé par l'outil** (2.0.0-alpha.15, étape 2c) ; vente d'une position exécutée : **validée par l'outil** (2.0.0-alpha.16, essai A du 21/12/2026, vente au marché). `-stop garder` avec un trade réel (réponse Non) : **validé par l'outil** (essai B du 21/12/2026 : l'ordre est resté en attente chez la banque).
- `garder` : Zorro conserve les trades et les reprend au prochain Trade (`resumed`). Un ordre en
  attente reste chez le broker selon sa validité (avec CA-Bourse : jusqu'au soir, ordres toujours
  « jour »).
- `-stop` n'agit que sur une **session Trade** (bouton Trade hors repos). Un Test ou un Train
  en cours est refusé : le libellé « Stop » du bouton Test ne signale pas une session Trade.
- Sans session Trade en cours : « rien à faire ».
- Droit nécessaire : aucun pour `garder` ; pour `fermer`, une section `[Trade]` avec
  **`Trade=Real`** sur le script et le broker relus, **quel que soit le compte affiché** (décision A
  durcie en 2.0.0-alpha.15), et `-trade-limit` doit couvrir Real.

## Combinaisons (décision 4 : proposition retenue)

- `-trade` est **interdit dans un balayage** (`-sweep … -end-sweep`), refus à l'analyse
  (code 3).
- **Un seul `-trade` par exécution** (scénarios compris), refus à l'analyse.
- Après `-trade`, seules des commandes qui ne modifient pas Zorro sont permises (`-status`,
  `-wait-idle`, `-expect`… et `-stop`) ; toute autre commande qui agit sur Zorro est refusée à
  l'analyse.
- `-archive` est **permis** avec `-trade` (décision 5). Les journaux du mode Trade peuvent
  contenir l'identifiant du compte broker : les archives restent sur la machine et ne sont
  **jamais commitées** (dépôt public). Avec `-trade`, un dossier `-archive` situé dans un dépôt
  git (un `.git` trouvé en remontant l'arborescence) est **refusé**.
- `-results` : aucune ligne pour `-trade` (pas de rapport de performance à ce stade) ; aucune
  ligne de type « Simulated account » ne va dans le CSV.

## Décisions complémentaires (17/12/2026)

- **A. Droit pour `-stop`** : `-stop garder` est toujours permis (il réduit le risque) ;
  `-stop fermer` exige le droit `[Trade]` de `-trade`, calculé sur le script et le broker relus
  juste avant le clic. Depuis la 2.0.0-alpha.15, il exige **`Trade=Real`** même si le compte affiché
  est Demo (une fermeture peut être un ordre réel).
- **B. Messages de Zorro pendant `-trade` et `-stop`** : seul leur **nombre** est écrit dans la
  console et le journal, plus les lignes d'erreur (`Error …`) et la ligne `Trade: …` de
  démarrage. Les autres lignes (connexion, solde, numéro de compte éventuel) ne sont jamais
  recopiées.
- **C. `-trade` dans un scénario** : **autorisé**. Les règles d'analyse s'appliquent après le
  développement du scénario (un seul `-trade`, pas dans un balayage, rien qui modifie Zorro
  après). Le journal indique le fichier et la ligne du scénario d'où vient le `-trade`.

## Validation progressive (décision 6)

1. Compte **Demo**, script qui ne passe aucun ordre : démarrage, suivi, `-stop garder`.
2. Script qui ouvre des trades : `-stop garder`, puis `-stop fermer`.
   - **2a** : trade **fantôme** (`tools/Zorro/AZ_Phantom.cpp`, `TR_PHANTOM`), jamais envoyé au
     broker, plugin en plus incapable de passer un ordre. Possible marché fermé. Sert à observer
     le dialogue de Zorro sur les trades ouverts.
   - **2b** : seulement si 2a ne fait pas apparaître ce dialogue : un vrai ordre en attente (GTC,
     limite très loin du cours, en séance), donc un **ordre réel** : sur décision explicite du
     demandeur, comme l'étape 3. **Faite le 17/12/2026** (`tools/Zorro/AZ_Ordre.cpp`) : voir plus
     bas.
3. Compte **réel** : uniquement sur décision explicite du demandeur, après les deux étapes
   précédentes.
   Vérifier alors avec `-status` que la version reste reconnue pendant la session
   (`versionValidee` vrai), le titre de la fenêtre contenant probablement « Real ». **Pendant la
   session**, relever le titre (attendu : « … AZ_Ordre Real » ?) et `-status` : à l'étape 2c, Account
   était sur Real, mais titre et `-status` n'ont été relevés qu'après la session (« Zorro64 3.11 -
   AZ_Ordre », sans suffixe, Zorro au repos).

## Le compte Demo n'est pas une protection (17/12/2026)

Le choix Demo/Real de Zorro est seulement transmis au plugin (paramètre `Type` de
`BrokerLogin`, manuel de Zorro, brokerplugin.htm) ; Zorro ne simule pas les ordres en Demo.
Le plugin en fait ce qu'il veut. D'après son développeur, le pilote **CA-Bourse ignore `Type`** :
en Demo, il se connecte au **compte réel**, comme en Real. Ce qui empêche un ordre réel, c'est le
réglage du plugin (`AllowOrderPlacement=0` dans `CA-Zorro.ini`, valeur par défaut).

Conséquences :
- `Trade=Demo` dans la section `[Trade]` exprime l'intention du demandeur et reste vérifié avant le
  clic, mais ce n'est **pas une barrière technique** : avec CA-Bourse, un script lancé en Demo peut
  passer de vrais ordres si le plugin y est autorisé.
- AutomateZorro reste indépendant du broker et ne lit pas la configuration du plugin.
- Pour un essai sans risque, le script ne doit passer aucun ordre, ou seulement des trades
  fantômes, et le plugin doit refuser les ordres.
- **Clé `DemoNonFiable`** (2.0.0-alpha.13, décision du demandeur) : dans `[AutomateZorro]`,
  `DemoNonFiable=CA-Bourse` fait traiter le compte Demo de ces brokers comme réel ; seul
  `Trade=Real` autorise alors `-trade` (voir `docs/Configuration.md`).

## Dialogue au Stop avec des trades ouverts

Manuel (trading.htm, « Manually closing trades ») : au Stop, Zorro demande **d'abord** s'il faut
fermer tous les trades, **puis** s'il faut arrêter le trading ; [Yes] ferme les trades du script.
Si un trade ne peut pas être fermé (marché fermé, pas de connexion), il reste ouvert. Le texte
exact et les boutons ne sont pas donnés : ils ont été observés à l'étape 2b (voir plus bas).
Correspondance retenue (appliquée depuis la 2.0.0-alpha.15) : `fermer` → Oui à la première
question, `garder` → Non, puis Oui à « Stop trading? ».

**Observé à l'étape 2a (17/12/2026, Zorro 3.11.2, `AZ_Phantom`, trade fantôme ouvert)** :
- Zorro écrit `{<actif>::I00101} Long 1@103.60 at 03:07:00` (accolades : trade fantôme).
- Au Stop, **seul « Stop trading? » est posé** ; après Oui : `[Stop] at hh:mm`, puis
  `Logout.. ok`, **sans fermeture** du trade (aucune ligne `[Exit …]`).
- Relancé, Zorro **reprend** le trade fantôme : `{<actif>::I00101} resumed - lots 1`. Un trade
  fantôme ouvert reste donc d'une session à l'autre, jusqu'à ce que le script le ferme.
- `-stop garder` par AutomateZorro, trade fantôme ouvert : « Stop trading? » répondu Oui, session
  arrêtée, déconnexion confirmée.

Deux explications restent possibles : Zorro ne pose pas la question pour un trade fantôme, ou
Zorro 3.11 ne la pose plus du tout. Seul un vrai trade (étape 2b, ordre réel, sur décision
explicite du demandeur) permettrait de trancher.

**Décision du demandeur (17/12/2026, après 2a)** : `-stop fermer` refusé à l'analyse (code 3) tant
qu'un moyen fiable de fermer n'est pas établi (2.0.0-alpha.12 à 2.0.0-alpha.14).

**Observé à l'étape 2b (17/12/2026, Zorro 3.11.2, `AZ_Ordre`, pilote CA-Bourse, ordre réel)** :
- Ordre d'achat limite très en dessous du cours, GTC, transmis au broker et en attente chez lui.
  Zorro l'affiche comme `Long 0@<limite>` ; `TradeIsPending` vaut 0 et `TradeIsOpen` 1 : **pour
  Zorro, un ordre limite transmis non exécuté est « ouvert »** ; `TradeIsOpen` ne prouve pas
  l'exécution.
- Au Stop (clic manuel), Zorro pose **d'abord** un dialogue de titre « Zorro64 », texte
  **« Close open trades? »**, boutons Oui/Non, **puis** « Stop trading? » Oui/Non.
- Après Oui à la première question, le pilote a reçu une demande d'annulation
  (`CA_ORDER_CANCEL … ok=1` dans son journal) et le site de la banque montre l'ordre annulé. Le
  mécanisme interne de Zorro n'a pas été observé.
- Observé le 20/12/2026 (Account Real, trade fantôme ouvert avant le Stop) : Zorro ne pose pas la
  question pour un trade fantôme seul ; seul « Stop trading? » apparaît (voir Validation-VM.md).

**Décision du demandeur (17/12/2026, après 2b)** : le refus de `-stop fermer` est levé
(2.0.0-alpha.15), avec ces garde-fous : détection stricte de « Close open trades? » (un seul texte,
exactement les boutons Oui et Non) ; droit `Trade=Real` exigé quel que soit le compte ; message
« fermeture demandée à Zorro ; vérifier chez le broker » ; absence de question signalée comme
« aucune question de fermeture posée par Zorro … : rien n'a été fermé » ; `garder` répond Non.
Étape 2c (17/12/2026) : `-stop fermer` avec un ordre réel en attente : **validé par l'outil** (2.0.0-alpha.15, étape 2c) ; vente d'une position exécutée : **validée par l'outil** (2.0.0-alpha.16, essai A du 21/12/2026, vente au marché).

## Observations sur la VM (17/12/2026, Zorro 3.112, compte Demo, script sans ordre)

1. **Démarrage** (messages de Zorro) : `<script> start`, `Login 0 <broker>..`, messages du
   plugin préfixés par `!<broker> :` (connexion, « session obtenue »), puis
   `Trade: <script> <actif> <date>` : cette ligne marque le démarrage de la session.
2. **Pendant la session** : le bouton Trade affiche « Stop » (actif), Test et Train sont
   inactifs, le titre de la fenêtre se termine par le type de compte (`… <script> Demo`).
   `-status` donne `auRepos` faux et `occupation` « le bouton Trade affiche « Stop » … » :
   NotIdle reconnaît déjà la session, toute commande qui modifie Zorro est refusée.
   Une session Trade est détectée **par le bouton Trade (identifiant 1062) uniquement** : le
   bouton Test affiche aussi « Stop » pendant un calcul (règle couverte par un test unitaire).
3. **Arrêt par Stop** : dialogue `Zorro64` « **Stop trading?** » (boutons Oui / Non). Après
   Oui, aucun autre dialogue (script sans position ouverte) ; Zorro écrit `[Stop] at hh:mm`,
   le script termine sa boucle, puis `Logout.. ok`, et le bouton revient à « Trade ».
   Le dialogue sur les positions ouvertes, s'il existe, sera observé à l'étape 2 de la
   validation (Demo avec ordres) ; d'ici là, `-stop` ne répond à aucun autre dialogue.
   **Reconnaissance et réponse** : le dialogue est reconnu par le texte de son message
   (« Stop trading? ») et la présence des deux boutons IDYES et IDNO ; la réponse vise
   l'identifiant IDYES, jamais le libellé (« Oui »/« Yes » dépend de la langue de Windows).
   Tout écart : aucune réponse, échec.
4. **Première barre** : après la ligne `Trade:`, Zorro attend la première barre avant d'exécuter
   le script (1 à 2 minutes observées la nuit, marché fermé, avec BarPeriod = 1 ; délai
   variable selon BarPeriod et l'ouverture du marché), puis écrit `[1: <date>] (<prix>)`.
   `-trade` ne l'attend pas : son succès précise « première barre traitée » ou « en attente de la
   première barre ». Avec un suivi de 180 s, la session de vérification s'est terminée d'elle-même
   pendant le suivi (97 s).
5. **Fin naturelle** : sans `[Stop]` ni dialogue ; dernières lignes du script, puis
   `Logout.. ok`. `-trade` doit accepter une session qui se termine d'elle-même pendant le
   suivi (« session terminée d'elle-même »), sauf erreur ; `-stop` répond alors « rien à faire ».
6. **Journal** : en Trade, Zorro écrit `Log\<script>_demo.log` (type de compte dans le nom) ;
   il contient la liste des actifs : jamais commité. Ce journal (`_demo.log`, et
   vraisemblablement `_real.log`) appartient au script au sens de `-archive` : **une archive
   de session Trade le contient**, avec ce qu'il renferme (actifs, prix, et éventuellement des
   informations du compte broker).

## Décisions du demandeur (16/12/2026)

| Question | Décision |
|---|---|
| Durée et suivi | (b) suivi du démarrage pendant N secondes, puis Zorro continue seul |
| Script et broker répétés en paramètres | Oui |
| Commande -stop | Oui, avec un paramètre obligatoire `garder` ou `fermer` |
| Combinaisons | Pas dans un balayage, un seul -trade, rien qui modifie Zorro après |
| -archive avec -trade | Permis |
| Validation | Demo sans ordre, Demo avec ordres, réel sur décision explicite |
| Droit pour -stop fermer (17/12) | Même droit [Trade] que -trade ; -stop garder toujours permis |
| -stop fermer (17/12, après l'étape 2a) | Refusé à l'analyse tant qu'une fermeture fiable n'est pas établie |
| -stop fermer (17/12, après l'étape 2b) | Rétabli : Oui à « Close open trades? », droit Trade=Real exigé, résultat à vérifier chez le broker |
| Messages pendant -trade (17/12) | Nombre seulement, plus les erreurs et la ligne `Trade:` |
| -trade dans un scénario (17/12) | Autorisé |

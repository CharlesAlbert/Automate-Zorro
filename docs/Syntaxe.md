# Syntaxe de la ligne de commande

> Statut : **proposition à valider par le demandeur**, implémentée dans la version
> 2.0.0-alpha.1 et couverte par `tests/CommandLineTests.cpp`. Elle répond aux points
> ouverts du §9 de l'état de reprise.

## Principe

```text
AutomateZorro.exe -commande1 p1, p2 -commande2 -commande3 p1 ...
```

- Une **commande** commence par `-` suivi d'une lettre, hors guillemets, en début de ligne
  ou après un espace. Le nom contient lettres ASCII, chiffres, `-` et `_` (`-wait-ready`) ;
  pas de lettres accentuées.
- Les noms sont **insensibles à la casse** (`-Test` = `-test`).
- Tout ce qui suit le nom, jusqu'à la commande suivante, forme ses **paramètres**,
  séparés par des **virgules**.
- Les commandes sont exécutées **dans l'ordre**, une à une. Une même commande peut
  apparaître **plusieurs fois**.

## Paramètres

| Règle | Exemple | Paramètres obtenus |
|---|---|---|
| Espaces autour des virgules ignorés | `-slider 1 ,  50` | `1` / `50` |
| Espaces internes conservés | `-select CA Screener` | `CA Screener` |
| Guillemets pour une virgule | `-type "a, b"` | `a, b` |
| Guillemets pour un tiret initial | `-type "-x"` | `-x` |
| Guillemet littéral : doublé | `-type "il dit ""oui"""` | `il dit "oui"` |
| Antislash littéral (chemins) | `-log-dir "C:\Temp\"` | `C:\Temp\` |
| Nombres négatifs sans guillemets | `-slider 1, -5` | `1` / `-5` |
| Tiret à l'intérieur d'un mot | `-select CA-Screener` | `CA-Screener` |
| Chaîne vide explicite | `-type ""` | (chaîne vide) |
| Décimales : point | `-wait 0.5` | `0.5` |

Erreurs détectées avant toute exécution, avec la position exacte :
paramètre vide (`1,,2` ou virgule finale), guillemet non fermé, paramètre avant la
première commande, caractère invalide dans un nom (`-wait,5`), commande inconnue (avec
suggestion), nombre ou forme de paramètres incorrects.

## Options globales et réglages positionnels

- **Options globales** : elles s'appliquent à toute la séquence, quelle que soit leur
  position : `-dry-run`, `-verbose`, `-log-dir`, `-process`, `-pid`, `-config`, `-trade-limit`. Si l'une est répétée,
  la dernière occurrence s'applique et un avertissement est affiché.
- **Réglages positionnels** : ils prennent effet à leur place et valent pour les actions
  suivantes : `-on-error`, `-timeout`. Exemple :

```text
-on-error continue -inspect -on-error stop -status
```

## Politique d'erreur

| Valeur | Effet | Code de sortie |
|---|---|---|
| `stop` (défaut) | arrêt à la première action en échec | 2 |
| `continue` | échec journalisé, action suivante | 1 en fin de séquence |
| `ask` | question à la console : [R]éessayer, [C]ontinuer, [A]rrêter. Sans console interactive (tâche planifiée, redirection), se comporte comme `stop` | 1 ou 2 |

Codes de sortie : 0 succès, 1 actions en échec poursuivies, 2 arrêt sur erreur,
3 ligne invalide (rien n'a été exécuté), 4 erreur interne, 5 configuration invalide
(rien n'a été exécuté).

## Transmission de la ligne : cmd, .bat et PowerShell

L'exécutable lit la ligne brute (`GetCommandLineW`), sans passer par `argv`.

- **cmd.exe / fichier .bat** : la ligne est transmise telle quelle. C'est la méthode de
  référence.
- **PowerShell** : PowerShell réanalyse les arguments et peut retirer ou déplacer des
  guillemets avant d'appeler l'exécutable. Utiliser le jeton d'arrêt d'analyse `--%` :

```powershell
.\AutomateZorro.exe --% -select "CA Screener, v2" -inspect
```

  Le jeton `--%` est retiré par PowerShell avant l'appel.
  Sans `--%`, PowerShell lit `-slider 1, 50` comme un tableau et transmet `-slider 1 50` :
  la virgule disparaît et la commande reçoit un seul paramètre. AutomateZorro le signale
  et rappelle d'utiliser `--%`.

## Réglages de Zorro (-select, -asset, -broker, -slider)

```bat
AutomateZorro.exe -select "CA_Screener_SRD_Rejeu" -asset EUR/USD -slider 1, 50 -status
```

- Le nom doit correspondre exactement à une entrée de la liste (casse et espaces de bord
  ignorés). Pas de sélection approximative : une faute donne une erreur avec suggestion.
- Les entrées spéciales entre crochets (`[Change Folder]`, `[New Script]`…) ouvrent un
  dialogue dans Zorro : elles sont refusées dès la validation (code 3). Par prudence, toute
  entrée commençant par `[` est refusée : un vrai script ou actif nommé ainsi est inaccessible.
- `-slider <n>, <position>` : `n` vaut 1, 2 ou 3 ; la position est en unités du curseur
  (plage donnée par `-status`). La valeur affichée par Zorro est relue et journalisée.
- La position de `-slider` doit tenir dans -32768..32767 (limite des notifications de curseur).
- Les écritures ne sont permises que sur une version de Zorro validée, lue dans le titre de la
  fenêtre (aujourd'hui `Zorro64 3.11`) : une autre version peut avoir renuméroté ses contrôles.
  Sinon, refus : lancer `-inspect` et faire valider la cartographie.
- Garde-fous vérifiés juste avant d'écrire : fenêtre redétectée, contrôle visible et actif,
  Zorro au repos (boutons Test, Train et Trade sur leur libellé de repos), liste lue en entier.
  Au moindre doute, la commande échoue sans rien modifier.
- Aucun clic n'est envoyé : la sélection est faite par message, puis Zorro reçoit les mêmes
  notification de changement (`CBN_SELCHANGE` pour une liste ; `TB_THUMBPOSITION` puis
  `TB_ENDTRACK` pour un curseur). L'état est ensuite relu : s'il diffère, échec.
- Si la valeur est déjà la bonne, rien n'est envoyé à Zorro.

### Broker (-broker)

`-broker <broker>` choisit une entrée de la liste Broker, avec les mêmes règles que `-select`.
Observé à la souris sur la VM (17/12/2026, Zorro 3.11.2) : changer de broker modifie la liste
Broker et **rien d'autre** (aucun message, Account et Script inchangés, aucun dialogue). Zorro ne
se connecte qu'au clic sur Trade. Un autre plugin pourrait réagir autrement au changement. Après le changement, Zorro est donc **observé 3 s**
(plus longtemps s'il ne répond pas, 20 s au plus) : si la liste **Account** (contenu ou sélection)
ou la liste **Script** change, ou si un dialogue s'ouvre, la commande échoue **sans répondre**
(dialogue laissé à l'humain, état à vérifier avec `-status`). Seul le nombre de nouvelles lignes
de messages est indiqué. Comme tout réglage, `-broker` est refusé
après un `-trade` de la même ligne.

### Compte (-account)

`-account <compte>` choisit une entrée de la liste Account, avec les mêmes règles que
`-select`. Tant que `-trade` n'est pas défini, **seul un compte de type démo** (entrée
`Demo`) est accepté : un compte réel ou de type inconnu est refusé, sans rien modifier.

### Period

Le curseur Period n'a pas une position par valeur : ses positions (1 à 19 sur Zorro64 3.11)
désignent des valeurs prédéfinies (la position 11 affiche 60).

- `-period <valeur>` prend la valeur affichée par Zorro (`-period 60`). Elle est convertie en
  position d'après l'échelle validée pour la version de Zorro, puis relue : si Zorro affiche
  autre chose, la position d'origine est rétablie et la commande échoue. Une valeur absente
  de l'échelle est refusée avec la liste des valeurs possibles.
  Échelle de Zorro64 3.11 (positions 1 à 19) : 1, 2, 3, 4, 5, 10, 15, 20, 30, 45, 60, 90,
  120, 180, 240, 360, 480, 720, 1440.
- `-period-scale` relève l'échelle : il place le curseur sur chaque position, note la valeur
  affichée, puis rétablit la position d'origine et vérifie la valeur. Il sert à valider
  l'échelle d'une nouvelle version de Zorro ; tant qu'elle n'est pas inscrite dans le
  programme, `-period` refuse d'agir.
  C'est une commande de diagnostic qui **déplace temporairement** le curseur : à lancer sur
  compte Demo, script à l'arrêt. Zorro est revérifié avant chaque position ; s'il devient
  occupé, le relevé s'arrête et le curseur n'est plus touché (la valeur d'origine est
  indiquée pour la remettre à la main).
- Une échelle où deux positions affichent la même valeur est refusée (conversion ambiguë).

## Calculs (-test, -train)

```bat
AutomateZorro.exe -select Workshop4 -asset EUR/USD -test 600
```

- Clic sur le bouton (message `BN_CLICKED` posté à la fenêtre, sans bloquer), après les
  garde-fous habituels : version validée, bouton visible et actif, Zorro au repos.
- Le paramètre facultatif est le délai maximal en secondes ; sans lui, la clé `RunTimeout` du
  `.ini` (600 s par défaut). Au-delà, la commande échoue **sans interrompre** le calcul ;
  aucun clic sur « Stop » n'est jamais envoyé.
- Fin du calcul : le bouton est revenu à son libellé (« Test », « Train ») sur deux relevés
  successifs (toutes les 0,5 s) après avoir changé. Si le bouton n'a jamais été vu occupé
  (calcul révélé seulement par la fenêtre de messages, par exemple « Compiling… »), il faut
  en plus 3 s sans nouvelle ligne, pour ne pas prendre une compilation pour un calcul
  terminé. Sans aucune réaction dans les 15 premières secondes : échec.
- Les lignes ajoutées à la fenêtre de messages pendant le calcul sont recopiées dans le journal
  (1000 au plus). Une ligne commençant par « Error » fait échouer la commande, sauf si son code
  figure dans la clé `ErreursTolerees` du `.ini` (ex. `047`, historique d'une année absent) :
  elle est alors signalée comme avertissement. « Warning » est signalé.
- Si Zorro ouvre une boîte de dialogue (classe `#32770`) pendant le calcul : échec,
  intervention requise. Les autres nouvelles fenêtres (infobulle, graphique) sont seulement
  journalisées.
- `-train` réécrit les paramètres entraînés du script dans les fichiers de Zorro : **non
  réversible**. Il exige une section `[Train]` du `.ini` autorisant le script affiché dans Zorro
  (voir docs/Configuration.md) ; sans `.ini`, il est refusé.

### Résultat chiffré (-results)

À la fin de `-test`, `-train` ou `-action`, les lignes de synthèse de Zorro
(`Loss -325$  MI -15.09$ …`, `Trades 254  Win 33.1% …`, `CAGR -0.91%  PF 0.89 …`) sont
analysées et résumées au journal (« Résultat : Profit -325, MI -15.09… »).

`-results <fichier.csv>` (positionnel) ajoute ensuite une ligne par calcul à ce fichier :

```bat
AutomateZorro.exe -results Essais.csv -select CA_Swing_SRD -test -period 240 -test
```

Colonnes : `Date;Commande;Statut;Duree_s;Script;Actif;Period;Slider1;Slider2;Slider3;Compte;`
`Profit_$;MI_$;DD_%;Capital_$;Trades;WinRate_%;Avg_p;Bars;CAGR_%;PF;SR;UI_%;R2;`, puis les
colonnes du rapport complet (ci-dessous), `Archive` (sous-dossier de `-archive`, vide sinon) et
`Message`. L'unité est dans l'en-tête, les valeurs sont écrites sans unité (`p` : pips).
Séparateur `;` et virgule décimale (ouverture directe dans un tableur français), UTF-8 avec
BOM. Le fichier est créé avec son en-tête ; un fichier existant dont l'en-tête diffère est
refusé (un fichier créé par la version 2.0.0-alpha.8 ou antérieure : en prendre un nouveau).
Un calcul en échec est aussi enregistré (statut `ÉCHEC`, message).

### Rapport complet (Log\<script>.txt)

Après un `-test` terminé, AutomateZorro lit le rapport de performance que Zorro écrit dans
`Log\<script>.txt` (dossier de l'exécutable de Zorro ou son parent), **s'il a été réécrit
pendant ce Test** (date ou taille
changée) ; sinon, avertissement et colonnes vides. Le journal indique « Rapport lu : … ».

- Les indicateurs de la synthèse absents des messages (le script n'affiche pas toujours les
  lignes `Loss … MI …`) sont repris du rapport ; ceux des messages ont priorité.
- Colonnes ajoutées au CSV : `Version_Zorro` (titre du rapport), `Bar_period` (période
  réellement utilisée, ex. « 1 hour » : un script qui fixe BarPeriod s'y voit), `Periode_test`,
  `Capital_investi_$`, `Gain_brut_$`, `Perte_brute_$`, `Profit_an_$`, `DD_max_$`, `MAE_$`,
  `Temps_baisse_%`, `Baisse_max` (texte de Zorro), `Marge_max_$`, `Risque_max_$`, `Volume_$`,
  `Spread_$`, `Slippage_$`, `Rollover_$`, `Commission_$`, `Trades_an`, `Gain_max_$`,
  `Perte_max_$`, `Trade_moyen_$`, `Barres_max`, `Temps_marche_%`, `Trades_ouverts_max`,
  `Pertes_suite_max`, `ROI_%`, `PRR`, `Reward_Risk`, `Sortino`.
- Sans trade, Zorro n'écrit que l'en-tête du rapport : seules les premières colonnes sont
  remplies.
- Le tableau mensuel et l'analyse de portefeuille ne sont pas lus ; le fichier entier est
  conservé par `-archive`.
- `-train` et `-action` ne lisent pas de rapport : colonnes vides.

### Archivage des fichiers de Zorro (-archive)

`-archive <dossier>` (positionnel) conserve, pour chaque `-test`, `-train` ou `-action` placé
après lui, les fichiers que Zorro a écrits pendant le calcul. Sinon le Test suivant les écrase.

```bat
AutomateZorro.exe -archive Archives -results Essais.csv -test -period 240 -test
```

Chaque calcul reçoit un sous-dossier `AAAAMMJJ-HHMMSS_commande_script_actif_Pperiode`
(exemple : `20261216-151154_test_CA_Swing_SRD_AC_P60`) contenant :

- `contexte.txt` : date, commande, issue, script, actif, Period, sliders, compte, dossier de
  Zorro, version d'AutomateZorro et résultat chiffré ;
- les fichiers du dossier `Log` de Zorro dont le nom est celui du script, seul ou suivi de
  `.` ou `_` (`CA_Swing_SRD.txt`, `CA_Swing_SRD_pnl.csv`…), nouveaux ou modifiés (date ou
  taille) par rapport au relevé fait juste avant le lancement : un fichier laissé par le
  calcul précédent et non réécrit n'est pas repris (sur un disque FAT/exFAT, aux dates à
  2 s près, une réécriture à taille égale dans la même tranche de 2 s passerait inaperçue) ;
- pour `-train`, de même ceux du dossier `Data` (paramètres entraînés), préfixés `Data_` si
  leur nom existe déjà.

Pour `-action`, le filtre porte aussi sur le script affiché ; une action (Download,
Chart…) n'écrit pas forcément de fichier à ce nom : l'archive contient alors souvent
`contexte.txt` seul, sans avertissement. Le préfixe est large : un script `CA` reprend aussi
les fichiers `CA_…` d'un autre script, s'ils sont modifiés pendant le calcul (cas d'un autre
calcul lancé en parallèle).

Les dossiers `Log` et `Data` sont cherchés dans le dossier de l'exécutable de Zorro et dans
son parent (sur la VM, `Zorro64.exe` est dans `<Zorro>\Zorro64\` et écrit dans `<Zorro>\Log`). Un dossier relatif part du dossier courant.
Rien n'est supprimé ni écrasé : deux calculs dans la même seconde donnent un suffixe `-2`.
Aucun fichier mis à jour : avertissement et `contexte.txt` seul. Une copie impossible ou un
dossier impossible à créer donne un **simple avertissement** (décision du demandeur) : le
calcul garde son issue, son statut dans le CSV et le code de sortie. La colonne `Archive` du
CSV le signale : `<dossier> (incomplète)`, ou `ÉCHEC : <motif>` si le dossier n'a pas pu être
créé.
Ces fichiers restent sur la VM : ils ne doivent pas être versionnés dans le dépôt public.

### Seuils (-expect)

`-expect <condition> [, condition…]` vérifie le résultat du calcul qui précède (`-test`,
`-train` ou `-action`) :

```bat
AutomateZorro.exe -test 120 -expect PF>1, DD<50, Trades>=100
```

- Condition : indicateur, opérateur (`>`, `>=`, `<`, `<=`, `=`, `!=`), nombre. Décimales avec
  un **point** (`PF>1.2`) : la virgule sépare les conditions.
- Indicateurs : les colonnes du CSV de `-results`, avec ou sans unité (`DD` ou `DD_%`,
  `Profit`, `PF`, `SR`, `Trades`, `Commission`, `ROI`, `Sortino`, `Duree_s`…), majuscules
  indifférentes. Ils sont disponibles même sans `-results`.
- Une condition non respectée, une valeur absente (indicateur non lu, action « sans suivi »),
  ou l'absence de calcul avant `-expect` est un **échec** de `-expect`, traité par la
  politique d'erreur : code de sortie 1 (`continue`) ou 2 (`stop`). Pratique pour une tâche
  planifiée ou une intégration continue.
- Un calcul qui échoue avant d'avoir un résultat (Zorro occupé, Train refusé…) efface le
  résultat précédent : `-expect` ne juge jamais un calcul plus ancien.
- `-expect` juge le **dernier calcul**, même si d'autres commandes (`-slider`, `-status`,
  `-wait-idle`…) le séparent de lui : `-test -slider 1, 30 -expect PF>1` juge le Test fait
  avant le changement de slider.
- Sous PowerShell, placer `--%` (les `>` et `<` seraient sinon des redirections) ; en `.bat`,
  écrire `^>` et `^<`, ou mettre la condition entre guillemets : `"PF>1"`.

### Balayages (-sweep … -end-sweep)

`-sweep <réglage>, <valeurs…>` répète les commandes placées avant `-end-sweep` pour chaque
valeur, en insérant d'abord la commande de réglage :

```bat
AutomateZorro.exe -results Balayage.csv -sweep slider1, 10..50/10 -test 120 -end-sweep -slider 1, 30
```

devient `-slider 1, 10 -test 120 -slider 1, 20 -test 120 … -slider 1, 50 -test 120 -slider 1, 30`.

- Réglages : `period` (insère `-period v`), `slider1`, `slider2`, `slider3` (`-slider n, v`),
  `asset` (`-asset v`).
- Valeurs séparées par des virgules ; pour `period` et les sliders, une valeur peut être une
  plage d'entiers `a..b` (pas 1) ou `a..b/pas`. Pas de plage pour `asset`.
- Imbrication possible (produit des valeurs), 3 niveaux au plus ; 100 valeurs par balayage,
  2000 commandes au plus après développement.
- Tout est développé **avant** la validation : chaque valeur passe la validation de la
  commande de réglage (ex. `-sweep period, 0` ou `-sweep slider1, 40000` est refusé avant la
  première action ; une période absente de l'échelle de Zorro n'est vue qu'à l'exécution), et
  `-dry-run` affiche le plan complet, chaque ligne suivie de `[balayage slider1=20]`.
- Les options globales (`-dry-run`, `-config`…) sont interdites dans un bloc ; `-results`,
  `-archive`, `-expect`, `-on-error` y sont permis.
- Le réglage n'est **pas** rétabli à la fin : ajouter la commande voulue après `-end-sweep`.
- Utilisable dans un scénario ; le bloc peut s'étendre sur plusieurs lignes.

### Attente du repos (-wait-idle)

`-wait-idle [secondes]` attend que les boutons Test, Train et Trade affichent leur libellé de
repos (deux relevés de suite, toutes les 0,5 s). Délai : le paramètre, sinon `RunTimeout`.
Délai dépassé : échec, **rien n'est interrompu**. Utile en début de scénario, ou après une
action « lancée, sans suivi ».

### Lancement de Zorro (-launch)

`-launch <chemin de Zorro64.exe> [, secondes]` démarre Zorro s'il n'est pas ouvert, puis
attend sa fenêtre et son repos (60 s par défaut) :

```bat
AutomateZorro.exe -launch "C:\Zorro\Zorro64\Zorro64.exe" -select CA_Swing_SRD -test 120
```

- Seul `Zorro64.exe` est accepté : liste fixe, indépendante du réglage `-process` (l'outil
  ne pilote que Zorro64). Si `-process` vise un autre processus, `-launch` est refusé.
- Zorro est lancé **sans aucun paramètre** : jamais en mode Trade.
- Dossier de travail : celui de l'exe, ou son parent s'il est le seul à contenir `Strategy`
  (cas de la VM : `<Zorro>\Zorro64\Zorro64.exe`, qui travaille dans `<Zorro>`).
- Une instance de Zorro64 déjà ouverte, **quel que soit son dossier**, suffit : rien à faire
  (le PID est affiché ; il peut s'agir d'une autre installation que le chemin donné). Fenêtre absente dans le délai : échec (un dialogue de
  Zorro attend peut-être une réponse).
- Il n'y a volontairement pas de commande pour fermer Zorro.

## Session Trade (-trade, -stop)

> **Ordres potentiellement réels.** Spécification complète et décisions : docs/Trade.md.

```bat
AutomateZorro.exe -trade CA_AssetsCA_Verification, CA-Bourse
AutomateZorro.exe -stop garder
```

`-trade <script>, <broker> [, secondes]` :

- **Double clé** : Zorro doit afficher exactement ce script et ce broker (majuscules
  indifférentes, sans correspondance partielle) ; sinon, refus.
- **Droit** : sections `[Trade]` du `.ini` (docs/Configuration.md), restreint par
  `-trade-limit`, confronté au type de compte de la liste Account (type incertain = réel). Sans
  droit pour le script et le broker de la commande, **toute la ligne est refusée avant la
  première action** (code 3, y compris en `-dry-run`, qui affiche le droit calculé).
- Juste avant le clic, script, broker, actif et compte sont relus ; s'ils ont changé, refus.
- **Suivi du démarrage** (60 s par défaut) : succès quand la ligne `Trade: <script> …` est
  apparue et que la session tourne encore à la fin du suivi ; Zorro continue alors seul. Le
  message précise « première barre traitée » ou « en attente de la première barre » : Zorro
  attend la première barre (délai variable selon BarPeriod et l'ouverture du marché) avant d'exécuter le script. Une
  session terminée d'elle-même après cette ligne est aussi un succès ; terminée sans elle (script
  qui refuse le mode Trade), un échec.
- **Aucun dialogue n'est répondu** pendant le suivi : un dialogue, une ligne `Error`, ou un
  compte qui change font échouer `-trade`, **sans rien arrêter**.
- Messages de Zorro : seul leur **nombre** est écrit, plus les lignes `Error` et la ligne
  `Trade:` (les messages de connexion peuvent contenir des informations du compte).
- Pendant la session, le bouton Trade affiche « Stop » : Zorro est vu occupé, toute commande qui
  le modifie (`-select`, `-test`…), même lancée par une autre exécution, est refusée.
- **Un seul `-trade` par exécution**, jamais dans un balayage ; après lui, seules des commandes
  qui ne modifient pas Zorro (`-status`, `-wait`, `-wait-idle`…) et `-stop`. Permis dans un
  scénario : le journal indique alors le fichier et la ligne.
- `-archive` est permis, mais un dossier d'archives situé dans un dépôt git est refusé. Les
  archives d'une session Trade contiennent le journal `Log\<script>_demo.log` (ou `_real.log`) :
  **ne jamais les commiter**. `-results` n'a pas de ligne pour `-trade`.

`-stop garder|fermer [, secondes]` :

- N'agit que sur une session Trade (bouton Trade sur « Stop ») ; un Test ou un Train en cours
  est refusé ; sans session : « rien à faire ».
- Le paramètre est obligatoire, sans valeur par défaut.
- Dialogues reconnus par leur texte exact et leurs deux boutons Oui et Non (quelle que soit la
  langue de Windows), une seule fois et dans cet ordre : « Close open trades? » (posé par Zorro
  quand il a des trades réels, ordres en attente compris), puis « Stop trading? » (Oui). L'outil
  attend ensuite que le bouton revienne à « Trade » (60 s par défaut) et signale la déconnexion du
  broker (`Logout`).
- `garder` : aucun droit requis ; Non à « Close open trades? » : Zorro conserve les trades et les
  reprendra au prochain Trade ; un ordre en attente reste chez le broker selon sa validité.
- `fermer` (rétabli en 2.0.0-alpha.15, refusé de l'alpha.12 à l'alpha.14) : Oui à « Close open
  trades? ». **Peut envoyer des ordres réels** (annulation d'un ordre en attente, prouvée ; vente
  au marché d'une position exécutée, prouvée). Exige une section `[Trade]` avec
  **`Trade=Real`** sur le script et le broker relus, quel que soit le compte affiché. Résultat :
  « fermeture des trades demandée à Zorro … : vérifier chez le broker », jamais « fermé ». Sans
  question de Zorro : « aucune question de fermeture posée par Zorro (posée seulement avec des trades réels, d'après les essais 2a et 2b) : rien n'a été fermé ».
- Portée d'un Oui avec CA-Bourse : seulement les ordres envoyés par le pilote (jamais un ordre passé
  à la main sur le site) ; si Zorro demande l'annulation de tous les ordres, tous les ordres en
  attente du registre du pilote (compte principal de la connexion), chacun annulé sur son compte. `AllowOrderPlacement=0` n'empêche pas les
  annulations. Détails : `docs/Trade.md`.
- `-stop fermer` avec un ordre réel en attente : **validé par l'outil** (2.0.0-alpha.15, étape 2c) ; vente d'une position exécutée : **validée par l'outil** (2.0.0-alpha.16, essai A du 21/12/2026, vente au marché). Sous **PowerShell**, écrire
  `.\AutomateZorro.exe --% -stop fermer, 120` (ou utiliser cmd) : sans `--%`, PowerShell retire la
  virgule et la ligne est refusée à l'analyse, sans aucune action.
- Tout autre dialogue : **aucune réponse**, échec, le dialogue est laissé à l'humain.
- La clé `ErreursTolerees` s'applique aussi au suivi de `-trade` (lignes tolérées affichées).

## Liste Action (-action)

Choisir un élément de la liste Action de Zorro **lance** la commande correspondante (History,
Chart, Download, TradeTest, Compile to Exe, Edit Zorro.ini, Launch TWS, Launch Gateway…).

```bat
AutomateZorro.exe -action Download, 1800
```

- L'élément doit figurer dans la clé `ActionsAutorisees` de `[AutomateZorro]` (voir
  docs/Configuration.md) ; sans `.ini`, ou s'il n'y figure pas : refus. Ce contrôle est fait
  **avant la première action** de la ligne (code 3, rien n'est exécuté, y compris en
  `-dry-run`), puis refait sur le libellé réel de la liste juste avant la sélection.
- Mêmes garde-fous que les autres commandes (version validée, liste visible et active, Zorro
  au repos, nom exact, entrées `[..]` refusées).
- Zorro est ensuite suivi comme pour `-test` (délai : second paramètre, sinon `RunTimeout`) ;
  les lignes de messages sont journalisées. Une action qui ne montre ni calcul ni message en
  5 s (graphique, éditeur, action lente) est « lancée, sans suivi » : avertissement au journal,
  statut `LANCÉE SANS SUIVI` dans `-results`, code de sortie 0 (décision du demandeur).

## État en JSON (-status fichier.json)

`-status <fichier.json>` affiche l'état comme `-status` et l'écrit aussi en JSON (UTF-8 avec
BOM), pour un autre programme : `outil`, `date`, `processus`, `pid`, `fenetre`,
`versionZorro`, `versionValidee`, `broker`, `compte`, `typeCompte`, `script`, `actif`,
`action`, `period` et `slider1..3` (`position`, `minimum`, `maximum`, `valeur`, plus
`libelle` pour les sliders),
`boutonsActifs`, `auRepos`, `occupation`, `lignesMessages` (nombre seulement). Login et code
secret ne sont jamais lus ; le contenu de la fenêtre de messages n'est pas lu.

Un fichier existant est **remplacé** (c'est un instantané de l'état), contrairement à
`-results` et `-archive` qui n'effacent jamais rien.

## Fichiers de scénario (-scenario)

```bat
AutomateZorro.exe -scenario Essais\Comparaison.txt
```

```text
# Comparaison de deux périodes sur CA_Swing_SRD
-results Essais.csv -on-error continue
-select CA_Swing_SRD
-period 60 -test
-period 240 -test
```

- `-scenario` est remplacé, à sa place, par les commandes du fichier ; il peut être combiné
  avec d'autres commandes sur la ligne et utilisé plusieurs fois.
- Une ou plusieurs commandes par ligne ; une commande ne continue pas sur la ligne suivante.
  Lignes vides et lignes commençant par `#` ou `;` ignorées. Seuls les commentaires en
  **début de ligne** sont reconnus : dans `-wait 5  # pause`, « # pause » ferait partie du
  paramètre (et la commande serait refusée à la validation).
- Toute la séquence (ligne de commande et scénarios) est validée avant la première action ;
  les erreurs citent le fichier et la ligne. `-dry-run` indique l'origine de chaque action.
- UTF-8 (BOM facultatif), 1 Mo au plus ; chemin relatif au dossier courant. Un scénario ne
  peut pas en appeler un autre. `-config` y est interdit (le fichier désigné peut accorder
  des droits) : il se met sur la ligne de commande ; `-trade-limit`, qui ne fait que
  restreindre, reste permis. Pas de `--%` à prévoir : le fichier n'est pas réinterprété
  par PowerShell.

## Données sensibles

Aucun mot de passe ne doit figurer sur la ligne de commande, qui reste visible dans la
session (Gestionnaire des tâches, WMI, journal d'audit 4688, historique, fichiers .bat).
Les commandes déclarées sensibles ont leurs paramètres masqués partout : journal, `-dry-run`
et extraits affichés avec les erreurs. Les paramètres d'une commande inconnue sont aussi
masqués dans ces extraits, car une faute de frappe peut viser une commande sensible.

## Points restant à trancher

1. Paramètres nommés facultatifs (`timeout=10`) : pas prévus pour l'instant.
2. Sémantique fine de `ask` dans les scénarios non interactifs (actuellement = `stop`).

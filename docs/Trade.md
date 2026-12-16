# Spécification de -trade et -stop

> Statut : **spécification**, décisions du demandeur du 16/12/2026. Rien n'est encore
> implémenté. Quelques points dépendent d'observations à faire sur la VM (section
> « À observer ») ; ils seront complétés avant d'écrire le code.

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
  `fermer` les ferme.
- L'outil répond au dialogue de Zorro sur les positions ouvertes selon ce paramètre. Un dialogue
  dont le texte n'est pas celui attendu : **aucune réponse**, échec, le dialogue est laissé à
  l'humain.
- `-stop` n'agit que sur une **session Trade** (bouton Trade hors repos). Un Test ou un Train
  en cours est refusé : le libellé « Stop » du bouton Test ne signale pas une session Trade.
- Sans session Trade en cours : « rien à faire ».
- Droit nécessaire pour `fermer` : **en attente de décision** (point A ci-dessous).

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

## En attente de décision du demandeur

- **A. Droit pour `-stop fermer`** : fermer envoie de vrais ordres de clôture. Proposition :
  `-stop garder` toujours permis (il réduit le risque) ; `-stop fermer` exige le même droit
  `[Trade]` que `-trade`, sur le script, le broker et le compte relus.
- **B. Messages de Zorro pendant `-trade`** : les messages de connexion peuvent contenir le
  numéro de compte ou le solde. Faut-il les recopier dans la console et le journal, comme pour
  `-test`/`-train`, ou seulement leur nombre ?
- **C. `-trade` dans un scénario** : proposition, `-trade` réservé à la ligne de commande
  (comme `-config`), pour que la double clé reste visible.

## Validation progressive (décision 6)

1. Compte **Demo**, script qui ne passe aucun ordre : démarrage, suivi, `-stop garder`.
2. Compte **Demo**, script qui passe des ordres : `-stop garder`, puis `-stop fermer`.
3. Compte **réel** : uniquement sur décision explicite du demandeur, après les deux étapes
   précédentes.

## À observer sur la VM avant le code

1. Pendant une session Trade (clic manuel, compte Demo) : libellés et états des boutons, et
   la sortie de `-status` ; vérifier que le libellé du bouton Trade est bien reconnu comme
   « hors repos » (`-status` doit indiquer Zorro occupé).
2. Au clic sur Stop : texte exact du dialogue sur les positions ouvertes et de ses boutons.
3. Messages de Zorro au démarrage (connexion au broker), pour fixer le délai de suivi par
   défaut et reconnaître un échec de connexion.

## Décisions du demandeur (16/12/2026)

| Question | Décision |
|---|---|
| Durée et suivi | (b) suivi du démarrage pendant N secondes, puis Zorro continue seul |
| Script et broker répétés en paramètres | Oui |
| Commande -stop | Oui, avec un paramètre obligatoire `garder` ou `fermer` |
| Combinaisons | Pas dans un balayage, un seul -trade, rien qui modifie Zorro après |
| -archive avec -trade | Permis |
| Validation | Demo sans ordre, Demo avec ordres, réel sur décision explicite |

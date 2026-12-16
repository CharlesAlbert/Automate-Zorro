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
  ne correspondent pas exactement (majuscules indifférentes), ou s'ils sont vides ou
  illisibles, refus.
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
- Sans session Trade en cours : « rien à faire ».

## Combinaisons (décision 4 : proposition retenue)

- `-trade` est **interdit dans un balayage** (`-sweep … -end-sweep`), refus à l'analyse
  (code 3).
- **Un seul `-trade` par exécution** (scénarios compris), refus à l'analyse.
- Après `-trade`, seules des commandes qui ne modifient pas Zorro sont permises (`-status`,
  `-wait-idle`, `-expect`… et `-stop`) ; toute autre commande qui agit sur Zorro est refusée à
  l'analyse.
- `-archive` est **permis** avec `-trade` (décision 5). Les journaux du mode Trade peuvent
  contenir l'identifiant du compte broker : les archives restent sur la machine et ne sont
  **jamais commitées** (dépôt public).
- `-results` : aucune ligne pour `-trade` (pas de rapport de performance à ce stade) ; aucune
  ligne de type « Simulated account » ne va dans le CSV.

## Validation progressive (décision 6)

1. Compte **Demo**, script qui ne passe aucun ordre : démarrage, suivi, `-stop garder`.
2. Compte **Demo**, script qui passe des ordres : `-stop garder`, puis `-stop fermer`.
3. Compte **réel** : uniquement sur décision explicite du demandeur, après les deux étapes
   précédentes.

## À observer sur la VM avant le code

1. Pendant une session Trade (clic manuel, compte Demo) : libellés et états des boutons, et
   la sortie de `-status`.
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

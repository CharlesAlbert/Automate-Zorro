# Scripts Zorro d'essai

- `AZ_Essai.cpp` : script sans historique ni ordre pour essayer `-test`. Le compiler en DLL
  comme vos autres scripts Zorro64 (le lite-C `.c` ne tourne pas en 64 bits), dans le
  dossier `Strategy` de Zorro, puis :

  ```powershell
  .\AutomateZorro.exe --% -select AZ_Essai -test 60
  .\AutomateZorro.exe --% -select AZ_Essai -test 5
  ```

  Attendu : « Test terminé en ~10 s » et les trois lignes « AZ_Essai : … » ; avec `-test 5`,
  « toujours en cours après 5 s : calcul NON interrompu ».

- `AZ_Period.cpp` : script de contrôle de `-period`. Il ne fixe pas BarPeriod et affiche la
  valeur que Zorro a retenue. Le compiler en DLL dans `Strategy` comme `AZ_Essai.cpp`.
  D'abord l'étalon à la souris : régler 240, cliquer Test, la ligne doit dire 240 (sinon, le script n'est pas probant). Puis :

  ```powershell
  .\AutomateZorro.exe --% -select AZ_Period -period 240 -test 30 -period 60 -test 30
  ```

  Attendu : « AZ_Period : BarPeriod 240 » puis « AZ_Period : BarPeriod 60 ».

- `AZ_Phantom.cpp` : script d'essai de `-trade`/`-stop`, étape 2a de la validation
  (`docs/Validation-VM.md`). En mode Trade seulement, il ouvre **un trade fantôme**
  (`TR_PHANTOM`, jamais envoyé au broker) sur l'actif `FR0013227113` et le garde ouvert jusqu'au
  Stop. Il sert à observer le dialogue de Zorro sur les trades ouverts. Le compiler en DLL dans
  `Strategy` comme les autres. Garder en plus le plugin incapable de passer un ordre (pour
  CA-Bourse : `AllowOrderPlacement=0`) : **le compte Demo de Zorro n'est pas une protection**.
  Si Zorro recharge un trade **non fantôme**, ou si le trade ouvert n'est pas fantôme, le script
  s'arrête sans y toucher (« !!! … ») : arrêter l'essai et prévenir.

- `AZ_Ordre.cpp` : script d'essai de l'étape 2b. **Il passe un VRAI ordre à la banque** : un achat
  à cours limité de 10 SOI, environ 20 % sous le cours, en GTC, en séance seulement, sur le compte
  **CTO_CA** au comptant (deux commandes du pilote CA-Bourse). Il est
  verrouillé dans le dépôt (`ESSAI_AUTORISE 0` : aucun ordre). Pour l'essai, passer la valeur à 1
  **localement**, compiler, et ne jamais commiter cette modification. **Après l'essai, supprimer
  la DLL** (elle reste armée). Un témoin `Data\AZ_Ordre.envoye` interdit un second ordre, même
  après relance. Procédure complète :
  `docs/Validation-VM.md`, étape 2b.
- `AZ_Position.cpp` : script de l'essai A (`-stop fermer` sur une position exécutée). **Il ACHÈTE
  VRAIMENT des actions** : un achat limité ~1 % au-dessus du cours de SOI, ordre « jour », pour
  environ 750 € (entre 520 et 1000 €), en séance seulement, sur **CTO_CA** au comptant. La position
  reste ouverte jusqu'au Stop, où le pilote la vend au marché. Mêmes verrous qu'`AZ_Ordre`
  (`ESSAI_AUTORISE 0` dans le dépôt, témoin `Data\AZ_Position.envoye`, DLL à supprimer après
  l'essai). Procédure : `docs/Validation-VM.md`, « Essais B puis A ».

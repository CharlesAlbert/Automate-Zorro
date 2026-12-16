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

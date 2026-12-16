# Scripts Zorro d'essai

- `AZ_Essai.c` : script sans historique ni ordre pour essayer `-test`. Le copier dans le
  dossier `Strategy` de Zorro, puis :

  ```powershell
  .\AutomateZorro.exe --% -select AZ_Essai -test 60
  .\AutomateZorro.exe --% -select AZ_Essai -test 5
  ```

  Attendu : « Test terminé en ~10 s » et les trois lignes « AZ_Essai : … » ; avec `-test 5`,
  « toujours en cours après 5 s : calcul NON interrompu ».

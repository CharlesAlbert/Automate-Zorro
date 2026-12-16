# Outils de diagnostic PowerShell (hérités de V1.1)

Ces scripts viennent de `Zorro-Automate-V1.1.zip` (développeur initial). Ils restent
utilisables pendant la transition vers `AutomateZorro.exe`, qui les remplace
(`AutomateZorro.exe -inspect`). Le README d'origine est conservé dans `README-V1.1.txt`.

| Script | Rôle | État |
|---|---|---|
| `Diagnostics/Inspect-Zorro.ps1` | Inventaire UI Automation | Testé le 15/12/2026 ; **corrigé le 16/12/2026** (fuite du Login) |
| `Diagnostics/Inspect-Zorro-Native.ps1` | Inventaire Win32 natif | Jamais exécuté sur la VM |

Exécution (Windows PowerShell 5.1, Zorro64 ouvert dans la même session) :

```bat
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Diagnostics\Inspect-Zorro.ps1
```

## Corrections du 16/12/2026

1. **`Inspect-Zorro.ps1` : le contenu du champ Login (ID 1000) était exporté** dans le
   CSV, le JSON et la console, via la propriété UI Automation `Name`. Le `Name` est
   désormais masqué (`<masqué>`) avant la construction de toute sortie pour :
   - les IDs 1000 et 1001, toujours ;
   - toute autre zone de saisie, sauf la liste blanche 1054, 1044, 1048, 1051
     (valeurs de Period et Slider1-3).
2. **`Inspect-Zorro-Native.ps1` : ajout du BOM UTF-8.** Sans BOM, Windows PowerShell 5.1
   lit le fichier comme ANSI et déforme les accents des messages.

## À faire de votre côté

Le rapport `Zorro64-UIA-20261215-203617.zip` contient toujours le Login en clair : le
supprimer ou le nettoyer, et ne pas le transmettre tel quel. Il n'est pas dans ce dépôt
(public), et ne doit pas y être ajouté.

ZORRO-AUTOMATE V1 - PREMIER OUTIL DE DIAGNOSTIC

But
---
Inspecter, en lecture seule, l'arborescence UI Automation de la fenêtre principale
Zorro64. Le script ne clique pas, ne saisit rien et ne modifie aucun paramètre.

Cible prévue
------------
- VM Windows 10
- Windows PowerShell 5.1 (powershell.exe)
- Zorro64.exe déjà démarré dans la session interactive

Exécution
---------
Depuis PowerShell, dans le répertoire du projet :

  powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Diagnostics\Inspect-Zorro.ps1

Si plusieurs instances de Zorro64 sont ouvertes :

  powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Diagnostics\Inspect-Zorro.ps1 -ProcessId 1234

La détection énumère les fenêtres Win32 visibles (EnumWindows) et ne dépend plus
de la propriété MainWindowHandle de Get-Process. Par défaut, elle cherche un
processus nommé Zorro64 ou un titre contenant Zorro64. Pour une autre fenêtre :

  powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Diagnostics\Inspect-Zorro.ps1 -WindowTitlePattern '*Zorro*'

Par défaut, les fichiers sont créés dans le dossier Logs situé à la racine du
projet (calcul du chemin après l'évaluation du bloc param, compatible avec
Windows PowerShell 5.1).
- CSV : inventaire tabulaire
- JSON : inventaire complet avec chemin hiérarchique et avertissements
- TXT : résumé de l'exécution

Le répertoire de sortie peut être modifié :

  powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Diagnostics\Inspect-Zorro.ps1 -OutputDirectory 'C:\Temp\Zorro-Inspect'

Remarques
---------
1. L'inspection dépend de ce que Zorro64 expose au fournisseur Windows UI Automation.
   Certains contrôles Win32 anciens peuvent exposer peu d'informations.
2. Si un contrôle visible sur la capture n'apparaît pas dans l'inventaire, il faudra
   examiner l'arbre Raw View ou utiliser une stratégie d'interaction complémentaire.
3. Les propriétés de saisie (login, code secret, etc.) ne sont pas lues ni exportées.
4. Ce premier livrable ne réalise aucune action graphique.

Correctif 3 - rapport final / PowerShell 5.1
-------------------------------------------
Les collections .NET List[object] et List[string] sont maintenant converties
explicitement avec ToArray() avant la construction du rapport JSON. Cette
modification évite une exception ArgumentException du binder dynamique de
Windows PowerShell 5.1 lors de l'utilisation de @() dans la hashtable du rapport.

V1.1 ADDITION
-------------
Diagnostics\Inspect-Zorro-Native.ps1 adds a read-only native Win32 inspection
pass based on the control IDs/classes observed in the supplied Zorro64 UIA
inventory. The original Inspect-Zorro.ps1 is retained unchanged as the UIA
inventory tool.

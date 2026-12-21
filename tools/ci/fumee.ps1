# Tests de fumée d'AutomateZorro (sans Zorro), communs à build.yml et release.yml.
# À lancer depuis la racine du dépôt, après la compilation Release x64 :
#   pwsh -File tools/ci/fumee.ps1
# Ils vérifient sur l'exe réel les codes de sortie et les garde-fous (refus d'avance de
# DemoNonFiable, -trade sans section refusé, Trade=Real requis, .ini invalide → 5…).
$ErrorActionPreference = 'Stop'
if (-not $env:RUNNER_TEMP) { $env:RUNNER_TEMP = [IO.Path]::GetTempPath() }

Write-Host '== Tests de fumée (sans Zorro) =='
& {
    $exe = 'bin\x64\Release\AutomateZorro.exe'
    function Expect([int]$code, [string]$line) {
      $p = Start-Process -FilePath $exe -ArgumentList $line -NoNewWindow -Wait -PassThru
      if ($p.ExitCode -ne $code) { throw "« $line » : code $($p.ExitCode), attendu $code" }
      Write-Host "OK ($code) : $line"
    }
    Expect 0 '-version'
    Expect 0 '-help on-error'
    Expect 0 '-dry-run -wait 1 -find -inspect'
    Expect 3 '-wiat 1'
    Expect 3 '-wait "1'
    Expect 2 '-process AucunProcessus -find -version'
    Expect 1 '-on-error continue -process AucunProcessus -find -version'
    Expect 0 '-dry-run -select Workshop4 -asset EUR/USD -slider 1, 50'
    Expect 3 '-select "[New Script]"'
    Expect 0 '-dry-run -broker CA-Bourse -select Workshop4'
    Expect 3 '-broker "[x]"'
    Expect 3 '-trade Essai, CA-Bourse -broker CA-Bourse'
    Expect 3 '-slider 4, 10'
    Expect 3 '-slider 1, 2.5'
    Expect 2 '-process AucunProcessus -select Workshop4'
    Expect 0 '-dry-run -period 60 -period-scale'
    Expect 3 '-period abc'
    Expect 3 '-period 0'
    Expect 0 '-dry-run -test 600 -train'
    Expect 3 '-test 0'
    Expect 3 '-train abc'
    Expect 2 '-process AucunProcessus -test'
    Expect 0 '-dry-run -results essais.csv -test'
    Expect 3 '-dry-run -wait 0 -action History'
    Expect 3 '-results essais.txt'
    Expect 0 '-dry-run -archive Archives -test'
    Expect 0 '-dry-run -sweep slider1, 10..30/10 -test -end-sweep'
    Expect 0 '-dry-run -sweep period, 60, 240 -sweep asset, AC, BNP -test -end-sweep -end-sweep'
    Expect 3 '-dry-run -sweep period, 0 -test -end-sweep'
    Expect 3 '-sweep period, 60 -test'
    Expect 3 '-test -end-sweep'
    Expect 0 '-dry-run -test -expect PF>1, DD<=50'
    Expect 3 '-expect PF'
    Expect 3 '-expect PF>abc'
    Expect 0 '-dry-run -wait-idle 30'
    Expect 3 '-wait-idle 0'
    Expect 0 '-dry-run -account Demo'
    Expect 3 '-account "[x]"'
    Expect 0 '-dry-run -launch C:\Zorro\Zorro64.exe, 30'
    Expect 3 '-launch C:\Zorro\Zorro64.txt'
    Expect 3 '-launch C:\Windows\System32\cmd.exe'
    Expect 2 '-process AucunProcessus -status etat.json'
    Expect 3 '-status etat.txt'
    Expect 3 '-archive "a*b"'
    Expect 3 '-action "[Autre]"'
    Expect 3 '-action History, 0'
    Expect 3 '-trade Essai'
    Expect 3 '-dry-run -trade Essai, CA-Bourse'
    Expect 3 '-trade Essai, CA-Bourse, 0'
    Expect 3 '-stop oui'
    Expect 0 '-dry-run -stop fermer'
    Expect 3 '-dry-run -stop fermer, 0'
    Expect 3 '-stop'
    Expect 0 '-dry-run -stop garder'
    Expect 2 '-process AucunProcessus -stop garder'
    Expect 3 '-trade Essai, CA-Bourse -select Autre'
    Expect 3 '-trade Essai, CA-Bourse -stop garder -trade Essai, CA-Bourse'
    Expect 3 '-sweep period, 60, 240 -trade Essai, CA-Bourse -end-sweep'
}

Write-Host '== Tests de fumée (configuration .ini) =='
& {
    $exe = (Resolve-Path 'bin\x64\Release\AutomateZorro.exe').Path
    $dir = Join-Path $env:RUNNER_TEMP 'strategie'
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    function Run([int]$code, [string]$line, [string]$mustContain) {
      $out = Join-Path $env:RUNNER_TEMP 'sortie.txt'
      $err = Join-Path $env:RUNNER_TEMP 'erreurs.txt'
      $p = Start-Process -FilePath $exe -ArgumentList $line -WorkingDirectory $dir -NoNewWindow -Wait -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
      $text = (Get-Content -Raw -Encoding UTF8 $out) + (Get-Content -Raw -Encoding UTF8 $err)
      if ($p.ExitCode -ne $code) { throw "« $line » : code $($p.ExitCode), attendu $code`n$text" }
      if ($mustContain -and -not $text.Contains($mustContain)) { throw "« $line » : « $mustContain » absent de la sortie`n$text" }
      Write-Host "OK ($code) : $line"
    }
    # Sans fichier : exécution normale, ordres refusés.
    Run 0 '-dry-run -version' 'aucun fichier'
    # -version donne le compilateur (VS 2022 en CI : MSVC 19.4x).
    Run 0 '-version' '(MSVC 19.'
    # Fichier valide, nommé d'après l'exécutable, lu dans le dossier courant.
    Set-Content -Encoding UTF8 -Path (Join-Path $dir 'AutomateZorro.ini') -Value "[AutomateZorro]`r`nProcess=Zorro64`r`n[Trade]`r`nTrade=Demo`r`nScript=Essai"
    Run 0 '-dry-run -version' 'Trade=Demo'
    # -trade : droit connu d'avance sur les valeurs de la ligne de commande.
    Run 0 '-dry-run -trade Essai, CA-Bourse -wait 0 -stop garder' 'Trade=Demo'
    Run 3 '-dry-run -trade Autre, CA-Bourse' 'aucune section [Trade]'
    Run 3 '-dry-run -trade-limit non -trade Essai, CA-Bourse' 'restreint'
    # DemoNonFiable : Trade=Demo refusé d'avance (compte de Zorro non lu) ; Trade=Real passe.
    Set-Content -Encoding UTF8 -Path (Join-Path $dir 'AutomateZorro.ini') -Value "[AutomateZorro]`r`nDemoNonFiable=CA-Bourse`r`n[Trade]`r`nTrade=Demo`r`nScript=Essai"
    Run 3 '-dry-run -trade Essai, CA-Bourse' 'compte de Zorro non lu'
    Run 0 '-dry-run -trade Essai, ITF' 'Trade=Demo'
    Set-Content -Encoding UTF8 -Path (Join-Path $dir 'AutomateZorro.ini') -Value "[AutomateZorro]`r`nDemoNonFiable=CA-Bourse`r`n[Trade]`r`nTrade=Real`r`nScript=Essai"
    Run 0 '-dry-run -trade Essai, CA-Bourse' 'Trade=Real'
    Set-Content -Encoding UTF8 -Path (Join-Path $dir 'AutomateZorro.ini') -Value "[AutomateZorro]`r`nDemoNonFiable="
    Run 5 '-version' ''
    # Fichier invalide : rien n'est exécuté.
    Set-Content -Encoding UTF8 -Path (Join-Path $dir 'AutomateZorro.ini') -Value "[Trade]`r`nTrade=Peut-etre"
    Run 5 '-version' ''
    # -config vers un fichier absent : refus.
    Run 5 '-config absent.ini -version' ''
    # Scénario : commandes du fichier insérées à leur place, validées avant tout.
    Remove-Item (Join-Path $dir 'AutomateZorro.ini')
    Set-Content -Encoding UTF8 -Path (Join-Path $dir 'essai.txt') -Value "# essai`r`n-wait 0`r`n-select Workshop4 -test 600"
    Run 0 '-dry-run -scenario essai.txt -version' 'essai.txt ligne 3'
    Set-Content -Encoding UTF8 -Path (Join-Path $dir 'faux.txt') -Value "-wait 0`r`n-wiat 1"
    Run 3 '-scenario faux.txt' 'faux.txt ligne 2'
    Run 3 '-scenario absent.txt' 'introuvable'
}

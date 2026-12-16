[CmdletBinding()]
param(
    [int]$ProcessId = 0,
    [string]$ProcessName = 'Zorro64',
    [string]$WindowTitlePattern = '*Zorro64*',
    [string]$OutputDirectory = '',
    [ValidateRange(1, 40)]
    [int]$MaxDepth = 15,
    [ValidateRange(10, 10000)]
    [int]$MaxElements = 2000
)

# Zorro-Automate - UI Automation inventory
# Compatible cible : Windows PowerShell 5.1 / Windows 10.
# Ce script est strictement en lecture : il ne clique et ne modifie aucun contrôle.

$ErrorActionPreference = 'Stop'

# Ne pas calculer ce chemin dans la valeur par défaut du bloc param :
# les variables automatiques de chemin du script ne sont pas garanties
# à ce stade de l'évaluation des paramètres.
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $scriptDirectory = $PSScriptRoot
    if ([string]::IsNullOrWhiteSpace($scriptDirectory)) {
        $scriptPath = $PSCommandPath
        if ([string]::IsNullOrWhiteSpace($scriptPath)) {
            throw 'Impossible de déterminer le répertoire du script pour créer le dossier Logs.'
        }
        $scriptDirectory = Split-Path -Parent $scriptPath
    }
    $OutputDirectory = Join-Path -Path $scriptDirectory -ChildPath '..\Logs'
}

try {
    $OutputDirectory = [System.IO.Path]::GetFullPath($OutputDirectory)
}
catch {
    throw "Répertoire de sortie invalide '$OutputDirectory'. Détail : $($_.Exception.Message)"
}

function Get-SafeText {
    param([object]$Value)
    if ($null -eq $Value) { return '' }
    try { return [string]$Value } catch { return '' }
}

function Get-PatternNames {
    param([System.Windows.Automation.AutomationElement]$Element)

    try {
        $patterns = $Element.GetSupportedPatterns()
        if ($null -eq $patterns -or $patterns.Count -eq 0) { return '' }

        $names = foreach ($pattern in $patterns) {
            try {
                $name = [string]$pattern.ProgrammaticName
                if ($name) { $name -replace 'Identifiers\.Pattern$', '' }
            }
            catch { }
        }
        return (($names | Where-Object { $_ } | Sort-Object -Unique) -join ';')
    }
    catch {
        return ''
    }
}

# Charger les API UI Automation du .NET Framework présentes sur Windows.
try {
    Add-Type -AssemblyName UIAutomationClient
    Add-Type -AssemblyName UIAutomationTypes
}
catch {
    throw "Impossible de charger UI Automation. Exécuter ce script dans Windows PowerShell 5.1 sur la VM Windows 10. Détail : $($_.Exception.Message)"
}

# Énumérer les fenêtres Win32 visibles plutôt que de dépendre de
# Process.MainWindowHandle, qui peut rester nul pour certaines applications.
# Le titre de la fenêtre sert de deuxième critère si le nom du processus diffère.
if (-not ('ZorroAutomateNativeWindow' -as [type])) {
    $nativeWindowSource = @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

public sealed class ZorroAutomateWindowInfo
{
    public IntPtr Handle { get; set; }
    public int ProcessId { get; set; }
    public string Title { get; set; }
    public string ClassName { get; set; }
}

public static class ZorroAutomateNativeWindow
{
    private delegate bool EnumWindowsProc(IntPtr hWnd, IntPtr lParam);

    [DllImport("user32.dll")]
    private static extern bool EnumWindows(EnumWindowsProc callback, IntPtr lParam);

    [DllImport("user32.dll")]
    private static extern bool IsWindowVisible(IntPtr hWnd);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetWindowTextLength(IntPtr hWnd);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetWindowText(IntPtr hWnd, StringBuilder text, int maxCount);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetClassName(IntPtr hWnd, StringBuilder className, int maxCount);

    [DllImport("user32.dll")]
    private static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint processId);

    public static List<ZorroAutomateWindowInfo> GetVisibleTopLevelWindows()
    {
        var result = new List<ZorroAutomateWindowInfo>();
        EnumWindows(delegate(IntPtr hWnd, IntPtr lParam)
        {
            if (!IsWindowVisible(hWnd)) return true;

            uint pid;
            GetWindowThreadProcessId(hWnd, out pid);
            if (pid == 0) return true;

            int length = GetWindowTextLength(hWnd);
            var title = new StringBuilder(Math.Max(length + 1, 256));
            GetWindowText(hWnd, title, title.Capacity);

            var className = new StringBuilder(256);
            GetClassName(hWnd, className, className.Capacity);

            result.Add(new ZorroAutomateWindowInfo {
                Handle = hWnd,
                ProcessId = unchecked((int)pid),
                Title = title.ToString(),
                ClassName = className.ToString()
            });
            return true;
        }, IntPtr.Zero);
        return result;
    }
}
'@
    try {
        Add-Type -TypeDefinition $nativeWindowSource -Language CSharp -ErrorAction Stop
    }
    catch {
        throw "Impossible d'initialiser l'énumération des fenêtres Windows. Détail : $($_.Exception.Message)"
    }
}

$visibleWindows = @([ZorroAutomateNativeWindow]::GetVisibleTopLevelWindows())
$windowCandidates = foreach ($window in $visibleWindows) {
    try { $process = Get-Process -Id $window.ProcessId -ErrorAction Stop }
    catch { continue }

    $processMatches = ($process.ProcessName -ieq $ProcessName)
    $titleMatches = (-not [string]::IsNullOrWhiteSpace($window.Title) -and
                     $window.Title -like $WindowTitlePattern)

    if ($ProcessId -gt 0) {
        if ($window.ProcessId -eq $ProcessId) {
            [PSCustomObject]@{
                Handle = $window.Handle
                ProcessId = $window.ProcessId
                ProcessName = $process.ProcessName
                Title = $window.Title
                ClassName = $window.ClassName
                ProcessMatch = $processMatches
                TitleMatch = $titleMatches
            }
        }
    }
    elseif ($processMatches -or $titleMatches) {
        [PSCustomObject]@{
            Handle = $window.Handle
            ProcessId = $window.ProcessId
            ProcessName = $process.ProcessName
            Title = $window.Title
            ClassName = $window.ClassName
            ProcessMatch = $processMatches
            TitleMatch = $titleMatches
        }
    }
}
$windowCandidates = @($windowCandidates)

if ($windowCandidates.Count -eq 0) {
    $zorroProcesses = @(Get-Process -ErrorAction SilentlyContinue |
        Where-Object { $_.ProcessName -match 'Zorro' } |
        ForEach-Object { "PID=$($_.Id) | Process=$($_.ProcessName) | MainWindowHandle=$($_.MainWindowHandle) | MainWindowTitle='$($_.MainWindowTitle)'" })
    $zorroWindows = @($visibleWindows | Where-Object {
        $_.Title -match 'Zorro'
    } | ForEach-Object {
        "PID=$($_.ProcessId) | HWND=$($_.Handle) | Classe='$($_.ClassName)' | Titre='$($_.Title)'"
    })

    $diagnostic = @(
        "Aucune fenêtre visible ne correspond au processus '$ProcessName' ni au titre '$WindowTitlePattern'."
        "Processus dont le nom contient 'Zorro' :"
        $(if ($zorroProcesses.Count) { $zorroProcesses } else { '  Aucun.' })
        "Fenêtres visibles dont le titre contient 'Zorro' :"
        $(if ($zorroWindows.Count) { $zorroWindows } else { '  Aucune.' })
        'Vérifier que Zorro64 est ouvert dans la même session Windows interactive.'
    ) -join [Environment]::NewLine
    throw $diagnostic
}

# Favoriser les fenêtres dont le titre correspond explicitement au motif demandé.
$titleCandidates = @($windowCandidates | Where-Object { $_.TitleMatch })
if ($titleCandidates.Count -gt 0) { $windowCandidates = $titleCandidates }

if ($windowCandidates.Count -gt 1) {
    $details = ($windowCandidates | ForEach-Object {
        "PID=$($_.ProcessId) | Process=$($_.ProcessName) | HWND=$($_.Handle) | Classe='$($_.ClassName)' | Titre='$($_.Title)'"
    }) -join [Environment]::NewLine
    throw "Plusieurs fenêtres candidates ont été trouvées. Relancer avec -ProcessId. $([Environment]::NewLine)$details"
}

$targetWindow = $windowCandidates[0]
try { $targetProcess = Get-Process -Id $targetWindow.ProcessId -ErrorAction Stop }
catch { throw "Le processus $($targetWindow.ProcessId) a disparu pendant l'inspection." }
$mainWindowHandle = $targetWindow.Handle
$mainWindowTitle = [string]$targetWindow.Title

try {
    $root = [System.Windows.Automation.AutomationElement]::FromHandle($mainWindowHandle)
}
catch {
    throw "UI Automation n'a pas pu ouvrir la fenêtre Zorro64 (PID $($targetProcess.Id)). Détail : $($_.Exception.Message)"
}
if ($null -eq $root) { throw 'UI Automation a retourné un élément racine vide.' }

$script:Rows = New-Object System.Collections.Generic.List[object]
$script:Warnings = New-Object System.Collections.Generic.List[string]
$script:Truncated = $false
$walker = [System.Windows.Automation.TreeWalker]::ControlViewWalker

function Visit-Control {
    param(
        [System.Windows.Automation.AutomationElement]$Element,
        [int]$Depth,
        [string]$ParentPath
    )

    if ($script:Rows.Count -ge $MaxElements) {
        $script:Truncated = $true
        return
    }

    $current = $null
    try { $current = $Element.Current }
    catch {
        [void]$script:Warnings.Add("Élément inaccessible à la profondeur $Depth : $($_.Exception.Message)")
        return
    }

    $controlType = ''
    $name = ''
    $automationId = ''
    $className = ''
    $frameworkId = ''
    $isEnabled = $null
    $isOffscreen = $null
    $nativeHandle = ''
    $x = $null; $y = $null; $width = $null; $height = $null

    try { $controlType = [string]$current.ControlType.ProgrammaticName } catch { }
    try { $name = [string]$current.Name } catch { }
    try { $automationId = [string]$current.AutomationId } catch { }
    try { $className = [string]$current.ClassName } catch { }
    try { $frameworkId = [string]$current.FrameworkId } catch { }
    try { $isEnabled = [bool]$current.IsEnabled } catch { }
    try { $isOffscreen = [bool]$current.IsOffscreen } catch { }
    try { $nativeHandle = [string]$current.NativeWindowHandle } catch { }
    try {
        $bounds = $current.BoundingRectangle
        $x = [math]::Round($bounds.X, 1)
        $y = [math]::Round($bounds.Y, 1)
        $width = [math]::Round($bounds.Width, 1)
        $height = [math]::Round($bounds.Height, 1)
    }
    catch { }

    # Confidentialité : masquer le Name AVANT de construire le libellé, le chemin,
    # les lignes CSV/JSON, la sortie console et les éventuels avertissements.
    # Pour une zone de saisie Win32, UI Automation peut exposer le contenu dans Name :
    # c'est ainsi que le Login (ID 1000) a fuité dans le rapport du 15/12/2026.
    # Règle : IDs 1000/1001 toujours masqués ; autres zones de saisie masquées
    # sauf liste blanche explicite (valeurs numériques Period et Slider1-3).
    $credentialIds = @('1000', '1001')
    $editWhitelist = @('1054', '1044', '1048', '1051')
    $isEditControl = ($controlType -eq 'ControlType.Edit' -or $className -eq 'Edit' -or $className -like 'RichEdit*')
    if (($credentialIds -contains $automationId) -or ($isEditControl -and ($editWhitelist -notcontains $automationId))) {
        if ($name) { $name = '<masqué>' }
    }

    $label = if ($name) { "$controlType [$name]" } else { $controlType }
    $path = if ($ParentPath) { "$ParentPath > $label" } else { $label }
    $patterns = Get-PatternNames -Element $Element

    [void]$script:Rows.Add([PSCustomObject]@{
        Index             = $script:Rows.Count + 1
        Depth             = $Depth
        ControlType       = $controlType
        Name              = $name
        AutomationId      = $automationId
        ClassName         = $className
        FrameworkId       = $frameworkId
        IsEnabled         = $isEnabled
        IsOffscreen       = $isOffscreen
        NativeWindowHandle= $nativeHandle
        X                 = $x
        Y                 = $y
        Width             = $width
        Height            = $height
        Patterns          = $patterns
        ParentPath        = $ParentPath
        Path              = $path
    })

    if ($Depth -ge $MaxDepth -or $script:Rows.Count -ge $MaxElements) {
        if ($script:Rows.Count -ge $MaxElements) { $script:Truncated = $true }
        return
    }

    try { $child = $walker.GetFirstChild($Element) }
    catch {
        [void]$script:Warnings.Add("Lecture des enfants impossible pour '$path' : $($_.Exception.Message)")
        return
    }

    while ($null -ne $child -and $script:Rows.Count -lt $MaxElements) {
        # Obtenir le frère avant la récursion : le fournisseur UIA peut actualiser son arbre.
        try { $nextSibling = $walker.GetNextSibling($child) }
        catch { $nextSibling = $null }

        Visit-Control -Element $child -Depth ($Depth + 1) -ParentPath $path
        $child = $nextSibling
    }

    if ($script:Rows.Count -ge $MaxElements) { $script:Truncated = $true }
}

Visit-Control -Element $root -Depth 0 -ParentPath ''

if (-not (Test-Path -LiteralPath $OutputDirectory)) {
    New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null
}

$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$baseName = "Zorro64-UIA-$stamp"
$csvPath = Join-Path $OutputDirectory "$baseName.csv"
$jsonPath = Join-Path $OutputDirectory "$baseName.json"
$reportPath = Join-Path $OutputDirectory "$baseName.txt"

# Convertir explicitement les listes génériques en tableaux .NET.
# Évite un défaut du binder dynamique de Windows PowerShell 5.1 rencontré
# lors de l'évaluation de @($script:Rows) / @($script:Warnings) dans une hashtable.
$rowsArray = $script:Rows.ToArray()
$warningsArray = $script:Warnings.ToArray()

$rowsArray | Export-Csv -LiteralPath $csvPath -NoTypeInformation -Encoding UTF8

$report = [PSCustomObject]@{
    CapturedAt       = (Get-Date).ToString('o')
    ProcessName      = $targetProcess.ProcessName
    ProcessId        = $targetProcess.Id
    MainWindowTitle  = $mainWindowTitle
    MainWindowHandle = [string]$mainWindowHandle
    WindowClass      = [string]$targetWindow.ClassName
    WindowTitlePattern = $WindowTitlePattern
    ElementCount     = $rowsArray.Length
    MaxDepth         = $MaxDepth
    MaxElements      = $MaxElements
    Truncated        = $script:Truncated
    Elements         = $rowsArray
    Warnings         = $warningsArray
}

$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $jsonPath -Encoding UTF8
@(
    'ZORRO-AUTOMATE - INVENTAIRE UI AUTOMATION'
    "Date              : $($report.CapturedAt)"
    "Processus         : $($report.ProcessName) (PID $($report.ProcessId))"
    "Fenêtre           : $($report.MainWindowTitle)"
    "Handle            : $($report.MainWindowHandle)"
    "Éléments recensés : $($report.ElementCount)"
    "Inventaire tronqué: $($report.Truncated)"
    "Avertissements    : $($report.Warnings.Count)"
    ''
    'Fichiers produits :'
    "CSV  : $csvPath"
    "JSON : $jsonPath"
) | Set-Content -LiteralPath $reportPath -Encoding UTF8

Write-Host ''
Write-Host 'Inventaire UI Automation terminé.' -ForegroundColor Green
Write-Host "Fenêtre : $mainWindowTitle"
Write-Host "Processus : $($targetProcess.ProcessName) (PID $($targetProcess.Id)) | HWND : $mainWindowHandle"
Write-Host "Éléments : $($script:Rows.Count)"
Write-Host "CSV  : $csvPath"
Write-Host "JSON : $jsonPath"
Write-Host "Rapport : $reportPath"
if ($script:Truncated) {
    Write-Warning "Inventaire limité à $MaxElements éléments. Relancer avec -MaxElements pour augmenter la limite."
}
if ($script:Warnings.Count -gt 0) {
    Write-Warning "$($script:Warnings.Count) avertissement(s) pendant l'inspection. Voir le JSON."
}

Write-Host ''
$script:Rows |
    Select-Object Index, Depth, ControlType, Name, AutomationId, ClassName, IsEnabled, Patterns |
    Format-Table -AutoSize

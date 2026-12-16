[CmdletBinding()]
param(
    [string]$ProcessName = 'Zorro64',
    [int]$ProcessId = 0,
    [string]$OutputDirectory = '',
    [int]$MaxComboItems = 250
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

# Resolve paths only after param binding (Windows PowerShell 5.1 compatible).
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $scriptRoot = $PSScriptRoot
    if ([string]::IsNullOrWhiteSpace($scriptRoot)) {
        $scriptRoot = Split-Path -Parent $PSCommandPath
    }
    $OutputDirectory = Join-Path (Split-Path -Parent $scriptRoot) 'Logs'
}

if (-not ('ZorroAutomate.Native' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Text;
using System.Runtime.InteropServices;

namespace ZorroAutomate {
    public static class Native {
        public delegate bool EnumWindowsProc(IntPtr hWnd, IntPtr lParam);

        [StructLayout(LayoutKind.Sequential)]
        public struct RECT {
            public int Left;
            public int Top;
            public int Right;
            public int Bottom;
        }

        [DllImport("user32.dll", SetLastError=true)]
        public static extern bool EnumWindows(EnumWindowsProc callback, IntPtr lParam);

        [DllImport("user32.dll", SetLastError=true)]
        public static extern bool EnumChildWindows(IntPtr hWndParent, EnumWindowsProc callback, IntPtr lParam);

        [DllImport("user32.dll", SetLastError=true)]
        public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint processId);

        [DllImport("user32.dll")]
        [return: MarshalAs(UnmanagedType.Bool)]
        public static extern bool IsWindowVisible(IntPtr hWnd);

        [DllImport("user32.dll")]
        [return: MarshalAs(UnmanagedType.Bool)]
        public static extern bool IsWindowEnabled(IntPtr hWnd);

        [DllImport("user32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
        public static extern int GetWindowText(IntPtr hWnd, StringBuilder text, int maxCount);

        [DllImport("user32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
        public static extern int GetClassName(IntPtr hWnd, StringBuilder className, int maxCount);

        [DllImport("user32.dll", SetLastError=true)]
        [return: MarshalAs(UnmanagedType.Bool)]
        public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);

        [DllImport("user32.dll", SetLastError=true)]
        public static extern int GetDlgCtrlID(IntPtr hWnd);

        [DllImport("user32.dll", EntryPoint="SendMessageW", SetLastError=true)]
        public static extern IntPtr SendMessageIntPtr(IntPtr hWnd, UInt32 msg, IntPtr wParam, IntPtr lParam);

        [DllImport("user32.dll", EntryPoint="SendMessageW", CharSet=CharSet.Unicode, SetLastError=true)]
        public static extern IntPtr SendMessageString(IntPtr hWnd, UInt32 msg, IntPtr wParam, StringBuilder lParam);

        public static string ReadWindowText(IntPtr hWnd) {
            StringBuilder sb = new StringBuilder(4096);
            GetWindowText(hWnd, sb, sb.Capacity);
            return sb.ToString();
        }

        public static string ReadClassName(IntPtr hWnd) {
            StringBuilder sb = new StringBuilder(256);
            GetClassName(hWnd, sb, sb.Capacity);
            return sb.ToString();
        }

        public static string ReadListItem(IntPtr hWnd, UInt32 getTextMessage, int index, int length) {
            StringBuilder sb = new StringBuilder(Math.Max(2, length + 2));
            SendMessageString(hWnd, getTextMessage, new IntPtr(index), sb);
            return sb.ToString();
        }
    }
}
'@
}

function Convert-MessageResultToInt64 {
    param([IntPtr]$Value)
    return $Value.ToInt64()
}

function Get-NativeRect {
    param([IntPtr]$Handle)
    $rect = New-Object 'ZorroAutomate.Native+RECT'
    $ok = [ZorroAutomate.Native]::GetWindowRect($Handle, [ref]$rect)
    if (-not $ok) { return $null }
    return [PSCustomObject]@{
        X = $rect.Left
        Y = $rect.Top
        Width = ($rect.Right - $rect.Left)
        Height = ($rect.Bottom - $rect.Top)
    }
}

function Get-ComboDetails {
    param([IntPtr]$Handle, [int]$Limit)
    $count = [int](Convert-MessageResultToInt64 ([ZorroAutomate.Native]::SendMessageIntPtr($Handle, 0x0146, [IntPtr]::Zero, [IntPtr]::Zero))) # CB_GETCOUNT
    $selected = [int](Convert-MessageResultToInt64 ([ZorroAutomate.Native]::SendMessageIntPtr($Handle, 0x0147, [IntPtr]::Zero, [IntPtr]::Zero))) # CB_GETCURSEL
    $items = New-Object 'System.Collections.Generic.List[string]'
    $readCount = [Math]::Min([Math]::Max(0, $count), $Limit)
    for ($i = 0; $i -lt $readCount; $i++) {
        $length = [int](Convert-MessageResultToInt64 ([ZorroAutomate.Native]::SendMessageIntPtr($Handle, 0x0149, [IntPtr]$i, [IntPtr]::Zero))) # CB_GETLBTEXTLEN
        if ($length -ge 0 -and $length -lt 32768) {
            $items.Add([ZorroAutomate.Native]::ReadListItem($Handle, 0x0148, $i, $length)) # CB_GETLBTEXT
        } else {
            $items.Add('<unreadable>')
        }
    }
    return [PSCustomObject]@{
        ItemCount = $count
        SelectedIndex = $selected
        SelectedText = if ($selected -ge 0 -and $selected -lt $items.Count) { $items[$selected] } else { '' }
        Items = $items.ToArray()
        ItemsTruncated = ($count -gt $readCount)
    }
}

function Get-TrackBarDetails {
    param([IntPtr]$Handle)
    $minimum = Convert-MessageResultToInt64 ([ZorroAutomate.Native]::SendMessageIntPtr($Handle, 0x0401, [IntPtr]::Zero, [IntPtr]::Zero)) # TBM_GETRANGEMIN
    $maximum = Convert-MessageResultToInt64 ([ZorroAutomate.Native]::SendMessageIntPtr($Handle, 0x0402, [IntPtr]::Zero, [IntPtr]::Zero)) # TBM_GETRANGEMAX
    $position = Convert-MessageResultToInt64 ([ZorroAutomate.Native]::SendMessageIntPtr($Handle, 0x0400, [IntPtr]::Zero, [IntPtr]::Zero)) # TBM_GETPOS
    return [PSCustomObject]@{ Minimum = $minimum; Maximum = $maximum; Position = $position }
}

# Locate visible top-level windows owned by the requested process.
$matchingProcesses = @(Get-Process -Name $ProcessName -ErrorAction SilentlyContinue)
if ($ProcessId -gt 0) {
    $matchingProcesses = @($matchingProcesses | Where-Object { $_.Id -eq $ProcessId })
}
$pidSet = @{}
foreach ($proc in $matchingProcesses) { $pidSet[[string]$proc.Id] = $true }

$topWindows = New-Object 'System.Collections.Generic.List[object]'
$topCallback = [ZorroAutomate.Native+EnumWindowsProc]{
    param([IntPtr]$hWnd, [IntPtr]$lParam)
    [uint32]$ownerPid = 0
    [void][ZorroAutomate.Native]::GetWindowThreadProcessId($hWnd, [ref]$ownerPid)
    if ($pidSet.ContainsKey([string]$ownerPid) -and [ZorroAutomate.Native]::IsWindowVisible($hWnd)) {
        $rect = Get-NativeRect -Handle $hWnd
        $topWindows.Add([PSCustomObject]@{
            Handle = $hWnd
            ProcessId = [int]$ownerPid
            Title = [ZorroAutomate.Native]::ReadWindowText($hWnd)
            ClassName = [ZorroAutomate.Native]::ReadClassName($hWnd)
            Rect = $rect
        })
    }
    return $true
}
[void][ZorroAutomate.Native]::EnumWindows($topCallback, [IntPtr]::Zero)

if ($topWindows.Count -eq 0) {
    $running = @(Get-Process | Where-Object { $_.ProcessName -like '*Zorro*' } | Select-Object Id, ProcessName, MainWindowTitle)
    $details = if ($running.Count -gt 0) { ($running | Format-Table -AutoSize | Out-String) } else { 'Aucun processus contenant « Zorro ».' }
    throw "Aucune fenêtre visible trouvée pour le processus '$ProcessName'. Processus détectés:`n$details"
}

# Prefer a window title that identifies the application; otherwise use the largest visible window.
$chosen = $topWindows | Sort-Object @{Expression={ if ($_.Title -match 'Zorro64') { 1 } else { 0 } }; Descending=$true}, @{Expression={ if ($_.Rect) { $_.Rect.Width * $_.Rect.Height } else { 0 } }; Descending=$true} | Select-Object -First 1
$rootHandle = [IntPtr]$chosen.Handle

$children = New-Object 'System.Collections.Generic.List[object]'
$childCallback = [ZorroAutomate.Native+EnumWindowsProc]{
    param([IntPtr]$hWnd, [IntPtr]$lParam)
    [uint32]$ownerPid = 0
    [void][ZorroAutomate.Native]::GetWindowThreadProcessId($hWnd, [ref]$ownerPid)
    $rect = Get-NativeRect -Handle $hWnd
    $controlId = [ZorroAutomate.Native]::GetDlgCtrlID($hWnd)
    $className = [ZorroAutomate.Native]::ReadClassName($hWnd)
    # Do not even read the contents of the credential controls.
    $controlText = if ($controlId -eq 1000 -or $controlId -eq 1001) { '<redacted>' } else { [ZorroAutomate.Native]::ReadWindowText($hWnd) }
    $children.Add([PSCustomObject]@{
        Handle = $hWnd
        ProcessId = [int]$ownerPid
        ControlId = $controlId
        Text = $controlText
        ClassName = $className
        Enabled = [ZorroAutomate.Native]::IsWindowEnabled($hWnd)
        Visible = [ZorroAutomate.Native]::IsWindowVisible($hWnd)
        Rect = $rect
    })
    return $true
}
[void][ZorroAutomate.Native]::EnumChildWindows($rootHandle, $childCallback, [IntPtr]::Zero)

$records = New-Object 'System.Collections.Generic.List[object]'
foreach ($child in $children) {
    $id = [int]$child.ControlId
    $class = [string]$child.ClassName
    $text = [string]$child.Text
    $sensitive = ($id -eq 1000 -or $id -eq 1001)
    if ($sensitive) { $text = '<redacted>' }

    $record = [ordered]@{
        ControlId = $id
        ClassName = $class
        Text = $text
        Enabled = [bool]$child.Enabled
        Visible = [bool]$child.Visible
        X = if ($child.Rect) { $child.Rect.X } else { $null }
        Y = if ($child.Rect) { $child.Rect.Y } else { $null }
        Width = if ($child.Rect) { $child.Rect.Width } else { $null }
        Height = if ($child.Rect) { $child.Rect.Height } else { $null }
        Handle = ('0x{0:X}' -f ([IntPtr]$child.Handle).ToInt64())
        Detail = $null
    }

    if ($class -eq 'ComboBox') {
        $record.Detail = Get-ComboDetails -Handle ([IntPtr]$child.Handle) -Limit $MaxComboItems
    } elseif ($class -eq 'msctls_trackbar32') {
        $record.Detail = Get-TrackBarDetails -Handle ([IntPtr]$child.Handle)
    } elseif ($class -eq 'Edit' -and $sensitive) {
        $record.Detail = 'Sensitive field: content intentionally not read/exported.'
    } elseif ($class -eq 'ListBox') {
        $record.Detail = 'ListBox contents omitted by default; may contain account or strategy diagnostics.'
    }
    $records.Add([PSCustomObject]$record)
}

if (-not (Test-Path -LiteralPath $OutputDirectory)) {
    New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null
}
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$baseName = "Zorro64-Native-$stamp"
$jsonPath = Join-Path $OutputDirectory ($baseName + '.json')
$csvPath = Join-Path $OutputDirectory ($baseName + '.csv')
$txtPath = Join-Path $OutputDirectory ($baseName + '.txt')

$report = [PSCustomObject]@{
    CapturedAt = (Get-Date).ToString('o')
    ProcessName = $ProcessName
    ProcessId = $chosen.ProcessId
    MainWindowTitle = $chosen.Title
    MainWindowHandle = ('0x{0:X}' -f $rootHandle.ToInt64())
    WindowClass = $chosen.ClassName
    ChildControlCount = $records.Count
    SensitiveControlIdsRedacted = @(1000, 1001)
    Controls = $records.ToArray()
}

$report | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $jsonPath -Encoding UTF8
$records | Select-Object ControlId, ClassName, Text, Enabled, Visible, X, Y, Width, Height, Handle | Export-Csv -LiteralPath $csvPath -NoTypeInformation -Encoding UTF8

$lines = New-Object 'System.Collections.Generic.List[string]'
$lines.Add('ZORRO-AUTOMATE - INVENTAIRE NATIF WIN32')
$lines.Add(('Date              : {0}' -f $report.CapturedAt))
$lines.Add(('Processus         : {0} (PID {1})' -f $ProcessName, $chosen.ProcessId))
$lines.Add(('Fenêtre           : {0}' -f $chosen.Title))
$lines.Add(('Classe fenêtre    : {0}' -f $chosen.ClassName))
$lines.Add(('Contrôles enfants : {0}' -f $records.Count))
$lines.Add('Champs sensibles  : IDs 1000 et 1001 masqués')
$lines.Add('')
foreach ($r in $records) {
    $summary = 'ID={0,-5} Class={1,-20} Enabled={2,-5} Text={3}' -f $r.ControlId, $r.ClassName, $r.Enabled, $r.Text
    if ($r.Detail -is [PSCustomObject] -and $r.ClassName -eq 'ComboBox') {
        $summary += ' | Items={0}; SelectedIndex={1}; SelectedText={2}' -f $r.Detail.ItemCount, $r.Detail.SelectedIndex, $r.Detail.SelectedText
    } elseif ($r.Detail -is [PSCustomObject] -and $r.ClassName -eq 'msctls_trackbar32') {
        $summary += ' | Range={0}..{1}; Position={2}' -f $r.Detail.Minimum, $r.Detail.Maximum, $r.Detail.Position
    }
    $lines.Add($summary)
}
$lines.Add('')
$lines.Add(('JSON : {0}' -f $jsonPath))
$lines.Add(('CSV  : {0}' -f $csvPath))
$lines | Set-Content -LiteralPath $txtPath -Encoding UTF8

Write-Host 'Inspection native terminée.' -ForegroundColor Green
Write-Host ("Fenêtre : {0} (PID {1})" -f $chosen.Title, $chosen.ProcessId)
Write-Host ("Contrôles : {0}" -f $records.Count)
Write-Host ("JSON : {0}" -f $jsonPath)
Write-Host ("CSV  : {0}" -f $csvPath)
Write-Host ("TXT  : {0}" -f $txtPath)

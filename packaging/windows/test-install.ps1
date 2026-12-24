#Requires -Version 7.4
# Exercise the installer only on a fresh Windows release machine.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Setup, [Parameter(Mandatory)][string]$Driver)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$setupPath = (Resolve-Path -LiteralPath $Setup).Path
$driverPath = (Resolve-Path -LiteralPath $Driver).Path
$installed = Join-Path $env:LOCALAPPDATA 'Programs\Pretty Presenter'
$program = Join-Path $installed 'prettypresenter.exe'
$helper = Join-Path $installed 'prettypresenterbridge.exe'
$registration = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\org.thecrumbs.PrettyPresenter_is1'
$startLink = Join-Path ([Environment]::GetFolderPath('Programs')) 'Pretty Presenter\Pretty Presenter.lnk'
$desktopLink = Join-Path ([Environment]::GetFolderPath('DesktopDirectory')) 'Pretty Presenter.lnk'
foreach ($path in $installed, $registration, $startLink, $desktopLink) {
    if (Test-Path -LiteralPath $path) { throw "The test needs a fresh Windows account. Found $path." }
}
function Invoke-InstalledProgram([string]$File, [string[]]$Arguments) {
    $info = [Diagnostics.ProcessStartInfo]::new()
    $info.FileName = $File
    $info.WorkingDirectory = [IO.Path]::GetTempPath()
    $info.UseShellExecute = $false
    foreach ($argument in $Arguments) { $info.ArgumentList.Add($argument) }
    $process = [Diagnostics.Process]::Start($info)
    try {
        if (-not $process.WaitForExit(120000)) {
            $process.Kill($true)
            throw "Timed out waiting for $File."
        }
        if ($process.ExitCode -ne 0) { throw "$File exited with code $($process.ExitCode)." }
    } finally { $process.Dispose() }
}

$env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
$env:QT_PLUGIN_PATH = $null
$env:QT_QPA_PLATFORM_PLUGIN_PATH = $null
$env:QT_QPA_PLATFORM = 'windows'
$env:QT_FORCE_STDERR_LOGGING = '1'
$silent = @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART')
Invoke-InstalledProgram $setupPath ($silent + @('/TASKS=desktopicon'))
if ((Get-ItemProperty $registration).DisplayVersion -ne '0.2.0') { throw 'The installed version is incorrect.' }
$details = (Get-Item -LiteralPath $program).VersionInfo
if ($details.ProductName -ne 'Pretty Presenter™' -or $details.ProductVersion -ne '0.2.0') {
    throw 'The Windows program has the wrong product name or version.'
}
$shell = New-Object -ComObject WScript.Shell
foreach ($link in $startLink, $desktopLink) {
    if (-not (Test-Path -LiteralPath $link) -or $shell.CreateShortcut($link).TargetPath -ne $program) {
        throw "The shortcut does not launch Pretty Presenter from $link."
    }
}
foreach ($component in 'README.md', 'LICENSE', 'assets\presenter.png', 'docs\banner.png', 'docs\details.png', 'docs\square.png', 'extension\addon\manifest.json') {
    if ((Get-FileHash "$installed\$component").Hash -ne (Get-FileHash ".\$component").Hash) {
        throw "The installed copy differs from the original $component."
    }
}
foreach ($component in 'sqldrivers\qsqlite.dll', 'platforms\qwindows.dll', 'tls\qschannelbackend.dll', 'msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll') {
    if (-not (Test-Path "$installed\$component")) { throw "Missing $component." }
}
Invoke-InstalledProgram $program @('--smoke-test')
$env:PATH = "$installed;$env:PATH"
Invoke-InstalledProgram $driverPath @('--bridge', $helper)
$uninstaller = (Get-ChildItem -LiteralPath $installed -Filter 'unins*.exe' -File).FullName
Invoke-InstalledProgram $uninstaller $silent
foreach ($path in $program, $helper, $registration, $startLink, $desktopLink) {
    if (Test-Path -LiteralPath $path) { throw "Uninstall left $path." }
}
Write-Output 'Installed Pretty Presenter, checked both shortcuts, opened the program, tested the browser helper and uninstalled the application.'

#Requires -Version 7.4
# Run from a checkout with the x64 MSVC distribution of Qt 6 on PATH.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
if (-not $IsWindows) { throw 'Build the Windows release on Windows.' }

$source = Split-Path -Parent $PSScriptRoot
$work = Join-Path $source ("build-windows-" + [guid]::NewGuid().ToString('N').Substring(0, 8))
$dist = Join-Path $source 'dist'
$version = '0.2.0'
$installerName = "PrettyPresenter-$version-Windows-x64-Setup"
$package = Join-Path $work 'Pretty Presenter'
$program = Join-Path $package 'prettypresenter.exe'
$qt = Split-Path -Parent (Get-Command windeployqt.exe -CommandType Application).Source
$qtPrefix = Split-Path -Parent $qt
$qtVersion = (& "$qt\qmake.exe" -query QT_VERSION).Trim()
$plugins = (& "$qt\qmake.exe" -query QT_INSTALL_PLUGINS).Trim()
New-Item -ItemType Directory -Path $work | Out-Null
try {
    cmake -S $source -B $work -A x64 "-DCMAKE_PREFIX_PATH=$qtPrefix" -DBUILD_TESTING=ON
    cmake --build $work --config Release --parallel 3
    ctest --test-dir $work -C Release --output-on-failure --no-tests=error

    New-Item -ItemType Directory -Path $package, "$package\extension" | Out-Null
    Copy-Item "$work\Release\prettypresenter.exe" $program
    Copy-Item "$work\extension\Release\prettypresenterbridge.exe" $package
    Copy-Item "$source\extension\addon" "$package\extension" -Recurse
    New-Item -ItemType Directory -Path "$package\assets" | Out-Null
    Copy-Item "$source\assets\presenter.png", "$source\assets\bsd-first.svg" "$package\assets"
    Copy-Item "$source\docs" $package -Recurse
    Copy-Item "$source\LICENSE", "$source\README.md", "$source\assets\presenter.ico" $package
    & "$qt\windeployqt.exe" --release --no-translations --no-compiler-runtime $program
    # The helper uses Qt Core and Network from this same directory.
    foreach ($plugin in @('platforms\qwindows.dll', 'platforms\qoffscreen.dll', 'sqldrivers\qsqlite.dll',
                          'imageformats\qjpeg.dll', 'tls\qschannelbackend.dll')) {
        $destination = Join-Path $package $plugin
        if (-not (Test-Path -LiteralPath $destination)) {
            New-Item -ItemType Directory -Force -Path (Split-Path -Parent $destination) | Out-Null
            Copy-Item -LiteralPath (Join-Path $plugins $plugin) -Destination $destination
        }
    }
    Get-ChildItem "$package\sqldrivers" -File | Where-Object Name -ne 'qsqlite.dll' | Remove-Item
    Set-Content -LiteralPath "$package\qt.conf" -Encoding ascii -Value @('[Paths]', 'Prefix = .', 'Plugins = .')
    foreach ($name in @('Qt6Core', 'Qt6Gui', 'Qt6Widgets', 'Qt6Network', 'Qt6Sql')) {
        if (-not (Test-Path "$package\$name.dll")) { throw "The package is missing $name.dll." }
    }

    # The per-account installer needs no elevation. Supply the redistributable
    # Visual C++ libraries beside both programs, even on a fresh machine.
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $studio = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $studio) { throw 'Install Visual Studio with the x64 C++ tools.' }
    $runtime = Get-ChildItem "$studio\VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT" -Directory |
        Sort-Object FullName -Descending | Select-Object -First 1
    if (-not $runtime) { throw 'The Visual C++ tools did not include the redistributable x64 libraries.' }
    Copy-Item "$($runtime.FullName)\*.dll" $package
    foreach ($dll in 'msvcp140.dll','vcruntime140.dll','vcruntime140_1.dll') {
        if (-not (Test-Path "$package\$dll")) { throw "The Visual C++ runtime is missing $dll." }
    }
    if (Test-Path "$qtPrefix\LICENSES" -PathType Container) {
        Copy-Item "$qtPrefix\LICENSES" "$package\Qt licenses" -Recurse
    }
    $series = $qtVersion.Substring(0, $qtVersion.LastIndexOf('.'))
    Set-Content -LiteralPath "$package\Component sources.txt" -Value @(
        "This package includes Qt $qtVersion. The matching Qt source code is available at",
        "https://download.qt.io/archive/qt/$series/$qtVersion/single/",
        "The Microsoft Visual C++ runtime libraries come from the Visual Studio x64 redistributable."
    )

    $compiler = Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6\ISCC.exe'
    if (-not (Test-Path $compiler)) { $compiler = (Get-Command ISCC.exe -CommandType Application).Source }
    Copy-Item (Join-Path (Split-Path $compiler) 'license.txt') "$package\Inno Setup license.txt"
    & $compiler "/DAppVersion=$version" "/DPayloadDir=$package" "/DOutputFolder=$work" "/DInstallerName=$installerName" "$PSScriptRoot\windows\setup.iss"
    New-Item -ItemType Directory -Force -Path $dist | Out-Null
    Move-Item -LiteralPath "$work\$installerName.exe" -Destination "$dist\$installerName.exe" -Force
    Get-FileHash -LiteralPath "$dist\$installerName.exe" -Algorithm SHA256
    # The test program travels separately from the installer and is never published.
    Copy-Item "$work\Release\players_test.exe" "$dist\players_test.exe"
} finally {
    Remove-Item -LiteralPath $work -Recurse -Force
}

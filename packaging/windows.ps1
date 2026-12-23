#Requires -Version 7.4
# Run from a checkout with the x64 MSVC distribution of Qt 6 on PATH.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
if (-not $IsWindows) { throw 'Build the Windows release on Windows.' }

$source = Split-Path -Parent $PSScriptRoot
$work = Join-Path $source ("build-windows-" + [guid]::NewGuid().ToString('N').Substring(0, 8))
$dist = Join-Path $source 'dist'
$version = '0.1.0'
$archive = "PrettyMusicPresenter-$version-windows-x64.zip"
$package = Join-Path $work 'Pretty Music Presenter'
$program = Join-Path $package 'prettymusicpresenter.exe'
$qt = Split-Path -Parent (Get-Command windeployqt.exe -CommandType Application).Source
$qtPrefix = Split-Path -Parent $qt
$qtVersion = (& "$qt\qmake.exe" -query QT_VERSION).Trim()
$plugins = (& "$qt\qmake.exe" -query QT_INSTALL_PLUGINS).Trim()
$oldPath = $env:PATH
$oldPlugins = $env:QT_PLUGIN_PATH
$oldPlatform = $env:QT_QPA_PLATFORM_PLUGIN_PATH
$oldPlatformName = $env:QT_QPA_PLATFORM

New-Item -ItemType Directory -Path $work | Out-Null
try {
    cmake -S $source -B $work -A x64 "-DCMAKE_PREFIX_PATH=$qtPrefix" -DBUILD_TESTING=ON
    cmake --build $work --config Release --parallel 3
    # The optional helper is a separate project under extension, outside the main solution.
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $msbuild = & $vswhere -latest -products '*' -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
    if (-not $msbuild) { throw 'Install the Visual Studio MSBuild tools for the browser helper.' }
    & $msbuild "$work\extension\prettymusicbridge.vcxproj" '/p:Configuration=Release' '/p:Platform=x64' '/m:3'
    ctest --test-dir $work -C Release --output-on-failure --no-tests=error

    New-Item -ItemType Directory -Path $package, "$package\extension" | Out-Null
    Copy-Item "$work\Release\prettymusicpresenter.exe" $program
    Copy-Item "$work\extension\Release\prettymusicbridge.exe" $package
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

    # Include the complete Microsoft installer. Users can run it if Windows needs the runtime.
    $runtime = Join-Path $package 'vc_redist.x64.exe'
    Invoke-WebRequest 'https://aka.ms/vc14/vc_redist.x64.exe' -OutFile $runtime -MaximumRetryCount 3
    $signature = Get-AuthenticodeSignature -LiteralPath $runtime
    if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'O=Microsoft Corporation(,|$)') {
        throw 'The downloaded Visual C++ installer did not pass the Microsoft signature check.'
    }
    if (Test-Path "$qtPrefix\LICENSES" -PathType Container) {
        Copy-Item "$qtPrefix\LICENSES" "$package\Qt licenses" -Recurse
    }
    $series = $qtVersion.Substring(0, $qtVersion.LastIndexOf('.'))
    Set-Content -LiteralPath "$package\Component sources.txt" -Value @(
        "This package includes Qt $qtVersion. The matching Qt source code is available at",
        "https://download.qt.io/archive/qt/$series/$qtVersion/single/",
        "Microsoft publishes the Visual C++ runtime installer at",
        "https://aka.ms/vc14/vc_redist.x64.exe"
    )

    $zip = Join-Path $work $archive
    [System.IO.Compression.ZipFile]::CreateFromDirectory($package, $zip, 'Optimal', $true)
    $expanded = Join-Path $work 'unpacked'
    [System.IO.Compression.ZipFile]::ExtractToDirectory($zip, $expanded)
    $installed = Join-Path $expanded 'Pretty Music Presenter'
    foreach ($file in @('prettymusicpresenter.exe', 'prettymusicbridge.exe', 'sqldrivers\qsqlite.dll',
                        'extension\addon\manifest.json', 'README.md', 'docs\players.md', 'vc_redist.x64.exe')) {
        if ((Get-FileHash "$installed\$file").Hash -ne (Get-FileHash "$package\$file").Hash) {
            throw "The extracted file differs from the original $file."
        }
    }
    & "$work\Release\players_test.exe" --bridge "$installed\prettymusicbridge.exe"

    # Let the extracted copy resolve its own Qt dependencies, without access to the build tools.
    $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
    $env:QT_PLUGIN_PATH = $null
    $env:QT_QPA_PLATFORM_PLUGIN_PATH = $null
    $env:QT_QPA_PLATFORM = $null
    $process = Start-Process -FilePath "$installed\prettymusicpresenter.exe" -WorkingDirectory $installed -ArgumentList '--smoke-test' -PassThru
    if (-not $process.WaitForExit(60000)) {
        $process.Kill()
        throw 'The packaged app did not finish its startup test within a minute.'
    }
    if ($process.ExitCode -ne 0) { throw "The packaged app exited with code $($process.ExitCode)." }

    New-Item -ItemType Directory -Force -Path $dist | Out-Null
    Move-Item -LiteralPath $zip -Destination "$dist\$archive" -Force
    Get-FileHash -LiteralPath "$dist\$archive" -Algorithm SHA256
} finally {
    $env:PATH = $oldPath
    $env:QT_PLUGIN_PATH = $oldPlugins
    $env:QT_QPA_PLATFORM_PLUGIN_PATH = $oldPlatform
    $env:QT_QPA_PLATFORM = $oldPlatformName
    Remove-Item -LiteralPath $work -Recurse -Force
}

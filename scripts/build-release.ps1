[CmdletBinding()]
param([string] $InnoCompiler)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$artifacts = Join-Path $root 'artifacts'
$project = Join-Path $root 'src\HydrogenApp.UI\HydrogenApp.UI.csproj'
$version = ([xml](Get-Content -Raw -LiteralPath $project)).Project.PropertyGroup.Version
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.Component.MSBuild Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install Visual Studio with MSVC v145 x64 and a Windows SDK.' }

if (!$InnoCompiler) {
    $InnoCompiler = @(
        "$artifacts\tools\Inno\ISCC.exe"
        "$env:LOCALAPPDATA\Programs\Inno Setup 7\ISCC.exe"
        "$env:ProgramFiles\Inno Setup 7\ISCC.exe"
        "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
    ) | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
}
if (!$InnoCompiler) { throw 'Specify the path to ISCC.exe with -InnoCompiler.' }

$crt = Get-ChildItem -Path "$vs\VC\Redist\MSVC\*\x64\Microsoft.VC145.CRT" -Directory |
    Where-Object { $_.Parent.Parent.Name -match '^\d+\.\d+\.\d+' } |
    Sort-Object { [version]$_.Parent.Parent.Name } -Descending | Select-Object -First 1
if (!$crt) { throw 'Missing MSVC v145 x64 redistributable libraries.' }

# Build in a unique directory so files from an earlier publish cannot enter the packages.
$work = Join-Path $artifacts ('work\' + [guid]::NewGuid().ToString('N'))
$publish = Join-Path $work 'HydrogenSolver'
$release = Join-Path $artifacts 'release'
New-Item -ItemType Directory -Force -Path $publish, $release | Out-Null

$msbuild = Join-Path $vs 'MSBuild\Current\Bin\amd64\MSBuild.exe'
& $msbuild "$root\src\HydrogenCore.Tests\HydrogenCore.Tests.vcxproj" -nologo -verbosity:minimal -nodeReuse:false -p:Configuration=Release -p:Platform=x64 "-p:SolutionDir=$root\"
if ($LASTEXITCODE) { throw 'Native build failed.' }
& "$root\x64\Release\HydrogenCore.Tests.exe"
if ($LASTEXITCODE) { throw 'Native tests failed.' }

& dotnet publish $project -c Release -r win-x64 --self-contained true -o "$work\raw" -p:PublishTrimmed=false -p:DebugType=None
if ($LASTEXITCODE) { throw 'Self-contained publish failed.' }
Get-ChildItem -LiteralPath "$work\raw" -Exclude '*.pdb' |
    Copy-Item -Destination $publish -Recurse
Get-ChildItem -LiteralPath $crt.FullName -Filter '*.dll' | Copy-Item -Destination $publish

$required = @('HydrogenSolver.exe', 'HydrogenSolver.dll', 'HydrogenCore.dll', 'HydrogenApp.Logic.dll',
    'hostfxr.dll', 'hostpolicy.dll', 'coreclr.dll', 'libSkiaSharp.dll', 'libHarfBuzzSharp.dll',
    'av_libglesv2.dll', 'msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll')
foreach ($file in $required) {
    if (!(Test-Path -LiteralPath "$publish\$file" -PathType Leaf)) { throw "Missing $file" }
}
if ((Get-FileHash "$publish\HydrogenCore.dll").Hash -ne (Get-FileHash "$root\x64\Release\HydrogenCore.dll").Hash) {
    throw 'The packaged solver does not match the tested DLL.'
}

# Include license texts shipped in the runtime and NuGet packages.
$assets = Get-Content -Raw -LiteralPath "$root\src\HydrogenApp.UI\obj\project.assets.json" | ConvertFrom-Json
$packages = $assets.packageFolders.PSObject.Properties.Name
$config = Get-Content -Raw -LiteralPath "$publish\HydrogenSolver.runtimeconfig.json" | ConvertFrom-Json
$runtime = $config.runtimeOptions.includedFrameworks | Where-Object name -eq 'Microsoft.NETCore.App'
if (!$runtime) { throw 'The published app requires an external .NET runtime.' }
$deps = Get-Content -Raw -LiteralPath "$publish\HydrogenSolver.deps.json" | ConvertFrom-Json
$paths = @("microsoft.netcore.app.runtime.win-x64/$($runtime.version)")
$paths += $deps.libraries.PSObject.Properties.Value | Where-Object type -eq 'package' | Select-Object -ExpandProperty path
foreach ($path in $paths) {
    foreach ($cache in $packages) {
        $package = Join-Path $cache $path
        if (!(Test-Path -LiteralPath $package)) { continue }
        foreach ($notice in Get-ChildItem -LiteralPath $package -File | Where-Object Name -Match 'license|notice|copyright') {
            $destination = Join-Path "$publish\licenses" $path
            New-Item -ItemType Directory -Force -Path $destination | Out-Null
            Copy-Item -LiteralPath $notice.FullName -Destination $destination
        }
        break
    }
}

& $InnoCompiler /Qp "/DAppVersion=$version" "/DPublishDir=$publish" "/O$work" "$root\installer\HydrogenSolver.iss"
if ($LASTEXITCODE) { throw 'Installer compilation failed.' }

Add-Type -AssemblyName System.IO.Compression.FileSystem
$portable = "HydrogenSolver-Portable-$version.zip"
$setup = "HydrogenSolver-Setup-$version.exe"
[IO.Compression.ZipFile]::CreateFromDirectory($publish, "$work\$portable", [IO.Compression.CompressionLevel]::Optimal, $true)

# Only replace the last successful release after both packages have built.
$output = Join-Path $artifacts 'publish'
if (Test-Path -LiteralPath $output) {
    Move-Item -LiteralPath $output -Destination "$work\previous"
}
Move-Item -LiteralPath $publish -Destination $output
foreach ($file in @($setup, $portable)) {
    Move-Item -LiteralPath "$work\$file" -Destination "$release\$file" -Force
    Get-Item -LiteralPath "$release\$file" | Select-Object FullName, Length
}

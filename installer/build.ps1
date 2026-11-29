param([string]$Compiler = '')

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root 'build/Release/TinyVSR.exe'
if (-not (Test-Path -LiteralPath $exe)) {
    throw 'Build TinyVSR Release first (cmake --build --preset release).'
}

if (-not $Compiler) {
    $command = Get-Command ISCC.exe -ErrorAction SilentlyContinue
    if ($command) {
        $Compiler = $command.Source
    } else {
        $Compiler = Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6/ISCC.exe'
    }
}
if (-not (Test-Path -LiteralPath $Compiler)) {
    throw 'Inno Setup 6.3+ is required. Install it or pass -Compiler <path to ISCC.exe>.'
}

# Inno Setup resolves the default executable and resources relative to the .iss file.
& $Compiler (Join-Path $PSScriptRoot 'TinyVSR.iss')
if ($LASTEXITCODE -ne 0) {
    throw "ISCC failed with exit code $LASTEXITCODE."
}

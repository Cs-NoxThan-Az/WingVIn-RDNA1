param(
    [Parameter(Mandatory = $true)]
    [string]$WingVInDir,
    [switch]$Native
)
$ErrorActionPreference = "Stop"

$vsPath = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
if (-not $vsPath) { throw "Visual Studio Build Tools not found" }

$targetCpu = if ($Native) { "native" } else { "x86-64-v3" }
$cmd = @"
call "$vsPath\VC\Auxiliary\Build\vcvars64.bat" >nul
set "RUSTFLAGS=-C target-cpu=$targetCpu"
set "CC_x86_64_pc_windows_msvc=clang-cl"
set "CXX_x86_64_pc_windows_msvc=clang-cl"
cd /d "$WingVInDir"
cargo build --release --target x86_64-pc-windows-msvc -p pengvin
"@

$tmp = [System.IO.Path]::GetTempFileName() + ".cmd"
Set-Content -Path $tmp -Value $cmd -Encoding ASCII
try {
    & cmd.exe /c $tmp
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
} finally {
    Remove-Item $tmp -ErrorAction SilentlyContinue
}
Write-Host "Built: $WingVInDir\target\x86_64-pc-windows-msvc\release\pengvin.exe"

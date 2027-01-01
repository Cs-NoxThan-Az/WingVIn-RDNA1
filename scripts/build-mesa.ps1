param(
    [Parameter(Mandatory = $true)]
    [string]$MesaDir,
    [string]$BuildId = "57001010101044b170000000000000000000d001"
)
$ErrorActionPreference = "Stop"

$vsPath = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
if (-not $vsPath) { throw "Visual Studio Build Tools not found" }

$cmd = @"
call "$vsPath\VC\Auxiliary\Build\vcvars64.bat" >nul
set "CC=clang-cl"
set "CXX=clang-cl"
set "CC_LD=lld-link"
set "CXX_LD=lld-link"
cd /d "$MesaDir"
if not exist "build\build.ninja" (
    meson setup build -Dradv-build-id=$BuildId --buildtype release -Db_ndebug=true -Dvulkan-drivers=amd -Dgallium-drivers= -Dplatforms=windows -Dllvm=disabled -Dgles1=disabled -Dgles2=disabled -Dopengl=false -Degl=disabled -Dvideo-codecs= -Dvulkan-layers= -Dtools= -Dspirv-tools=disabled -Dc_args=-march=x86-64-v3 -Dcpp_args=-march=x86-64-v3 -Db_vscrt=md
    if errorlevel 1 exit /b 1
)
ninja -C build
"@

$tmp = [System.IO.Path]::GetTempFileName() + ".cmd"
Set-Content -Path $tmp -Value $cmd -Encoding ASCII
try {
    & cmd.exe /c $tmp
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
} finally {
    Remove-Item $tmp -ErrorAction SilentlyContinue
}
Write-Host "Built: $MesaDir\build\src\amd\vulkan\vulkan_radeon.dll"

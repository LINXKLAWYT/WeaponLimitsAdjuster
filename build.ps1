# Builds dist\WeaponLimitsAdjuster.asi. It needs Zig (https://ziglang.org) or: python -m pip install ziglang
param([string]$Zig = 'zig')
$ErrorActionPreference = 'Stop'
# Temporary folder, to keep the .lib/.pdb files of Zig out of dist.
$tmp = Join-Path ([IO.Path]::GetTempPath()) ('WeaponLimitsAdjuster-' + [guid]::NewGuid())
New-Item -ItemType Directory $tmp | Out-Null
try {
    & $Zig c++ -target x86_64-windows-gnu -shared -O2 -s -fno-exceptions -fno-rtti -Wall -Wextra `
        -Wno-cast-function-type -o "$tmp\WeaponLimitsAdjuster.dll" "$PSScriptRoot\src\WeaponLimitsAdjuster.cpp"
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    Copy-Item "$tmp\WeaponLimitsAdjuster.dll" "$PSScriptRoot\dist\WeaponLimitsAdjuster.asi" -Force
} finally {
    Remove-Item $tmp -Recurse -Force
}

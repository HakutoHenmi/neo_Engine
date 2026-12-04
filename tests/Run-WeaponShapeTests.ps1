param([ValidateSet('Debug', 'Development', 'Release')][string]$Configuration = 'Development')
$ErrorActionPreference = 'Stop'
$repoPath = Split-Path $PSScriptRoot -Parent
Push-Location $repoPath
try {
    $settings = & "$PSScriptRoot/Get-CppTestSettings.ps1" -Configuration $Configuration
    $vswhere = "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe"
    $vsPath = & $vswhere -latest -products '*' -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vsPath) { throw 'Visual Studio C++ tools not found.' }
    $devCmd = Join-Path $vsPath 'Common7/Tools/VsDevCmd.bat'
    $command = 'call "{0}" -arch=x64 -host_arch=x64 >nul && cl /nologo /utf-8 /std:c++20 /EHsc /W4 /WX {1} /I Engine/ThirdParty tests/WeaponShapeMetricsTests.cpp Game/Chrono/ChronoRules.cpp Game/Chrono/CityStageRules.cpp Game/Chrono/DevourBattleRules.cpp Game/Chrono/DevourGimmickRules.cpp Game/Chrono/DevourRules.cpp Game/Chrono/DevourStageRules.cpp Game/Chrono/ItemProfileRules.cpp Game/Chrono/SlimeHydrantRules.cpp Game/Chrono/SlimeLifeRules.cpp Game/Chrono/SlimeWeaponRules.cpp Game/Chrono/SwarmRules.cpp Game/Chrono/WeaponCraftRules.cpp Game/Chrono/WeaponShapeGrammar.cpp Game/Chrono/WeaponShapeMetrics.cpp Game/Chrono/WeaponShapeSdf.cpp Game/Data/GameData.cpp Game/Data/SlimeTuning.cpp /Fo:{2}/ /Fe:{2}/WeaponShapeMetricsTests.exe' -f $devCmd, $settings.Flags, $settings.Output
    & $env:ComSpec /d /s /c $command
    if ($LASTEXITCODE) { throw 'Weapon shape test build failed.' }
    & "./$($settings.Output)/WeaponShapeMetricsTests.exe"
    if ($LASTEXITCODE) { throw 'Weapon shape tests failed.' }
} finally { Pop-Location }

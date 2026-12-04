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
    $command = 'call "{0}" -arch=x64 -host_arch=x64 >nul && cl /nologo /utf-8 /std:c++17 /EHsc /W4 /WX {1} /I Engine/ThirdParty tests/DataDrivenTests.cpp Game/Chrono/ChronoRules.cpp Game/Chrono/CityStageRules.cpp Game/Chrono/DevourAnimation.cpp Game/Chrono/DevourGimmickRules.cpp Game/Chrono/DevourRules.cpp Game/Chrono/DevourSpillRules.cpp Game/Chrono/DevourStageRules.cpp Game/Chrono/DomainRules.cpp Game/Chrono/SlimeHydrantRules.cpp Game/Chrono/SlimeLifeRules.cpp Game/Chrono/SlimeWeaponRules.cpp Game/Chrono/SwarmRules.cpp Game/Data/GameData.cpp Game/Data/SlimeTuning.cpp /Fo:{2}/ /Fe:{2}/DataDrivenTests.exe' -f $devCmd, $settings.Flags, $settings.Output
    & $env:ComSpec /d /s /c $command
    if ($LASTEXITCODE) { throw 'Data-driven test build failed.' }
    & "./$($settings.Output)/DataDrivenTests.exe"
    if ($LASTEXITCODE) { throw 'Data-driven tests failed.' }
} finally { Pop-Location }

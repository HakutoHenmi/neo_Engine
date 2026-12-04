$ErrorActionPreference='Stop'
$repoPath=Split-Path $PSScriptRoot -Parent
Push-Location $repoPath
try {
    New-Item -ItemType Directory -Force tests/out | Out-Null
    $vswhere="${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe"
    $vsPath=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $devCmd=Join-Path $vsPath 'Common7/Tools/VsDevCmd.bat'
    $command='call "{0}" -arch=x64 -host_arch=x64 >nul && cl /nologo /utf-8 /std:c++17 /EHsc /W4 /WX /I Engine/ThirdParty tests/SlimeLifeRulesTests.cpp tests/SlimeLifeRulesTestsLife.cpp tests/SlimeLifeRulesTestsDevour.cpp Game/Chrono/ChallengeRules.cpp Game/Chrono/ChronoRules.cpp Game/Chrono/CinematicRules.cpp Game/Chrono/CityStageRules.cpp Game/Chrono/DevourAnimation.cpp Game/Chrono/DevourBattleRules.cpp Game/Chrono/DevourGimmickRules.cpp Game/Chrono/DevourMorphRules.cpp Game/Chrono/DevourRules.cpp Game/Chrono/DevourSpillRules.cpp Game/Chrono/DevourStageRules.cpp Game/Chrono/DomainHighlight.cpp Game/Chrono/DomainRules.cpp Game/Chrono/InkRules.cpp Game/Chrono/ItemProfileRules.cpp Game/Chrono/LiquidTrail.cpp Game/Chrono/MotifRules.cpp Game/Chrono/MotifShape.cpp Game/Chrono/QuickChallenge.cpp Game/Chrono/RoomRules.cpp Game/Chrono/SlimeHydrantRules.cpp Game/Chrono/SlimeLifeRules.cpp Game/Chrono/SlimeSignalRules.cpp Game/Chrono/SlimeTentacleRules.cpp Game/Chrono/SlimeWeaponRules.cpp Game/Chrono/SlopeTownRules.cpp Game/Chrono/SwarmRules.cpp Game/Chrono/WeaponCraftRules.cpp Game/Chrono/WeaponShapeGrammar.cpp Game/Chrono/WeaponShapeMetrics.cpp Game/Chrono/WeaponShapeSdf.cpp Game/Data/GameData.cpp Game/Data/SlimeTuning.cpp Engine/Fluid/FluidMorphShape.cpp Engine/Fluid/SlimeEngulfShape.cpp /Fo:tests/out/ /Fe:tests/out/SlimeLifeRulesTests.exe' -f $devCmd
    & $env:ComSpec /d /s /c $command
    if($LASTEXITCODE){throw 'Slime life rule test build failed'}
    & ./tests/out/SlimeLifeRulesTests.exe
    if($LASTEXITCODE){throw 'Slime life rule tests failed'}
    & ./tests/Run-FluidTests.ps1 -Case '--morph-only'
    if($LASTEXITCODE){throw 'Point-cloud GPU tests failed'}
    & ./tests/Run-FluidTests.ps1 -Case '--surface-only'
    if($LASTEXITCODE){throw 'Fluid surface rendering tests failed'}
} finally {Pop-Location}

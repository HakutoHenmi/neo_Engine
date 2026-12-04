param([ValidateSet('', '--chrono-only', '--volume-only', '--near-volume-only', '--reversal-only', '--liquefy-only', '--slime-only', '--morph-only', '--growth-only', '--surface-only', '--face-only', '--graphics-only', '--sandbox-only', '--hydrant-only', '--far-water-only')][string]$Case = '')
$ErrorActionPreference = 'Stop'
$repoPath = Split-Path $PSScriptRoot -Parent
Push-Location $repoPath
try {
    New-Item -ItemType Directory -Force -Path 'tests/out' | Out-Null
    $vswhere = "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe"
    $vsPath = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vsPath) { throw 'Visual Studio C++ tools not found.' }
    $devCmd = Join-Path $vsPath 'Common7/Tools/VsDevCmd.bat'
    $buildCommand = 'call "{0}" -arch=x64 -host_arch=x64 >nul && cl /nologo /utf-8 /std:c++17 /EHsc /O2 /W4 /I Engine/ThirdParty tests/FluidGpuTests.cpp tests/FluidGpuTestsSim.cpp tests/FluidGpuTestsVolume.cpp Engine/Fluid/FluidEmission.cpp Engine/Fluid/FluidMorphShape.cpp Engine/Fluid/FluidTank.cpp Engine/Fluid/FluidVolumeDomain.cpp Engine/Fluid/SlimeEngulfShape.cpp Engine/Graphics/ShadowCaster.cpp Game/Chrono/ChallengeRules.cpp Game/Chrono/ChronoRules.cpp Game/Chrono/CinematicRules.cpp Game/Chrono/CityStageRules.cpp Game/Chrono/DevourAnimation.cpp Game/Chrono/DevourBattleRules.cpp Game/Chrono/DevourGimmickRules.cpp Game/Chrono/DevourMorphRules.cpp Game/Chrono/DevourRules.cpp Game/Chrono/DevourSpillRules.cpp Game/Chrono/DevourStageRules.cpp Game/Chrono/DomainHighlight.cpp Game/Chrono/DomainRules.cpp Game/Chrono/InkRules.cpp Game/Chrono/ItemProfileRules.cpp Game/Chrono/LiquidTrail.cpp Game/Chrono/MotifRules.cpp Game/Chrono/MotifShape.cpp Game/Chrono/QuickChallenge.cpp Game/Chrono/RoomRules.cpp Game/Chrono/SlimeHydrantRules.cpp Game/Chrono/SlimeLifeRules.cpp Game/Chrono/SlimeSignalRules.cpp Game/Chrono/SlimeTentacleRules.cpp Game/Chrono/SlimeWeaponRules.cpp Game/Chrono/SlopeTownRules.cpp Game/Chrono/SwarmRules.cpp Game/Chrono/WeaponCraftRules.cpp Game/Chrono/WeaponShapeGrammar.cpp Game/Chrono/WeaponShapeMetrics.cpp Game/Chrono/WeaponShapeSdf.cpp Game/Data/GameData.cpp Game/Data/SlimeTuning.cpp /Fo:tests/out/ /Fe:tests/out/FluidGpuTests.exe /link d3d11.lib d3dcompiler.lib windowscodecs.lib ole32.lib' -f $devCmd
    & $env:ComSpec /d /s /c $buildCommand
    if ($LASTEXITCODE) { throw 'Fluid GPU test build failed.' }
    if ($Case) { & './tests/out/FluidGpuTests.exe' $Case } else { & './tests/out/FluidGpuTests.exe' }
    if ($LASTEXITCODE) { throw 'Fluid GPU regression failed.' }
} finally { Pop-Location }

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
    $command = 'call "{0}" -arch=x64 -host_arch=x64 >nul && cl /nologo /utf-8 /std:c++20 /EHsc /W4 /WX {1} /I Engine /I Engine/ThirdParty /I externals/DirectXTex tests/ControllerMenuTests.cpp tests/ControllerMenuStubs.cpp Engine/Core/Input.cpp Game/UI/GameUI.cpp Game/UI/ScaleUI.cpp Game/UI/ScaleUIPile.cpp Game/UI/CreditsUI.cpp Game/Data/GameData.cpp Game/Chrono/ChronoRules.cpp Game/Chrono/ChallengeRules.cpp Game/Chrono/DevourRules.cpp Game/Chrono/DevourStageRules.cpp Game/Chrono/SlimeLifeRules.cpp Game/Data/SlimeTuning.cpp externals/imgui/imgui.cpp externals/imgui/imgui_draw.cpp externals/imgui/imgui_tables.cpp externals/imgui/imgui_widgets.cpp /Fo:{2}/ /Fe:{2}/ControllerMenuTests.exe' -f $devCmd, $settings.Flags, $settings.Output
    & $env:ComSpec /d /s /c $command
    if ($LASTEXITCODE) { throw 'Controller menu test build failed.' }
    & "./$($settings.Output)/ControllerMenuTests.exe"
    if ($LASTEXITCODE) { throw 'Controller menu tests failed.' }
} finally { Pop-Location }

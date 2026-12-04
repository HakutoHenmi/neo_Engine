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
    $command = 'call "{0}" -arch=x64 -host_arch=x64 >nul && cl /nologo /utf-8 /std:c++20 /EHsc /W4 /WX {1} /I Engine /I Engine/ThirdParty /I Game /I Game/Scenes /I Game/Editor /I externals/imgui /I externals/DirectXTex tests/EncapsulationTests.cpp Game/Scripts/ScriptLifecycle.cpp Game/Components/CoreComponents.cpp Engine/Core/CommandHistory.cpp Engine/Core/PathUtils.cpp Engine/Core/EventSystem.cpp Game/Editor/EditorEntityReference.cpp Game/Data/GameData.cpp Game/Scripts/IScript.cpp Engine/ECS/Components.cpp Engine/Math/Matrix4x4.cpp shell32.lib ole32.lib /Fo:{2}/ /Fe:{2}/EncapsulationTests.exe' -f $devCmd, $settings.Flags, $settings.Output
    & $env:ComSpec /d /s /c $command
    if ($LASTEXITCODE) { throw 'Encapsulation test build failed.' }
    & "./$($settings.Output)/EncapsulationTests.exe"
    if ($LASTEXITCODE) { throw 'Encapsulation tests failed.' }
} finally { Pop-Location }

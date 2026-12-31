<#
LanChat 纯逻辑自动测试运行脚本（v9.0.4 M5）
用法：
  .\tools\run_tests.ps1
说明：
  * 编译并运行 tests\ 下的纯逻辑测试，不依赖界面/网络。
  * 全部通过返回 0；任一失败返回 1（供 M7 打包前门禁调用）。
  * 测试产物放在 build\tests\ 独立子目录，避免覆盖共享 build\ 里的 GBK 头文件副本。
#>
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$Root = $PSCommandPath | Split-Path -Parent | Split-Path -Parent
$Root = [IO.Path]::GetFullPath($Root).TrimEnd('\')
$ToolDir = 'D:\msys64\mingw64\bin'
$Gpp = Join-Path $ToolDir 'g++.exe'
if (-not (Test-Path -LiteralPath $Gpp)) { throw "找不到工具链：$Gpp" }
$env:PATH = "$ToolDir;" + $env:PATH

$Build = Join-Path $Root 'build'
$TestBuild = Join-Path $Build 'tests'
if (-not (Test-Path $TestBuild)) { New-Item -ItemType Directory -Path $TestBuild -Force | Out-Null }

# 测试独立目录：头文件副本与测试 exe 都不放共享 build\，避免污染 GBK 编译副本。
Copy-Item (Join-Path $Root 'src\common\lc_util.h') (Join-Path $TestBuild 'lc_util.h') -Force
Copy-Item (Join-Path $Root 'src\common\lc_update.h') (Join-Path $TestBuild 'lc_update.h') -Force
Copy-Item (Join-Path $Root 'src\common\lc_wincompat.h') (Join-Path $TestBuild 'lc_wincompat.h') -Force

Push-Location $TestBuild
try {
    Write-Host '[tests] 编译纯逻辑测试...'
    & $Gpp '-std=c++11' '-O2' '-I.' '-finput-charset=UTF-8' '-fexec-charset=UTF-8' `
        '..\..\tests\lc_logic_tests.cpp' '-o' 'lc_logic_tests.exe' '-static'
    if ($LASTEXITCODE -ne 0) { throw "测试编译失败（exit=$LASTEXITCODE）" }

    Write-Host '[tests] 运行纯逻辑测试...'
    & '.\lc_logic_tests.exe'
    if ($LASTEXITCODE -ne 0) { throw "测试未全部通过（exit=$LASTEXITCODE）" }
    Write-Host '[tests] 全部通过'
}
finally { Pop-Location }

# AkieGUI 主机测试（直接调用 GCC/Clang，不依赖 CMake）
# 用法：pwsh tests/run_tests.ps1
# 编码：本文件必须保存为 UTF-8 with BOM，Windows PowerShell 5 才能正确解析中文注释
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $root 'build-tests'
New-Item -ItemType Directory -Force $out | Out-Null

$gcc = if ($env:CC) { $env:CC } else { 'gcc' }
$inc = @(
    "-I$root",
    "-I$root\Core\Inc",
    "-I$root\Common\Inc",
    "-I$root\Widget",
    "-I$root\Widget\Button",
    "-I$root\Widget\Label",
    "-I$root\Widget\Image",
    "-I$root\Widget\Progress",
    "-I$root\Fonts"
)
$lib = @(
    "$root\Core\Src\akiegui_core.c",
    "$root\Core\Src\akiegui_memory.c",
    "$root\Common\Src\akiegui_error.c",
    "$root\Common\Src\akiegui_draw.c",
    "$root\Common\Src\akiegui_touch.c",
    "$root\Widget\akiegui_widget.c",
    "$root\Widget\Button\akiegui_button.c",
    "$root\Widget\Label\akiegui_label.c",
    "$root\Widget\Image\akiegui_image.c",
    "$root\Widget\Progress\akiegui_progress.c",
    "$root\Fonts\akiegui_font_ascii.c",
    "$root\Fonts\akiegui_font_chinese.c"
)

function Build-And-Run([string]$name, [string[]]$defs = @(), [string]$sourceName = '') {
    if (-not $sourceName) { $sourceName = $name }
    $exe = Join-Path $out "$name.exe"
    $gccArgs = @('-std=c11', '-g', '-O0', '-Wall', '-Wextra',
              '-Wno-unused-parameter', '-Wno-sign-compare') + $defs + $inc +
            @('-include', "$root\tests\host\akiegui_host_port.h",
              "$root\tests\$sourceName.c") + $lib + @('-o', $exe)
    & $gcc @gccArgs
    if ($LASTEXITCODE -ne 0) { throw "compile failed: $name" }
    & $exe
    if ($LASTEXITCODE -ne 0) { throw "test failed: $name" }
    Write-Host "  -> $name OK" -ForegroundColor Green
}

Build-And-Run 'test_memory'
Build-And-Run 'test_error'
Build-And-Run 'test_error_trace' @('-DAKIEGUI_ERROR_TRACE=1') 'test_error'
Build-And-Run 'test_draw'
Build-And-Run 'test_zorder'
Build-And-Run 'test_fb'
Build-And-Run 'test_fb_double' @('-DAKIEGUI_DOUBLE_BUFFER_MODE=1')
Build-And-Run 'test_config'
Build-And-Run 'test_config_24' @('-DAKIEGUI_LCD_WIDTH=64', '-DAKIEGUI_LCD_HEIGHT=32', '-DAKIEGUI_LCD_BPP=24', '-DAKI_CONFIG_TEST_24BPP=1') 'test_config'
Build-And-Run 'test_config_override' @('-DAKIEGUI_LCD_WIDTH=128', '-DAKIEGUI_LCD_HEIGHT=64', '-DAKIEGUI_LCD_BPP=32', '-DAKI_CONFIG_TEST_OVERRIDE=1') 'test_config'

# 非法 BPP（如 8bpp）必须编译失败：以目标文件是否生成判定，避免 PowerShell 把预期错误当成脚本失败
$probePath = Join-Path -Path $out -ChildPath 'config_invalid_bpp_probe.o'
Remove-Item -LiteralPath $probePath -ErrorAction SilentlyContinue
$ErrorActionPreference = 'SilentlyContinue'
& $gcc @inc '-DAKIEGUI_LCD_BPP=8' '-c' "$root\tests\config_24_probe.c" '-o' $probePath 2> $null
$ErrorActionPreference = 'Stop'
if (Test-Path -LiteralPath $probePath) { throw 'config_invalid_bpp_rejected: invalid bpp unexpectedly compiled' }
Write-Host '  -> config_invalid_bpp_rejected OK' -ForegroundColor Green

# C++ 头文件兼容检查（g++ 存在时；可用 GXX 环境变量指定路径）
$gxxPath = $env:GXX
if (-not $gxxPath) {
    $gxxCmd = Get-Command g++ -ErrorAction SilentlyContinue
    if ($gxxCmd) { $gxxPath = $gxxCmd.Source }
}
if ($gxxPath) {
    & $gxxPath -std=c++11 -Wall -Wextra @inc '-include' "$root\tests\host\akiegui_host_port.h" -c "$root\tests\cpp_compile_check.cpp" -o "$out\cpp_compile_check.o"
    if ($LASTEXITCODE -ne 0) { throw 'C++ header check failed' }
    Write-Host '  -> C++ header check OK' -ForegroundColor Green
} else {
    Write-Host '  -> g++ not found, skip C++ header check' -ForegroundColor Yellow
}

# ARM 移植层编译检查（工具链存在时；可用 ARM_GCC 环境变量指定路径）
$armPath = $env:ARM_GCC
if (-not $armPath) {
    $armCmd = Get-Command arm-none-eabi-gcc -ErrorAction SilentlyContinue
    if ($armCmd) { $armPath = $armCmd.Source }
}
if ($armPath) {
    foreach ($cpu in @('cortex-m0', 'cortex-m4', 'cortex-m33')) {
        $armArgs = @("-mcpu=$cpu", '-mthumb', '-std=c11', '-Os') + $inc + @(
            '-c', "$root\tests\port\arm_compile_check.c", '-o', "$out\port_$cpu.o")
        & $armPath @armArgs
        if ($LASTEXITCODE -ne 0) { throw "arm port check failed: $cpu" }
        Write-Host "  -> port check $cpu OK" -ForegroundColor Green
    }
} else {
    Write-Host '  -> arm-none-eabi-gcc not found, skip ARM port check' -ForegroundColor Yellow
}

Write-Host 'ALL TESTS PASSED' -ForegroundColor Green

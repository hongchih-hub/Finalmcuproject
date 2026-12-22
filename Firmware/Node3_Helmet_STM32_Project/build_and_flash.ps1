param(
  [switch]$Flash
)

$ErrorActionPreference = "Stop"

$gccBin = "C:\ST\STM32CubeIDE_2.2.0\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.14.3.rel1.win32_1.0.100.202602081740\tools\bin"
$progCli = "C:\ST\STM32CubeIDE_2.2.0\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_2.2.500.202603051304\tools\bin\STM32_Programmer_CLI.exe"
$cubeRepo = "C:\Users\darkm\STM32Cube\Repository\STM32Cube_FW_G4_V1.6.3"

$gcc = Join-Path $gccBin "arm-none-eabi-gcc.exe"
$objcopy = Join-Path $gccBin "arm-none-eabi-objcopy.exe"
$size = Join-Path $gccBin "arm-none-eabi-size.exe"

$projDir = $PSScriptRoot
$buildDir = Join-Path $env:TEMP "LumiScout_Node3_STM32_Build"
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null

$incFlags = @(
  "-I$projDir\Core\Inc",
  "-I$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Inc",
  "-I$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Inc\Legacy",
  "-I$cubeRepo\Drivers\CMSIS\Device\ST\STM32G4xx\Include",
  "-I$cubeRepo\Drivers\CMSIS\Include"
)

$cFlags = @(
  "-mcpu=cortex-m4", "-mthumb", "-mfpu=fpv4-sp-d16", "-mfloat-abi=hard",
  "-DUSE_HAL_DRIVER", "-DSTM32G474xx",
  "-Os", "-Wall", "-Wextra", "-ffunction-sections", "-fdata-sections", "-std=gnu11"
)

$tpl = "$cubeRepo\Projects\NUCLEO-G474RE\Templates"
$cSources = @(
  "$projDir\Core\Src\main.c",
  "$projDir\Core\Src\stm32g4xx_hal_msp.c",
  "$projDir\Core\Src\stm32g4xx_it.c",
  "$tpl\Src\system_stm32g4xx.c",
  "$tpl\STM32CubeIDE\Example\User\syscalls.c",
  "$tpl\STM32CubeIDE\Example\User\sysmem.c",
  "$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Src\stm32g4xx_hal.c",
  "$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Src\stm32g4xx_hal_cortex.c",
  "$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Src\stm32g4xx_hal_dma.c",
  "$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Src\stm32g4xx_hal_dma_ex.c",
  "$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Src\stm32g4xx_hal_exti.c",
  "$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Src\stm32g4xx_hal_flash.c",
  "$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Src\stm32g4xx_hal_flash_ex.c",
  "$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Src\stm32g4xx_hal_flash_ramfunc.c",
  "$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Src\stm32g4xx_hal_gpio.c",
  "$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Src\stm32g4xx_hal_pwr.c",
  "$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Src\stm32g4xx_hal_pwr_ex.c",
  "$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Src\stm32g4xx_hal_rcc.c",
  "$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Src\stm32g4xx_hal_rcc_ex.c",
  "$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Src\stm32g4xx_hal_tim.c",
  "$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Src\stm32g4xx_hal_tim_ex.c",
  "$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Src\stm32g4xx_hal_uart.c",
  "$cubeRepo\Drivers\STM32G4xx_HAL_Driver\Src\stm32g4xx_hal_uart_ex.c"
)

$startupSrc = "$tpl\STM32CubeIDE\Example\Startup\startup_stm32g474retx.s"
$linkerScript = "$tpl\STM32CubeIDE\STM32G474RETX_FLASH.ld"

$objs = @()
foreach ($src in $cSources) {
  $objName = [System.IO.Path]::GetFileNameWithoutExtension($src) + ".o"
  $objPath = Join-Path $buildDir $objName
  & $gcc @cFlags @incFlags -c $src -o $objPath
  if ($LASTEXITCODE -ne 0) { throw "Compile failed: $src" }
  $objs += $objPath
}

$startupObj = Join-Path $buildDir "startup_stm32g474retx.o"
& $gcc -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -c $startupSrc -o $startupObj
if ($LASTEXITCODE -ne 0) { throw "Assemble failed: $startupSrc" }
$objs += $startupObj

$elf = Join-Path $buildDir "Node3_Helmet_STM32.elf"
$bin = Join-Path $buildDir "Node3_Helmet_STM32.bin"

& $gcc -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard `
  "-specs=nano.specs" -T $linkerScript "-Wl,--gc-sections" `
  "-Wl,-Map=$buildDir\Node3_Helmet_STM32.map" `
  @objs -lc -lm -o $elf
if ($LASTEXITCODE -ne 0) { throw "Link failed" }

& $objcopy -O binary $elf $bin
if ($LASTEXITCODE -ne 0) { throw "Objcopy failed" }

Write-Output "=== Build Succeeded ==="
& $size $elf
Write-Output "ELF: $elf"
Write-Output "BIN: $bin"

if ($Flash) {
  Write-Output "=== Flashing via ST-LINK (SWD) ==="
  & $progCli -c port=SWD -w $elf -v -rst
  if ($LASTEXITCODE -ne 0) { throw "Flash failed" }
}

#!/usr/bin/env bash
set -eu
cube=${1:?Supply the STM32CubeU5 checkout path}
build=${2:?Supply an output directory}
mkdir -p "$build"
hal="$cube/Drivers/STM32U5xx_HAL_Driver/Inc"
cmsis="$cube/Drivers/CMSIS"
cp "$hal/stm32u5xx_hal_conf_template.h" "$build/stm32u5xx_hal_conf.h"
arm-none-eabi-gcc -std=c11 -mcpu=cortex-m33 -mthumb -Wall -Wextra -Werror \
  -DSTM32U585xx -DUSE_HAL_DRIVER -I"$build" -I"$hal" \
  -I"$cmsis/Include" -I"$cmsis/Device/ST/STM32U5xx/Include" -Igen3/common \
  -c gen3/controller/stm32_uart_link.c -o "$build/stm32_uart_link.o"

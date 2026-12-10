#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C

cube=${1:?Supply the pinned STM32CubeU5 checkout path}
build=${2:?Supply an output directory}
source_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
cmsis="$cube/Drivers/CMSIS"
device="$cmsis/Device/ST/STM32U5xx"

if [[ $(git -C "$cube" rev-parse HEAD) != d88042df24f16799957c24f00c2b234c9e306188 ||
      $(git -C "$device" rev-parse HEAD) != 624374fa1e21ca195d6f2102ac0caaa50d0ea4c8 ]]; then
  echo "Use STM32CubeU5 v1.9.0 and its pinned CMSIS device submodule." >&2
  exit 1
fi

mkdir -p "$build"
cpu=(-mcpu=cortex-m33 -mthumb -mfloat-abi=soft)
flags=(-std=c11 -Os -g -ffreestanding -ffunction-sections -fdata-sections -fno-unwind-tables
       -fno-asynchronous-unwind-tables -Wall -Wextra -Werror -DSTM32U585xx
       -I"$cmsis/Include" -I"$device/Include")
arm-none-eabi-gcc "${cpu[@]}" -g -c "$device/Source/Templates/gcc/startup_stm32u585xx.s" \
  -o "$build/startup.o"
arm-none-eabi-gcc "${cpu[@]}" "${flags[@]}" -c "$device/Source/Templates/system_stm32u5xx.c" \
  -o "$build/system.o"
arm-none-eabi-gcc "${cpu[@]}" "${flags[@]}" -c "$source_dir/main.c" -o "$build/main.o"

elf="$build/stm32u585-reference.elf"
map="$build/stm32u585-reference.map"
arm-none-eabi-gcc "${cpu[@]}" -nostdlib -T "$source_dir/reference.ld" -Wl,--gc-sections \
  "-Wl,-Map=$map" "$build/startup.o" "$build/system.o" "$build/main.o" -o "$elf"
test -s "$map"
python3 "$source_dir/check_elf.py" "$elf"
arm-none-eabi-size "$elf"

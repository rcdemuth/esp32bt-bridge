#!/usr/bin/env bash
# One-command builder for esp32bt-bridge.
#
#   ./build.sh                     Build the default target (bluesmirf-v2) -> build/bluesmirf-v2/
#   ./build.sh <target> [...]      Build specific targets (see --list)
#   ./build.sh all                 Every board + the BlueSMiRF test sketches + host tests
#   ./build.sh boards              Every board
#   ./build.sh tools               The BlueSMiRF test sketches (HardwareTest, Buttons, SerialToSerialBT)
#   ./build.sh test                Host-side unit tests (needs g++)
#   ./build.sh web                 The React companion web app (npm) -> dist/
#   ./build.sh --list              List targets
#   ./build.sh --setup             Only install the pinned toolchain (used by the devcontainer and CI)
#   ./build.sh --clean [targets]   Remove build output and caches first
#
# Outputs per board target (build/<target>/):
#   esp32bt-bridge_<target>_<ver>.bin        App image. Use for OTA (ATU) or flash at 0x10000.
#   esp32bt-bridge_<target>_<ver>_FULL.bin   Bootloader + partitions + app. Flash at 0x0 on a blank board.
#   bootloader.bin, partitions.bin, boot_app0.bin, SHA256SUMS.txt, flash_args.txt (esptool offsets)
#
# Environment overrides:
#   FIRMWARE_VERSION_MAJOR / FIRMWARE_VERSION_MINOR   Version baked into the firmware (default 99.99 = developer build)
#   DEBUG_LEVEL          none | error | warn | info | debug | verbose (default none)
#   EXTRA_CPPFLAGS       Extra compiler flags, e.g. "-DOTA_FIRMWARE_JSON_URL=\"https://...\""
#   ARDUINO_CLI          Path to arduino-cli (default: on PATH, else installed into ./.tools)
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$REPO_ROOT"

# ---- Pinned toolchain (docs/UPSTREAMS.md explains each pin) ------------------------------------------------
ESP32_CORE_VERSION="3.0.7"   # Same core as SparkFun RTK Everywhere v3.5
ESP32_INDEX_URL="https://espressif.github.io/arduino-esp32/package_esp32_index.json"
LIBRARIES=(
  "JC_Button@2.1.2"       # Same pin as BlueSMiRF-v2 and RTK Everywhere v3.5
  "ArduinoJson@7.4.2"     # Same pin as RTK Everywhere v3.5. Firmware update manifest.
)
ARDUINO_CLI_VERSION="1.6.1"
DEFAULT_TARGET="bluesmirf-v2"

FIRMWARE_VERSION_MAJOR="${FIRMWARE_VERSION_MAJOR:-99}"
FIRMWARE_VERSION_MINOR="${FIRMWARE_VERSION_MINOR:-99}"
DEBUG_LEVEL="${DEBUG_LEVEL:-none}"
EXTRA_CPPFLAGS="${EXTRA_CPPFLAGS:-}"

OUT_ROOT="$REPO_ROOT/build"
CACHE_ROOT="$REPO_ROOT/.build-cache"
SKETCH="Firmware/BlueSMiRF-v2"

BOARD_TARGETS=(bluesmirf-v2 esp32-devkit esp32s3-devkit esp32c3-devkit esp32c6-devkit)
TOOL_TARGETS=(HardwareTest Buttons SerialToSerialBT)

log() { printf '\033[1;34m==>\033[0m %s\n' "$*"; }
die() { printf '\033[1;31mERROR:\033[0m %s\n' "$*" >&2; exit 1; }

# ---- Board build settings (pins live in Firmware/BlueSMiRF-v2/src/BridgeCore/BoardTable.h) -----------------
# Sets: FQBN CHIP BOARD_DEFINE PARTITIONS_CSV APP_MAX FLASH_SIZE BOOTLOADER_ADDR
board_config() {
  case "$1" in
    bluesmirf-v2)
      # ESP32-PICO-MINI-02: 8 MB flash, 2 MB PSRAM. FlashSize=8M is required: app1 sits at 0x3D0000.
      FQBN="esp32:esp32:esp32:FlashSize=8M,PSRAM=enabled,DebugLevel=${DEBUG_LEVEL}"
      CHIP=esp32; BOARD_DEFINE=BRIDGE_BOARD_BLUESMIRF_V2
      PARTITIONS_CSV="Firmware/BlueSMiRF_Partitions.csv"; APP_MAX=3932160   # 0x3C0000
      FLASH_SIZE=8MB; BOOTLOADER_ADDR=0x1000 ;;
    esp32-devkit)
      FQBN="esp32:esp32:esp32:FlashSize=4M,PSRAM=disabled,DebugLevel=${DEBUG_LEVEL}"
      CHIP=esp32; BOARD_DEFINE=BRIDGE_BOARD_ESP32_DEVKIT
      PARTITIONS_CSV="Firmware/Bridge_Partitions_4MB.csv"; APP_MAX=2031616   # 0x1F0000
      FLASH_SIZE=4MB; BOOTLOADER_ADDR=0x1000 ;;
    esp32s3-devkit)
      # DevKitC-1 modules have octal PSRAM (N8R8, N16R8). Boards without it boot fine (PSRAM not found is ignored).
      FQBN="esp32:esp32:esp32s3:FlashSize=4M,PSRAM=opi,CDCOnBoot=default,DebugLevel=${DEBUG_LEVEL}"
      CHIP=esp32s3; BOARD_DEFINE=BRIDGE_BOARD_ESP32S3_DEVKIT
      PARTITIONS_CSV="Firmware/Bridge_Partitions_4MB.csv"; APP_MAX=2031616
      FLASH_SIZE=4MB; BOOTLOADER_ADDR=0x0 ;;
    esp32c3-devkit)
      FQBN="esp32:esp32:esp32c3:FlashSize=4M,CDCOnBoot=default,DebugLevel=${DEBUG_LEVEL}"
      CHIP=esp32c3; BOARD_DEFINE=BRIDGE_BOARD_ESP32C3_DEVKIT
      PARTITIONS_CSV="Firmware/Bridge_Partitions_4MB.csv"; APP_MAX=2031616
      FLASH_SIZE=4MB; BOOTLOADER_ADDR=0x0 ;;
    esp32c6-devkit)
      FQBN="esp32:esp32:esp32c6:FlashSize=4M,CDCOnBoot=default,DebugLevel=${DEBUG_LEVEL}"
      CHIP=esp32c6; BOARD_DEFINE=BRIDGE_BOARD_ESP32C6_DEVKIT
      PARTITIONS_CSV="Firmware/Bridge_Partitions_4MB.csv"; APP_MAX=2031616
      FLASH_SIZE=4MB; BOOTLOADER_ADDR=0x0 ;;
    *) return 1 ;;
  esac
}

is_board() { local b; for b in "${BOARD_TARGETS[@]}"; do [[ "$b" == "$1" ]] && return 0; done; return 1; }
is_tool() { local t; for t in "${TOOL_TARGETS[@]}"; do [[ "$t" == "$1" ]] && return 0; done; return 1; }

# ---- Toolchain setup ----------------------------------------------------------------------------------------
find_arduino_cli() {
  if [[ -n "${ARDUINO_CLI:-}" ]]; then return; fi
  if command -v arduino-cli >/dev/null 2>&1; then
    ARDUINO_CLI="$(command -v arduino-cli)"
  elif [[ -x "$REPO_ROOT/.tools/arduino-cli" ]]; then
    ARDUINO_CLI="$REPO_ROOT/.tools/arduino-cli"
  else
    log "Installing arduino-cli ${ARDUINO_CLI_VERSION} into .tools/"
    mkdir -p "$REPO_ROOT/.tools"
    curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh \
      | BINDIR="$REPO_ROOT/.tools" sh -s "${ARDUINO_CLI_VERSION}"
    ARDUINO_CLI="$REPO_ROOT/.tools/arduino-cli"
  fi
}

cli() { "$ARDUINO_CLI" --additional-urls "$ESP32_INDEX_URL" "$@"; }

lib_installed() { # name version
  cli lib list --format json 2>/dev/null | python3 -c "
import json,sys
d=json.load(sys.stdin)
libs=d.get('installed_libraries',[]) if isinstance(d,dict) else d
sys.exit(0 if any(l['library']['name']==sys.argv[1] and l['library']['version']==sys.argv[2] for l in libs) else 1)" "$1" "$2"
}

setup_toolchain() {
  find_arduino_cli
  log "Using $("$ARDUINO_CLI" version)"

  local installed
  installed="$(cli core list 2>/dev/null | awk '$1=="esp32:esp32"{print $2}')"
  if [[ "$installed" != "$ESP32_CORE_VERSION" ]]; then
    log "Installing esp32:esp32@${ESP32_CORE_VERSION} (currently: ${installed:-none})"
    cli core update-index
    cli core install "esp32:esp32@${ESP32_CORE_VERSION}"
  fi

  local lib missing=()
  for lib in "${LIBRARIES[@]}"; do
    lib_installed "${lib%@*}" "${lib#*@}" || missing+=("$lib")
  done
  if [[ ${#missing[@]} -gt 0 ]]; then
    log "Installing pinned libraries: ${missing[*]}"
    cli lib update-index
    cli lib install --no-deps "${missing[@]}"
  fi
}

esptool_cmd() {
  local data_dir tool
  data_dir="$("$ARDUINO_CLI" config get directories.data 2>/dev/null || echo "$HOME/.arduino15")"
  tool="$(ls -d "$data_dir"/packages/esp32/tools/esptool_py/*/ 2>/dev/null | sort -V | tail -1)"
  # Linux packages ship esptool.py (+ an esptool/ package dir); Windows/macOS packages may ship a binary
  if [[ -f "${tool}esptool.py" ]]; then echo "python3 ${tool}esptool.py"; else echo "${tool}esptool"; fi
}

# ---- Build one board target ---------------------------------------------------------------------------------
build_board() {
  local target="$1"
  board_config "$target" || die "Unknown board '$target'"

  local ver="v${FIRMWARE_VERSION_MAJOR}.${FIRMWARE_VERSION_MINOR}"
  local work="$CACHE_ROOT/$target" out="$OUT_ROOT/$target"
  local name="esp32bt-bridge_${target}_${ver}"
  mkdir -p "$work" "$out"

  # The core copies <build.path>/partitions.csv only if it does not exist, so placing ours there selects it
  # without modifying the installed core. A partitions.csv in the sketch folder (Arduino IDE instructions) would
  # override it for every board.
  [[ -f "$SKETCH/partitions.csv" ]] && die "Remove $SKETCH/partitions.csv: it overrides the per-board partition table"
  cp "$PARTITIONS_CSV" "$work/partitions.csv"

  # Core 3.x keeps "-MMD -c" in compiler.cpp.extra_flags (platform.txt), so it must stay at the front
  local flags="-MMD -c -DFIRMWARE_VERSION_MAJOR=${FIRMWARE_VERSION_MAJOR} -DFIRMWARE_VERSION_MINOR=${FIRMWARE_VERSION_MINOR} -DBRIDGE_BOARD=${BOARD_DEFINE} ${EXTRA_CPPFLAGS}"

  log "[$target] Compiling ($FQBN, core ${ESP32_CORE_VERSION}, firmware ${ver})"
  cli compile --fqbn "$FQBN" --build-path "$work" --warnings default \
    --build-property "compiler.cpp.extra_flags=${flags}" \
    --build-property "upload.maximum_size=${APP_MAX}" \
    "$SKETCH"

  local data_dir core_path
  data_dir="$("$ARDUINO_CLI" config get directories.data 2>/dev/null || echo "$HOME/.arduino15")"
  core_path="$data_dir/packages/esp32/hardware/esp32/${ESP32_CORE_VERSION}"

  rm -f "$out"/*.bin "$out/SHA256SUMS.txt"
  cp "$work/BlueSMiRF-v2.ino.bin" "$out/${name}.bin"
  cp "$work/BlueSMiRF-v2.ino.bootloader.bin" "$out/bootloader.bin"
  cp "$work/BlueSMiRF-v2.ino.partitions.bin" "$out/partitions.bin"
  cp "$core_path/tools/partitions/boot_app0.bin" "$out/boot_app0.bin"

  log "[$target] Merging single flashable image (flash at 0x0)"
  # shellcheck disable=SC2046
  $(esptool_cmd) --chip "$CHIP" merge_bin -o "$out/${name}_FULL.bin" \
    --flash_mode keep --flash_freq keep --flash_size "$FLASH_SIZE" \
    "$BOOTLOADER_ADDR" "$out/bootloader.bin" \
    0x8000 "$out/partitions.bin" \
    0xe000 "$out/boot_app0.bin" \
    0x10000 "$out/${name}.bin" >/dev/null

  cat > "$out/flash_args.txt" <<EOF
# esptool.py --chip $CHIP --baud 921600 write_flash <these args>
$BOOTLOADER_ADDR bootloader.bin
0x8000 partitions.bin
0xe000 boot_app0.bin
0x10000 ${name}.bin
# or, for a blank board: 0x0 ${name}_FULL.bin
EOF

  local size
  size=$(stat -c %s "$out/${name}.bin")
  log "[$target] App image ${size} bytes of ${APP_MAX} ($(( size * 100 / APP_MAX ))%)"
  (cd "$out" && sha256sum ./*.bin > SHA256SUMS.txt)
  log "[$target] Done -> build/$target/"
}

# ---- Build one of the BlueSMiRF test sketches ---------------------------------------------------------------
build_tool() {
  local target="$1"
  local work="$CACHE_ROOT/tools-$target" out="$OUT_ROOT/tools/$target"
  mkdir -p "$work" "$out"
  log "[$target] Compiling BlueSMiRF test sketch"
  cli compile --fqbn "esp32:esp32:esp32:FlashSize=8M,PSRAM=enabled,DebugLevel=${DEBUG_LEVEL}" \
    --build-path "$work" --warnings default "Firmware/$target"
  cp "$work/$target.ino.bin" "$out/$target.bin"
  cp "$work/$target.ino.merged.bin" "$out/${target}_FULL.bin" 2>/dev/null || true
  log "[$target] Done -> build/tools/$target/"
}

run_tests() {
  command -v g++ >/dev/null 2>&1 || die "g++ not found (needed for host tests)"
  log "[test] Host unit tests"
  bash tests/host/run.sh
}

build_web() {
  command -v npm >/dev/null 2>&1 || die "npm not found (Node.js 20+ required for the web app)"
  log "[web] Building React companion app"
  if [[ -f package-lock.json ]]; then npm ci --no-audit --no-fund; else npm install --no-audit --no-fund; fi
  npm run build
  log "[web] Done -> dist/"
}

# ---- Argument handling --------------------------------------------------------------------------------------
clean=0; targets=()
for arg in "$@"; do
  case "$arg" in
    -h|--help) sed -n '2,25p' "$0"; exit 0 ;;
    --list) printf '%s\n' "${BOARD_TARGETS[@]}" "${TOOL_TARGETS[@]}" test web; exit 0 ;;
    --setup) setup_toolchain; exit 0 ;;
    --clean) clean=1 ;;
    all) targets+=("${BOARD_TARGETS[@]}" "${TOOL_TARGETS[@]}" test) ;;
    boards) targets+=("${BOARD_TARGETS[@]}") ;;
    tools) targets+=("${TOOL_TARGETS[@]}") ;;
    -*) die "Unknown option: $arg (try --help)" ;;
    *) targets+=("$arg") ;;
  esac
done
[[ ${#targets[@]} -eq 0 ]] && targets=("$DEFAULT_TARGET")

if [[ $clean -eq 1 ]]; then
  for t in "${targets[@]}"; do rm -rf "$OUT_ROOT/$t" "$CACHE_ROOT/$t" "$CACHE_ROOT/tools-$t"; done
fi

needs_toolchain=0
for t in "${targets[@]}"; do
  if is_board "$t" || is_tool "$t"; then needs_toolchain=1;
  elif [[ "$t" != "test" && "$t" != "web" ]]; then die "Unknown target '$t'. Targets: $(./build.sh --list | tr '\n' ' ')"; fi
done
[[ $needs_toolchain -eq 1 ]] && setup_toolchain

for t in "${targets[@]}"; do
  if is_board "$t"; then build_board "$t"
  elif is_tool "$t"; then build_tool "$t"
  elif [[ "$t" == "test" ]]; then run_tests
  elif [[ "$t" == "web" ]]; then build_web
  fi
done

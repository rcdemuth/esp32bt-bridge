#!/usr/bin/env bash
# One-command builder for every firmware target in this repo.
#
#   ./build.sh                    Build the default target (BlueSMiRF-v2) -> build/BlueSMiRF-v2/
#   ./build.sh <target> [...]     Build specific targets (any folder under Firmware/ holding <name>/<name>.ino)
#   ./build.sh all                Build every target
#   ./build.sh web                Build the React companion web app (npm) -> dist/
#   ./build.sh --list             List targets
#   ./build.sh --setup            Only install the pinned toolchain (used by the devcontainer)
#   ./build.sh --clean [targets]  Remove build output and caches first
#
# Per-target settings live in Firmware/<target>/build.conf (optional, sourced by bash). Supported keys:
#   FQBN, PARTITIONS_CSV, APP_PARTITION_SIZE, FLASH_SIZE, OUTPUT_NAME
# Targets without build.conf build for a stock "ESP32 Dev Module" (4MB flash, default partitions).
#
# Outputs per target (build/<target>/):
#   <OUTPUT_NAME>_<ver>.bin        App image. Use for OTA, or flash at 0x10000.
#   <OUTPUT_NAME>_<ver>_FULL.bin   Merged image (bootloader + partitions + boot_app0 + app). Flash at 0x0.
#   bootloader.bin / partitions.bin / boot_app0.bin (for esptool at 0x1000 / 0x8000 / 0xe000), SHA256SUMS.txt
#
# Environment overrides:
#   ESP32_CORE_VERSION   arduino-esp32 core version (default matches upstream SparkFun BlueSMiRF CI: 2.0.11)
#   FIRMWARE_VERSION_MAJOR / FIRMWARE_VERSION_MINOR   Version baked into firmware (default 1 / 1)
#   DEBUG_LEVEL          none | error | warn | info | debug | verbose (default none)
#   ARDUINO_CLI          Path to arduino-cli (default: on PATH, else installed into ./.tools)
#   EXTRA_CPPFLAGS       Extra compiler defines, e.g. "-DCOMPILE_IMU -DIMU_TYPE=1" (see docs/hardware/IMU_DRIVER.md)
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$REPO_ROOT"

# ---- Pinned toolchain (see docs/UPSTREAMS.md for where each pin comes from) -----------------------------
ESP32_CORE_VERSION="${ESP32_CORE_VERSION:-2.0.11}"
ESP32_INDEX_URL="https://espressif.github.io/arduino-esp32/package_esp32_index.json"
LIBRARIES=(
  "JC_Button@2.1.2"        # same pin in BlueSMiRF-v2 and RTK Everywhere v3.5
  "ESP32_BleSerial@2.0.1"  # v2 API (local port); upstream BlueSMiRF still uses 1.0.4
  "ESP32-OTA-Pull@1.0.0"   # same pin in BlueSMiRF-v2 and RTK Everywhere v3.5
  "ArduinoJson@7.4.2"      # ESP32-OTA-Pull dependency, pinned as in RTK Everywhere v3.5
)
ARDUINO_CLI_VERSION="1.6.1"
DEFAULT_TARGET="BlueSMiRF-v2"

FIRMWARE_VERSION_MAJOR="${FIRMWARE_VERSION_MAJOR:-1}"
FIRMWARE_VERSION_MINOR="${FIRMWARE_VERSION_MINOR:-1}"
DEBUG_LEVEL="${DEBUG_LEVEL:-none}"

OUT_ROOT="$REPO_ROOT/build"
CACHE_ROOT="$REPO_ROOT/.build-cache"

log() { printf '\033[1;34m==>\033[0m %s\n' "$*"; }
die() { printf '\033[1;31mERROR:\033[0m %s\n' "$*" >&2; exit 1; }

list_targets() {
  local d
  for d in Firmware/*/; do
    d="${d%/}"; d="${d#Firmware/}"
    [[ -f "Firmware/$d/$d.ino" ]] && echo "$d"
  done
}

# ---- Toolchain setup ----------------------------------------------------------------------------------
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

  # The 2.0.x core runs esptool.py with the system python on Linux, which needs pyserial
  if ! python3 -c "import serial" >/dev/null 2>&1; then
    log "Installing pyserial (required by esptool.py)"
    python3 -m pip install --user --quiet pyserial 2>/dev/null \
      || python3 -m pip install --user --quiet --break-system-packages pyserial
  fi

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

# ---- Build one firmware target ------------------------------------------------------------------------
build_target() {
  local target="$1"
  local sketch="Firmware/$target"
  [[ -f "$sketch/$target.ino" ]] || die "Unknown target '$target'. Targets: $(list_targets | tr '\n' ' ')"

  # Defaults: stock ESP32 Dev Module
  local FQBN="esp32:esp32:esp32:DebugLevel=${DEBUG_LEVEL}"
  local PARTITIONS_CSV="" APP_PARTITION_SIZE="" FLASH_SIZE="4MB" OUTPUT_NAME="$target"
  if [[ -f "$sketch/build.conf" ]]; then
    # shellcheck disable=SC1090
    source "$sketch/build.conf"
  fi

  local ver="v${FIRMWARE_VERSION_MAJOR}.${FIRMWARE_VERSION_MINOR}"
  local work="$CACHE_ROOT/$target" out="$OUT_ROOT/$target"
  mkdir -p "$work" "$out"

  local props=(--build-property "compiler.cpp.extra_flags=-DFIRMWARE_VERSION_MAJOR=${FIRMWARE_VERSION_MAJOR} -DFIRMWARE_VERSION_MINOR=${FIRMWARE_VERSION_MINOR} ${EXTRA_CPPFLAGS:-}")
  if [[ -n "$PARTITIONS_CSV" ]]; then
    # Feed the custom partition table to the core without modifying the installed core:
    # platform.txt skips its own partition copy when <build.path>/partitions.csv already exists.
    cp "$PARTITIONS_CSV" "$work/partitions.csv"
  else
    rm -f "$work/partitions.csv"
  fi
  [[ -n "$APP_PARTITION_SIZE" ]] && props+=(--build-property "upload.maximum_size=${APP_PARTITION_SIZE}")

  log "[$target] Compiling ($FQBN, core ${ESP32_CORE_VERSION}, firmware ${ver})"
  cli compile --fqbn "$FQBN" --build-path "$work" --warnings default "${props[@]}" "$sketch"

  local data_dir core_path esptool
  data_dir="$("$ARDUINO_CLI" config get directories.data 2>/dev/null || echo "$HOME/.arduino15")"
  core_path="$data_dir/packages/esp32/hardware/esp32/${ESP32_CORE_VERSION}"
  esptool="$(ls "$data_dir"/packages/esp32/tools/esptool_py/*/esptool.py | sort -V | tail -1)"

  local app="$out/${OUTPUT_NAME}_${ver}.bin" full="$out/${OUTPUT_NAME}_${ver}_FULL.bin"
  rm -f "$out"/*.bin "$out/SHA256SUMS.txt"
  cp "$work/$target.ino.bin" "$app"
  cp "$work/$target.ino.bootloader.bin" "$out/bootloader.bin"
  cp "$work/$target.ino.partitions.bin" "$out/partitions.bin"
  cp "$core_path/tools/partitions/boot_app0.bin" "$out/boot_app0.bin"

  log "[$target] Merging single flashable image (flash at 0x0)"
  python3 "$esptool" --chip esp32 merge_bin -o "$full" \
    --flash_mode keep --flash_freq keep --flash_size "$FLASH_SIZE" \
    0x1000 "$out/bootloader.bin" \
    0x8000 "$out/partitions.bin" \
    0xe000 "$out/boot_app0.bin" \
    0x10000 "$app"

  (cd "$out" && sha256sum ./*.bin > SHA256SUMS.txt)
  log "[$target] Done -> build/$target/"
  ls -l "$out"
}

build_web() {
  command -v npm >/dev/null 2>&1 || die "npm not found (Node.js 20+ required for the web app)"
  log "[web] Building React companion app"
  if [[ -f package-lock.json ]]; then npm ci --no-audit --no-fund; else npm install --no-audit --no-fund; fi
  npm run build
  log "[web] Done -> dist/"
}

# ---- Argument handling --------------------------------------------------------------------------------
clean=0; targets=()
for arg in "$@"; do
  case "$arg" in
    -h|--help) sed -n '2,26p' "$0"; exit 0 ;;
    --list) list_targets; echo "web"; exit 0 ;;
    --setup) setup_toolchain; exit 0 ;;
    --clean) clean=1 ;;
    all) mapfile -t found < <(list_targets); targets+=("${found[@]}") ;;
    -*) die "Unknown option: $arg (try --help)" ;;
    *) targets+=("$arg") ;;
  esac
done
[[ ${#targets[@]} -eq 0 ]] && targets=("$DEFAULT_TARGET")

if [[ $clean -eq 1 ]]; then
  for t in "${targets[@]}"; do rm -rf "$OUT_ROOT/$t" "$CACHE_ROOT/$t"; done
fi

needs_firmware=0
for t in "${targets[@]}"; do [[ "$t" != "web" ]] && needs_firmware=1; done
[[ $needs_firmware -eq 1 ]] && setup_toolchain

for t in "${targets[@]}"; do
  if [[ "$t" == "web" ]]; then build_web; else build_target "$t"; fi
done

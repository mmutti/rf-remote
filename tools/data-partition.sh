#!/usr/bin/env bash
# Copies the code files and the sounds file between a remote and a folder on
# the PC, through the remote's LittleFS data partition:
#   backup:  remote -> $DATA_DIR/backup-<BOARD>-<time>.bin -> $DATA_DIR/files
#   restore: $DATA_DIR/files -> $DATA_DIR/restore-<BOARD>.bin -> remote
# Run it through make (backup-data, restore-data), which sets BOARD, FQBN,
# PORT, BAUD and DATA_DIR. Partition address, flash size and tools come from
# the installed esp32 core for that FQBN.
# Tests only: DRY_RUN=1 prints the esptool commands instead of running them;
# DETECTED_FLASH is the flash size a dry run pretends to find (default: the
# board's); DRY_RUN_IMAGE is the image a dry-run backup uses instead of
# reading the remote.
set -euo pipefail

usage() {
  echo "usage: $0 backup|restore (run it through make backup-data / restore-data)" >&2
  exit 2
}
[ $# -eq 1 ] || usage
command=$1
: "${BOARD:?}" "${FQBN:?}" "${PORT:?}" "${BAUD:?}" "${DATA_DIR:?}"
DRY_RUN=${DRY_RUN:-}

props=$(arduino-cli compile --fqbn "$FQBN" --show-properties .)
prop() { sed -n "s/^${1//./\\.}=//p" <<<"$props"; }
flash_size=$(prop build.flash_size)
csv="$(prop runtime.platform.path)/tools/partitions/$(prop build.partitions).csv"
esptool="$(prop runtime.tools.esptool_py.path)/esptool"
mklittlefs="$(prop runtime.tools.mklittlefs.path)/mklittlefs"

row=$(grep -v '^[[:space:]]*#' "$csv" | tr -d ' \t' | awk -F, '$3 == "spiffs" { print $4 "," $5; exit }')
if [ -z "$row" ]; then
  echo "No data (spiffs) partition in $csv" >&2
  exit 1
fi
offset=${row%,*}
size=${row#*,}
echo "Data partition: offset $offset, size $size"

esp() {
  if [ -n "$DRY_RUN" ]; then
    echo "DRY RUN: $esptool -p $PORT -b $BAUD $*"
  else
    "$esptool" -p "$PORT" -b "$BAUD" "$@"
  fi
}

# Writing a 4 MB board's image to an 8 MB one would land inside its firmware.
check_flash() {
  local detected
  if [ -n "$DRY_RUN" ]; then
    detected=${DETECTED_FLASH:-$flash_size}
  else
    detected=$("$esptool" -p "$PORT" -b "$BAUD" flash-id | sed -n 's/^Detected flash size: *//p')
  fi
  if [ "$detected" != "$flash_size" ]; then
    echo "Refusing: the remote on $PORT has ${detected:-unknown} flash, BOARD=$BOARD expects $flash_size" >&2
    exit 1
  fi
}

list_files() {
  (cd "$1" && find . -type f | sed 's|^\./|  |' | sort)
}

backup() {
  check_flash
  mkdir -p "$DATA_DIR"
  local image unpacked
  image="$DATA_DIR/backup-$BOARD-$(date +%Y%m%d-%H%M%S).bin"
  esp read-flash "$offset" "$size" "$image"
  if [ -n "$DRY_RUN" ]; then cp "${DRY_RUN_IMAGE:?a dry-run backup needs DRY_RUN_IMAGE}" "$image"; fi
  unpacked=$(mktemp -d "$DATA_DIR/.unpack.XXXXXX")
  if ! "$mklittlefs" -u "$unpacked/files" -b 4096 -p 256 -s "$((size))" "$image" >/dev/null 2>&1 ||
    [ ! -d "$unpacked/files/codes" ]; then
    rm -rf "$unpacked"
    echo "Backup kept as $image, but it does not unpack to a code folder; $DATA_DIR/files left unchanged" >&2
    exit 1
  fi
  rm -rf "$DATA_DIR/files"
  mv "$unpacked/files" "$DATA_DIR/files"
  rmdir "$unpacked"
  echo "Backup kept as $image"
  echo "Files in $DATA_DIR/files:"
  list_files "$DATA_DIR/files"
}

restore() {
  local files="$DATA_DIR/files" image="$DATA_DIR/restore-$BOARD.bin"
  if ! compgen -G "$files/codes/*.sub" >/dev/null; then
    echo "Refusing: no .sub file in $files/codes" >&2
    exit 1
  fi
  "$mklittlefs" -c "$files" -b 4096 -p 256 -s "$((size))" "$image" >/dev/null
  echo "Files to write (they replace every file on the remote):"
  list_files "$files"
  check_flash
  # A restore has no undo: keep what the remote holds now (codes learned on it
  # and not backed up yet would otherwise be lost).
  local before
  before="$DATA_DIR/before-restore-$BOARD-$(date +%Y%m%d-%H%M%S).bin"
  esp read-flash "$offset" "$size" "$before"
  echo "Previous contents kept as $before"
  esp write-flash "$offset" "$image"
}

case "$command" in
  backup) backup ;;
  restore) restore ;;
  *) usage ;;
esac

#!/usr/bin/env bash
# Host checks for tools/data-partition.sh, run through the Makefile with no
# device attached (DRY_RUN=1). Uses the made-up fixture codes only.
set -u
cd "$(dirname "$0")/.."

PLUS_FQBN=esp32:esp32:m5stack_stickc_plus:PartitionScheme=no_ota
MKLITTLEFS="$(arduino-cli compile --fqbn "$PLUS_FQBN" --show-properties . |
  sed -n 's/^runtime\.tools\.mklittlefs\.path=//p')/mklittlefs"
PLUS_SIZE=$((0x1E0000))

tmp_root=$(mktemp -d)
trap 'rm -rf "$tmp_root"' EXIT
failures=0
out=""

# A fresh data folder holding the fixture codes and a sounds file.
new_case() {
  local dir
  dir=$(mktemp -d "$tmp_root/case.XXXXXX")
  mkdir -p "$dir/files/codes"
  cp tests/fixtures/princeton.sub tests/fixtures/came.sub tests/fixtures/raw.sub "$dir/files/codes/"
  cp sounds/default.txt "$dir/files/sounds.txt"
  echo "$dir"
}

# make with DRY_RUN=1; the output goes to $out, the status is returned.
run() {
  out=$(make -s DRY_RUN=1 "$@" 2>&1)
}

contains() { grep -qF -- "$1" <<<"$out"; }

# True when one "DRY RUN:" line contains every argument.
dry_line_with() {
  local lines
  lines=$(grep '^DRY RUN: ' <<<"$out") || return 1
  for text in "$@"; do lines=$(grep -F -- "$text" <<<"$lines") || return 1; done
}

case_restore_plus_offsets() {
  local d; d=$(new_case)
  run restore-data BOARD=plus DATA_DIR="$d" || return 1
  contains 'Data partition: offset 0x210000, size 0x1E0000' &&
    dry_line_with 'write-flash 0x210000' 'restore-plus.bin'
}

case_restore_plus2_offsets() {
  local d; d=$(new_case)
  run restore-data BOARD=plus2 DATA_DIR="$d" || return 1
  contains 'Data partition: offset 0x670000, size 0x180000' &&
    dry_line_with 'write-flash 0x670000' 'restore-plus2.bin'
}

case_restore_round_trip() {
  local d; d=$(new_case)
  run restore-data BOARD=plus DATA_DIR="$d" || return 1
  "$MKLITTLEFS" -u "$d/unpacked" -b 4096 -p 256 -s "$PLUS_SIZE" "$d/restore-plus.bin" >/dev/null || return 1
  diff -r "$d/files" "$d/unpacked"
}

# The target's current contents are read into a file before they are overwritten.
case_restore_backs_up_target_first() {
  local d before write; d=$(new_case)
  run restore-data BOARD=plus DATA_DIR="$d" || return 1
  before=$(grep -n '^DRY RUN: .*read-flash 0x210000 0x1E0000 .*before-restore-plus-' <<<"$out" | cut -d: -f1)
  write=$(grep -n '^DRY RUN: .*write-flash 0x210000' <<<"$out" | cut -d: -f1)
  [ -n "$before" ] && [ -n "$write" ] && [ "$before" -lt "$write" ]
}

case_restore_refuses_wrong_flash() {
  local d; d=$(new_case)
  run restore-data BOARD=plus DATA_DIR="$d" DETECTED_FLASH=8MB && return 1
  contains 'Refusing: the remote on /dev/ttyUSB0 has 8MB flash, BOARD=plus expects 4MB' &&
    ! contains 'write-flash'
}

case_restore_refuses_empty_codes() {
  local d; d=$(new_case)
  rm "$d"/files/codes/*.sub
  touch "$d/files/codes/notes.txt"
  run restore-data BOARD=plus DATA_DIR="$d" && return 1
  contains 'Refusing: no .sub file in'
}

case_backup_replaces_files() {
  local d; d=$(new_case)
  run restore-data BOARD=plus DATA_DIR="$d" || return 1
  mv "$d/restore-plus.bin" "$d/source.bin"
  cp -r "$d/files" "$d/expected"
  touch "$d/files/codes/stale.sub"
  run backup-data BOARD=plus DATA_DIR="$d" DRY_RUN_IMAGE="$d/source.bin" || return 1
  diff -r "$d/expected" "$d/files" || return 1
  [ "$(find "$d" -maxdepth 1 -name 'backup-plus-*.bin' | wc -l)" -eq 1 ]
}

case_backup_bad_image_keeps_files() {
  local d; d=$(new_case)
  head -c "$PLUS_SIZE" /dev/zero >"$d/zero.bin"
  cp -r "$d/files" "$d/before"
  run backup-data BOARD=plus DATA_DIR="$d" DRY_RUN_IMAGE="$d/zero.bin" && return 1
  contains 'does not unpack' || return 1
  diff -r "$d/before" "$d/files" || return 1
  [ "$(find "$d" -maxdepth 1 -name 'backup-plus-*.bin' | wc -l)" -eq 1 ]
}

for name in restore_plus_offsets restore_plus2_offsets restore_round_trip \
  restore_backs_up_target_first restore_refuses_wrong_flash restore_refuses_empty_codes \
  backup_replaces_files backup_bad_image_keeps_files; do
  if "case_$name" >/dev/null 2>&1; then
    echo "ok $name"
  else
    echo "FAIL $name"
    sed 's/^/    /' <<<"$out"
    failures=$((failures + 1))
  fi
done
exit $((failures > 0))

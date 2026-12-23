#!/usr/bin/env bash
#
# ClimaInk end-of-session backup.
# Copyright (C) 2026  ClimaInk contributors
# License: GPL-3.0-or-later
#
# Saves the Git history, the versioned sources and any uncommitted change to
# ~/Backups/ClimaInk/, then proves that the backup can be restored.
# It never commits, pushes, changes the repository or deletes older backups.
# See docs/BACKUP.md.
#
# Usage: scripts/end-session.sh
# Set CLIMAINK_BACKUP_DIR to use another destination.
#
# Exit codes: 0 backup complete and verified, 1 any problem.

set -Eeuo pipefail
umask 077
export LC_ALL=C GIT_OPTIONAL_LOCKS=0

readonly STAMP="$(date +%Y%m%d-%H%M%S)"
readonly BACKUP_DIR="${CLIMAINK_BACKUP_DIR:-$HOME/Backups/ClimaInk}"

# Never saved, even when untracked and not ignored by Git.
readonly EXCLUDED='(^|/)(secrets\.h|\.env[^/]*|\.pio|\.vscode|\.cache|__pycache__|node_modules)(/|$)|\.(pem|key|bin|elf|o|a|map|uf2|pyc)$'

LOG=""
WORK=""
WARNINGS=0
ERRORS=0

log()   { printf '%s  %s\n' "$(date +%H:%M:%S)" "$*" | tee -a "${LOG:-/dev/null}"; }
warn()  { WARNINGS=$((WARNINGS + 1)); log "WARNING: $*"; }
error() { ERRORS=$((ERRORS + 1)); log "ERROR: $*"; }
die()   { error "$*"; exit 1; }

on_exit()
{
  local status=$?
  if [[ -n "$WORK" && -d "$WORK" ]]; then rm -rf -- "$WORK"; fi
  if (( status != 0 )); then
    log "RESULT: FAILED"
    if [[ -n "$LOG" ]]; then
      printf 'Incomplete backup kept for inspection: %s\n' "$(dirname "$LOG")"
    fi
  fi
  exit "$status"
}
trap on_exit EXIT
trap 'log "ERROR: command failed at line $LINENO"' ERR

# --- Repository ---------------------------------------------------------------

for tool in git tar gzip sha256sum diff grep; do
  command -v "$tool" >/dev/null || die "missing command: $tool"
done

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(git -C "$SCRIPT_DIR" rev-parse --show-toplevel)" \
  || die "the script is not inside a Git repository"
cd "$ROOT"

case "$(realpath -m -- "$BACKUP_DIR")/" in
  "$(realpath -- "$ROOT")"/*) die "the backup folder is inside the repository" ;;
esac

mkdir -p -- "$BACKUP_DIR"
chmod 700 -- "$BACKUP_DIR"
readonly FINAL="$BACKUP_DIR/session-$STAMP"
readonly OUT="$FINAL.incomplete"
[[ ! -e "$FINAL" ]] || die "$FINAL already exists"
mkdir -- "$OUT"            # fails if it exists: nothing is ever overwritten
LOG="$OUT/end-session-$STAMP.log"
: > "$LOG"
WORK="$(mktemp -d)"

HEAD_ID="$(git rev-parse HEAD)"
SHORT_ID="$(git rev-parse --short HEAD)"
BRANCH="$(git symbolic-ref --quiet --short HEAD || true)"
log "Repository: $ROOT"
log "Branch: ${BRANCH:-detached HEAD}"
log "Last commit: $(git log -1 --format='%h %s')"
[[ -n "$BRANCH" ]] || warn "detached HEAD: new commits belong to no branch"

if [[ -n "$BRANCH" ]] && git rev-parse --quiet --verify '@{upstream}' >/dev/null; then
  log "Commits not pushed: $(git rev-list --count '@{upstream}..HEAD')"
fi
if [[ -n "$(git ls-files --unmerged)" ]]; then
  die "unresolved merge conflicts: resolve them, then run the script again"
fi
if (( $(git stash list | wc -l) > 1 )); then
  warn "only the latest stash can be saved in the bundle"
fi

# --- Credentials --------------------------------------------------------------

# Values are read from the private files and passed to grep through a file with
# mode 600: they never appear in the log or in the process list.
readonly NEEDLES="$WORK/needles"
: > "$NEEDLES"
while IFS= read -r -d '' file; do
  while IFS= read -r line; do
    if [[ "$line" =~ ^[[:space:]]*#define[[:space:]]+(SECRET_WIFI_SSID|SECRET_WIFI_PASSWORD|SECRET_OWM_APIKEY)[[:space:]]+\"(.*)\" ]]; then
      name="${BASH_REMATCH[1]}"
      value="${BASH_REMATCH[2]}"
      if [[ "$value" == your-* || -z "$value" ]]; then
        continue
      elif (( ${#value} < 8 )); then
        warn "$name is too short to be searched reliably"
      else
        printf '%s\n' "$value" >> "$NEEDLES"
      fi
    fi
  done < "$file"
done < <(find . -name secrets.h -not -path '*/.pio/*' -not -path './.git/*' -print0)

# Succeeds if standard input contains a private value.
has_secret() { [[ -s "$NEEDLES" ]] && grep -aqF -f "$NEEDLES"; }

git rev-list --objects --all HEAD > "$WORK/objects"
if grep -E ' (.*/)?(secrets\.h|\.env)$' "$WORK/objects" >/dev/null; then
  die "a credentials file is committed in the Git history"
fi
cut -d' ' -f1 "$WORK/objects" | git cat-file --batch > "$WORK/history"
if has_secret < "$WORK/history"; then
  die "a private value from secrets.h is committed in the Git history"
fi
rm -- "$WORK/history"
log "Credentials check on the Git history: ok"

# --- Git history and versioned sources ----------------------------------------

readonly BUNDLE="$OUT/climaink-history-$STAMP.bundle"
readonly SOURCES="$OUT/climaink-sources-$STAMP-$SHORT_ID.tar.gz"
git bundle create --quiet "$BUNDLE" HEAD --all 2>> "$LOG"
git archive --format=tar.gz --prefix=ClimaInk/ --output="$SOURCES" HEAD
log "Git history and sources saved"

# --- Uncommitted changes ------------------------------------------------------

readonly LOCAL="$WORK/local"
readonly LOCAL_ARCHIVE="$OUT/climaink-local-changes-$STAMP.tar.gz"
mkdir -p "$LOCAL/untracked"

# save_patch <output> <git diff options>
# Files are diffed one by one so that a private value excludes only its file.
save_patch()
{
  local output="$1" file
  shift
  : > "$output"
  while IFS= read -r -d '' file; do
    if [[ "$file" =~ $EXCLUDED ]]; then
      warn "excluded from the backup by name: $file"
      continue
    fi
    git diff --no-ext-diff --no-textconv --no-renames --no-color --binary "$@" -- ":(literal)$file" > "$WORK/one.patch"
    if has_secret < "$WORK/one.patch"; then
      error "NOT saved, it contains a private value: $file"
      continue
    fi
    cat "$WORK/one.patch" >> "$output"
  done < <(git diff --no-ext-diff --no-renames --name-only -z "$@")
}

if [[ -z "$(git status --porcelain)" ]]; then
  log "Working tree clean: no local changes to save"
else
  warn "there are uncommitted changes:"
  git status --short | tee -a "$LOG"
  save_patch "$LOCAL/staged.patch" --cached
  save_patch "$LOCAL/unstaged.patch"

  while IFS= read -r -d '' file; do
    if [[ "$file" =~ $EXCLUDED ]]; then
      warn "excluded from the backup by name: $file"
    elif [[ -f "$file" && ! -L "$file" ]] && has_secret < "$file"; then
      error "NOT saved, it contains a private value: $file"
    else
      cp -a --parents -- "$file" "$LOCAL/untracked/"
    fi
  done < <(git ls-files --others --exclude-standard -z)

  printf '%s\n' "$HEAD_ID" > "$LOCAL/BASE_COMMIT"
  tar -czf "$LOCAL_ARCHIVE" -C "$WORK" local
  log "Local changes saved, the working tree was not modified"
fi

# --- Verification -------------------------------------------------------------

git bundle verify --quiet "$BUNDLE" >> "$LOG" 2>&1
git clone --quiet --no-checkout "$BUNDLE" "$WORK/clone" 2>> "$LOG"
git -C "$WORK/clone" fsck --full --no-dangling >> "$LOG" 2>&1
git show-ref | sort > "$WORK/refs.expected"
git ls-remote "$BUNDLE" | grep -v '[[:space:]]HEAD$' | tr '\t' ' ' | sort > "$WORK/refs.saved"
diff "$WORK/refs.expected" "$WORK/refs.saved" >> "$LOG" || die "the bundle does not contain all references"
git -C "$WORK/clone" checkout --quiet --detach "$HEAD_ID" 2>> "$LOG"
log "Bundle verified: restored in a temporary clone, all references present"

mkdir "$WORK/sources"
tar -xzf "$SOURCES" -C "$WORK/sources"
diff -r --no-dereference --exclude=.git "$WORK/clone" "$WORK/sources/ClimaInk" >> "$LOG" \
  || die "the source archive differs from the last commit"
log "Source archive verified: identical to commit $SHORT_ID"

if [[ -f "$LOCAL_ARCHIVE" ]]; then
  mkdir "$WORK/restore"
  tar -xzf "$LOCAL_ARCHIVE" -C "$WORK/restore"
  diff -r --no-dereference "$LOCAL" "$WORK/restore/local" >> "$LOG" || die "the local changes archive is damaged"
  if [[ -s "$LOCAL/staged.patch" ]]; then
    git -C "$WORK/clone" apply --index --whitespace=nowarn "$WORK/restore/local/staged.patch" 2>> "$LOG" \
      || die "the staged changes cannot be restored"
  fi
  if [[ -s "$LOCAL/unstaged.patch" ]]; then
    git -C "$WORK/clone" apply --whitespace=nowarn "$WORK/restore/local/unstaged.patch" 2>> "$LOG" \
      || die "the unstaged changes cannot be restored"
  fi
  log "Local changes verified: patches apply to commit $SHORT_ID"
fi

(
  cd "$OUT"
  sha256sum -- climaink-* > SHA256SUMS
  sha256sum --check --strict SHA256SUMS
) | tee -a "$LOG"
chmod 400 -- "$OUT"/climaink-* "$OUT/SHA256SUMS"

(( ERRORS == 0 )) || die "some files were not saved, see the messages above"

# --- Result -------------------------------------------------------------------

mv -- "$OUT" "$FINAL"
LOG="$FINAL/$(basename "$LOG")"
for file in "$FINAL"/climaink-*; do
  log "$(du -h -- "$file" | cut -f1)  $(basename "$file")"
done
log "Backup folder: $FINAL"
log "RESULT: OK, $WARNINGS warnings"

# Session backup

`scripts/end-session.sh` saves the project at the end of a working session. It
runs from any folder and needs no arguments:

```sh
scripts/end-session.sh
```

It never commits, pushes, changes the working tree or deletes older backups.

## What is saved

Each run creates a new folder, `~/Backups/ClimaInk/session-YYYYMMDD-HHMMSS/`:

| File | Content |
|---|---|
| `climaink-history-*.bundle` | Complete Git history: all branches, tags, latest stash |
| `climaink-sources-*.tar.gz` | Versioned files of the last commit |
| `climaink-local-changes-*.tar.gz` | Uncommitted changes, only if there are any |
| `SHA256SUMS` | Checksums of the files above |
| `end-session-*.log` | Log of the operations |

Folders have mode 700, backups 400, the log 600.

The local changes archive contains `staged.patch`, `unstaged.patch`, the
`untracked/` files and `BASE_COMMIT`, the commit the patches apply to.

## What is not saved

- `secrets.h`, `.env*`, `.pem` and `.key` files. **Keep your credentials in a
  password manager**: this backup cannot restore them.
- `.pio`, `.vscode`, caches, compiled files and everything ignored by Git.
- Stashes older than the latest one. The script prints a warning.

## Checks

The script stops with exit code 1 when any of these fails:

1. No credentials file, and no Wi-Fi name, password or API key from `secrets.h`,
   is present in the Git history. Values shorter than 8 characters are not
   searched, and a warning is printed.
2. Uncommitted files containing those values are not saved and are reported.
3. The bundle is restored in a temporary clone, checked with `git fsck`, and its
   references are compared with the repository.
4. The source archive is identical to the last commit.
5. The local patches apply to the restored commit.
6. The SHA256 checksums match.

Exit code 0 means complete and verified. Uncommitted changes are only a warning. A
failed run leaves a folder ending in `.incomplete`: read its log and do not rely on
its content.

Set `CLIMAINK_BACKUP_DIR` to use another destination outside the repository.

Backups are on the same disk as the project. To survive a disk failure, copy
`~/Backups/ClimaInk/` to another device. Old backups are never removed, about
115 MB each: delete them yourself when you no longer need them.

## Restore

Always check the files first:

```sh
cd ~/Backups/ClimaInk/session-YYYYMMDD-HHMMSS
sha256sum --check SHA256SUMS
```

### Complete repository

```sh
git clone -b develop climaink-history-*.bundle ~/Projects/ClimaInk-restored
cd ~/Projects/ClimaInk-restored
git remote set-url origin git@github.com:markhawks/ClimaInk.git
git remote add upstream git@github.com:lmarzen/esp32-weather-epd.git
```

Before changing the remote URL, `git branch -r` lists the other saved branches.
Then create `platformio/include/secrets.h` again, see
[DEVELOPMENT.md](DEVELOPMENT.md).

### Uncommitted changes

Extract the archive outside the repository, then run from the restored repository:

```sh
mkdir /tmp/climaink-restore
tar -xzf /path/to/climaink-local-changes-*.tar.gz -C /tmp/climaink-restore
L=/tmp/climaink-restore/local

git switch --detach "$(cat $L/BASE_COMMIT)"   # skip if already on this commit
[ -s $L/staged.patch ]   && git apply --index $L/staged.patch
[ -s $L/unstaged.patch ] && git apply $L/unstaged.patch
cp -a $L/untracked/. .
```

### Sources only

```sh
tar -xzf climaink-sources-*.tar.gz     # creates the ClimaInk/ folder
```

## Original board firmware

The flash content read from the board before the first upload is stored separately,
in `~/Backups/ClimaInk/`, as a 16 MB `.bin` file with its `.sha256`. It is private:
it can contain device identifiers and saved settings, so never publish it.

Restoring it replaces everything on the board. From `~/Backups/ClimaInk/`:

```sh
sha256sum --check freenove-esp32s3-n16r8-original-20261223.bin.sha256
~/.platformio/penv/bin/python ~/.platformio/packages/tool-esptoolpy/esptool.py \
  --chip esp32s3 --port /dev/ttyACM0 --baud 921600 \
  write_flash --flash_mode keep --flash_freq keep --flash_size keep \
  0x0 freenove-esp32s3-n16r8-original-20261223.bin
```

This restore has not been tested.

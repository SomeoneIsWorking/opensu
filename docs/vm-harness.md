# VM harness

`tools/vm/` runs a Fedora 44 KDE guest headless under qemu/KVM (user-mode networking, no root, no
libvirt network) to test Painted Wall's login-session features for real. Images and downloads live in
`/mnt/Boy/vm/paintedwall/` (`PAINTEDWALL_VM_DIR`); screenshots in `scratch/vm/shots/` (`PAINTEDWALL_VM_SHOTS`).

Run everything as `uv run --frozen python -m tools.vm <command>`. Tests: `uv run --frozen pytest`;
lint: `uv run --frozen ruff check tools`.

## Commands

| Command | Does |
| --- | --- |
| `provision` | Kickstart install from the official mirror (kernel and initrd checked against the tree's `.treeinfo` sha256), SDDM and Plasma, user `tester` (wheel, password in `config.py`, sudo asks for it), then copies the host's `steamos-session-picker`, `steamos-session-select`, `steam-picker.desktop` and `kde_settings.conf` (autologin user retargeted), stubs `steam`, runs `dnf upgrade` and saves `base.qcow2` |
| `up [--gpu virtio\|venus] [--autologin off\|SESSION] [--snapshot NAME]` | Boots a fresh qcow2 overlay of the base (or a snapshot); `--autologin` writes an SDDM drop-in and reboots |
| `deploy [--headless-gamescope]` | Builds the current tree in `build/vm` through `tools.check` (deps, configure, build in the build image, the fork included), installs it through `tools.check install --prefix /home/tester/.local --destdir <stage>`, adds that tree's Gamescope fork (`--fork` for another), installs the runtime packages the host `ldd` names, unpacks into the guest |
| `session-entry` | The `sudo` install line in `docs/guide/session.md`, run as the test user |
| `autologin off\|default\|SESSION` | Rewrites the autologin drop-in and reboots |
| `shot NAME`, `key CHORD...`, `type TEXT`, `click X Y` | QMP screendump (VNC frame when the GPU is GL) and keyboard and tablet input |
| `ui state\|press BUTTON...\|key CHORD\|text TEXT\|frame NAME` | Painted Wall's control channel (port 7311, also served under `--session`) from inside the guest; `text` types into a focused field as a keyboard would (the install dialog's password); `frame` is the drawn shell, whatever the display shows |
| `ssh [--sudo] CMD...` | A command in the guest |
| `snapshot NAME` | Flattens the stopped VM's overlay into `snap-NAME.qcow2` |
| `down`, `status` | ACPI power-off then quit then kill of the recorded PID |

Every `up` starts from a clean overlay, so a test never inherits the last one's sessions. Restarting
SDDM instead of rebooting leaves the old user manager and compositor behind and corrupts a run.

## Failure runs

The real DRM Gamescope fails in the guest, which tests an abnormal login-session end: `up --gpu
virtio`, `deploy` (no shim), a hidden run in the guest pressing Install session mode (it stages `/run/user/1000/paintedwall/session-install` and refuses), `ssh --sudo env PKEXEC_UID=1000 sh /run/user/1000/paintedwall/session-install/install-session.sh`, `ssh sudo
-n /usr/local/libexec/paintedwall-session-select paintedwall`, reboot. Expect one Painted Wall login, then
`steamos-session-picker`, and `/etc/sddm.conf.d/zz-paintedwall-session.conf` gone.

Nested Gamescope does not run on the guest's KWin, so for the in-Plasma dialogs run the shell
itself from `ssh`: `PAINTEDWALL_SESSION=x WAYLAND_DISPLAY=wayland-0 DISPLAY=:0 XAUTHORITY=/run/user/1000/xauth_*
XDG_RUNTIME_DIR=/run/user/1000 ~/.local/bin/paintedwall`, then `ui press guide down down down down down a`
opens the power list.

## GPU

- `virtio` (`virtio-gpu-pci`, `-display none`): KMS and QMP screendump work, Plasma and the SDDM
  greeter run on llvmpipe. Gamescope refuses lavapipe on DRM ("not a valid physical device").
- `venus` (`virtio-gpu-gl-pci,blob=true,venus=true`, `-display egl-headless`): the guest gets the
  host's RADV through Venus, but QMP screendump has no surface; `shot` reads a VNC unix socket
  instead. Gamescope on DRM selects the Venus device, then aborts in `vn_ring_submit_locked` creating
  its output image: virglrenderer logs `failed to import resource: invalid res_id` for the dma-buf.
- So `--backend drm` cannot run in this guest. `deploy --headless-gamescope` installs a shim that
  rewrites `drm` to `headless` for the fork (everything else of the session is the shipped path);
  the display shows nothing of Painted Wall, so use `ui frame`.

## Verifying a login-session change

1. `up --gpu virtio`, `deploy --headless-gamescope`, `session-entry`.
2. `autologin off` for a greeter run (`click 110 783` opens the session list), or
   `autologin paintedwall` for an autologin run.
3. Drive Painted Wall with `ui press ...`; check the session with `ssh 'loginctl list-sessions'` and
   `~/.cache/wayland-errors` (the session's stdout).

## Windows guest

`tools/vm/windows/` runs a Windows 11 guest the same way: headless qemu/KVM, user-mode networking,
no root. Its files live in `/mnt/Boy/vm/paintedwall-windows/` (`PAINTEDWALL_WINDOWS_VM_DIR`); screenshots
and frames in `scratch/vm/windows-shots/`. Run it as `uv run --frozen python -m tools.vm.windows
<command>`.

- Media: Microsoft's Windows 11 Enterprise evaluation ISO (26H2, en-US), checked against the
  SHA-256 Microsoft publishes; Fedora's virtio-win RPM (checked against its pinned SHA-256, whose
  md5 matches the release's `CHECKSUM`), from which the virtio-win ISO is unpacked. fedorapeople
  throttles each connection, so the RPM comes in 24 ranges at once.
- Machine: q35 with Secure Boot firmware (`OVMF_CODE_4M.secboot`, Microsoft's keys enrolled in
  the variables), a TPM 2.0 from `swtpm`, virtio-blk disk, virtio-net, a standard VGA at
  1280x800 for QMP screendumps, and the QEMU guest agent's virtio serial port
  (`run/qga.sock`). No GPU passthrough: Vulkan is lavapipe from the mesa-dist-win release
  `tools/check/windows.py` pins.
- Install: `autounattend.xml` and `first-logon.cmd` on a small ISO (`unattend.py`); Setup loads
  `viostor` and `NetKVM` from the virtio-win ISO, wipes the disk, creates user `tester`
  (Administrators, password in `config.py`) and logs it on; the first logon installs the virtio
  drivers and the guest agent from the virtio-win ISO, keeps the user logged on at every boot,
  turns off the lock screen and display sleep, and powers off. The disk, its firmware variables
  and its TPM state become the base.
- Control: the guest agent runs as LocalSystem in session 0, which has no desktop. `desktop.py`
  runs a batch file in the user's session through a scheduled task with an interactive principal,
  as a player's program would run, and reads its exit code back.

| Command | Does |
| --- | --- |
| `provision [--timeout S]` | Downloads and checks the media, installs unattended (spaces pressed for the ISO's "[quote removed]" prompt), saves `base.qcow2`, `base-vars.qcow2`, `base-tpm/` |
| `up`, `down`, `status` | A fresh overlay of the base with copies of its variables and TPM, waited on until the guest agent answers; ACPI power-off, then the recorded PIDs |
| `deploy INSTALLER` | Lavapipe registered under `HKLM\SOFTWARE\Khronos\Vulkan\Drivers`, the CI artifact's installer run silently per user (`/VERYSILENT /CURRENTUSER`), the generated NES test ROM (`tools/vm/test_rom.py`) in `%USERPROFILE%\ROMs\NES` |
| `paintedwall start [ARGS]`, `paintedwall stop` | Painted Wall from its installed path on the user's desktop with `LUCENT_LOG_FILE=C:\paintedwall-vm\paintedwall.log`; stop ends it and its children by the PID `start` recorded |
| `ui state\|press BUTTON...\|frame NAME` | Painted Wall's control channel through the guest's `curl.exe` on 127.0.0.1:7311 |
| `shot NAME`, `key CHORD...` | QMP screendump of the desktop, key chords |
| `system CMD...`, `desktop CMD...` | A `cmd.exe` command as LocalSystem, or in the user's session |
| `put LOCAL REMOTE`, `get REMOTE LOCAL` | Files through the guest agent |

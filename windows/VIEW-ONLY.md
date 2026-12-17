# TailRemote for Windows: View only

This optional host mode is based on upstream TailRemote v2.2.0
(`eaa6c5c97b4585b0eebc2dea0cb643da87209446`). Normal mode is still the default.

## Use it

1. Extract the portable Windows x64 ZIP into its own folder. Do not replace the
   stock installation or run the setup EXE for this test.
2. Quit the existing TailRemote host in the tray. If its Remote Unlock service
   is still running, View only refuses to start instead of using that host.
3. From the extracted folder, run `.\TailRemote.exe --view-only` in PowerShell
   (or put the same command in a desktop shortcut). Check the “View only”
   label in the Windows panel/tray and viewer toolbar.
4. Open the existing LAN/Tailscale link on your phone, or use the panel's QR
   code. No Android install is needed. Keep the viewer on the LAN or private
   tailnet; no Funnel is required. To return to Control mode, quit View only
   and open the stock application normally.

The patch retains the existing capture, GPU encoding when available,
WebRTC, audio, fullscreen, display **selection**, and stream bitrate/FPS
settings. Stream size is separate from Windows display mode. In View only,
the host refuses control input, SAS/Remote Unlock, clipboard and file
transfer, and changing/creating Windows displays. It never uses the
Control mode's connect-time mouse nudge. Open the host before starting
focus-sensitive software as a separate precaution; a viewer attaching does
not need to click or focus any host window.

## Run without a panel, tray icon, or Computer Use

From PowerShell or a terminal **in the signed-in Windows user session**, after
quitting the old TailRemote host:

```powershell
.\tailremote.com start --view-only
.\tailremote.com direct on
.\tailremote.com status
# When you're done:
.\tailremote.com stop --view-only
```

Use a private LAN viewing URL from `direct on` or `status` on the phone.
Use `.\tailremote.com url` instead for the private Tailscale link if configured.
The Direct URL contains the viewer passcode; don't post it publicly. Tailscale
and Direct settings still belong to the existing TailRemote profile.

This launches only the View-only host, not a panel or Windows service. It
uses an existing physical monitor, so it is not a way to stream a monitorless
PC or to remotely unlock Windows. Video pauses on lock screen or secure
desktop, and can resume once the normal desktop is available again.
`stop --view-only` does not stop Control mode or a Remote Unlock service.
Windows might require the owner to allow the binary on the private network
on its first LAN setup; keep Public unchecked.

## Build

The official `.github/workflows/build-windows.yml` already has a
`workflow_dispatch` trigger, Windows x64 MSVC build, CTest, raw HTTP
contract tests, and unsigned portable and setup packaging. In your own
authorized GitHub repository, put the patch on a branch, ensure that workflow
is on the repository's default branch and Actions is enabled, then run:

```powershell
gh workflow run build-windows.yml --repo OWNER/REPO --ref view-only
gh run list --repo OWNER/REPO --workflow build-windows.yml --branch view-only --limit 5
gh run watch RUN_ID --repo OWNER/REPO --exit-status
gh run download RUN_ID --repo OWNER/REPO --name windows-x64-unsigned-packages --dir .\tailremote-build
```

Use the `*-windows-x64.zip` inside the artifact; it is unsigned, unlike
signed upstream releases. Or build and package locally on Windows with
CMake 3.24+, Visual Studio 2022 C++ Build Tools, Windows SDK and Python:

```powershell
.\windows\release.ps1 -Architecture x64 -Version 2.2.0
```

## Verify on Windows

- Run against the same existing 1920×1080 display, same Wi-Fi/phone and
  stream FPS as the Deskreen comparison. Start with Data Saver (30 FPS),
  then try normal quality; report frame rate, gaps/jitter, and delay from
  an on-screen stopwatch. Slower footage is not proof of software decode.
- With a disposable window open first, connect/disconnect and tap, press
  a key, and drag a file in the viewer. Verify no host input or clipboard
  change, no display resize, and the stream still plays. Check hardware
  encoder diagnostics and compare Control mode separately.
- The test suite also checks View-only permission boundaries in both
  listeners and that normal mode keeps the existing connect wake path.

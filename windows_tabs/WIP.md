# WIP: the windows_tabs redo

State as of 2026-10-29, written so a later session can pick the work up without the conversation
that produced it. Nothing here is committed; `main` has no commits yet and this folder is untracked.

## What this is

The first ai-zone project. `WindowTabs/` is a clone of leafOfTree's WindowTabs (F#, .NET
Framework 4.8), an app that adds browser-style tabs to other programs' windows and can show two
windows of a group side by side ("split view"). It is kept as the reference. The plan is a redo in
C++, on Andrei's own libraries, so that in the end Claude Code and a shell (Developer PowerShell)
can sit in one window. Andrei fills in the full plan after seeing the old app run; he gives the go
before the redo starts.

## Decided

- Rules: `ai-zone/CLAUDE.md` (one feature per branch, the branch holds only its directory, `main`
  holds every directory and changes only on his per-edit word), plus the global laws.
- Concurrency: colib (`~/workspace/co-lib`), one pool on one thread, no threads for I/O. For
  that, colib gained `wait_msg()` on 2026-10-28 (applied, tested, uncommitted in co-lib): a
  coroutine that waits until the thread has window messages and leaves them in the queue. Its
  Windows wait is now a single `MsgWaitForMultipleObjectsEx` on the completion port, then a
  dispatch, like the Linux loop.
- Drawing: ImGui (`~/workspace/imgui`, with `utils/imgui_helpers.h`), with Vulkan or OpenGL,
  not DirectX. The tab strips are see-through windows over other apps: draw them off-screen and
  show the image with `UpdateLayeredWindow`, as the .NET app does on the CPU.
- The old app's AGENTS.md (imported by its CLAUDE.md) lost, at his request, the en/zh/ja string
  rule, the pull-request/release section and the "regression assertion per fix" rule. The rest
  still describes the F# code, which stays as the reference.
- The clone's `.git` goes away before anything is committed; the clone itself may go later.
- The .NET SDK (version 10, what the old app's CI uses; winget has `Microsoft.DotNet.SDK.10`) is
  only to build the old app and compare. It must not go into `~/workspace/utils`, which is his
  own toolkit, not a download dump. Where it goes is still open. The build also fetches NuGet
  packages into `~/.nuget/packages` unless told otherwise.
- Mods for Claude Code's own window (a pane beside the chat) cannot host a real shell today: a
  program gets pipes, not a console, and its input is one string written once. That is a missing
  capability of the mod API, to be asked for, not worked around.

## Next

1. Build and run the old app (needs the .NET SDK; decide where it lives). See what it does:
   tab strips, group move, split view, hover previews, the taskbar merging, the Alt+Tab
   replacement, the settings window.
2. The branch: a `windows_tabs` feature branch with only this directory, per the rules.
3. The design of the pump: one coroutine awaits `co::wait_msg()`, then `PeekMessage` /
   `DispatchMessage` until the queue is empty, and awaits nothing else. Hooks and window
   procedures only record and signal a semaphore; coroutines do the work. Calls that wait on
   another app are avoided (`SetWindowPos` with `SWP_ASYNCWINDOWPOS`, `PostMessage` not
   `SendMessage`, `InternalGetWindowText`, `SendMessageTimeout` with `SMTO_BLOCK`), so a hung
   app cannot hold the thread and no window code runs inside a coroutine. Native modal loops
   (menus, native title-bar drags, `MessageBox`, OLE drag) stop the pool while they run: menus
   and dialogs are ImGui, windows are moved by hand. The low-level keyboard and mouse hooks have
   a deadline (hundreds of ms); every step on the thread stays short, drawing included. One
   hidden window owns the hotkeys, the taskbar notification and the tray icon; messages posted
   to the thread with no window reach no code. `glfwPollEvents` may serve as the pump instead
   of a hand-written loop; ImGui's Win32 backend has no loop of its own.
4. Which Windows APIs the old app leans on (counted in its sources): `SetWinEventHook` for other
   windows' moves, focus, titles; `WH_KEYBOARD_LL` and `WH_MOUSE_LL` for the whole machine;
   `RegisterHotKey`; the `SHELLHOOK` message; `DwmRegisterThumbnail` for previews;
   `ITaskbarList` for the taskbar; `UpdateLayeredWindow` for the strips.
5. Where the old app's threads go: it runs one thread per tab group plus a main one, window
   movers and a system-events thread, with cross-thread adapters and a one-way wait rule. The
   redo has one pool; the isolation those threads bought must come from short steps instead.

## Open questions for Andrei

- Where the .NET SDK goes.
- Whether the old app's clone stays as a reference inside the branch (without its `.git`) or
  goes.
- Vulkan or OpenGL for the ImGui backend (both are on the PC).

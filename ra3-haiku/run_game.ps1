# Starts the Zero Hour built from source, in a window, with its world views served on a port
# and with the mod of the mod folder loaded, which pack_mod.py packs anew each time.
# When the game is already running it is first asked to save the match being played and close,
# and the new one continues that match: so a rebuild costs no replaying. The built
# generalszh.exe is copied beside the game's data each time, where it has to be to run.
#
# Usage: run_game.ps1 [-Port 7771] [-Width 1600] [-Height 900] [-Fresh] [-Load name.sav]
#   -Fresh  starts at the menu even when a match was saved on the way.
#   -Load   continues that save of the game's save folder, whatever was saved on the way.
# 15-11-2026
param(
    [int]$Port = 7771,
    [int]$Width = 1600,
    [int]$Height = 900,
    [switch]$Fresh,
    [string]$Load = ""
)

$key = "HKLM:\SOFTWARE\WOW6432Node\Electronic Arts\EA Games\Command and Conquer Generals Zero Hour"
$install = Get-ItemProperty $key
$gameDir = $install.installpath.TrimEnd('\')
$saveFile = Join-Path ([Environment]::GetFolderPath('MyDocuments')) `
    (Join-Path $install.UserDataLeafName "Save\restart.sav")
$built = Join-Path $PSScriptRoot `
    "..\..\remote_repos\GeneralsGameCode\build\win32\GeneralsMD\Release\generalszh.exe"
$target = Join-Path $gameDir "generalszh.exe"

Add-Type @"
using System; using System.Runtime.InteropServices;
public class GameWindow {
    [DllImport("user32.dll", CharSet = CharSet.Auto)]
    public static extern uint RegisterWindowMessage(string name);
    [DllImport("user32.dll")]
    public static extern bool PostMessage(IntPtr window, uint message, IntPtr w, IntPtr l);
}
"@

# Asks the running game to save and close, and waits for it; one that does not close in time is
# stopped, its match lost. Answers the moment the asking began. 15-11-2026
function Close-RunningGame {
    $asked = Get-Date
    foreach ($game in @(Get-Process generalszh -ErrorAction SilentlyContinue)) {
        $message = [GameWindow]::RegisterWindowMessage("ZeroHourSaveAndQuit")
        $none = [IntPtr]::Zero
        [void][GameWindow]::PostMessage($game.MainWindowHandle, $message, $none, $none)
        try {
            Wait-Process -Id $game.Id -Timeout 40 -ErrorAction Stop
            "the game closed by itself" | Write-Host
        }
        catch {
            "the game did not close when asked: stopped, its match is not saved" | Write-Host
            Stop-Process -Id $game.Id -Confirm:$false
            try { Wait-Process -Id $game.Id -Timeout 15 -ErrorAction Stop } catch {}
        }
    }
    return $asked
}

# Copies the built game beside the game's data; the file stays locked a moment after the old
# game ends, so the copy is tried for ten seconds. 15-11-2026
function Copy-BuiltGame {
    foreach ($try in 1..40) {
        try { Copy-Item $built $target -Force -ErrorAction Stop; return $true }
        catch { Start-Sleep -Milliseconds 250 }
    }
    return $false
}

$asked = Close-RunningGame
if (-not (Copy-BuiltGame)) { "the built game could not be copied to $target"; exit 1 }

python (Join-Path $PSScriptRoot "mod\pack_mod.py")
if ($LASTEXITCODE -ne 0) { "the mod could not be packed"; exit 1 }

$arguments = @("-win", "-xres", $Width, "-yres", $Height)
$arguments += @("-mod", (Join-Path $PSScriptRoot "mod\build"))
$saved = (Test-Path $saveFile) -and ((Get-Item $saveFile).LastWriteTime -ge $asked)
if ($Load -ne "") {
    $arguments += @("-loadsave", $Load)
    "continuing the save $Load"
}
elseif ($saved -and -not $Fresh) {
    $arguments += @("-loadsave", "restart.sav")
    "continuing the match saved at $((Get-Item $saveFile).LastWriteTime.ToString('HH:mm:ss'))"
}
else { "starting at the menu: no match was saved on the way" }

$env:ZH_WORLDVIEW_PORT = "$Port"
$game = Start-Process -FilePath $target -ArgumentList $arguments -WorkingDirectory $gameDir `
    -PassThru
"game started, pid $($game.Id), world views on port $Port"

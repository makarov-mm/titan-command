[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Game,
    [Parameter(Mandatory=$true)][string]$Output,
    [ValidateSet(4,8)][int]$Peers = 8
)
$ErrorActionPreference = 'Stop'
$executable = (Resolve-Path -LiteralPath $Game).Path
$folder = [IO.Directory]::CreateDirectory((Join-Path $Output ([Guid]::NewGuid().ToString('N')))).FullName
$listener = Join-Path $folder 'listener.txt'
$children = @()
function Start-RoomPeer([int]$Index, [int]$Port) {
    $out = Join-Path $folder "peer-$Index.log"
    $err = Join-Path $folder "peer-$Index.err"
    $arguments = if ($Peers -eq 4) { "$Port 4" } else { "$Port" }
    $peer = Start-Process -FilePath $executable -WorkingDirectory $folder -WindowStyle Hidden -PassThru `
        -ArgumentList $arguments -RedirectStandardOutput $out -RedirectStandardError $err
    # Keep the native handle open so Windows PowerShell can read the exit code after a fast exit.
    $null = $peer.Handle
    return $peer
}
try {
    $children += Start-RoomPeer 0 0
    $until = [DateTime]::UtcNow.AddSeconds(75)
    while (!(Test-Path -LiteralPath $listener)) {
        if ($children[0].HasExited -or [DateTime]::UtcNow -gt $until) { throw 'No room listener' }
        Start-Sleep -Milliseconds 50
    }
    $port = [int](Get-Content -LiteralPath $listener -Raw)
    if ($port -lt 1 -or $port -gt 65535) { throw 'Invalid loopback port' }
    foreach ($index in 1..($Peers-1)) { $children += Start-RoomPeer $index $port }
    while ($true) {
        $done = 0
        foreach ($child in $children) {
            if ($child.HasExited) {
                if ($child.ExitCode -ne 0) { throw "Room client $($child.Id) returned [$($child.ExitCode)]" }
                ++$done
            }
        }
        if ($done -eq $Peers) { break }
        if ([DateTime]::UtcNow -gt $until) { throw 'Room clients stalled' }
        Start-Sleep -Milliseconds 100
    }
    # Flush the redirected process streams before checking the receipts.
    foreach ($child in $children) { $child.WaitForExit() }
    $seats = @{}
    foreach ($index in 0..($Peers-1)) {
        $log = Get-Content -LiteralPath (Join-Path $folder "peer-$index.log") -Raw
        if (!$log -or $log -notmatch "(?m)^INITIAL seat=([0-7]) orders=$Peers tick=181\r?$") {
            throw "Missing initial receipt from peer $index"
        }
        $seat = $Matches[1]
        $seats[$seat] = $true
        if ($index -eq 0) {
            if ($seat -ne '0' -or $log -notmatch '(?m)^PASS host=closed\r?$') { throw 'Host did not drop' }
        } elseif ($log -notmatch "(?m)^PASS seat=$seat host=1 orders=$($Peers-1) tick=302 winner=7\r?$") {
            throw "Missing migration receipt from seat $seat"
        }
    }
    if ($seats.Count -ne $Peers) { throw 'Duplicate human seat' }
} finally {
    foreach ($child in $children) {
        if (!$child.HasExited) { $child.Kill(); $child.WaitForExit(3000) | Out-Null }
        $child.Dispose()
    }
    Write-Output "Logs in $folder"
    Get-ChildItem -LiteralPath $folder -File -Filter 'peer-*' | ForEach-Object { Get-Content -LiteralPath $_.FullName }
}

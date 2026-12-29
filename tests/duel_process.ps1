[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Game,
    [Parameter(Mandatory=$true)][string]$Output,
    [switch]$Coop,
    [switch]$Migration
)
$ErrorActionPreference = 'Stop'
$gamePath = (Resolve-Path -LiteralPath $Game).Path
$folder = Join-Path $Output ([Guid]::NewGuid().ToString('N'))
$server = [IO.Directory]::CreateDirectory((Join-Path $folder 'host')).FullName
$client = [IO.Directory]::CreateDirectory((Join-Path $folder 'guest')).FullName
$guests = @($client)
if ($Migration) { $guests += [IO.Directory]::CreateDirectory((Join-Path $folder 'guest2')).FullName }
function Start-DuelProbe([string]$Directory, [int]$Port) {
    $mode = if ($Migration) { '--smoke-migration' } elseif ($Coop) { '--smoke-coop' } else { '--smoke-duel' }
    $options = @($mode,$Port,'--windowed','--dx11','--width',960,'--height',540)
    return Start-Process -FilePath $gamePath -WorkingDirectory $Directory -ArgumentList $options -WindowStyle Hidden -PassThru
}
function Read-DuelLog([string]$Directory) {
    $file = Join-Path $Directory 'TitanCommand.log'
    if (Test-Path -LiteralPath $file) {
        $stream = [IO.File]::Open($file, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
        $reader = [IO.StreamReader]::new($stream)
        try { return $reader.ReadToEnd() } finally { $reader.Dispose() }
    }
    return ''
}
$hostProcess = $null
$peers = @()
try {
    $hostProcess = Start-DuelProbe $server 0
    $until = [DateTime]::UtcNow.AddSeconds(50)
    while ((Read-DuelLog $server) -notmatch 'DUEL HOST (\d+)') {
        if ($hostProcess.HasExited -or [DateTime]::UtcNow -gt $until) { throw 'No loopback listener' }
        Start-Sleep -Milliseconds 150
    }
    $port = [int]$Matches[1]
    if ($port -le 0 -or $port -gt 65535) { throw 'Invalid loopback port' }
    foreach ($directory in $guests) { $peers += Start-DuelProbe $directory $port }
    if (!$hostProcess.WaitForExit(90000) -or $hostProcess.ExitCode -ne 0) { throw 'Host probe failed' }
    if ($Migration) {
        $until = [DateTime]::UtcNow.AddSeconds(70)
        $seats = @{}
        foreach ($directory in $guests) {
            while ((Read-DuelLog $directory) -notmatch 'DUEL MIGRATED seat=([12]) host=1 tick=') {
                if ([DateTime]::UtcNow -gt $until -or $peers[0].HasExited -or $peers[1].HasExited) {
                    throw 'Survivor failed to verify migration'
                }
                Start-Sleep -Milliseconds 100
            }
            $seats[$Matches[1]] = $true
            if (!(Test-Path -LiteralPath (Join-Path $directory 'new-host.png'))) { throw 'Missing migration capture' }
        }
        if ($seats.Count -ne 2) { throw 'Duplicate survivor seat' }
        foreach ($directory in $guests) { [IO.File]::WriteAllText((Join-Path $directory 'migration.done'),'ok') }
    }
    foreach ($peer in $peers) {
        if (!$peer.WaitForExit(15000) -or $peer.ExitCode -ne 0) { throw 'Guest probe failed' }
    }
    if ($Coop -and !(Read-DuelLog $client).Contains('VIA DISCOVERY')) { throw 'LAN listing not used' }
    foreach ($directory in (@($server) + $guests)) {
        $role = if ($directory -eq $server) { 'HOST' } else { 'GUEST' }
        if (!$Coop -and !$Migration -and !(Test-Path -LiteralPath (Join-Path $directory 'shared-pause.png'))) {
            throw 'Missing shared pause and chat capture'
        }
        $log = Read-DuelLog $directory
        if (!$log.Contains("DUEL $role PASS") -or !$log.Contains('Clean exit')) { throw 'No successful duel receipt' }
    }
} finally {
    foreach ($process in (@($hostProcess) + $peers)) {
        if ($process -and !$process.HasExited) { $process.Kill(); $process.WaitForExit(3000) | Out-Null }
        if ($process) { $process.Dispose() }
    }
    Write-Output "Logs in $folder"
    foreach ($dir in (@($server) + $guests)) {
        (Read-DuelLog $dir) -split '\r?\n' | Where-Object { $_ -match 'DUEL|Fatal|First frame presented|Clean exit' }
    }
}

[CmdletBinding()]
param(
    [string]$Output = "$PSScriptRoot\..\build\packages",
    [Alias('Universal')]
    [string]$Bin,
    [switch]$Demo
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
if (!$Bin) {
    $tree = if ($Demo) { 'Demo' } else { 'Release' }
    $Bin = "$PSScriptRoot\..\build\$tree\bin"
}
$binRoot = (Resolve-Path -LiteralPath $Bin).Path
$version = (Get-Item -LiteralPath "$binRoot\TitanCommand.exe").VersionInfo
if ($version.ProductVersion -notmatch '^\d+(\.\d+){2,3}$') { throw 'Invalid executable version' }
$product = if ($Demo) { 'Titan Command Demo' } else { 'Titan Command' }
if ($version.ProductName -cne $product) {
    throw "Expected '$product' in $binRoot. Found '$($version.ProductName)'. Check the build and the -Demo switch."
}
$edition = if ($Demo) { 'Demo' } else { 'Universal' }
$name = "TitanCommand-$($version.ProductVersion)-$edition-Win64"
$folder = Join-Path ([IO.Directory]::CreateDirectory($Output).FullName) $name
$zip = "$folder.zip"
if ((Test-Path -LiteralPath $folder) -or (Test-Path -LiteralPath $zip)) {
    throw "Choose a fresh output directory with -Output. Already exists: $folder"
}

# Package only runtime files. All launchers use the same executable.
$files = @('TitanCommand.exe')
foreach ($group in 'music','radio\de','effects') {
    $items = @(Get-ChildItem -LiteralPath "$PSScriptRoot\..\assets\$group" -File -Filter '*.ogg')
    if (!$items.Count) { throw "No Vorbis assets for $group" }
    foreach ($item in $items) { $files += "assets\$group\$($item.Name)" }
}
foreach ($track in 'engine','tracks','hydraulics') {
    $files += "assets\$track.pcm"
}
if ($Demo) {
    # Other TCMap files in a developer's installation may be private.
    foreach ($map in 'pier','canyon','polar','jungle','wind','desert','cut','basin',
                     'industrial','autumn','flooded','concrete','breadbasket','archipelago',
                     'blossom','giza','timberland','icebreaker','pripyat') {
        $files += "assets\maps\$map.tcmap"
    }
} else {
    $maps = @(Get-ChildItem -LiteralPath "$PSScriptRoot\..\assets\maps" -File -Filter '*.tcmap')
    if (!$maps.Count) { throw 'No map assets' }
    foreach ($map in $maps) { $files += "assets\maps\$($map.Name)" }
}
foreach ($stage in 'scene.vert','scene.frag','scene.rt.frag','shadow.vert','reflection.vert','reflection.frag','sprite.vert','sprite.frag',
                   'post.vert','ambient.frag','bloom.frag','finish.frag','hud.vert','hud.frag') {
    $files += "shaders\$stage.spv"
}
foreach ($mode in 'DX11','CPU','Safe','Lite','Windowed','Vulkan','DX12','OpenGL') {
    $files += "TitanCommand-$mode.cmd"
}
foreach ($file in $files) {
    if (!(Test-Path -LiteralPath (Join-Path $binRoot $file) -PathType Leaf)) {
        throw "Missing runtime file: $file"
    }
}
foreach ($file in $files) {
    $path = Join-Path $folder $file
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($path))
    [IO.File]::Copy((Join-Path $binRoot $file), $path)
}
$readme = if ($Demo) { 'DEMO' } else { 'README' }
foreach ($language in 'EN','RU') {
    $info = [IO.File]::ReadAllText("$PSScriptRoot\..\launch\$readme-$language.txt")
    [IO.File]::WriteAllText("$folder\README-$language.txt", ($info -replace '\r?\n', "`r`n"), [Text.UTF8Encoding]::new($true))
}
if ($Demo) {
    # Include the upstream permission notice verbatim without shipping decoder sources.
    $decoder = [IO.File]::ReadAllText("$PSScriptRoot\..\third_party\stb_vorbis.c")
    $mit = [regex]::Match($decoder, '(?s)ALTERNATIVE A - (MIT License\r?\n.*?\r?\nSOFTWARE\.)\r?\n-+')
    if (!$mit.Success) { throw 'Missing stb_vorbis license notice' }
    $credits = @'
TITAN COMMAND DEMO  |  AUDIO AND SOFTWARE CREDITS

The original instrumental music and German radio performances were
generated with OpenAI Sound. The game plays the finished audio locally.

The vehicle and combat sounds use edited excerpts from Freesound.
The original recordings are available under CC0 1.0.
https://creativecommons.org/publicdomain/zero/1.0/

Diesel idle 1.wav by C-V
https://freesound.org/people/C-V/sounds/565598/
G15-23-M-4 Tank Pass By.wav by craigsmith
https://freesound.org/people/craigsmith/sounds/438119/
Demolition excavator field recording by Garuda1982
https://freesound.org/people/Garuda1982/sounds/422081/
gun shot.aif by trip2000
https://freesound.org/people/trip2000/sounds/52357/
Kalashnikov 1 (indoor) by mahecic
https://freesound.org/people/mahecic/sounds/812210/
Cannon fire.WAV by t-man95
https://freesound.org/people/t-man95/sounds/553240/
Big dynamite explosion in an open mine (Chile) by felix.blume
https://freesound.org/people/felix.blume/sounds/475780/

stb_vorbis audio decoder
'@
    $credits += "`n`n" + $mit.Groups[1].Value + "`n"
    [IO.File]::WriteAllText("$folder\CREDITS.txt", ($credits -replace '\r?\n', "`r`n"), [Text.UTF8Encoding]::new($true))
}
[IO.Compression.ZipFile]::CreateFromDirectory($folder, $zip, [IO.Compression.CompressionLevel]::Optimal, $true)
Get-FileHash -LiteralPath $zip -Algorithm SHA256

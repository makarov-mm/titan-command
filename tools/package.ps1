[CmdletBinding()]
param(
    [string]$Output = "$PSScriptRoot\..\build\packages",
    [Alias('Universal')]
    [string]$Bin = "$PSScriptRoot\..\build\Release\bin"
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$binRoot = (Resolve-Path -LiteralPath $Bin).Path
$version = (Get-Item -LiteralPath "$binRoot\TitanCommand.exe").VersionInfo
if (!$version.ProductVersion) { throw 'Missing executable version' }
$name = "TitanCommand-$($version.ProductVersion)-Universal-Win64"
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
$maps = @(Get-ChildItem -LiteralPath "$PSScriptRoot\..\assets\maps" -File -Filter '*.tcmap')
if (!$maps.Count) { throw 'No map assets' }
foreach ($map in $maps) { $files += "assets\maps\$($map.Name)" }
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
$info = [IO.File]::ReadAllText("$PSScriptRoot\..\launch\README-RU.txt")
[IO.File]::WriteAllText("$folder\README-RU.txt", ($info -replace '\r?\n', "`r`n"), [Text.UTF8Encoding]::new($true))
[IO.Compression.ZipFile]::CreateFromDirectory($folder, $zip, [IO.Compression.CompressionLevel]::Optimal, $true)
Get-FileHash -LiteralPath $zip -Algorithm SHA256

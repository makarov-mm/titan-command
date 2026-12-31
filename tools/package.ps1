[CmdletBinding()]
param(
    [string]$Output = "$PSScriptRoot\..\build\packages",
    [Alias('Universal')]
    [string]$Bin,
    [switch]$Demo,
    [switch]$Replace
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
$existing = (Test-Path -LiteralPath $folder) -or (Test-Path -LiteralPath $zip)
if ($existing -and !$Replace) {
    throw "Choose a fresh directory with -Output or use -Replace to refresh the verified package in $folder"
}

# Use an explicit allowlist so local logs, tools and user files stay out of the ZIP.
$files = @('TitanCommand.exe','assets\lib\vorbisfile.dll','assets\lib\LICENSE.txt')
foreach ($group in 'music','radio\de','effects') {
    $items = @(Get-ChildItem -LiteralPath "$PSScriptRoot\..\assets\$group" -File -Filter '*.ogg')
    if (!$items.Count) { throw "No Vorbis assets for $group" }
    foreach ($item in $items) { $files += "assets\$group\$($item.Name)" }
}
foreach ($track in 'engine','tracks','hydraulics') {
    $files += "assets\$track.pcm"
}
$maps = @(Get-ChildItem -LiteralPath "$PSScriptRoot\..\assets\maps" -File -Filter '*.tcmap' |
    ForEach-Object { "assets\maps\$($_.Name)" })
if (!$Demo -and !$maps.Count) { throw 'No map assets' }
if (!$Demo) { $files += $maps }
foreach ($stage in 'scene.vert','scene.frag','scene.rt.frag','shadow.vert','reflection.vert','reflection.frag','sprite.vert','sprite.frag',
                   'post.vert','ambient.frag','bloom.frag','finish.frag','hud.vert','hud.frag') {
    $files += "assets\shaders\$stage.spv"
}
foreach ($file in $files) {
    $source = Join-Path $binRoot $file
    if (!(Get-Item -LiteralPath $source).Length) { throw "Empty runtime file: $file" }
    $original = if ($file -eq 'assets\lib\LICENSE.txt') { 'third_party\xiph\LICENSE.txt' } else { $file }
    if ($original -match '\.(ogg|pcm|tcmap|txt)$' -and
        (Get-FileHash -LiteralPath "$PSScriptRoot\..\$original").Hash -ne (Get-FileHash -LiteralPath $source).Hash) {
        throw "Outdated runtime file: $file"
    }
}

function Assert-GameZip([string]$Path, [string]$Root, [string[]]$Expected, [switch]$AllowLegacy) {
    $archive = [IO.Compression.ZipFile]::OpenRead($Path)
    try {
        $names = @($archive.Entries | ForEach-Object { $_.FullName.Replace('/','\') })
        $prefix = ''
        if ($AllowLegacy -and $names -ccontains "$name\TitanCommand.exe") { $prefix = "$name\" }
        $paths = @($Expected | ForEach-Object { "$prefix$_" })
        if (Compare-Object $paths $names -CaseSensitive) { throw "Unexpected ZIP entries or local files: $Path" }
        foreach ($entry in $archive.Entries) {
            $local = Join-Path $Root $entry.FullName.Substring($prefix.Length)
            $stream = $entry.Open()
            try { $hash = (Get-FileHash -InputStream $stream).Hash } finally { $stream.Dispose() }
            if (!$entry.Length -or $hash -ne (Get-FileHash -LiteralPath $local).Hash) {
                throw "File differs from the ZIP: $local"
            }
        }
    } finally { $archive.Dispose() }
}

# Refresh only a matching archive and extracted copy. Never prune an arbitrary directory.
$oldFiles = @()
if ($existing) {
    $previous = Get-Item -LiteralPath $folder, $zip -Force
    if ($previous | Where-Object { $_.Attributes -band [IO.FileAttributes]::ReparsePoint }) {
        throw "Cannot replace a linked package: $folder"
    }
    $contents = Get-ChildItem -LiteralPath $folder -Recurse -Force
    $legacy = @('README-EN.txt','README-RU.txt','CREDITS.txt') + $maps
    $legacy += @('DX11','CPU','Safe','Lite','Windowed','Vulkan','DX12','OpenGL') | ForEach-Object { "TitanCommand-$_.cmd" }
    $legacy += $files | Where-Object { $_.EndsWith('.spv') } | ForEach-Object { $_.Substring(7) }
    $dirs = 'assets','assets\effects','assets\lib','assets\maps','assets\music','assets\radio','assets\radio\de','assets\shaders','shaders'
    foreach ($item in $contents) {
        $relative = $item.FullName.Substring($folder.Length + 1)
        $allowed = if ($item.PSIsContainer) { $dirs } else { $files + $legacy }
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint -or $allowed -cnotcontains $relative) {
            throw "Unexpected file, directory or link in the old package: $relative"
        }
        if (!$item.PSIsContainer) { $oldFiles += $relative }
    }
    if ($oldFiles -cnotcontains 'TitanCommand.exe') { throw "Invalid package: $folder" }
    Assert-GameZip $zip $folder $oldFiles -AllowLegacy
}

$temp = "$zip.$([guid]::NewGuid()).tmp"
try {
    $archive = [IO.Compression.ZipFile]::Open($temp, 'Create')
    try {
        foreach ($file in $files) {
            [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, (Join-Path $binRoot $file), $file.Replace('\','/'))
        }
    } finally { $archive.Dispose() }
    Assert-GameZip $temp $binRoot $files
    foreach ($file in $files) {
        $path = Join-Path $folder $file
        [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($path))
        [IO.File]::Copy((Join-Path $binRoot $file), $path, $existing)
    }
    Assert-GameZip $temp $folder $files
    foreach ($file in $oldFiles) {
        if ($files -notcontains $file) { Remove-Item -LiteralPath (Join-Path $folder $file) }
    }
    # Older packages carried shaders at the root and maps even in demo builds.
    foreach ($obsolete in 'shaders','assets\maps') {
        $path = Join-Path $folder $obsolete
        if ([IO.Directory]::Exists($path) -and !(Get-ChildItem -LiteralPath $path -Force)) { [IO.Directory]::Delete($path) }
    }
    Move-Item -LiteralPath $temp -Destination $zip -Force
} finally {
    if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp }
}
Get-FileHash -LiteralPath $zip -Algorithm SHA256

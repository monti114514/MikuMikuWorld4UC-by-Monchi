param(
    [Parameter(Mandatory)][string]$Source,
    [Parameter(Mandatory)][string]$Output
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$root = (Resolve-Path -LiteralPath $Source).Path.TrimEnd('\')
$dest = [IO.Directory]::CreateDirectory($Output).FullName
$files = Get-ChildItem -LiteralPath $root -File -Recurse | Sort-Object FullName
$groups = $files | Group-Object -Property {
    $path = $_.FullName.Substring($root.Length + 1).Replace('\', '/')
    switch -Regex ($path) {
        '^MikuMikuWorld\.exe$' { 'editor'; break }
        '^MikuMikuWorld\.Updater\.exe$' { 'updater'; break }
        '^lib(crypto|ssl)-3-x64\.dll$' { 'openssl'; break }
        '^res/(fonts|textures|sound|i18n|shaders|effect)/' { $Matches[1]; break }
        '^res/mmw_icon\.png$' { 'icon'; break }
        '^tools/(ffmpeg\.exe|README\.txt)$' { 'tools'; break }
        default { throw "Unexpected file in update package: $path" }
    }
}

$packages = foreach ($group in $groups) {
    $name = "mmw-update-$($group.Name).zip"
    $target = Join-Path $dest $name
    $archive = [IO.Compression.ZipFile]::Open($target, 'Create')
    try {
        $entries = foreach ($file in $group.Group) {
            $relative = $file.FullName.Substring($root.Length + 1).Replace('\', '/')
            [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $file.FullName, $relative)
            @{ Path = $relative; Sha256 = (Get-FileHash -LiteralPath $file.FullName).Hash }
        }
    }
    finally { $archive.Dispose() }
    @{ Name = $name; Sha256 = (Get-FileHash -LiteralPath $target).Hash; Files = @($entries) }
}

$version = [Diagnostics.FileVersionInfo]::GetVersionInfo((Join-Path $root 'MikuMikuWorld.exe')).FileVersion
if (!$version -or !($groups.Name -contains 'updater')) { throw 'Missing editor version or updater' }
$index = @{ Version = $version; Packages = @($packages) } | ConvertTo-Json -Depth 6 -Compress
[IO.File]::WriteAllText((Join-Path $dest 'mmw-update.json'), $index, [Text.UTF8Encoding]::new($false))

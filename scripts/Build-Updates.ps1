param(
    [Parameter(Mandatory)][string]$Source,
    [Parameter(Mandatory)][string]$Output
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$root = (Resolve-Path -LiteralPath $Source).Path.TrimEnd('\')
$dest = [IO.Directory]::CreateDirectory($Output).FullName
$groups = & "$PSScriptRoot/Get-PackageFiles.ps1" -Source $root | Group-Object GroupName

$packages = foreach ($group in $groups) {
    $name = "mmw-update-$($group.Name).zip"
    $target = Join-Path $dest $name
    $archive = [IO.Compression.ZipFile]::Open($target, 'Create')
    try {
        $entries = foreach ($file in $group.Group) {
            $relative = $file.Relative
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

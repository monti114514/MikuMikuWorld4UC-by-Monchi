param([Parameter(Mandatory)][string]$Source, [switch]$ValidateOnly)

# Use one allowlist for updater archives and the installer's removal list.
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $Source).Path.TrimEnd('\')
Get-ChildItem -LiteralPath $root -Recurse -File -Force | Sort-Object FullName | ForEach-Object {
    $path = $_.FullName.Substring($root.Length + 1).Replace('\', '/')
    $group = switch -Regex ($path) {
        # v2.0.x updaters overwrite any file present in an archive. Keep user skins out of all releases.
        '^res/textures/(spr/|(notes[123]|longNoteLine|stage|touchLine_eff|guideColors)\.png$)' {
            throw "User skin path in release staging area: $path. Use a clean build with textures/defaults/."
        }
        '^MikuMikuWorld\.exe$' { 'editor'; break }
        '^MikuMikuWorld\.Updater\.exe$' { 'updater'; break }
        '^lib(crypto|ssl)-3-x64\.dll$' { 'openssl'; break }
        '^res/(fonts|textures|sound|i18n|shaders|effect)/' { $Matches[1]; break }
        '^res/mmw_icon\.png$' { 'icon'; break }
        '^tools/(ffmpeg\.exe|README\.txt)$' { 'tools'; break }
        default { throw "Unexpected file in update package: $path" }
    }
    if (!$ValidateOnly) {
        [pscustomobject]@{ FullName = $_.FullName; Relative = $path; GroupName = $group }
    }
}

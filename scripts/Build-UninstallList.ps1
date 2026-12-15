param(
    [Parameter(Mandatory)][string]$Source,
    [Parameter(Mandatory)][string]$Output
)

$ErrorActionPreference = 'Stop'
$files = & "$PSScriptRoot/Get-PackageFiles.ps1" -Source $Source
if (!($files.GroupName -contains 'editor')) { throw 'Missing editor executable' }
$directories = @{}
$lines = foreach ($file in $files) {
    $path = $file.Relative.Replace('/', '\').Replace('$', '$$')
    '  Delete "$INSTDIR\' + $path + '"'
    while ($path = [IO.Path]::GetDirectoryName($path)) {
        $directories[$path] = $true
    }
}
# Remove only empty directories, children before parents.
$lines = @($lines) + @($directories.Keys | Sort-Object Length -Descending | ForEach-Object {
    '  RMDir "$INSTDIR\' + $_ + '"'
})
[IO.File]::WriteAllLines($Output, $lines, [Text.UTF8Encoding]::new($true))

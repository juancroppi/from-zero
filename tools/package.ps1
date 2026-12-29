# Builds FROM ZERO and assembles a portable release folder and ZIP in release\.
# Usage: .\tools\package.ps1 [-SkipBuild]
param([switch]$SkipBuild)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')

if (-not $SkipBuild) {
    & "$PWD\build.ps1"
    if ($LASTEXITCODE) { throw 'Build failed' }
}

$version = (Select-String -Path CMakeLists.txt -Pattern 'project\(FromZero VERSION ([\d.]+)').Matches[0].Groups[1].Value
$name = "FromZero-$version-win-x64"
$stage = Join-Path $PWD "release\$name"
$zip = "$stage.zip"

# Returns the DLLs imported by a PE32+ image.
function Get-Imports([string]$path) {
    $b = [IO.File]::ReadAllBytes($path)
    $pe = [BitConverter]::ToInt32($b, 0x3C)
    if ([BitConverter]::ToUInt16($b, $pe + 4) -ne 0x8664) { throw "$path is not an x64 executable" }
    $nsec = [BitConverter]::ToUInt16($b, $pe + 6)
    $opt = $pe + 24
    $sec = $opt + [BitConverter]::ToUInt16($b, $pe + 20)
    function Off([int]$rva) {
        for ($i = 0; $i -lt $nsec; $i++) {
            $s = $sec + 40 * $i
            $va = [BitConverter]::ToInt32($b, $s + 12)
            if ($rva -ge $va -and $rva -lt $va + [BitConverter]::ToInt32($b, $s + 16)) { return $rva - $va + [BitConverter]::ToInt32($b, $s + 20) }
        }
        throw "bad RVA in $path"
    }
    $d = Off ([BitConverter]::ToInt32($b, $opt + 120))
    while (($n = [BitConverter]::ToInt32($b, $d + 12)) -ne 0) {
        $o = Off $n; $e = [Array]::IndexOf($b, [byte]0, $o)
        [Text.Encoding]::ASCII.GetString($b, $o, $e - $o)
        $d += 20
    }
}

$allowed = 'kernel32.dll', 'user32.dll', 'gdi32.dll', 'comdlg32.dll', 'shell32.dll', 'ole32.dll', 'dwmapi.dll'
foreach ($exe in 'FromZero.exe', 'z8tool.exe') {
    $p = (Resolve-Path "dist\$exe").Path
    $v = (Get-Item $p).VersionInfo
    if ($v.ProductVersion -ne $version -or $v.ProductName -ne 'FROM ZERO') { throw "$exe has unexpected version metadata" }
    $deps = @(Get-Imports $p)
    $bad = @($deps | Where-Object { $allowed -notcontains $_.ToLower() -and $_ -notmatch '^api-ms-win-crt-' })
    if ($bad) { throw "$exe depends on non-system DLLs: $($bad -join ', ')" }
    Write-Host "$exe $version imports: $($deps -join ', ')"
}

New-Item -ItemType Directory -Force release | Out-Null
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
if (Test-Path $zip) { Remove-Item -Force $zip }
New-Item -ItemType Directory $stage, "$stage\docs" | Out-Null

Copy-Item dist\FromZero.exe, dist\z8tool.exe, README.md, LICENSE $stage
Copy-Item docs\*.md "$stage\docs"
Get-ChildItem examples -Recurse -Filter *.z8asm | ForEach-Object {
    $rel = if ($_.Directory.Parent.Name -eq 'es') { "es\$($_.Directory.Name)" } else { $_.Directory.Name }
    $dir = "$stage\examples\$rel"
    New-Item -ItemType Directory -Force $dir | Out-Null
    Copy-Item -LiteralPath $_.FullName $dir
}

# Smoke-test every packaged example with the packaged tool.
$tool = "$stage\z8tool.exe"
$endless = '19_clock', '21_led_panel', '24_life'
$count = 0
foreach ($f in Get-ChildItem "$stage\examples" -Recurse -Filter *.z8asm) {
    $a = @($f.FullName, '-n', '1000000')
    if ($f.BaseName -eq '18_calculator') { $a += '-k', '12*7|q' }
    $ErrorActionPreference = 'Continue'   # Windows PowerShell 5.1 treats redirected stderr as an error
    $out = (& $tool @a 2>&1 | ForEach-Object { "$_" }) -join "`n"
    $ErrorActionPreference = 'Stop'
    $want = if ($endless -contains $f.BaseName) { '\[(PAUSED|RUNNING)\]' } else { '\[HALTED\]' }
    if ($LASTEXITCODE -or $out -notmatch $want) { throw "Example $($f.Name) failed:`n$out" }
    $count++
}
Write-Host "$count examples ran successfully"

Add-Type -AssemblyName System.IO.Compression.FileSystem
[IO.Compression.ZipFile]::CreateFromDirectory($stage, $zip, 'Optimal', $true)
$hash = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()
[IO.File]::WriteAllText("$zip.sha256", "$hash  $name.zip`n")
Write-Host "Packaged $zip"
Write-Host "SHA256 $hash"

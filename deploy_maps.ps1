# Puts a new XAPOFX1_5.dll next to every map's server exe (D:\Warden\Servers\*). A running server keeps the old one, which is renamed aside; the map takes the new one at its next start.
# deploy_maps.ps1 -New <dll> -Md5 <hash> [-Check]    -Check only reports. Old copies (*.old-*) that no process holds any more are deleted.
param([string]$New, [string]$Md5, [switch]$Check)
$ErrorActionPreference = 'Stop'
if (-not $Check -and (Get-FileHash $New -Algorithm MD5).Hash -ne $Md5) { 'the new file is damaged, nothing done'; exit 1 }
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'; $good = 0; $all = 0
foreach ($d in Get-ChildItem D:\Warden\Servers -Directory) {
    $w = Join-Path $d.FullName 'ShooterGame\Binaries\Win64'
    if (-not (Test-Path (Join-Path $w 'ShooterGameServer.exe'))) { continue }
    $all++; $f = Join-Path $w 'XAPOFX1_5.dll'; $what = 'same already'
    if (-not $Check -and (-not (Test-Path $f) -or (Get-FileHash $f -Algorithm MD5).Hash -ne $Md5)) {
        $old = "$f.old-$stamp"
        try {
            Copy-Item $New "$f.new" -Force
            if (Test-Path $f) { Rename-Item $f $old }
            Rename-Item "$f.new" $f; $what = 'copied'
        } catch {
            $what = "FAILED: $($_.Exception.Message)"
            if (-not (Test-Path $f) -and (Test-Path $old)) { Rename-Item $old $f }
        }
    }
    $left = 0
    foreach ($o in Get-ChildItem "$f.old-*") { if (-not $Check) { try { Remove-Item $o.FullName -Force; continue } catch {} }; $left++ }
    $h = if (Test-Path $f) { (Get-FileHash $f -Algorithm MD5).Hash } else { 'MISSING' }
    if ($h -eq $Md5) { $good++ }
    '{0,-15} {1} {2}, old copies {3}' -f $d.Name, $h.Substring(0, 8), $what, $left
}
"$good of $all maps have the new file"

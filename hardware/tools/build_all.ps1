# Baut das KiCad-Projekt der Musikbox-Traegerplatine komplett unter Windows.
#
# Aufruf im Repo-Ordner (PowerShell):
#   powershell -ExecutionPolicy Bypass -File hardware\tools\build_all.ps1
#   powershell -ExecutionPolicy Bypass -File hardware\tools\build_all.ps1 -Route   # mit Autorouter
#
# Schritte:
#   1. Netzliste, Schaltplan, Symbole, Projektdatei erzeugen (gen_netlist.py, gen_kicad.py)
#   2. Platine platzieren (build_pcb.py place)
#   3. Mit -Route: Freerouting (Java 21+) zieht die Leiterbahnen, Import, Flaechen fuellen
#   4. ERC, DRC und Bestueckungsdruck-Pruefung (check_silk.py) als Berichte in hardware\kicad\reports\
#   5. Gerber und Bohrdaten als ZIP in hardware\kicad\fertigung\
param(
    [switch]$Route,
    [string]$KiCadBin = ""
)
$ErrorActionPreference = "Stop"
$Tools = Split-Path -Parent $MyInvocation.MyCommand.Path
$KiCadDir = Join-Path (Split-Path -Parent $Tools) "kicad"

if (-not $KiCadBin) {
    $cand = Get-ChildItem "C:\Program Files\KiCad" -Directory -ErrorAction SilentlyContinue |
        Sort-Object Name -Descending | ForEach-Object { Join-Path $_.FullName "bin" } |
        Where-Object { Test-Path (Join-Path $_ "kicad-cli.exe") } | Select-Object -First 1
    if (-not $cand) { throw "KiCad nicht gefunden. Pfad mit -KiCadBin angeben." }
    $KiCadBin = $cand
}
$Py = Join-Path $KiCadBin "python.exe"
$Cli = Join-Path $KiCadBin "kicad-cli.exe"
Write-Host "KiCad: $KiCadBin"

Push-Location $Tools
try {
    & $Py gen_netlist.py; if ($LASTEXITCODE) { throw "gen_netlist fehlgeschlagen" }
    & $Py gen_kicad.py;   if ($LASTEXITCODE) { throw "gen_kicad fehlgeschlagen" }
    & $Py build_pcb.py place; if ($LASTEXITCODE) { throw "build_pcb place fehlgeschlagen" }

    if ($Route) {
        $jar = Join-Path $Tools "freerouting.jar"
        if (-not (Test-Path $jar)) {
            throw "freerouting.jar fehlt in $Tools (https://github.com/freerouting/freerouting/releases)"
        }
        & $Py build_pcb.py dsn; if ($LASTEXITCODE) { throw "DSN-Export fehlgeschlagen" }
        $dsn = Join-Path $KiCadDir "musikbox-traeger.dsn"
        $ses = Join-Path $KiCadDir "musikbox-traeger.ses"
        # Java: portable JRE in tools\jre (git-ignoriert) bevorzugen, sonst java aus dem PATH
        $java = Join-Path $Tools "jre\bin\java.exe"
        if (-not (Test-Path $java)) { $java = "java" }
        if (Test-Path $ses) { Remove-Item $ses }
        & $java -jar $jar -de $dsn -do $ses -mp 30 --gui.enabled=false
        if (-not (Test-Path $ses)) { throw "Freerouting hat keine SES-Datei erzeugt" }
        & $Py build_pcb.py ses; if ($LASTEXITCODE) { throw "SES-Import fehlgeschlagen" }
    }
} finally { Pop-Location }

$Reports = Join-Path $KiCadDir "reports"
New-Item -ItemType Directory -Force $Reports | Out-Null
$sch = Join-Path $KiCadDir "musikbox-traeger.kicad_sch"
$pcb = Join-Path $KiCadDir "musikbox-traeger.kicad_pcb"
& $Cli sch erc -o (Join-Path $Reports "erc.rpt") $sch
& $Cli pcb drc --schematic-parity --refill-zones --save-board -o (Join-Path $Reports "drc.rpt") $pcb
# Bestueckungsdruck wie der JLCPCB-DFM-Check (Strichstaerke, Abstand zu Bohrungen und Pads)
& $Py (Join-Path $Tools "check_silk.py") $pcb | Tee-Object -FilePath (Join-Path $Reports "silk.rpt")
if ($LASTEXITCODE) { Write-Warning "Bestueckungsdruck: Befunde in reports\silk.rpt" }
& $Cli sch export pdf -o (Join-Path $Reports "schaltplan.pdf") $sch
& $Cli pcb export pdf --layers "F.Cu,B.Cu,F.SilkS,Edge.Cuts" -o (Join-Path $Reports "platine.pdf") $pcb

$Fab = Join-Path $KiCadDir "fertigung"
$Gerb = Join-Path $Fab "gerber"
if (Test-Path $Gerb) { Remove-Item -Recurse -Force $Gerb }
New-Item -ItemType Directory -Force $Gerb | Out-Null
& $Cli pcb export gerbers --subtract-soldermask --layers "F.Cu,B.Cu,F.Mask,B.Mask,F.SilkS,B.SilkS,Edge.Cuts" -o "$Gerb\" $pcb
# PTH und NPTH in getrennten Dateien (JLCPCB); Bohrplan nur als Bericht, nicht im Upload-ZIP
& $Cli pcb export drill --format excellon --excellon-units mm --excellon-separate-th --generate-map --map-format pdf -o "$Gerb\" $pcb
Get-ChildItem $Gerb -Filter "*-drl_map.pdf" | Move-Item -Destination $Reports -Force
# Bestueckung bei JLCPCB (SMT/THT-DFM): BOM und CPL im JLC-Format, neben dem ZIP (nicht darin)
& $Py (Join-Path $Tools "gen_jlc_assembly.py") $pcb; if ($LASTEXITCODE) { throw "gen_jlc_assembly fehlgeschlagen" }
$zip = Join-Path $Fab "musikbox-traeger-gerber.zip"
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path (Get-ChildItem $Gerb -File | Where-Object { $_.Name -notlike "*-drl_map.pdf" }).FullName -DestinationPath $zip
Write-Host ""
Write-Host "Fertig. Berichte: $Reports"
Write-Host "Fertigungsdaten: $zip"

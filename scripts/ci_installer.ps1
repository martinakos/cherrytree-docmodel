# Check that the Windows installer works next to the original CherryTree: install both, in
# both orders, open a document and uninstall. Usage: ci_installer.ps1 SETUP_PROGRAM
# It installs and uninstalls programs: only for a computer of the GitHub workflows.
param([Parameter(Mandatory)] [string] $Setup)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
trap {
  Write-Host "::error title=Installer::line $($_.InvocationInfo.ScriptLineNumber): $_"
  exit 1
}
if (!$env:GITHUB_ACTIONS) { throw 'Only for the GitHub workflows' }

$originalUrl = 'https://github.com/giuspen/cherrytree/releases/download/v1.7.4/cherrytree_1.7.4.0_win64_setup.exe'
$originalSetup = Join-Path $env:RUNNER_TEMP 'original_setup.exe'
$originalExe = Join-Path $env:ProgramFiles 'CherryTree\ucrt64\bin\cherrytree.exe'
$docModelExe = Join-Path $env:ProgramFiles 'CherryTree DocModel\ucrt64\bin\cherrytree-docmodel.exe'

function Assert([bool] $Condition, [string] $Message) {
  if (!$Condition) {
    Write-Host "::error title=Installer::$Message"
    exit 1
  }
  Write-Host "ok: $Message"
}

function Install([string] $Program) {
  $process = Start-Process $Program -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART' -PassThru
  $null = $process.Handle # without this the exit code is not kept
  Assert $process.WaitForExit(300000) "$(Split-Path $Program -Leaf) finishes"
  Assert ($process.ExitCode -eq 0) "$(Split-Path $Program -Leaf) ends without an error"
}

function Get-FileType([string] $Extension) {
  $key = Get-Item "Registry::HKEY_CLASSES_ROOT\$Extension" -ErrorAction SilentlyContinue
  if ($key) { $key.GetValue('') }
}

function Get-Uninstaller {
  $key = 'Registry::HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\{AD89BD72-1B1A-441F-B01C-30C4612A4A16}_is1'
  (Get-ItemProperty $key).UninstallString.Trim('"')
}

function Assert-Original([string] $When) {
  Assert (Test-Path $originalExe) "the original is installed $When"
  Assert ((Get-FileType '.ctb') -eq 'CherryTreeB') "the original opens its documents $When"
}

function Assert-DocModel([string] $When) {
  Assert (Test-Path $docModelExe) "DocModel is installed $When"
  Assert ((Get-FileType '.ctbx') -eq 'CherryTreeDocModelB') "DocModel opens its documents $When"
  Assert (Test-Path (Get-Uninstaller)) "the uninstaller of DocModel is there $When"
}

Invoke-WebRequest -UseBasicParsing $originalUrl -OutFile $originalSetup
Install $originalSetup
Assert-Original 'at the start'

Install $Setup
Assert-Original 'after DocModel'
Assert-DocModel 'after the original'

Install $Setup
Assert-Original 'after an update of DocModel'
Assert-DocModel 'after an update of DocModel'

Install $originalSetup
Assert-Original 'after an update of the original'
Assert-DocModel 'after an update of the original'

$document = Join-Path $env:RUNNER_TEMP 'installed.ctbx'
Copy-Item (Get-ChildItem 'tests\data_*\test_*.ctb' | Select-Object -First 1).FullName $document
Invoke-Item $document
$opened = $null
for ($i = 0; $i -lt 30 -and !$opened; ++$i) {
  Start-Sleep 1
  $opened = Get-Process 'cherrytree-docmodel' -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $docModelExe }
}
Assert ([bool] $opened) 'a double-click on a document of DocModel opens it in the installed program'
Start-Sleep 5
$opened.Refresh()
Assert (!$opened.HasExited) 'the installed program keeps running'
$opened | Stop-Process -Force
$opened.WaitForExit()

Install (Get-Uninstaller)
for ($i = 0; $i -lt 30 -and (Test-Path $docModelExe); ++$i) { Start-Sleep 1 }
Assert (!(Test-Path $docModelExe)) 'DocModel is uninstalled'
Assert (!(Get-FileType '.ctbx')) 'its file type is removed'
Assert-Original 'after DocModel is uninstalled'
Write-Host '::notice title=Installer::works next to the original CherryTree'

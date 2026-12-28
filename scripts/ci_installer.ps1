# pictures of the installer (licence page) and of the icons
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
New-Item -ItemType Directory -Force shots | Out-Null
$setup=(Resolve-Path dl\*setup.exe).Path
Start-Process $setup -ArgumentList '/LANG=english'
Start-Sleep 8
$b=[System.Windows.Forms.SystemInformation]::VirtualScreen
$i=New-Object System.Drawing.Bitmap $b.Width,$b.Height
[System.Drawing.Graphics]::FromImage($i).CopyFromScreen($b.Location,[System.Drawing.Point]::Empty,$b.Size)
$i.Save("$PWD\shots\installer.png")
Get-Process | Where-Object MainWindowTitle | ForEach-Object { "window: $($_.MainWindowTitle)" }
Get-Process *setup* | Stop-Process -Force
Start-Process $setup -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART' -Wait
$exe=(Get-ChildItem "$env:ProgramFiles\CherryTree*" -Recurse -Filter cherrytree-docmodel.exe)[0].FullName; $exe
Get-Content (Get-ChildItem "$env:ProgramFiles\CherryTree*" -Recurse -Filter license.txt)[0].FullName -TotalCount 3
[System.Drawing.Icon]::ExtractAssociatedIcon($setup).ToBitmap().Save("$PWD\shots\icon_setup.png")
[System.Drawing.Icon]::ExtractAssociatedIcon($exe).ToBitmap().Save("$PWD\shots\icon_exe.png")
$lnk=(Get-ChildItem "$env:ProgramData\Microsoft\Windows\Start Menu" -Recurse -Filter 'CherryTree DocModel.lnk')[0].FullName
[System.Drawing.Icon]::ExtractAssociatedIcon($lnk).ToBitmap().Save("$PWD\shots\icon_menu.png"); $lnk
"document icon: " + (Get-ItemProperty 'Registry::HKEY_CLASSES_ROOT\CherryTreeDocModelB\DefaultIcon').'(default)'

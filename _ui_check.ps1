Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.Windows.Forms
$sig = '[DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);'
Add-Type -MemberDefinition $sig -Name U32 -Namespace Win32 | Out-Null

Get-Process m3u_player -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 500
Start-Process -FilePath "D:\GY\project\m3u_winbar\m3u_player.exe"
Start-Sleep -Milliseconds 1200
[Win32.U32]::SetCursorPos(2, 400) | Out-Null
Start-Sleep -Milliseconds 1000

$b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$bmp = New-Object System.Drawing.Bitmap($b.Width, $b.Height)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.CopyFromScreen(0, 0, 0, 0, $bmp.Size)
$rect = New-Object System.Drawing.Rectangle(0, 0, 380, 900)
$crop = New-Object System.Drawing.Bitmap($rect.Width, $rect.Height)
$gc = [System.Drawing.Graphics]::FromImage($crop)
$gc.DrawImage($bmp, (New-Object System.Drawing.Rectangle(0,0,$rect.Width,$rect.Height)), $rect, [System.Drawing.GraphicsUnit]::Pixel)
$gc.Dispose(); $g.Dispose(); $bmp.Dispose()
$crop.Save("D:\GY\project\m3u_winbar\_ui_crop.png"); $crop.Dispose()
Write-Output "SHOT_DONE"

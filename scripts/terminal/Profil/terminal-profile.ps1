[CmdletBinding()]
param(
    [string]$BackgroundImage,
    [string]$MusicFolder,
    [ValidateRange(0,1)][double]$BackgroundOpacity = 0.18,
    [switch]$PickImage,
    [switch]$Remove
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$fragmentFolder = Join-Path $env:LOCALAPPDATA 'Microsoft\Windows Terminal\Fragments\TermWave'
$fragment = Join-Path $fragmentFolder 'termwave.json'
if ($Remove) {
    if (Test-Path -LiteralPath $fragment) { Remove-Item -LiteralPath $fragment }
    Write-Host 'TermWave terminal profili kaldirildi.'
    return
}
$exe = Join-Path $root 'TermWave.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw 'TermWave.exe bulunamadi. ZIP dosyasinin tamamini ayikla.' }
if ($PickImage) {
    Add-Type -AssemblyName System.Windows.Forms
    $dialog = New-Object System.Windows.Forms.OpenFileDialog
    $dialog.Title = 'TermWave arka plan fotografini sec'
    $dialog.Filter = 'Gorseller|*.jpg;*.jpeg;*.png;*.gif|Tum dosyalar|*.*'
    try {
        if ($dialog.ShowDialog() -ne [Windows.Forms.DialogResult]::OK) { return }
        $BackgroundImage = $dialog.FileName
    } finally { $dialog.Dispose() }
}
if ($MusicFolder -and $MusicFolder.Contains('"')) { throw 'Klasor yolunda tirnak olamaz.' }
$launchCommand = '"' + $exe + '"'
if ($MusicFolder) { $launchCommand += ' "' + $MusicFolder.Replace('\','/') + '"' }
$profile = [ordered]@{
    guid = '{eb04392b-f42e-48e7-9ec7-590088e6cfba}'
    name = 'TermWave'
    commandline = $launchCommand
    startingDirectory = $root
    closeOnExit = 'graceful'
    font = @{ size = 12 }
    padding = '12'
    colorScheme = 'TermWave Night'
    opacity = 95
    useAcrylic = $false
}
Add-Type -AssemblyName System.Drawing
if ([System.Drawing.FontFamily]::Families.Name -contains 'JetBrains Mono') {
    $profile.font.face = 'JetBrains Mono'
}
if ($BackgroundImage) {
    $resolved = (Resolve-Path -LiteralPath $BackgroundImage).Path
    $profile.backgroundImage = $resolved
    $profile.backgroundImageOpacity = $BackgroundOpacity
    $profile.backgroundImageStretchMode = 'uniformToFill'
    $profile.backgroundImageAlignment = 'center'
}
$scheme = [ordered]@{
    name='TermWave Night'; background='#0B1017'; foreground='#E4EAF2'; cursorColor='#4DDBC7'; selectionBackground='#284350'
    black='#151D29'; red='#F7768E'; green='#4DDBC7'; yellow='#E8BA72'; blue='#7AA2F7'; purple='#BB9AF7'; cyan='#72D7E7'; white='#C6CEDB'
    brightBlack='#64748B'; brightRed='#FF91A4'; brightGreen='#81E9C5'; brightYellow='#F3D192'; brightBlue='#9AB9FF'; brightPurple='#D0B5FF'; brightCyan='#9BE5EE'; brightWhite='#F2F6FC'
}
$document = @{ profiles = @($profile); schemes = @($scheme) } | ConvertTo-Json -Depth 8
New-Item -ItemType Directory -Path $fragmentFolder -Force | Out-Null
if (Test-Path -LiteralPath $fragment) { Copy-Item -LiteralPath $fragment -Destination "$fragment.bak" -Force }
[IO.File]::WriteAllText($fragment, $document, [Text.UTF8Encoding]::new($false))
Write-Host 'TermWave profili hazir. Windows Terminali yeniden acip profil listesinden TermWave sec.' -ForegroundColor Cyan

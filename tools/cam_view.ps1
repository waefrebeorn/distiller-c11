# cam_view.ps1 -- always-on-top window that reloads the live rig frame.
# The camera is owned by ffmpeg (cam_preview.cmd); this only displays the PNG
# it keeps rewriting, so the picture and the agent's measurements share one
# capture path.
param(
    [string]$Path = "C:\Users\eman5\hermes-reports\qa\live.png",
    [int]$IntervalMs = 400
)

Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

$form = New-Object System.Windows.Forms.Form
$form.Text = "DISTILLER rig framing -- red=panel  green=card white"
$form.Width = 1320
$form.Height = 1060
$form.TopMost = $true
$form.BackColor = [System.Drawing.Color]::Black
$form.StartPosition = "Manual"
$form.Location = New-Object System.Drawing.Point(20, 20)

$pic = New-Object System.Windows.Forms.PictureBox
$pic.Dock = "Fill"
$pic.SizeMode = [System.Windows.Forms.PictureBoxSizeMode]::Zoom
$form.Controls.Add($pic)

$lbl = New-Object System.Windows.Forms.Label
$lbl.Text = "waiting for first frame..."
$lbl.ForeColor = [System.Drawing.Color]::LightGray
$lbl.BackColor = [System.Drawing.Color]::Black
$lbl.AutoSize = $true
$lbl.Location = New-Object System.Drawing.Point(8, 8)
$form.Controls.Add($lbl)
$lbl.BringToFront()

$script:lastWrite = [DateTime]::MinValue

$timer = New-Object System.Windows.Forms.Timer
$timer.Interval = $IntervalMs
$timer.Add_Tick({
    try {
        if (-not (Test-Path -LiteralPath $Path)) { return }
        $w = (Get-Item -LiteralPath $Path).LastWriteTime
        if ($w -eq $script:lastWrite) { return }
        # copy first: ffmpeg may be mid-write on the original
        $tmp = Join-Path $env:TEMP ("live_view_{0}.png" -f $PID)
        Copy-Item -LiteralPath $Path -Destination $tmp -Force
        $img = [System.Drawing.Image]::FromFile($tmp)
        $old = $pic.Image
        $pic.Image = $img
        if ($old) { $old.Dispose() }
        $script:lastWrite = $w
        $lbl.Text = "frame " + $w.ToString("HH:mm:ss")
    } catch { }
})
$timer.Start()
$form.Add_Shown({ $form.Activate() })
[void]$form.ShowDialog()

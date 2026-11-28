@echo off
rem cam_preview.cmd -- live framing window for the distiller e-ink rig.
rem Shows the onn. webcam at half native resolution with the framing targets
rem drawn on it:
rem   RED   = where the 240x416 panel screen should sit (the crop I measure)
rem   GREEN = where the ColorChecker white step bar should sit
rem   grid  = thirds, for level/centering
rem Adjust the camera/device until the panel's ACTIVE SCREEN fills the red box
rem and the card's white bar sits inside the green one, then this window is the
rem same framing every measurement uses.
setlocal
set "DEV=onn. USB 2.0 webcam"
set "OUT=%~dp0..\..\..\..\hermes-reports\qa\live.png"
set "VF=scale=1296:972,drawgrid=w=216:h=162:t=1:color=white@0.22,drawbox=x=310:y=150:w=280:h=410:color=red@0.9:t=5,drawbox=x=596:y=170:w=62:h=330:color=lime@0.9:t=4,fps=2"
rem dshow is exclusive: ONE process owns the camera and rewrites live.png twice
rem a second. cam_view.ps1 only displays that PNG, so the window and the agent's
rem measurements share a single capture path instead of fighting over the device.
ffmpeg -hide_banner -loglevel error -f dshow -video_size 2592x1944 -framerate 30 -i "video=%DEV%" -vf "%VF%" -update 1 -y "%OUT%"
endlocal

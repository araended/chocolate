# chocolate

## Joystick preview

Install standard Windows Python 3.12 (for example, from python.org). If you install it for your user with the default options, use its full path below so PowerShell does not accidentally use an MSYS2 Python. If Python is installed elsewhere, change `$python` to its `python.exe` path.

```powershell
$python = "$env:LocalAppData\Programs\Python\Python312\python.exe"
& $python --version
& $python -m venv .venv-win
.\.venv-win\Scripts\python.exe -m pip install -r requirements.txt
```

Connect a joystick, then run the preview from the repository root:

```powershell
.\.venv-win\Scripts\python.exe software\preview_control.py
```

The preview displays generated control values but does not send UDP packets or control the device. Press `Ctrl+C` to stop. Use the same `.venv-win` Python for both installation and running the preview.

## Joystick LAN controller

Connect a joystick and the ROV to the network, then run:

```powershell
.\.venv-win\Scripts\python.exe software\send_lan.py
```

This opens the live UDP controller for `192.168.42.177:8888`. Motor PWM keys:

- `1/2`, `3/4`, `5/6`, `7/8`: decrease/increase PWM for each motor direction
- `Q/E`, `Z/X`: decrease/increase kick PWM for motors 1 and 2
- `[` / `]`: decrease/increase kick duration
- Holding `L1+L2` or `R1+R2` uses PWM 255 in that motor's last direction

The firmware accepts the original 8-field ROV packet, the existing 10-field packet, and the 15-field packet with custom motor settings.

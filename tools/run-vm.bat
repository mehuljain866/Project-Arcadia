@echo off
rem Launches a local Project Arcadia OS preview VM (QEMU x86_64 UI preview, NOT HiChip E3100 MIPS emulation).
rem Usage: run-vm.bat "C:\path\to\disk.qcow2"   (or place disk.qcow2 beside this script / in vm_plat\)
rem Controls: Arrows = D-Pad | A/B/X/Y = A/B/X/Y | L/R = L1/R1 | [ / ] = L2/R2 | Enter = START | Esc = SELECT | F = FN | - / = = Vol | P = Power
setlocal
set "QEMU=C:\Program Files\qemu\qemu-system-x86_64.exe"
if not exist "%QEMU%" (
    echo QEMU was not found at: %QEMU%
    echo Install QEMU for Windows from https://www.qemu.org/download/#windows
    pause
    exit /b 1
)
set "VM=%~1"
if "%VM%"=="" if exist "%~dp0..\vm_plat\disk.qcow2" set "VM=%~dp0..\vm_plat\disk.qcow2"
if "%VM%"=="" if exist "%~dp0disk.qcow2" set "VM=%~dp0disk.qcow2"
if "%VM%"=="" (
    echo No VM disk image found.
    echo Pass your disk.qcow2 path:  run-vm.bat "C:\path\to\disk.qcow2"
    pause
    exit /b 1
)
if not exist "%VM%" (
    echo VM disk image not found: %VM%
    pause
    exit /b 1
)
echo Starting Project Arcadia VM (tear-free SDL window)...
start "" "%QEMU%" -accel whpx -cpu max -smp 4 -m 4096 -drive "file=%VM%,if=virtio,format=qcow2" -netdev "user,id=net0,hostfwd=tcp:127.0.0.1:2222-:22" -device virtio-net-pci,netdev=net0 -vga std -display sdl -name "Project Arcadia VM" -monitor none

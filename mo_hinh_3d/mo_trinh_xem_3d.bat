@echo off
chcp 65001 >nul
cd /d "%~dp0"
echo ============================================================
echo   TRINH THEO DOI FILE IN 3D - NHOM 13 (LIVE WATCH)
echo ============================================================
echo.
echo Dang mo trinh duyet tai: http://localhost:8765/viewer_3d.html
echo Moi lan ban sua .scad va xuat lai .stl, giao dien 3D se TU DONG cap nhat sau 2 giay!
echo Nhan Ctrl+C hoac dong cua so nay de dung server.
echo.
start "" "http://localhost:8765/viewer_3d.html"
python -m http.server 8765 --bind 127.0.0.1
pause

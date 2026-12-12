@echo off
setlocal
chcp 65001 >nul
cd /d "%~dp0"
if not exist "node_cli\node_modules" (
  echo Installing Node.js dependencies...
  call npm install --prefix node_cli
  if errorlevel 1 exit /b 1
)
node "node_cli\server.js" %*
endlocal

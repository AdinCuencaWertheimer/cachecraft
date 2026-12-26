$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
npm.cmd ci
if ($LASTEXITCODE) {throw 'npm ci failed'}
npm.cmd run build
if ($LASTEXITCODE) {throw 'Dashboard build failed'}
zig c++ -std=c++17 -O1 src/server.cpp -lws2_32 -o cachecraft.exe
if ($LASTEXITCODE) {throw 'Server build failed'}

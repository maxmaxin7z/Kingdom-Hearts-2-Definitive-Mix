[CmdletBinding()]
param(
 [ValidateSet("Debug","Release")][string]$Configuration="Release",
 [switch]$Clean,[switch]$SkipTests,[switch]$SkipInstaller
)
$ErrorActionPreference="Stop"
$gitSha=(git -C (Join-Path $PSScriptRoot "..") rev-parse --short HEAD).Trim()
if($LASTEXITCODE -ne 0 -or -not $gitSha){throw "Could not determine git commit SHA."}
$root=(Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$build=Join-Path $root "build"; $dist=Join-Path $root "dist"; $package=Join-Path $dist "kh2dm"; $bin=Join-Path $package "bin"
if($Clean) {
 if(Test-Path $build){Remove-Item $build -Recurse -Force}
 if(Test-Path $package){Remove-Item $package -Recurse -Force}
 $old=Join-Path $dist "kh2dm-Setup.exe"; if(Test-Path $old){Remove-Item $old -Force}
}
@($bin,(Join-Path $bin "config"),(Join-Path $bin "mods"),(Join-Path $bin "kosmetics"),(Join-Path $bin "voices_en"),(Join-Path $bin "cache"),(Join-Path $bin "logs")) | ForEach-Object { New-Item -ItemType Directory -Force -Path $_ | Out-Null }
$offsetTemplate=Join-Path $root "config\addresses_slus_21005.ini"
$offsetTarget=Join-Path $bin "config\addresses_slus_21005.ini"
if((Test-Path $offsetTemplate) -and -not(Test-Path $offsetTarget)){ Copy-Item $offsetTemplate $offsetTarget -Force }
cmake -S $root -B $build -A x64 -DCMAKE_BUILD_TYPE=$Configuration -DBUILD_TESTING=ON "-DKH2DM_BUILD_SHA:STRING=$gitSha"
if($LASTEXITCODE -ne 0){throw "CMake configure failed: $LASTEXITCODE"}
cmake --build $build --config $Configuration --parallel
if($LASTEXITCODE -ne 0){throw "Build failed: $LASTEXITCODE"}
if(-not $SkipTests) {
 ctest --test-dir $build -C $Configuration --output-on-failure
 if($LASTEXITCODE -ne 0){throw "CTest failed: $LASTEXITCODE"}
}
$exe=Join-Path $build "$Configuration\kh2dm.exe"
if(-not(Test-Path $exe)){throw "Executable not found: $exe"}
Copy-Item $exe (Join-Path $bin "kh2dm.exe") -Force
if(-not $SkipInstaller) {
 $iscc=(Get-Command "ISCC.exe" -ErrorAction SilentlyContinue).Source
 if(-not $iscc) {
  $programFilesX86=[Environment]::GetFolderPath("ProgramFilesX86")
  $candidate=Join-Path $programFilesX86 "Inno Setup 6\ISCC.exe"
  if(Test-Path $candidate){$iscc=$candidate}
 }
 if(-not $iscc){throw "ISCC.exe not found. Install Inno Setup 6 or pass -SkipInstaller."}
 & $iscc (Join-Path $root "installer\kh2dm.iss")
 if($LASTEXITCODE -ne 0){throw "Inno Setup compilation failed: $LASTEXITCODE"}
 if(-not(Test-Path (Join-Path $dist "kh2dm-Setup.exe"))){throw "Installer output is missing."}
}
Write-Host "Git commit: $gitSha"
Write-Host "Portable build: $(Join-Path $bin 'kh2dm.exe')"
if(-not $SkipInstaller){Write-Host "Installer: $(Join-Path $dist 'kh2dm-Setup.exe')"}

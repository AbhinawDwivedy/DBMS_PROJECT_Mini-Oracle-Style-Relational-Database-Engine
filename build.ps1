$ErrorActionPreference = "Stop"

# Check for g++ in standard locations if not in PATH
if (-not (Get-Command g++ -ErrorAction SilentlyContinue)) {
    if (Test-Path "C:\msys64\ucrt64\bin\g++.exe") {
        $env:Path = "C:\msys64\ucrt64\bin;" + $env:Path
    }
    elseif (Test-Path "C:\Strawberry\c\bin\g++.exe") {
        $env:Path = "C:\Strawberry\c\bin;" + $env:Path
    }
}

# Verify G++
if (Get-Command g++ -ErrorAction SilentlyContinue) {
    Write-Host "Using compiler:"
    & g++ --version | Select-Object -First 1
}
else {
    Write-Host "Error: g++ compiler not found. Please install MinGW or Strawberry Perl."
    exit 1
}

# Gather source files
$sources = @(
    Get-ChildItem -Path "src" -Recurse -Filter "*.cpp" | ForEach-Object { $_.FullName }
)

Write-Host "Found $($sources.Count) source files."

# Compile
$outputExe = "dbms.exe"
$compileCmd = "& g++ -std=c++17 -Iinclude -o $outputExe " + ($sources -join " ")

Write-Host "Compiling..."
Invoke-Expression $compileCmd

if ($LASTEXITCODE -eq 0) {
    Write-Host "Build SUCCESS: $outputExe created."
    
    # Run the executable
    Write-Host "`nRunning $outputExe..."
    ./$outputExe
}
else {
    Write-Host "Build FAILED!"
    exit 1
}

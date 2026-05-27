$ErrorActionPreference = "Stop"

$CXX = if ($env:CXX) { $env:CXX } else { "g++" }
$CXXFLAGS = @("-O3", "-std=c++17", "-march=native")

& $CXX @CXXFLAGS "-o" "gen_data.exe" "gen_data.cpp"
& $CXX @CXXFLAGS "-o" "gauss_serial.exe" "gauss_serial.cpp"
& $CXX @CXXFLAGS "-o" "gauss_pthread.exe" "gauss_pthread.cpp"

try {
    & $CXX @CXXFLAGS "-fopenmp" "-o" "gauss_openmp.exe" "gauss_openmp.cpp"
} catch {
    Write-Host "OpenMP build skipped: current Windows compiler toolchain does not provide libgomp/openmp runtime."
    Write-Host "Use Linux/ARM cloud server or another compiler with OpenMP support to build gauss_openmp."
}

<#
.SYNOPSIS
    Builds Stockfish from pinned source into engines/stockfish.exe, tuned for this machine.

.DESCRIPTION
    Downloads the pinned Stockfish source and its network (SHA-256 checked, cached in
    .cache/stockfish), then makes a profile-guided build with the MinGW toolchain and checks the
    result with Stockfish's own benchmark. The network is embedded in the executable.

.PARAMETER Arch
    Stockfish architecture, e.g. x86-64-avx512icl or x86-64-avx2. Default: the best one this
    CPU supports, as the compiler sees it.

.PARAMETER Toolchain
    Folder holding the MinGW compilers and mingw32-make (the devbox cpp box by default).
#>
param(
    [string] $Arch,
    [string] $Toolchain = 'D:\devbox\boxes\cpp\mingw64\bin',
    [int] $Jobs = [Environment]::ProcessorCount
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true

$version = 'sf_19'
$source = @{
    Url    = "https://github.com/official-stockfish/Stockfish/archive/refs/tags/$version.tar.gz"
    Sha256 = '519b653d0d1ffb96531d982ccbe5c6a19425e8388e0e3c2f70f34b424ab32d76'
}
# The node count of Stockfish's own benchmark for this version ("Bench:" in its commit message):
# any correct build reproduces it exactly.
$benchNodes = 2497913
$network = @{
    Name   = 'nn-1a298aa575a0.nnue'
    Url    = 'https://tests.stockfishchess.org/api/nn/nn-1a298aa575a0.nnue'
    Sha256 = '1a298aa575a085434d29027978dc36867fe9c5bcea9376654b7a8eba1e52dfc2'
}

$root = Split-Path $PSScriptRoot
$cache = Join-Path $root '.cache\stockfish'
$engines = Join-Path $root 'engines'

# Downloads $Url to $Path unless a file with the expected hash is already there.
function Get-Pinned([string] $Url, [string] $Path, [string] $Sha256) {
    if ((Test-Path $Path) -and (Get-FileHash $Path SHA256).Hash -eq $Sha256) {
        return
    }
    Write-Host "Downloading $Url"
    Invoke-WebRequest $Url -OutFile $Path
    $actual = (Get-FileHash $Path SHA256).Hash
    if ($actual -ne $Sha256) {
        Remove-Item $Path
        throw "$Url has SHA-256 $actual, expected $Sha256."
    }
}

# The strongest Stockfish architecture whose instruction sets the compiler finds on this CPU.
# Stockfish's own detection reads /proc/cpuinfo, which Git's shell only partly emulates.
function Get-NativeArch {
    $macros = "" | & "$Toolchain\g++.exe" -march=native -dM -E -x c++ - |
        ForEach-Object { ($_ -split ' ')[1] }
    $archs = [ordered]@{
        'x86-64-avx512icl' = 'AVX512F AVX512CD AVX512VL AVX512DQ AVX512BW AVX512IFMA AVX512VBMI ' +
                             'AVX512VBMI2 AVX512VPOPCNTDQ AVX512BITALG AVX512VNNI VPCLMULQDQ GFNI VAES'
        'x86-64-vnni512'   = 'AVX512VNNI AVX512DQ AVX512F AVX512BW AVX512VL'
        'x86-64-avx512'    = 'AVX512F AVX512BW'
        'x86-64-avxvnni'   = 'AVXVNNI'
        'x86-64-bmi2'      = 'BMI2'
        'x86-64-avx2'      = 'AVX2'
    }
    foreach ($candidate in $archs.GetEnumerator()) {
        $needed = $candidate.Value -split ' ' | ForEach-Object { "__${_}__" }
        if (-not ($needed | Where-Object { $_ -notin $macros })) {
            return $candidate.Key
        }
    }
    return 'x86-64-sse41-popcnt'
}

New-Item -ItemType Directory -Force $cache, $engines | Out-Null
$archive = Join-Path $cache "$version.tar.gz"
Get-Pinned $source.Url $archive $source.Sha256
Get-Pinned $network.Url (Join-Path $cache $network.Name) $network.Sha256

$build = Join-Path $cache 'build'
Remove-Item -Recurse -Force $build -ErrorAction SilentlyContinue
New-Item -ItemType Directory $build | Out-Null
tar -xzf $archive -C $build
$src = Join-Path $build "Stockfish-$version\src"
Copy-Item (Join-Path $cache $network.Name) $src

if (-not $Arch) {
    $Arch = Get-NativeArch
}

# The Makefile needs a POSIX shell and tools (sh, uname, sed...): Git for Windows provides them.
$git = (Get-Command git.exe).Source
$posixTools = Join-Path (Split-Path (Split-Path $git)) 'usr\bin'

# GCC on Windows emits aligned AVX/AVX-512 moves to stack slots it only aligns to 16 bytes
# (GCC bug 54412), which crashes AVX-512 builds; the assembler can encode them as unaligned moves
# instead. The Makefile adds these environment flags to its own, at compile and (LTO) link time.
$environment = @{
    PATH     = "$Toolchain;$posixTools;$env:PATH"
    CXXFLAGS = '-Wa,-muse-unaligned-vector-move'
    LDFLAGS  = '-Wa,-muse-unaligned-vector-move'
}
$saved = @{}
foreach ($name in $environment.Keys) {
    $saved[$name] = [Environment]::GetEnvironmentVariable($name)
    [Environment]::SetEnvironmentVariable($name, $environment[$name])
}
try {
    Write-Host "Building Stockfish $version for $Arch with $Jobs jobs (profile-guided)"
    mingw32-make -C $src -j $Jobs profile-build ARCH=$Arch COMP=mingw
} finally {
    foreach ($name in $saved.Keys) {
        [Environment]::SetEnvironmentVariable($name, $saved[$name])
    }
}

$exe = Join-Path $engines 'stockfish.exe'
Copy-Item (Join-Path $src 'stockfish.exe') $exe -Force

# Stockfish's benchmark searches a fixed set of positions; it prints its report on stderr.
$report = & $exe bench 2>&1 | ForEach-Object { "$_" }
$nodes = [long]($report | Select-String 'Nodes searched\s*:\s*(\d+)').Matches.Groups[1].Value
$speed = [long]($report | Select-String 'Nodes/second\s*:\s*(\d+)').Matches.Groups[1].Value
if ($nodes -ne $benchNodes) {
    throw "The build is wrong: its benchmark searched $nodes nodes, expected $benchNodes."
}
Write-Host ("Built $exe ($Arch): bench {0} nodes (correct) at {1:N0} nodes/s" -f $nodes, $speed)

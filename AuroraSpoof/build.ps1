param(
    [string]$SdkRoot = "$env:LOCALAPPDATA\Android\Sdk",
    [string]$BuildToolsVersion = "35.0.0",
    [string]$PlatformVersion = "android-35",
    [string]$Keystore = "$env:USERPROFILE\.android\debug.keystore",
    [string]$KeystorePass = "android",
    [string]$OutApk = (Join-Path (Split-Path -Parent $PSScriptRoot) "AuroraSpoof-1.0.0.apk")
)

$ErrorActionPreference = 'Stop'
$base = $PSScriptRoot
$bt = Join-Path $SdkRoot "build-tools\$BuildToolsVersion"
$androidJar = Join-Path $SdkRoot "platforms\$PlatformVersion\android.jar"

$ndkDir = Get-ChildItem (Join-Path $SdkRoot "ndk") -Directory | Sort-Object Name -Descending | Select-Object -First 1 -ExpandProperty FullName
if (-not $ndkDir) { throw "Android NDK not found under $SdkRoot\ndk" }
$ndkBin = Join-Path $ndkDir "toolchains\llvm\prebuilt\windows-x86_64\bin"

$abis = @(
    @{ name = 'x86_64'; cc = 'x86_64-linux-android29-clang.cmd' },
    @{ name = 'arm64-v8a'; cc = 'aarch64-linux-android29-clang.cmd' },
    @{ name = 'armeabi-v7a'; cc = 'armv7a-linux-androideabi29-clang.cmd' },
    @{ name = 'x86'; cc = 'i686-linux-android29-clang.cmd' }
)

$buildDir = Join-Path $base "build"
Remove-Item -Recurse -Force -ErrorAction SilentlyContinue $buildDir
New-Item -ItemType Directory -Force -Path "$buildDir\classes_stub", "$buildDir\classes_app", "$buildDir\dex" | Out-Null

foreach ($a in $abis) {
    $libDir = "$buildDir\lib\$($a.name)"
    New-Item -ItemType Directory -Force -Path $libDir | Out-Null
    & "$ndkBin\$($a.cc)" -shared -fPIC -O2 -Wall -Wextra -Werror "$base\jni\auroraspoof.c" -ldl -o "$libDir\libauroraspoof.so"
    if ($LASTEXITCODE -ne 0) { throw "Failed compiling $($a.name)" }
}

$stubFiles = Get-ChildItem -Recurse "$base\src_stub" -Filter '*.java' | ForEach-Object { $_.FullName }
& javac -source 11 -target 11 -cp $androidJar -d "$buildDir\classes_stub" $stubFiles
if ($LASTEXITCODE -ne 0) { throw "javac stubs failed" }
& javac -source 11 -target 11 -cp "$androidJar;$buildDir\classes_stub" -d "$buildDir\classes_app" "$base\src\io\aurora\spoof\AuroraHook.java"
if ($LASTEXITCODE -ne 0) { throw "javac app failed" }

$classFiles = Get-ChildItem -Recurse "$buildDir\classes_app" -Filter '*.class' | ForEach-Object { $_.FullName }
& "$bt\d8.bat" --min-api 29 --lib $androidJar --output "$buildDir\dex" $classFiles
if ($LASTEXITCODE -ne 0) { throw "d8 failed" }

& "$bt\aapt2.exe" compile --dir "$base\res" -o "$buildDir\res.zip"
if ($LASTEXITCODE -ne 0) { throw "aapt2 compile failed" }
& "$bt\aapt2.exe" link -I $androidJar --manifest "$base\AndroidManifest.xml" "$buildDir\res.zip" -A "$base\assets" -o "$buildDir\unaligned.apk" --min-sdk-version 29 --target-sdk-version 35
if ($LASTEXITCODE -ne 0) { throw "aapt2 link failed" }

$pyCode = @"
import zipfile, os
build_dir = r'$buildDir'
with zipfile.ZipFile(os.path.join(build_dir, 'unaligned.apk'), 'a', zipfile.ZIP_DEFLATED) as z:
    z.write(os.path.join(build_dir, 'dex', 'classes.dex'), 'classes.dex')
    for abi in ['x86_64', 'arm64-v8a', 'armeabi-v7a', 'x86']:
        z.write(os.path.join(build_dir, 'lib', abi, 'libauroraspoof.so'), f'lib/{abi}/libauroraspoof.so')
"@
$pyCode | python -
if ($LASTEXITCODE -ne 0) { throw "packaging APK failed" }

& "$bt\zipalign.exe" -f -p 4 "$buildDir\unaligned.apk" "$buildDir\aligned.apk"
if ($LASTEXITCODE -ne 0) { throw "zipalign failed" }
& "$bt\apksigner.bat" sign --ks $Keystore --ks-pass "pass:$KeystorePass" --out $OutApk "$buildDir\aligned.apk"
if ($LASTEXITCODE -ne 0) { throw "apksigner failed" }

Remove-Item -Force -ErrorAction SilentlyContinue "$OutApk.idsig"
Write-Host "Built: $OutApk"

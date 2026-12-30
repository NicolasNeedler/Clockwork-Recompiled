[CmdletBinding()]
param(
 [string[]]$Rom,
 [string]$Framework=$env:SNESRECOMP_ROOT,
 [string]$SDL=$env:SDL2_ROOT,
 [string]$Cli="snesrecomp.exe",
 [string]$Output=(Join-Path $env:LOCALAPPDATA 'Clockwork-Recompiled')
)
$ErrorActionPreference='Stop'
$known=@(
 @('ru',1,'9042cc0d','f4bce4f1ea2e10439a8f09db9f403403ebece952ebe762e4c90fd4ef36f5b018'),
 @('en',0,'7bad4b71','20864126dde39a5da4bb679626770404cf5c9239b38b2d6ec05e1b8104e14420'),
 @('jp',2,'cbcd0dad','5136488c9e87fcff6cec6fce3660c9e07a0909866a1e40336a4f9a93486b3b98')
)
if(!$Rom -or $Rom.Count -gt 3){throw 'Supply one to three local files with -Rom.'}
$files=@{}
foreach($path in $Rom){
 if(!(Test-Path -LiteralPath $path -PathType Leaf)){throw "ROM not found: $path"}
 $item=Get-Item -LiteralPath $path
 $hash=(Get-FileHash -LiteralPath $item.FullName -Algorithm SHA256).Hash
 $match=$known | Where-Object {$_[3] -eq $hash}
 if(!$match){throw "Unsupported ROM SHA256: $hash"}
 if($files.ContainsKey($match[0])){throw "Repeated language: $($match[0])"}
 $files[$match[0]]=$item.FullName
}
if(!$Framework -or !$SDL){throw 'Set SNESRECOMP_ROOT and SDL2_ROOT, or pass -Framework and -SDL.'}
$fw=(Get-Item -LiteralPath $Framework).FullName
$sdlDir=(Get-Item -LiteralPath $SDL).FullName
$tool=(Get-Command $Cli -CommandType Application).Source
foreach($cmd in 'clang','cmake','ninja'){Get-Command $cmd -CommandType Application | Out-Null}
$out=[IO.Path]::GetFullPath($Output)
if(Test-Path -LiteralPath $out){throw 'Choose a new -Output folder. Existing installs and saves are never overwritten.'}
if($out.StartsWith($PSScriptRoot+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Build outside the source tree.'}
$work=Join-Path $out 'private-build'
$play=Join-Path $out 'Play'
[IO.Directory]::CreateDirectory($play) | Out-Null
[IO.Directory]::CreateDirectory($work) | Out-Null
$ids=@('','','')
$langs=@()
foreach($rev in $known){
 $code=$rev[0]
 if(!$files.ContainsKey($code)){continue}
 $image=Join-Path $play "$code.sfc"
 Copy-Item -LiteralPath $files[$code] -Destination $image
 if((Get-FileHash -LiteralPath $image).Hash -ne $rev[3]){throw 'Local copy mismatch'}
 if(!$langs.Count){$primary=$rev[1];$ids[$primary]='main'}else{$ids[$rev[1]]=$code}
 $langs+=$code
 & $tool generate --rom $image --cfg-dir "$PSScriptRoot/config" --out-dir "$work/generated/$code" --no-host-root-scan --expected-crc32 $rev[2] --expected-sha256 $rev[3]
 if($LASTEXITCODE){throw "Generation failed for $code"}
}
$header="#define PRIMARY $primary" + [Environment]::NewLine + 'static const char *ids[]={"'+($ids -join '","')+'"};'
Set-Content -LiteralPath "$work/installed.h" -Value $header -Encoding Ascii
& cmake -S "$PSScriptRoot/src" -B $work -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release "-DFRAMEWORK:PATH=$fw" "-DSDLROOT:PATH=$sdlDir" "-DLANGS:STRING=$($langs -join ';')"
if($LASTEXITCODE){throw 'CMake configure failed'}
& cmake --build $work --target clocktower -j 8
if($LASTEXITCODE){throw 'Build failed'}
foreach($f in 'Clockwork.exe','SDL2.dll'){Copy-Item -LiteralPath "$work/$f" -Destination $play}
Copy-Item -LiteralPath "$fw/LICENSE","$fw/THIRD_PARTY_ATTRIBUTION.md" -Destination $play
Copy-Item -LiteralPath "$sdlDir/LICENSE.txt" -Destination "$play/SDL2-LICENSE.txt"
& "$play/Clockwork.exe" --prepare
if($LASTEXITCODE){throw 'Local menu preparation failed'}
Write-Host "Private build ready. Run $play\Clockwork.exe"

$ErrorActionPreference="Stop"
Push-Location "$PSScriptRoot"
try {
  python ../ice/source/bs_native.py
  if ($LASTEXITCODE) { throw 'Ice build failed' }
  foreach ($target in @('serana-enhancement/SeranaNocturne','companion-stories/CSClaw','companion-stories/BSReturn','companion-core/CompanionCore')) {
    $dir,$name=$target.Split('/')
    Push-Location "../$dir/native"
    try {
      xmake build -y $name
      if ($LASTEXITCODE) { throw "$name build failed" }
    } finally { Pop-Location }
  }
} finally { Pop-Location }

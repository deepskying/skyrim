# 《沉睡千年》英文配音 · 第一批

按章制作。只取 A–M 稿中的瑟拉娜英文列，跳过玩家、F29 停顿、下章 B83–92 和 G75–82。共 555 条，含长短版和互斥路线。只读原稿，未重录原版引用。音频只在本机保存，不进 Git 和 MO2。使用范围沿用共同设定，发布前另行核实素材许可。

本机 VoiceStudio 的 Qwen3-TTS 1.7B Base、R3 参考录音和逐字稿。按《雨夜》第四版笔记为冷幽默、日常、回忆、倾诉分配初始参数。保留原始合成，试听副本使用对应速度、轻度音高调整（限正负 90 音分）和 3100 Hz 提亮。四类共用同一声线，情绪标签用于控制参数。未逐句人工处理停顿与尾音，也未验收读音、口型或游戏响度。

## 本地运行

在 Skyrim 仓库根目录使用 PowerShell。已有进程时只查看进度，不重复启动。

```powershell
$studio = 'D:\-dev-\VoiceStudio'
$out = Join-Path $studio 'output\local\SeranaNocturne\SN01-R3-v4'
$python = Join-Path $studio 'environment\venv\Scripts\python.exe'
$script = (Resolve-Path 'mods/serana-enhancement/source/voice_chapter1.py').Path
Get-Content "$out/progress.json"
```

进度按组更新。用进度里的 pid 对照进程，完整输出为 raw 下的 24 位单声道 WAV、takes 下的 16 位试听 WAV，均为 24 kHz。script.csv 对应编号、字幕、英文和语气。quality.csv 各列为短编号、秒数、变调音分、检查标识。review 表示时长或电平异常，unchecked 仍需听审。complete 仅代表生成流程完成。

需要暂停时在输出目录新建空文件 PAUSE，当前组结束后停止。续跑前移走该标志，重新运行以下命令。启动会跳过已有原始录音并补做缺失的试听副本。换稿时另用新输出目录。

```powershell
New-Item -ItemType Directory -Force -Path $out | Out-Null
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
Start-Process -FilePath $python -ArgumentList @('-u', ('"' + $script + '"'), '--batch', '4') -WindowStyle Hidden -RedirectStandardOutput "$out/run-$stamp.log" -RedirectStandardError "$out/run-$stamp.err" -PassThru
```

需要试跑时加 `--pilot`，仅处理 A13、A08、D35、D52。所有运行共用目录锁。关机或注销后需续跑。

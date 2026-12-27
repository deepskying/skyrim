# 《沉睡千年》英文配音 · 第一批

按章制作。只取 A–M 稿中的瑟拉娜英文列，跳过玩家、F29 停顿、下章 B83–92 和 G75–82。共 555 条，含长短版和互斥路线。只读原稿，未重录原版引用。原始音频只在本机保存，不进 Git。打包时只将当前话题表引用的转码副本和同名口型装入 MO2。使用范围沿用共同设定，发布前另行核实素材许可。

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

## 0.3.1 口型构建

本地使用 [FaceFXWrapper 0.41](https://github.com/Nukem9/FaceFXWrapper/releases/tag/0.41) 的 Skyrim / USEnglish 模式与本机已有的 FonixData.cdf。将程序放在模组目录下的 `build/liptool/Tools/Audio/FaceFXWrapper.exe`，数据放在 `build/liptool/FonixData.cdf`，也可用 SN_FACEFX、SN_FONIX 指定绝对路径。工具和数据不写入安装包或 Git。

在仓库根目录运行 `python mods/serana-enhancement/source/lips.py` 处理全部 555 条，输出 `build/lips/SN01.csv`。常规构建仅处理当前话题使用的 420 条。按最终 WAV 和英文文本缓存，改动任何一项都会生成新的口型。玩家选项、中文字幕、原版问候和下章预留不参与本批生成。

验收包括解码压缩数据、检查帧数与权重、按起始帧估算嘴部活动窗口。报告的 delta 是最后一帧明显嘴部活动结束时间减去 WAV 时长，单位为秒。表情可能延续至说话结束之后。此项检查无法判断每个音节的口型是否准确。游戏内需另看近景短句、带停顿的长句和连续多句切换，特别是 F21、G04 及供血确认段。

## 第二、三章增补

0.7.0 的 R480–R511 共 32 条，表见[归途与重逢](归途与重逢.tsv)。复用同一声线、转码、口型生成流程。VoiceStudio 运行上述脚本时加 `--later`，单独使用 `output/local/SeranaNocturne/SN23-R3-v1`。不要把构建目录的 Python 库加入 VoiceStudio 的 PYTHONPATH。可用 SN23_TAKES 单独指定试听目录。沿用旧文件前缀，以编号区分。已完成原始录音、转码及口型，未逐条听审。

# Quarter Run: Crystal Foundry

一个使用 **Unreal Engine 5.8、C++ 与 Blender 5** 制作的俯视角 3D Roguelite 玩法 Demo。

[在线体验 Web 演示版](https://www.awe0w0.top/games/quarter-run/)

> 本仓库保存 UE5.8 正式工程、C++ 玩法代码、Unreal Python 内容管线、Blender 源模型和无损音频母版。在线 Web 演示用于快速体验核心循环，其 TypeScript/WebGL 源码不包含在本仓库中。

![Quarter Run UE5.8 系统架构](Docs/QuarterRun_UE58_Architecture.png)

## 项目概览

玩家操控悬浮能量核心进入晶体铸造厂，在教学波、混合波和精英压力波中清理构装体、收集能量碎片并完成局内升级，最后挑战三阶段 Boss **Foundry Sentinel**。

| 项目 | 内容 |
|---|---|
| 引擎 | Unreal Engine 5.8 |
| 运行时 | C++，单 Runtime Module |
| 目标平台 | Windows 64-bit |
| DCC | Blender 5.x + Blender Python |
| 内容自动化 | Unreal Python + PowerShell |
| 输入与界面 | Enhanced Input + UMG/Slate |
| 音频 | 4 条同步玩法 Stem、菜单/胜利音乐、12 个 SFX |
| 关卡 | 主菜单 + 晶体铸造厂竞技场 |
| 资产 | 17 个 Blender 源模型、18 个 WAV 母版、已导入 UE 内容资产 |

## 核心循环

1. 从 `L_MainMenu` 开始新一局，`UQRGameInstance` 重置运行统计并进入竞技场。
2. `AQRGameMode` 建立玩家、HUD、波次导演、BGM 导演与升级系统之间的委托连接。
3. `AQRWaveDirector` 依次推进教学、混合、精英和 Boss 四段计划。
4. 敌人死亡后注销自身、掉落能量碎片并回传击杀与战斗强度。
5. 升级节点暂停战斗，由 `UQRUpgradeSubsystem` 抽取三个未满级选项。
6. Boss 按生命比例进入新阶段；死亡后清理弹幕与随从，再由 GameMode 统一进入胜利结算。

## 运行时架构

项目采用事件驱动的系统拆分。`AQRGameMode` 是流程权威入口，但不会亲自实现碰撞、伤害、AI 或音频；各系统完成自己的计算，再通过委托把结果交给编排层。

| 系统 | 主要类型 | 职责与调度关系 |
|---|---|---|
| 流程总控 | `AQRGameMode` | 绑定 Controller、Pawn、HUD、Wave、Boss 与 BGM；统一处理暂停、升级、胜负和输入模式 |
| 持久状态 | `UQRGameInstance`、`UQRUserSaveGame` | 保存音量、画面设置与本局统计，负责地图跳转和运行数据收束 |
| 输入 | `AQRPlayerController` | 创建 Gameplay/UI 两套 Enhanced Input Context，根据流程状态切换 |
| 玩家 | `AQRPlayerPawn` | 移动、瞄准、射击、冲刺、冲击波、经验与升级数值落地 |
| 投射物/碰撞 | `AQRProjectile` | 连续碰撞检测、阵营过滤、命中去重、穿透、分裂与寿命 |
| 伤害/生命 | `FQRDamageSpec`、`UQRHealthComponent` | 暴击、减伤、无敌、治疗、死亡门控，并输出统一 DamageResult |
| 敌人 AI | `AQREnemyBase` 及三个派生类 | Spawn → Seek → Telegraph → Attack → Recover → Dead；共享转向、边界与死亡清理 |
| 波次/生成 | `AQRWaveDirector` | 维护四段 WavePlan、批次定时生成、八扇区出生、存活上限和升级节点 |
| Boss | `AQRBossSentinel` | 三阶段攻击调度、阶段无敌、召唤、援军、弹幕清理与唯一胜利请求 |
| 掉落/成长 | `AQREnergyShard`、`UQRUpgradeSubsystem` | 能量吸附、等级推进、12 项升级定义、三选一抽取和等级上限过滤 |
| UI | `AQRHUD`、`QRWidgets` | 主菜单、设置、HUD、Boss 血条、暂停、升级和结算界面 |
| 战斗反馈 | `UQRCombatFeedbackSubsystem` | 伤害数字、网格碎片、命中音效、镜头震动、暴击停顿与材质闪烁 |
| 音频 | `UQRAudioSubsystem`、`AQRBGMDirector` | 声音注册、音量总线、SFX 并发限制、四层 BGM 同步和阶段混音 |
| 场景装配 | `AQRLevelAssembler` | 使用实例组件装配地板、墙体、立柱、水晶、出生门和升级基座 |

### 战斗与伤害调用链

```text
输入意图
  → AQRPlayerPawn 创建 AQRProjectile
  → Sphere Query + CCD 检测 Hit / Overlap
  → 阵营过滤与 HitActors 去重
  → FQRDamageSpec
  → UQRHealthComponent::ApplyDamage
  → FQRDamageResult
  ├─→ 敌人/Boss 状态与死亡处理
  ├─→ UQRCombatFeedbackSubsystem
  └─→ AQRGameMode → HUD / 统计 / 流程
```

`AQRProjectile` 对静态场景使用 Block，对 Pawn 与动态对象使用 Overlap。命中只负责生成伤害请求；暴击、减伤、无敌和死亡只在 HealthComponent 中结算，因此玩家、普通敌人与 Boss 共用一条规则入口。

### 敌人、波次与死亡反向调度

`AQRWaveDirector` 维护待生成数量和存活敌人集合，普通敌人上限为 28。达到上限时不会丢弃后续批次，而是等待敌人死亡注销后继续生成。

敌人死亡会按固定顺序执行：

1. 停止 AI、计时器、碰撞与 Tick。
2. 生成 `AQREnergyShard` 并触发死亡反馈。
3. 从 WaveDirector 的存活集合注销。
4. 记录击杀并广播死亡事件。
5. 延迟销毁 Actor。

这种反向通知让生成器无需轮询世界，也避免敌人直接操作波次或升级 UI。

### Boss 阶段与攻击系统

Foundry Sentinel 由底座、旋臂和核心三部分组成，伤害判定使用独立球形碰撞体。攻击由计时器调度，Tick 只负责视觉旋转。

攻击池包括：

- Radial Shards：环形弹幕。
- Core Slam：范围落地冲击。
- Tracking Volley：预测玩家位置的追踪连射。
- Sweep Beam：分段推进的扫线攻击。
- Shard Mines：先预警、后结算的多点地雷。
- 第三阶段组合攻击与周期援军。

阶段切换由生命比例触发，不依赖战斗计时。切换时 Boss 会取消当前攻击、短暂无敌、清理危险弹幕、改变核心发光和旋臂速度，并通知 HUD 与 BGM。Boss 不直接弹出结算界面，只向 GameMode 发出一次胜利请求。

### UI、暂停与升级

`AQRHUD` 持有每类界面的唯一实例。GameMode 是 UI 状态切换的唯一权威：

- 正常战斗使用 Gameplay Input Context。
- 暂停和升级选择切换到 UI Input Context。
- 升级界面打开时暂停世界；选项应用到玩家后恢复战斗，再通知 WaveDirector 继续。
- 胜利与失败时冻结战斗输入，将运行统计交给 GameInstance，并显示结算界面。

UI 只展示状态和提交选择，不计算伤害、不生成敌人，也不直接控制 Boss。

### 动态 BGM 与音效

玩法音乐由 `Atmos / Drums / Pulse / BossLead` 四条等长 Stem 组成。`AQRBGMDirector` 通过 Quartz 以 100 BPM 在同一小节启动四层，运行过程中只调整音量，因此波次强度和 Boss 阶段变化不会造成重新起播或错拍。

- WaveDirector 广播当前战斗强度。
- GameMode 转发给 BGMDirector。
- Drums 与 Pulse 随压力渐入。
- Boss 第二阶段引入 BossLead，第三阶段推到完整强度。
- 胜利时战斗层按节拍淡出，再播放胜利段落。

`UQRAudioSubsystem` 负责菜单音乐、空间/2D SFX、主音量/音乐/音效总线以及每帧并发限制，防止密集弹幕把混音推爆。

## 内容生产管线

```text
Blender 5 源文件
  → Blender Python 批量生成/导出 FBX
  → Unreal Python 导入模型与 WAV
  → 创建材质、材质实例、碰撞和地图
  → 内容验证报告
  → UE5.8 C++ 正式工程
```

- `Tools/Blender/build_all_assets.py`：生成 17 个程序化模型并导出 FBX。
- `Tools/Audio/generate_audio.py`：生成 6 个 BGM 和 12 个 SFX 无损母版。
- `Tools/Unreal/setup_content.py`：导入资产、创建材质与地图并保存内容。
- `Tools/Unreal/validate_content.py`：核对资产数量、引用、碰撞、地图与材质配置。
- `Tools/Scripts/`：封装生成工程文件、编译、导入、验证、测试和打包流程。

## 仓库结构

```text
QuarterRun/
├─ ArtSource/
│  ├─ Blender/             # 17 个 .blend 源模型
│  └─ Exports/             # FBX 与 WAV 无损母版
├─ Config/                 # 项目、输入、渲染和打包配置
├─ Content/                # UE 地图、材质、模型、音频和 UI 资产
├─ Docs/                   # 架构图与项目文档
├─ Source/QuarterRun/      # C++ Runtime Module 与自动化测试
├─ Tools/
│  ├─ Audio/               # 程序化音频生成
│  ├─ Blender/             # 模型生成
│  ├─ Scripts/             # PowerShell 构建入口
│  └─ Unreal/              # UE 内容装配与验证
├─ QuarterRun.uproject
```

`Binaries`、`Intermediate`、`DerivedDataCache`、`Saved`、`Builds`、IDE 文件和整个 Web 项目均由 `.gitignore` 排除。

## 开始使用

### 环境

- Unreal Engine 5.8。
- Visual Studio 2022，安装适用于 C++ 的游戏开发工作负载。
- Windows 10/11 64-bit。
- Blender 5.x：仅在重新生成源模型时需要。
- Python 3：仅在重新生成音频时需要。

### 打开工程

1. 克隆仓库。
2. 复制 `Tools/Scripts/env.example.ps1` 为 `Tools/Scripts/env.ps1`。
3. 修改 `UE_ROOT` 与 `BLENDER_EXE` 为本机安装路径。
4. 运行工程文件生成脚本或直接打开 `QuarterRun.uproject`：

```powershell
.\Tools\Scripts\generate_project_files.ps1
.\Tools\Scripts\build_editor.ps1
```

仓库不包含编译产物。第一次打开时，Unreal 会生成本机的 `Binaries`、`Intermediate`、`Saved` 和缓存目录。

### 内容再生成

已导入的 UE 内容资产随仓库提供；以下命令只在需要重建源内容时运行：

```powershell
.\Tools\Scripts\build_blender_assets.ps1
.\Tools\Scripts\build_audio.ps1
.\Tools\Scripts\import_content.ps1
.\Tools\Scripts\validate_content.ps1
```

### 自动化与打包

```powershell
.\Tools\Scripts\run_automation_tests.ps1
.\Tools\Scripts\package_windows.ps1
```

C++ 自动化覆盖生命值与伤害、Boss 阶段、升级池、波次计划、存档以及音频注册等核心规则。构建、日志、报告和 Windows 包都会写入被忽略的生成目录。

## 操作

| 功能 | 键鼠 |
|---|---|
| 移动 | `WASD` |
| 瞄准 | 鼠标 |
| 射击 | 鼠标左键 |
| 冲刺 | `Space` |
| 冲击波 | `Q` |
| 暂停 | `Esc` |

## 说明

- 本项目的重点是完整、可重复生成的玩法垂直切片，而非商业级内容量。
- 美术与音频均由工程内脚本生成，不依赖 Marketplace、Fab 或第三方受保护素材。
- Web 在线演示与 UE 工程共享玩法设计和资产风格，但会因浏览器平台和体验时长采用独立平衡参数。

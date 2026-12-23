# Greyline 农庄 · Main

在 UE 5.8.4 中编译 AshFarmEditor，打开 Main 并按 Play。农庄在游戏开始时装配，编辑器静态视口仍是原地图。滚轮拉远查看布局，V 切换探索，G 切换第一人称，E 使用附近设施。启动参数 `-ClassicFarm` 可切回旧地形与旧研究室位置。

![农庄全景](View.png)

[操作界面](Play.png) · [开局田况](Opening.png) · [总平面](Plan.png) · [南门](Gate.png) · [温室与菜田](Lane.png) · [北侧主楼](Mill.png) · [夜景](Night.png)

Opening 和 Play 保持开局种植状态。其余镜头使用独立 PIE 会话补种并推进成熟，用来检查田垄、轮廓和夜景。正式游戏没有赠送种子，也不会自动成熟。

## 从南门走到北院

- 南侧为风机、水罐、围栏和研究室。主路直通手压井，左右各三块田。西侧是两座拱顶育苗棚，东侧为三栋带光伏屋顶的住宅。
- 北院沿用队友的仓库、住处、交易及取水设施。新主楼采用外楼梯、长窗、钢桁架和双筒仓。走到北门可接回外部街区。
- 新建筑以外观和场景空间为主。育苗架、牛、光伏、水渠和筒仓不产生资源。可建造的功能温室仍按原有材料消耗安装到田上。

## 兼容与复查

保留六个原 PlantBed 和编号，每田对应一次操作与一份原有产量。行列实例只在作物或阶段改变时刷新。浇水后地表按水分切换干湿材质。工人按田边寻找落脚点，扩大往返超时。避灾半径按最近田边计算。保留族群编号，调整西侧羊群、犰狳、南线兽群的路线，使其避开新建筑或适应新地表。

地图资产、原材质和作物表未改。新材质放在 `Content/0_/Farmstead` 并列入打包目录。`Tools/Farmstead/materials.py` 用于开发时生成材质，已检入资产，无需玩家运行。

在独立编辑器启用 PythonScriptPlugin 和 EditorScriptingUtilities，用 `py Tools/Farmstead/verify.py` 的绝对路径执行脚本。截图和检查报告位于 Saved/Farmstead。测试前关闭正在运行的 PIE。脚本会另起临时游戏，结束时停止该会话。

## 2026-12-16 本地验证

| 项目 | 结果 |
| --- | --- |
| AshFarmEditor Win64 Development | 编译通过 |
| Tools/Farmstead/verify.py | 20 项通过，含收获后实例清空 |
| Tools/M10/verify.py | 32 项通过，含携水取消、复用与不可达任务 |
| Tools/M12/verify_main.py | 78 项通过，含灾害、建造、修复与防护 |
| Tools/SeedLab/verify.py | 49 项通过，含研究室坡道、种子研究 |
| Tools/M04/Warehouse/verify_look.py | 30 项通过 |
| Automation RunTests AshFarm. | 43 项通过 |
| Tools/Fauna/verify_main.py | 路线修正后 115 项通过，覆盖 216 个独立编号 |

本次验证范围为编辑器 PIE 与自动化测试，未测试打包版本。原有大场景在部分机位会报告非 Nanite 虚拟阴影队列溢出，南门路侧仍能看到硬边暗块。未调整全局渲染配置。截图摄于最后一轮动物路线微调前，建筑和田块布局一致。

## 农庄地表更新 · 2026-12-16

[改造前](Ground/BeforeCourt.png) · [改造后](Ground/Court.png) · [井台](Ground/Pump.png) · [装卸区](Ground/Dock.png) · [住宅](Ground/Porch.png) · [田间](Ground/Lane.png) · [北院](Ground/Yard.png) · [夜景](Ground/Night.png)

地表使用分块实例，井台、沟盖、木枕、石块和草丛不参与碰撞。原 FarmGround 负责通行、选址和导航。湿痕是静态装饰。地表材质已经提交，需要重建时可在 UE 中执行 Tools/Farmstead/ground_materials.py。

编译 AshFarmEditor 后双击根目录的「启动农庄性能模式.cmd」。仅本次启动使用常规阴影贴图并关闭硬件光追，保留团队工程设置。远景细影和反射与默认模式有差异。默认模式仍可能报告虚拟阴影页队列溢出。未进行固定帧率基准测试。对照图在相同机位拍摄，改造后使用性能模式，满田为演示播种。

Win64 Development 编译成功。农庄 20 项、M10 工人调度 32 项、M12 灾害与设施 78 项、AshFarm 自动化 43 项通过。另在独立游戏中实测 W 移动及 V 切换探索视角。

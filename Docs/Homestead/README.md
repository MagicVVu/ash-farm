# 灰线生活区

在 Windows 双击 [查看生活区.cmd](../../查看生活区.cmd)。启动器会打开 Main 并从原出生点进入第一人称。若工程已经打开，启动器只唤回窗口，点 Play 后按 **G** 即可。首次拉取后先构建 AshFarmEditor。运行游戏无需 Blender。

![日晷小屋](Sundial.png)

## 进屋与收货

面朝灰线仓库，沿左侧公路可到 03 周转仓，04 保全站仍在原位。右侧的 01 日晷小屋在北线步道另一边。两栋仓库各有入口，通过室外平台往来。走到住宅正门前可以左转上遮阳露台。

![生活区俯瞰](Quarter.png)

| 操作 | 效果 |
| --- | --- |
| G | 在当前视角与第一人称间切换，返回时保留俯视或肩后模式及缩放 |
| 鼠标、WASD | 第一人称转向、移动，角色眼高约 1.64 米 |
| 按住 Ctrl | 徒步蹲下或蹲走，松开后在有足够空间时站起 |
| E | 操作准星指向的近处设施，射线长 4.5 米 |
| B / I | 开关库存 / 切换避难屋建造预览 |
| 左键 / Esc | 持刀时选择设施或在预览时确认建造 / 关闭面板或取消建造 |
| V | 从第一人称切换到肩后，平时在肩后和俯视间切换 |

### 03 周转仓

原站 18 × 12 米，周转仓 8 × 12 米，两栋室内名义占地合计 312 平方米，另设室外货台。人行门上标有 RESERVE。直走到 RACK CONTROL，瞄准屏幕按 E。

- 两次启用货架分别消耗 4、6 单位木材，每次增加 50 格。本局默认容量从 100 变为 150、200。材料不足不会扣款。重开一季恢复初始值。
- 选择“收取成熟作物”按床号尝试整批入库。跳过损坏、未成熟或已有工单的床位。单床空间不足就保留作物，其他能入库的床位继续处理。使用原收获接口，会计入复苏目标。
- 卷帘口、托盘货架、手动搬运车和滚筒线表现周转流程。搬运车与滚筒线是静态模型，计数沿用原站共享库存。

![扩建后外观](Station.png)
![输送与货架](Dispatch.png)
![周转仓调度台](AnnexUI.png)

### 01 日晷小屋

从主门进屋，左侧是起居区和餐厨，右侧有观星台与睡眠隔断。沿中间直走，在餐桌前向右转，准星对着床头 REST 小屏按 E。床头可以控制室内四盏灯。休息期间全场按 4 倍速运行，经过游戏内两小时或提前起身后恢复原速度。关闭面板和灾害来袭会中断休息。最后一天跨越季末的休息会被拒绝。

屋顶光伏板、雨水桶、灶台和望远镜为场景陈设。住宅是固定建筑，原建造菜单里的庇护所仍按之前的规则建造和计分。

![起居与餐厨](Living.png)
![睡眠区](Berth.png)
![露台与北线](Deck.png)
![床头控制](DwellingUI.png)

## 本地验收

2026 年 12 月 15 日在 UE 5.8.3 的 Main 关卡里实测。图中的俯瞰镜头由验收脚本临时升高，其余室内外截图来自玩家第一人称。

| 检查 | 结果 |
| --- | --- |
| [生活区与交互](main-pie.json) | 28 项通过，含 F、W 和 E 输入、满仓保留、两级扩容、明暗切换和休息后恢复速度。两处控制台前的相机离地均为 166.15 厘米。 |
| [原站与两条入口坡道](vault.json) | 25 段通道、地磅高度与两处原地面衔接通过。 |
| [盆地探索](basin.json) | 19 条路线通过，完成 7,858 次胶囊扫掠。 |
| 既有系统 | AshFarm 自动化测试通过 41 项。Main 实机回归通过工人调度 32 项、交易与灾害 78 项。 |

新增的 11 个网格共约 10.1 万个三角形、84 个简化碰撞体。室内小件和局部灯光设置了远距离剔除。编辑器在加载大场景时仍会出现非 Nanite 网格的虚拟阴影贴图队列告警，未测得可用于比较的稳定帧率。团队使用的 5.8.4 尚未在本机复测。

## 设计和维护

空间参考了 [佛蒙特大学的农场收货与分拣案例](https://www.uvm.edu/extension/produceportal/case-studies/covered-wash-pack) 和 [Mecalux 分区仓储案例](https://www.mecalux.com/clients/example-conventional-pallet-racking-petz-brazil)。住宅的折顶、临景开窗和木构细节参考了 [BIG Klein Cabin](https://big.dk/projects/klein-cabin-3608) 和 [Olive Street Cabin](https://www.mgao.com.au/architecture/ao1111-olive-street-cabin)。网格由项目脚本生成，复用 Greyline 的木材、织物、磨损钢板和混凝土材质。网页图片未打包。

- [生活区 Blender 工程](../../ArtSource/Homestead/Homestead.blend) 包含住宅、扩建仓及两侧平台。旧站单独保存在 [Greyline.blend](../../ArtSource/Greyline/Greyline.blend)。[布局清单](../../ArtSource/Homestead/layout.json) 使用盆地坐标，单位厘米，UE 世界坐标为 (y, x, z)。
- 修改 [home.py](../../Tools/Homestead/home.py)、[annex.py](../../Tools/Homestead/annex.py) 或 [court.py](../../Tools/Homestead/court.py) 后，用 Blender 4.3.2 后台执行 [build.py](../../Tools/Homestead/build.py)。保留床头和调度台标记名，交互跟随清单中的位置。
- 使用完整 UE 编辑器的 `-ExecutePythonScript` 运行 [install.py](../../Tools/Homestead/install.py)，启用 PythonScriptPlugin 和 EditorScriptingUtilities。脚本会写入 Main，先保存编辑器里其他改动。默认导入新网格及更新过的旧站、地形附属件。设 `ASHFARM_QUARTER_ONLY=1` 可仅导入新网格。设 `ASHFARM_QUARTER_MAP_ONLY=1` 只更新关卡布局。
- 在 Main 停止 PIE 后从编辑器 Python 控制台运行 [verify_main.py](../../Tools/Homestead/verify_main.py)，结果写入 `Saved/Homestead`。编辑器自动化测试包括 `AshFarm.Camera.FirstPersonRoundTrip` 和 `AshFarm.Homestead.ReserveBays`。
- 设置 `ASHFARM_CHECK_BASIN=1` 可一并检查旧仓库和外部路线。该选项会重新加载 Main，运行前请先保存关卡。

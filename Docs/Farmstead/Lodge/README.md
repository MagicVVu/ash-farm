# 玩家住所 · 第一轮精修

UE 5.8.4，Main 进入 Play。南门面向主楼，右侧第二栋木屋。V 进入探索，G 切第一人称。家具和电台仅作陈设。其他木屋沿用原布局。

[原机位](../Interiors/Home.png) · [精修后](Home.png) · [餐桌](Desk.png) · [床铺](Bed.png) · [收音机](Window.png) · [厨房](Kitchen.png) · [入口](Entrance.png) · [夜间](Night.png)

## 制作与复测

1. Blender 5.3.1 后台执行 `blender -b -t 4 -P Tools/Farmstead/lodge.py`，复用 M04 的几何、UV 和导出工具。源脚本以厘米为单位，模型和 FBX 写到 Saved/Lodge。
2. 如需更新已提交的 SM_Lodge，在 UE 的 Python 环境运行 `Tools/Farmstead/import_lodge.py`，引用现有 Farmstead 材质。正常游玩无需重导。
3. 编译 AshFarmEditor，在已加载 Main 且停止 PIE 的编辑器中运行 `Tools/Farmstead/verify_lodge.py`。角色在门外就位后，使用移动输入分别走到中间、床边和餐桌旁再折返。通过后切换飞行机位拍摄。使用 -noraytracing、关闭虚拟阴影贴图的开发环境验收。

[路线坐标与结果](main-pie.json) · 未对打包版、光追画质和所有家具边缘单独测试。

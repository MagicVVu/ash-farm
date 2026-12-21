# 灰线 04 · 黑龙与装甲城门

[南门](Gate.png) · [四塔](Dragon.png) · [龙首](Face.png) · [门内夜景](Vigil.png) · [前场](Plaza.png)

在 Main 普通农庄模式从南侧街道沿中轴进入。双侧炮座、检修平台、斜甲、液压杆与锁扣为固定模型。原有夜防、炮台部署、战斗与工人系统保持独立。南门中间没有新增自动门或碰撞。指挥层以上与住宅上层仍为建筑外观。

## 资产

- `SM_EmberWyrm` 保留原路径。其 crimson、scarlet、ivory 槽沿用旧名，分别对应深黑底鳞、蓝钢背鳞和冷色腹甲。弯角、鬃毛、蓝色脊刺和眼光为几何与自发光材质。没有骨骼动画。
- `SM_Sanctuary` 和 `SM_Cloister` 组成主楼塔群、飞扶壁、圆窗拱券与场区固定设施。主塔由原来的约 79.5 米升至约 91.1 米，侧塔约 57.2 米。[主楼正面](Facade.png)已拆除外梯。楼后从档案室平台继续沿[内梯](Landing.png)上行，折返登顶后从[北门](NorthDoor.png)进入指挥室。
- `SM_Aegis` 取代普通农庄中的旧门楼。`SM_Dormer`、`SM_Aqueduct`、`SM_Atlas`、`SM_Botany`、`SM_Foundry` 分别在住宅、温室、指挥室、研究站和车间局部坐标中放置。重复建筑共享网格。近处装饰独立设置剔除距离。
- 新合金材质沿用项目现有 metal_plate_02 纹理，组合底色、法线、粗糙度和金属度。团队共享纹理不做覆盖。

## 复查

在仓库根目录通过 Blender 后台运行 `Tools/Farmstead/sanctuary.py`，导出至 `Saved/Sanctuary`。关闭游戏后用 UE 的 PythonScriptPlugin 执行 `Tools/Farmstead/import_sanctuary.py`。已提交导入资产，日常开发无需重新生成。

独立编辑器打开 Main，停止播放后运行 `Tools/Farmstead/verify_sanctuary.py`。临时 PIE 输出在 `Saved/OnyxPIE`。检查[实机记录](main-pie.json)中的 Forecourt、GateLane、Tap 和 Command 路线。脚本移动角色而非车辆。取景使用 UE 5.8.4，关闭硬件光追与虚拟阴影贴图，未修改项目默认设置。

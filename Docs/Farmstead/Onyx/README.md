# 灰线 04 · 黑龙与装甲城门

[南门](Gate.png) · [四塔](Dragon.png) · [龙首](Face.png) · [门内夜景](Vigil.png) · [前场](Plaza.png)

在 Main 普通农庄模式从南侧街道沿中轴进入。双侧炮座、检修平台、斜甲、液压杆与锁扣为固定模型。原有夜防、炮台部署、战斗与工人系统保持独立。南门中间没有新增自动门或碰撞。指挥层以上仍为建筑外观。东侧通信楼、住宅、医院分别开放五、三、四层。步入入口圆台按 E 选层。医院一层柜台前按 E 与乔伊对话，治疗恢复至 100 HP，不消耗急救包，倒地和换弹时不可治疗。

## 资产

- `SM_EmberWyrm` 保留原路径。其 crimson、scarlet、ivory 槽沿用旧名，分别对应深黑底鳞、蓝钢背鳞和冷色腹甲。弯角、鬃毛、蓝色脊刺和眼光为几何与自发光材质。没有骨骼动画。
- `SM_Sanctuary` 和 `SM_Cloister` 组成主楼塔群、飞扶壁、圆窗拱券与场区固定设施。主塔由原来的约 79.5 米升至约 91.1 米，侧塔约 57.2 米。[主楼正面](Facade.png)已拆除外梯。档案室与楼后楼梯已移除。徒步进入 04 / SEED VAULT，站在门厅发光圆台上按 E 进入指挥室，在上层圆台再按 E 返回。
- `SM_Aegis` 取代普通农庄中的旧门楼。`SM_EastRelay、SM_EastHab、SM_EastMedic、SM_Joy`、`SM_Aqueduct`、`SM_Atlas`、`SM_Botany`、`SM_Foundry` 分别在东侧三栋楼、温室、指挥室、研究站和车间局部坐标中放置。西侧车间另有 SM_Works，城墙由 SM_Curtain、SM_Watch 和 SM_Crown 分段装配。近处装饰独立设置剔除距离。
- 新合金材质沿用项目现有 metal_plate_02 纹理，组合底色、法线、粗糙度和金属度。团队共享纹理不做覆盖。

普通农庄的 0–5 号田依次预种胡萝卜、卷心菜、玉米、土豆、红甜菜和胡萝卜。开局时每块田都在等第二次浇水。选中一块田浇 1 瓶水即可让它长到成熟。下一轮要在播种后和生长到一半时各浇 1 瓶，详见[田间操作](../README.md)。医疗设备、天线和阳台属于场景陈设。

## 复查

在仓库根目录通过 Blender 后台运行 `Tools/Farmstead/sanctuary.py`，导出至 `Saved/Sanctuary`。关闭游戏后用 UE 的 PythonScriptPlugin 执行 `Tools/Farmstead/import_sanctuary.py`，再运行 `Tools/Farmstead/import_keep.py` 以注册实例材质。东侧三楼和乔伊独立由 Blender 运行 `Tools/Farmstead/east.py` 导出至 `Saved/East`，再用 UE 执行 `Tools/Farmstead/import_east.py`。旧的 Relay、Hab、Medic 外壳不再放置。工程中已有导入资产，日常开发无需重新生成。

独立编辑器打开 Main，停止播放后运行 `Tools/Farmstead/verify_sanctuary.py`。临时 PIE 输出在 `Saved/KeepPIE`。本目录图片和 JSON 为上版留档。新版检查门厅往返、13 条通路及六块田的收获再种。脚本移动角色而非车辆。取景使用 UE 5.8.4，关闭硬件光追与虚拟阴影贴图，未修改项目默认设置。

### 05 异兽研究中心

Main 地图内的 05 号楼位于医院南侧、原种子实验室北侧，入口朝农田。右后方圆台按 E 选层。二楼北侧有通往医院二楼的实体玻璃连廊。中庭用单个贯层舱和两件异兽网格，漂浮、呼吸、尾部摆动、实例气泡和灯光由 Farmstead.cpp 的 Specimen 驱动。接收台、扫描器、实验设备和观察屏为场景陈设。

已导入资产可直接随游戏模块加载。如需重建，在仓库根目录用 Blender 后台分别运行 `Tools/Farmstead/east.py` 和 `Tools/Farmstead/containment.py`，再通过 UE PythonScriptPlugin 运行 `Tools/Farmstead/import_containment.py`。它会更新医院门洞、新建筑、观察席、培养舱和异兽网格。修改尺寸时同步维护 ResearchDeck 的通行边界。研究中心局部 X 朝南、Y 朝东，原点为 UE (-6160, 3070, 6)，楼层间距 500 cm。

在 Main 上运行 `Tools/Farmstead/verify_sanctuary.py` 可检查升降台、异兽位移、气泡、医院至研究中心双向步行及原农庄路线，输出至 `Saved/KeepPIE`。

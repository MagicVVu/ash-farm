# 灰线 04 · 龙翼与双塔

[南门实机](Front.png) · [龙首](Face.png) · [展翼](Dragon.png) · [夜景](Vigil.png) · [取水点](EasternPump.png)

普通农庄沿原有南北轴线布置。主楼指挥层以上是尖拱、铜色圆窗与塔尖。两侧保留原有粮仓与工业斜撑。东区住宅和西区维修间增加尖顶与上层采光带。屋顶和塔冠作为外部构件，保留原先可进入的室内和楼梯，未扩建可进入的楼层。

龙为静态场景雕塑。主躯干由样条扫掠生成，鳞甲、脊刺、角冠、齿列与双翼使用独立几何。龙和新增装饰不提供碰撞，不参与工人寻路。翼展约 206 米，超出基地围墙上空，远景能从城市看到。

主路原井台改为铺装。手压井沿用同一个 AHandPump，移至世界坐标 X=2500、Y=2930 的水处理楼外。沿东侧横路可以到达。手压井只往井内蓄水。[浇灌农田](../README.md)要消耗背包里的瓶装水。

## 重建与复测

1. Blender 后台执行 `Tools/Farmstead/sanctuary.py`。中间文件写入 `Saved/Sanctuary`。
2. 确保 B02 材质已存在，使用 UE PythonScriptPlugin 执行 `Tools/Farmstead/import_sanctuary.py`。游戏直接加载导入后的资产。
3. 独立 UE 编辑器打开 Main，停止播放后执行 `Tools/Farmstead/verify_sanctuary.py`。临时 PIE 报告与图像位于 `Saved/SanctuaryPIE`。本次取景关闭了硬件光追和虚拟阴影贴图，未更改项目默认设置。复测检查了取水点坐标与角色接近路线，未覆盖所有工人派单组合。

[运行记录](main-pie.json)
